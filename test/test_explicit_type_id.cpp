// test/test_explicit_type_id.cpp
// T6：运行时显式 ID 支持（依据 .docs/plan/2026-12-04-type-registry-and-versioning.md §11 Task 6
// 与冻结契约 M3_PILOT/00_GOVERNANCE/T5_T6_CONTRACT.md）。
//
// 自带 main，不链接 test/test_main.cpp，不依赖 doctest —— 与 T1 风格一致：轻量断言 + 返回码。
//
// 覆盖：
//   1 非连续 ID（1001 / 1005 / 2000）注册与按 typeId 创建，且创建表以 typeId 为键
//   2 注册顺序无关（同一张表打乱顺序注册到另一个注册表，ID 与创建结果不变）
//   3 未注册 typeId 明确报错（抛 SpTypeError，不崩溃、不越界）
//   4 基类指针多态路由（Base* → 派生类），typeID/className/字段全部正确
//   5 类型改名（className 变）不影响 typeId，旧字节仍可加载（契约 C6）
//   6 兼容回归：沿用 Xt_CustomType 枚举通道的既有类型行为不变
//
// 说明（遗留债 R15）：test/test_data_definition.cpp 里那条“基类指针指向派生类”用例
// 因为 Animal 从未拿到真实 TypeID_t，语义上并不验证显式注册；本文件第 4 条用真实
// 显式注册 + 真实 creator 映射重写了这条验证。

#include <algorithm>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "00-demo-types/Data.hpp"          // 遗留通道回归：真实 demo 类型（由 Xt_CustomType 注册）
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkVersion.hpp"   // T10：版本演进路径的显式 ID 识别

// ===================== 轻量断言（不依赖 doctest） =====================
namespace {

int g_failed = 0;
int g_checks = 0;

#define SP_CHECK(cond)                                                              \
    do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failed;                                                             \
            std::cerr << "  FAIL " << __FILE__ << ":" << __LINE__ << "  ->  " #cond "\n"; \
        }                                                                           \
    } while (0)

void runCase(char const* name, void (*fn)()) {
    int const before = g_failed;
    std::cout << "[case] " << name << "\n";
    fn();
    std::cout << (g_failed == before ? "  ok\n" : "  FAILED\n");
}

} // namespace

// ===================== 显式 ID 通道的测试类型 =====================
// 显式特化必须写在 UseData 之前：UseData 展开的 typeID() 会立刻实例化 TypeID_t<T>。
// 这些类型不进入 Xt_CustomType（契约 C1：两条通道互斥），ID 由特化显式给出。
namespace sp {

struct ExpAlpha;
struct ExpBeta;
struct ExpGamma;
struct ExpDog;
struct UnregisteredGhost;
struct RenameBefore;
struct RenameAfter;

// 非连续、带空洞：1001 / 1005 / 2000
template<> struct TypeID_t<ExpAlpha> {
    constexpr inline static Sz      id = 1001;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<ExpBeta> {
    constexpr inline static Sz      id = 1005;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<ExpGamma> {
    constexpr inline static Sz      id = 2000;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
// 基类指针多态路由用（Base* 指向它）
template<> struct TypeID_t<ExpDog> {
    constexpr inline static Sz      id = 1009;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
// 永远不注册：用于验证“未注册 typeId 必须报错”
template<> struct TypeID_t<UnregisteredGhost> {
    constexpr inline static Sz      id = 4000;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
// 改名不改 ID：两个类只是 className 不同，typeId 同为 3000（契约 C6）
template<> struct TypeID_t<RenameBefore> {
    constexpr inline static Sz      id = 3000;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<RenameAfter> {
    constexpr inline static Sz      id = 3000;
    constexpr inline static E_type::E kind = E_type::e_customType;
};

struct ExpAlpha : public Base {
#define Xt_ExpAlpha(X__) \
    X__(i32, hp, 0) \
    X__(std::string, name, "")
    ExpAlpha() = default;
    UseData(ExpAlpha);
};

struct ExpBeta : public Base {
#define Xt_ExpBeta(X__) \
    X__(i32, ammo, 0) \
    X__(f64, speed, 0.0)
    ExpBeta() = default;
    UseData(ExpBeta);
};

struct ExpGamma : public Base {
#define Xt_ExpGamma(X__) \
    X__(i32, level, 0)
    ExpGamma() = default;
    UseData(ExpGamma);
};

struct ExpDog : public Base {
#define Xt_ExpDog(X__) \
    X__(std::string, breed, "") \
    X__(i32, age, 0)
    ExpDog() = default;
    UseData(ExpDog);
};

struct UnregisteredGhost : public Base {
#define Xt_UnregisteredGhost(X__) \
    X__(i32, hp, 0)
    UnregisteredGhost() = default;
    UseData(UnregisteredGhost);
};

struct RenameBefore : public Base {
#define Xt_RenameBefore(X__) \
    X__(i32, level, 0)
    RenameBefore() = default;
    UseData(RenameBefore);
};

struct RenameAfter : public Base {
#define Xt_RenameAfter(X__) \
    X__(i32, level, 0)
    RenameAfter() = default;
    UseData(RenameAfter);
};

} // namespace sp

// ===================== 版本演进用的显式 ID 类型（T10） =====================
// 缺陷复现：StreamPunkVersion.hpp 的 isCustomToken 只认 [Base+1, e_customType) 枚举区间，
// 显式 ID 的自定义类型作为**字段**时被判成标量 —— 缺省值/读写/迁移全部走错分支。
// Inventory(typeId 1101) 被 Player(typeId 1102) 持有，正是计划 §5 的形态。
// 号段取 1101/1102：1001/1005/1009/2000/3000/4000 已被上面的用例占用，同 ID 会撞号。
namespace sp {

struct InventoryV1;
struct InventoryV2;
struct PlayerV1;
struct PlayerV2;

template<> struct TypeID_t<InventoryV1> {
    constexpr inline static Sz      id = 1101;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<InventoryV2> {   // 同一个类型演进到 v2：ID 不变
    constexpr inline static Sz      id = 1101;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<PlayerV1> {
    constexpr inline static Sz      id = 1102;
    constexpr inline static E_type::E kind = E_type::e_customType;
};
template<> struct TypeID_t<PlayerV2> {      // 同一个类型演进到 v2：ID 不变
    constexpr inline static Sz      id = 1102;
    constexpr inline static E_type::E kind = E_type::e_customType;
};

struct InventoryV1 : public Base {
#define Xt_InventoryV1(X__) \
    X__(i32, hp, 0)
    InventoryV1() = default;
    UseData(InventoryV1);
};

// v2 在 Inventory 里新增 armor：结构变化只体现在注册表元数据里，字段 desc 仍只有 [1101]
struct InventoryV2 : public Base {
#define Xt_InventoryV2(X__) \
    X__(i32, hp, 0) \
    X__(i32, armor, 0)
    InventoryV2() = default;
    UseData(InventoryV2);
};

} // namespace sp

// 显式通道类型的 TypeDesc 特化：非 Xt_CustomType 的类型不会被 X_CustomTypeDesc 覆盖，
// 而被当作字段时 UseData 的 _desc 需要它（正式产物应由 T5 生成物提供，这里按同样形态手写）。
// 值 = 单个 typeID token，与版本引擎「自定义对象字段 desc = [typeID]」的约定一致。
namespace sp {
template<> struct TypeDesc<InventoryV1> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(1101) };
};
template<> struct TypeDesc<InventoryV2> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(1101) };
};

struct PlayerV1 : public Base {
#define Xt_PlayerV1(X__) \
    X__(std::string, name, "") \
    X__(InventoryV1, inv, {})
    PlayerV1() = default;
    UseData(PlayerV1);
};

// 外层字段与外层类型都没变，唯一变化在被嵌套的 Inventory
struct PlayerV2 : public Base {
#define Xt_PlayerV2(X__) \
    X__(std::string, name, "") \
    X__(InventoryV2, inv, {})
    PlayerV2() = default;
    UseData(PlayerV2);
};

} // namespace sp

// ===================== 模拟生成物（严格按契约 C2 §3.2 的形态） =====================
// 正式产物是 generated/registry.gen.hpp（T5 产出）；这里手写同样形态，验证运行时能消费它。
#define SP_GEN_TYPES(X__)   \
    X__(::sp::ExpAlpha, ExpAlpha) \
    X__(::sp::ExpBeta,  ExpBeta)  \
    X__(::sp::ExpGamma, ExpGamma) \
    X__(::sp::ExpDog,   ExpDog)   \
    X__(::sp::RenameAfter, RenameAfter)

#define SP_GEN_INIT(reg) \
    ::sp::detail::sp_gen_register(reg, SP_GEN_TYPES)

// 同一张表、顺序打乱：用于验证“注册顺序不影响 ID”。
#define SP_GEN_TYPES_SHUFFLED(X__) \
    X__(::sp::RenameAfter, RenameAfter) \
    X__(::sp::ExpGamma, ExpGamma)       \
    X__(::sp::ExpDog,   ExpDog)         \
    X__(::sp::ExpBeta,  ExpBeta)        \
    X__(::sp::ExpAlpha, ExpAlpha)

#define SP_GEN_INIT_SHUFFLED(reg) \
    ::sp::detail::sp_gen_register(reg, SP_GEN_TYPES_SHUFFLED)

// ===================== 工具 =====================
namespace {

using Bytes = std::string;

template<typename T>
Bytes writeBytes(T const& v) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    {
        sp::O o(ss);
        o << v;
    }
    return ss.str();
}

// 以 Base* 读回：走 typeId → creator 映射，真实多态路由
sp::Sptr<sp::Base> readPolymorphic(Bytes const& bytes) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);
    sp::I in(ss);
    sp::Sptr<sp::Base> v;
    in >> v;
    return v;
}

template<typename T>
sp::Sptr<sp::Base> asBase(std::shared_ptr<T> const& p) {
    return std::static_pointer_cast<sp::Base>(p);
}

// record body（不含数据头）：版本引擎吃 std::vector<uint8_t>，这里在 writeBytes 之上转换
template<typename T>
std::vector<uint8_t> writeBody(T const& v) {
    Bytes s = writeBytes(v);
    return std::vector<uint8_t>(s.begin(), s.end());
}

template<typename T>
T readBody(std::vector<uint8_t> const& bytes) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(reinterpret_cast<char const*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);
    sp::I in(ss);
    T obj;
    in >> obj;
    return obj;
}

// 按 (typeID, structVer) 发布版本元数据。addType 只发 structVer=0，
// 要覆盖多版本演进必须手发（指纹同 addType 的算法）。
template<typename T>
void publishVersion(sp_version::VersionSchemaRegistry& reg, uint32_t structVer) {
    sp_version::TypeVersion tv;
    tv.meta = sp_version::captureTypeMeta<T>(structVer);
    tv.fingerprint = sp_version::computeFingerprint(tv.meta);
    reg.publish(std::move(tv));
}

inline void publishMeta(sp_version::VersionSchemaRegistry& reg, sp_version::TypeVersionMeta meta) {
    sp_version::TypeVersion tv;
    tv.meta = std::move(meta);
    tv.fingerprint = sp_version::computeFingerprint(tv.meta);
    reg.publish(std::move(tv));
}

// ===================== 1 非连续 ID =====================
void caseNonContiguousId() {
    SP_CHECK(sp::TypeID_t<sp::ExpAlpha>::id == 1001);
    SP_CHECK(sp::TypeID_t<sp::ExpBeta>::id  == 1005);
    SP_CHECK(sp::TypeID_t<sp::ExpGamma>::id == 2000);

    // 创建函数表以 typeId 为键（不是 id - 起始值 的下标）：三条都在，且没有错位
    auto& creators = sp::detail::all_custom_creator_pfn();
    SP_CHECK(creators.count(1001) == 1);
    SP_CHECK(creators.count(1005) == 1);
    SP_CHECK(creators.count(2000) == 1);
    SP_CHECK(creators.count(0) == 0);

    {
        auto src = std::make_shared<sp::ExpAlpha>();
        src->hp = 42; src->name = "alpha";
        auto dst = readPolymorphic(writeBytes(asBase(src)));
        auto* p = dynamic_cast<sp::ExpAlpha*>(dst.get());
        SP_CHECK(p != nullptr);
        SP_CHECK(dst->typeID() == 1001);
        if (p) { SP_CHECK(p->hp == 42); SP_CHECK(p->name == "alpha"); }
    }
    {
        auto src = std::make_shared<sp::ExpBeta>();
        src->ammo = 7; src->speed = 2.5;
        auto dst = readPolymorphic(writeBytes(asBase(src)));
        auto* p = dynamic_cast<sp::ExpBeta*>(dst.get());
        SP_CHECK(p != nullptr);
        SP_CHECK(dst->typeID() == 1005);
        if (p) { SP_CHECK(p->ammo == 7); SP_CHECK(p->speed == 2.5); }
    }
    {
        auto src = std::make_shared<sp::ExpGamma>();
        src->level = 99;
        auto dst = readPolymorphic(writeBytes(asBase(src)));
        auto* p = dynamic_cast<sp::ExpGamma*>(dst.get());
        SP_CHECK(p != nullptr);
        SP_CHECK(dst->typeID() == 2000);
        if (p) { SP_CHECK(p->level == 99); }
    }
}

// ===================== 2 注册顺序无关 =====================
void caseOrderIndependent() {
    // 打乱顺序注册到另一个注册表：ID 来自 TypeID_t 显式特化，与顺序无关；
    // 同一份字节也必须仍能按 typeId 创建出正确类型。
    auto* saved = sp::_sp_registry_ptr();
    sp::SpRegistry reg2;
    SP_GEN_INIT_SHUFFLED(&reg2);

    SP_CHECK(sp::TypeID_t<sp::ExpAlpha>::id == 1001);
    SP_CHECK(sp::TypeID_t<sp::ExpBeta>::id  == 1005);
    SP_CHECK(sp::TypeID_t<sp::ExpGamma>::id == 2000);

    auto src = std::make_shared<sp::ExpGamma>();
    src->level = 123;
    Bytes bytes = writeBytes(asBase(src));

    auto dst = readPolymorphic(bytes);   // 当前注册表 = reg2（打乱顺序注册的）
    auto* p = dynamic_cast<sp::ExpGamma*>(dst.get());
    SP_CHECK(p != nullptr);
    if (p) { SP_CHECK(p->level == 123); }

    sp::_sp_registry_ptr() = saved;
}

// ===================== 3 未注册 typeId =====================
void caseUnregisteredId() {
    // UnregisteredGhost 的 typeId = 4000 从未注册；写入是合法的（只写 typeID + 数据），
    // 读取时必须报明确错误，而不是越界访问或崩溃。
    auto src = std::make_shared<sp::UnregisteredGhost>();
    src->hp = 5;
    Bytes bytes = writeBytes(asBase(src));

    bool thrown = false;
    std::string what;
    try {
        readPolymorphic(bytes);
    } catch (sp::SpTypeError const& e) {
        thrown = true;
        what = e.what();
    }
    SP_CHECK(thrown);
    // 报错里带出具体 typeID，便于定位
    SP_CHECK(what.find("4000") != std::string::npos);

    // 抛错之后注册表仍然可用（没有被破坏）
    auto gamma = std::make_shared<sp::ExpGamma>();
    gamma->level = 1;
    auto back = readPolymorphic(writeBytes(asBase(gamma)));
    SP_CHECK(dynamic_cast<sp::ExpGamma*>(back.get()) != nullptr);
}

// ===================== 4 基类指针多态路由（重点） =====================
void caseBasePointerRouting() {
    sp::Sptr<sp::Base> src = std::make_shared<sp::ExpDog>();
    auto* dog = static_cast<sp::ExpDog*>(src.get());
    dog->breed = "Husky";
    dog->age = 3;

    Bytes bytes = writeBytes(src);        // src 的静态类型是 Sptr<Base>，走多态写出
    auto dst = readPolymorphic(bytes);

    SP_CHECK(dst != nullptr);
    SP_CHECK(dst->typeID() == 1009);      // 真实 typeId，而不是基类的 id
    SP_CHECK(std::string(dst->getClassName()) == "ExpDog");
    auto* got = dynamic_cast<sp::ExpDog*>(dst.get());
    SP_CHECK(got != nullptr);             // 反序列化后仍是派生类
    if (got) {
        SP_CHECK(got->breed == "Husky");
        SP_CHECK(got->age == 3);
    }
}

// ===================== 5 改名不影响 ID（契约 C6） =====================
void caseRenameKeepsTypeId() {
    // 写端用旧名字 RenameBefore（序列化只需要 typeID + 数据，无需注册）；
    // 读端已注册的新名字 RenameAfter 必须能加载同一份字节。
    SP_CHECK(std::string(sp::RenameBefore::_className) == "RenameBefore");
    SP_CHECK(std::string(sp::RenameAfter::_className)  == "RenameAfter");
    SP_CHECK(sp::TypeID_t<sp::RenameBefore>::id == sp::TypeID_t<sp::RenameAfter>::id);

    auto src = std::make_shared<sp::RenameBefore>();
    src->level = 77;
    Bytes bytes = writeBytes(asBase(src));

    auto dst = readPolymorphic(bytes);
    auto* p = dynamic_cast<sp::RenameAfter*>(dst.get());
    SP_CHECK(p != nullptr);
    if (p) { SP_CHECK(p->level == 77); }
    SP_CHECK(dst->typeID() == 3000);
    SP_CHECK(std::string(dst->getClassName()) == "RenameAfter");
}

// ===================== 6 遗留通道回归（Xt_CustomType） =====================
void caseLegacyChannel() {
    // 枚举通道的 typeId 仍是枚举值，且注册/创建行为不变
    static_assert(sp::TypeID_t<sp::MousePosition>::id == static_cast<sp::Sz>(sp::E_type::MousePosition),
                  "遗留通道的 typeId 必须仍等于 E_type 枚举值");
    static_assert(sp::TypeID_t<sp::MousePosition>::kind == sp::E_type::e_customType,
                  "遗留通道的 kind 必须仍是 e_customType");

    auto src = std::make_shared<sp::MousePosition>();
    src->x = 7;
    src->y = -3;

    auto dst = readPolymorphic(writeBytes(asBase(src)));
    auto* p = dynamic_cast<sp::MousePosition*>(dst.get());
    SP_CHECK(p != nullptr);
    if (p) { SP_CHECK(p->x == 7); SP_CHECK(p->y == -3); }
    SP_CHECK(dst->typeID() == static_cast<sp::Sz>(sp::E_type::MousePosition));
    SP_CHECK(std::string(dst->getClassName()) == "MousePosition");
}

// ===================== 7 显式 ID 类型作为字段：元数据捕获 =====================
void caseExplicitIdFieldMeta() {
    auto invMeta    = sp_version::captureTypeMeta<sp::InventoryV1>(1);
    auto playerMeta = sp_version::captureTypeMeta<sp::PlayerV1>(1);

    SP_CHECK(invMeta.typeID == 1101);
    SP_CHECK(playerMeta.typeID == 1102);
    SP_CHECK(playerMeta.fields.size() == 2);

    // 字段 desc 必须是 [1101]（自定义对象 = 单个 typeID），不是标量 token
    auto const* invField = sp_version::findFieldMeta(playerMeta, "inv");
    SP_CHECK(invField != nullptr);
    if (!invField) return;
    SP_CHECK((invField->desc == std::vector<sp::SpToken>{ 1101 }));
    SP_CHECK(invField->customTypeID == 1101);
}

// ===================== 8 SpValue 往返：嵌套的显式 ID 对象 =====================
void caseExplicitIdNestedRoundTrip() {
    using namespace sp_version;
    VersionSchemaRegistry reg;
    publishVersion<sp::InventoryV1>(reg, 1);          // 当前 Inventory 布局 = v1（只有 hp）
    auto playerMeta = captureTypeMeta<sp::PlayerV1>(1);
    publishMeta(reg, playerMeta);

    sp::PlayerV1 src;
    src.name = "hero";
    src.inv.hp = 42;
    auto body = writeBody(src);

    // 读：inv 必须被识别成对象（修之前这里抛 unsupported token）
    SpValue sv = spValueFromBytes(body, playerMeta, reg);
    auto const* root = sv.obj();
    SP_CHECK(root != nullptr);
    if (!root) return;
    SP_CHECK(root->count("inv") == 1);
    auto const* invObj = root->at("inv").obj();
    SP_CHECK(invObj != nullptr);
    if (invObj) {
        int64_t hp = 0;
        SP_CHECK(invObj->at("hp").toI64(hp));
        SP_CHECK(hp == 42);                           // 值完整保留，不是 0
    }

    // 写回：与原始 body 逐字节一致（嵌套字段没被当成标量写出）
    auto back = bytesFromSpValue(sv, playerMeta, reg);
    SP_CHECK(back == body);
    auto restored = readBody<sp::PlayerV1>(back);
    SP_CHECK(restored.name == "hero");
    SP_CHECK(restored.inv.hp == 42);
}

// ===================== 9 跨版本迁移：嵌套类型加字段 =====================
void caseExplicitIdNestedMigration() {
    using namespace sp_version;
    VersionSchemaRegistry reg;
    // 注册表里的“当前 Inventory 布局”= v2（含 armor）：desc 只有 typeID，布局只能问注册表
    publishVersion<sp::InventoryV2>(reg, 2);

    auto srcMeta = captureTypeMeta<sp::PlayerV1>(1);
    auto dstMeta = captureTypeMeta<sp::PlayerV2>(2);
    // 外层 desc 两侧都是 [1101] —— 差异只在 Inventory 自己的元数据里
    SP_CHECK(srcMeta.fields[1].desc == dstMeta.fields[1].desc);

    // 旧值：inv 只有 hp（Inventory v1 形状）
    SpValueObj invOld;
    invOld["hp"] = SpValue(int64_t(42));
    SpValueObj srcOld;
    srcOld["name"] = SpValue(std::string("hero"));
    srcOld["inv"]  = SpValue(invOld);

    MigrateResult r = migrate(SpValue(srcOld), srcMeta, dstMeta, VersionConfig{}, reg);

    auto const* outRoot = r.value.obj();
    SP_CHECK(outRoot != nullptr);
    if (!outRoot) return;
    auto const* outInv = outRoot->at("inv").obj();
    SP_CHECK(outInv != nullptr);
    if (outInv) {
        int64_t hp = 0;
        SP_CHECK(outInv->at("hp").toI64(hp));
        SP_CHECK(hp == 42);                            // 旧字段保留
        SP_CHECK(outInv->count("armor") == 1);         // 新字段被补上
        int64_t armor = -1;
        SP_CHECK(outInv->at("armor").toI64(armor));
        SP_CHECK(armor == 0);                          // 取默认值
    }

    // 按新布局写出，能被真实 PlayerV2 反序列化
    auto newBody = bytesFromSpValue(r.value, dstMeta, reg);
    auto p2 = readBody<sp::PlayerV2>(newBody);
    SP_CHECK(p2.name == "hero");
    SP_CHECK(p2.inv.hp == 42);
    SP_CHECK(p2.inv.armor == 0);
}

// ===================== 10 遗留通道回归：嵌套自定义对象字段 =====================
void caseLegacyNestedCustomField() {
    using namespace sp_version;
    VersionSchemaRegistry reg;
    // ShadowTestData 直接持有 MousePosition pos —— 两个都是 Xt_CustomType 枚举 ID
    publishVersion<sp::MousePosition>(reg, 1);
    auto meta = captureTypeMeta<sp::ShadowTestData>(1);

    sp::ShadowTestData src;
    src.numbers = {1, 2, 3};
    src.items   = {{7, "seven"}};
    src.optVal  = 5;
    src.pos.x   = 11;
    src.pos.y   = -22;

    auto body = writeBody(src);
    SpValue sv = spValueFromBytes(body, meta, reg);

    auto const* root = sv.obj();
    SP_CHECK(root != nullptr);
    if (!root) return;
    // 遗留通道仍按对象读（枚举区间短路在前，判定结果不变）
    auto const* posObj = root->at("pos").obj();
    SP_CHECK(posObj != nullptr);
    if (posObj) {
        int64_t x = 0, y = 0;
        SP_CHECK(posObj->at("x").toI64(x));
        SP_CHECK(posObj->at("y").toI64(y));
        SP_CHECK(x == 11);
        SP_CHECK(y == -22);
    }

    // 逐字节往返 + 真实对象还原
    auto back = bytesFromSpValue(sv, meta, reg);
    SP_CHECK(back == body);
    auto restored = readBody<sp::ShadowTestData>(back);
    SP_CHECK(restored.pos.x == 11);
    SP_CHECK(restored.pos.y == -22);
    SP_CHECK((restored.numbers == std::vector<sp::i32>{1, 2, 3}));
    SP_CHECK((restored.items == std::map<sp::i32, std::string>{{7, "seven"}}));
    SP_CHECK(restored.optVal == std::optional<sp::i32>(5));

    // 同版本 migrate：嵌套对象必须原值保留（desc 相同也走注册表递归，结果必须一致）
    MigrateResult r = migrate(sv, meta, meta, VersionConfig{}, reg);
    auto const* outRoot = r.value.obj();
    SP_CHECK(outRoot != nullptr);
    if (!outRoot) return;
    auto const* outPos = outRoot->at("pos").obj();
    SP_CHECK(outPos != nullptr);
    if (outPos) {
        int64_t x = 0;
        SP_CHECK(outPos->at("x").toI64(x));
        SP_CHECK(x == 11);
    }
}

} // namespace

// ===================== main =====================
int main() {
    std::cout << "=== test-explicit-type-id (T6: 运行时显式 ID) ===\n";

    // 同一个注册表：遗留通道（Xt_CustomType）+ 显式通道（C2 生成物形态）
    sp::SpRegistry reg;
    INIT_StreamPunk(&reg);
    SP_GEN_INIT(&reg);

    runCase("1 非连续 ID（1001/1005/2000）注册与按 typeId 创建", caseNonContiguousId);
    runCase("2 注册顺序无关", caseOrderIndependent);
    runCase("3 未注册 typeId 报明确错误", caseUnregisteredId);
    runCase("4 基类指针多态路由（Base* -> 派生类）", caseBasePointerRouting);
    runCase("5 类型改名不影响 typeId（旧字节仍可加载）", caseRenameKeepsTypeId);
    runCase("6 兼容回归：Xt_CustomType 枚举通道", caseLegacyChannel);
    runCase("7 显式 ID 类型作为字段：desc 带 1101 而非标量", caseExplicitIdFieldMeta);
    runCase("8 显式 ID 嵌套对象 SpValue 往返（值完整保留）", caseExplicitIdNestedRoundTrip);
    runCase("9 显式 ID 嵌套对象跨版本迁移（新字段取默认值）", caseExplicitIdNestedMigration);
    runCase("10 遗留通道嵌套对象字段回归", caseLegacyNestedCustomField);

    std::cout << "[summary] checks=" << g_checks << " failed=" << g_failed << "\n";
    if (g_failed != 0) {
        std::cerr << "test-explicit-type-id: FAILED\n";
        return 1;
    }
    std::cout << "test-explicit-type-id: ALL PASSED\n";
    return 0;
}
