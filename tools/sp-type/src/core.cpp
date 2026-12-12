// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type Core API 实现（T-10）

    设计要点（对应任务书「需要特别警惕的点」）：

    1. **校验规则不复制**。本文件里没有任何一条登记规则的判断逻辑：记录级、跨记录级、
       写入前身份检查全部来自 registry.cpp（validate_record / validate_records /
       Registry::check_save）。Core 只做「把异常变成返回值」和「组织调用顺序」。

    2. **to_json 只有一份**。改造前 registry.cpp:92 与 main.cpp:209 各有一份等价实现，
       现在合并为 registry.hpp 的 type_record_to_json()：登记文件落盘与 CLI --json
       输出走同一个函数，T-11 加 objectId 时不会漏改。

    3. **指纹只做检测，不做加锁**。这一层只回答「你基于的状态还是不是最新的」，
       不会阻止两个进程同时读。真正的互斥与原子写属 T-13。

    日志：Core 的日志默认**不输出**（见 debug_log 的说明），因为「对外行为零变化」
    要求同一命令的 stderr 逐字节不变；需要排查时设置环境变量 SP_TYPE_DEBUG=1。
*/

#include "sp_type/core.hpp"

#include "sp_type/allocator.hpp"
#include "sp_type/io_util.hpp"

#include "stream-punk/StreamPunkJson.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace sp_type {
namespace {

namespace js = sp;

// ---------------- 日志 ----------------

/*
    Core 层日志默认静默。

    为什么不像 registry.cpp 那样无条件写 std::cerr：T-10 的硬性验收是「同一命令的
    stdout/stderr 与退出码与改造前完全一致」。registry 的 log() 是改造前就有的行为，
    必须原样保留；但 Core 是新增层，它多写的每一行都会改变 stderr。
    因此默认关闭，排查时用 SP_TYPE_DEBUG=1 打开。

    shortcut: 没接项目统一的日志设施（本项目当前没有），只用环境变量开关；
              接入正式日志系统时替换这一个函数即可。
*/
bool debug_enabled() {
    static bool const on = [] {
        char const* v = std::getenv("SP_TYPE_DEBUG");
        return v != nullptr && v[0] != '\0' && std::string(v) != "0";
    }();
    return on;
}

void debug_log(std::string const& msg) {
    if (!debug_enabled()) return;
    std::cerr << "[sp-type:core] " << msg << "\n";
}

// ---------------- 指纹辅助 ----------------

// FNV-1a 64：短、无依赖、对「小文件内容变化」足够敏感（不是密码学哈希，
// 用途只是发现「状态变了」，不需要抗碰撞强度）。
constexpr std::uint64_t kFnvOffset = 1469598103934665603ull;
constexpr std::uint64_t kFnvPrime  = 1099511628211ull;

void mix(std::uint64_t& h, void const* data, std::size_t n) {
    auto const* p = static_cast<unsigned char const*>(data);
    for (std::size_t i = 0; i < n; ++i) {
        h ^= static_cast<std::uint64_t>(p[i]);
        h *= kFnvPrime;
    }
}

void mix_str(std::uint64_t& h, std::string const& s) {
    // 混入长度，避免 "ab"+"c" 与 "a"+"bc" 撞成同一指纹
    std::uint64_t const n = s.size();
    mix(h, &n, sizeof(n));
    mix(h, s.data(), s.size());
}

std::string hex64(std::uint64_t v) {
    static char const* digits = "0123456789abcdef";
    std::string        s(16, '0');
    for (int i = 15; i >= 0; --i) {
        s[static_cast<std::size_t>(i)] = digits[v & 0xFull];
        v >>= 4;
    }
    return s;
}

// 读一个文件；失败返回 false（指纹是尽力而为的诊断信息，读不到就不参与哈希）
bool read_text_quiet(fs::path const& p, std::string& dst) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    dst = ss.str();
    return true;
}

// LocalAllocator 的高水位文件位置：<typesDir 父目录>/ids.json，没有父目录时退回 typesDir。
// 必须与 allocator_local.cpp 的 ids_file_for() 保持一致，否则指纹会漏掉高水位的变化。
fs::path ids_file_for(fs::path const& typesDir) {
    fs::path parent = typesDir.parent_path();
    return (parent.empty() ? typesDir : parent) / "ids.json";
}

} // namespace

// ============================ 路径与配置 ============================

WorkspacePaths paths_for(fs::path const& root, RegistryConfig const& cfg) {
    WorkspacePaths p;
    p.root         = root;
    p.registryDir  = root / "registry";
    // cfg 里的路径若是绝对路径，fs::path 的 operator/ 会丢弃 root，这里保持原样即可
    p.typesDir     = root / cfg.typesDir;
    p.versionsDir  = p.registryDir / "versions";
    p.generatedDir = root / cfg.generatedDir;
    p.configFile   = p.registryDir / "config.json";
    p.idsFile      = ids_file_for(p.typesDir);
    p.lockFile     = p.registryDir / ".lock";   // T-13：写命令的跨进程互斥文件（只创建不删除）
    return p;
}

namespace {

std::string json_string(js::JsonVal const& o, char const* k, std::string const& def) {
    js::JsonVal const& v = o[k];
    return v.type == js::JsonVal::String ? v.strVal : def;
}

} // namespace

RegistryConfig load_config(fs::path const& root) {
    RegistryConfig cfg;
    fs::path       p = root / "registry" / "config.json";
    std::error_code ec;
    if (!fs::exists(p, ec)) return cfg;

    std::ifstream in(p, std::ios::binary);
    if (!in) throw RegistryError(ErrorCode::IoError, "无法读取配置: " + p.string());
    std::ostringstream ss;
    ss << in.rdbuf();

    js::JsonVal j;
    try {
        j = js::JsonVal::parse(ss.str());
    } catch (std::exception const& e) {
        throw RegistryError(ErrorCode::IoError,
                            "配置 JSON 解析失败: " + p.string() + " (" + e.what() + ")");
    }
    if (j.type != js::JsonVal::Object) {
        throw RegistryError(ErrorCode::IoError, "配置顶层不是 JSON 对象: " + p.string());
    }
    cfg.allocator    = json_string(j, "allocator", cfg.allocator);
    cfg.serviceUrl   = json_string(j, "serviceUrl", cfg.serviceUrl);
    cfg.typesDir     = json_string(j, "typesDir", cfg.typesDir);
    cfg.generatedDir = json_string(j, "generatedDir", cfg.generatedDir);
    debug_log("已读取配置 " + p.string() + "（allocator=" + cfg.allocator + "）");
    return cfg;
}

void save_config(fs::path const& root, RegistryConfig const& cfg) {
    WorkspacePaths  p = paths_for(root, cfg);
    std::error_code ec;
    fs::create_directories(p.registryDir, ec);
    if (ec) {
        throw RegistryError(ErrorCode::IoError, "创建配置目录失败: " + p.registryDir.string());
    }

    js::JsonVal o;
    o["allocator"]    = js::JsonVal(cfg.allocator);
    o["serviceUrl"]   = js::JsonVal(cfg.serviceUrl);
    o["typesDir"]     = js::JsonVal(cfg.typesDir);
    o["generatedDir"] = js::JsonVal(cfg.generatedDir);

    /*
        T-13：原子替换写（临时文件 → flush/close 检查 → 回读 JSON 自检 → rename 覆盖）。
        失败抛 IoRetryable 且原 config.json 保持不变，绝不留下半截配置。
    */
    atomic_write_file(p.configFile, o.dump(2) + "\n", AtomicVerify::JsonParse);
    debug_log("已写入配置 " + p.configFile.string());
}

// ============================ 生成物文件名 ============================

namespace {

bool ends_with_suffix(std::string const& n, std::string const& suf) {
    // n.size() > suf.size()：要求存在非空的 <key> 前缀，裸 ".fields.inc" 不算生成物
    return n.size() > suf.size() && n.compare(n.size() - suf.size(), suf.size(), suf) == 0;
}

} // namespace

bool is_generated_file_name(std::string const& n) {
    return n == "registry.gen.hpp" ||
           ends_with_suffix(n, ".fields.inc") ||     // 计划 §7.1 字段片段
           ends_with_suffix(n, ".typeid.inc") ||     // 契约 C2/C7 TypeID_t 特化
           ends_with_suffix(n, ".typedesc.inc");     // 契约 C2/C7 TypeDesc 特化
}

std::vector<std::string> list_generated_names(fs::path const& generatedDir) {
    std::vector<std::string> names;
    std::error_code          ec;
    if (!fs::is_directory(generatedDir, ec)) return names;
    for (auto const& e : fs::directory_iterator(generatedDir, ec)) {
        if (!e.is_regular_file()) continue;
        std::string n = e.path().filename().string();
        if (is_generated_file_name(n)) names.push_back(n);
    }
    std::sort(names.begin(), names.end());
    return names;
}

// ============================ CoreApi ============================

CoreApi::CoreApi(fs::path root)
    : root_(std::move(root)), cfg_(load_config(root_)), paths_(paths_for(root_, cfg_)),
      registry_(paths_.typesDir) {
    debug_log("CoreApi 初始化：root=" + root_.string() + "，typesDir=" + paths_.typesDir.string());
}

// ---------------- 读取 ----------------

Result<std::vector<TypeRecord>> CoreApi::load_all_types() const {
    try {
        auto recs = registry_.load_all();
        debug_log("读取登记表：" + std::to_string(recs.size()) + " 条");
        return Result<std::vector<TypeRecord>>::success(std::move(recs));
    } catch (RegistryError const& e) {
        return Result<std::vector<TypeRecord>>::failure(e.code(), e.what());
    } catch (std::exception const& e) {
        return Result<std::vector<TypeRecord>>::failure(ErrorCode::IoError, e.what());
    }
}

Result<std::vector<TypeRecord>> CoreApi::list_types(StatusFilter filter) const {
    auto all = load_all_types();
    if (!all.ok()) return all;

    std::vector<TypeRecord> picked;
    for (auto& r : all.value) {
        bool const alive = r.status == TypeStatus::Active;
        if (filter == StatusFilter::Active && !alive) continue;
        if (filter == StatusFilter::Deleted && alive) continue;
        picked.push_back(std::move(r));
    }
    return Result<std::vector<TypeRecord>>::success(std::move(picked));
}

Result<TypeRecord> CoreApi::get_type(std::string const& key) const {
    fs::path        p = registry_.path_for(key);
    std::error_code ec;
    if (!fs::exists(p, ec)) {
        return Result<TypeRecord>::failure(ErrorCode::NotFound, "未找到类型: " + key,
                                           "sp-type list 查看已登记的类型");
    }
    try {
        return Result<TypeRecord>::success(load_type_file(p));
    } catch (RegistryError const& e) {
        return Result<TypeRecord>::failure(e.code(), e.what());
    } catch (std::exception const& e) {
        return Result<TypeRecord>::failure(ErrorCode::IoError, e.what());
    }
}

Result<TypeRecord> CoreApi::get_editable_type(std::string const& key) const {
    auto r = get_type(key);
    if (!r.ok()) return r;
    if (r.value.status == TypeStatus::Deleted) {
        return Result<TypeRecord>::failure(ErrorCode::NotFound,
                                           "类型已删除（墓碑）: " + r.value.key + "，不可编辑字段",
                                           "墓碑类型的 typeId 永不复用，不能再改字段");
    }
    return r;
}

bool CoreApi::exists(std::string const& key) const {
    std::error_code ec;
    return fs::exists(registry_.path_for(key), ec);
}

// ---------------- 校验 ----------------

std::vector<ValidationError> CoreApi::validate_record(TypeRecord const& rec) const {
    // 直接复用 registry.cpp 的记录级实现，只补上「文件名」这个上下文
    return sp_type::validate_record(rec, rec.key + ".json");
}

std::vector<ValidationError> CoreApi::validate_registry() const {
    // 全量校验（含「文件名与 key 不一致」「key/typeId 全局重复」）只有一份实现
    return registry_.validate();
}

// ---------------- 状态指纹 ----------------

StateFingerprint CoreApi::fingerprint() const {
    std::uint64_t h = kFnvOffset;

    // 1) 类型登记文件：按文件名升序（Registry::files 已排序），混入「文件名 + 内容」
    std::error_code ec;
    std::vector<fs::path> files;
    if (fs::is_directory(paths_.typesDir, ec)) {
        for (auto const& e : fs::directory_iterator(paths_.typesDir, ec)) {
            if (!e.is_regular_file()) continue;
            if (e.path().extension() != ".json") continue;
            files.push_back(e.path());
        }
        std::sort(files.begin(), files.end());
    }
    if (ec) {
        // 扫不了目录就无法给出可信指纹：返回空指纹 = 不做并发检测，
        // 由真正的读写路径去报 IO 错误（避免把「目录没权限」误报成「状态冲突」）
        debug_log("指纹计算跳过：扫描登记目录失败 " + ec.message());
        return {};
    }
    for (auto const& f : files) {
        std::string text;
        if (!read_text_quiet(f, text)) continue;
        mix_str(h, f.filename().string());
        mix_str(h, text);
    }

    // 2) 分配器高水位：新增类型时它先于登记文件变化，因此必须参与指纹
    std::string ids;
    if (read_text_quiet(paths_.idsFile, ids)) {
        mix_str(h, "ids.json");
        mix_str(h, ids);
    }

    StateFingerprint fp;
    fp.value = hex64(h);
    debug_log("状态指纹 " + fp.value + "（" + std::to_string(files.size()) + " 个登记文件）");
    return fp;
}

// ---------------- 预览 / 提交 ----------------

ChangePreview CoreApi::preview_record(TypeRecord const& rec) const {
    ChangePreview out;
    out.targetFile = registry_.path_for(rec.key).string();
    out.is_new     = !exists(rec.key);
    out.fingerprint = fingerprint();
    try {
        out.errors = registry_.check_save(rec);
    } catch (RegistryError const& e) {
        // 无法判断是否可写（如已有文件损坏）：把它作为一条错误报出来，
        // 而不是让 preview 抛异常 —— 预览的语义就是「告诉我结果」。
        out.errors.push_back(ValidationError{rec.key + ".json", e.what(), e.code()});
    } catch (std::exception const& e) {
        out.errors.push_back(ValidationError{rec.key + ".json", e.what(), ErrorCode::IoError});
    }
    debug_log("预览 " + rec.key + "：" + (out.errors.empty() ? "可写入" : "会被拒绝") +
              "（" + out.targetFile + "）");
    return out;
}

CommitOutcome CoreApi::commit_record(TypeRecord const& rec, StateFingerprint const& expect) const {
    CommitOutcome out;
    out.targetFile = registry_.path_for(rec.key).string();

    // 乐观并发控制：只在调用方给了期望指纹时才检测。
    // 不给 = 沿用改造前的行为（CLI 目前就是这条路径，因此对外行为不变）。
    if (!expect.empty()) {
        StateFingerprint const now = fingerprint();
        if (now.value != expect.value) {
            out.error = Error{ErrorCode::FingerprintMismatch,
                              "状态已变化，拒绝写入: " + rec.key + "（期望指纹 " + expect.value +
                                  "，当前 " + now.value + "）",
                              "重新读取后再试；若确认要覆盖，请不带期望指纹提交"};
            out.fingerprint = now;
            debug_log("提交被拒（指纹不匹配）：" + rec.key);
            return out;
        }
    }

    try {
        registry_.save(rec);   // 规则检查 + 落盘，全部来自 registry.cpp
        out.changed     = true;
        out.fingerprint = fingerprint();
        debug_log("提交成功：" + rec.key + "（" + out.targetFile + "）");
    } catch (RegistryError const& e) {
        out.error = Error{e.code(), e.what(), std::string()};
        out.fingerprint = fingerprint();
        debug_log("提交失败：" + rec.key + " — " + e.what());
    } catch (std::exception const& e) {
        out.error = Error{ErrorCode::IoError, e.what(), std::string()};
        out.fingerprint = fingerprint();
        debug_log("提交失败（未知异常）：" + rec.key + " — " + e.what());
    }
    return out;
}

// ---------------- 分配器 ----------------

std::unique_ptr<IdAllocator> CoreApi::make_allocator() const {
    if (cfg_.allocator == "local") {
        return std::make_unique<LocalAllocator>(paths_.typesDir);
    }
    if (cfg_.allocator == "service") {
        if (cfg_.serviceUrl.empty()) {
            // 文本与改造前逐字一致（测试断言 contains(err, "service.url")）
            // 码用 ConfigInvalid 而不是 InvalidArgument：改造前这里是 std::runtime_error，
            // 对应用户可见的退出码 1；用 InvalidArgument 会把它改成 2，破坏既有约定。
            throw RegistryError(ErrorCode::ConfigInvalid,
                                "已选择 service 分配器但未设置服务地址；先执行 sp-type config set "
                                "service.url <url>");
        }
        // shortcut: 项目内没有 HTTP 客户端，T3 也不允许为它引入第三方依赖，所以 service 分支
        //           能完成配置但真正分配时明确失败。绝不静默退回本地分配——两个离线分支会撞 ID，
        //           而 typeId 永不复用。接入 T7 服务端后改成
        //           ServiceAllocator(cfg_.serviceUrl, transport) 即可。
        throw RegistryError(ErrorCode::ConfigInvalid,
                            "未提供 HTTP 传输实现，服务分配器不可用；请执行 sp-type config set "
                            "allocator local");
    }
    throw RegistryError(ErrorCode::ConfigInvalid,
                        "未知分配器 \"" + cfg_.allocator + "\"（只支持 local / service）");
}

// ---------------- 生成物 ----------------

Result<std::vector<GeneratedFile>> CoreApi::render_expected() const {
    auto recs = load_all_types();
    if (!recs.ok()) {
        return Result<std::vector<GeneratedFile>>::failure(recs.error.code, recs.error.message,
                                                           recs.error.hint);
    }
    // 纯函数：只依赖记录内容（契约 C5 的确定性），不落盘
    return Result<std::vector<GeneratedFile>>::success(render(recs.value));
}

std::vector<std::string> CoreApi::generated_names() const {
    return list_generated_names(paths_.generatedDir);
}

namespace {

// typesDir 下全部 *.json 的绝对路径，按文件名升序（迁移顺序必须确定）
std::vector<fs::path> sorted_type_json_files(fs::path const& dir) {
    std::vector<fs::path> files;
    std::error_code       ec;
    if (!fs::is_directory(dir, ec)) return files;
    for (auto const& e : fs::directory_iterator(dir, ec)) {
        if (!e.is_regular_file()) continue;
        if (e.path().extension() != ".json") continue;
        files.push_back(e.path());
    }
    if (ec) {
        throw RegistryError(ErrorCode::IoError, "扫描登记目录失败: " + ec.message());
    }
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace

// ---------------- 批量迁移（T-12） ----------------

MigrationReport CoreApi::migrate_types(bool apply) {
    MigrationReport rep;

    // 1) 全量预检：登记表本来就非法时不迁移（避免「洗白」），一个文件都不写
    rep.errors = registry_.validate();
    if (!rep.errors.empty()) {
        debug_log("迁移中止：预检发现 " + std::to_string(rep.errors.size()) + " 个问题");
        return rep;
    }
    rep.applied = apply;

    std::vector<fs::path> files;
    try {
        files = sorted_type_json_files(paths_.typesDir);
    } catch (RegistryError const& e) {
        rep.errors.push_back(ValidationError{paths_.typesDir.string(), e.what(), e.code()});
        return rep;
    }

    for (auto const& file : files) {
        std::string const name = file.filename().string();
        std::string const key  = file.stem().string();
        std::uint32_t     from = 0;
        try {
            from = read_schema_version(file);
        } catch (RegistryError const& e) {
            rep.errors.push_back(ValidationError{name, e.what(), e.code()});
            continue;
        } catch (std::exception const& e) {
            rep.errors.push_back(ValidationError{name, e.what(), ErrorCode::IoError});
            continue;
        }

        if (from == kSchemaVersion) {
            rep.entries.push_back(MigrationEntry{key, from, false});
            continue;
        }
        if (!is_readable_schema_version(from)) {
            // 正常情况下预检已拦下；保留兜底，避免预检口径变化后静默改写未知版本
            rep.errors.push_back(ValidationError{
                name, "不支持的 schemaVersion: " + std::to_string(from), ErrorCode::RecordInvalid});
            continue;
        }

        try {
            // load 已 normalize；save_type_file 落盘前再 normalize 一次，序列化只有一份实现
            TypeRecord rec = load_type_file(file);
            if (apply) save_type_file(file, rec);
            rep.entries.push_back(MigrationEntry{key, from, true});
            debug_log((apply ? "迁移 " : "将迁移 ") + key + "：" + std::to_string(from) + " -> " +
                      std::to_string(kSchemaVersion));
        } catch (RegistryError const& e) {
            rep.errors.push_back(ValidationError{name, e.what(), e.code()});
        } catch (std::exception const& e) {
            rep.errors.push_back(ValidationError{name, e.what(), ErrorCode::IoError});
        }
    }

    debug_log("迁移扫描完成：" + std::to_string(files.size()) + " 个文件，错误 " +
              std::to_string(rep.errors.size()) + " 个");
    return rep;
}

} // namespace sp_type
