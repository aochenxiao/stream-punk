// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 命令行实现（T3，计划 §9.1–§9.4；T-10 改为 Core API 的薄适配层）

    设计取舍：
      - 命令实现全部落在 run_cli() 下游，main() 只做 argv/std::cout 接线，
        这样测试能用临时目录直接跑命令，不必 fork 进程。
      - T-10 起，**规则与读写**不再由本文件实现：路径推导、config 读写、读取、校验、
        预览、提交、状态指纹全部在 Core API（core.hpp）里。本文件只负责
        「argv → 参数 → 调 Core → 把结果渲染成文本」，即薄适配层。
        Registry::save() 在本文件里已经没有任何调用点，所有写入都走 CoreApi::commit_record。
      - 校验规则仍然只有 registry.cpp 一份实现（Core 只调用，不复制）。
      - 分配复用 T2 的 LocalAllocator / ServiceAllocator（经 CoreApi::make_allocator），
        生成复用 T5 的 render/generate。
      - JSON 复用项目已有的 sp::JsonVal，不引入第三方依赖。
*/

#include "sp_type/cli.hpp"

#include "sp_type/allocator.hpp"
#include "sp_type/core.hpp"
#include "sp_type/descriptor.hpp"
#include "sp_type/generator.hpp"
#include "sp_type/io_util.hpp"   // T-13：写命令的跨进程写锁（FileLock）
#include "sp_type/model.hpp"
#include "sp_type/protection.hpp"
#include "sp_type/registry.hpp"
#include "sp_type/version_store.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <initializer_list>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace sp_type {
namespace {

namespace js = sp;

// ---------------- 参数解析 ----------------

/*
    参数错误：由 run_cli 统一转成 kExitUsage，调用点只管抛。

    T-10：这里附带 ErrorCode（默认 InvalidArgument）。参数解析是纯 CLI 层的关注点
    （argv 的形状），Core 不参与，所以这个类型留在本文件；
    但它与 Core 的 Error 共用同一套码表，这样 run_cli 只需一条映射规则就能
    同时处理「参数错」（2）与「运行期错」（1）。
*/
struct UsageError : std::runtime_error {
    explicit UsageError(std::string const& m, ErrorCode c = ErrorCode::InvalidArgument)
        : std::runtime_error(m), code(c) {}
    ErrorCode code;
};

// 子命令参数：位置参数 + 「--选项 取值」+ 布尔开关（--json、--help 之类）。
struct Args {
    std::vector<std::string>                        pos;
    std::map<std::string, std::string>              opt;
    std::map<std::string, std::vector<std::string>> mult;  // 可重复选项（--allow-drop / --convert）
    std::vector<std::string>                        flags;

    bool has(std::string const& k) const {
        return std::find(flags.begin(), flags.end(), k) != flags.end();
    }
    // 区分「没给 --default」和「--default ""」：默认值允许是空字符串
    bool has_opt(std::string const& k) const { return opt.count(k) != 0; }
    std::string get(std::string const& k, std::string const& def = std::string()) const {
        auto it = opt.find(k);
        return it == opt.end() ? def : it->second;
    }
    std::vector<std::string> all(std::string const& k) const {
        auto it = mult.find(k);
        return it == mult.end() ? std::vector<std::string>() : it->second;
    }
};

bool in_list(std::initializer_list<char const*> const& l, std::string const& s) {
    for (char const* x : l) {
        if (s == x) return true;
    }
    return false;
}

Args parse_args(std::string const& cmd, std::vector<std::string> const& a, std::size_t from,
                std::initializer_list<char const*> valueOpts,
                std::initializer_list<char const*> boolOpts) {
    Args r;
    for (std::size_t i = from; i < a.size(); ++i) {
        std::string const& s = a[i];
        if (s.size() > 1 && s[0] == '-') {
            if (in_list(boolOpts, s)) {
                r.flags.push_back(s);
                continue;
            }
            if (!in_list(valueOpts, s)) {
                throw UsageError(cmd + ": 未知选项 " + s + "（sp-type " + cmd + " --help 查看用法）");
            }
            if (i + 1 >= a.size()) {
                throw UsageError(cmd + ": 选项 " + s + " 缺少取值");
            }
            r.opt[s] = a[i + 1];
            r.mult[s].push_back(a[i + 1]);
            ++i;
            continue;
        }
        r.pos.push_back(s);
    }
    return r;
}

bool has_any_flag(std::vector<std::string> const& a, char const* f) {
    return std::find(a.begin(), a.end(), f) != a.end();
}

/*
    T-13：该命令是否会写工作区（决定 run_cli 是否持有 <root>/registry/.lock）。

    只按「命令 + 子命令」判定，不解析其余参数：宁可多持锁（如 migrate --dry-run），
    也不能漏锁 —— 漏一次就可能出现并发撞号或互相覆盖。

    写：init / config set / allocator next / allocator reserve / add / rename /
        delete / field *（add/remove/rename/set-default）/ version publish / migrate
    只读：check / list / show / render / config show / allocator status /
        version list|show|diff|preview / --help

    锁覆盖 W1（分配器读改写 ids.json）+ W2（落盘）+ W3（exists → save 的 TOCTOU），
    因为它在命令分发前获取、到命令返回才释放。
*/
bool is_write_command(std::vector<std::string> const& args) {
    if (args.empty()) return false;
    // T-31：--dry-run 一律不写盘，因此不建 registry/、不取写锁（与 migrate --dry-run 同一契约）。
    if (has_any_flag(args, "--dry-run")) return false;
    std::string const& cmd = args[0];
    std::string const  sub = args.size() > 1 ? args[1] : std::string();

    if (cmd == "init" || cmd == "add" || cmd == "rename" || cmd == "delete") return true;
    // migrate --dry-run 只探测、不写盘；T-12 的契约要求它在空工作区连 registry/ 都不创建，
    // 因此 dry-run 不加锁（也就不会在 run_cli 里预建 registry/）。
    if (cmd == "migrate") return !has_any_flag(args, "--dry-run");
    if (cmd == "config") return sub == "set";
    if (cmd == "allocator") return sub == "next" || sub == "reserve";
    if (cmd == "field") return true;   // field 的子命令全部会写登记表
    if (cmd == "version") return sub == "publish";
    // T-21：提案/批准/签署都会写盘（propose 写 .proposals，approve 改提案，ratify 写签署）
    if (cmd == "protect") return sub == "set" || sub == "propose" || sub == "approve";
    if (cmd == "ratify") return true;
    return false;
}

// ---------------- 目录与配置 ----------------

/*
    T-10：这一层不再自己解析路径 / 读写 config.json / 拼生成物文件名。
    这些能力全部搬进了 Core API（core.hpp），此处只保留别名与几个「把 Result 变回异常」
    的适配函数 —— 目的是让 run_cli 及 cmd_* 的**控制流与错误文本保持改造前的样子**，
    同时所有「读什么、算不算合法、写到哪」的判断都只有 Core / Registry 一个出处。
*/
using Paths = WorkspacePaths;

// ---------------- 输出与读文件 ----------------

bool read_text(fs::path const& p, std::string& dst) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    dst = ss.str();
    return true;
}

// ---------------- Core 适配：把结构化结果转回异常 ----------------

/*
    以下三个函数是 T-10 的「薄适配」核心：

      load_required / load_editable  把 CoreApi::get_type / get_editable_type 的
                                     Result 失败转回 RegistryError，文案由 Core 提供
                                     （与改造前 main.cpp 里的字面量逐字一致）
      save_or_throw                  **唯一的写入出口**：run_cli 不再调用 Registry::save()，
                                     而是走 CoreApi::commit_record()

    转回异常而不是到处 if (!r.ok()) return ...，是为了让 21 个命令实现体的控制流
    与改造前完全一致（改造前这些地方就是 throw），把 diff 面压到最小。
*/
[[noreturn]] void throw_error(Error const& e) {
    // RegistryError 同时携带 ErrorCode，run_cli 在最外层据 is_usage_error() 决定退出码
    throw RegistryError(e.code, e.message);
}

TypeRecord load_required(CoreApi const& core, std::string const& key) {
    auto r = core.get_type(key);
    if (!r.ok()) throw_error(r.error);
    return std::move(r.value);
}

// 字段编辑的对象：墓碑类型不允许再改字段（与 rename 的墓碑限制一致）
TypeRecord load_editable(CoreApi const& core, std::string const& key) {
    auto r = core.get_editable_type(key);
    if (!r.ok()) throw_error(r.error);
    return std::move(r.value);
}

// 提交一次类型写入。Core 内部仍会跑完整的 save 规则（check_save），因此这里不需要
// 再校验一遍 —— 也不会出现「CLI 一套规则、Core 另一套规则」。
void save_or_throw(CoreApi const& core, TypeRecord const& rec) {
    CommitOutcome o = core.commit_record(rec);
    if (!o.ok()) throw_error(o.error);
}

// 字段名 -> 下标；不存在返回 -1
int field_index(TypeRecord const& rec, std::string const& name) {
    for (std::size_t i = 0; i < rec.fields.size(); ++i) {
        if (rec.fields[i].name == name) return static_cast<int>(i);
    }
    return -1;
}

/*
    T-21：保护策略判定入口。

    deny  → 一律拒绝（ProtectionDenied，退出码 1），--approve 不能绕过；
    allow → 正常执行；带 --approve 属误用（退出码 2）；
    ask   → 必须携带 --approve <id>，且令牌须存在、已批准、与本次变更指纹一致。
*/
void enforce_protection(fs::path const& registryDir, ChangePlan const& plan,
                        std::string const& approveId) {
    switch (plan.policy) {
    case Protection::Deny: {
        std::string const target = plan.key + (plan.field.empty() ? "" : "." + plan.field);
        throw RegistryError(ErrorCode::ProtectionDenied,
                            "保护策略为 deny，禁止该变更: " + target + "（op=" + plan.op + "）");
    }
    case Protection::Allow:
        if (!approveId.empty()) {
            throw UsageError("当前保护策略为 allow，不需要批准（--approve 无效）");
        }
        return;
    case Protection::Ask: {
        if (approveId.empty()) {
            std::string hint = "保护策略为 ask，需要批准：先运行 sp-type protect propose " + plan.key;
            if (!plan.field.empty()) hint += " --field " + plan.field;
            hint += " --op " + plan.op + " --reason <理由>，再 protect approve <id> --by <签署人>";
            throw RegistryError(ErrorCode::ApprovalRequired, hint);
        }
        verify_approval(registryDir, approveId, plan);
        return;
    }
    }
}

// 变更成功落盘后消费一次性令牌（仅 ask 分支；deny/allow 在 enforce 已返回或抛错）。
void consume_if_needed(fs::path const& registryDir, ChangePlan const& plan,
                       std::string const& approveId) {
    if (plan.policy == Protection::Ask && !approveId.empty()) {
        consume_proposal(registryDir, approveId);
    }
}

/*
    T-31：dry-run 的「校验但不落盘」出口。

    preview_record() 跑的规则与 commit_record() 完全相同（都来自 Registry::check_save），
    因此 dry-run 的拒绝理由/退出码与真实执行一致；这里只把校验结果转回异常，
    让调用点的控制流与 save_or_throw 保持一致。
*/
void preview_or_throw(CoreApi const& core, TypeRecord const& rec) {
    ChangePreview const p = core.preview_record(rec);
    if (!p.ok()) {
        ValidationError const& e = p.errors.front();
        throw_error(Error{e.code, e.message, std::string()});
    }
}

std::string join_names(std::vector<std::string> const& v) {
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + v[i];
    return s;
}

// 解析非零版本号；失败返回 0（0 本身不是合法版本号）
std::uint32_t parse_version_number(std::string const& s) {
    std::size_t used = 0;
    unsigned long long v = 0;
    try {
        v = std::stoull(s, &used);
    } catch (std::exception const&) {
        return 0;
    }
    if (used != s.size() || v == 0 || v > 0xFFFFFFFFull) return 0;
    return static_cast<std::uint32_t>(v);
}

// 字段差异的文本输出（diff / preview 共用），mark 决定「新增字段」的表达方式
void print_diff(std::ostream& out, FieldDiff const& d, bool preview) {
    if (d.added.empty() && d.removed.empty() && d.retyped.empty() && d.redefaulted.empty() &&
        d.moved.empty() && d.renamed.empty()) {
        out << "（字段无变化）\n";
        return;
    }
    if (!d.added.empty()) {
        out << (preview ? "将填默认值（新增字段）: " : "新增字段: ") << join_names(d.added) << "\n";
    }
    if (!d.removed.empty()) {
        out << (preview ? "将丢弃（删除字段，需要 --allow-drop）: " : "删除字段（需要 allowDrop）: ")
            << join_names(d.removed) << "\n";
    }
    for (auto const& r : d.retyped) {
        out << (preview ? "需转换: " : "类型变化: ") << r.name << " " << r.from << " -> " << r.to
            << (is_builtin_safe_convert(r.from, r.to) ? "（内置安全转换，自动迁移）"
                                                      : "（需要 --convert " + r.name + "=<Rule>）")
            << "\n";
    }
    if (!d.redefaulted.empty()) {
        out << "默认值变化: " << join_names(d.redefaulted) << "\n";
    }
    if (!d.moved.empty()) {
        out << "顺序变化: " << join_names(d.moved) << "\n";
    }
    for (auto const& r : d.renamed) {
        out << "改名候选: " << r.from << " -> " << r.to << "（按同位置对齐）\n";
    }
}

// ---------------- 帮助文本 ----------------

void print_help(std::ostream& out) {
    out << "sp-type " << kCliVersion << " —— StreamPunk 类型登记与数据版本工具\n"
        << "\n"
        << "用法:\n"
        << "  sp-type <命令> [参数...]\n"
        << "  sp-type <命令> --help      查看单个命令的用法\n"
        << "\n"
        << "命令:\n"
        << "  init                                创建 registry/config.json、registry/types/、generated/\n"
        << "  check                               校验 ID/key 唯一、墓碑不复用、生成物是否最新、描述符可解析\n"
        << "  export-meta --out <path> [--dry-run] 导出 sp-migrate 存档（active 类型的非 opaque 字段）\n"
        << "  render                              重新生成 generated/ 下的注册表与字段片段\n"
        << "  migrate [--dry-run]                 把 registry/types/ 下仍是旧格式的登记文件批量升级到 v2\n"
        << "  config show                         显示当前配置\n"
        << "  config set allocator local|service  选择 ID 分配方式\n"
        << "  config set service.url <url>        设置分配服务地址\n"
        << "  allocator status                    显示分配器配置与可用性\n"
        << "  allocator next                      分配一个 typeId（会消耗该 ID）\n"
        << "  allocator reserve --count <n>       预约一段连续 typeId\n"
        << "  add <key> --class <CppClassName> [--file <path>]\n"
        << "                                      新增类型，自动分配 typeId\n"
        << "  list [--status active|deleted|all] [--json]\n"
        << "  show <key> [--json]\n"
        << "  rename <key> --class <NewCppClassName>\n"
        << "                                      改类名，key/typeId 不变，旧类名进 aliases\n"
        << "  delete <key> --reason <text>        写墓碑，不删文件，typeId 永不复用\n"
        << "  field list <key> [--json]           列出字段\n"
        << "  field add <key> <field> --type <CppType> [--default <CppExpr>] [--opaque]\n"
        << "  field remove <key> <field> --allow-drop\n"
        << "                                      删除字段（不加 --allow-drop 一律拒绝）\n"
        << "  field rename <key> <oldField> --new <newField>\n"
        << "  field set-type <key> <field> --type <CppType> [--convert <RuleName>]\n"
        << "  field set-default <key> <field> --default <CppExpr>\n"
        << "  field move <key> <field> --to <index>\n"
        << "                                      index 为 0-based，与 fields 数组下标一致\n"
        << "  version list <key>                  列出已发布版本\n"
        << "  version show <key> <N> [--json]     查看某个版本的字段快照\n"
        << "  version diff <key> --from <A> --to <B>\n"
        << "                                      对比两个已发布版本\n"
        << "  version preview <key> --from <A>    对比已发布版本与当前工作字段\n"
        << "  version publish <key> --version <N> [--allow-drop <F>]... [--convert <F>=<Rule>]...\n"
        << "                                      校验并冻结版本快照（字段编辑不自动升版本）\n"
        << "  protect set <key> [--field <name>] allow|ask|deny\n"
        << "                                      设置对象级保护策略（自动更新签署）\n"
        << "  protect show <key>                  查看类型级与字段级保护策略\n"
        << "  protect propose <key> [--field <name>] --op <op> [--new <值>] --reason <理由>\n"
        << "                                      为 ask 策略生成变更提案（不改登记表）\n"
        << "  protect approve <id> --by <签署人>  批准提案（一次性令牌）\n"
        << "  ratify --by <签署人> [--reason <理由>]\n"
        << "                                      全量重签保护策略（手改登记文件后必做）\n"
        << "\n"
        << "全局:\n"
        << "  -h, --help     显示本帮助\n"
        << "  --version      显示版本\n"
        << "\n"
        << "退出码:\n"
        << "  0  成功\n"
        << "  1  运行期错误（IO / 登记表读写 / 分配器不可用）\n"
        << "  2  参数错误（未知命令、缺参数、非法取值）\n"
        << "  3  check 发现问题（登记表不合法或生成物过期）\n"
        << "  4  命令尚未实现\n";
}

// 每个命令都支持 --help；分组命令（config/allocator）按子命令取帮助。
void print_command_help(std::string const& cmd, std::ostream& out) {
    if (cmd == "init") {
        out << "用法: sp-type init\n"
            << "创建 registry/config.json、registry/types/ 与 generated/。已存在的文件不覆盖。\n";
    } else if (cmd == "check") {
        out << "用法: sp-type check\n"
            << "校验登记表：typeId 唯一、key 唯一、墓碑不复用、生成物与登记表一致。\n"
            << "有问题时退出码 3。\n";
    } else if (cmd == "export-meta") {
        out << "用法: sp-type export-meta --out <path> [--dry-run]\n"
            << "把 active 类型的字段描述符导出为 sp-migrate 存档（versions.dat）。\n"
            << "版本来源：存在 registry/versions/<key>/<N>.json 时每个快照一条（structVer=N），\n"
            << "否则用当前记录一条（structVer=currentVersion）。\n"
            << "opaqueCpp=true 的字段跳过；任一描述符错误时不写文件（退出码 1）。\n"
            << "--dry-run 只校验并输出统计，不创建目录、不写文件。\n";
    } else if (cmd == "migrate") {
        out << "用法: sp-type migrate [--dry-run]\n"
            << "把 registry/types/*.json 中仍是旧格式（schemaVersion < " << kSchemaVersion
            << "）的登记文件批量升级到 " << kSchemaVersion << "。\n"
            << "--dry-run 只报告计划，不写盘。\n"
            << "迁移前做全量校验：登记表有任何错误时一个文件都不写（退出码 1）。\n"
            << "已是 v2 的文件不重写，因此可重复执行（幂等）。\n"
            << "迁移后执行 sp-type render 更新生成物。\n";
    } else if (cmd == "render") {
        out << "用法: sp-type render\n"
            << "重新生成 generated/registry.gen.hpp 与 generated/<key>.{typeid,typedesc,fields}.inc，\n"
            << "并清理已无对应类型的旧生成物。\n";
    } else if (cmd == "config" || cmd == "config show" || cmd == "config set") {
        out << "用法:\n"
            << "  sp-type config show\n"
            << "  sp-type config set allocator local|service\n"
            << "  sp-type config set service.url <url>\n";
    } else if (cmd == "allocator" || cmd == "allocator status" || cmd == "allocator next" ||
               cmd == "allocator reserve") {
        out << "用法:\n"
            << "  sp-type allocator status\n"
            << "  sp-type allocator next\n"
            << "  sp-type allocator reserve --count <n>\n"
            << "普通使用只需 sp-type add，不必手动分配 ID。\n";
    } else if (cmd == "add") {
        out << "用法: sp-type add <key> --class <CppClassName> [--file <path>]\n"
            << "新增类型并自动分配 typeId。key 只允许小写字母、数字、- 和 _。\n";
    } else if (cmd == "list") {
        out << "用法: sp-type list [--status active|deleted|all] [--json]\n"
            << "默认只列 active。\n";
    } else if (cmd == "show") {
        out << "用法: sp-type show <key> [--json]\n";
    } else if (cmd == "rename") {
        out << "用法: sp-type rename <key> --class <NewCppClassName>\n"
            << "key 与 typeId 保持不变，旧类名自动进 aliases。\n";
    } else if (cmd == "delete") {
        out << "用法: sp-type delete <key> --reason <text>\n"
            << "写入墓碑：文件保留、typeId 永不复用。记得随后执行 sp-type render。\n";
    } else if (cmd == "field" || cmd.compare(0, 6, "field ") == 0) {
        out << "用法:\n"
            << "  sp-type field list <key> [--json]\n"
            << "  sp-type field add <key> <field> --type <CppType> [--default <CppExpr>] [--opaque]\n"
            << "  sp-type field remove <key> <field> --allow-drop\n"
            << "  sp-type field rename <key> <oldField> --new <newField>\n"
            << "  sp-type field set-type <key> <field> --type <CppType> [--convert <RuleName>]\n"
            << "  sp-type field set-default <key> <field> --default <CppExpr>\n"
            << "  sp-type field move <key> <field> --to <index>\n"
            << "\n"
            << "字段顺序就是生成到 C++ struct 的成员顺序。\n"
            << "--opaque 表示 type/defaultValue 是任意 C++ 原文（不参与描述符与数据迁移）。\n"
            << "--to <index> 为 0-based 下标，与 fields 数组一致（0 表示第一个字段），越界报错。\n"
            << "field remove 必须显式加 --allow-drop：不带该开关一律拒绝（防止手滑删字段）。\n"
            << "字段编辑只改 registry/types/<key>.json，不会自动升 currentVersion；\n"
            << "要冻结成新版本请执行 sp-type version publish。\n"
            << "set-type 的 --convert 只是声明，不做字节转换（字节迁移属 sp-migrate）。\n";
    } else if (cmd == "version" || cmd.compare(0, 8, "version ") == 0) {
        out << "用法:\n"
            << "  sp-type version list <key>\n"
            << "  sp-type version show <key> <N> [--json]\n"
            << "  sp-type version diff <key> --from <A> --to <B>\n"
            << "  sp-type version preview <key> --from <A>\n"
            << "  sp-type version publish <key> --version <N> [--allow-drop <F>]... [--convert <F>=<Rule>]...\n"
            << "\n"
            << "版本历史存放于 registry/versions/<key>/<N>.json，只追加、不覆盖。\n"
            << "publish 校验（任一失败即拒绝，不写文件）:\n"
            << "  1. 版本号必须连续（首次发布为 1，之后必须是 最新+1），同版本号已存在即失败\n"
            << "  2. 父版本必须存在（首次发布的 parentVersion 为 0）\n"
            << "  3. 相对父版本删除了字段时，每个被删字段都要出现在 --allow-drop 中\n"
            << "  4. 字段类型变化必须有内置安全转换（整数加宽）或出现在 --convert <field>=<Rule> 中\n"
            << "  5. 声明了 --allow-drop / --convert 但实际没发生对应变化时只警告，不失败\n"
            << "  6. 改名不需要声明，只在 diff 中把「同位置、同类型、同默认值」的旧名→新名记为改名候选\n"
            << "     （改名同时改类型会按「删除+新增」处理，需要 --allow-drop / --convert）\n";
    } else if (cmd == "ratify") {
        out << "用法: sp-type ratify --by <签署人> [--reason <理由>]\n"
            << "按当前登记表全量重算并写入 registry/policy-signatures.json。\n"
            << "手工编辑过保护策略后必须执行，否则 sp-type check 会报「策略变更未签署」。\n";
    } else if (cmd == "protect" || cmd.compare(0, 8, "protect ") == 0) {
        out << "用法:\n"
            << "  sp-type protect set <key> allow|ask|deny\n"
            << "  sp-type protect set <key> --field <name> allow|ask|deny\n"
            << "  sp-type protect show <key>\n"
            << "  sp-type protect propose <key> [--field <name>] --op <rename|remove|move|set-type|rename-class|delete> [--new <值>] --reason <理由>\n"
            << "  sp-type protect approve <proposal-id> --by <签署人>\n"
            << "\n"
            << "保护策略记录在 registry/types/<key>.json：类型级 + 字段级，默认 allow 且不写盘。\n"
            << "字段有效策略 = 字段级非 allow 时取字段级，否则继承类型级；删类型取最严者。\n"
            << "deny：六类路径一律拒绝，--approve 不能绕过。\n"
            << "ask ：必须先 protect propose 生成提案、protect approve 批准，\n"
            << "      执行命令带 --approve <id>（令牌绑定具体变更，只能消费一次）。\n"
            << "propose 只接受 ask；allow 返回退出码 2，deny 返回退出码 1。\n";
    } else {
        print_help(out);
    }
}

// ---------------- 命令实现 ----------------

// 目录创建失败一律是 IO 错（退出码 1），文案与改造前逐字一致
void ensure_dir(fs::path const& dir, char const* what) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        throw RegistryError(ErrorCode::IoError,
                            std::string(what) + ": " + dir.string() + " (" + ec.message() + ")");
    }
}

int cmd_init(CoreApi const& core, std::ostream& out, bool dryRun) {
    RegistryConfig cfg = core.config();
    Paths          p   = core.paths();

    std::error_code ec;
    bool const      existed = fs::exists(p.configFile, ec);

    // T-31：dry-run 只报告将创建什么，不建目录、不写 config.json
    if (dryRun) {
        out << "将确保目录: " << cfg.typesDir << "/, registry/versions/, " << cfg.generatedDir
            << "/\n";
        if (existed) {
            out << "配置已存在，保持不变: registry/config.json\n";
        } else {
            out << "将创建 registry/config.json\n";
        }
        out << "初始化完成（allocator=" << cfg.allocator << "）\n";
        return kExitOk;
    }

    ensure_dir(p.typesDir, "创建登记目录失败");
    ensure_dir(p.versionsDir, "创建版本目录失败");
    ensure_dir(p.generatedDir, "创建生成目录失败");

    if (!existed) {
        save_config(core.root(), cfg);
        out << "已创建 registry/config.json\n";
    } else {
        out << "配置已存在，保持不变: registry/config.json\n";
    }
    out << "已确保目录: " << cfg.typesDir << "/, registry/versions/, " << cfg.generatedDir << "/\n";
    out << "初始化完成（allocator=" << cfg.allocator << "）\n";
    return kExitOk;
}

int cmd_check(CoreApi const& core, std::ostream& out, bool jsonMode = false) {
    RegistryConfig const& cfg = core.config();
    Paths const&          p   = core.paths();

    int problems = 0;

    /*
        T-30：文本模式与 JSON 模式共用同一套检查逻辑。
        文本模式逐行照旧写到 out（字节不变）；JSON 模式把同一句话收进数组，
        最后一次性输出 {"ok":...,"problems":[...]}。
    */
    std::vector<std::string> problemMsgs;
    std::vector<std::string> warningMsgs;
    auto problem = [&](std::string const& msg) {
        if (jsonMode) problemMsgs.push_back(msg);
        else out << msg << "\n";
        ++problems;
    };
    // 提示/警告行：不计入 problems，JSON 模式收进 warnings
    auto notice = [&](std::string const& msg) {
        if (jsonMode) warningMsgs.push_back(msg);
        else out << msg << "\n";
    };

    // 1) 登记表规则（T1 校验，含 key/typeId 唯一与墓碑占位）
    //    T-10：经 Core 暴露，规则实现仍在 registry.cpp（未复制）
    for (auto const& e : core.validate_registry()) {
        problem("错误: " + e.to_string());
    }

    /*
        T-11：报告「还有多少文件停留在旧格式」。

        为什么需要这一段：方案 B 是**惰性迁移**（下一次写盘才升版本），所以仓库里会
        长期存在 v1 / v2 混合状态。没有这条提示，迁移进度对人是不可见的 —— 没人知道
        还有多少文件没被工具碰过。

        刻意**不计入 problems**：v1 文件是合法的（方案 B 允许读），把它算成失败会让
        所有还没升级的分支 CI 变红，正是方案 B 要避免的事。因此这只是提示行。
    */
    {
        std::error_code      ec;
        std::size_t          legacyCount = 0;
        std::vector<std::string> legacyKeys;
        if (fs::is_directory(p.typesDir, ec)) {
            for (auto const& entry : fs::directory_iterator(p.typesDir, ec)) {
                if (!entry.is_regular_file()) continue;
                if (entry.path().extension() != ".json") continue;
                std::string text;
                if (!read_text(entry.path(), text)) continue;
                // 轻量判定：不解析整份 JSON，只在开头找版本号（避免为提示再跑一遍完整校验）
                std::size_t const pos = text.find("\"schemaVersion\"");
                if (pos == std::string::npos) continue;
                std::size_t const colon = text.find(':', pos);
                if (colon == std::string::npos) continue;
                std::size_t v = 0;
                bool        hasDigit = false;
                for (std::size_t i = colon + 1; i < text.size(); ++i) {
                    if (text[i] >= '0' && text[i] <= '9') {
                        v = v * 10 + static_cast<std::size_t>(text[i] - '0');
                        hasDigit = true;
                    } else if (hasDigit) {
                        break;
                    } else if (text[i] != ' ' && text[i] != '\t' && text[i] != '\n' &&
                               text[i] != '\r') {
                        break;
                    }
                }
                if (hasDigit && v != kSchemaVersion) {
                    ++legacyCount;
                    if (legacyKeys.size() < 5) legacyKeys.push_back(entry.path().stem().string());
                }
            }
        }
        if (legacyCount != 0) {
            std::ostringstream line;
            line << "提示: 有 " << legacyCount << " 个登记文件仍是旧格式（schemaVersion != "
                 << kSchemaVersion << "），下一次写盘会自动升级";
            if (!legacyKeys.empty()) {
                line << "：";
                for (std::size_t i = 0; i < legacyKeys.size(); ++i) {
                    line << (i ? ", " : "") << legacyKeys[i];
                }
                if (legacyCount > legacyKeys.size()) line << " 等";
            }
            line << "（不影响检查结果）";
            notice(line.str());
        }
    }

    // 2) 生成物是否最新。任一登记文件解析失败时跳过比对：以校验错误为准，避免二次抛出。
    std::vector<TypeRecord> recs;
    bool                    loaded = true;
    {
        auto all = core.load_all_types();
        if (all.ok()) {
            recs = std::move(all.value);
        } else {
            problem("错误: " + all.error.message);
            loaded = false;
        }
    }

    // T-50（R5）：描述符校验。登记了 B1 无法安全解释的类型必须在 check 阶段可见，
    // 而不是等到 export-meta 才发现。opaqueCpp=true 的字段不参与。
    if (loaded) {
        for (auto const& msg : descriptor_problems(recs)) problem(msg);
    }

    if (loaded) {
        auto expected = render(recs);
        std::set<std::string> produced;
        for (auto const& f : expected) {
            produced.insert(f.name);
            std::string actual;
            fs::path gp = p.generatedDir / f.name;
            if (!read_text(gp, actual)) {
                problem("过期: " + cfg.generatedDir + "/" + f.name +
                        " 缺失（执行 sp-type render 生成）");
            } else if (actual != f.content) {
                problem("过期: " + cfg.generatedDir + "/" + f.name +
                        " 内容与登记表不一致（执行 sp-type render 重新生成）");
            }
        }
        // 类型删除/改名后残留的旧生成物同样算过期：render 会清理，check 必须能报出来
        for (auto const& n : core.generated_names()) {
            if (produced.count(n)) continue;
            problem("过期: " + cfg.generatedDir + "/" + n +
                    " 已无对应类型（执行 sp-type render 清理）");
        }
    }

    // 3) 版本快照一致性（决策 DECISION_VERSION_HISTORY.md）：
    //    currentVersion 必须等于最新快照版本；工作字段相对最新快照有变化只提示、不算失败。
    //    从未发布过的类型不检查（TypeRecord::currentVersion 默认是 1）。
    VersionStore store(p.versionsDir);
    if (loaded) {
        for (auto const& rec : recs) {
            std::uint32_t latest = store.latest(rec.key);
            if (latest == 0) continue;

            if (latest != rec.currentVersion) {
                std::ostringstream line;
                line << "错误: " << rec.key << ".json currentVersion=" << rec.currentVersion
                     << " 与 registry/versions/" << rec.key << "/ 最新快照 " << latest
                     << " 不一致（publish 成功后会同步；手工改过登记表请修正）";
                problem(line.str());
                continue;
            }
            VersionSnapshot snap;
            try {
                snap = store.load(rec.key, latest);
            } catch (std::exception const& e) {
                problem("错误: " + std::string(e.what()));
                continue;
            }
            FieldDiff d = diff_fields(snap.fields, rec.fields);
            if (!d.empty()) {
                std::ostringstream line;
                line << "提示: " << rec.key << " 的工作字段相对已发布版本 " << latest
                     << " 有未发布变化（sp-type version preview " << rec.key << " --from " << latest
                     << " 查看；sp-type version publish 发布），不影响检查结果";
                notice(line.str());
            }
        }
    }

    /*
        T-13（S1-B）：高水位回退提示（只提示，不计入 problems）。

        registry/ids.json 的 highWater 是「已发出的最大 typeId」。若它小于登记表里已用的
        最大 typeId（活动 + 墓碑），说明高水位落后于真源：一旦那条更大的登记文件被删掉
        （或分支切换），分配器就会从「登记表最大 + 1」重算，而落盘高水位兜不住 →
        已经发出去的号会被重发（重号）。
        highWater == max 是正常状态（add 之后就是这样），不提示。

        解析复用 LocalAllocator::peek_high_water（与分配时同一份损坏判定），不复制规则。
    */
    if (loaded) {
        std::error_code ec;
        if (fs::exists(p.idsFile, ec)) {
            Sz maxId = 0;
            for (auto const& rec : recs) {
                if (rec.typeId > maxId) maxId = rec.typeId;
            }
            try {
                Sz const high = LocalAllocator::peek_high_water(p.idsFile);
                if (high < maxId) {
                    std::ostringstream line;
                    line << "警告: registry/ids.json 高水位 " << high << " 未覆盖已用 typeId " << maxId
                         << "，存在重号风险（ids.json 落后于登记表；请勿手工改小，"
                         << "执行 sp-type allocator next 可让高水位追上）";
                    notice(line.str());
                }
            } catch (std::exception const& e) {
                std::ostringstream line;
                line << "提示: 无法读取高水位文件 " << p.idsFile.string() << "（" << e.what()
                     << "），跳过高水位检查";
                notice(line.str());
            }
        }
    }

    /*
        T-21 / T-5b：策略签署校验。

        非默认（任一 protection != allow）的类型必须能在 registry/policy-signatures.json
        中找到与当前策略指纹一致的签署；缺失/不一致 → problems，退出码 3。
        默认 allow 的类型按「全 allow 指纹」直接忽略，因此默认仓库不会误报。
        签署文件本身损坏/格式非法同样计入 problems。
    */
    if (loaded) {
        SignatureStore sigs = load_signatures(p.registryDir);
        if (sigs.corrupt) {
            problem("错误: 策略签署文件无效（" + (p.registryDir / "policy-signatures.json").string() +
                    "），请修正或删除后运行 sp-type ratify --by <签署人>");
        } else {
            for (auto const& rec : recs) {
                std::string const fp = type_policy_fingerprint(rec);
                if (fp == default_policy_fingerprint(rec)) continue;
                auto it = sigs.entries.find(rec.key);
                if (it == sigs.entries.end() || it->second.fingerprint != fp) {
                    problem("策略变更未签署: " + rec.key +
                            "（运行 sp-type ratify --by <签署人>）");
                }
            }
        }
    }

    if (jsonMode) {
        js::JsonVal o;
        o["ok"] = js::JsonVal(problems == 0);
        if (problems != 0) o["code"] = js::JsonVal("CheckFailed");
        js::JsonVal arr;
        arr.type = js::JsonVal::Array;
        for (auto const& m : problemMsgs) arr.arrVal.push_back(js::JsonVal(m));
        o["problems"] = arr;
        if (!warningMsgs.empty()) {
            js::JsonVal w;
            w.type = js::JsonVal::Array;
            for (auto const& m : warningMsgs) w.arrVal.push_back(js::JsonVal(m));
            o["warnings"] = w;
        }
        out << o.dump() << "\n";
        return problems == 0 ? kExitOk : kExitCheckFailed;
    }

    if (problems != 0) {
        out << "检查失败：" << problems << " 个问题\n";
        return kExitCheckFailed;
    }
    out << "检查通过：登记表与生成物均为最新\n";
    return kExitOk;
}

/*
    T-12：v1 -> v2 批量迁移。

    本函数只做参数解析与文本渲染；扫描顺序、预检、规范化、落盘全在
    CoreApi::migrate_types()（规则仍只在 registry.cpp）。
*/
/*
    T-50：描述符 B1 单向流导出。

    - 只读登记表，不取 registry 写锁（输出文件可写到任意路径）。
    - 规则（词汇表 / R1–R5 / 快照优先）全部在 descriptor.cpp，这里只做参数与文本。
    - 任一错误：打印全部错误、返回 1，且 export_versions_dat 不会写任何字节。
*/
int cmd_export_meta(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("export-meta", args, 1, {"--out"}, {"--dry-run"});
    if (!a.pos.empty()) {
        throw UsageError("export-meta: 多余的参数 \"" + a.pos[0] +
                         "\"（只接受 --out <path> 与 --dry-run）");
    }
    std::string const outPath = a.get("--out");
    if (outPath.empty()) {
        throw UsageError("export-meta: 必须提供 --out <path>（sp-type export-meta --help 查看用法）");
    }
    bool const dryRun = a.has("--dry-run");

    auto all = core.load_all_types();
    if (!all.ok()) throw_error(all.error);

    VersionStore store(core.paths().versionsDir);
    ExportStats  stats = export_versions_dat(all.value, store, fs::path(outPath), dryRun);

    if (!stats.errors.empty()) {
        for (auto const& e : stats.errors) out << "错误: " << e << "\n";
        out << "导出失败：" << stats.errors.size() << " 个错误（未写文件）\n";
        return kExitError;
    }

    if (dryRun) {
        out << "将导出 " << stats.types << " 个类型、" << stats.versions << " 个版本（跳过 opaque 字段 "
            << stats.skippedOpaque << " 个）: " << outPath << "\n";
        return kExitOk;
    }

    out << "已导出 " << stats.types << " 个类型、" << stats.versions << " 个版本（跳过 opaque 字段 "
        << stats.skippedOpaque << " 个）: " << outPath << "\n";
    return kExitOk;
}

int cmd_migrate(std::vector<std::string> const& args, CoreApi& core, std::ostream& out) {
    Args a = parse_args("migrate", args, 1, {}, {"--dry-run"});
    if (!a.pos.empty()) {
        throw UsageError("migrate: 多余的参数 \"" + a.pos[0] + "\"（migrate 不接受位置参数）");
    }

    bool const      dryRun = a.has("--dry-run");
    MigrationReport rep    = core.migrate_types(!dryRun);

    // 预检失败：迁移在写任何文件之前就已中止（entries 为空、errors 非空）
    if (rep.entries.empty() && !rep.ok()) {
        for (auto const& e : rep.errors) out << "错误: " << e.to_string() << "\n";
        out << "迁移中止：预检发现 " << rep.errors.size() << " 个问题，未写入任何文件";
        if (dryRun) out << "（dry-run，未写盘）";
        out << "\n";
        return kExitError;
    }

    std::size_t migrated = 0;
    std::size_t skipped  = 0;
    for (auto const& e : rep.entries) {
        if (!e.changed) {
            ++skipped;
            continue;
        }
        ++migrated;
        out << (dryRun ? "将迁移 " : "迁移 ") << e.key << "（schemaVersion " << e.fromVersion
            << " → " << kSchemaVersion << "）\n";
    }

    // 逐文件失败（预检通过之后才可能出现）：照常摘要，退出码 1
    for (auto const& e : rep.errors) out << "错误: " << e.to_string() << "\n";
    out << "完成：迁移 " << migrated << " 个文件，跳过 " << skipped << " 个（已是 v2），失败 "
        << rep.errors.size() << " 个";
    if (dryRun) out << "（dry-run，未写盘）";
    out << "\n";

    if (!rep.ok()) return kExitError;
    if (migrated != 0 && !dryRun) out << "提示: 执行 sp-type render 更新生成物\n";
    return kExitOk;
}

int cmd_render(CoreApi const& core, std::ostream& out, bool dryRun) {
    RegistryConfig const& cfg = core.config();
    Paths const&          p   = core.paths();

    auto recs = core.load_all_types();
    if (!recs.ok()) throw_error(recs.error);

    // T-31：dry-run 计算期望生成物并与现状比对，只报告将写/将删，不落盘
    if (dryRun) {
        auto                  expected = render(recs.value);
        std::set<std::string> produced;
        int                   toWrite = 0;
        for (auto const& f : expected) {
            produced.insert(f.name);
            std::string actual;
            if (!read_text(p.generatedDir / f.name, actual) || actual != f.content) ++toWrite;
        }
        int removed = 0;
        for (auto const& n : core.generated_names()) {
            if (!produced.count(n)) ++removed;
        }
        out << "将生成 " << toWrite << " 个文件到 " << cfg.generatedDir << "/\n";
        if (removed != 0) out << "将清理 " << removed << " 个过期生成物\n";
        return kExitOk;
    }

    auto written = generate(recs.value, p.generatedDir);

    // 清理本轮不再产出的旧生成物（只动本工具命名的文件）
    std::set<std::string> keep;
    for (auto const& f : render(recs.value)) keep.insert(f.name);
    int             removed = 0;
    std::error_code ec;
    for (auto const& n : core.generated_names()) {
        if (keep.count(n)) continue;
        fs::remove(p.generatedDir / n, ec);
        if (!ec) ++removed;
    }

    out << "已生成 " << written.size() << " 个文件到 " << cfg.generatedDir << "/\n";
    if (removed != 0) out << "已清理 " << removed << " 个过期生成物\n";
    return kExitOk;
}

int cmd_config(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    if (args.size() < 2) {
        throw UsageError("config: 缺少子命令（show | set），见 sp-type config --help");
    }
    std::string const sub    = args[1];
    bool const        dryRun = has_any_flag(args, "--dry-run");

    if (sub == "show") {
        RegistryConfig const& cfg = core.config();
        Paths const&          p   = core.paths();
        out << "allocator:    " << cfg.allocator << "\n";
        out << "serviceUrl:   " << (cfg.serviceUrl.empty() ? "(未设置)" : cfg.serviceUrl) << "\n";
        out << "typesDir:     " << cfg.typesDir << "\n";
        out << "generatedDir: " << cfg.generatedDir << "\n";
        out << "types 绝对路径: " << p.typesDir.generic_string() << "\n";
        return kExitOk;
    }

    if (sub != "set") {
        throw UsageError("config: 未知子命令 \"" + sub + "\"（show | set）");
    }

    // config set <键> <值>
    std::vector<std::string> rest;
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (args[i] == "--dry-run") continue;   // T-31：布尔开关，不属于键值
        rest.push_back(args[i]);
    }
    if (rest.size() < 2) {
        throw UsageError("config set: 需要 <键> <值>（allocator | service.url）");
    }
    std::string const key = rest[0];
    std::string const val = rest[1];

    RegistryConfig cfg = core.config();
    if (key == "allocator") {
        if (val != "local" && val != "service") {
            throw UsageError("config set allocator: 取值只能是 local 或 service，收到 \"" + val + "\"");
        }
        if (dryRun) {
            out << "将写入 allocator = " << val << "\n";
            return kExitOk;
        }
        cfg.allocator = val;
        save_config(core.root(), cfg);
        out << "allocator = " << val << "\n";
        if (val == "service") {
            out << "提示: service 分配器需要服务地址（sp-type config set service.url <url>）；\n"
                << "      当前构建未提供 HTTP 传输实现，真正分配 ID 时会报错。\n";
        }
        return kExitOk;
    }
    if (key == "service.url") {
        if (val.empty()) throw UsageError("config set service.url: 地址不能为空");
        if (dryRun) {
            out << "将写入 serviceUrl = " << val << "\n";
            return kExitOk;
        }
        cfg.serviceUrl = val;
        save_config(core.root(), cfg);
        out << "serviceUrl = " << val << "\n";
        return kExitOk;
    }
    throw UsageError("config set: 未知配置键 \"" + key + "\"（allocator | service.url）");
}

int cmd_allocator(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    if (args.size() < 2) {
        throw UsageError("allocator: 缺少子命令（status | next | reserve），见 sp-type allocator --help");
    }
    std::string const sub = args[1];

    RegistryConfig const& cfg = core.config();

    if (sub == "status") {
        out << "allocator:  " << cfg.allocator << "\n";
        if (cfg.allocator == "service") {
            out << "serviceUrl: " << (cfg.serviceUrl.empty() ? "(未设置)" : cfg.serviceUrl) << "\n";
            out << "可用性:     不可用（当前构建未提供 HTTP 传输实现）\n";
        } else if (cfg.allocator == "local") {
            out << "可用性:     可用（本地分配：登记表最大 typeId 与落盘高水位取大 + 1）\n";
        } else {
            out << "可用性:     不可用（未知分配器）\n";
        }
        return kExitOk;
    }

    if (sub == "next") {
        Args a = parse_args("allocator next", args, 2, {}, {"--dry-run"});
        if (a.has("--dry-run")) {
            // T-31：本地分配器可预测号段；service 的号只能由服务端预留，无法离线预测
            if (cfg.allocator != "local") {
                throw RegistryError(ErrorCode::ConfigInvalid,
                                    "service 分配器不支持 --dry-run（号段需服务端预留）");
            }
            LocalAllocator local(core.paths().typesDir);
            auto const     ids = local.peek_next(1);
            out << ids.front() << "\n";
            out << "将分配 typeId " << ids.front()
                << "（dry-run 不写高水位，该号仍可能被其它进程发出）\n";
            return kExitOk;
        }
        auto alloc = core.make_allocator();
        Sz   id    = alloc->allocate();
        out << id << "\n";
        // local 分配器已把高水位落盘（计划 §9.3），该号不会再被任何进程发出；
        // 但它还没登记成类型，真正占用请执行 sp-type add
        out << "已分配 typeId " << id << "（已计入落盘高水位，该号不会再发放；"
            << "要登记成类型请用 sp-type add）\n";
        return kExitOk;
    }

    if (sub == "reserve") {
        Args a = parse_args("allocator reserve", args, 2, {"--count"}, {"--dry-run"});
        std::string cnt = a.get("--count");
        if (cnt.empty()) throw UsageError("allocator reserve: 必须提供 --count <n>");
        // 负数会被 std::stoul 静默解释成巨大的无符号数（实测 "-1" → 4294967295），
        // 「非法取值」于是漏到分配器里变成运行期错误（exit 1）。按退出码约定（指南 §6：
        // 非法取值 = 2），非数字开头的写法必须在参数层就拦下。
        if (cnt[0] < '0' || cnt[0] > '9') {
            throw UsageError("allocator reserve: --count 必须是正整数，收到 \"" + cnt + "\"");
        }
        std::size_t n = 0;
        try {
            std::size_t used = 0;
            n = static_cast<std::size_t>(std::stoul(cnt, &used));
            if (used != cnt.size()) n = 0;
        } catch (std::exception const&) {
            n = 0;
        }
        if (n == 0) throw UsageError("allocator reserve: --count 必须是正整数，收到 \"" + cnt + "\"");

        if (a.has("--dry-run")) {
            if (cfg.allocator != "local") {
                throw RegistryError(ErrorCode::ConfigInvalid,
                                    "service 分配器不支持 --dry-run（号段需服务端预留）");
            }
            LocalAllocator  local(core.paths().typesDir);
            std::vector<Sz> ids = local.peek_next(n);
            out << "将预约 " << ids.size() << " 个 typeId: " << ids.front() << ".." << ids.back()
                << "\n";
            return kExitOk;
        }
        auto alloc = core.make_allocator();
        auto ids   = alloc->reserve(n);
        out << "已预约 " << ids.size() << " 个 typeId: " << ids.front() << ".." << ids.back() << "\n";
        if (cfg.allocator == "local") {
            out << "提示: 该号段已计入 local 分配器的落盘高水位（登记目录旁的 ids.json），\n"
                << "      后续进程不会重发这一段；并发场景请使用 service 分配器。\n";
        }
        return kExitOk;
    }

    throw UsageError("allocator: 未知子命令 \"" + sub + "\"（status | next | reserve）");
}

int cmd_add(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("add", args, 1, {"--class", "--file"}, {"--dry-run"});
    if (a.pos.empty()) throw UsageError("add: 缺少 <key>");
    if (a.pos.size() > 1) {
        throw UsageError("add: 多余的参数 \"" + a.pos[1] + "\"（每个类型一个 key）");
    }
    std::string const key = a.pos[0];
    std::string const cls = a.get("--class");
    if (cls.empty()) throw UsageError("add: 必须提供 --class <CppClassName>");

    if (core.exists(key)) {
        throw RegistryError(ErrorCode::AlreadyExists,
                            "类型已存在: " + key + "（用 sp-type show " + key + " 查看）");
    }

    // T-31：dry-run 用 peek_next 预测 typeId（不写 ids.json），并跑完整 save 规则预览
    if (a.has("--dry-run")) {
        if (core.config().allocator != "local") {
            throw RegistryError(
                ErrorCode::ConfigInvalid,
                "service 分配器不支持 --dry-run（号段需服务端预留；add 无法预测 typeId）");
        }
        LocalAllocator  local(core.paths().typesDir);
        std::vector<Sz> ids = local.peek_next(1);
        TypeRecord      preview;
        preview.key        = key;
        preview.typeId     = ids.front();
        preview.className  = cls;
        preview.sourceFile = a.get("--file");
        preview.objectId   = derive_type_object_id(preview.key);
        preview_or_throw(core, preview);
        out << "将新增 " << key << "（typeId " << preview.typeId << "，class " << cls << "）\n";
        if (!preview.sourceFile.empty()) out << "sourceFile: " << preview.sourceFile << "\n";
        return kExitOk;
    }

    // LocalAllocator 每次按磁盘最大 typeId + 1 计算，save 失败不会真正漏号
    auto alloc = core.make_allocator();
    TypeRecord rec;
    rec.key        = key;
    rec.typeId     = alloc->allocate();
    rec.className  = cls;
    rec.sourceFile = a.get("--file");
    // T-11：类型级 objectId 由 key 派生（纯函数、不读 ids.json）。
    // 即便不在这里预置，commit_record → save_type_file 也会通过 normalize() 补上；
    // 这里显式设置是为了让「新增类型的身份」在写入前就完整可见（日志/调试友好）。
    rec.objectId = derive_type_object_id(rec.key);
    save_or_throw(core, rec);  // Core：check_save 规则 + 落盘，规则仍来自 registry.cpp

    out << "已新增 " << key << "（typeId " << rec.typeId << "，class " << cls << "）\n";
    if (!rec.sourceFile.empty()) out << "sourceFile: " << rec.sourceFile << "\n";
    out << "提示: 执行 sp-type render 更新生成物\n";
    return kExitOk;
}

int cmd_list(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("list", args, 1, {"--status"}, {"--json"});
    std::string status = a.get("--status", "active");
    if (status != "active" && status != "deleted" && status != "all") {
        throw UsageError("list: --status 取值只能是 active|deleted|all，收到 \"" + status + "\"");
    }

    StatusFilter const filter = status == "active"    ? StatusFilter::Active
                                : status == "deleted" ? StatusFilter::Deleted
                                                      : StatusFilter::All;

    auto picked = core.list_types(filter);
    if (!picked.ok()) throw_error(picked.error);

    if (a.has("--json")) {
        js::JsonVal arr;
        arr.type = js::JsonVal::Array;
        for (auto const& r : picked.value) arr.arrVal.push_back(type_record_to_json(r));
        out << arr.dump(2) << "\n";
        return kExitOk;
    }

    if (picked.value.empty()) {
        out << "（没有符合条件的类型）\n";
        return kExitOk;
    }

    std::size_t wk = 3, wc = 9;
    for (auto const& r : picked.value) {
        wk = std::max(wk, r.key.size());
        wc = std::max(wc, r.className.size());
    }
    out << std::left << std::setw(static_cast<int>(wk)) << "key" << "  "
        << std::setw(6) << "typeId" << "  "
        << std::setw(static_cast<int>(wc)) << "className" << "  "
        << "status\n";
    for (auto const& r : picked.value) {
        out << std::left << std::setw(static_cast<int>(wk)) << r.key << "  "
            << std::setw(6) << r.typeId << "  "
            << std::setw(static_cast<int>(wc)) << r.className << "  "
            << to_string(r.status) << "\n";
    }
    out << "共 " << picked.value.size() << " 个类型\n";
    return kExitOk;
}

int cmd_show(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("show", args, 1, {}, {"--json"});
    if (a.pos.empty()) throw UsageError("show: 缺少 <key>");
    if (a.pos.size() > 1) throw UsageError("show: 多余的参数 \"" + a.pos[1] + "\"");

    TypeRecord rec = load_required(core, a.pos[0]);

    if (a.has("--json")) {
        out << type_record_to_json(rec).dump(2) << "\n";
        return kExitOk;
    }

    out << "key:        " << rec.key << "\n";
    out << "typeId:     " << rec.typeId << "\n";
    // T-11：objectId 是稳定内部身份，只在人工核对迁移结果时需要看到；
    // 它不参与生成物、不进快速浏览（list 不显示），以免被误当成业务字段。
    out << "objectId:   " << rec.objectId << "\n";
    out << "className:  " << rec.className << "\n";
    if (rec.aliases.empty()) {
        out << "aliases:    (无)\n";
    } else {
        out << "aliases:    ";
        for (std::size_t i = 0; i < rec.aliases.size(); ++i) {
            out << (i ? ", " : "") << rec.aliases[i];
        }
        out << "\n";
    }
    out << "status:     " << to_string(rec.status) << "\n";
    out << "sourceFile: " << (rec.sourceFile.empty() ? "(未设置)" : rec.sourceFile) << "\n";
    out << "version:    " << rec.currentVersion << "\n";
    // T-20：保护策略仅在非默认值时展示，避免改变既有 show 输出
    if (rec.protection != Protection::Allow) {
        out << "protection: " << to_string(rec.protection) << "\n";
    }
    {
        std::string fieldProtection;
        for (auto const& f : rec.fields) {
            if (f.protection == Protection::Allow) continue;
            fieldProtection += (fieldProtection.empty() ? "" : ", ") + f.name + "=" +
                               to_string(f.protection);
        }
        if (!fieldProtection.empty()) out << "fieldProtection: " << fieldProtection << "\n";
    }
    // 墓碑原因只在记录过时出现，避免给活着的类型印一行空 reason
    if (!rec.deletedReason.empty()) out << "reason:     " << rec.deletedReason << "\n";
    out << "fields:     " << rec.fields.size() << "\n";
    return kExitOk;
}

int cmd_rename(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("rename", args, 1, {"--class", "--approve"}, {"--dry-run"});
    if (a.pos.empty()) throw UsageError("rename: 缺少 <key>");
    if (a.pos.size() > 1) throw UsageError("rename: 多余的参数 \"" + a.pos[1] + "\"");
    std::string const cls = a.get("--class");
    if (cls.empty()) throw UsageError("rename: 必须提供 --class <NewCppClassName>");

    TypeRecord rec = load_required(core, a.pos[0]);

    if (rec.status == TypeStatus::Deleted) {
        // 文案与改造前逐字一致（get_editable_type 的文案是"不可编辑字段"，此处是"不可改名"）
        throw RegistryError(ErrorCode::NotFound,
                            "类型已删除（墓碑）: " + rec.key + "，不可改名");
    }
    if (cls == rec.className) {
        out << "类名未变化: " << cls << "（未写入）\n";
        return kExitOk;
    }

    // T-21：改 className 看类型策略；拒绝发生在任何写盘之前。
    std::string const approveId = a.get("--approve");
    ChangePlan const  plan      = plan_change(rec, "rename-class", "", cls);
    enforce_protection(core.paths().registryDir, plan, approveId);

    std::string old = rec.className;
    if (std::find(rec.aliases.begin(), rec.aliases.end(), old) == rec.aliases.end()) {
        rec.aliases.push_back(old);
    }
    rec.className = cls;
    // T-31：dry-run 只预览（含 aliases 规则），不落盘、不消费令牌
    if (a.has("--dry-run")) {
        preview_or_throw(core, rec);
        out << "将改名 " << rec.key << ": " << old << " -> " << cls
            << "（typeId " << rec.typeId << " 不变）\n";
        return kExitOk;
    }
    save_or_throw(core, rec);  // check_save：className 变更时旧名必须在 aliases 中
    consume_if_needed(core.paths().registryDir, plan, approveId);

    out << "已改名 " << rec.key << ": " << old << " -> " << cls
        << "（typeId " << rec.typeId << " 不变）\n";
    out << "提示: 执行 sp-type render 更新生成物\n";
    return kExitOk;
}

int cmd_delete(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("delete", args, 1, {"--reason", "--approve"}, {"--dry-run"});
    if (a.pos.empty()) throw UsageError("delete: 缺少 <key>");
    if (a.pos.size() > 1) throw UsageError("delete: 多余的参数 \"" + a.pos[1] + "\"");
    std::string const reason = a.get("--reason");
    if (reason.empty()) throw UsageError("delete: 必须提供 --reason <text>");

    TypeRecord rec = load_required(core, a.pos[0]);

    if (rec.status == TypeStatus::Deleted) {
        out << "已是墓碑，未改动: " << rec.key << "（typeId " << rec.typeId << "）\n";
        return kExitOk;
    }

    // T-21：删类型取「类型 + 所有字段有效策略」的最严者。
    std::string const approveId = a.get("--approve");
    ChangePlan const  plan      = plan_change(rec, "delete", "", "");
    enforce_protection(core.paths().registryDir, plan, approveId);

    rec.status = TypeStatus::Deleted;
    rec.deletedReason = reason;  // 审计线索落盘（可选字段 deletedReason），show/list 可读回
    // T-31：dry-run 只预览墓碑规则，不落盘、不消费令牌
    if (a.has("--dry-run")) {
        preview_or_throw(core, rec);
        out << "将写墓碑 " << rec.key << "（typeId " << rec.typeId << " 保留，文件不删除）\n";
        out << "原因: " << reason << "\n";
        return kExitOk;
    }
    save_or_throw(core, rec);    // check_save：墓碑不可复活，typeId 继续占位
    consume_if_needed(core.paths().registryDir, plan, approveId);

    out << "已写墓碑 " << rec.key << "（typeId " << rec.typeId << " 保留，文件不删除）\n";
    out << "原因: " << reason << "\n";
    out << "提示: 执行 sp-type render 清理该类型的生成物\n";
    return kExitOk;
}

// 位置参数个数检查（太少 = 缺参数，太多 = 拼错）
void require_pos(Args const& a, std::string const& cmd, std::size_t n) {
    if (a.pos.size() < n) {
        throw UsageError(cmd + ": 缺少参数（sp-type " + cmd + " --help 查看用法）");
    }
    if (a.pos.size() > n) {
        throw UsageError(cmd + ": 多余的参数 \"" + a.pos[n] + "\"");
    }
}

// 转换规则名：字母、数字、下划线、点、冒号、横线（够表达 score_v2 / game.legacy）
bool is_rule_name(std::string const& s) {
    if (s.empty()) return false;
    for (char c : s) {
        bool const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        c == '_' || c == '.' || c == ':' || c == '-';
        if (!ok) return false;
    }
    return true;
}

// 字段表格输出（field list / version show 共用）
//
// T-11：加一列 objectId（稳定内部身份）。放在最后一列，不挤占原有的
// name/type/default 三列宽度计算 —— 既有测试对这些列只做 contains 断言，
// 新列不影响；而需要机器读取的调用方应改用 --json。
void print_fields_table(std::ostream& out, std::vector<FieldRecord> const& fs) {
    if (fs.empty()) {
        out << "（没有字段）\n";
        return;
    }
    std::size_t wn = 4, wt = 4, wd = 7, wo = 8;   // wo: "objectId" 的表头宽度
    for (auto const& f : fs) {
        wn = std::max(wn, f.name.size());
        wt = std::max(wt, f.type.size());
        wd = std::max(wd, f.defaultValue.size());
        wo = std::max(wo, std::to_string(f.objectId).size());
    }
    out << std::left << std::setw(5) << "index" << "  " << std::setw(static_cast<int>(wn)) << "name"
        << "  " << std::setw(static_cast<int>(wt)) << "type" << "  "
        << std::setw(static_cast<int>(wd)) << "default" << "  "
        << std::setw(static_cast<int>(wo)) << "objectId" << "\n";
    for (std::size_t i = 0; i < fs.size(); ++i) {
        out << std::left << std::setw(5) << i << "  " << std::setw(static_cast<int>(wn)) << fs[i].name
            << "  " << std::setw(static_cast<int>(wt)) << fs[i].type << "  "
            << std::setw(static_cast<int>(wd)) << fs[i].defaultValue << "  "
            << std::setw(static_cast<int>(wo)) << fs[i].objectId << "\n";
    }
}

// 一次字段编辑/发布之后都要说的两句提示
void print_hints(std::ostream& out) {
    out << "提示: 执行 sp-type render 更新生成物\n";
    out << "提示: 字段改动尚未发布（sp-type version preview <key> --from <N> 查看，"
        << "sp-type version publish <key> --version <N+1> 冻结）\n";
}

// ---------------- T4：字段编辑（计划 §9.5） ----------------

int cmd_field(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    if (args.size() < 2) {
        throw UsageError("field: 缺少子命令（list|add|remove|rename|set-type|set-default|move），"
                         "见 sp-type field --help");
    }
    std::string const sub = args[1];

    if (sub == "list") {
        Args a = parse_args("field list", args, 2, {}, {"--json"});
        require_pos(a, "field list", 1);
        TypeRecord rec = load_required(core, a.pos[0]);

        if (a.has("--json")) {
            js::JsonVal full = type_record_to_json(rec);
            js::JsonVal o;
            o["key"]            = js::JsonVal(rec.key);
            o["currentVersion"] = js::JsonVal(static_cast<js::u64>(rec.currentVersion));
            o["fields"]         = full["fields"];
            out << o.dump(2) << "\n";
            return kExitOk;
        }
        out << "key: " << rec.key << "（currentVersion " << rec.currentVersion << "）\n";
        print_fields_table(out, rec.fields);
        return kExitOk;
    }

    if (sub == "add") {
        Args a = parse_args("field add", args, 2, {"--type", "--default"},
                            {"--opaque", "--dry-run"});
        require_pos(a, "field add", 2);
        std::string const type = a.get("--type");
        if (type.empty()) throw UsageError("field add: 必须提供 --type <CppType>");

        TypeRecord rec = load_editable(core, a.pos[0]);
        if (field_index(rec, a.pos[1]) >= 0) {
            throw UsageError("field add: 字段已存在 \"" + a.pos[1] + "\"（改名用 field rename）");
        }
        FieldRecord f;
        f.name         = a.pos[1];
        f.type         = type;
        f.defaultValue = a.get("--default");
        // T-50a：--opaque 由声明产生；默认仍为 false（与改造前一致）
        f.opaqueCpp = a.has("--opaque");
        /*
            T-11：新字段取「本类型内最大 id + 1」。
            只看本记录（fields + deletedFields 的最大值），绝不读 registry/ids.json。
            墓碑参与取值 → 删掉的 id 永不复用。
        */
        f.objectId = next_field_object_id(rec);
        rec.fields.push_back(f);
        // T-31：dry-run 只预览，不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将新增字段 " << rec.key << "." << f.name << "（" << type << "，下标 "
                << (rec.fields.size() - 1) << "）\n";
            return kExitOk;
        }
        save_or_throw(core, rec);

        out << "已新增字段 " << rec.key << "." << f.name << "（" << type << "，下标 "
            << (rec.fields.size() - 1) << "）\n";
        print_hints(out);
        return kExitOk;
    }

    if (sub == "remove") {
        Args a = parse_args("field remove", args, 2, {"--approve"}, {"--allow-drop", "--dry-run"});
        require_pos(a, "field remove", 2);
        // 第一道闸门：即时防误删（与 publish 的 --allow-drop 校验是两道独立闸门）
        if (!a.has("--allow-drop")) {
            throw UsageError("field remove: 拒绝删除（防误删）。确认要删请显式加 --allow-drop: "
                             "sp-type field remove " + a.pos[0] + " " + a.pos[1] + " --allow-drop");
        }
        TypeRecord rec = load_editable(core, a.pos[0]);
        int        idx = field_index(rec, a.pos[1]);
        if (idx < 0) {
            throw UsageError("field remove: 字段不存在 \"" + a.pos[1] + "\"（sp-type field list " +
                             rec.key + " 查看）");
        }
        // T-21：删字段看该字段有效策略。
        std::string const approveId = a.get("--approve");
        ChangePlan const  plan      = plan_change(rec, "remove", a.pos[1], "");
        enforce_protection(core.paths().registryDir, plan, approveId);
        /*
            T-11：删除字段 = 搬进 deletedFields（字段墓碑），**不从记录里抹掉**。

            为什么不能直接 erase：字段级 objectId 取「本类型内最大 id + 1」，墓碑参与取值。
            若删除即抹掉，删掉末尾字段后最大 id 会回退，下一次 field add 就会**复用**刚删的
            那个 id —— 保护策略会因此把新字段当成旧字段。

            墓碑不参与生成、不进版本快照、不进 diff，因此这条改动对生成物零影响。
        */
        retire_field(rec, a.pos[1]);
        // T-31：dry-run 只预览（含字段墓碑规则），不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将删除字段 " << rec.key << "." << a.pos[1] << "\n";
            out << "提示: 发布时这里仍需声明 --allow-drop " << a.pos[1] << "\n";
            return kExitOk;
        }
        save_or_throw(core, rec);
        consume_if_needed(core.paths().registryDir, plan, approveId);

        out << "已删除字段 " << rec.key << "." << a.pos[1] << "\n";
        out << "提示: 发布时这里仍需声明 --allow-drop " << a.pos[1] << "\n";
        print_hints(out);
        return kExitOk;
    }

    if (sub == "rename") {
        Args a = parse_args("field rename", args, 2, {"--new", "--approve"}, {"--dry-run"});
        require_pos(a, "field rename", 2);
        std::string const newName = a.get("--new");
        if (newName.empty()) throw UsageError("field rename: 必须提供 --new <newField>");

        TypeRecord rec = load_editable(core, a.pos[0]);
        int        idx = field_index(rec, a.pos[1]);
        if (idx < 0) {
            throw UsageError("field rename: 字段不存在 \"" + a.pos[1] + "\"");
        }
        if (newName == a.pos[1]) {
            out << "字段名未变化: " << newName << "（未写入）\n";
            return kExitOk;
        }
        if (field_index(rec, newName) >= 0) {
            throw UsageError("field rename: 目标字段名已存在 \"" + newName + "\"（改名目标与现有字段冲突）");
        }
        // T-21：改字段名看该字段有效策略。
        std::string const approveId = a.get("--approve");
        ChangePlan const  plan      = plan_change(rec, "rename", a.pos[1], newName);
        enforce_protection(core.paths().registryDir, plan, approveId);
        std::string const oldName = rec.fields[idx].name;
        rec.fields[idx].name      = newName;
        // T-31：dry-run 只预览，不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将改名 " << rec.key << "." << oldName << " -> " << newName
                << "（类型与默认值不变）\n";
            return kExitOk;
        }
        save_or_throw(core, rec);
        consume_if_needed(core.paths().registryDir, plan, approveId);

        out << "已改名 " << rec.key << "." << oldName << " -> " << newName << "（类型与默认值不变）\n";
        print_hints(out);
        return kExitOk;
    }

    if (sub == "set-type") {
        Args a = parse_args("field set-type", args, 2, {"--type", "--convert", "--approve"},
                            {"--dry-run"});
        require_pos(a, "field set-type", 2);
        std::string const type = a.get("--type");
        if (type.empty()) throw UsageError("field set-type: 必须提供 --type <CppType>");
        bool const        hasRule = a.has_opt("--convert");
        std::string const rule    = a.get("--convert");
        if (hasRule && !is_rule_name(rule)) {
            throw UsageError("field set-type: --convert 规则名非法 \"" + rule +
                             "\"（只允许字母、数字、_ . : -）");
        }

        TypeRecord rec = load_editable(core, a.pos[0]);
        int        idx = field_index(rec, a.pos[1]);
        if (idx < 0) throw UsageError("field set-type: 字段不存在 \"" + a.pos[1] + "\"");
        FieldRecord& f = rec.fields[idx];
        if (f.type == type) {
            out << "字段类型未变化: " << f.name << " 已是 " << type << "（未写入）\n";
            if (hasRule) out << "提示: 类型未变化，--convert " << rule << " 无意义（未记录）\n";
            return kExitOk;
        }
        // T-21：改字段类型看该字段有效策略。
        std::string const approveId = a.get("--approve");
        ChangePlan const  plan      = plan_change(rec, "set-type", a.pos[1], type);
        enforce_protection(core.paths().registryDir, plan, approveId);
        std::string const oldType = f.type;
        f.type                    = type;
        // T-31：dry-run 只预览，不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将改类型 " << rec.key << "." << f.name << ": " << oldType << " -> " << type
                << "\n";
            if (hasRule) {
                out << "将声明转换规则 " << f.name << "=" << rule << "\n";
            } else if (!is_builtin_safe_convert(oldType, type)) {
                out << "提示: 该变化不属于内置安全转换，发布时必须声明 --convert " << f.name
                    << "=<Rule>\n";
            }
            return kExitOk;
        }
        save_or_throw(core, rec);
        consume_if_needed(core.paths().registryDir, plan, approveId);

        out << "已改类型 " << rec.key << "." << f.name << ": " << oldType << " -> " << type << "\n";
        if (hasRule) {
            out << "已声明转换规则 " << f.name << "=" << rule
                << "（只做声明，不做字节转换；字节迁移属 sp-migrate）\n";
            out << "提示: 该声明不落盘，发布时必须重复声明 --convert " << f.name << "=" << rule << "\n";
        } else if (!is_builtin_safe_convert(oldType, type)) {
            out << "提示: 该变化不属于内置安全转换，发布时必须声明 --convert " << f.name << "=<Rule>\n";
        }
        print_hints(out);
        return kExitOk;
    }

    if (sub == "set-default") {
        Args a = parse_args("field set-default", args, 2, {"--default"}, {"--dry-run"});
        require_pos(a, "field set-default", 2);
        if (!a.has_opt("--default")) {
            throw UsageError("field set-default: 必须提供 --default <CppExpr>（允许空表达式 \"\"）");
        }
        TypeRecord rec = load_editable(core, a.pos[0]);
        int        idx = field_index(rec, a.pos[1]);
        if (idx < 0) throw UsageError("field set-default: 字段不存在 \"" + a.pos[1] + "\"");

        FieldRecord&      f   = rec.fields[idx];
        std::string const old = f.defaultValue;
        f.defaultValue        = a.get("--default");
        // T-31：dry-run 只预览，不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            auto show = [](std::string const& s) { return s.empty() ? std::string("(空)") : s; };
            out << "将改默认值 " << rec.key << "." << f.name << ": " << show(old) << " -> "
                << show(f.defaultValue) << "\n";
            return kExitOk;
        }
        save_or_throw(core, rec);

        auto show = [](std::string const& s) { return s.empty() ? std::string("(空)") : s; };
        out << "已改默认值 " << rec.key << "." << f.name << ": " << show(old) << " -> "
            << show(f.defaultValue) << "\n";
        print_hints(out);
        return kExitOk;
    }

    if (sub == "move") {
        Args a = parse_args("field move", args, 2, {"--to", "--approve"}, {"--dry-run"});
        require_pos(a, "field move", 2);
        if (!a.has_opt("--to")) {
            throw UsageError("field move: 必须提供 --to <index>（0-based，与 fields 数组下标一致）");
        }
        std::string const toStr = a.get("--to");
        std::size_t       used  = 0;
        unsigned long long to   = 0;
        try {
            to = std::stoull(toStr, &used);
        } catch (std::exception const&) {
            throw UsageError("field move: --to 必须是 0-based 下标，收到 \"" + toStr + "\"");
        }
        if (used != toStr.size()) {
            throw UsageError("field move: --to 必须是 0-based 下标，收到 \"" + toStr + "\"");
        }

        TypeRecord rec = load_editable(core, a.pos[0]);
        int        idx = field_index(rec, a.pos[1]);
        if (idx < 0) throw UsageError("field move: 字段不存在 \"" + a.pos[1] + "\"");
        if (to >= rec.fields.size()) {
            throw UsageError("field move: --to " + toStr + " 越界（0-based，合法范围 0.." +
                             std::to_string(rec.fields.size() - 1) + "）");
        }
        if (to == static_cast<unsigned long long>(idx)) {
            out << "字段已在下标 " << idx << "（未写入）\n";
            return kExitOk;
        }

        // T-21：调序看该字段有效策略；oldValue 为当前下标，newValue 为目标下标。
        std::string const approveId = a.get("--approve");
        ChangePlan const  plan      = plan_change(rec, "move", a.pos[1], toStr);
        enforce_protection(core.paths().registryDir, plan, approveId);

        FieldRecord f = rec.fields[idx];
        rec.fields.erase(rec.fields.begin() + idx);
        rec.fields.insert(rec.fields.begin() + static_cast<std::ptrdiff_t>(to), f);
        // T-31：dry-run 只预览，不写登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将移动 " << rec.key << "." << f.name << " 到下标 " << to << "（0-based）\n";
            return kExitOk;
        }
        save_or_throw(core, rec);
        consume_if_needed(core.paths().registryDir, plan, approveId);

        out << "已移动 " << rec.key << "." << f.name << " 到下标 " << to << "（0-based）\n";
        print_hints(out);
        return kExitOk;
    }

    throw UsageError("field: 未知子命令 \"" + sub +
                     "\"（list | add | remove | rename | set-type | set-default | move）");
}

// ---------------- T4：版本操作（计划 §9.6 + 决策 DECISION_VERSION_HISTORY.md） ----------------

int cmd_version(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    if (args.size() < 2) {
        throw UsageError("version: 缺少子命令（list|show|diff|preview|publish），"
                         "见 sp-type version --help");
    }
    std::string const sub = args[1];

    // T-10：路径与配置来自 Core，规则（含 publish 的六条校验）仍在 Registry/VersionStore
    Paths const& p     = core.paths();
    VersionStore store(p.versionsDir);

    if (sub == "list") {
        Args a = parse_args("version list", args, 2, {}, {});
        require_pos(a, "version list", 1);
        TypeRecord rec = load_required(core, a.pos[0]);

        auto vs = store.versions(rec.key);
        if (vs.empty()) {
            out << "（" << rec.key << " 尚未发布任何版本，currentVersion=" << rec.currentVersion
                << "）\n";
            return kExitOk;
        }
        out << std::left << std::setw(8) << "version" << "  " << std::setw(7) << "parent"
            << "  发布声明\n";
        for (auto v : vs) {
            VersionSnapshot s = store.load(rec.key, v);
            std::string     decl;
            if (!s.allowDrop.empty()) decl += "allow-drop: " + join_names(s.allowDrop) + "；";
            if (!s.converts.empty()) {
                decl += "convert: ";
                bool first = true;
                for (auto const& [field, rule] : s.converts) {
                    if (!first) decl += ", ";
                    decl += field + "=" + rule;
                    first = false;
                }
            }
            if (decl.empty()) decl = "（无）";
            out << std::left << std::setw(8) << v << "  " << std::setw(7) << s.parentVersion << "  "
                << decl << "\n";
        }
        out << "共 " << vs.size() << " 个已发布版本\n";
        return kExitOk;
    }

    if (sub == "show") {
        Args a = parse_args("version show", args, 2, {}, {"--json"});
        require_pos(a, "version show", 2);
        std::uint32_t const n = parse_version_number(a.pos[1]);
        if (n == 0) {
            throw UsageError("version show: 版本号必须是正整数，收到 \"" + a.pos[1] + "\"");
        }
        VersionSnapshot s = store.load(a.pos[0], n);  // 不存在 → 运行期错误

        if (a.has("--json")) {
            out << VersionStore::to_json(s) << "\n";
            return kExitOk;
        }
        out << "key:           " << s.key << "\n";
        out << "version:       " << s.version << "\n";
        out << "parentVersion: " << s.parentVersion << "\n";
        out << "typeId:        " << s.typeId << "\n";
        out << "className:     " << s.className << "\n";
        out << "index:         " << s.index << "\n";
        if (!s.allowDrop.empty()) out << "allowDrop:     " << join_names(s.allowDrop) << "\n";
        if (!s.converts.empty()) {
            out << "converts:      ";
            bool first = true;
            for (auto const& [field, rule] : s.converts) {
                if (!first) out << ", ";
                out << field << "=" << rule;
                first = false;
            }
            out << "\n";
        }
        out << "fields:        " << s.fields.size() << "\n";
        print_fields_table(out, s.fields);
        return kExitOk;
    }

    if (sub == "diff") {
        Args a = parse_args("version diff", args, 2, {"--from", "--to"}, {});
        require_pos(a, "version diff", 1);
        std::uint32_t const from = parse_version_number(a.get("--from"));
        std::uint32_t const to   = parse_version_number(a.get("--to"));
        if (from == 0) throw UsageError("version diff: 必须提供 --from <version>（正整数）");
        if (to == 0) throw UsageError("version diff: 必须提供 --to <version>（正整数）");

        VersionSnapshot sf = store.load(a.pos[0], from);
        VersionSnapshot st = store.load(a.pos[0], to);
        out << a.pos[0] << " 版本 " << from << " -> " << to << " 的字段差异:\n";
        print_diff(out, diff_fields(sf.fields, st.fields), false);
        return kExitOk;
    }

    if (sub == "preview") {
        Args a = parse_args("version preview", args, 2, {"--from", "--to"}, {});
        require_pos(a, "version preview", 1);
        std::uint32_t const from = parse_version_number(a.get("--from"));
        if (from == 0) throw UsageError("version preview: 必须提供 --from <version>（正整数）");
        if (a.has_opt("--to")) {
            out << "提示: --to 被忽略（preview 对比「已发布版本 " << from << "」与当前工作字段）\n";
        }

        VersionSnapshot s   = store.load(a.pos[0], from);
        TypeRecord      rec = load_required(core, a.pos[0]);
        out << "对比: " << rec.key << " 已发布版本 " << from << " -> 当前工作字段（未发布）\n";

        FieldDiff d = diff_fields(s.fields, rec.fields);
        print_diff(out, d, true);
        if (d.empty()) {
            out << "当前工作字段与版本 " << from << " 一致。\n";
            return kExitOk;
        }
        if (!d.removed.empty()) {
            std::vector<std::string> flags;
            for (auto const& n : d.removed) flags.push_back(n);
            out << "发布时需要: --allow-drop " << join_names(flags) << "\n";
        }
        std::vector<std::string> needConv;
        for (auto const& r : d.retyped) {
            if (!is_builtin_safe_convert(r.from, r.to)) needConv.push_back(r.name + "=<Rule>");
        }
        if (!needConv.empty()) out << "发布时需要: --convert " << join_names(needConv) << "\n";
        out << "提示: 下一个可用版本号: " << (store.latest(rec.key) + 1) << "\n";
        return kExitOk;
    }

    if (sub == "publish") {
        Args a = parse_args("version publish", args, 2, {"--version", "--allow-drop", "--convert"},
                            {"--dry-run"});
        require_pos(a, "version publish", 1);
        std::uint32_t const n = parse_version_number(a.get("--version"));
        if (n == 0) {
            throw UsageError("version publish: 必须提供 --version <正整数>");
        }

        // --allow-drop <F>...：字段名列表
        std::vector<std::string> drops;
        for (auto const& d : a.all("--allow-drop")) {
            if (d.empty()) throw UsageError("version publish: --allow-drop 需要字段名");
            if (std::find(drops.begin(), drops.end(), d) == drops.end()) drops.push_back(d);
        }

        // --convert <F>=<Rule>...
        std::map<std::string, std::string> convs;
        for (auto const& s : a.all("--convert")) {
            auto eq = s.find('=');
            if (eq == std::string::npos || eq == 0 || eq + 1 >= s.size()) {
                throw UsageError("version publish: --convert 需要 <field>=<Rule>，收到 \"" + s + "\"");
            }
            std::string const field = s.substr(0, eq);
            std::string const rule  = s.substr(eq + 1);
            if (!is_rule_name(rule)) {
                throw UsageError("version publish: --convert 规则名非法 \"" + rule +
                                 "\"（只允许字母、数字、_ . : -）");
            }
            if (convs.count(field)) {
                throw UsageError("version publish: --convert 重复声明字段 \"" + field + "\"");
            }
            convs[field] = rule;
        }

        TypeRecord rec = load_required(core, a.pos[0]);
        if (rec.status == TypeStatus::Deleted) {
            throw RegistryError(ErrorCode::ChangeRejected,
                                "类型已删除（墓碑）: " + rec.key + "，不可发布新版本");
        }

        // ---- 校验规则 1/2：版本号连续、父版本存在 ----
        if (store.exists(rec.key, n)) {
            throw RegistryError(ErrorCode::VersionConflict,
                                "版本已存在，拒绝覆盖: " + rec.key + " 版本 " +
                                    std::to_string(n));
        }
        std::uint32_t const latest = store.latest(rec.key);
        std::uint32_t       parent = 0;
        if (latest == 0) {
            // 首次发布：TypeRecord::currentVersion 默认是 1，所以这里只看「有没有快照」判断首次
            if (n != 1) {
                throw RegistryError(ErrorCode::VersionConflict,
                                    "首次发布的版本号必须是 1（该类型还没有任何已发布快照），收到 " +
                                        std::to_string(n));
            }
        } else {
            if (rec.currentVersion != latest) {
                throw RegistryError(ErrorCode::VersionConflict,
                                    "currentVersion=" + std::to_string(rec.currentVersion) +
                                        " 与最新快照版本 " + std::to_string(latest) +
                                        " 不一致，先修正登记表（sp-type check 会报出来）");
            }
            if (n != latest + 1) {
                throw RegistryError(ErrorCode::VersionConflict,
                                    "版本号必须连续：最新已发布 " + std::to_string(latest) +
                                        "，下一个只能是 " + std::to_string(latest + 1) +
                                        "（不允许跳号），收到 " + std::to_string(n));
            }
            parent = latest;
        }
        if (parent != 0 && !store.exists(rec.key, parent)) {
            throw RegistryError(ErrorCode::VersionConflict,
                                "父版本不存在: " + rec.key + " 版本 " + std::to_string(parent));
        }

        std::vector<FieldRecord> baseFields;
        if (parent != 0) baseFields = store.load(rec.key, parent).fields;
        FieldDiff d = diff_fields(baseFields, rec.fields);

        // ---- 校验规则 3：删除字段必须全部声明 --allow-drop ----
        std::vector<std::string> missingDrop;
        for (auto const& name : d.removed) {
            if (std::find(drops.begin(), drops.end(), name) == drops.end()) missingDrop.push_back(name);
        }
        if (!missingDrop.empty()) {
            throw RegistryError(ErrorCode::ChangeRejected,
                                "以下字段被删除但未声明 --allow-drop: " + join_names(missingDrop));
        }

        // ---- 校验规则 4：类型变化必须有内置安全转换或 --convert ----
        std::vector<std::string> needConvert;
        for (auto const& r : d.retyped) {
            if (!is_builtin_safe_convert(r.from, r.to) && !convs.count(r.name)) {
                needConvert.push_back(r.name + " (" + r.from + " -> " + r.to + ")");
            }
        }
        if (!needConvert.empty()) {
            throw RegistryError(ErrorCode::ChangeRejected, "以下字段类型变化需要 --convert <field>=<Rule>: " +
                                     join_names(needConvert));
        }

        // ---- 校验规则 5：声明了但没发生对应变化 → 只警告 ----
        for (auto const& name : drops) {
            if (std::find(d.removed.begin(), d.removed.end(), name) == d.removed.end()) {
                out << "警告: --allow-drop " << name << " 未对应任何被删字段（忽略）\n";
            }
        }
        for (auto const& [field, rule] : convs) {
            bool used = false;
            for (auto const& r : d.retyped) {
                if (r.name == field && !is_builtin_safe_convert(r.from, r.to)) used = true;
            }
            if (!used) {
                out << "警告: --convert " << field << "=" << rule
                    << " 未对应任何需要转换的字段类型变化（忽略）\n";
            }
        }

        // ---- 冻结快照 + 更新 currentVersion ----
        rec.currentVersion   = n;
        VersionSnapshot snap = VersionStore::snapshot_of(rec, parent, latest + 1, drops, convs);
        // T-31：dry-run 走同一套 check_save 预览，但不写快照、不更新登记表
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将发布 " << rec.key << " 版本 " << n << "（parentVersion " << parent
                << "，index " << snap.index << "，字段 " << rec.fields.size() << "）\n";
            return kExitOk;
        }
        // shortcut: 先写快照再写登记表。登记表写失败会停在「快照 > currentVersion」，check 能报出来，
        //           人工把 currentVersion 改成 N 即可；反过来先写登记表会丢历史，不可接受。
        store.append(snap);
        save_or_throw(core, rec);

        out << "已发布 " << rec.key << " 版本 " << n << "（parentVersion " << parent << "，index "
            << snap.index << "，字段 " << rec.fields.size() << "）\n";
        if (!d.added.empty()) out << "  新增字段（迁移时填默认值）: " << join_names(d.added) << "\n";
        if (!d.removed.empty()) out << "  删除字段（已 allow-drop）: " << join_names(d.removed) << "\n";
        for (auto const& r : d.retyped) {
            out << "  类型变化: " << r.name << " " << r.from << " -> " << r.to
                << (is_builtin_safe_convert(r.from, r.to)
                        ? "（内置安全转换）"
                        : "（" + convs.at(r.name) + "）")
                << "\n";
        }
        for (auto const& r : d.renamed) {
            out << "  改名候选: " << r.from << " -> " << r.to << "\n";
        }
        out << "提示: 执行 sp-type render 更新生成物\n";
        return kExitOk;
    }

    throw UsageError("version: 未知子命令 \"" + sub + "\"（list | show | diff | preview | publish）");
}

// ---------------- T-20：保护策略（protect set / show） ----------------

int cmd_protect(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    if (args.size() < 2) {
        throw UsageError("protect: 缺少子命令（set | show），见 sp-type protect --help");
    }
    std::string const sub = args[1];

    if (sub == "show") {
        Args a = parse_args("protect show", args, 2, {}, {});
        require_pos(a, "protect show", 1);
        TypeRecord rec = load_required(core, a.pos[0]);

        out << "key:        " << rec.key << "\n";
        out << "protection: " << to_string(rec.protection) << "\n";
        if (rec.fields.empty()) {
            out << "fields:     (无)\n";
            return kExitOk;
        }
        out << "fields:\n";
        for (auto const& f : rec.fields) {
            out << "  " << f.name << ": " << to_string(f.protection) << "\n";
        }
        return kExitOk;
    }

    if (sub == "propose") {
        Args a = parse_args("protect propose", args, 2,
                            {"--field", "--op", "--new", "--reason"}, {"--dry-run"});
        require_pos(a, "protect propose", 1);

        std::string const key = a.pos[0];
        std::string const op  = a.get("--op");
        if (op.empty()) {
            throw UsageError("protect propose: 必须提供 --op "
                             "<rename|remove|move|set-type|rename-class|delete>");
        }
        bool const fieldOp = op == "rename" || op == "remove" || op == "move" || op == "set-type";
        bool const needsNew = op == "rename" || op == "move" || op == "set-type" ||
                              op == "rename-class";
        if (!fieldOp && op != "rename-class" && op != "delete") {
            throw UsageError("protect propose: 未知的 --op \"" + op + "\"");
        }
        std::string const reason = a.get("--reason");
        if (reason.empty()) throw UsageError("protect propose: 必须提供 --reason <理由>");
        std::string const fieldName = a.get("--field");
        if (fieldOp && fieldName.empty()) {
            throw UsageError("protect propose: 操作 " + op + " 需要 --field <name>");
        }
        if (!fieldOp && a.has_opt("--field")) {
            throw UsageError("protect propose: 操作 " + op + " 不接受 --field");
        }
        if (needsNew && !a.has_opt("--new")) {
            throw UsageError("protect propose: 操作 " + op + " 需要 --new <值>");
        }

        TypeRecord rec  = load_required(core, key);
        ChangePlan plan = plan_change(rec, op, fieldName, a.get("--new"));
        if (plan.policy == Protection::Deny) {
            throw RegistryError(ErrorCode::ProtectionDenied,
                                "保护策略为 deny，不能提案（该变更一律禁止）: " + rec.key);
        }
        if (plan.policy == Protection::Allow) {
            throw UsageError("当前保护策略为 allow，无需批准（protect propose 只接受 ask）");
        }
        // T-31：dry-run 计算提案 id 与内容，不写 .proposals/
        if (a.has("--dry-run")) {
            std::string const id = change_fingerprint(plan);
            out << "将生成提案 " << id << "（dry-run 不写盘；批准：sp-type protect approve " << id
                << " --by <签署人>）\n";
            return kExitOk;
        }
        std::string const id = create_proposal(core.paths().registryDir, plan, reason);
        out << "已生成提案 " << id << "（等待批准：sp-type protect approve " << id
            << " --by <签署人>）\n";
        return kExitOk;
    }

    if (sub == "approve") {
        Args a = parse_args("protect approve", args, 2, {"--by"}, {"--dry-run"});
        require_pos(a, "protect approve", 1);
        std::string const by = a.get("--by");
        if (by.empty()) throw UsageError("protect approve: 必须提供 --by <签署人>");
        // T-31：dry-run 只校验提案状态（与 approve_proposal 同一判定），不改文件、不消费
        if (a.has("--dry-run")) {
            Proposal const p = load_proposal(core.paths().registryDir, a.pos[0]);
            if (p.status != "pending") {
                throw RegistryError(ErrorCode::ChangeRejected,
                                    "提案不是 pending，无法批准（当前状态: " + p.status + "）");
            }
            out << "将批准提案 " << a.pos[0] << "（签署人 " << by << "）\n";
            return kExitOk;
        }
        approve_proposal(core.paths().registryDir, a.pos[0], by);
        out << "已批准提案 " << a.pos[0] << "（签署人 " << by << "）\n";
        return kExitOk;
    }

    if (sub == "set") {
        Args a = parse_args("protect set", args, 2, {"--field"}, {"--dry-run"});
        require_pos(a, "protect set", 2);
        std::string const key   = a.pos[0];
        std::string const value = a.pos[1];

        Protection policy = Protection::Allow;
        try {
            policy = protection_from_string(value);
        } catch (std::exception const& e) {
            // 非法取值属参数错误 → 退出码 2
            throw UsageError(std::string("protect set: ") + e.what());
        }

        TypeRecord rec = load_editable(core, key);

        if (a.has_opt("--field")) {
            std::string const field = a.get("--field");
            int const         idx   = field_index(rec, field);
            if (idx < 0) {
                // 目标不存在是运行期错误 → 退出码 1（与类型不存在一致）
                throw RegistryError(ErrorCode::NotFound,
                                    "未找到字段: " + key + "." + field + "（sp-type field list " +
                                        key + " 查看）");
            }
            rec.fields[static_cast<std::size_t>(idx)].protection = policy;
        } else {
            rec.protection = policy;
        }

        // T-31：dry-run 只预览，不写登记、不更新签署
        if (a.has("--dry-run")) {
            preview_or_throw(core, rec);
            out << "将设置保护策略 " << rec.key;
            if (a.has_opt("--field")) out << "." << a.get("--field");
            out << " = " << to_string(policy) << "\n";
            return kExitOk;
        }

        // 复用唯一写入路径：Core 的 check_save 规则 + 原子写（写锁由 run_cli 持有）
        save_or_throw(core, rec);

        // T-21：策略变更成功后自动更新签署（signedBy = sp-type protect set），保证 check 绿。
        // 重新读取落盘记录，用规范化后的对象计算指纹（字段 objectId 可能在此刻补齐）。
        auto reloaded = core.get_type(rec.key);
        if (!reloaded.ok()) throw_error(reloaded.error);
        sign_type(core.paths().registryDir, reloaded.value, "sp-type protect set");

        out << "已设置保护策略 " << rec.key;
        if (a.has_opt("--field")) out << "." << a.get("--field");
        out << " = " << to_string(policy) << "\n";
        return kExitOk;
    }

    throw UsageError("protect: 未知子命令 \"" + sub + "\"（set | show | propose | approve）");
}

// ---------------- T-21：全量重签保护策略 ----------------

int cmd_ratify(std::vector<std::string> const& args, CoreApi const& core, std::ostream& out) {
    Args a = parse_args("ratify", args, 1, {"--by", "--reason"}, {"--dry-run"});
    if (!a.pos.empty()) throw UsageError("ratify: 多余的参数 \"" + a.pos[0] + "\"");
    std::string const by = a.get("--by");
    if (by.empty()) throw UsageError("ratify: 必须提供 --by <签署人>");

    auto recs = core.load_all_types();
    if (!recs.ok()) throw_error(recs.error);

    // T-31：dry-run 只报告将签署的数量，不读改写签署文件
    if (a.has("--dry-run")) {
        out << "将签署 " << recs.value.size() << " 个类型到 registry/policy-signatures.json\n";
        return kExitOk;
    }

    SignatureStore store = load_signatures(core.paths().registryDir);
    if (store.corrupt) store = SignatureStore{};   // 损坏文件按「空」重建

    std::string const now = now_iso8601();
    for (auto const& rec : recs.value) {
        SignatureEntry e;
        e.fingerprint = type_policy_fingerprint(rec);
        e.signedBy    = by;
        e.signedAt    = now;
        store.entries[rec.key] = e;
    }
    save_signatures(core.paths().registryDir, store);

    out << "已签署 " << recs.value.size() << " 个类型到 registry/policy-signatures.json\n";
    return kExitOk;
}

/*
    T-30：错误码的 JSON 文本。

    任务书 §2.4 / §4 的验收示例使用 CamelCase（InvalidArgument / NotFound / CheckFailed），
    而 to_string() 输出的是 SNAKE_CASE（INVALID_ARGUMENT / NOT_FOUND）。
    这里把 to_string 的结果按「下划线分段、首字母大写」转成枚举名形式，
    既复用唯一码表，又满足对外契约的写法。
*/
std::string json_error_code(ErrorCode c) {
    std::string const src = to_string(c);
    std::string       dst;
    bool              upper = true;
    for (char ch : src) {
        if (ch == '_') {
            upper = true;
            continue;
        }
        if (upper) {
            dst += ch;
            upper = false;
        } else {
            dst += static_cast<char>(ch - 'A' + 'a');
        }
    }
    return dst;
}

// 统一的 JSON 错误出口：单行对象，字段固定为 ok/code/message/hint
void write_json_error(std::ostream& out, std::string const& code, std::string const& message) {
    js::JsonVal o;
    o["ok"]      = js::JsonVal(false);
    o["code"]    = js::JsonVal(code);
    o["message"] = js::JsonVal(message);
    o["hint"]    = js::JsonVal("");
    out << o.dump() << "\n";
}

/*
    T-30 修复：非异常失败（命令直接 return 非 0）时，把被丢弃流里的业务输出
    提炼成可读 message。取前 maxLines 个非空行（去首尾空白），空格连接，
    并截断到 maxChars，避免超长日志撑爆 JSON。
*/
std::string first_lines_summary(std::string const& text, std::size_t maxLines,
                                std::size_t maxChars) {
    std::istringstream in(text);
    std::string        line;
    std::string        result;
    std::size_t        taken = 0;
    auto trim = [](std::string const& s) {
        std::size_t b = 0;
        std::size_t e = s.size();
        while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
        while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
        return s.substr(b, e - b);
    };
    while (taken < maxLines && std::getline(in, line)) {
        std::string const t = trim(line);
        if (t.empty()) continue;
        if (!result.empty()) result += ' ';
        result += t;
        ++taken;
    }
    if (result.size() > maxChars) result.resize(maxChars);
    return result;
}

} // namespace

int run_cli(std::vector<std::string> const& args, fs::path const& root,
            std::ostream& out, std::ostream& err) {
    /*
        T-30：全局 --json。

        - 出现即 jsonMode；可放在任意位置（含命令前）。
        - 原生 JSON 命令（list / show / field list / version show）保持原样：
          --json 仍交给命令实现自己处理，输出不变。
        - 其他命令：剥离 --json，用丢弃流执行业务，成功输出一行 JSON 摘要；
          失败（异常或非 0 返回）输出一行 JSON 错误。
        - --help / --version 不进入 JSON 包装。
    */
    bool const jsonMode = has_any_flag(args, "--json");

    std::vector<std::string> probe;
    probe.reserve(args.size());
    for (auto const& a : args) {
        if (a != "--json") probe.push_back(a);
    }

    std::string const cmd0 = probe.empty() ? std::string() : probe[0];
    std::string const sub0 = probe.size() > 1 ? probe[1] : std::string();

    bool const nativeJson = cmd0 == "list" || cmd0 == "show" ||
                            (cmd0 == "field" && sub0 == "list") ||
                            (cmd0 == "version" && sub0 == "show");
    bool const checkCmd = cmd0 == "check";
    bool const wantsHelp = has_any_flag(args, "--help") || has_any_flag(args, "-h") ||
                           cmd0 == "--help" || cmd0 == "-h" || cmd0 == "help";
    bool const wantsVersion = cmd0 == "--version";
    bool const wrapper = jsonMode && !probe.empty() && !nativeJson && !checkCmd &&
                         !wantsHelp && !wantsVersion;

    // 原生命令必须看到 --json 才能输出 JSON；包装命令则必须看不到它（否则参数解析报未知选项）
    std::vector<std::string> effArgs = probe;
    if (jsonMode && nativeJson) effArgs.push_back("--json");

    std::ostringstream discard;
    std::ostream*      cmdOut = wrapper ? &discard : &out;

    try {
        if (effArgs.empty()) {
            print_help(out);
            return kExitUsage;
        }

        std::string const cmd = effArgs[0];
        if (cmd == "--help" || cmd == "-h" || cmd == "help") {
            print_help(out);
            return kExitOk;
        }
        if (cmd == "--version") {
            out << "sp-type " << kCliVersion << "\n";
            return kExitOk;
        }

        // 子命令级 --help：分组命令按子命令取帮助文本
        std::string help_target = cmd;
        if ((cmd == "config" || cmd == "allocator" || cmd == "field" || cmd == "version" ||
             cmd == "protect") &&
            effArgs.size() > 1 && effArgs[1].size() > 0 && effArgs[1][0] != '-') {
            help_target = cmd + " " + effArgs[1];
        }
        if (has_any_flag(effArgs, "--help") || has_any_flag(effArgs, "-h")) {
            print_command_help(help_target, out);
            return kExitOk;
        }

        /*
            T-13：写命令在分发前获取跨进程写锁，并持有到命令返回。

            单机多进程可靠；跨主机共享写不承诺（SMB/NFS 的锁语义不在保证范围）。
            读命令不加锁：原子写保证读到的必然是「旧的完整内容」或「新的完整内容」。

            为什么加在命令层而不是 Core 内部：CoreApi 会被 GUI 复用，Core 自己再加锁会
            与 CLI 的双重加锁冲突（同进程自锁超时）。**未来 GUI 的写路径必须在命令/操作层
            同样持有 WorkspacePaths::lockFile。**
        */
        std::unique_ptr<FileLock> writeLock;
        if (is_write_command(effArgs)) {
            std::error_code lec;
            // init 时 registry/ 可能还不存在：加锁前先建目录（失败按 IO 错误报出）
            fs::create_directories(root / "registry", lec);
            if (lec) {
                throw RegistryError(ErrorCode::IoError,
                                    "创建 registry 目录失败: " + (root / "registry").string() + " (" +
                                        lec.message() + ")");
            }
            writeLock = std::make_unique<FileLock>(root / "registry" / ".lock");
        }

        // T-10：Core API 只在真正需要工作区的命令前构造（--help / 未知命令不碰磁盘，
        // 保持改造前「help 不因 config.json 损坏而失败」的行为）。
        bool unknownCommand = false;
        auto dispatch = [&]() -> int {
            if (cmd == "init") {
                CoreApi core(root);
                return cmd_init(core, *cmdOut, has_any_flag(effArgs, "--dry-run"));
            }
            if (cmd == "check") {
                CoreApi core(root);
                return cmd_check(core, out, jsonMode);
            }
            if (cmd == "export-meta") {
                CoreApi core(root);
                return cmd_export_meta(effArgs, core, *cmdOut);
            }
            if (cmd == "migrate") {
                // migrate 需要非 const Core（内部写盘）；dry-run 时也走同一入口，由 apply=false 关闭写入
                CoreApi core(root);
                return cmd_migrate(effArgs, core, *cmdOut);
            }
            if (cmd == "render") {
                CoreApi core(root);
                return cmd_render(core, *cmdOut, has_any_flag(effArgs, "--dry-run"));
            }
            if (cmd == "config") {
                CoreApi core(root);
                return cmd_config(effArgs, core, *cmdOut);
            }
            if (cmd == "allocator") {
                CoreApi core(root);
                return cmd_allocator(effArgs, core, *cmdOut);
            }
            if (cmd == "add") {
                CoreApi core(root);
                return cmd_add(effArgs, core, *cmdOut);
            }
            if (cmd == "list") {
                CoreApi core(root);
                return cmd_list(effArgs, core, *cmdOut);
            }
            if (cmd == "show") {
                CoreApi core(root);
                return cmd_show(effArgs, core, *cmdOut);
            }
            if (cmd == "rename") {
                CoreApi core(root);
                return cmd_rename(effArgs, core, *cmdOut);
            }
            if (cmd == "delete") {
                CoreApi core(root);
                return cmd_delete(effArgs, core, *cmdOut);
            }
            if (cmd == "field") {
                CoreApi core(root);
                return cmd_field(effArgs, core, *cmdOut);
            }
            if (cmd == "version") {
                CoreApi core(root);
                return cmd_version(effArgs, core, *cmdOut);
            }
            if (cmd == "protect") {
                CoreApi core(root);
                return cmd_protect(effArgs, core, *cmdOut);
            }
            if (cmd == "ratify") {
                CoreApi core(root);
                return cmd_ratify(effArgs, core, *cmdOut);
            }

            // JSON 包装模式下错误由下面统一输出，避免 stdout 夹杂既有中文文本
            unknownCommand = true;
            if (!wrapper) {
                err << "sp-type: 未知命令 \"" << cmd << "\"（sp-type --help 查看命令列表）\n";
            }
            return kExitUsage;
        };

        int const rc = dispatch();
        /*
            T-31：文本模式下 dry-run 成功时在输出末尾追加统一标记。
            migrate 由命令自身输出该标记（保持 T-12 既有文本），这里不重复。
            JSON 模式由 wrapper 输出 dryRun 字段，不追加中文文本。
        */
        if (rc == kExitOk && !jsonMode && cmd0 != "migrate" &&
            has_any_flag(effArgs, "--dry-run")) {
            out << "（dry-run，未写盘）\n";
        }
        if (wrapper) {
            if (rc == kExitOk) {
                js::JsonVal o;
                o["ok"]      = js::JsonVal(true);
                o["command"] = js::JsonVal(cmd0);
                o["changed"] = js::JsonVal(is_write_command(effArgs));
                o["dryRun"]  = js::JsonVal(has_any_flag(effArgs, "--dry-run"));
                out << o.dump() << "\n";
            } else if (unknownCommand) {
                write_json_error(out, "InvalidArgument",
                                 "未知命令 \"" + cmd0 + "\"（sp-type --help 查看命令列表）");
            } else {
                /*
                    T-30 修复：非异常失败（如 migrate 预检失败）此前把业务输出丢进
                    丢弃流，导致 message 为空、code 为 Unknown。这里把前几行提炼进
                    message，code 统一为 CommandFailed，退出码保持命令原值。
                */
                std::string msg = first_lines_summary(discard.str(), 3, 2000);
                if (msg.empty()) msg = "命令失败（退出码 " + std::to_string(rc) + "）";
                write_json_error(out, "CommandFailed", msg);
            }
        }
        return rc;
    } catch (UsageError const& e) {
        if (jsonMode) {
            write_json_error(out, json_error_code(e.code), e.what());
            return is_usage_error(e.code) ? kExitUsage : kExitError;
        }
        err << "sp-type: " << e.what() << "\n";
        // 参数解析错误携带的码目前恒为 InvalidArgument（= kExitUsage），
        // 这里仍走同一条映射，避免将来细分码时漏改这一处。
        return is_usage_error(e.code) ? kExitUsage : kExitError;
    } catch (RegistryError const& e) {
        if (jsonMode) {
            write_json_error(out, json_error_code(e.code()), e.what());
            return is_usage_error(e.code()) ? kExitUsage : kExitError;
        }
        if (is_usage_error(e.code())) {
            // 只有「参数/用法」类才走 2；Core 目前不会产生这类（参数在 CLI 层就拦下了），
            // 保留该分支是为了让码表与退出码的对应关系在这里一处可见。
            err << "sp-type: " << e.what() << "\n";
            return kExitUsage;
        }
        err << "sp-type: 错误: " << e.what() << "\n";
        return kExitError;
    } catch (std::exception const& e) {
        if (jsonMode) {
            write_json_error(out, "Unknown", e.what());
            return kExitError;
        }
        err << "sp-type: 错误: " << e.what() << "\n";
        return kExitError;
    }
}

} // namespace sp_type

// 测试自带 main 时用 SP_TYPE_CLI_NO_MAIN 关掉这里，从而复用同一份命令实现（不必复制代码）。
#ifndef SP_TYPE_CLI_NO_MAIN
int main(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);

    // 命令里的相对路径（registry/、generated/）都相对当前工作目录解析
    std::error_code ec;
    std::filesystem::path root = std::filesystem::current_path(ec);
    if (ec) {
        std::cerr << "sp-type: 无法获取当前工作目录: " << ec.message() << "\n";
        return sp_type::kExitError;
    }
    return sp_type::run_cli(args, root, std::cout, std::cerr);
}
#endif
