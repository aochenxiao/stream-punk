// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T1 登记表核心测试：sp-type 类型模型 + registry/types/*.json 读写 + 校验
//
// 本文件自带 main：不链接 test/test_main.cpp，也不把 test/ 放进 include 路径，
// 因此不依赖 test/custom_type.hpp（该文件当前有既有缺陷，由另一任务修复）。
// 断言使用手写最小实现（无需 doctest），保持独立可编译。

#include "sp_type/registry.hpp"
#include "test_temp_dir.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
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

// 期望一段代码抛出异常（用于失败用例）
static void expect_throw(std::string const& what, std::function<void()> const& fn, int line) {
    ++g_checks;
    try {
        fn();
    } catch (std::exception const&) {
        return;  // 期望的失败
    }
    ++g_failed;
    std::cerr << "  FAIL (line " << line << "): 期望失败但成功了 —— " << what << "\n";
}

static std::string error_text(std::function<void()> const& fn) {
    try {
        fn();
    } catch (std::exception const& e) {
        return e.what();
    }
    return "";
}

static bool has_error(std::vector<ValidationError> const& errs, std::string const& needle) {
    for (auto const& e : errs) {
        if (e.to_string().find(needle) != std::string::npos) return true;
    }
    return false;
}

// 临时目录，析构自动清理
struct TempDir {
    fs::path p;

    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t1-" + std::to_string(std::random_device{}()) +
                                        "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
};

// ============================== 测试数据 ==============================

// 与计划 §5 的 player.json 示例完全一致（去掉不必要的空白）
// T-11：schemaVersion 用 kSchemaVersion（不硬编码数字），objectId 交给 normalize 派生。
static TypeRecord make_player() {
    TypeRecord r;
    r.schemaVersion = kSchemaVersion;
    r.key = "player";
    r.typeId = 1001;
    r.className = "Player";
    r.aliases = {"PlayerData"};
    r.status = TypeStatus::Active;
    r.sourceFile = "include/game/types/Player.hpp";
    r.fields = {
        FieldRecord{"name", "std::string", "\"\"", false},
        FieldRecord{"level", "i32", "0", false},
        FieldRecord{"inventory", "Inventory", "{}", true},
    };
    r.currentVersion = 3;
    return r;
}

// 逐字段比较，不同处写入 why
//
// objectId 的比较规则（T-11）：**0 表示「尚未分配」**，与「某个具体 id」不可比。
// make_player() 刻意不预置 objectId（它模拟「调用方手工构造的记录」），而读回记录的
// objectId 已由 normalize() 派生。因此这里只在两侧都非零时才比较；
// objectId 本身的正确性由 [1] 与 [13a] 的显式断言负责（含「等于派生函数」这一条）。
static bool same_record(TypeRecord const& a, TypeRecord const& b, std::string& why) {
    if (a.schemaVersion != b.schemaVersion) { why = "schemaVersion"; return false; }
    if (a.key != b.key) { why = "key"; return false; }
    if (a.typeId != b.typeId) { why = "typeId"; return false; }
    if (a.className != b.className) { why = "className"; return false; }
    if (a.aliases != b.aliases) { why = "aliases"; return false; }
    if (a.status != b.status) { why = "status"; return false; }
    if (a.sourceFile != b.sourceFile) { why = "sourceFile"; return false; }
    if (a.currentVersion != b.currentVersion) { why = "currentVersion"; return false; }
    if (a.objectId != 0 && b.objectId != 0 && a.objectId != b.objectId) {
        why = "objectId"; return false;
    }
    if (a.fields.size() != b.fields.size()) { why = "fields.size"; return false; }
    for (std::size_t i = 0; i < a.fields.size(); ++i) {
        auto const& fa = a.fields[i];
        auto const& fb = b.fields[i];
        if (fa.name != fb.name) { why = "fields[" + std::to_string(i) + "].name"; return false; }
        if (fa.type != fb.type) { why = "fields[" + std::to_string(i) + "].type"; return false; }
        if (fa.defaultValue != fb.defaultValue) { why = "fields[" + std::to_string(i) + "].defaultValue"; return false; }
        if (fa.opaqueCpp != fb.opaqueCpp) { why = "fields[" + std::to_string(i) + "].opaqueCpp"; return false; }
        if (fa.objectId != 0 && fb.objectId != 0 && fa.objectId != fb.objectId) {
            why = "fields[" + std::to_string(i) + "].objectId"; return false;
        }
    }
    return true;
}

static std::string read_text(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// ============================== 用例 ==============================

// 1. 正常登记 / 读回往返
static void test_register_roundtrip() {
    std::cout << "[1] 正常登记与读回往返\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord in = make_player();
    reg.save(in);

    CHECK_MSG(fs::exists(reg.path_for("player")), "应生成 registry/types/player.json");
    CHECK_MSG(!read_text(reg.path_for("player")).empty(), "登记文件不应为空");

    auto all = reg.load_all();
    CHECK_MSG(all.size() == 1, "应读回 1 条记录");
    if (all.size() == 1) {
        std::string why;
        CHECK_MSG(same_record(in, all[0], why), "读回记录应逐字段一致（差异: " + why + "）");

        // T-11：objectId 必须在落盘时被确定性补齐，且写出去的是当前版本
        CHECK_MSG(all[0].schemaVersion == kSchemaVersion, "落盘版本必须是 kSchemaVersion");
        CHECK_MSG(all[0].objectId == derive_type_object_id("player"),
                  "类型级 objectId 必须等于 derive_type_object_id(key)（纯函数派生）");
        CHECK_MSG(all[0].fields.size() == 3, "字段数应保持 3");
        for (std::size_t i = 0; i < all[0].fields.size(); ++i) {
            CHECK_MSG(all[0].fields[i].objectId == i + 1,
                      "字段级 objectId 应按数组序从 1 编号（下标 " + std::to_string(i) + "）");
        }
        // 文件里也必须真的写出 objectId（不能只是内存里有）
        std::string const text = read_text(reg.path_for("player"));
        CHECK_MSG(text.find("\"objectId\"") != std::string::npos,
                  "落盘 JSON 必须包含 objectId 键");
        CHECK_MSG(text.find("\"schemaVersion\": " + std::to_string(kSchemaVersion)) != std::string::npos,
                  "落盘 JSON 的 schemaVersion 必须是当前版本");
    }

    auto errs = reg.validate();
    CHECK_MSG(errs.empty(), errs.empty() ? "" : ("validate 应无错误，实际: " + errs[0].to_string()));
}

// 2. JSON 往返逐字段一致 + 契约字段名 + 序列化幂等
static void test_json_contract() {
    std::cout << "[2] JSON 契约字段名与序列化幂等\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord in = make_player();
    reg.save(in);

    std::string text = read_text(reg.path_for("player"));
    // 计划 §5 规定的字段名是 T5 生成器与 CLI 的共享契约，必须全部出现
    // T-11：objectId 是 v2 的正式字段（类型级 + 字段级都写），因此也在契约清单里
    char const* required[] = {"schemaVersion", "key", "typeId", "className", "aliases",
                              "status", "sourceFile", "fields", "currentVersion",
                              "name", "type", "defaultValue", "opaqueCpp", "objectId"};
    for (char const* f : required) {
        CHECK_MSG(text.find("\"" + std::string(f) + "\"") != std::string::npos,
                  std::string("JSON 中缺少契约字段: ") + f);
    }
    // 值层面的抽查（含转义后的空字符串默认值、布尔字段、墓碑以外的枚举文本）
    CHECK_MSG(text.find("\"player\"") != std::string::npos, "key 值应写入");
    CHECK_MSG(text.find("\"Player\"") != std::string::npos, "className 值应写入");
    CHECK_MSG(text.find("\"PlayerData\"") != std::string::npos, "aliases 值应写入");
    CHECK_MSG(text.find("\"active\"") != std::string::npos, "status 应序列化为 active");
    CHECK_MSG(text.find("true") != std::string::npos, "opaqueCpp=true 应写入");
    CHECK_MSG(text.find("1001") != std::string::npos, "typeId 值应写入");

    // 幂等：读回后再写到另一个文件，字节应完全相同
    TypeRecord loaded = load_type_file(reg.path_for("player"));
    fs::path again = td.p / "again.json";
    save_type_file(again, loaded);
    CHECK_MSG(read_text(again) == text, "序列化应幂等（读回再写字节一致）");

    // 空 aliases / 空 fields 应输出 [] 而不是 null
    TypeRecord bare = make_player();
    bare.key = "bare";
    bare.typeId = 1002;
    bare.className = "Bare";
    bare.aliases.clear();
    bare.fields.clear();
    fs::path bareFile = td.p / "bare.json";
    save_type_file(bareFile, bare);
    std::string bareText = read_text(bareFile);
    CHECK_MSG(bareText.find("\"aliases\": []") != std::string::npos, "空 aliases 应输出 []");
    CHECK_MSG(bareText.find("\"fields\": []") != std::string::npos, "空 fields 应输出 []");
}

// 3. 重复 typeId → 失败
static void test_duplicate_type_id() {
    std::cout << "[3] 重复 typeId 应失败\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord a = make_player();  // typeId 1001
    TypeRecord b = make_player();
    b.key = "hero";
    b.typeId = 1001;  // 与 a 冲突
    b.className = "Hero";
    b.aliases.clear();

    // (a) 写入路径直接拒绝
    reg.save(a);
    std::string w = error_text([&] { reg.save(b); });
    CHECK_MSG(w.find("typeId 1001") != std::string::npos && w.find("永不复用") != std::string::npos,
              "save 应因 typeId 冲突而失败，实际: " + w);

    // (b) 手工放入两个文件（模拟合并冲突），check 必须报出来
    save_type_file(reg.path_for("hero"), b);
    auto errs = reg.validate();
    CHECK_MSG(has_error(errs, "typeId 全局重复: 1001"),
              errs.empty() ? "validate 应报重复 typeId" : errs[0].to_string());
}

// 4. 重复 key → 失败
static void test_duplicate_key() {
    std::cout << "[4] 重复 key 应失败\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord a = make_player();  // key player, typeId 1001
    TypeRecord b = make_player();
    b.typeId = 1002;  // 同 key 不同 id（模拟两人各自 add 了同名类型）
    b.className = "Player";

    // 文件名必须等于 key，所以重复 key 只能以「两个文件、其中一个文件名不匹配」的形态出现，
    // 这本身就是需要被 check 拦下的合并事故。
    save_type_file(reg.path_for("player"), a);
    save_type_file(td.p / "registry" / "types" / "zz-merged.json", b);

    auto errs = reg.validate();
    CHECK_MSG(has_error(errs, "key 全局重复: \"player\""),
              errs.empty() ? "validate 应报重复 key" : errs[0].to_string());
    CHECK_MSG(has_error(errs, "文件名与 key 不一致"), "同时应报文件名与 key 不一致");
}

// 5. 删除类型后复用其 typeId → 失败
static void test_tombstone_id_never_reused() {
    std::cout << "[5] 墓碑 typeId 不得复用\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord legacy = make_player();
    legacy.key = "legacy-player";
    legacy.typeId = 1005;
    legacy.className = "LegacyPlayer";
    legacy.aliases.clear();
    legacy.status = TypeStatus::Deleted;  // 墓碑
    reg.save(legacy);

    // (a) 新类型想用墓碑的 typeId → save 直接拒绝
    TypeRecord fresh = make_player();
    fresh.key = "fresh-player";
    fresh.typeId = 1005;
    fresh.className = "FreshPlayer";
    fresh.aliases.clear();
    std::string w = error_text([&] { reg.save(fresh); });
    CHECK_MSG(w.find("typeId 1005") != std::string::npos && w.find("墓碑") != std::string::npos,
              "save 应因墓碑 typeId 冲突而失败，实际: " + w);

    // (b) 手工放入文件后 check 也要报出来
    save_type_file(reg.path_for("fresh-player"), fresh);
    auto errs = reg.validate();
    CHECK_MSG(has_error(errs, "typeId 全局重复: 1005"), "validate 应报墓碑 typeId 冲突");
    CHECK_MSG(has_error(errs, "墓碑"), "错误信息应指出占用者是墓碑");

    // (c) 墓碑本身不可被复活（同一 key 从 deleted 改回 active）
    TypeRecord revive = legacy;
    revive.status = TypeStatus::Active;
    std::string w2 = error_text([&] { reg.save(revive); });
    CHECK_MSG(w2.find("墓碑不可复活") != std::string::npos, "墓碑不应能改回 active，实际: " + w2);
}

// 6. key / typeId 一旦存在不可变更
static void test_identity_immutable() {
    std::cout << "[6] key / typeId 不可变更\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(make_player());

    // typeId 变更 → 失败
    TypeRecord changedId = make_player();
    changedId.typeId = 2001;
    std::string w1 = error_text([&] { reg.save(changedId); });
    CHECK_MSG(w1.find("typeId 不可变更") != std::string::npos, "改 typeId 应失败，实际: " + w1);

    // key 变更 → 失败（同名文件内 key 被改，check 必须发现）
    fs::path f = reg.path_for("player");
    std::string text = read_text(f);
    auto pos = text.find("\"key\": \"player\"");
    CHECK_MSG(pos != std::string::npos, "player.json 中应有 key 字段");
    if (pos != std::string::npos) {
        std::string patched = text;
        patched.replace(pos, std::string("\"key\": \"player\"").size(), "\"key\": \"hero\"");
        {
            // 独立作用域：先关闭文件再让 check 去读
            std::ofstream out(f, std::ios::binary | std::ios::trunc);
            out << patched;
        }
        // 文件名与 key 不一致 → check 必须报错
        auto errs = reg.validate();
        CHECK_MSG(has_error(errs, "文件名与 key 不一致"), "文件名与 key 不符应被 check 拦下");
    }
}

// 7. className 可改，旧名必须进 aliases
static void test_classname_rename_requires_alias() {
    std::cout << "[7] className 改名需保留旧名到 aliases\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(make_player());  // className Player, aliases [PlayerData]

    // 不改别名直接改名 → 失败
    TypeRecord renamed = make_player();
    renamed.className = "Hero";
    std::string w = error_text([&] { reg.save(renamed); });
    CHECK_MSG(w.find("aliases") != std::string::npos, "改名未保留旧类名应失败，实际: " + w);

    // 旧名进 aliases → 成功，且 key/typeId 不变
    renamed.aliases.push_back("Player");
    std::string w2 = error_text([&] { reg.save(renamed); });
    CHECK_MSG(w2.empty(), "旧名进 aliases 后应写入成功，实际: " + w2);

    auto all = reg.load_all();
    CHECK_MSG(all.size() == 1, "改名不应产生新文件");
    if (all.size() == 1) {
        CHECK_MSG(all[0].typeId == 1001, "改名后 typeId 不变");
        CHECK_MSG(all[0].key == "player", "改名后 key 不变");
        CHECK_MSG(all[0].className == "Hero", "className 应更新");
        CHECK_MSG(all[0].aliases.size() == 2, "aliases 应包含旧名");
    }
}

// 8. schemaVersion 合法值校验
//    T-11 起语义化：合法集合是 kReadableSchemaVersions，不再硬编码任何数字。
//    「不支持的版本」用 kSchemaVersion + 1 表达 —— 第 3 次升版本时本用例无需再改。
static void test_schema_version() {
    std::cout << "[8] schemaVersion 校验\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    // 8a 当前版本本身必须合法（否则所有人都写不进去）
    TypeRecord ok = make_player();
    ok.schemaVersion = kSchemaVersion;
    CHECK_MSG(validate_record(ok, "player.json").empty(),
              "当前版本必须是合法值（kSchemaVersion 必须在可读集合内）");

    // 8b 未来版本（尚未支持）必须被拒，且错误文本点名具体版本号
    TypeRecord future = make_player();
    future.schemaVersion = kSchemaVersion + 1;
    std::string const futureText = std::to_string(kSchemaVersion + 1);
    std::string w = error_text([&] { reg.save(future); });
    CHECK_MSG(w.find("schemaVersion") != std::string::npos,
              "非法 schemaVersion 应失败，实际: " + w);

    auto errs = validate_record(future, "player.json");
    CHECK_MSG(has_error(errs, "不支持的 schemaVersion: " + futureText),
              "validate_record 应指出具体版本号（期望: 不支持的 schemaVersion: " + futureText + "）");

    // 8c 0 在任何版本下都非法
    TypeRecord zero = make_player();
    zero.schemaVersion = 0;
    CHECK_MSG(has_error(validate_record(zero, "player.json"), "schemaVersion"),
              "schemaVersion 0 应失败");

    // 8d 方案 B：历史版本 v1 是**可读**的（这正是惰性迁移的前提）
    CHECK_MSG(is_readable_schema_version(1), "v1 必须仍可读（方案 B：读旧写新）");
    CHECK_MSG(is_readable_schema_version(kSchemaVersion), "当前版本必须可读");
    CHECK_MSG(!is_readable_schema_version(kSchemaVersion + 1), "未来版本必须不可读");
}

// 9. 基础字段合法性（key 字符集 = 路径穿越防护、typeId 0、空 className、重复字段名）
static void test_record_sanity() {
    std::cout << "[9] 基础字段合法性\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    TypeRecord bad = make_player();
    bad.key = "../evil";
    CHECK_MSG(has_error(validate_record(bad, "x.json"), "key 非法"), "key 含路径穿越字符应失败");
    std::string w = error_text([&] { reg.save(bad); });
    CHECK_MSG(w.find("key 非法") != std::string::npos, "save 应拒绝非法 key，实际: " + w);
    CHECK_MSG(!fs::exists(td.p / "registry" / "evil.json"), "非法 key 不应写出任何文件");

    TypeRecord zero = make_player();
    zero.typeId = 0;
    CHECK_MSG(has_error(validate_record(zero, "x.json"), "typeId 必须大于 0"), "typeId 0 应失败");

    TypeRecord noClass = make_player();
    noClass.className = "";
    CHECK_MSG(has_error(validate_record(noClass, "x.json"), "className"), "空 className 应失败");

    TypeRecord dupField = make_player();
    dupField.fields.push_back(FieldRecord{"level", "i64", "0", false});
    CHECK_MSG(has_error(validate_record(dupField, "x.json"), "字段名重复"), "重复字段名应失败");
}

// 10. 空登记目录 / 文件解析错误
static void test_scan_edge_cases() {
    std::cout << "[10] 扫描边界\n";
    TempDir td;
    Registry missing(td.p / "not-exist");
    CHECK_MSG(missing.load_all().empty(), "目录不存在应返回空而不是抛异常");
    CHECK_MSG(missing.validate().empty(), "目录不存在时 validate 应为空");

    Registry reg(td.p / "registry" / "types");
    fs::create_directories(td.p / "registry" / "types");
    {
        std::ofstream out(reg.path_for("broken"), std::ios::binary);
        out << "{ not json ";
    }
    auto errs = reg.validate();
    CHECK_MSG(!errs.empty(), "损坏的登记文件应被 check 报出来");
    expect_throw("load_all 遇损坏文件应抛异常", [&] { (void)reg.load_all(); }, __LINE__);
}

// 11. deletedReason（T11）：可选字段，旧登记文件（没有该字段）必须能正常加载
static void test_deleted_reason_optional() {
    std::cout << "[11] deletedReason 可选字段与旧文件向后兼容\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    // 11a 旧文件：只有计划 §5 的 13 个字段，没有 deletedReason
    TypeRecord old = make_player();
    old.key = "legacy";
    old.className = "Legacy";
    old.aliases.clear();
    old.status = TypeStatus::Deleted;   // 有的旧墓碑也没有原因
    save_type_file(reg.path_for("legacy"), old);
    {
        std::string text = read_text(reg.path_for("legacy"));
        CHECK_MSG(text.find("deletedReason") == std::string::npos,
                  "未记录原因时不应写出 deletedReason 键（旧文件字节不变）");
    }
    TypeRecord back = load_type_file(reg.path_for("legacy"));
    CHECK_MSG(back.deletedReason.empty(), "缺 deletedReason 应读成空，而不是加载失败");
    CHECK_MSG(back.status == TypeStatus::Deleted, "旧墓碑应正常加载");
    CHECK_MSG(back.typeId == old.typeId, "旧文件 typeId 应正常加载");

    // 11b 显式 null 也容忍（手工编辑/其它工具可能这么写）
    {
        std::string text = read_text(reg.path_for("legacy"));
        std::string patched = text;
        std::size_t pos = patched.find("\"status\"");
        CHECK_MSG(pos != std::string::npos, "legacy.json 中应有 status 字段");
        patched.insert(pos, "\"deletedReason\": null,\n  ");
        std::ofstream out(reg.path_for("legacy"), std::ios::binary | std::ios::trunc);
        out << patched;
    }
    CHECK_MSG(load_type_file(reg.path_for("legacy")).deletedReason.empty(),
              "deletedReason: null 应读成空");

    // 11c 记录原因后往返保留，且序列化幂等
    TypeRecord withReason = load_type_file(reg.path_for("legacy"));
    withReason.deletedReason = "removed from product";
    save_type_file(reg.path_for("legacy"), withReason);
    TypeRecord again = load_type_file(reg.path_for("legacy"));
    CHECK_MSG(again.deletedReason == "removed from product", "deletedReason 应能落盘并读回");

    fs::path copy = td.p / "copy.json";
    save_type_file(copy, again);
    CHECK_MSG(read_text(copy) == read_text(reg.path_for("legacy")),
              "带 deletedReason 的序列化同样应幂等");

    // 11d 契约字段仍然齐全（新增可选字段不得挤掉 §5 的字段）
    std::string text = read_text(reg.path_for("legacy"));
    char const* required[] = {"schemaVersion", "key", "typeId", "className", "aliases",
                              "status", "sourceFile", "fields", "currentVersion",
                              "deletedReason", "objectId"};
    for (char const* f : required) {
        CHECK_MSG(text.find("\"" + std::string(f) + "\"") != std::string::npos,
                  std::string("JSON 中缺少字段: ") + f);
    }

    // 11e 校验：原因本身不参与合法性判定（任意文本都可），墓碑规则不受影响
    CHECK_MSG(validate_record(again, "legacy.json").empty(), "带原因的墓碑记录应通过校验");
    TypeRecord alive = load_type_file(reg.path_for("legacy"));
    alive.key = "alive";
    alive.typeId = 1099;
    alive.className = "Alive";
    alive.status = TypeStatus::Active;       // 独立文件，避免撞「墓碑不可复活」
    alive.deletedReason = "";                // 活类型没有原因
    CHECK_MSG(validate_record(alive, "alive.json").empty(), "活动类型（无原因）应通过校验");
}

// 12. 写入被拒时不得改动已有登记文件
//     规格来源：registry.hpp「save 违反任一条抛 std::runtime_error，文件不被修改」
//     以及计划 §1「删除类型保留墓碑记录，typeId 永不复用」。
static void test_rejected_save_leaves_files_intact() {
    std::cout << "[12] 写入被拒不得改动已有文件\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    // 先立一个墓碑（status=deleted，带原因）
    TypeRecord tomb = make_player();
    tomb.key = "legacy";
    tomb.typeId = 1005;
    tomb.className = "Legacy";
    tomb.aliases.clear();
    tomb.status = TypeStatus::Deleted;
    tomb.deletedReason = "removed from product";
    reg.save(tomb);
    std::string const tombBytes = read_text(reg.path_for("legacy"));

    // (a) 新类型抢墓碑的 typeId → 拒绝；墓碑文件字节不变、也不得写出新文件
    TypeRecord thief = make_player();
    thief.key = "thief";
    thief.typeId = 1005;
    thief.className = "Thief";
    thief.aliases.clear();
    std::string const w1 = error_text([&] { reg.save(thief); });
    CHECK_MSG(!w1.empty(), "抢用墓碑 typeId 应被拒绝");
    CHECK_MSG(read_text(reg.path_for("legacy")) == tombBytes, "被拒的 save 不得改动墓碑文件");
    CHECK_MSG(!fs::exists(reg.path_for("thief")), "被拒的 save 不得写出新文件");

    // (b) 已有活动类型改 typeId → 拒绝；原文件字节不变
    TypeRecord alive = make_player();
    alive.key = "alive";
    alive.typeId = 1010;
    alive.className = "Alive";
    alive.aliases.clear();
    reg.save(alive);
    std::string const aliveBytes = read_text(reg.path_for("alive"));

    TypeRecord moved = alive;
    moved.typeId = 1011;   // 历史身份不得改写
    std::string const w2 = error_text([&] { reg.save(moved); });
    CHECK_MSG(!w2.empty(), "改 typeId 应被拒绝");
    CHECK_MSG(read_text(reg.path_for("alive")) == aliveBytes, "被拒的 save 不得改动原文件");

    // 目录里只剩这两条登记，且都还能通过校验（失败的写入没有留下半成品）
    auto all = reg.load_all();
    CHECK_MSG(all.size() == 2, "被拒的写入不应新增登记文件");
    auto errs = reg.validate();
    CHECK_MSG(errs.empty(), errs.empty() ? "" : ("被拒后登记表仍应通过校验，实际: " + errs[0].to_string()));
}

// 13. 旧登记文件（计划 §5 原文、没有 deletedReason / objectId 键）向后兼容
//     规格来源：计划 §5「类型登记文件」13 字段清单 + model.hpp 的「承诺收缩」说明。
//
//     T-11 语义变化（**这是刻意的行为变更，不是回归**）：
//       改造前：旧文件读回再保存 → 字节完全相同（连 schemaVersion 都是原值）。
//       T-11 起：**写盘总是当前版本**，因此 `schemaVersion` 会从 1 变成 2 —— 这是
//                方案 B 的惰性迁移，旧文件在下一次被工具改写时自动升级。
//       仍然成立的部分（收缩版承诺）：新增的可选字段不会凭空出现（deletedReason /
//                deletedFields 空时不写），且读→写→再写是字节幂等的。
static void test_legacy_file_without_deleted_reason() {
    std::cout << "[13] 旧登记文件（v1，无 deletedReason / objectId）向后兼容\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");
    fs::create_directories(reg.types_dir());

    // 计划 §5 的 player.json 原文（手写成旧格式 v1，刻意不含 deletedReason / objectId）
    std::string const legacyJson = R"({
  "schemaVersion": 1,
  "key": "player",
  "typeId": 1001,
  "className": "Player",
  "aliases": ["PlayerData"],
  "status": "active",
  "sourceFile": "include/game/types/Player.hpp",
  "fields": [
    {
      "name": "name",
      "type": "std::string",
      "defaultValue": "\"\""
    },
    {
      "name": "level",
      "type": "i32",
      "defaultValue": "0"
    },
    {
      "name": "inventory",
      "type": "Inventory",
      "defaultValue": "{}",
      "opaqueCpp": true
    }
  ],
  "currentVersion": 3
}
)";
    {
        std::ofstream out(reg.path_for("player"), std::ios::binary | std::ios::trunc);
        out << legacyJson;
    }

    // 13a 能正常加载，且语义等于计划 §5 描述的那条记录（objectId 由 normalize 派生）
    auto all = reg.load_all();
    CHECK_MSG(all.size() == 1, "旧格式文件应能加载 1 条记录");
    if (all.size() != 1) return;
    CHECK_MSG(all[0].schemaVersion == kSchemaVersion,
              "读入后应已规范化为当前版本（内存中只见 v2 语义）");
    CHECK_MSG(all[0].objectId != 0, "类型级 objectId 应由 key 确定性派生，不能留 0");
    CHECK_MSG(all[0].objectId == derive_type_object_id("player"),
              "派生结果必须与 derive_type_object_id(key) 一致（纯函数）");
    for (std::size_t i = 0; i < all[0].fields.size(); ++i) {
        CHECK_MSG(all[0].fields[i].objectId == i + 1,
                  "字段级 objectId 应按数组序从 1 开始编号（fields[" + std::to_string(i) + "]）");
    }
    std::string why;
    CHECK_MSG(same_record(make_player(), all[0], why),
              "旧文件应逐字段读成计划 §5 的记录（差异: " + why + "）");
    CHECK_MSG(all[0].deletedReason.empty(), "缺失的 deletedReason 应读成空");
    auto errs = reg.validate();
    CHECK_MSG(errs.empty(), errs.empty() ? "" : ("旧格式文件应通过校验，实际: " + errs[0].to_string()));

    // 13b 【T-11 语义变更】再保存 → schemaVersion 必须变成当前版本（惰性迁移真的发生）
    //     这一条同时是「迁移不是空转」的**官方断言点**：若 to_json 仍回显读到的值，
    //     这里会读到 1 而失败。
    reg.save(all[0]);
    std::string const rewritten = read_text(reg.path_for("player"));
    CHECK_MSG(rewritten.find("\"schemaVersion\": " + std::to_string(kSchemaVersion)) !=
                  std::string::npos,
              "旧文件再保存必须写成当前版本 " + std::to_string(kSchemaVersion) +
                  "（方案 B 的惰性迁移；写回 v1 说明迁移空转）");
    CHECK_MSG(rewritten.find("\"schemaVersion\": 1") == std::string::npos,
              "再保存后不得残留旧版本号");
    // 收缩版承诺：新增的可选字段仍然不会凭空出现
    CHECK_MSG(rewritten.find("deletedReason") == std::string::npos,
              "旧文件再保存不应凭空写出 deletedReason 键");
    CHECK_MSG(rewritten.find("deletedFields") == std::string::npos,
              "旧文件再保存不应凭空写出 deletedFields 键（没删过字段）");
    CHECK_MSG(rewritten.find("\"player\"") != std::string::npos, "再保存后 key 仍在");

    // 13c 读回语义仍然一致，且重复保存字节幂等（第二次不再有任何变化）
    TypeRecord again = load_type_file(reg.path_for("player"));
    std::string why2;
    CHECK_MSG(same_record(make_player(), again, why2), "再保存后读回语义应不变（差异: " + why2 + "）");
    reg.save(again);
    CHECK_MSG(read_text(reg.path_for("player")) == rewritten, "重复保存应字节幂等");

    // 13d 迁移确定性：同一份 v1 输入再迁移一次，结果必须与第一次逐字节相同
    //     （用副本文件验证，不依赖工作区换行差异 —— 比较的是 save_type_file 的真实输出）
    fs::path const firstPass = td.p / "first.json";
    {
        std::ofstream out(firstPass, std::ios::binary | std::ios::trunc);
        out << legacyJson;
    }
    TypeRecord fromCopy = load_type_file(firstPass);
    fs::path const secondPass = td.p / "second.json";
    save_type_file(secondPass, fromCopy);

    fs::path const thirdInput = td.p / "third.json";
    {
        std::ofstream out(thirdInput, std::ios::binary | std::ios::trunc);
        out << legacyJson;
    }
    TypeRecord fromThird = load_type_file(thirdInput);
    fs::path const fourthPass = td.p / "fourth.json";
    save_type_file(fourthPass, fromThird);

    CHECK_MSG(read_text(secondPass) == read_text(fourthPass),
              "同一份 v1 输入两次迁移必须产生逐字节相同的 v2 结果（objectId 派生必须确定）");
}

// 14. key 一旦存在不可变更（改 key 的写入必须被拒，且不得留下带同一 typeId 的第二份登记）
//     规格来源：计划 §5「key 创建后不可修改」、§1「key 是永久逻辑身份」。
static void test_key_immutable_on_save() {
    std::cout << "[14] key 不可变更（save 路径）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(make_player());  // key=player typeId=1001
    std::string const before = read_text(reg.path_for("player"));

    // 只改 key，typeId / className 等一律不动
    TypeRecord rekeyed = make_player();
    rekeyed.key = "hero";
    std::string const w = error_text([&] { reg.save(rekeyed); });
    CHECK_MSG(!w.empty(), "改 key 应被拒绝（否则同一 typeId 会有两份登记）");
    CHECK_MSG(!fs::exists(reg.path_for("hero")), "改 key 被拒后不得写出 hero.json");
    CHECK_MSG(read_text(reg.path_for("player")) == before, "改 key 被拒后 player.json 字节不变");

    auto all = reg.load_all();
    CHECK_MSG(all.size() == 1, "登记表仍应只有 1 条记录");
    if (all.size() == 1) {
        CHECK_MSG(all[0].key == "player", "登记记录的 key 仍是 player");
        CHECK_MSG(all[0].typeId == 1001, "登记记录的 typeId 仍是 1001");
    }
}

// 15. validate 必须一次报出全部问题（供 sp-type check 使用，不能首个错误就停）
//     规格来源：registry.hpp「全量校验：收集所有错误而不在第一个错误处停止」。
static void test_validate_collects_all_errors() {
    std::cout << "[15] validate 全量收集错误\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");
    fs::create_directories(reg.types_dir());

    // (a) 单条记录同时违反多项规则 → validate_record 全部列出
    TypeRecord bad = make_player();
    bad.schemaVersion  = kSchemaVersion + 8;  // 不支持的未来版本（语义化，不硬编码数字）
    bad.key            = "Bad Key";           // 非法字符集
    bad.typeId         = 0;                   // 非法身份
    bad.className      = "";                  // 空类名
    bad.currentVersion = 0;                   // 非法版本号
    auto one = validate_record(bad, "bad.json");
    CHECK_MSG(one.size() >= 5, "单条记录的多项违规应全部列出，实际 " + std::to_string(one.size()) + " 条");
    char const* needles[] = {"schemaVersion", "key 非法", "typeId 必须大于 0", "className", "currentVersion"};
    for (char const* n : needles) {
        CHECK_MSG(has_error(one, n), std::string("应报出违规项: ") + n);
    }

    // (b) 目录层面：两个损坏/结构错误文件 + 两条同 typeId 的记录，一次全部报出
    {
        std::ofstream o(reg.types_dir() / "aa-broken.json", std::ios::binary);
        o << "{ not json ";
    }
    {
        std::ofstream o(reg.types_dir() / "zz-broken.json", std::ios::binary);
        o << "[]";  // 合法 JSON 但不是登记对象
    }
    TypeRecord a = make_player();
    a.key = "dup-a";
    a.typeId = 1201;
    a.className = "DupA";
    a.aliases.clear();
    TypeRecord b = a;
    b.key = "dup-b";
    b.className = "DupB";
    save_type_file(reg.path_for("dup-a"), a);
    save_type_file(reg.path_for("dup-b"), b);

    auto errs = reg.validate();
    CHECK_MSG(errs.size() >= 3, "三条问题应一次全部报出，实际 " + std::to_string(errs.size()) + " 条");
    CHECK_MSG(has_error(errs, "aa-broken.json"), "应报出第一个无法解析的文件");
    CHECK_MSG(has_error(errs, "zz-broken.json"), "应报出第二个结构错误的文件");
    CHECK_MSG(has_error(errs, "typeId 全局重复: 1201"), "应报出重复 typeId");
}

// 16. key 字符集校验与路径穿越防护
//     规格来源：计划 §5/§9.4「key 只允许小写字母、数字、-、_」；
//     registry.hpp「key 与文件名必须一致，写入前会校验 key 为文件系统安全字符集」。
static void test_key_charset_blocks_path_traversal() {
    std::cout << "[16] key 字符集与路径穿越防护\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    char const* badKeys[] = {"Player",      "player name", "player.json", "player:1", "玩家",
                             "player ",     "../evil",     "..\\evil",    "a/b",      "a\\b",
                             "..",          "player/../../../evil"};
    std::uint32_t nextId = 1301;
    for (char const* k : badKeys) {
        TypeRecord r = make_player();
        r.key = k;
        r.typeId = nextId++;
        CHECK_MSG(has_error(validate_record(r, "x.json"), "key 非法"),
                  std::string("非法 key 应被记录级校验拒绝: \"") + k + "\"");
        std::string const w = error_text([&] { reg.save(r); });
        CHECK_MSG(!w.empty(), std::string("save 应拒绝非法 key: \"") + k + "\"");
    }

    // 路径穿越：被拒的写入不得在登记目录之外（或之内）留下任何文件
    CHECK_MSG(!fs::exists(td.p / "registry" / "evil.json"), "不得在 registry/ 下写出 evil.json");
    CHECK_MSG(!fs::exists(td.p / "evil.json"), "不得在临时根下写出 evil.json");
    CHECK_MSG(!fs::exists(td.p / "registry" / "a"), "不得因 a/b 之类的 key 创建目录");
    CHECK_MSG(!fs::exists(reg.types_dir()) || fs::is_empty(reg.types_dir()),
              "被拒的写入不得在登记目录留下任何文件");

    // 合法边界（小写字母 + 数字 + - + _）必须通过记录级校验
    char const* goodKeys[] = {"player", "player-2", "player_data", "p2", "9lives"};
    for (char const* k : goodKeys) {
        TypeRecord r = make_player();
        r.key = k;
        r.typeId = nextId++;
        auto errs = validate_record(r, std::string(k) + ".json");
        CHECK_MSG(errs.empty(),
                  errs.empty() ? "" : (std::string("合法 key 应通过: \"") + k + "\" —— " + errs[0].to_string()));
    }
}

// 17. objectId 生命周期（T-11）：
//     改名 / 改类型 / 改默认值 / 调序都**保留** id；删除字段保留墓碑且 id 永不复用；
//     删除后重建同名字段得到**新** id。
//     规格来源：任务书「生命周期规则」表 + model.hpp 的 deletedFields 说明。
static void test_object_id_lifecycle() {
    std::cout << "[17] objectId 生命周期（改名/调序保留，删除不复用）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(make_player());
    TypeRecord rec = load_type_file(reg.path_for("player"));

    std::uint32_t const typeObjId = rec.objectId;
    CHECK_MSG(typeObjId == derive_type_object_id("player"), "类型 objectId 应等于 key 派生值");

    // 记录「字段名 → objectId」的初始映射
    std::map<std::string, std::uint32_t> idOf;
    for (auto const& f : rec.fields) idOf[f.name] = f.objectId;
    CHECK_MSG(idOf.size() == 3 && idOf["name"] == 1 && idOf["level"] == 2 && idOf["inventory"] == 3,
              "初始字段 objectId 应为 1/2/3（按数组序）");

    // 17a 改名：保留 objectId
    TypeRecord renamed = rec;
    renamed.fields[1].name = "lvl";
    reg.save(renamed);
    TypeRecord afterRename = load_type_file(reg.path_for("player"));
    CHECK_MSG(afterRename.fields[1].objectId == idOf["level"],
              "字段改名后 objectId 必须保留（这正是 objectId 存在的理由）");
    CHECK_MSG(afterRename.objectId == typeObjId, "类型 objectId 不因字段改名而变");

    // 17b 改类型 + 改默认值：保留 objectId
    TypeRecord retyped = afterRename;
    retyped.fields[1].type         = "i64";
    retyped.fields[1].defaultValue = "1";
    reg.save(retyped);
    TypeRecord afterRetype = load_type_file(reg.path_for("player"));
    CHECK_MSG(afterRetype.fields[1].objectId == idOf["level"],
              "改类型/改默认值后 objectId 必须保留");

    // 17c 调序：objectId 跟着对象走，不跟着下标走
    TypeRecord reordered = afterRetype;
    FieldRecord moved = reordered.fields[0];
    reordered.fields.erase(reordered.fields.begin());
    reordered.fields.push_back(moved);   // name 字段从 0 移到末尾
    reg.save(reordered);
    TypeRecord afterMove = load_type_file(reg.path_for("player"));
    CHECK_MSG(afterMove.fields.back().name == "name", "调序后 name 应在末尾");
    CHECK_MSG(afterMove.fields.back().objectId == idOf["name"],
              "调序后 objectId 必须跟随对象，不得按新下标重排");

    // 17d 删除字段：进墓碑，id 不从记录里消失
    TypeRecord removed = afterMove;
    CHECK_MSG(retire_field(removed, "inventory"), "retire_field 应找到 inventory");
    CHECK_MSG(removed.fields.size() == 2, "活跃字段应剩 2 个");
    CHECK_MSG(removed.deletedFields.size() == 1, "墓碑应有 1 条");
    CHECK_MSG(removed.deletedFields[0].objectId == idOf["inventory"],
              "墓碑必须保留原 objectId");
    reg.save(removed);
    {
        std::string const text = read_text(reg.path_for("player"));
        CHECK_MSG(text.find("\"deletedFields\"") != std::string::npos,
                  "有墓碑时必须写出 deletedFields 键");
    }

    // 17e 删除后重建同名字段：必须拿到**新** id（不继承旧身份）
    TypeRecord rebuilt = load_type_file(reg.path_for("player"));
    FieldRecord fresh;
    fresh.name         = "inventory";   // 与刚删的同名
    fresh.type         = "Inventory";
    fresh.defaultValue = "{}";
    fresh.opaqueCpp    = true;
    fresh.objectId     = next_field_object_id(rebuilt);
    CHECK_MSG(fresh.objectId != idOf["inventory"],
              "重建同名字段必须拿新 objectId（旧 id 随墓碑永不复用）");
    CHECK_MSG(fresh.objectId == idOf["inventory"] + 1,
              "新 id 应为「本类型内最大 id + 1」（墓碑参与取值）");
    rebuilt.fields.push_back(fresh);
    reg.save(rebuilt);
    TypeRecord afterRebuild = load_type_file(reg.path_for("player"));
    CHECK_MSG(afterRebuild.deletedFields[0].objectId == idOf["inventory"],
              "重建后墓碑仍需保留旧 id");
    CHECK_MSG(afterRebuild.objectId == typeObjId, "类型 objectId 全程不变");

    // 17f 墓碑不参与生成物：生成器只读 fields，因此 deletedFields 对输出零影响
    //     （这里只断言「墓碑存在时 validate 仍通过」，生成物比对由 T5 的用例负责）
    auto errs = reg.validate();
    CHECK_MSG(errs.empty(), errs.empty() ? "" : ("带墓碑的记录应通过校验，实际: " + errs[0].to_string()));
}

// 18. objectId 的不可变更与重复检测（T-11）
static void test_object_id_immutable_and_unique() {
    std::cout << "[18] objectId 不可变更 / 不得重复\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(make_player());

    // 18a 手工改类型 objectId → save 拒绝（与 key/typeId 同属历史身份）
    TypeRecord tampered = load_type_file(reg.path_for("player"));
    tampered.objectId += 1;
    std::string const w = error_text([&] { reg.save(tampered); });
    CHECK_MSG(w.find("objectId 不可变更") != std::string::npos,
              "改 objectId 应被拒绝，实际: " + w);

    // 18b 同一记录内两个字段撞号 → validate_record 报出
    TypeRecord dup = load_type_file(reg.path_for("player"));
    dup.fields[1].objectId = dup.fields[0].objectId;
    CHECK_MSG(has_error(validate_record(dup, "player.json"), "objectId"),
              "同一记录内字段 objectId 重复应被报出");

    // 18c 两个类型撞号 → validate_records 报出（模拟哈希碰撞或手工改号）
    TypeRecord a = make_player();
    a.key = "aa"; a.typeId = 2001; a.className = "Aa"; a.aliases.clear();
    TypeRecord b = a;
    b.key = "bb"; b.typeId = 2002; b.className = "Bb";
    save_type_file(reg.path_for("aa"), a);
    save_type_file(reg.path_for("bb"), b);
    // save_type_file 会按各自 key 派生，因此先把 b 的 objectId 手工改成与 a 相同再落盘
    TypeRecord aBack = load_type_file(reg.path_for("aa"));
    TypeRecord bBack = load_type_file(reg.path_for("bb"));
    bBack.objectId   = aBack.objectId;
    save_type_file(reg.path_for("bb"), bBack);

    auto errs = reg.validate();
    CHECK_MSG(has_error(errs, "objectId 全局重复"),
              errs.empty() ? "应报出 objectId 全局重复" : errs[0].to_string());
}

int main() {
    std::cout << "===== T1 类型登记表核心测试 =====\n";
    test_register_roundtrip();
    test_json_contract();
    test_duplicate_type_id();
    test_duplicate_key();
    test_tombstone_id_never_reused();
    test_identity_immutable();
    test_classname_rename_requires_alias();
    test_schema_version();
    test_record_sanity();
    test_scan_edge_cases();
    test_deleted_reason_optional();
    test_rejected_save_leaves_files_intact();
    test_legacy_file_without_deleted_reason();
    test_key_immutable_on_save();
    test_validate_collects_all_errors();
    test_key_charset_blocks_path_traversal();
    test_object_id_lifecycle();
    test_object_id_immutable_and_unique();

    std::cout << "===== " << (g_failed == 0 ? "全部通过" : "存在失败") << "：共 "
              << g_checks << " 项检查，失败 " << g_failed << " 项 =====\n";
    return g_failed == 0 ? 0 : 1;
}
