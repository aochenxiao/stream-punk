// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T-11 前置项：sp-type **Core 层**单元测试
//
// 为什么需要这个文件：
//   T-10 交付了 Core API（core.hpp：preview / commit / fingerprint），但只靠 CLI 测试
//   间接覆盖 —— 而 CLI 走的是「不带期望指纹」的提交路径，因此
//     ① preview_record 不落盘、
//     ② fingerprint 会随内容变化、
//     ③ commit_record 携带过期指纹时返回 FingerprintMismatch（而不是抛异常）、
//     ④ 校验规则与 Registry::save() 同源
//   这四条**没有任何直接断言**。本文件把它们变成可执行的规格。
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（沿用 T1/T2/T3/T5 做法）。
// 它**只**使用 Core / Registry / Model 的公开 API，不碰 main.cpp（因此不需要
// SP_TYPE_CLI_NO_MAIN），也不引入 test/ 到 include 路径。

#include "sp_type/core.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/error_code.hpp"
#include "sp_type/model.hpp"
#include "sp_type/registry.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace sp_type;

// ============================== 最小断言框架 ==============================

static int g_checks = 0;
static int g_failed = 0;

static void report(bool ok, char const* expr, std::string const& what, int line) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::cerr << "  FAIL (line " << line << "): " << (what.empty() ? expr : what.c_str())
              << "   <- " << expr << "\n";
}

#define CHECK(expr) report((expr), #expr, "", __LINE__)
#define CHECK_MSG(expr, what) report((expr), #expr, (what), __LINE__)

// ============================== 临时工作区 ==============================

struct TempDir {
    fs::path p;

    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-core-" + std::to_string(std::random_device{}()) +
                                         "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }

    fs::path types_dir() const { return p / "registry" / "types"; }
    fs::path type_file(std::string const& key) const { return types_dir() / (key + ".json"); }
};

static std::string read_text(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static bool file_exists(fs::path const& p) {
    std::error_code ec;
    return fs::exists(p, ec);
}

// 一条合法记录（objectId 交给 normalize 派生，不手写）
static TypeRecord make_player() {
    TypeRecord r;
    r.key         = "player";
    r.typeId      = 1001;
    r.className   = "Player";
    r.sourceFile  = "include/game/Player.hpp";
    r.fields      = {
        FieldRecord{"name", "std::string", "\"\"", false},
        FieldRecord{"level", "i32", "0", false},
    };
    r.currentVersion = 1;
    return r;
}

// 为一条记录铺好登记文件（直接走低层 save_type_file，绕过 Core 的并发检测）
static void seed(CoreApi const& core, TypeRecord const& rec) {
    fs::create_directories(core.paths().typesDir);
    save_type_file(core.paths().typesDir / (rec.key + ".json"), rec);
}

// ============================== 用例 ==============================

// 1. preview_record 不落盘（这是 --dry-run 的语义基础）
static void test_preview_does_not_write() {
    std::cout << "[1] preview_record 不落盘\n";
    TempDir t;
    CoreApi core(t.p);

    TypeRecord rec = make_player();

    // 目录都不存在时预览也应该能给出结论（不是抛异常）
    ChangePreview beforeAnything = core.preview_record(rec);
    CHECK_MSG(!file_exists(t.type_file("player")), "预览后不得生成登记文件");
    CHECK_MSG(!file_exists(t.types_dir()), "预览不应创建登记目录");

    // 预览本身应该是「可写入」（记录合法、目录为空 → 无冲突）
    CHECK_MSG(beforeAnything.ok(),
              beforeAnything.ok()
                  ? ""
                  : ("合法记录预览应通过，实际: " + beforeAnything.errors[0].to_string()));
    CHECK_MSG(beforeAnything.is_new, "首次预览应标记为「会新建文件」");
    // 注意：登记目录尚不存在时 fingerprint() 返回空指纹 = 「不做并发检测」（设计如此，
    // 见 core.cpp 中「扫不了目录就无法给出可信指纹」）。因此这里不能断言非空，
    // 只断言预览本身给出了结论且不落盘。指纹非空的情形由 [2] 在目录已存在后覆盖。
    CHECK_MSG(beforeAnything.targetFile.size() > 0, "预览应给出目标文件路径（不依赖指纹是否为空）");
    CHECK_MSG(beforeAnything.targetFile.find("player.json") != std::string::npos,
              "预览应指出目标文件路径");

    // 反复预览仍然不落盘
    for (int i = 0; i < 3; ++i) (void)core.preview_record(rec);
    CHECK_MSG(!file_exists(t.type_file("player")), "多次预览同样不得落盘");
    CHECK_MSG(!file_exists(t.types_dir()), "多次预览不得创建目录");

    // 确认「预览不写」之后，commit 才写
    CommitOutcome c = core.commit_record(rec);
    CHECK_MSG(c.ok(), c.ok() ? "" : ("提交应成功，实际: " + c.error.message));
    CHECK_MSG(file_exists(t.type_file("player")), "提交后必须生成登记文件");
}

// 2. fingerprint 随内容变化而改变，且同一状态稳定
static void test_fingerprint_changes_with_content() {
    std::cout << "[2] fingerprint 随内容变化\n";
    TempDir t;
    CoreApi core(t.p);

    // 同一状态重复读必须一致（目录不存在时指纹为空是设计意图，见下）
    StateFingerprint const empty1 = core.fingerprint();
    StateFingerprint const empty2 = core.fingerprint();
    // 登记目录不存在 → 空指纹（= 不检测），这是设计意图而非缺陷；
    // 此处只断言「同一状态确定性」，非空指纹由「目录存在」的后续用例覆盖。
    CHECK_MSG(empty1.value == empty2.value, "同一状态两次取指纹必须相同（确定性）");

    // 写入一条记录 → 指纹必须改变
    seed(core, make_player());
    StateFingerprint const afterWrite = core.fingerprint();
    CHECK_MSG(!afterWrite.empty(), "有记录时指纹不为空");
    CHECK_MSG(afterWrite.value != empty1.value, "新增登记文件后指纹必须改变");

    // 同一状态再读一次：仍然稳定
    CHECK_MSG(core.fingerprint().value == afterWrite.value, "未改动时指纹必须稳定");

    // 改内容 → 指纹再次改变
    TypeRecord rec = load_type_file(t.type_file("player"));
    rec.className   = "Hero";
    rec.aliases.push_back("Player");   // 满足「改名需保留旧名」规则
    CommitOutcome c = core.commit_record(rec);
    CHECK_MSG(c.ok(), c.ok() ? "" : ("改名提交应成功，实际: " + c.error.message));
    StateFingerprint const afterRename = core.fingerprint();
    CHECK_MSG(afterRename.value != afterWrite.value, "记录内容变化后指纹必须改变");

    // 只改「与合法性无关」的外部文件（ids.json 高水位）也应被捕捉：
    // 它先于登记文件变化，漏掉就会让并发检测对「新增类型」失效
    {
        std::ofstream out(core.paths().idsFile, std::ios::binary | std::ios::trunc);
        out << "{ \"next\": 42 }\n";
    }
    StateFingerprint const afterIds = core.fingerprint();
    CHECK_MSG(afterIds.value != afterRename.value, "ids.json 变化后指纹必须改变");
}

// 3. commit_record 携带过期指纹 → 返回 FingerprintMismatch，绝不落盘
static void test_commit_rejects_stale_fingerprint() {
    std::cout << "[3] commit_record 拒绝过期指纹（返回错误码而非抛异常）\n";
    TempDir t;
    CoreApi core(t.p);

    TypeRecord rec = make_player();
    seed(core, rec);

    ChangePreview const preview = core.preview_record(rec);
    CHECK_MSG(preview.ok(), preview.ok() ? "" : "构造预览应成功");
    CHECK_MSG(!preview.fingerprint.empty(), "预览必须带回指纹");

    // 模拟「别人在这期间改了东西」
    {
        TypeRecord other = make_player();
        other.key        = "inventory";
        other.typeId     = 1002;
        other.className  = "Inventory";
        other.fields.clear();
        seed(core, other);
    }
    StateFingerprint const now = core.fingerprint();
    CHECK_MSG(now.value != preview.fingerprint.value,
              "前置条件：外部改动后指纹必须与预览时不同");

    // 用过期指纹提交：必须是**返回值**形态，不是异常
    std::string const before = read_text(t.type_file("player"));
    bool              threw  = false;
    CommitOutcome     outcome;
    try {
        TypeRecord modified = rec;
        modified.className  = "Hero";
        modified.aliases.push_back("Player");
        outcome = core.commit_record(modified, preview.fingerprint);
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK_MSG(!threw, "过期指纹必须通过 CommitOutcome::error 返回，不得抛异常");
    CHECK_MSG(!outcome.ok(), "过期指纹的提交必须失败");
    CHECK_MSG(outcome.error.code == ErrorCode::FingerprintMismatch,
              "错误码必须是 FingerprintMismatch，实际: " + std::string(to_string(outcome.error.code)));
    CHECK_MSG(!outcome.changed, "被拒的提交不得报告「已改动」");
    CHECK_MSG(read_text(t.type_file("player")) == before,
              "被拒的提交不得改动原登记文件（一个字节都不行）");
    CHECK_MSG(!outcome.fingerprint.empty(), "失败结果也应带回当前指纹，便于调用方重试");

    // 用**当前**指纹提交则成功
    TypeRecord fixed = rec;
    fixed.className  = "Hero";
    fixed.aliases.push_back("Player");
    CommitOutcome ok = core.commit_record(fixed, now);
    CHECK_MSG(ok.ok(), ok.ok() ? "" : ("当前指纹应提交成功，实际: " + ok.error.message));
    CHECK(ok.changed);
}

// 4. 校验规则与 Registry::save() 同源：同一输入，两个入口给出同样的错误
static void test_preview_rules_match_save() {
    std::cout << "[4] preview / commit / Registry::save 规则同源\n";
    TempDir t;
    CoreApi core(t.p);
    Registry reg(core.paths().typesDir);

    seed(core, make_player());

    // 一组「会被规则拒绝」的输入，覆盖不同错误类别
    struct Case {
        char const* what;
        void (*mutate)(TypeRecord&);
    };
    Case const cases[] = {
        {"改 typeId",
         [](TypeRecord& r) { r.typeId = 2001; }},
        {"改 key（落到另一个文件，但 typeId 会撞）",
         [](TypeRecord& r) { r.key = "hero"; }},
        {"className 改名但不留 aliases",
         [](TypeRecord& r) { r.className = "Hero"; }},
        {"空 className",
         [](TypeRecord& r) { r.className.clear(); }},
        {"字段名为空",
         [](TypeRecord& r) { r.fields.push_back(FieldRecord{"", "i32", "0", false}); }},
        {"字段名重复",
         [](TypeRecord& r) { r.fields.push_back(FieldRecord{"name", "i32", "0", false}); }},
        {"字段类型为空",
         [](TypeRecord& r) { r.fields.push_back(FieldRecord{"x", "", "0", false}); }},
        {"不支持的 schemaVersion",
         [](TypeRecord& r) { r.schemaVersion = kSchemaVersion + 1; }},
    };

    for (auto const& c : cases) {
        TypeRecord in = load_type_file(t.type_file("player"));
        c.mutate(in);

        // (a) Registry::save() 抛异常
        std::string saveErr;
        try {
            reg.save(in);
        } catch (std::exception const& e) {
            saveErr = e.what();
        }
        CHECK_MSG(!saveErr.empty(), std::string("Registry::save 应拒绝: ") + c.what);

        // (b) preview 返回同一批错误（不抛）
        ChangePreview pv;
        bool          threw = false;
        try {
            pv = core.preview_record(in);
        } catch (std::exception const&) {
            threw = true;
        }
        CHECK_MSG(!threw, std::string("preview 不应抛异常: ") + c.what);
        CHECK_MSG(!pv.ok(), std::string("preview 应拒绝: ") + c.what);

        // (c) 核心断言：两个入口给出的错误条数与文本**完全一致**
        //     （check_save 是唯一实现，preview 只是它的返回值包装）
        std::vector<ValidationError> direct = reg.check_save(in);
        CHECK_MSG(direct.size() == pv.errors.size(),
                  std::string("preview 与 check_save 的错误条数必须一致: ") + c.what);
        for (std::size_t i = 0; i < direct.size() && i < pv.errors.size(); ++i) {
            CHECK_MSG(direct[i].to_string() == pv.errors[i].to_string(),
                      std::string("第 ") + std::to_string(i) + " 条错误文本必须一致: " + c.what);
            CHECK_MSG(direct[i].code == pv.errors[i].code,
                      std::string("第 ") + std::to_string(i) + " 条错误码必须一致: " + c.what);
        }

        // (d) commit 也拒绝，且不落盘
        std::string const before = read_text(t.type_file("player"));
        CommitOutcome     co     = core.commit_record(in);
        CHECK_MSG(!co.ok(), std::string("commit 应拒绝: ") + c.what);
        CHECK_MSG(!co.changed, std::string("被拒的 commit 不得报告已改动: ") + c.what);
        CHECK_MSG(read_text(t.type_file("player")) == before,
                  std::string("被拒的 commit 不得改动文件: ") + c.what);
    }
}

// 5. validate_record 是纯函数（不读磁盘），且与 Core 的转发一致
static void test_validate_record_is_pure_and_consistent() {
    std::cout << "[5] validate_record 纯函数 / Core 转发一致\n";
    TempDir t;
    CoreApi core(t.p);

    TypeRecord bad = make_player();
    bad.className.clear();

    // 磁盘上什么都没有，仍然能判断记录本身不合法
    CHECK_MSG(!file_exists(t.types_dir()), "前置条件：登记目录不存在");
    auto viaCore = core.validate_record(bad);
    CHECK_MSG(!viaCore.empty(), "Core 的记录级校验不应依赖磁盘");

    auto viaFree = validate_record(bad, bad.key + ".json");
    CHECK_MSG(viaCore.size() == viaFree.size(), "Core 转发应与自由函数给出同样条数");
    for (std::size_t i = 0; i < viaCore.size() && i < viaFree.size(); ++i) {
        CHECK_MSG(viaCore[i].to_string() == viaFree[i].to_string(),
                  "Core 转发的错误文本必须与自由函数一致（文件上下文为 <key>.json）");
        CHECK_MSG(viaCore[i].to_string().find("player.json") != std::string::npos,
                  "错误文本应带 <key>.json 这个文件上下文");
    }

    // 合法记录：两边都空
    CHECK_MSG(core.validate_record(make_player()).empty(), "合法记录应通过 Core 的记录级校验");
}

// 6. load / list / get 的错误形态（Core 承诺「不抛到调用方」）
static void test_read_paths_return_errors_not_throw() {
    std::cout << "[6] 读取路径以 Result 返回错误\n";
    TempDir t;
    CoreApi core(t.p);

    // 不存在的类型 → NotFound，且文本与改造前一致
    auto missing = core.get_type("nope");
    CHECK_MSG(!missing.ok(), "不存在的类型应失败");
    CHECK_MSG(missing.error.code == ErrorCode::NotFound, "错误码应为 NotFound");
    CHECK_MSG(missing.error.message.find("未找到类型") != std::string::npos,
              "错误文本应包含「未找到类型」，实际: " + missing.error.message);

    // 空登记表 → list 成功但为空
    auto empty = core.list_types();
    CHECK_MSG(empty.ok(), "空登记表 list 应成功");
    CHECK_MSG(empty.value.empty(), "空登记表 list 应为空");

    // 损坏文件 → 返回 IoError（不是抛）
    fs::create_directories(core.paths().typesDir);
    {
        std::ofstream out(t.type_file("broken"), std::ios::binary | std::ios::trunc);
        out << "{ not json ";
    }
    bool threw = false;
    try {
        auto all = core.load_all_types();
        CHECK_MSG(!all.ok(), "损坏文件时 load_all_types 应失败");
        CHECK_MSG(all.error.code == ErrorCode::IoError, "损坏文件的错误码应为 IoError");
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK_MSG(!threw, "load_all_types 不得把异常抛给调用方");

    // get_editable_type 对墓碑额外拒绝
    TypeRecord tomb = make_player();
    tomb.key        = "legacy";
    tomb.typeId     = 1005;
    tomb.className  = "Legacy";
    tomb.status     = TypeStatus::Deleted;
    tomb.deletedReason = "removed";
    seed(core, tomb);
    auto editable = core.get_editable_type("legacy");
    CHECK_MSG(!editable.ok(), "墓碑不可编辑字段");
    CHECK_MSG(editable.error.message.find("墓碑") != std::string::npos,
              "墓碑拒绝文本应说明原因，实际: " + editable.error.message);
    // 但 get_type 仍能读到（show 需要）
    auto plain = core.get_type("legacy");
    CHECK_MSG(plain.ok(), "墓碑仍应能被 get_type 读取");
}

// 7. CoreApi 的路径推导：config.json 缺省时用默认值
static void test_paths_and_default_config() {
    std::cout << "[7] 路径推导与默认配置\n";
    TempDir t;

    // 没有 config.json 时构造不应失败
    bool threw = false;
    try {
        CoreApi core(t.p);
        CHECK_MSG(core.config().allocator == "local", "缺省配置应使用 local 分配器");
        CHECK_MSG(core.paths().typesDir == t.p / "registry" / "types",
                  "typesDir 应解析为 <root>/registry/types");
        CHECK_MSG(core.paths().generatedDir == t.p / "generated",
                  "generatedDir 应解析为 <root>/generated");
        CHECK_MSG(core.paths().idsFile == t.p / "registry" / "ids.json",
                  "idsFile 应为 typesDir 父目录下的 ids.json");
        CHECK_MSG(core.paths().versionsDir == t.p / "registry" / "versions",
                  "versionsDir 应为 registry/versions");
    } catch (std::exception const&) {
        threw = true;
    }
    CHECK_MSG(!threw, "没有 config.json 时 CoreApi 构造不得失败");

    // 损坏的 config.json 必须明确失败（不能静默用默认值 —— 那是配置被忽略）
    fs::create_directories(t.p / "registry");
    {
        std::ofstream out(t.p / "registry" / "config.json", std::ios::binary | std::ios::trunc);
        out << "{ broken ";
    }
    bool threwOnBadConfig = false;
    try {
        CoreApi bad(t.p);
        (void)bad;
    } catch (std::exception const&) {
        threwOnBadConfig = true;
    }
    CHECK_MSG(threwOnBadConfig, "损坏的 config.json 必须抛 RegistryError（与改造前一致）");
}

// 8. T-11：v1 文件经 Core 提交后落盘变 v2（Core 路径也享受惰性迁移）
static void test_commit_migrates_v1_to_v2() {
    std::cout << "[8] v1 文件经 Core 提交后变 v2\n";
    TempDir t;
    CoreApi core(t.p);
    fs::create_directories(core.paths().typesDir);

    // 手写一份 v1 文件（没有 objectId）
    std::string const legacy = R"({
  "schemaVersion": 1,
  "key": "player",
  "typeId": 1001,
  "className": "Player",
  "aliases": [],
  "status": "active",
  "sourceFile": "",
  "fields": [
    { "name": "name", "type": "std::string", "defaultValue": "\"\"", "opaqueCpp": false }
  ],
  "currentVersion": 1
}
)";
    {
        std::ofstream out(t.type_file("player"), std::ios::binary | std::ios::trunc);
        out << legacy;
    }

    // 先读：Core 必须能读 v1（方案 B）
    auto rec = core.get_type("player");
    CHECK_MSG(rec.ok(), rec.ok() ? "" : ("v1 文件应可读，实际: " + rec.error.message));
    if (!rec.ok()) return;
    CHECK_MSG(rec.value.schemaVersion == kSchemaVersion,
              "读入后内存里已是当前版本（规范化发生在读取边界）");
    CHECK_MSG(rec.value.objectId != 0, "读入后类型 objectId 已派生");

    // 提交：落盘必须是 v2
    CommitOutcome c = core.commit_record(rec.value);
    CHECK_MSG(c.ok(), c.ok() ? "" : ("v1 提交应成功，实际: " + c.error.message));
    std::string const text = read_text(t.type_file("player"));
    CHECK_MSG(text.find("\"schemaVersion\": " + std::to_string(kSchemaVersion)) != std::string::npos,
              "提交后落盘必须是当前版本（惰性迁移真的发生）");
    CHECK_MSG(text.find("\"objectId\"") != std::string::npos, "提交后落盘必须含 objectId");
}

int main() {
    std::cout << "===== T-11 Core API 单元测试 =====\n";
    test_preview_does_not_write();
    test_fingerprint_changes_with_content();
    test_commit_rejects_stale_fingerprint();
    test_preview_rules_match_save();
    test_validate_record_is_pure_and_consistent();
    test_read_paths_return_errors_not_throw();
    test_paths_and_default_config();
    test_commit_migrates_v1_to_v2();

    std::cout << "===== " << (g_failed == 0 ? "全部通过" : "存在失败") << "：共 "
              << g_checks << " 项检查，失败 " << g_failed << " 项 =====\n";
    return g_failed == 0 ? 0 : 1;
}
