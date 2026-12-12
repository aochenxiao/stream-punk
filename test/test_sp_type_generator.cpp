// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
//
// T5 生成器测试：注册表 + 每类型三类片段（typeid / typedesc / fields）
//
// 本文件自带 main：不链接 test/test_main.cpp，不依赖 doctest（同 T1 做法）。
// 覆盖 T5/T6 契约 C2（生成物形态，含 C2 修订的 TypeDesc 特化）、C4（生成物边界）、
// C5（确定性）、C6（墓碑不复用）与 C7（两处包含点：typeid 在定义前、typedesc 在定义后）。

#include "sp_type/generator.hpp"
#include "test_temp_dir.hpp"
#include "sp_type/registry.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <random>
#include <string>
#include <utility>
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

// ============================== 辅助 ==============================

struct TempDir {
    fs::path p;

    TempDir() {
        static int counter = 0;
        p = sp_test::temp_root() / ("sp-type-t5-" + std::to_string(std::random_device{}()) +
                                         "-" + std::to_string(++counter));
        fs::create_directories(p);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(p, ec);
    }
};

static std::string read_text(fs::path const& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

static void write_text(fs::path const& p, std::string const& s) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << s;
}

static bool has(std::string const& hay, std::string const& needle) {
    return hay.find(needle) != std::string::npos;
}

static bool ends_with(std::string const& s, std::string const& suf) {
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

// 递归列出 root 下的相对路径（generated/xxx 形式），用于 C4 边界快照
static std::vector<std::string> list_rel(fs::path const& root) {
    std::vector<std::string> out;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(root, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file()) continue;
        out.push_back(fs::relative(it->path(), root).generic_string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

static TypeRecord mk(std::string key, std::uint32_t typeId, std::string className,
                     std::vector<FieldRecord> fields = {}) {
    TypeRecord r;
    // T-11：不硬编码数字；生成器完全不读 schemaVersion / objectId，
    // 因此这里把版本交给默认值即可（同时保证 12 处经 Reg.save() 的用例能过校验）。
    r.schemaVersion = kSchemaVersion;
    r.key = std::move(key);
    r.typeId = typeId;
    r.className = std::move(className);
    r.status = TypeStatus::Active;
    r.fields = std::move(fields);
    r.currentVersion = 1;
    return r;
}

static TypeRecord delete_it(TypeRecord r) {
    r.status = TypeStatus::Deleted;
    return r;
}

static std::string fields_named(std::vector<GeneratedFile> const& files, std::string const& key) {
    for (auto const& f : files) {
        if (f.name == key + ".fields.inc") return f.content;
    }
    return "";
}

// 契约 C2 修订 / C7：TypeID_t 与 TypeDesc 已按类型拆成两个片段，可分别包含在两处。
static std::string typeid_of(std::vector<GeneratedFile> const& files, std::string const& key) {
    for (auto const& f : files) {
        if (f.name == key + ".typeid.inc") return f.content;
    }
    return "";
}

static std::string typedesc_of(std::vector<GeneratedFile> const& files, std::string const& key) {
    for (auto const& f : files) {
        if (f.name == key + ".typedesc.inc") return f.content;
    }
    return "";
}

static std::string registry_of(std::vector<GeneratedFile> const& files) {
    for (auto const& f : files) {
        if (f.name == "registry.gen.hpp") return f.content;
    }
    return "";
}

// ============================== 用例 ==============================

// 1. 生成物形态逐字对齐契约 §3.1 / §3.2；fields.inc 形态对齐计划 §7.1
//    C2 修订：TypeID_t 移入 <key>.typeid.inc，新增 <key>.typedesc.inc（C7 位置约束）
static void test_output_shape() {
    std::cout << "[1] 生成物形态（契约 C2 修订 / C7 / 计划 §7.1）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(mk("player", 1001, "game::Player",
                {FieldRecord{"name", "std::string", "\"\"", false},
                 FieldRecord{"level", "i32", "0", false},
                 FieldRecord{"inventory", "Inventory", "{}", true}}));
    reg.save(mk("inventory", 1002, "game::Inventory", {}));

    auto written = generate(reg.load_all(), td.p / "generated");
    // 2 个类型 → registry + 每类型 3 个片段（typeid / typedesc / fields）
    CHECK_MSG(written.size() == 7, "应生成 registry.gen.hpp + 2×3 个每类型片段");

    std::string r = read_text(td.p / "generated" / "registry.gen.hpp");
    CHECK_MSG(has(r, kGeneratedMarker), "registry.gen.hpp 顶部必须有自动生成标记");
    // C7：单体 registry 里不得再出现任何类型特化（它会在第一个类型定义后就被包含）
    CHECK_MSG(!has(r, "template<>"),
              "registry.gen.hpp 不得含任何类型特化（C7：已拆到每类型片段）");
    CHECK_MSG(has(r, "typeid.inc") && has(r, "typedesc.inc"),
              "registry.gen.hpp 注释须指向两个片段");
    CHECK_MSG(has(r, "#define SP_GEN_TYPES(X__) \\"), "必须有注册列表宏");
    CHECK_MSG(has(r, "X__(::game::Player,    Player) \\"), "列表第一列为限定名、第二列为短名");
    CHECK_MSG(has(r, "X__(::game::Inventory, Inventory)"), "最后一行不带续行符");
    CHECK_MSG(has(r, "#define SP_GEN_INIT(reg) \\"), "必须有 SP_GEN_INIT");
    CHECK_MSG(has(r, "::sp::detail::sp_gen_register(reg, SP_GEN_TYPES)"), "SP_GEN_INIT 形态固定");

    // C2：TypeID_t 特化——限定名、id 取 typeId、kind 固定
    // 特化写在 namespace sp 内（全局限定写法 template<> struct ::sp::X<T> {} 被 GCC 拒绝，
    // 实测 build 20261204-0107），所以断言按 namespace sp + 非限定特化名来写。
    std::string pt = read_text(td.p / "generated" / "player.typeid.inc");
    CHECK_MSG(has(pt, kGeneratedMarker), "player.typeid.inc 顶部必须有自动生成标记");
    CHECK_MSG(has(pt, "#pragma once"), "typeid.inc 可能被多份 .hpp 包含，须 pragma once");
    CHECK_MSG(has(pt, "namespace sp {"), "特化必须开在 namespace sp 内");
    CHECK_MSG(has(pt, "template<> struct TypeID_t<::game::Player> {"),
              "显式特化的模板实参必须用限定名（契约 §3.1）");
    CHECK_MSG(has(pt, "constexpr inline static Sz      id   = 1001;"), "id 直接取 typeId");
    CHECK_MSG(has(pt, "constexpr inline static E_type::E kind = E_type::e_customType;"),
              "kind 必须是 e_customType");
    CHECK_MSG(has(pt, "};\n"), "特化体必须闭合");
    CHECK_MSG(has(pt, "} // namespace sp"), "namespace sp 必须闭合");
    // C7：注释必须写明“定义之前”
    CHECK_MSG(has(pt, "之前") && has(pt, "struct Player"),
              "typeid.inc 注释须写明它必须出现在 struct 定义之前（C7）");
    CHECK_MSG(!has(pt, "TypeDesc"), "typeid.inc 只放 TypeID_t（两处包含点必须分开）");

    // C2 修订：TypeDesc<T> : TypeDescCustom<T>
    std::string pd = read_text(td.p / "generated" / "player.typedesc.inc");
    CHECK_MSG(has(pd, kGeneratedMarker), "player.typedesc.inc 顶部必须有自动生成标记");
    CHECK_MSG(has(pd, "#pragma once"), "typedesc.inc 可能被多份 .hpp 包含，须 pragma once");
    CHECK_MSG(has(pd, "namespace sp {"), "特化必须开在 namespace sp 内");
    CHECK_MSG(has(pd, "template<> struct TypeDesc<::game::Player> : TypeDescCustom<::game::Player> {};"),
              "TypeDesc 特化形态必须是 TypeDescCustom 继承（契约 C2）");
    CHECK_MSG(has(pd, "} // namespace sp"), "namespace sp 必须闭合");
    // C7：注释必须写明“定义之后、依赖方之前”
    CHECK_MSG(has(pd, "之后") && has(pd, "之前"),
              "typedesc.inc 注释须写明「定义之后、依赖方之前」（C7）");
    CHECK_MSG(!has(pd, "TypeID_t"), "typedesc.inc 只放 TypeDesc（两处包含点必须分开）");

    std::string pf = read_text(td.p / "generated" / "player.fields.inc");
    CHECK_MSG(has(pf, kGeneratedMarker), "player.fields.inc 顶部必须有自动生成标记");
    CHECK_MSG(has(pf, "#define Xt_Player(X__) \\"), "字段宏名为 Xt_<短类名>");
    CHECK_MSG(has(pf, "    X__(std::string, name, \"\") \\"), "字段行形态 X__(type, name, default)");
    CHECK_MSG(has(pf, "    X__(i32, level, 0) \\"), "中间字段带续行符");
    CHECK_MSG(has(pf, "    X__(Inventory, inventory, {})\n"), "最后一行不带续行符");

    std::string inf = read_text(td.p / "generated" / "inventory.fields.inc");
    CHECK_MSG(has(inf, "#define Xt_Inventory(X__)\n"), "空类型仍需定义宏且不留续行符");
}

// 2. 确定性（契约 C5）：同输入两次生成逐字节相同；输入顺序打乱也相同
static void test_determinism() {
    std::cout << "[2] 确定性（契约 C5）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    auto p = mk("player", 1001, "game::Player",
                {FieldRecord{"name", "std::string", "\"\"", false}});
    auto z = mk("zeta", 1005, "game::Zeta", {FieldRecord{"score", "i64", "0", false}});
    reg.save(p);
    reg.save(z);

    auto recs = reg.load_all();
    auto f1 = render(recs);
    auto f2 = render(recs);
    CHECK_MSG(f1.size() == f2.size(), "两次渲染文件数应一致");
    for (std::size_t i = 0; i < std::min(f1.size(), f2.size()); ++i) {
        CHECK_MSG(f1[i].name == f2[i].name && f1[i].content == f2[i].content,
                  "同一输入两次渲染必须逐字节相同");
    }

    // 输入向量逆序 → 输出仍相同（按 typeId 升序）
    std::vector<TypeRecord> rev(recs.rbegin(), recs.rend());
    auto f3 = render(rev);
    CHECK_MSG(f3.size() == f1.size(), "逆序输入文件数应一致");
    for (std::size_t i = 0; i < std::min(f1.size(), f3.size()); ++i) {
        CHECK_MSG(f1[i].name == f3[i].name && f1[i].content == f3[i].content,
                  "输入顺序不得影响输出字节");
    }

    // 磁盘级：同目录连续生成两次
    generate(recs, td.p / "gen1");
    std::string a = read_text(td.p / "gen1" / "registry.gen.hpp");
    std::string b = read_text(td.p / "gen1" / "player.fields.inc");
    generate(recs, td.p / "gen1");
    CHECK_MSG(read_text(td.p / "gen1" / "registry.gen.hpp") == a, "重复生成 registry 应字节相同");
    CHECK_MSG(read_text(td.p / "gen1" / "player.fields.inc") == b, "重复生成 fields 应字节相同");
}

// 3. 文件写入顺序无关（磁盘层面：先写 z 再写 a）
static void test_file_order_independent() {
    std::cout << "[3] 登记文件写入顺序无关（契约 C5）\n";
    TempDir td;

    Registry ra(td.p / "A" / "registry" / "types");
    ra.save(mk("alpha", 1001, "game::Alpha", {FieldRecord{"x", "i32", "0", false}}));
    ra.save(mk("zeta", 1009, "game::Zeta", {FieldRecord{"y", "i32", "0", false}}));

    Registry rb(td.p / "B" / "registry" / "types");
    rb.save(mk("zeta", 1009, "game::Zeta", {FieldRecord{"y", "i32", "0", false}}));
    rb.save(mk("alpha", 1001, "game::Alpha", {FieldRecord{"x", "i32", "0", false}}));

    generate(ra.load_all(), td.p / "A" / "generated");
    generate(rb.load_all(), td.p / "B" / "generated");

    auto la = list_rel(td.p / "A" / "generated");
    auto lb = list_rel(td.p / "B" / "generated");
    CHECK_MSG(la == lb, "两种写入顺序应产出同一文件集合");
    for (auto const& n : la) {
        CHECK_MSG(read_text(td.p / "A" / "generated" / n) == read_text(td.p / "B" / "generated" / n),
                  "两种写入顺序的生成物应逐字节相同: " + n);
    }
}

// 4. 顺序不影响 ID + 非连续 ID（契约 C2 / C5 / C6）
//    C7 之后 ID 落在各类型的 <key>.typeid.inc 里，升序一致性改在 registry 列表上验证
//    （两者都来自同一个 active_sorted 输出，检查力度相同）。
static void test_order_and_sparse_ids() {
    std::cout << "[4] 顺序不影响 ID，非连续 ID 正确\n";
    TempDir td;

    std::vector<TypeRecord> recs = {
        mk("c-third", 2000, "game::C3", {FieldRecord{"c", "i32", "0", false}}),
        mk("a-first", 1001, "game::A1", {FieldRecord{"a", "i32", "0", false}}),
        mk("b-second", 1005, "game::B2", {FieldRecord{"b", "i32", "0", false}}),
    };

    auto f1 = render(recs);

    // 打乱顺序（升序、再逆序），ID 不得变化
    std::sort(recs.begin(), recs.end(),
              [](TypeRecord const& x, TypeRecord const& y) { return x.typeId < y.typeId; });
    std::string r2 = registry_of(render(recs));
    std::reverse(recs.begin(), recs.end());
    std::string r3 = registry_of(render(recs));

    std::string r1 = registry_of(f1);
    CHECK_MSG(r1 == r2, "类型列表顺序变化不得改变生成物");
    CHECK_MSG(r1 == r3, "类型列表逆序不得改变生成物");

    CHECK_MSG(has(typeid_of(f1, "a-first"), "id   = 1001;"), "1001 应原样使用");
    CHECK_MSG(has(typeid_of(f1, "b-second"), "id   = 1005;"), "1005 应原样使用（中间有空洞）");
    CHECK_MSG(has(typeid_of(f1, "c-third"), "id   = 2000;"), "2000 应原样使用（大跨空洞）");

    std::string all;
    for (auto const& f : f1) all += f.content;
    CHECK_MSG(!has(all, "id   = 1002;") && !has(all, "id   = 1006;"),
              "不得按顺序补号（不存在 1002/1006）");

    // 输出顺序按 typeId 升序（registry 列表与各片段共用同一排序）
    auto p1001 = r1.find("::game::A1");
    auto p1005 = r1.find("::game::B2");
    auto p2000 = r1.find("::game::C3");
    CHECK_MSG(p1001 != std::string::npos && p1001 < p1005 && p1005 < p2000,
              "注册列表必须按 typeId 升序输出");

    // 每个类型都有各自的三类片段，文件名用 key
    CHECK_MSG(f1.size() == 10, "3 个类型 × 3 个片段 + registry = 10 个文件");
    CHECK_MSG(fields_named(f1, "a-first").find("Xt_A1") != std::string::npos,
              "fields.inc 使用 <key>.fields.inc 且宏名取短类名");
    CHECK_MSG(typeid_of(f1, "a-first").find("TypeID_t<::game::A1>") != std::string::npos,
              "typeid.inc 使用 <key>.typeid.inc");
    CHECK_MSG(typedesc_of(f1, "a-first").find("TypeDesc<::game::A1>") != std::string::npos,
              "typedesc.inc 使用 <key>.typedesc.inc");
}

// 5. opaqueCpp 原文保留（计划 §5、§7.1）
static void test_opaque_cpp_verbatim() {
    std::cout << "[5] opaqueCpp 原文保留\n";
    TempDir td;

    TypeRecord t = mk("holder", 1001, "game::Holder",
                      {FieldRecord{"cfg", "std::map<std::string, int>", "{}", true},
                       FieldRecord{"pairs", "std::vector<std::pair<int, int>>", "{ {1, 2} }", true},
                       FieldRecord{"name", "std::string", "\"\"", false}});

    std::string f = fields_named(render({t}), "holder");
    CHECK_MSG(has(f, "X__(std::map<std::string, int>, cfg, {})"),
              "opaqueCpp 的 type 必须原样输出（含模板参数）");
    CHECK_MSG(has(f, "X__(std::vector<std::pair<int, int>>, pairs, { {1, 2} })"),
              "opaqueCpp 的 defaultValue 必须原样输出（不得改写为 {} 或去掉空格）");
    CHECK_MSG(has(f, "X__(std::string, name, \"\")"), "普通字段同样原样输出");
}

// 6. 墓碑跳过（契约 C6：仍占住 typeId，但不进生成物）
static void test_tombstone_skipped() {
    std::cout << "[6] 墓碑跳过（契约 C6）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(mk("player", 1001, "game::Player", {FieldRecord{"name", "std::string", "\"\"", false}}));
    reg.save(delete_it(mk("old-hero", 1002, "game::OldHero",
                          {FieldRecord{"gone", "i32", "0", false}})));

    auto recs = reg.load_all();
    CHECK_MSG(recs.size() == 2, "墓碑文件应仍被 load_all 读到（用于占位）");

    auto files = render(recs);
    // C7/C2：每类型 3 个片段，墓碑一个都不生成 → registry + player×3
    CHECK_MSG(files.size() == 4, "墓碑不生成任何每类型片段（只剩 registry + player×3）");

    std::string r = registry_of(files);
    CHECK_MSG(has(r, "::game::Player"), "活跃类型仍应正常输出");

    // 墓碑的痕迹不得出现在任何生成物（registry 已不含特化，必须跨文件查，否则断言会变空）
    std::string all;
    for (auto const& f : files) all += f.content;
    CHECK_MSG(!has(all, "OldHero"), "墓碑不得出现在任何生成物");
    CHECK_MSG(!has(all, "old-hero"), "墓碑 key 不得出现在任何生成物");
    CHECK_MSG(!has(all, "1002"), "墓碑 typeId 不得出现在任何生成物");

    CHECK_MSG(fields_named(files, "old-hero").empty(), "墓碑不得生成字段片段");
    CHECK_MSG(typeid_of(files, "old-hero").empty(), "墓碑不得生成 typeid 片段");
    CHECK_MSG(typedesc_of(files, "old-hero").empty(), "墓碑不得生成 typedesc 片段");

    generate(recs, td.p / "generated");
    CHECK_MSG(!fs::exists(td.p / "generated" / "old-hero.fields.inc"),
              "墓碑的 fields.inc 不应落盘");
    CHECK_MSG(!fs::exists(td.p / "generated" / "old-hero.typeid.inc"),
              "墓碑的 typeid.inc 不应落盘");
    CHECK_MSG(!fs::exists(td.p / "generated" / "old-hero.typedesc.inc"),
              "墓碑的 typedesc.inc 不应落盘");

    // typeId 仍被占住：新类型不可复用
    std::string w;
    try {
        reg.save(mk("fresh", 1002, "game::Fresh", {}));
    } catch (std::exception const& e) {
        w = e.what();
    }
    CHECK_MSG(w.find("1002") != std::string::npos, "墓碑 typeId 应仍被占住，实际: " + w);
}

// 7. 生成物边界（契约 C4/C8）：只写 generated/ 下生成物，手写 .hpp 字节不变
static void test_generated_dir_boundary() {
    std::cout << "[7] 生成物边界（契约 C4 / C8）\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    reg.save(mk("player", 1001, "game::Player", {FieldRecord{"name", "std::string", "\"\"", false}}));
    reg.save(mk("item", 1002, "game::Item", {FieldRecord{"id", "u32", "0", false}}));

    // 手写类型头文件：生成前后必须字节不变
    std::string handWritten = "// 手写外壳，生成器不得覆盖\n#pragma once\nnamespace game { struct Player {}; }\n";
    fs::path hpp = td.p / "include" / "game" / "Player.hpp";
    write_text(hpp, handWritten);

    auto before = list_rel(td.p);
    auto written = generate(reg.load_all(), td.p / "generated");
    auto after = list_rel(td.p);

    CHECK_MSG(read_text(hpp) == handWritten, "手写 .hpp 必须字节不变");

    // 新增文件必须全部位于 generated/ 下
    for (auto const& n : after) {
        if (std::find(before.begin(), before.end(), n) != before.end()) continue;
        CHECK_MSG(n.rfind("generated/", 0) == 0, "只允许在 generated/ 下新增文件，实际: " + n);
    }
    // 已存在的非生成文件不得被改写
    for (auto const& n : before) {
        if (n.rfind("generated/", 0) == 0) continue;
        CHECK_MSG(std::find(after.begin(), after.end(), n) != after.end(),
                  "已有文件不应消失: " + n);
    }

    // 落盘文件名只允许 registry.gen.hpp 与三类每类型片段（C8）
    CHECK_MSG(written.size() == 7, "2 个类型 → 1 + 2×3 个文件");
    for (auto const& p : written) {
        CHECK_MSG(p.parent_path() == (td.p / "generated"), "落盘路径必须在 generated/ 下");
        std::string n = p.filename().string();
        bool suffixed = ends_with(n, ".fields.inc") || ends_with(n, ".typeid.inc") ||
                        ends_with(n, ".typedesc.inc");
        CHECK_MSG(n == "registry.gen.hpp" || suffixed,
                  "只允许 registry.gen.hpp 与 <key>.{fields,typeid,typedesc}.inc，实际: " + n);
        CHECK_MSG(n != "Player.hpp", "不得生成手写类型 .hpp");
    }
}

// 8. 特殊字符：引号 / 反斜杠原样保留，不被二次转义
static void test_special_chars() {
    std::cout << "[8] 特殊字符转义\n";
    TempDir td;

    // defaultValue 里含已转义的引号（C++ 原文"say \"hi\""）与双反斜杠路径
    TypeRecord t = mk("note", 1001, "game::Note",
                      {FieldRecord{"text", "std::string", "\"say \\\"hi\\\"\"", false},
                       FieldRecord{"path", "std::string", "\"C:\\\\tmp\\\\file\"", false}});

    std::string f = fields_named(render({t}), "note");

    CHECK_MSG(has(f, "X__(std::string, text, \"say \\\"hi\\\"\")"),
              "含转义引号的默认值必须原样输出");
    CHECK_MSG(has(f, "X__(std::string, path, \"C:\\\\tmp\\\\file\")"),
              "含反斜杠的默认值必须原样输出");
    // 二次转义（\" 变成 \\"）会破坏 C++ 字面量
    CHECK_MSG(!has(f, "\\\\\""), "不得把转义引号再转义一次（出现 \\\\\"）");
    CHECK_MSG(!has(f, "\\\\\\\\"), "不得把双反斜杠再翻倍（出现 \\\\\\\\）");
}

// 9. 空默认值 / 空类型的边界
static void test_empty_default_and_type() {
    std::cout << "[9] 空默认值与空字段\n";
    TempDir td;

    TypeRecord t = mk("bare", 1001, "game::Bare", {FieldRecord{"x", "i32", "", false}});
    std::string f = fields_named(render({t}), "bare");
    CHECK_MSG(has(f, "X__(i32, x, {})"), "空 defaultValue 输出 {}（值初始化）");

    TypeRecord empty = mk("nothing", 1002, "game::Nothing", {});
    std::string e = fields_named(render({empty}), "nothing");
    CHECK_MSG(has(e, "#define Xt_Nothing(X__)\n"), "空字段类型输出无体的宏定义");
    CHECK_MSG(!has(e, "Xt_Nothing(X__) \\"), "空字段类型不得留续行符");
}

// ============================== 追加用例（TDD 补测，接缝 S4） ==============================

static std::size_t count_named(std::vector<GeneratedFile> const& files, std::string const& n) {
    std::size_t c = 0;
    for (auto const& f : files) {
        if (f.name == n) ++c;
    }
    return c;
}

static std::string concat_all(std::vector<GeneratedFile> const& files) {
    std::string all;
    for (auto const& f : files) all += f.content;
    return all;
}

// 逐文件比较两批生成物；不一致时把下标与文件名报出来，便于定位。
static bool files_equal(std::vector<GeneratedFile> const& a, std::vector<GeneratedFile> const& b,
                        std::string const& what) {
    if (a.size() != b.size()) {
        CHECK_MSG(false, what + "：产物个数不同 " + std::to_string(a.size()) + " vs " +
                             std::to_string(b.size()));
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].name != b[i].name) {
            CHECK_MSG(false, what + "：第 " + std::to_string(i) + " 个产物文件名不同 (" + a[i].name +
                                 " vs " + b[i].name + ")");
            return false;
        }
        if (a[i].content != b[i].content) {
            CHECK_MSG(false, what + "：产物字节不同 (" + a[i].name + ")");
            return false;
        }
    }
    return true;
}

// 10. （P0 / 契约 C2）每类型两片段矩阵：
//     - registry.gen.hpp 含 SP_GEN_TYPES / SP_GEN_INIT，且不含任何特化（C7）
//     - <key>.typeid.inc 内是该类型的显式 TypeID_t 特化，id 等于登记表 typeId
//     - <key>.typedesc.inc 内是该类型的 TypeDesc<T> : TypeDescCustom<T> 特化
//     - id 非连续（1001 / 1005 / 2000）时各用各的值，不得假设连续或按序号补号
//     - 片段之间不串味：一个类型的片段里不得出现另一个类型的名字或 id
static void test_c2_type_fragment_matrix() {
    std::cout << "[10] C2 两片段矩阵 / 非连续 id / TypeDesc 独立存在\n";

    std::vector<TypeRecord> recs = {
        mk("a-one", 1001, "game::A1", {FieldRecord{"a", "i32", "0", false}}),
        mk("b-two", 1005, "game::B2", {FieldRecord{"b", "i64", "0", false}}),
        mk("c-three", 2000, "game::C3", {}),
    };

    auto files = render(recs);
    CHECK_MSG(files.size() == 10, "registry + 3 个 active 类型 × 3 个片段");

    // registry.gen.hpp：两个宏，且不得含任何类型特化（C7 已把特化拆走）
    std::string r = registry_of(files);
    CHECK_MSG(has(r, "#define SP_GEN_TYPES(X__)"), "必须有 SP_GEN_TYPES");
    CHECK_MSG(has(r, "#define SP_GEN_INIT(reg)"), "必须有 SP_GEN_INIT");
    CHECK_MSG(!has(r, "template<>"), "registry.gen.hpp 不得含任何特化（C7）");
    CHECK_MSG(!has(r, "namespace sp {"), "registry.gen.hpp 不得开 namespace sp（特化在片段里）");

    std::size_t listed = 0;
    for (std::size_t p = r.find("X__("); p != std::string::npos; p = r.find("X__(", p + 1)) ++listed;
    CHECK_MSG(listed == 3, "SP_GEN_TYPES 每个 active 类型恰好一行，实际 " + std::to_string(listed));

    struct Case {
        char const* key;
        char const* q;
        std::uint32_t id;
    };
    Case const cases[] = {{"a-one", "::game::A1", 1001},
                          {"b-two", "::game::B2", 1005},
                          {"c-three", "::game::C3", 2000}};

    for (auto const& c : cases) {
        std::string const tn = std::string(c.key) + ".typeid.inc";
        std::string const dn = std::string(c.key) + ".typedesc.inc";
        CHECK_MSG(count_named(files, tn) == 1, "每个 active 类型必须恰好一个 typeid 片段");
        CHECK_MSG(count_named(files, dn) == 1, "每个 active 类型必须恰好一个 typedesc 片段");

        std::string t = typeid_of(files, c.key);
        std::string d = typedesc_of(files, c.key);

        // TypeID_t：全限定实参 + id 取登记表 typeId + kind 固定
        CHECK_MSG(has(t, std::string("template<> struct TypeID_t<") + c.q + "> {"),
                  "typeid 片段必须含该类型的显式 TypeID_t 特化（全限定名）");
        CHECK_MSG(has(t, "constexpr inline static Sz      id   = " + std::to_string(c.id) + ";"),
                  "id 必须等于登记表里的 typeId");
        CHECK_MSG(has(t, "E_type::e_customType"), "kind 必须是 e_customType");

        // TypeDesc：独立存在，且必须是 TypeDescCustom 继承形态
        CHECK_MSG(has(d, "TypeDesc"), "typedesc 片段必须真的含 TypeDesc 字样（不得只出 TypeID_t）");
        CHECK_MSG(has(d, std::string("template<> struct TypeDesc<") + c.q +
                            "> : TypeDescCustom<" + c.q + ">"),
                  "TypeDesc 特化必须是 TypeDescCustom<该类型> 继承形态");
        CHECK_MSG(!has(d, "TypeID_t"), "typedesc 片段不得混入 TypeID_t");

        // 片段之间不串味
        for (auto const& other : cases) {
            if (std::string(other.q) == c.q) continue;
            CHECK_MSG(!has(t, other.q), "typeid 片段不得提到其它类型");
            CHECK_MSG(!has(d, other.q), "typedesc 片段不得提到其它类型");
            CHECK_MSG(!has(t, "id   = " + std::to_string(other.id) + ";"),
                      "typeid 片段不得写入其它类型的 id");
        }
    }

    // 非连续 id：全部产物里只有 {1001,1005,2000}，没有按序号补出来的 1002/1003/1006
    std::string all = concat_all(files);
    for (std::uint32_t bogus : {1002u, 1003u, 1004u, 1006u, 2001u}) {
        CHECK_MSG(!has(all, "id   = " + std::to_string(bogus) + ";"),
                  "不得按序号补号，实际出现了 id = " + std::to_string(bogus));
    }
}

// 11. （P0 / 契约 C2「特化实参必须是限定名」）类名不含命名空间时，
//     生成物必须补 `::` 前缀；否则 namespace sp 内的 TypeID_t<Player> 指向 sp::Player，
//     手写 .hpp 一包含就编译失败（这正是「主用例编不过」的形态）。
static void test_c2_global_scope_class_name() {
    std::cout << "[11] C2 全局作用域类名必须全限定\n";
    TempDir td;
    Registry reg(td.p / "registry" / "types");

    // 登记表只校验 className 非空：无命名空间的类名是合法登记（cli 的 add --class Player 就长这样）
    reg.save(mk("player", 1001, "Player", {FieldRecord{"name", "std::string", "\"\"", false}}));
    auto recs = reg.load_all();
    CHECK_MSG(recs.size() == 1, "无命名空间的类名应当能登记");

    auto files = render(recs);
    std::string t = typeid_of(files, "player");
    std::string d = typedesc_of(files, "player");
    std::string r = registry_of(files);

    CHECK_MSG(has(t, "template<> struct TypeID_t<::Player> {"),
              "全局作用域类型必须写成 ::Player（否则特化落在 sp::Player）");
    // 只约束「特化声明」本身；片段注释里用短名讲 UseData 属于散文，不算违规。
    CHECK_MSG(!has(t, "template<> struct TypeID_t<Player> {"),
              "不得出现未全限定的 TypeID_t 特化");
    CHECK_MSG(has(d, "TypeDesc<::Player> : TypeDescCustom<::Player>"),
              "TypeDesc 特化同样必须全限定");
    CHECK_MSG(has(r, "X__(::Player, Player)"), "注册列表第一列必须是 ::Player");
    CHECK_MSG(!has(r, "X__(Player,"), "注册列表不得使用未全限定名");
}

// 12. （P1 / 契约 C5）确定性加强：全部产物（不只 registry）逐字节相同；
//     输入顺序的四种排列（原序 / 逆序 / 轮转 / 定种子洗牌）产物一致；
//     向量顺序按文件名升序；落盘两次全部字节相同。
static void test_c5_all_files_byte_identical() {
    std::cout << "[12] C5 全部产物逐字节确定\n";
    TempDir td;

    std::vector<TypeRecord> recs = {
        mk("zeta", 1005, "game::Zeta", {FieldRecord{"score", "i64", "0", false}}),
        mk("alpha", 1001, "game::Alpha",
           {FieldRecord{"name", "std::string", "\"\"", false},
            FieldRecord{"level", "i32", "0", false}}),
        mk("mid", 1002, "game::Mid", {}),
        mk("omega", 2000, "game::Omega", {FieldRecord{"flag", "bool", "false", false}}),
    };

    auto f1 = render(recs);
    auto f2 = render(recs);
    CHECK_MSG(files_equal(f1, f2, "同一输入两次 render"), "同一输入两次 render 必须逐字节相同");

    for (std::size_t i = 1; i < f1.size(); ++i) {
        CHECK_MSG(f1[i - 1].name < f1[i].name, "产物必须按文件名升序返回（C5）");
    }

    std::vector<std::vector<TypeRecord>> perms;
    {
        auto v = recs;
        std::reverse(v.begin(), v.end());
        perms.push_back(v);
    }
    {
        auto v = recs;
        std::rotate(v.begin(), v.begin() + 1, v.end());
        perms.push_back(v);
    }
    {
        auto v = recs;
        std::mt19937 g(20261204u);
        std::shuffle(v.begin(), v.end(), g);
        perms.push_back(v);
    }
    for (std::size_t k = 0; k < perms.size(); ++k) {
        CHECK_MSG(files_equal(f1, render(perms[k]), "输入排列 " + std::to_string(k)),
                  "输入顺序不得影响任何产物的字节");
    }

    // 磁盘级：同目录连续 generate 两次，全部文件字节相同
    auto w1 = generate(recs, td.p / "gen");
    std::vector<std::pair<std::string, std::string>> snap;
    for (auto const& p : w1) snap.push_back({p.filename().string(), read_text(p)});

    auto w2 = generate(recs, td.p / "gen");
    CHECK_MSG(w1.size() == w2.size(), "两次落盘的文件数应一致");
    CHECK_MSG(w1.size() == f1.size(), "落盘文件数应与 render 产物数一致");
    for (std::size_t i = 0; i < std::min(w1.size(), w2.size()); ++i) {
        CHECK_MSG(w1[i].filename() == w2[i].filename(), "两次落盘的文件顺序应一致");
        CHECK_MSG(read_text(w2[i]) == (i < snap.size() ? snap[i].second : std::string()),
                  "重复落盘必须逐字节相同: " + w2[i].filename().string());
    }
}

// 13. （P1 / 契约 C6）墓碑不进生成物，但 typeId 仍占位：
//     空出的号不得被压缩给后面的 active 类型（1002 是墓碑 → 1003 仍是 1003）。
static void test_c6_tombstone_keeps_hole() {
    std::cout << "[13] C6 墓碑占号不被压缩\n";
    TempDir td;

    std::vector<TypeRecord> recs = {
        mk("alpha", 1001, "game::Alpha", {FieldRecord{"a", "i32", "0", false}}),
        delete_it(mk("old-one", 1002, "game::OldOne", {FieldRecord{"gone", "i32", "0", false}})),
        mk("beta", 1003, "game::Beta", {FieldRecord{"b", "i32", "0", false}}),
    };

    auto files = render(recs);
    // registry + alpha×3 + beta×3
    CHECK_MSG(files.size() == 7, "墓碑不产生任何每类型片段");

    std::string all = concat_all(files);
    CHECK_MSG(!has(all, "OldOne"), "墓碑类名不得出现在任何生成物");
    CHECK_MSG(!has(all, "old-one"), "墓碑 key 不得出现在任何生成物");
    CHECK_MSG(!has(all, "id   = 1002;"), "墓碑 typeId 不得出现在任何特化里");

    CHECK_MSG(count_named(files, "old-one.typeid.inc") == 0, "墓碑不生成 typeid 片段");
    CHECK_MSG(count_named(files, "old-one.typedesc.inc") == 0, "墓碑不生成 typedesc 片段");
    CHECK_MSG(count_named(files, "old-one.fields.inc") == 0, "墓碑不生成 fields 片段");

    // 空号不被压缩：beta 仍是 1003
    CHECK_MSG(has(typeid_of(files, "beta"), "id   = 1003;"),
              "墓碑之后的 active 类型必须保留自己的 typeId，不得压缩填补空号");
    CHECK_MSG(!has(typeid_of(files, "beta"), "id   = 1002;"), "不得把墓碑的号让给后面的类型");

    // 注册列表只列 active，且按 typeId 升序
    std::string r = registry_of(files);
    auto pa = r.find("::game::Alpha");
    auto pb = r.find("::game::Beta");
    CHECK_MSG(pa != std::string::npos && pb != std::string::npos && pa < pb,
              "注册列表只含 active 类型且按 typeId 升序");
}

// 14. （P2 / 契约 C4）只写四类生成物；opaqueCpp 的 type/defaultValue 原样、单行输出；
//     空登记表只产出 registry.gen.hpp 且宏仍可用。
static void test_c4_opaque_line_and_empty_registry() {
    std::cout << "[14] C4 opaqueCpp 原样单行 / 空登记表\n";

    TypeRecord t = mk("holder", 1001, "game::Holder",
                      {FieldRecord{"cfg", "std::map<std::string, int>",
                                   "{ {\"k\", 1}, {\"k2\", 2} }", true},
                       FieldRecord{"name", "std::string", "\"\"", false}});
    std::string f = fields_named(render({t}), "holder");
    // 三实参必须落在同一行：类型里的逗号/花括号不得被换行或再转义拆坏。
    // cfg 后面还有 name，所以本行以续行符结尾（字段之间用 " \\\n" 连接）。
    CHECK_MSG(has(f, "    X__(std::map<std::string, int>, cfg, { {\"k\", 1}, {\"k2\", 2} }) \\\n"),
              "opaqueCpp 的 type 与 defaultValue 必须原样输出且保持单行");
    CHECK_MSG(!has(f, "{\"k\", 1},\n"), "X__ 的三个实参不得被换行拆开");
    CHECK_MSG(!has(f, "\\\""), "不得把普通引号再次转义");

    // 空登记表：只有 registry.gen.hpp，两个宏仍在（否则手写 .hpp 无法无条件包含）
    auto empty = render({});
    CHECK_MSG(empty.size() == 1, "空登记表只产出 registry.gen.hpp");
    CHECK_MSG(empty[0].name == "registry.gen.hpp", "唯一产物是 registry.gen.hpp");
    CHECK_MSG(has(empty[0].content, "#define SP_GEN_TYPES(X__)"), "空表的 SP_GEN_TYPES 仍须有定义");
    CHECK_MSG(has(empty[0].content, "SP_GEN_INIT"), "空表的 SP_GEN_INIT 仍须存在");

    // 空登记表落盘：只写一个文件，且不删除/改动目录里已有文件
    TempDir td;
    write_text(td.p / "generated" / "handwritten.hpp", "// 手写\n");
    auto written = generate({}, td.p / "generated");
    CHECK_MSG(written.size() == 1, "空表落盘只写一个文件");
    CHECK_MSG(read_text(td.p / "generated" / "handwritten.hpp") == "// 手写\n",
              "generate 不得改动目录里已有的手写文件");
}

int main() {
    std::cout << "===== T5 生成器测试 =====\n";
    test_output_shape();
    test_determinism();
    test_file_order_independent();
    test_order_and_sparse_ids();
    test_opaque_cpp_verbatim();
    test_tombstone_skipped();
    test_generated_dir_boundary();
    test_special_chars();
    test_empty_default_and_type();
    test_c2_type_fragment_matrix();
    test_c2_global_scope_class_name();
    test_c5_all_files_byte_identical();
    test_c6_tombstone_keeps_hole();
    test_c4_opaque_line_and_empty_registry();

    std::cout << "===== " << (g_failed == 0 ? "全部通过" : "存在失败") << "：共 "
              << g_checks << " 项检查，失败 " << g_failed << " 项 =====\n";
    return g_failed == 0 ? 0 : 1;
}
