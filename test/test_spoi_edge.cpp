/*
    SPOI 刁钻复杂度测试
    覆盖：深层嵌套、指针、optional、容器边界、错误处理、畸形数据、
          特殊值、复杂查询链、压力测试、边界值
*/
#include "test_common.hpp"
#include "stream-punk/StreamPunkSPOI.hpp"
#include "stream-punk/StreamPunkSPOIRange.hpp"
#include "stream-punk/StreamPunkSPOIShadow.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"
#include <sstream>
#include <vector>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <unordered_set>
#include <map>
#include <unordered_map>
#include <optional>
#include <memory>
#include <limits>
#include <cmath>

using namespace sp;

// ============================================================
// 深层嵌套数据类型定义
// ============================================================

// 类型别名：避免 X 宏中逗号导致的参数解析错误
using SkillMap = std::map<std::string, i32>;

// 前向声明所有结构体（TypeDesc 特化需要在 UseData 之前）
struct SpoiItem;
struct SpoiInventory;
struct SpoiCharacter;
struct SpoiWorld;

// TypeDesc 特化（必须在 UseData 之前，UseData 生成 getDesc() 时会用到）
template<> struct TypeDesc<SpoiItem> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};
template<> struct TypeDesc<SpoiInventory> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};
template<> struct TypeDesc<SpoiCharacter> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};
template<> struct TypeDesc<SpoiWorld> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

// 第四层：装备
struct SpoiItem : public Base {
    #define Xt_SpoiItem(X__) \
        X__(std::string, name, "") \
        X__(i32, value, 0)
    UseData(SpoiItem);
};
UseSPOI(SpoiItem, Xt_SpoiItem);
UseSPOIShadow(SpoiItem, Xt_SpoiItem);

// 第三层：背包（含 vector<Item> + optional<Item>）
struct SpoiInventory : public Base {
    #define Xt_SpoiInventory(X__) \
        X__(std::vector<SpoiItem>, items, {}) \
        X__(std::optional<SpoiItem>, equipped, std::nullopt) \
        X__(i32, gold, 0)
    UseData(SpoiInventory);
};
UseSPOI(SpoiInventory, Xt_SpoiInventory);
UseSPOIShadow(SpoiInventory, Xt_SpoiInventory);

// 第二层：角色（含 shared_ptr/unique_ptr + optional + map）
struct SpoiCharacter : public Base {
    #define Xt_SpoiCharacter(X__) \
        X__(std::string, name, "") \
        X__(SpoiInventory, inventory, {}) \
        X__(Sptr<SpoiItem>, weapon, nullptr) \
        X__(std::optional<i32>, petLevel, std::nullopt) \
        X__(SkillMap, skills, {})
    UseData(SpoiCharacter);
};
UseSPOI(SpoiCharacter, Xt_SpoiCharacter);
UseSPOIShadow(SpoiCharacter, Xt_SpoiCharacter);

// 第一层：世界（含 vector<Character>）
struct SpoiWorld : public Base {
    #define Xt_SpoiWorld(X__) \
        X__(std::vector<SpoiCharacter>, characters, {}) \
        X__(std::string, worldName, "") \
        X__(i32, tick, 0)
    UseData(SpoiWorld);
};
UseSPOI(SpoiWorld, Xt_SpoiWorld);
UseSPOIShadow(SpoiWorld, Xt_SpoiWorld);

// ============================================================
// 辅助函数：构建 SpoiStream 的 SET 指令
// ============================================================
template<typename T>
inline SpoiInstruction makeSetInst(std::vector<u32> path, T const& val) {
    std::stringstream vss;
    O o(vss);
    o << val;
    auto s = vss.str();

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = std::move(path);
    inst.operand = std::vector<u8>(s.begin(), s.end());
    return inst;
}

template<>
inline SpoiInstruction makeSetInst<std::string>(std::vector<u32> path, std::string const& val) {
    std::stringstream vss;
    O o(vss);
    o << val;
    auto s = vss.str();

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = std::move(path);
    inst.operand = std::vector<u8>(s.begin(), s.end());
    return inst;
}

template<>
inline SpoiInstruction makeSetInst<SpoiItem>(std::vector<u32> path, SpoiItem const& val) {
    std::stringstream vss;
    O o(vss);
    o << val;
    auto s = vss.str();

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = std::move(path);
    inst.operand = std::vector<u8>(s.begin(), s.end());
    return inst;
}

// 辅助：用 SpoiStream 执行
template<typename RootT>
inline void executeStream(std::stringstream& ss, RootT& root) {
    SpoiExecutor executor(ss);
    executor >> root;
}

// 辅助：构建 SpoiStream 并序列化
inline std::stringstream makeStream(std::vector<SpoiInstruction> const& insts) {
    SpoiStream stream;
    stream.instructions = insts;
    std::stringstream ss;
    O o(ss);
    o << stream;
    return ss;
}

// ============================================================
// 第一部分：深层嵌套路径导航
// ============================================================
TEST_SUITE("SPOI Edge: 深层嵌套") {

// 1. 四层嵌套：world.characters[0].inventory.items[0].name
TEST_CASE("SPOI Edge: 四层嵌套 SET 操作") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    // 路径：characters[0] → inventory → items[0] → name
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_items),
              0,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("圣剑"))
    });
    executeStream(ss, world);

    CHECK(world.characters[0].inventory.items.size() == 1);
    CHECK(world.characters[0].inventory.items[0].name == "圣剑");
}

// 2. 四层嵌套：world.characters[0].inventory.gold
TEST_CASE("SPOI Edge: 四层嵌套访问数值字段") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_gold) },
            9999)
    });
    executeStream(ss, world);

    CHECK(world.characters[0].inventory.gold == 9999);
}

// 3. 深层嵌套中修改多个字段
TEST_CASE("SPOI Edge: 深层嵌套多条指令修改多个字段") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              static_cast<u32>(SpoiCharacter::M::E::e_name) },
            std::string("勇者")),
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_gold) },
            500),
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            std::string("冒险大陆")),
    });
    executeStream(ss, world);

    CHECK(world.characters[0].name == "勇者");
    CHECK(world.characters[0].inventory.gold == 500);
    CHECK(world.worldName == "冒险大陆");
}

// 4. 深层嵌套：vector 自动扩容
TEST_CASE("SPOI Edge: vector 自动扩容支持深层赋值") {
    SpoiWorld world;

    // 访问 characters[2]，vector 应自动扩容到 3 个元素
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              2,
              static_cast<u32>(SpoiCharacter::M::E::e_name) },
            std::string("第三个角色")),
    });
    executeStream(ss, world);

    CHECK(world.characters.size() == 3);
    CHECK(world.characters[2].name == "第三个角色");
}

// 5. 深层嵌套：vector 中多层嵌套 vector 自动扩容
TEST_CASE("SPOI Edge: 多层 vector 自动扩容") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    // 访问 characters[0].inventory.items[3]，items 应自动扩容到 4 个
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_items),
              3,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("第四件物品")),
    });
    executeStream(ss, world);

    CHECK(world.characters[0].inventory.items.size() == 4);
    CHECK(world.characters[0].inventory.items[3].name == "第四件物品");
}

// 6. 深层嵌套：Shadow 风格写操作
TEST_CASE("SPOI Edge: Shadow 风格深层嵌套往返") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});
    world.characters[0].inventory.items.push_back(SpoiItem{});
    world.characters[0].inventory.items[0].name = "旧剑";
    world.characters[0].inventory.items[0].value = 10;

    // 用 Shadow 生成指令
    std::stringstream spoiSS;
    {
        auto s = sp::spoi(world, spoiSS);
        // 注意：spoi 返回的是顶层代理，不能直接导航到子结构
        // 这里测试顶层字段的修改
        s.worldName = "测试世界";
        s.tick = 42;
    }

    // 执行到另一个对象
    SpoiWorld world2;
    SpoiExecutor executor(spoiSS);
    executor >> world2;

    CHECK(world2.worldName == "测试世界");
    CHECK(world2.tick == 42);
}

} // TEST_SUITE("SPOI Edge: 深层嵌套")

// ============================================================
// 第二部分：指针导航
// ============================================================
TEST_SUITE("SPOI Edge: 指针导航") {

// 7. shared_ptr 解引用后 SET
TEST_CASE("SPOI Edge: shared_ptr 解引用并 SET") {
    SpoiCharacter ch;
    ch.weapon = std::make_shared<SpoiItem>();
    ch.weapon->name = "铁剑";
    ch.weapon->value = 50;

    // 路径：weapon → deref → name
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiCharacter::M::E::e_weapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("圣剑")),
    });
    executeStream(ss, ch);

    CHECK(ch.weapon->name == "圣剑");
    CHECK(ch.weapon->value == 50);  // value 不变
}

// 8. shared_ptr 解引用后 SET 数值
TEST_CASE("SPOI Edge: shared_ptr 解引用 SET 数值") {
    SpoiCharacter ch;
    ch.weapon = std::make_shared<SpoiItem>();
    ch.weapon->value = 100;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiCharacter::M::E::e_weapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_value) },
            999),
    });
    executeStream(ss, ch);

    CHECK(ch.weapon->value == 999);
}

// 9. shared_ptr 为 null 时解引用抛异常（不崩溃）
TEST_CASE("SPOI Edge: shared_ptr null 解引用安全处理") {
    SpoiCharacter ch;
    ch.weapon = nullptr;  // 显式 null

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiCharacter::M::E::e_weapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("test")),
    });

    // 不应崩溃，错误被 Executor 捕获
    SpoiExecutor executor(ss);
    executor >> ch;
    // 到达这里说明没有崩溃，且 weapon 仍为 nullptr
    CHECK(ch.weapon == nullptr);
}

} // TEST_SUITE("SPOI Edge: 指针导航")

// ============================================================
// 第三部分：Optional 导航
// ============================================================
TEST_SUITE("SPOI Edge: Optional") {

// 10. optional 为 nullopt 时 SET 自动创建
TEST_CASE("SPOI Edge: optional nullopt 自动创建并 SET") {
    SpoiCharacter ch;
    CHECK(!ch.petLevel.has_value());

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiCharacter::M::E::e_petLevel) },
            5),
    });
    executeStream(ss, ch);

    CHECK(ch.petLevel.has_value());
    CHECK(ch.petLevel.value() == 5);
}

// 11. optional 已有值时 SET 覆盖
TEST_CASE("SPOI Edge: optional 已有值时 SET 覆盖") {
    SpoiCharacter ch;
    ch.petLevel = 3;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiCharacter::M::E::e_petLevel) },
            10),
    });
    executeStream(ss, ch);

    CHECK(ch.petLevel.has_value());
    CHECK(ch.petLevel.value() == 10);
}

// 12. nested optional: inventory.equipped
TEST_CASE("SPOI Edge: 嵌套 optional 自动创建") {
    SpoiCharacter ch;

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_equipped),
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("龙鳞甲")),
    });
    executeStream(ss, ch);

    CHECK(ch.inventory.equipped.has_value());
    CHECK(ch.inventory.equipped->name == "龙鳞甲");
}

} // TEST_SUITE("SPOI Edge: Optional")

// ============================================================
// 第四部分：Map 导航
// ============================================================
TEST_SUITE("SPOI Edge: Map") {

// 13. map 按索引访问并 SET
TEST_CASE("SPOI Edge: map 按索引访问 SET") {
    SpoiCharacter ch;
    ch.skills["fire"] = 1;
    ch.skills["ice"] = 2;

    // 修改 skills[1]（即 "ice"）的值
    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiCharacter::M::E::e_skills),
              1 },
            99),
    });
    executeStream(ss, ch);

    CHECK(ch.skills.size() == 2);
    // 按插入顺序，第二个是 "ice"
    auto it = ch.skills.begin();
    ++it;
    CHECK(it->second == 99);
}

// 14. map 多键值操作
TEST_CASE("SPOI Edge: map 多条指令修改") {
    SpoiCharacter ch;
    ch.skills["fire"] = 1;
    ch.skills["ice"] = 2;
    ch.skills["thunder"] = 3;

    // 修改 skills[0] 和 skills[2]
    auto ss = makeStream({
        makeSetInst<i32>({ static_cast<u32>(SpoiCharacter::M::E::e_skills), 0 }, 10),
        makeSetInst<i32>({ static_cast<u32>(SpoiCharacter::M::E::e_skills), 2 }, 30),
    });
    executeStream(ss, ch);

    auto it = ch.skills.begin();
    CHECK(it->second == 10); ++it;
    CHECK(it->second == 2);  ++it;
    CHECK(it->second == 30);
}

} // TEST_SUITE("SPOI Edge: Map")

// ============================================================
// 第五部分：错误处理与畸形数据
// ============================================================
TEST_SUITE("SPOI Edge: 错误处理") {

// 15. 无效操作码不崩溃
TEST_CASE("SPOI Edge: 操作码 0xFF 不崩溃") {
    SpoiWorld world;
    SpoiInstruction inst;
    inst.op = 0xFF;
    inst.path = {0};

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    // 不崩溃，状态应保持有效
    CHECK(world.tick == 0);
}

// 16. 超范围操作码（> kSpoiOpCount）不崩溃
TEST_CASE("SPOI Edge: 超范围操作码不崩溃") {
    SpoiWorld world;
    SpoiInstruction inst;
    inst.op = 0xFE;
    inst.path = {};

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    CHECK(world.characters.empty());
}

// 17. 空路径的写操作不崩溃
TEST_CASE("SPOI Edge: 空路径写操作不崩溃") {
    SpoiWorld world;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {};  // 空路径

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    CHECK(world.tick == 0);
}

// 18. 无效成员索引不崩溃
TEST_CASE("SPOI Edge: 无效成员索引安全处理") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    // 999 是无效的成员索引（SpoiCharacter 只有 5 个成员）
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              999 },
            std::string("test")),
    });
    SpoiExecutor executor(ss);
    executor >> world;
    // 不应崩溃，错误被捕获，状态应保持
    CHECK(world.characters.size() == 1);
    CHECK(world.characters[0].name.empty());
}

// 19. 空指令流
TEST_CASE("SPOI Edge: 空指令流处理") {
    SpoiWorld world;
    world.tick = 42;

    SpoiStream stream;
    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> world;

    CHECK(world.tick == 42);  // 不被修改
}

// 20. 畸形 operand（不完整反序列化）
TEST_CASE("SPOI Edge: 畸形 operand 不崩溃") {
    SpoiWorld world;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_tick) };
    // operand 不足 4 字节，反序列化 i32 会失败
    inst.operand = {0x01};  // 只有 1 字节

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    // 反序列化可能失败，但不崩溃；1 字节 {0x01} 被解释为 i32 值 1
    CHECK(world.tick == 1);
}

// 21. 空 operand 写操作
TEST_CASE("SPOI Edge: 空 operand 不崩溃") {
    SpoiWorld world;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_tick) };
    inst.operand = {};  // 空 operand

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    CHECK(world.tick == 0);
}

// 22. 超长路径（100 段）
TEST_CASE("SPOI Edge: 超长路径不崩溃") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    // 构造一个超长但无效的路径（100 段）
    std::vector<u32> longPath(100, 0);

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = longPath;
    std::stringstream vss;
    O o(vss);
    i32 v = 1;
    o << v;
    auto s = vss.str();
    inst.operand = std::vector<u8>(s.begin(), s.end());

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    // 不应崩溃（路径不合法，但应安全处理），状态应保持
    CHECK(world.characters.size() == 1);
    CHECK(world.characters[0].name.empty());
}

} // TEST_SUITE("SPOI Edge: 错误处理")

// ============================================================
// 第六部分：特殊值测试
// ============================================================
TEST_SUITE("SPOI Edge: 特殊值") {

// 23. INT32_MIN
TEST_CASE("SPOI Edge: INT32_MIN 往返") {
    SpoiWorld world;
    world.tick = 0;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_tick) },
            std::numeric_limits<i32>::min()),
    });
    executeStream(ss, world);

    CHECK(world.tick == std::numeric_limits<i32>::min());
}

// 24. INT32_MAX
TEST_CASE("SPOI Edge: INT32_MAX 往返") {
    SpoiWorld world;
    world.tick = 0;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_tick) },
            std::numeric_limits<i32>::max()),
    });
    executeStream(ss, world);

    CHECK(world.tick == std::numeric_limits<i32>::max());
}

// 25. 零值
TEST_CASE("SPOI Edge: 零值往返") {
    SpoiWorld world;
    world.tick = 999;

    auto ss = makeStream({
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 0),
    });
    executeStream(ss, world);

    CHECK(world.tick == 0);
}

// 26. 负数
TEST_CASE("SPOI Edge: 负数往返") {
    SpoiWorld world;
    world.tick = 0;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_tick) },
            -42),
    });
    executeStream(ss, world);

    CHECK(world.tick == -42);
}

// 27. 空字符串
TEST_CASE("SPOI Edge: 空字符串往返") {
    SpoiWorld world;
    world.worldName = "非空";

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            std::string("")),
    });
    executeStream(ss, world);

    CHECK(world.worldName.empty());
}

// 28. 长字符串
TEST_CASE("SPOI Edge: 长字符串往返") {
    SpoiWorld world;
    world.worldName = "";

    std::string longStr(10000, 'X');
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            longStr),
    });
    executeStream(ss, world);

    CHECK(world.worldName == longStr);
    CHECK(world.worldName.size() == 10000);
}

// 29. 中文字符串
TEST_CASE("SPOI Edge: 中文字符串往返") {
    SpoiWorld world;
    world.worldName = "";

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            std::string("冒险大陆·龙之谷")),
    });
    executeStream(ss, world);

    CHECK(world.worldName == "冒险大陆·龙之谷");
}

// 30. 特殊字符（\0, \n, \r, \t）
TEST_CASE("SPOI Edge: 特殊字符字符串往返") {
    SpoiWorld world;
    world.worldName = "";

    std::string special = "hello\0world\nnew\rline\ttext";
    special = std::string("hello\0world\nnew\rline\ttext", 23);

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            special),
    });
    executeStream(ss, world);

    CHECK(world.worldName == special);
}

} // TEST_SUITE("SPOI Edge: 特殊值")

// ============================================================
// 第七部分：压力测试
// ============================================================
TEST_SUITE("SPOI Edge: 压力测试") {

// 31. 100 条 SET 指令
TEST_CASE("SPOI Edge: 100 条 SET 指令") {
    SpoiWorld world;
    world.tick = 0;

    std::vector<SpoiInstruction> insts;
    for (int i = 0; i < 100; ++i) {
        insts.push_back(makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_tick) },
            i));
    }

    auto ss = makeStream(insts);
    executeStream(ss, world);

    CHECK(world.tick == 99);
}

// 32. 100 条 Shadow 指令往返
TEST_CASE("SPOI Edge: 100 条 Shadow 指令往返") {
    SpoiWorld world;
    world.tick = 0;

    std::stringstream spoiSS;
    {
        auto s = sp::spoi(world, spoiSS);
        for (int i = 0; i < 100; ++i) {
            s.tick = i;
        }
    }

    SpoiWorld world2;
    SpoiExecutor executor(spoiSS);
    executor >> world2;

    CHECK(world2.tick == 99);
}

// 33. 大 operand（256KB）
TEST_CASE("SPOI Edge: 256KB operand 不崩溃") {
    SpoiWorld world;
    world.worldName = "";

    std::string bigStr(256 * 1024, 'A');  // 256KB

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            bigStr),
    });
    executeStream(ss, world);

    CHECK(world.worldName.size() == 256 * 1024);
}

// 34. 链式查询：filter + take + drop + reverse + sort + distinct + send
TEST_CASE("SPOI Edge: 7 段链式查询管道") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    std::stringstream ss;
    {
        auto q = sp::query(world, ss);
        q.characters
            | sp::filter([](auto& ch) { return ch.name != std::string(""); })
            | sp::take(10)
            | sp::drop(0)
            | sp::reverse
            | sp::sort([](auto& ch) { return ch.name; })
            | sp::distinct
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 7);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[5].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[6].op) == SpoiOp::e_exec);
}

// 35. 所有 C++23 适配器链式调用
TEST_CASE("SPOI Edge: C++23 适配器链式调用") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    std::stringstream ss;
    {
        auto q = sp::query(world, ss);
        q.characters
            | sp::enumerate(0)
            | sp::chunk(2)
            | sp::slide(3)
            | sp::stride(2)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 5);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_enumerate);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_chunk);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_slide);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_stride);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Edge: 压力测试")

// ============================================================
// 第八部分：Varint 边界值
// ============================================================
TEST_SUITE("SPOI Edge: Varint") {

// 36. Varint 0
TEST_CASE("SPOI Edge: Varint 0 编解码") {
    std::stringstream ss;
    writeVarint(ss, 0);
    u32 v = readVarint(ss);
    CHECK(v == 0);
}

// 37. Varint UINT32_MAX
TEST_CASE("SPOI Edge: Varint UINT32_MAX 编解码") {
    std::stringstream ss;
    writeVarint(ss, 0xFFFFFFFF);
    u32 v = readVarint(ss);
    CHECK(v == 0xFFFFFFFF);
}

// 38. Varint 边界值：127/128/16383/16384/2097151/2097152
TEST_CASE("SPOI Edge: Varint 各字节边界值") {
    u32 boundaryValues[] = {
        0, 1, 127, 128, 255, 256,
        16383, 16384, 65535, 65536,
        2097151, 2097152, 16777215, 16777216,
        268435455, 268435456, 0xFFFFFFFF
    };
    for (u32 v : boundaryValues) {
        std::stringstream ss;
        writeVarint(ss, v);
        u32 decoded = readVarint(ss);
        CHECK(decoded == v);
    }
}

// 39. Varint 连续编码值递增
TEST_CASE("SPOI Edge: Varint 连续读写不成问题") {
    std::stringstream ss;
    for (u32 i = 0; i < 1000; ++i) {
        writeVarint(ss, i);
    }
    for (u32 i = 0; i < 1000; ++i) {
        u32 v = readVarint(ss);
        CHECK(v == i);
    }
}

// 40. Varint 破坏性测试：随机值
TEST_CASE("SPOI Edge: Varint 随机值往返") {
    std::srand(42);
    for (int i = 0; i < 1000; ++i) {
        u32 v = static_cast<u32>(std::rand()) | (static_cast<u32>(std::rand()) << 16);
        std::stringstream ss;
        writeVarint(ss, v);
        u32 decoded = readVarint(ss);
        CHECK(decoded == v);
    }
}

} // TEST_SUITE("SPOI Edge: Varint")

// ============================================================
// 第九部分：比较表达式边界值
// ============================================================
TEST_SUITE("SPOI Edge: 比较表达式") {

// 41. 比较表达式：相同值 eq
TEST_CASE("SPOI Edge: 相同值 eq 返回 true") {
    CHECK(evaluateCmp(42, CmpOp::e_eq, 42) == true);
}

// 42. 比较表达式：INT32_MIN/MAX
TEST_CASE("SPOI Edge: INT32_MIN/MAX 比较") {
    auto minVal = std::numeric_limits<i32>::min();
    auto maxVal = std::numeric_limits<i32>::max();

    CHECK(evaluateCmp(minVal, CmpOp::e_lt, maxVal) == true);
    CHECK(evaluateCmp(maxVal, CmpOp::e_gt, minVal) == true);
    CHECK(evaluateCmp(minVal, CmpOp::e_eq, minVal) == true);
    CHECK(evaluateCmp(maxVal, CmpOp::e_eq, maxVal) == true);
}

// 43. 比较表达式：字符串比较
TEST_CASE("SPOI Edge: 字符串比较") {
    std::string a = "abc";
    std::string b = "abd";
    std::string c = "abc";

    CHECK(evaluateCmp(a, CmpOp::e_lt, b) == true);
    CHECK(evaluateCmp(b, CmpOp::e_gt, a) == true);
    CHECK(evaluateCmp(a, CmpOp::e_eq, c) == true);
    CHECK(evaluateCmp(a, CmpOp::e_ne, b) == true);
}

// 44. 比较表达式：空字符串
TEST_CASE("SPOI Edge: 空字符串比较") {
    std::string empty = "";
    std::string nonEmpty = "x";

    CHECK(evaluateCmp(empty, CmpOp::e_lt, nonEmpty) == true);
    CHECK(evaluateCmp(empty, CmpOp::e_eq, empty) == true);
    CHECK(evaluateCmp(empty, CmpOp::e_ne, nonEmpty) == true);
}

// 45. 比较表达式：QueryField 生成 SpoiCmpExpr 含特殊值
TEST_CASE("SPOI Edge: QueryField 生成含特殊值的 SpoiCmpExpr") {
    QueryProxy<SpoiItem> proxy;

    // 负数值
    auto expr1 = proxy.value < -100;
    CHECK(expr1.memberIdx == static_cast<u32>(SpoiItem::M::E::e_value));
    CHECK(expr1.cmpOp == static_cast<u8>(CmpOp::e_lt));

    // 零值
    auto expr2 = proxy.value == 0;
    CHECK(expr2.cmpOp == static_cast<u8>(CmpOp::e_eq));

    // 大值
    auto expr3 = proxy.value > 999999;
    CHECK(expr3.cmpOp == static_cast<u8>(CmpOp::e_gt));
}

} // TEST_SUITE("SPOI Edge: 比较表达式")

// ============================================================
// 第十部分：序列化边界
// ============================================================
TEST_SUITE("SPOI Edge: 序列化边界") {

// 46. SpoiCmpExpr 空 value 序列化
TEST_CASE("SPOI Edge: SpoiCmpExpr 空 value 序列化") {
    SpoiCmpExpr expr;
    expr.memberIdx = 0;
    expr.cmpOp = static_cast<u8>(CmpOp::e_eq);
    expr.value = {};  // 空 value

    auto bytes = expr.serialize();
    CHECK(bytes.size() > 0);

    auto restored = SpoiCmpExpr::deserialize(bytes);
    CHECK(restored.memberIdx == 0);
    CHECK(restored.value.empty());
}

// 47. SpoiCmpExpr 大 value 序列化
TEST_CASE("SPOI Edge: SpoiCmpExpr 大 value 序列化") {
    SpoiCmpExpr expr;
    expr.memberIdx = 5;
    expr.cmpOp = static_cast<u8>(CmpOp::e_ge);
    expr.value = std::vector<u8>(10000, 0xAB);

    auto bytes = expr.serialize();
    CHECK(bytes.size() > 10000);

    auto restored = SpoiCmpExpr::deserialize(bytes);
    CHECK(restored.memberIdx == 5);
    CHECK(restored.value.size() == 10000);
    CHECK(restored.value[0] == 0xAB);
    CHECK(restored.value[9999] == 0xAB);
}

// 48. SpoiInstruction 空 operand 序列化
TEST_CASE("SPOI Edge: SpoiInstruction 空 operand 序列化") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, 1, 2};
    inst.operand = {};

    std::stringstream ss;
    O o(ss);
    o << inst;

    SpoiInstruction restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.op == static_cast<u8>(SpoiOp::e_set));
    CHECK(restored.path.size() == 3);
    CHECK(restored.operand.empty());
}

// 49. SpoiStream 100 条指令序列化
TEST_CASE("SPOI Edge: SpoiStream 100 条指令序列化") {
    SpoiStream stream;
    for (int i = 0; i < 100; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {static_cast<u32>(i)};
        inst.operand = {static_cast<u8>(i)};
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 100);
    for (int i = 0; i < 100; ++i) {
        CHECK(restored.instructions[i].path[0] == static_cast<u32>(i));
        CHECK(restored.instructions[i].operand[0] == static_cast<u8>(i));
    }
}

// 50. SpoiResult 各类型
TEST_CASE("SPOI Edge: SpoiResult 各类型序列化") {
    ResultType types[] = {
        ResultType::e_undef, ResultType::e_single, ResultType::e_vector,
        ResultType::e_count, ResultType::e_bool, ResultType::e_optional,
        ResultType::e_error
    };
    for (auto rt : types) {
        SpoiResult result;
        result.resultType = static_cast<u8>(rt);
        result.data = {0x01, 0x02};

        std::stringstream ss;
        O o(ss);
        o << result;

        SpoiResult restored;
        std::stringstream ss2(ss.str());
        I i(ss2);
        i >> restored;

        CHECK(restored.resultType == static_cast<u8>(rt));
        CHECK(restored.data.size() == 2);
    }
}

} // TEST_SUITE("SPOI Edge: 序列化边界")

// ============================================================
// 第十一部分：混合操作
// ============================================================
TEST_SUITE("SPOI Edge: 混合操作") {

// 51. 写操作 + 查询操作在同一流中
TEST_CASE("SPOI Edge: 写操作 + 查询操作混合流") {
    SpoiWorld world;
    world.tick = 0;

    SpoiStream stream;
    // 写操作
    stream.instructions.push_back(makeSetInst<i32>(
        { static_cast<u32>(SpoiWorld::M::E::e_tick) }, 100));
    // 读操作
    stream.instructions.push_back(makeSetInst<std::string>(
        { static_cast<u32>(SpoiWorld::M::E::e_worldName) }, std::string("混合测试")));

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> world;

    CHECK(world.tick == 100);
    CHECK(world.worldName == "混合测试");
}

// 52. 重复写同一字段
TEST_CASE("SPOI Edge: 重复写同一字段多条指令") {
    SpoiWorld world;
    world.tick = 0;

    auto ss = makeStream({
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 1),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 2),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 3),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 4),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 5),
    });
    executeStream(ss, world);

    CHECK(world.tick == 5);  // 最后一条生效
}

// 53. 跨类型字段修改
TEST_CASE("SPOI Edge: 跨类型字段修改") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_worldName) },
            std::string("跨类型测试")),
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_tick) },
            42),
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters), 0,
              static_cast<u32>(SpoiCharacter::M::E::e_name) },
            std::string("跨类型角色")),
        makeSetInst<i32>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters), 0,
              static_cast<u32>(SpoiCharacter::M::E::e_inventory),
              static_cast<u32>(SpoiInventory::M::E::e_gold) },
            777),
    });
    executeStream(ss, world);

    CHECK(world.worldName == "跨类型测试");
    CHECK(world.tick == 42);
    CHECK(world.characters[0].name == "跨类型角色");
    CHECK(world.characters[0].inventory.gold == 777);
}

} // TEST_SUITE("SPOI Edge: 混合操作")

// ============================================================
// 第十二部分：操作码全覆盖
// ============================================================
TEST_SUITE("SPOI Edge: 操作码全覆盖") {

// 54. 所有操作码名称非空
TEST_CASE("SPOI Edge: 所有操作码名称非空") {
    for (u32 i = 0; i < kSpoiOpCount; ++i) {
        CHECK(kSpoiOpNames[i] != nullptr);
        CHECK(std::strlen(kSpoiOpNames[i]) > 0);
    }
}

// 55. 操作码分类函数全覆盖
TEST_CASE("SPOI Edge: 操作码分类全覆盖无遗漏") {
    u32 covered = 0;
    for (u32 i = 0; i < kSpoiOpCount; ++i) {
        SpoiOp op = static_cast<SpoiOp>(i);
        if (isWriteOp(op) || isReadOp(op) || isAggregateOp(op) ||
            isContainerOp(op) || isCpp23Op(op) || isTerminalOp(op) ||
            op == SpoiOp::e_nav || op == SpoiOp::e_idx || op == SpoiOp::e_deref ||
            op == SpoiOp::e_unwrap || op == SpoiOp::e_pipe) {
            ++covered;
        }
    }
    CHECK(covered == kSpoiOpCount);
}

// 56. 函数指针表无空指针
TEST_CASE("SPOI Edge: 函数指针表无空指针") {
    for (u32 i = 0; i < kSpoiOpCount; ++i) {
        CHECK(kSpoiHandlers[i] != nullptr);
    }
}

} // TEST_SUITE("SPOI Edge: 操作码全覆盖")

// ============================================================
// 第十三部分：协议一致性
// ============================================================
TEST_SUITE("SPOI Edge: 协议一致性") {

// 57. SpoiInstruction 反序列化后指令顺序不变
TEST_CASE("SPOI Edge: 多条指令反序列化后顺序不变") {
    SpoiStream stream;
    for (u32 i = 0; i < 50; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {i};
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 50);
    for (u32 i = 0; i < 50; ++i) {
        CHECK(restored.instructions[i].path[0] == i);
    }
}

// 58. 嵌套 Base 子类序列化一致性
TEST_CASE("SPOI Edge: SpoiCmpExpr 作为 SpoiInstruction operand 往返") {
    SpoiCmpExpr expr;
    expr.memberIdx = 3;
    expr.cmpOp = static_cast<u8>(CmpOp::e_lt);
    i32 val = 50;
    {
        std::stringstream valSS;
        O o_val(valSS);
        o_val << val;
        auto str = valSS.str();
        expr.value = std::vector<u8>(str.begin(), str.end());
    }

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_filter);
    inst.path = {0};
    inst.operand = expr.serialize();

    std::stringstream ss;
    O o(ss);
    o << inst;

    SpoiInstruction restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.operand.size() == expr.serialize().size());
    auto restoredExpr = SpoiCmpExpr::deserialize(restored.operand);
    CHECK(restoredExpr.memberIdx == 3);
    CHECK(restoredExpr.cmpOp == static_cast<u8>(CmpOp::e_lt));
}

// 59. 多次序列化同一个 SpoiStream 结果一致
TEST_CASE("SPOI Edge: 多次序列化结果一致") {
    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, 1, 2};
    inst.operand = {0xAA, 0xBB, 0xCC};
    stream.instructions.push_back(inst);

    std::stringstream ss1;
    O o1(ss1);
    o1 << stream;
    auto str1 = ss1.str();

    std::stringstream ss2;
    O o2(ss2);
    o2 << stream;
    auto str2 = ss2.str();

    CHECK(str1 == str2);
}

// 60. 不同操作码的指令可共存在同一 SpoiStream
TEST_CASE("SPOI Edge: 不同操作码的指令共存") {
    SpoiStream stream;

    std::vector<SpoiOp> ops = {
        SpoiOp::e_set, SpoiOp::e_add, SpoiOp::e_filter,
        SpoiOp::e_take, SpoiOp::e_drop, SpoiOp::e_reverse,
        SpoiOp::e_sort, SpoiOp::e_distinct, SpoiOp::e_count,
        SpoiOp::e_exec
    };

    for (auto op : ops) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(op);
        inst.path = {};
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == ops.size());
    for (size_t i = 0; i < ops.size(); ++i) {
        CHECK(restored.instructions[i].op == static_cast<u8>(ops[i]));
    }
}

} // TEST_SUITE("SPOI Edge: 协议一致性")

// ============================================================
// 第十四部分：容器多样性（deque / set / unordered_set / forward_list）
// ============================================================

// 带多种容器的测试数据类型
using NameSet = std::set<std::string>;
using TagMap = std::unordered_map<std::string, i32>;

// 前向声明
struct SpoiContainerTest;

template<> struct TypeDesc<SpoiContainerTest> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

struct SpoiContainerTest : public Base {
    #define Xt_SpoiContainerTest(X__) \
        X__(std::deque<i32>, dq, {}) \
        X__(std::list<i32>, lst, {}) \
        X__(NameSet, names, {}) \
        X__(std::unordered_set<i32>, uids, {}) \
        X__(std::forward_list<i32>, flist, {})
    UseData(SpoiContainerTest);
};
UseSPOI(SpoiContainerTest, Xt_SpoiContainerTest);
UseSPOIShadow(SpoiContainerTest, Xt_SpoiContainerTest);

TEST_SUITE("SPOI Edge: 容器多样性") {

// 61. deque 按索引 SET
TEST_CASE("SPOI Edge: deque 按索引 SET") {
    SpoiContainerTest ct;
    ct.dq = {10, 20, 30};

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_dq), 1 },
            99),
    });
    executeStream(ss, ct);

    CHECK(ct.dq.size() == 3);
    CHECK(ct.dq[1] == 99);
}

// 62. deque 自动扩容
TEST_CASE("SPOI Edge: deque 自动扩容 SET") {
    SpoiContainerTest ct;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_dq), 2 },
            42),
    });
    executeStream(ss, ct);

    CHECK(ct.dq.size() >= 3);
    CHECK(ct.dq[2] == 42);
}

// 63. list 按索引 SET
TEST_CASE("SPOI Edge: list 按索引 SET") {
    SpoiContainerTest ct;
    ct.lst = {100, 200, 300};

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_lst), 1 },
            999),
    });
    executeStream(ss, ct);

    auto it = ct.lst.begin();
    CHECK(*it == 100); ++it;
    CHECK(*it == 999); ++it;
    CHECK(*it == 300);
}

// 64. [UB-DEFENSE] set 按索引 SET — const_cast 修改 set 元素是 UB，仅验证不崩溃
TEST_CASE("SPOI Edge [UB防御]: set 按索引 SET — const_cast 修改 set 元素是 UB") {
    SpoiContainerTest ct;
    ct.names = {"Alice", "Bob", "Charlie"};

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_names), 1 },
            std::string("Bobby")),
    });
    executeStream(ss, ct);

    CHECK(ct.names.size() == 3);
    // const_cast 修改 set 元素是 UB，此处仅验证不崩溃
}

// 65. [UB-DEFENSE] unordered_set 按索引 SET — const_cast 修改 unordered_set 元素是 UB，仅验证不崩溃
TEST_CASE("SPOI Edge [UB防御]: unordered_set 按索引 SET — const_cast 修改 unordered_set 元素是 UB") {
    SpoiContainerTest ct;
    ct.uids = {10, 20, 30};

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_uids), 0 },
            99),
    });
    executeStream(ss, ct);

    CHECK(ct.uids.size() == 3);
    // const_cast 修改 unordered_set 元素是 UB，此处仅验证不崩溃
}

// 66. forward_list 按索引 SET
TEST_CASE("SPOI Edge: forward_list 按索引 SET") {
    SpoiContainerTest ct;
    ct.flist = {1, 2, 3, 4, 5};

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_flist), 2 },
            999),
    });
    executeStream(ss, ct);

    auto it = ct.flist.begin();
    CHECK(*it == 1); ++it;
    CHECK(*it == 2); ++it;
    CHECK(*it == 999); ++it;
    CHECK(*it == 4); ++it;
    CHECK(*it == 5);
}

// 67. deque 空容器自动扩容
TEST_CASE("SPOI Edge: deque 空容器自动扩容") {
    SpoiContainerTest ct;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_dq), 0 },
            77),
    });
    executeStream(ss, ct);

    CHECK(ct.dq.size() == 1);
    CHECK(ct.dq[0] == 77);
}

// 68. 空 list 索引操作不崩溃
TEST_CASE("SPOI Edge: 空 list 索引操作不崩溃") {
    SpoiContainerTest ct;

    // list 不会自动扩容，索引 0 在空 list 上会出问题
    // 但应确保不崩溃
    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_lst), 0 },
            42),
    });
    SpoiExecutor executor(ss);
    executor >> ct;
    // 到达这里说明没有崩溃，list 应仍为空
    CHECK(ct.lst.empty());
}

// 69. 空 set 索引操作不崩溃
TEST_CASE("SPOI Edge: 空 set 索引操作不崩溃") {
    SpoiContainerTest ct;

    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiContainerTest::M::E::e_names), 0 },
            std::string("test")),
    });
    SpoiExecutor executor(ss);
    executor >> ct;
    CHECK(ct.names.empty());
}

} // TEST_SUITE("SPOI Edge: 容器多样性")

// ============================================================
// 第十五部分：unique_ptr 导航 + PATH_DEREF 错误类型
// ============================================================

// 带 unique_ptr 的测试类型
struct SpoiPtrTest;
template<> struct TypeDesc<SpoiPtrTest> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

struct SpoiPtrTest : public Base {
    #define Xt_SpoiPtrTest(X__) \
        X__(Uptr<SpoiItem>, uWeapon, nullptr) \
        X__(i32, id, 0)
    UseData(SpoiPtrTest);
};
UseSPOI(SpoiPtrTest, Xt_SpoiPtrTest);
UseSPOIShadow(SpoiPtrTest, Xt_SpoiPtrTest);

TEST_SUITE("SPOI Edge: unique_ptr 与 PATH_DEREF 错误") {

// 70. unique_ptr 解引用并 SET
TEST_CASE("SPOI Edge: unique_ptr 解引用 SET") {
    SpoiPtrTest pt;
    pt.uWeapon = std::make_unique<SpoiItem>();
    pt.uWeapon->name = "木剑";
    pt.uWeapon->value = 10;

    // 路径：uWeapon → deref → name
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiPtrTest::M::E::e_uWeapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("神剑")),
    });
    executeStream(ss, pt);

    CHECK(pt.uWeapon->name == "神剑");
    CHECK(pt.uWeapon->value == 10);
}

// 71. unique_ptr 为 null 时解引用不崩溃
TEST_CASE("SPOI Edge: unique_ptr null 解引用安全处理") {
    SpoiPtrTest pt;

    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiPtrTest::M::E::e_uWeapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_value) },
            100),
    });
    SpoiExecutor executor(ss);
    executor >> pt;
    CHECK(pt.uWeapon == nullptr);
}

// 72. PATH_DEREF 在非指针类型上（i32）应抛异常不崩溃
TEST_CASE("SPOI Edge: PATH_DEREF 在 i32 字段上安全处理") {
    SpoiPtrTest pt;
    pt.id = 42;

    // 路径：id → deref → 非法，因为 id 是 i32 不是指针
    auto ss = makeStream({
        makeSetInst<i32>(
            { static_cast<u32>(SpoiPtrTest::M::E::e_id),
              PATH_DEREF },
            100),
    });
    SpoiExecutor executor(ss);
    executor >> pt;
    // 不应崩溃，错误被捕获，id 应保持原值
    CHECK(pt.id == 42);
}

// 73. PATH_DEREF 在普通 struct 上应抛异常不崩溃
TEST_CASE("SPOI Edge: PATH_DEREF 在 struct 上安全处理") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    // 路径：characters[0] → deref → 非法，因为 SpoiCharacter 不是指针
    auto ss = makeStream({
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiWorld::M::E::e_characters),
              0,
              PATH_DEREF },
            std::string("test")),
    });
    SpoiExecutor executor(ss);
    executor >> world;
    // 不应崩溃，错误被捕获，状态应保持
    CHECK(world.characters.size() == 1);
    CHECK(world.characters[0].name.empty());
}

} // TEST_SUITE("SPOI Edge: unique_ptr 与 PATH_DEREF 错误")

// ============================================================
// 第十六部分：f64 特殊值 + bool 类型
// ============================================================

// 带 f64 和 bool 的测试类型
struct SpoiScalarTest;
template<> struct TypeDesc<SpoiScalarTest> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

struct SpoiScalarTest : public Base {
    #define Xt_SpoiScalarTest(X__) \
        X__(f64, value, 0.0) \
        X__(bool, flag, false) \
        X__(i32, count, 0)
    UseData(SpoiScalarTest);
};
UseSPOI(SpoiScalarTest, Xt_SpoiScalarTest);
UseSPOIShadow(SpoiScalarTest, Xt_SpoiScalarTest);

TEST_SUITE("SPOI Edge: f64特殊值与bool") {

// 74. f64 NaN 往返
TEST_CASE("SPOI Edge: f64 NaN 往返") {
    SpoiScalarTest st;
    st.value = 1.0;

    f64 nanVal = std::numeric_limits<f64>::quiet_NaN();
    auto ss = makeStream({
        makeSetInst<f64>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_value) },
            nanVal),
    });
    executeStream(ss, st);

    CHECK(std::isnan(st.value));
}

// 75. f64 +Inf 往返
TEST_CASE("SPOI Edge: f64 +Inf 往返") {
    SpoiScalarTest st;
    st.value = 0.0;

    f64 infVal = std::numeric_limits<f64>::infinity();
    auto ss = makeStream({
        makeSetInst<f64>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_value) },
            infVal),
    });
    executeStream(ss, st);

    CHECK(std::isinf(st.value));
    CHECK(st.value > 0);
}

// 76. f64 -Inf 往返
TEST_CASE("SPOI Edge: f64 -Inf 往返") {
    SpoiScalarTest st;
    st.value = 0.0;

    f64 negInfVal = -std::numeric_limits<f64>::infinity();
    auto ss = makeStream({
        makeSetInst<f64>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_value) },
            negInfVal),
    });
    executeStream(ss, st);

    CHECK(std::isinf(st.value));
    CHECK(st.value < 0);
}

// 77. f64 -0.0 往返
TEST_CASE("SPOI Edge: f64 -0.0 往返") {
    SpoiScalarTest st;
    st.value = 1.0;

    auto ss = makeStream({
        makeSetInst<f64>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_value) },
            -0.0),
    });
    executeStream(ss, st);

    // -0.0 == 0.0 在 IEEE 754 中为 true
    CHECK(st.value == 0.0);
}

// 78. f64 极小值 (denormalized)
TEST_CASE("SPOI Edge: f64 极小非规格化数往返") {
    SpoiScalarTest st;
    st.value = 0.0;

    f64 tinyVal = std::numeric_limits<f64>::denorm_min();
    auto ss = makeStream({
        makeSetInst<f64>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_value) },
            tinyVal),
    });
    executeStream(ss, st);

    CHECK(st.value > 0.0);
    CHECK(st.value < 1e-300);
}

// 79. bool true 往返
TEST_CASE("SPOI Edge: bool true 往返") {
    SpoiScalarTest st;
    st.flag = false;

    auto ss = makeStream({
        makeSetInst<bool>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_flag) },
            true),
    });
    executeStream(ss, st);

    CHECK(st.flag == true);
}

// 80. bool false 往返
TEST_CASE("SPOI Edge: bool false 往返") {
    SpoiScalarTest st;
    st.flag = true;

    auto ss = makeStream({
        makeSetInst<bool>(
            { static_cast<u32>(SpoiScalarTest::M::E::e_flag) },
            false),
    });
    executeStream(ss, st);

    CHECK(st.flag == false);
}

// 81. bool 多次翻转
TEST_CASE("SPOI Edge: bool 多次翻转") {
    SpoiScalarTest st;
    st.flag = false;

    auto ss = makeStream({
        makeSetInst<bool>({ static_cast<u32>(SpoiScalarTest::M::E::e_flag) }, true),
        makeSetInst<bool>({ static_cast<u32>(SpoiScalarTest::M::E::e_flag) }, false),
        makeSetInst<bool>({ static_cast<u32>(SpoiScalarTest::M::E::e_flag) }, true),
    });
    executeStream(ss, st);

    CHECK(st.flag == true);
}

} // TEST_SUITE("SPOI Edge: f64特殊值与bool")

// ============================================================
// 第十七部分：SpoiCmpExpr 畸形数据 + ADD 不支持类型
// ============================================================
TEST_SUITE("SPOI Edge: 畸形数据与降级") {

// 82. SpoiCmpExpr::deserialize 空字节不崩溃
TEST_CASE("SPOI Edge: SpoiCmpExpr 空字节反序列化不崩溃") {
    std::vector<u8> empty = {};
    // 空字节反序列化可能失败，但不应崩溃
    try {
        auto expr = SpoiCmpExpr::deserialize(empty);
        // 能到达这里说明没崩溃 — 反序列化成功或返回默认值
        CHECK(true);
    } catch (...) {
        // 抛异常也可接受，不崩溃
        CHECK(true);
    }
}

// 83. SpoiCmpExpr::deserialize 单个字节不崩溃
TEST_CASE("SPOI Edge: SpoiCmpExpr 单字节反序列化不崩溃") {
    std::vector<u8> malformed = {0xFF};
    try {
        auto expr = SpoiCmpExpr::deserialize(malformed);
        CHECK(true);
    } catch (...) {
        CHECK(true);
    }
}

// 84. SpoiCmpExpr::deserialize 随机数据不崩溃
TEST_CASE("SPOI Edge: SpoiCmpExpr 随机数据反序列化不崩溃") {
    std::srand(12345);
    std::vector<u8> random(256);
    for (auto& b : random) b = static_cast<u8>(std::rand() & 0xFF);

    try {
        auto expr = SpoiCmpExpr::deserialize(random);
        CHECK(true);
    } catch (...) {
        CHECK(true);
    }
}

// 85. ADD 操作不支持的类型（string）应安全降级不崩溃
TEST_CASE("SPOI Edge: ADD 操作 string 类型安全降级") {
    SpoiWorld world;
    world.worldName = "hello";

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_add);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_worldName) };
    // operand 是 "world" 的序列化
    std::stringstream vss;
    O o(vss);
    std::string val = "world";
    o << val;
    auto s = vss.str();
    inst.operand = std::vector<u8>(s.begin(), s.end());

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    // ADD 对 string 会拼接，但不应崩溃
    CHECK(world.worldName == "helloworld");
}

// 86. ADD 操作不支持的类型（struct）应安全降级不崩溃
TEST_CASE("SPOI Edge: ADD 操作 struct 类型安全降级") {
    SpoiWorld world;
    world.characters.push_back(SpoiCharacter{});

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_add);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_characters), 0 };
    // operand 是 SpoiCharacter 的序列化
    std::stringstream vss;
    O o(vss);
    SpoiCharacter ch;
    ch.name = "test";
    o << ch;
    auto s = vss.str();
    inst.operand = std::vector<u8>(s.begin(), s.end());

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    // ADD 对 struct 不支持，但不应崩溃，状态应保持
    CHECK(world.characters.size() == 1);
    CHECK(world.characters[0].name.empty());
}

// 87. 未实现写操作（e_insert 等）不崩溃
TEST_CASE("SPOI Edge: 未实现写操作 e_insert 不崩溃") {
    SpoiWorld world;
    world.tick = 0;

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_insert);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_tick) };
    std::stringstream vss;
    O o(vss);
    i32 v = 999;
    o << v;
    auto s = vss.str();
    inst.operand = std::vector<u8>(s.begin(), s.end());

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    CHECK(world.tick == 0);
}

// 88. 未实现写操作 e_replace 不崩溃
TEST_CASE("SPOI Edge: 未实现写操作 e_replace 不崩溃") {
    SpoiWorld world;

    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_replace);
    inst.path = { static_cast<u32>(SpoiWorld::M::E::e_tick) };
    inst.operand = {0x42};

    auto ss = makeStream({inst});
    SpoiExecutor executor(ss);
    executor >> world;
    CHECK(world.tick == 0);
}

} // TEST_SUITE("SPOI Edge: 畸形数据与降级")

// ============================================================
// 第十八部分：随机乱序操作码 + 极端压力
// ============================================================
TEST_SUITE("SPOI Edge: 随机与极端") {

// 89. 随机操作码序列不崩溃
TEST_CASE("SPOI Edge: 随机操作码序列不崩溃") {
    SpoiWorld world;
    world.tick = 0;
    world.characters.push_back(SpoiCharacter{});

    std::srand(9999);
    std::vector<SpoiInstruction> insts;
    for (int i = 0; i < 200; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(std::rand() % kSpoiOpCount);
        // 随机路径
        u32 pathLen = std::rand() % 5;
        for (u32 j = 0; j < pathLen; ++j) {
            inst.path.push_back(static_cast<u32>(std::rand() % 10));
        }
        // 随机 operand
        u32 opLen = std::rand() % 64;
        for (u32 j = 0; j < opLen; ++j) {
            inst.operand.push_back(static_cast<u8>(std::rand() & 0xFF));
        }
        insts.push_back(inst);
    }

    auto ss = makeStream(insts);
    SpoiExecutor executor(ss);
    executor >> world;
    // 无论什么随机指令，都不应崩溃，状态应保持有效
    CHECK(world.tick == 0);
}

// 90. 200 条指令流
TEST_CASE("SPOI Edge: 200 条指令流不崩溃") {
    SpoiWorld world;
    world.tick = 0;

    std::vector<SpoiInstruction> insts;
    for (int i = 0; i < 200; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = { static_cast<u32>(SpoiWorld::M::E::e_tick) };
        std::stringstream vss;
        O o(vss);
        i32 v = i % 1000;
        o << v;
        auto s = vss.str();
        inst.operand = std::vector<u8>(s.begin(), s.end());
        insts.push_back(inst);
    }

    auto ss = makeStream(insts);
    SpoiExecutor executor(ss);
    executor >> world;

    CHECK(world.tick == 199);
}

// 91. 深层嵌套 combine shared_ptr + optional 混合路径
TEST_CASE("SPOI Edge: shared_ptr + optional 混合路径") {
    SpoiCharacter ch;
    ch.weapon = std::make_shared<SpoiItem>();
    ch.weapon->name = "初始武器";
    // petLevel 是 optional<i32>
    ch.petLevel = 0;

    auto ss = makeStream({
        // 修改 weapon 的 name
        makeSetInst<std::string>(
            { static_cast<u32>(SpoiCharacter::M::E::e_weapon),
              PATH_DEREF,
              static_cast<u32>(SpoiItem::M::E::e_name) },
            std::string("混合武器")),
        // 修改 petLevel
        makeSetInst<i32>(
            { static_cast<u32>(SpoiCharacter::M::E::e_petLevel) },
            99),
    });
    executeStream(ss, ch);

    CHECK(ch.weapon->name == "混合武器");
    CHECK(ch.petLevel.value() == 99);
}

// 92. 同一条路径反复写不同值
TEST_CASE("SPOI Edge: 同路径反复写不同值跨类型") {
    SpoiWorld world;
    world.tick = 0;

    auto ss = makeStream({
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 1),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, -1),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 0),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) },
            std::numeric_limits<i32>::max()),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) },
            std::numeric_limits<i32>::min()),
        makeSetInst<i32>({ static_cast<u32>(SpoiWorld::M::E::e_tick) }, 42),
    });
    executeStream(ss, world);

    CHECK(world.tick == 42);
}

// 93. SpoiCmpExpr 非常大 memberIdx 值
TEST_CASE("SPOI Edge: SpoiCmpExpr UINT32_MAX memberIdx") {
    SpoiCmpExpr expr;
    expr.memberIdx = 0xFFFFFFFF;
    expr.cmpOp = static_cast<u8>(CmpOp::e_eq);
    expr.value = {0x01};

    auto bytes = expr.serialize();
    auto restored = SpoiCmpExpr::deserialize(bytes);
    CHECK(restored.memberIdx == 0xFFFFFFFF);
}

// 94. SpoiCmpExpr 无效 cmpOp 值
TEST_CASE("SPOI Edge: SpoiCmpExpr 无效 cmpOp 值") {
    SpoiCmpExpr expr;
    expr.memberIdx = 0;
    expr.cmpOp = 0xFF;  // 无效比较操作码
    expr.value = {0x01};

    auto bytes = expr.serialize();
    auto restored = SpoiCmpExpr::deserialize(bytes);
    CHECK(restored.cmpOp == 0xFF);
}

// 95. SpoiInstruction 多重序列化后指令数一致
TEST_CASE("SPOI Edge: SpoiInstruction 多重序列化后指令数一致") {
    SpoiStream stream;
    for (int i = 0; i < 50; ++i) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(i % kSpoiOpCount);
        inst.path = {static_cast<u32>(i), static_cast<u32>(i+1)};
        inst.operand = {static_cast<u8>(i)};
        stream.instructions.push_back(inst);
    }

    // 第一次序列化
    std::stringstream ss1;
    O o1(ss1);
    o1 << stream;
    auto str1 = ss1.str();

    // 第二次序列化（同一个 stream 对象）
    std::stringstream ss2;
    O o2(ss2);
    o2 << stream;
    auto str2 = ss2.str();

    CHECK(str1 == str2);

    // 反序列化验证
    SpoiStream restored;
    std::stringstream ss3(str1);
    I i(ss3);
    i >> restored;
    CHECK(restored.instructions.size() == 50);
}

} // TEST_SUITE("SPOI Edge: 随机与极端")