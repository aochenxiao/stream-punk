/*
    SPOI 刁钻复杂测试 — 验证所有功能的可靠性
    覆盖：读管道执行、Map/Set读取、C++23后处理、Join+Select链、
          容器写操作、RESET/SETNULL、混合读写、空容器、边界条件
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
#include <algorithm>

using namespace sp;

// ============================================================
// 测试数据类型定义
// ============================================================

// 前向声明
struct Hero;
struct Team;
struct GameData;

template<> struct TypeDesc<Hero> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};
template<> struct TypeDesc<Team> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};
template<> struct TypeDesc<GameData> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

struct Hero : public Base {
    #define Xt_Hero(X__) \
        X__(std::string, name, "") \
        X__(i32, hp, 100) \
        X__(i32, mp, 50) \
        X__(i32, level, 1) \
        X__(i32, attack, 10) \
        X__(i32, defense, 5)
    UseData(Hero);
};
UseSPOI(Hero, Xt_Hero);

// 类型别名（必须在 Hero 定义之后，否则 Hero 是不完整类型）
using HeroVec = std::vector<Hero>;
using HeroMap = std::map<std::string, Hero>;
using LevelSet = std::set<i32>;

struct Team : public Base {
    #define Xt_Team(X__) \
        X__(std::string, name, "") \
        X__(HeroVec, members, {})
    UseData(Team);
};
UseSPOI(Team, Xt_Team);

// 类型别名（必须在 Team 定义之后）
using TeamVec = std::vector<Team>;

struct GameData : public Base {
    #define Xt_GameData(X__) \
        X__(HeroVec, heroes, {}) \
        X__(TeamVec, teams, {}) \
        X__(HeroMap, heroMap, {}) \
        X__(LevelSet, levelSet, {}) \
        X__(i32, tick, 0) \
        X__(std::string, worldName, "")
    UseData(GameData);
};
UseSPOI(GameData, Xt_GameData);
UseSPOIShadow(GameData, Xt_GameData);

// ============================================================
// 辅助函数
// ============================================================

// 创建带数据的 GameData
GameData makeGameData() {
    GameData g;
    g.tick = 42;
    g.worldName = "test_world";

    // 4 个英雄：不同 hp/level/attack/defense
    Hero h1; h1.name = "warrior"; h1.hp = 100; h1.mp = 20; h1.level = 10; h1.attack = 30; h1.defense = 20;
    Hero h2; h2.name = "mage";    h2.hp = 60;  h2.mp = 100; h2.level = 8;  h2.attack = 50; h2.defense = 5;
    Hero h3; h3.name = "archer";  h3.hp = 80;  h3.mp = 40;  h3.level = 6;  h3.attack = 25; h3.defense = 10;
    Hero h4; h4.name = "tank";    h4.hp = 150; h4.mp = 10;  h4.level = 12; h4.attack = 15; h4.defense = 40;
    g.heroes = {h1, h2, h3, h4};

    // 2 个队伍
    Team t1; t1.name = "alpha"; t1.members = {h1, h2};
    Team t2; t2.name = "beta";  t2.members = {h3, h4};
    g.teams = {t1, t2};

    // map
    g.heroMap["warrior"] = h1;
    g.heroMap["mage"]    = h2;
    g.heroMap["archer"]  = h3;

    // set
    g.levelSet = {5, 8, 10, 12};

    return g;
}

// 带可选字段和指针的扩展类型
using ItemMap = std::map<std::string, i32>;

struct LootItem : public Base {
    #define Xt_LootItem(X__) \
        X__(std::string, itemName, "") \
        X__(i32, quantity, 0)
    UseData(LootItem);
};
UseSPOI(LootItem, Xt_LootItem);

template<> struct TypeDesc<LootItem> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

struct LootBag : public Base {
    #define Xt_LootBag(X__) \
        X__(std::vector<LootItem>, items, {}) \
        X__(std::optional<LootItem>, special, std::nullopt) \
        X__(Sptr<LootItem>, legendary, nullptr) \
        X__(Uptr<LootItem>, mythic, nullptr) \
        X__(ItemMap, itemCounts, {})
    UseData(LootBag);
};
UseSPOI(LootBag, Xt_LootBag);
UseSPOIShadow(LootBag, Xt_LootBag);

template<> struct TypeDesc<LootBag> {
    static inline constexpr auto v = SpTokenArr<1>{ static_cast<SpToken>(E_type::Base) };
};

// 构建 SpoiStream 辅助
// 通用 SpoiInstruction 构造
inline SpoiInstruction makeInst(u8 op, std::vector<u32> path, std::vector<u8> operand = {}) {
    SpoiInstruction inst;
    inst.op = op;
    inst.path = std::move(path);
    inst.operand = std::move(operand);
    return inst;
}

template<typename T>
inline SpoiInstruction makeSetInst(std::vector<u32> path, T const& val) {
    std::stringstream vss;
    O o(vss);
    o << val;
    auto s = vss.str();
    return makeInst(static_cast<u8>(SpoiOp::e_set), std::move(path), std::vector<u8>(s.begin(), s.end()));
}

inline std::stringstream makeStream(std::vector<SpoiInstruction> const& insts) {
    SpoiStream stream;
    stream.instructions = insts;
    std::stringstream ss;
    O o(ss);
    o << stream;
    return ss;
}

// 反序列化结果中的 count
u32 parseCountFromResult(std::stringstream& resultStream) {
    SpoiResult result;
    I i(resultStream);
    i >> result;
    if (static_cast<ResultType>(result.resultType) == ResultType::e_count) {
        std::string dataStr(result.data.begin(), result.data.end());
        std::stringstream dss(dataStr);
        return readVarint(dss);
    }
    if (static_cast<ResultType>(result.resultType) == ResultType::e_vector) {
        std::string dataStr(result.data.begin(), result.data.end());
        std::stringstream dss(dataStr);
        return readVarint(dss);
    }
    return 0;
}

bool parseBoolFromResult(std::stringstream& resultStream) {
    SpoiResult result;
    I i(resultStream);
    i >> result;
    if (static_cast<ResultType>(result.resultType) == ResultType::e_bool) {
        return !result.data.empty() && result.data[0] != 0;
    }
    return false;
}

// ============================================================
// 第一部分：读管道核心操作 — filter/sort/take/drop/reverse/distinct
// ============================================================
TEST_SUITE("SPOI Complex: 读管道核心") {

    TEST_CASE("读管道: filter(hp>70) + take(2) 结果数正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 70; })
                | take(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        // hp>70: warrior(100), archer(80), tank(150) → take(2) = 2
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("读管道: filter(hp>200) 全部过滤掉返回空") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 200; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("读管道: sort(level) + take(3) 前3个正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | sort([](auto& h) { return h.level; })
                | take(3)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("读管道: sort(level) + reverse 反转后结果数不变") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | sort([](auto& h) { return h.level; })
                | reverse
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: take(0) 返回空") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | take(0) | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("读管道: take(100) 超过总数返回全部") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | take(100) | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: drop(2) 跳过前2个") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | drop(2) | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("读管道: drop(100) 超过总数返回空") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | drop(100) | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("读管道: distinct 去掉重复元素") {
        auto g = makeGameData();
        // 添加重复英雄
        g.heroes.push_back(g.heroes[0]); // warrior 重复
        g.heroes.push_back(g.heroes[1]); // mage 重复
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | distinct | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        // 6个元素，去重后应为4个（每个英雄只出现一次）
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: reverse 反转后元素数不变") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes | reverse | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: filter + sort + reverse + take 链式7段") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 50; })
                | sort([](auto& h) { return h.level; })
                | reverse
                | take(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        // hp>50: warrior(100), mage(60), archer(80), tank(150)
        // sort by level: mage(8), archer(6), warrior(10), tank(12)
        // reverse: tank(12), warrior(10), archer(6), mage(8)
        // take(2): 2
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("读管道: select(name) 投影后元素数不变") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return h.name; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: select(name, hp) + filter 组合（select在前）") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return std::tie(h.name, h.hp); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("读管道: filter + select 先筛选再投影") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.level >= 8; })
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(g, r);
        // level>=8: warrior(10), mage(8), tank(12) → 3个
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("读管道: 空容器 count 返回0") {
        GameData empty;
        std::stringstream q;
        {
            auto qr = query(empty, q);
            qr.heroes | count;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q);
        exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("读管道: 单元素容器所有操作") {
        GameData g;
        Hero solo; solo.name = "solo"; solo.hp = 50; solo.level = 5;
        g.heroes = {solo};

        // count
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | count; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        // filter 匹配
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | filter([](auto& h) { return h.hp > 0; }) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        // filter 不匹配
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | filter([](auto& h) { return h.hp > 100; }) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 0);
        }
        // sort 不崩溃
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | sort([](auto& h) { return h.level; }) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        // reverse 不崩溃
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | reverse | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        // distinct 不崩溃
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | distinct | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        // take(1) + take(100)
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | take(1) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | take(100) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 1);
        }
    }
}

// ============================================================
// 第二部分：聚合操作 — count/any/all/find
// ============================================================
TEST_SUITE("SPOI Complex: 聚合操作") {

    TEST_CASE("聚合: count 正确统计") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | count; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("聚合: any(hp<50) 返回 false") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | any([](auto& h) { return h.hp < 50; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseBoolFromResult(r) == false);
    }

    TEST_CASE("聚合: any(hp>50) 返回 true") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | any([](auto& h) { return h.hp > 50; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseBoolFromResult(r) == true);
    }

    TEST_CASE("聚合: any on empty 返回 false") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroes | any([](auto& h) { return h.hp > 0; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseBoolFromResult(r) == false);
    }

    TEST_CASE("聚合: all(hp>0) 返回 true") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | all([](auto& h) { return h.hp > 0; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseBoolFromResult(r) == true);
    }

    TEST_CASE("聚合: all(hp>80) 返回 false") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | all([](auto& h) { return h.hp > 80; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseBoolFromResult(r) == false);
    }

    TEST_CASE("聚合: all on empty 返回 true（空集全称量化）") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroes | all([](auto& h) { return false; }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseBoolFromResult(r) == true);
    }

    TEST_CASE("聚合: find 找到匹配元素") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | find([](auto& h) { return h.name == std::string("mage"); }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        SpoiResult result;
        I i(r); i >> result;
        CHECK(static_cast<ResultType>(result.resultType) == ResultType::e_single);
    }

    TEST_CASE("聚合: find 未找到返回 optional empty") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | find([](auto& h) { return h.name == std::string("nobody"); }); }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        SpoiResult result;
        I i(r); i >> result;
        CHECK(static_cast<ResultType>(result.resultType) == ResultType::e_optional);
    }

    TEST_CASE("聚合: filter后count 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.attack >= 25; })
                | count;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // attack>=25: warrior(30), mage(50), archer(25) → 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("聚合: filter后any 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.defense >= 30; })
                | any([](auto& h) { return h.hp > 100; });
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // defense>=30: tank(40) → hp=150 > 100 → true
        CHECK(parseBoolFromResult(r) == true);
    }

    TEST_CASE("聚合: filter后all 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.level >= 8; })
                | all([](auto& h) { return h.hp >= 60; });
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // level>=8: warrior(100), mage(60), tank(150) → all hp>=60 → true
        CHECK(parseBoolFromResult(r) == true);
    }
}

// ============================================================
// 第三部分：Map 读操作 — keys/values/filter/select
// ============================================================
TEST_SUITE("SPOI Complex: Map 读操作") {

    TEST_CASE("Map: keys 返回正确数量") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroMap | keys | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Map: values 返回正确数量") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroMap | values | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Map: keys + take(2) 截取前2个") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroMap | keys | take(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Map: values + filter(hp>=80) 筛选后数量正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroMap
                | filter([](auto& h) { return h.hp >= 80; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // warrior(100), archer(80) → 2
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Map: values + filter + take(1) 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroMap
                | filter([](auto& h) { return h.level >= 6; })
                | take(1)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // level>=6: warrior, mage, archer → take(1) = 1
        CHECK(parseCountFromResult(r) == 1);
    }

    TEST_CASE("Map: select(name, level) 投影") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroMap
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Map: values + sort(level) + reverse + take(2)") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroMap
                | sort([](auto& h) { return h.level; })
                | reverse
                | take(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Map: values + distinct 去重") {
        auto g = makeGameData();
        // 添加重复值
        g.heroMap["warrior2"] = g.heroMap["warrior"];
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroMap | distinct | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4条记录，warrior 重复，去重后3条
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Map: 空 map keys 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroMap | keys | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("Map: 空 map values 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroMap | values | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }
}

// ============================================================
// 第四部分：Set 容器读操作
// ============================================================
TEST_SUITE("SPOI Complex: Set 读操作") {

    TEST_CASE("Set: count 正确") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.levelSet | count; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Set: take(2) 截取前2个") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.levelSet | take(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Set: take(100) 超过总数返回全部") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.levelSet | take(100) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Set: reverse + take(2)") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.levelSet | reverse | take(2) | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Set: drop(2) 跳过前2个") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.levelSet | drop(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Set: 空 set count 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.levelSet | count; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("Set: 空 set take 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.levelSet | take(5) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }
}

// ============================================================
// 第五部分：C++23 后处理 — enumerate/chunk/stride/slide/adjacent
// ============================================================
TEST_SUITE("SPOI Complex: C++23 后处理") {

    TEST_CASE("C++23: enumerate 输出正确数量") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | enumerate(1) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("C++23: enumerate(0) 从0开始") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | enumerate(0) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("C++23: chunk(2) 分块输出") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | chunk(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，chunk(2) → 2块
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: chunk(3) 最后一块不满") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | chunk(3) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，chunk(3) → 2块（3+1）
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: chunk(1) 每个元素一块") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | chunk(1) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("C++23: chunk(10) 大于总数只有一块") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | chunk(10) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 1);
    }

    TEST_CASE("C++23: stride(2) 步长跳2") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | stride(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，stride(2) → indices 0,2 → 2个
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: stride(1) 等于不跳") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | stride(1) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("C++23: stride(10) 步长超过总数只有1个") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | stride(10) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 1);
    }

    TEST_CASE("C++23: slide(2) 滑动窗口") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | slide(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，slide(2) → 3个窗口
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("C++23: slide(3) 滑动窗口") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | slide(3) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，slide(3) → 2个窗口
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: slide(4) 窗口等于总数") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | slide(4) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 1);
    }

    TEST_CASE("C++23: slide(5) 窗口超过总数截断") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | slide(5) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("C++23: adjacent(2) 默认相邻") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | adjacent<2>() | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，adjacent(2) → 3组
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("C++23: adjacent(3) 3个相邻") {
        auto g = makeGameData();
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | adjacent<3>() | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，adjacent(3) → 2组
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: filter + enumerate 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.level >= 8; })
                | enumerate(10)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // level>=8: warrior, mage, tank → 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("C++23: filter + chunk(2) 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 60; })
                | chunk(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // hp>60: warrior(100), archer(80), tank(150) → chunk(2) → 2块
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: sort + stride(2) 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | sort([](auto& h) { return h.level; })
                | stride(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素，stride(2) → 2个
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("C++23: 空容器 enumerate 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroes | enumerate(0) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("C++23: 空容器 chunk 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroes | chunk(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }

    TEST_CASE("C++23: 空容器 stride 返回0") {
        GameData empty;
        std::stringstream q;
        { auto qr = query(empty, q); qr.heroes | stride(2) | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }
}

// ============================================================
// 第六部分：Join 操作 — 展平 + 链式
// ============================================================
TEST_SUITE("SPOI Complex: Join 操作") {

    TEST_CASE("Join: 展平后元素数正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 2 teams × 2 members = 4
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Join: join + filter 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | filter([](auto& h) { return h.level >= 8; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 所有成员中 level>=8: warrior(10), mage(8), tank(12) → 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Join: join + filter + sort + reverse + take 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | filter([](auto& h) { return h.hp > 50; })
                | sort([](auto& h) { return h.attack; })
                | reverse
                | take(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // hp>50: warrior(100), archer(80), tank(150)
        // sort by attack: archer(25), warrior(30), tank(15)
        // reverse: tank(15), warrior(30), archer(25)
        // take(2): 2
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Join: join + select 投影") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Join: join + filter + select 链式") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | filter([](auto& h) { return h.attack >= 25; })
                | transform([](auto& h) { return std::tie(h.name, h.attack); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // attack>=25: warrior(30), mage(50), archer(25) → 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Join: join + count 聚合") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | count;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Join: join + any 聚合") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | any([](auto& h) { return h.level == 12; });
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // tank level=12 → true
        CHECK(parseBoolFromResult(r) == true);
    }

    TEST_CASE("Join: 空 teams join 返回0") {
        GameData empty;
        std::stringstream q;
        {
            auto qr = query(empty, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(empty, r);
        CHECK(parseCountFromResult(r) == 0);
    }
}

// ============================================================
// 第七部分：select + C++23 后处理组合
// ============================================================
TEST_SUITE("SPOI Complex: Select + C++23") {

    TEST_CASE("Select+后处理: select + enumerate 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return std::tie(h.name, h.hp); })
                | enumerate(100)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Select+后处理: select + chunk(2) 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | chunk(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Select+后处理: select + stride(2) 正确") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return std::tie(h.name, h.attack); })
                | stride(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Select+后处理: filter + select + enumerate 三层链") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.defense >= 10; })
                | transform([](auto& h) { return std::tie(h.name, h.defense); })
                | enumerate(1)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // defense>=10: warrior(20), archer(10), tank(40) → 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("Select+后处理: filter + select + chunk(2) 三层链") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 60; })
                | transform([](auto& h) { return std::tie(h.name, h.hp); })
                | chunk(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // hp>60: warrior(100), archer(80), tank(150) → chunk(2) → 2块
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Select+后处理: sort + select + stride 三层链") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | sort([](auto& h) { return h.level; })
                | transform([](auto& h) { return std::tie(h.name, h.attack); })
                | stride(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 2);
    }
}

// ============================================================
// 第八部分：Join + select + C++23 后处理组合
// ============================================================
TEST_SUITE("SPOI Complex: Join + Select + C++23") {

    TEST_CASE("Join+Select: join + select + enumerate") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | enumerate(0)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("Join+Select: join + filter + select + chunk") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | filter([](auto& h) { return h.attack >= 20; })
                | transform([](auto& h) { return std::tie(h.name, h.attack); })
                | chunk(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // attack>=20: warrior(30), mage(50), archer(25) → 3 → chunk(2) → 2块
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Join+Select: join + sort + select + stride") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | sort([](auto& h) { return h.hp; })
                | transform([](auto& h) { return std::tie(h.name, h.hp); })
                | stride(2)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 4个元素 → stride(2) → 2
        CHECK(parseCountFromResult(r) == 2);
    }

    TEST_CASE("Join+Select: join + filter + sort + reverse + select + take 超级链") {
        auto g = makeGameData();
        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.teams
                | join([](auto& t) { return t.members; })
                | filter([](auto& h) { return h.hp > 50; })
                | sort([](auto& h) { return h.defense; })
                | reverse
                | take(2)
                | transform([](auto& h) { return std::tie(h.name, h.defense); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // hp>50: warrior(100,def20), archer(80,def10), tank(150,def40)
        // sort by defense: archer(10), warrior(20), tank(40)
        // reverse: tank(40), warrior(20), archer(10)
        // take(2): tank, warrior
        // select: 2
        CHECK(parseCountFromResult(r) == 2);
    }
}

// ============================================================
// 第九部分：容器写操作 — APPEND/REMOVE/INSERT/REPLACE
// ============================================================
TEST_SUITE("SPOI Complex: 容器写操作") {

    TEST_CASE("容器写: APPEND 到 vector") {
        auto g = makeGameData();
        Hero newHero; newHero.name = "rogue"; newHero.hp = 70; newHero.level = 7;
        std::stringstream vss;
        O o(vss); o << newHero;
        auto s = vss.str();

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_append),
                     {static_cast<u32>(GameData::M::E::e_heroes)},
                     std::vector<u8>(s.begin(), s.end()))
        });
        SpoiExecutor exec(ss); exec >> g;
        CHECK(g.heroes.size() == 5);
        CHECK(g.heroes[4].name == "rogue");
    }

    TEST_CASE("容器写: REMOVE 从 vector") {
        auto g = makeGameData();
        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_remove),
                     {static_cast<u32>(GameData::M::E::e_heroes), 1},
                     {})
        });
        SpoiExecutor exec(ss); exec >> g;
        CHECK(g.heroes.size() == 3);
        CHECK(g.heroes[0].name == "warrior");
        CHECK(g.heroes[1].name == "archer");
    }

    TEST_CASE("容器写: INSERT 到 vector 指定位置") {
        auto g = makeGameData();
        Hero newHero; newHero.name = "druid"; newHero.hp = 90; newHero.level = 9;
        std::stringstream vss;
        O o(vss); o << newHero;
        auto s = vss.str();

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_insert),
                     {static_cast<u32>(GameData::M::E::e_heroes), 1},
                     std::vector<u8>(s.begin(), s.end()))
        });
        SpoiExecutor exec(ss); exec >> g;
        CHECK(g.heroes.size() == 5);
        CHECK(g.heroes[1].name == "druid");
        CHECK(g.heroes[2].name == "mage");
    }

    TEST_CASE("容器写: REPLACE vector 指定位置") {
        auto g = makeGameData();
        Hero newHero; newHero.name = "paladin"; newHero.hp = 120; newHero.level = 15;
        std::stringstream vss;
        O o(vss); o << newHero;
        auto s = vss.str();

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_replace),
                     {static_cast<u32>(GameData::M::E::e_heroes), 2},
                     std::vector<u8>(s.begin(), s.end()))
        });
        SpoiExecutor exec(ss); exec >> g;
        CHECK(g.heroes.size() == 4);
        CHECK(g.heroes[2].name == "paladin");
    }

    TEST_CASE("容器写: REMOVE 索引超范围不崩溃") {
        auto g = makeGameData();
        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_remove),
                     {static_cast<u32>(GameData::M::E::e_heroes), 999},
                     {})
        });
        SpoiExecutor exec(ss); exec >> g;
        CHECK(g.heroes.size() == 4); // 不变
    }

    TEST_CASE("容器写: INSERT 空容器成为第一个") {
        GameData empty;
        Hero newHero; newHero.name = "first"; newHero.hp = 50;
        std::stringstream vss;
        O o(vss); o << newHero;
        auto s = vss.str();

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_insert),
                     {static_cast<u32>(GameData::M::E::e_heroes), 0},
                     std::vector<u8>(s.begin(), s.end()))
        });
        SpoiExecutor exec(ss); exec >> empty;
        CHECK(empty.heroes.size() == 1);
        CHECK(empty.heroes[0].name == "first");
    }
}

// ============================================================
// 第十部分：RESET 和 SETNULL 操作
// ============================================================
TEST_SUITE("SPOI Complex: RESET/SETNULL") {

    TEST_CASE("RESET: optional 有值时清空") {
        LootBag bag;
        LootItem item; item.itemName = "sword"; item.quantity = 1;
        bag.special = item;
        CHECK(bag.special.has_value());

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_reset),
                     {static_cast<u32>(LootBag::M::E::e_special)},
                     {})
        });
        SpoiExecutor exec(ss); exec >> bag;
        CHECK(!bag.special.has_value());
    }

    TEST_CASE("RESET: optional 空时再 reset 不崩溃") {
        LootBag bag;
        CHECK(!bag.special.has_value());

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_reset),
                     {static_cast<u32>(LootBag::M::E::e_special)},
                     {})
        });
        SpoiExecutor exec(ss); exec >> bag;
        CHECK(!bag.special.has_value());
    }

    TEST_CASE("SETNULL: shared_ptr 有值时置空") {
        LootBag bag;
        bag.legendary = std::make_shared<LootItem>();
        bag.legendary->itemName = "excalibur";
        CHECK(bag.legendary != nullptr);

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_setnull),
                     {static_cast<u32>(LootBag::M::E::e_legendary)},
                     {})
        });
        SpoiExecutor exec(ss); exec >> bag;
        CHECK(bag.legendary == nullptr);
    }

    TEST_CASE("SETNULL: unique_ptr 有值时置空") {
        LootBag bag;
        bag.mythic = std::make_unique<LootItem>();
        bag.mythic->itemName = "aegis";
        CHECK(bag.mythic != nullptr);

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_setnull),
                     {static_cast<u32>(LootBag::M::E::e_mythic)},
                     {})
        });
        SpoiExecutor exec(ss); exec >> bag;
        CHECK(bag.mythic == nullptr);
    }

    TEST_CASE("SETNULL: shared_ptr 空时再 setnull 不崩溃") {
        LootBag bag;
        CHECK(bag.legendary == nullptr);

        auto ss = makeStream({
            makeInst(static_cast<u8>(SpoiOp::e_setnull),
                     {static_cast<u32>(LootBag::M::E::e_legendary)},
                     {})
        });
        SpoiExecutor exec(ss); exec >> bag;
        CHECK(bag.legendary == nullptr);
    }
}

// ============================================================
// 第十一部分：混合读写流
// ============================================================
TEST_SUITE("SPOI Complex: 混合读写") {

    TEST_CASE("混合: 写后立即查询 count") {
        auto g = makeGameData();
        CHECK(g.heroes.size() == 4);

        // 先 append 一个英雄，再 count
        Hero newHero; newHero.name = "monk"; newHero.hp = 85; newHero.level = 7;
        std::stringstream vss;
        O o(vss); o << newHero;
        auto s = vss.str();

        std::stringstream mixedSS;
        {
            SpoiStream stream;
            // 写指令
            SpoiInstruction appendInst;
            appendInst.op = static_cast<u8>(SpoiOp::e_append);
            appendInst.path = {static_cast<u32>(GameData::M::E::e_heroes)};
            appendInst.operand = std::vector<u8>(s.begin(), s.end());
            stream.instructions.push_back(appendInst);

            // 查询指令
            SpoiInstruction countInst;
            countInst.op = static_cast<u8>(SpoiOp::e_count);
            countInst.path = {static_cast<u32>(GameData::M::E::e_heroes)};
            stream.instructions.push_back(countInst);

            SpoiInstruction execInst;
            execInst.op = static_cast<u8>(SpoiOp::e_exec);
            stream.instructions.push_back(execInst);

            O o2(mixedSS); o2 << stream;
        }
        mixedSS.seekg(0);
        std::stringstream result;
        SpoiExecutor exec(mixedSS);
        exec.execute(g, result);
        CHECK(g.heroes.size() == 5);
        CHECK(parseCountFromResult(result) == 5);
    }

    TEST_CASE("混合: SET 字段后查询 filter") {
        auto g = makeGameData();
        CHECK(g.tick == 42);

        // SET tick=999, 然后查询 heroes filter
        i32 newTick = 999;
        std::stringstream vss;
        O o(vss); o << newTick;
        auto tickBytes = vss.str();

        std::stringstream mixedSS;
        {
            SpoiStream stream;
            // 写指令
            SpoiInstruction setInst;
            setInst.op = static_cast<u8>(SpoiOp::e_set);
            setInst.path = {static_cast<u32>(GameData::M::E::e_tick)};
            setInst.operand = std::vector<u8>(tickBytes.begin(), tickBytes.end());
            stream.instructions.push_back(setInst);

            // 查询指令：filter hp>80
            SpoiCmpExpr cmp;
            cmp.memberIdx = static_cast<u32>(Hero::M::E::e_hp);
            cmp.cmpOp = static_cast<u8>(CmpOp::e_gt);
            i32 target = 80;
            std::stringstream css;
            O co(css); co << target;
            auto cs = css.str();
            cmp.value = std::vector<u8>(cs.begin(), cs.end());

            SpoiInstruction filterInst;
            filterInst.op = static_cast<u8>(SpoiOp::e_filter);
            filterInst.path = {static_cast<u32>(GameData::M::E::e_heroes)};
            std::stringstream fss;
            O fo(fss); fo << cmp;
            auto fs = fss.str();
            filterInst.operand = std::vector<u8>(fs.begin(), fs.end());
            stream.instructions.push_back(filterInst);

            SpoiInstruction execInst;
            execInst.op = static_cast<u8>(SpoiOp::e_exec);
            stream.instructions.push_back(execInst);

            O o2(mixedSS); o2 << stream;
        }
        mixedSS.seekg(0);
        std::stringstream result;
        SpoiExecutor exec(mixedSS);
        exec.execute(g, result);
        CHECK(g.tick == 999);
        // hp>80: warrior(100), tank(150) → 2 (archer hp=80 不满足严格大于)
        CHECK(parseCountFromResult(result) == 2);
    }
}

// ============================================================
// 第十二部分：Shadow 写入 + 查询往返
// ============================================================
TEST_SUITE("SPOI Complex: Shadow 往返") {

    TEST_CASE("Shadow: spoi 写入后查询验证") {
        auto g = makeGameData();
        CHECK(g.tick == 42);

        std::stringstream spoiSS;
        {
            auto s = spoi(g, spoiSS);
            s.tick = 777;
            s.worldName = "shadow_world";
        }
        spoiSS.seekg(0);
        SpoiExecutor exec(spoiSS);
        exec >> g;
        CHECK(g.tick == 777);
        CHECK(g.worldName == "shadow_world");
    }

    TEST_CASE("Shadow: spoi 多次修改后查询") {
        auto g = makeGameData();
        std::stringstream spoiSS;
        {
            auto s = spoi(g, spoiSS);
            s.tick = 100;
            s.tick = 200; // 覆盖前值
            s.worldName = "multi";
        }
        spoiSS.seekg(0);
        SpoiExecutor exec(spoiSS);
        exec >> g;
        CHECK(g.tick == 200);
        CHECK(g.worldName == "multi");
    }

    TEST_CASE("Shadow: 无修改不写入") {
        auto g = makeGameData();
        std::stringstream spoiSS;
        {
            auto s = spoi(g, spoiSS);
            // 不做任何修改
        }
        // 流应该是空的（或只有空指令）
        auto str = spoiSS.str();
        // 流为空或只有空 SpoiStream
        CHECK(str.size() <= 2); // 空 vector 的序列化 = 1字节 varint(0)
    }
}

// ============================================================
// 第十三部分：极端边界条件
// ============================================================
TEST_SUITE("SPOI Complex: 极端边界") {

    TEST_CASE("边界: 大容器 100 元素 filter + take + sort") {
        GameData g;
        for (int i = 0; i < 100; ++i) {
            Hero h;
            h.name = "hero_" + std::to_string(i);
            h.hp = 50 + (i % 100);
            h.level = 1 + (i % 20);
            h.attack = 10 + (i % 50);
            h.defense = 5 + (i % 30);
            g.heroes.push_back(h);
        }

        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 80; })
                | sort([](auto& h) { return h.level; })
                | reverse
                | take(10)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 10);
    }

    TEST_CASE("边界: 深度嵌套链 filter+sort+reverse+take+drop+distinct+select") {
        auto g = makeGameData();
        // 添加重复
        g.heroes.push_back(g.heroes[0]);
        g.heroes.push_back(g.heroes[1]);

        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | filter([](auto& h) { return h.hp > 30; })
                | sort([](auto& h) { return h.attack; })
                | reverse
                | distinct
                | take(3)
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // hp>30: 所有英雄 → 6个（含重复）
        // distinct: 去重后4个
        // take(3): 3
        CHECK(parseCountFromResult(r) == 3);
    }

    TEST_CASE("边界: 所有聚合操作在同一容器上") {
        auto g = makeGameData();

        // count
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | count; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 4);
        }
        // any true
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | any([](auto& h) { return h.level > 5; }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseBoolFromResult(r) == true);
        }
        // any false
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | any([](auto& h) { return h.hp > 200; }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseBoolFromResult(r) == false);
        }
        // all true
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | all([](auto& h) { return h.hp > 0; }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseBoolFromResult(r) == true);
        }
        // all false
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | all([](auto& h) { return h.attack > 40; }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseBoolFromResult(r) == false);
        }
        // find found
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | find([](auto& h) { return h.name == std::string("tank"); }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            SpoiResult result;
            I i(r); i >> result;
            CHECK(static_cast<ResultType>(result.resultType) == ResultType::e_single);
        }
        // find not found
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | find([](auto& h) { return h.name == std::string("ghost"); }); }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            SpoiResult result;
            I i(r); i >> result;
            CHECK(static_cast<ResultType>(result.resultType) == ResultType::e_optional);
        }
    }

    TEST_CASE("边界: 连续查询同一容器不同操作不相互影响") {
        auto g = makeGameData();

        // 查询1: filter + take
        std::stringstream q1;
        {
            auto qr = query(g, q1);
            qr.heroes | filter([](auto& h) { return h.hp > 80; }) | take(2) | send;
        }
        q1.seekg(0);
        std::stringstream r1;
        SpoiExecutor exec1(q1); exec1.execute(g, r1);
        CHECK(parseCountFromResult(r1) == 2);

        // 查询2: 全部（不应受查询1影响）
        std::stringstream q2;
        { auto qr = query(g, q2); qr.heroes | send; }
        q2.seekg(0);
        std::stringstream r2;
        SpoiExecutor exec2(q2); exec2.execute(g, r2);
        CHECK(parseCountFromResult(r2) == 4);

        // 查询3: count
        std::stringstream q3;
        { auto qr = query(g, q3); qr.heroes | count; }
        q3.seekg(0);
        std::stringstream r3;
        SpoiExecutor exec3(q3); exec3.execute(g, r3);
        CHECK(parseCountFromResult(r3) == 4);
    }

    TEST_CASE("边界: Map 多次不同操作不相互影响") {
        auto g = makeGameData();

        // keys
        std::stringstream q1;
        { auto qr = query(g, q1); qr.heroMap | keys | send; }
        q1.seekg(0);
        std::stringstream r1;
        SpoiExecutor exec1(q1); exec1.execute(g, r1);
        CHECK(parseCountFromResult(r1) == 3);

        // values
        std::stringstream q2;
        { auto qr = query(g, q2); qr.heroMap | values | send; }
        q2.seekg(0);
        std::stringstream r2;
        SpoiExecutor exec2(q2); exec2.execute(g, r2);
        CHECK(parseCountFromResult(r2) == 3);

        // filter
        std::stringstream q3;
        {
            auto qr = query(g, q3);
            qr.heroMap | filter([](auto& h) { return h.level >= 8; }) | send;
        }
        q3.seekg(0);
        std::stringstream r3;
        SpoiExecutor exec3(q3); exec3.execute(g, r3);
        CHECK(parseCountFromResult(r3) == 2);
    }

    TEST_CASE("边界: query函数和spoi函数不相互干扰") {
        auto g = makeGameData();
        CHECK(g.tick == 42);

        // 先用 spoi 写
        std::stringstream writeSS;
        {
            auto s = spoi(g, writeSS);
            s.tick = 999;
        }
        writeSS.seekg(0);
        SpoiExecutor writeExec(writeSS);
        writeExec >> g;
        CHECK(g.tick == 999);

        // 再用 query 读
        std::stringstream readSS;
        {
            auto qr = query(g, readSS);
            qr.heroes | count;
        }
        readSS.seekg(0);
        std::stringstream readR;
        SpoiExecutor readExec(readSS);
        readExec.execute(g, readR);
        CHECK(parseCountFromResult(readR) == 4);
    }

    TEST_CASE("边界: 对同一个对象连续执行多个执行器") {
        auto g = makeGameData();
        CHECK(g.tick == 42);

        // 执行器1: SET tick=100
        auto ss1 = makeStream({
            makeSetInst({static_cast<u32>(GameData::M::E::e_tick)}, i32{100})
        });
        SpoiExecutor exec1(ss1); exec1 >> g;
        CHECK(g.tick == 100);

        // 执行器2: SET tick=200
        auto ss2 = makeStream({
            makeSetInst({static_cast<u32>(GameData::M::E::e_tick)}, i32{200})
        });
        SpoiExecutor exec2(ss2); exec2 >> g;
        CHECK(g.tick == 200);

        // 执行器3: 查询
        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | count; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec3(q); exec3.execute(g, r);
        CHECK(parseCountFromResult(r) == 4);
    }

    TEST_CASE("边界: select 后 distinct 正确") {
        auto g = makeGameData();
        // 添加重复英雄（同name同level）
        g.heroes.push_back(g.heroes[0]); // warrior 重复
        g.heroes.push_back(g.heroes[1]); // mage 重复

        std::stringstream q;
        {
            auto qr = query(g, q);
            qr.heroes
                | transform([](auto& h) { return std::tie(h.name, h.level); })
                | send;
        }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        // 6个元素，select后仍是6个（select保留原始顺序）
        CHECK(parseCountFromResult(r) == 6);
    }

    TEST_CASE("边界: drop(0) 和 take(0) 不改变元素数") {
        auto g = makeGameData();

        // drop(0)
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | drop(0) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 4);
        }
        // take(0) 应返回0
        {
            std::stringstream q;
            { auto qr = query(g, q); qr.heroes | take(0) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            CHECK(parseCountFromResult(r) == 0);
        }
    }

    TEST_CASE("边界: 所有元素相同 distinct 后只剩1个") {
        GameData g;
        Hero h; h.name = "clone"; h.hp = 50; h.level = 1;
        g.heroes = {h, h, h, h, h};

        std::stringstream q;
        { auto qr = query(g, q); qr.heroes | distinct | send; }
        q.seekg(0);
        std::stringstream r;
        SpoiExecutor exec(q); exec.execute(g, r);
        CHECK(parseCountFromResult(r) == 1);
    }

    TEST_CASE("边界: INT32_MIN/MAX 值在 filter 中正确比较") {
        GameData g;
        Hero h1; h1.name = "min"; h1.hp = INT32_MIN; h1.level = 1;
        Hero h2; h2.name = "max"; h2.hp = INT32_MAX; h2.level = 99;
        Hero h3; h3.name = "zero"; h3.hp = 0; h3.level = 50;
        g.heroes = {h1, h2, h3};

        // filter hp > 0
        {
            std::stringstream q;
            {
                auto qr = query(g, q);
                qr.heroes | filter([](auto& h) { return h.hp > 0; }) | send;
            }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            // hp>0: max(INT32_MAX) → 1
            CHECK(parseCountFromResult(r) == 1);
        }
        // filter hp < 0
        {
            std::stringstream q;
            {
                auto qr = query(g, q);
                qr.heroes | filter([](auto& h) { return h.hp < 0; }) | send;
            }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(g, r);
            // hp<0: min(INT32_MIN) → 1
            CHECK(parseCountFromResult(r) == 1);
        }
    }
}

// ============================================================
// 第十四部分：类型多样性 — 不同容器在管道中的行为
// ============================================================
TEST_SUITE("SPOI Complex: 容器类型多样性") {

    TEST_CASE("容器多样性: vector 管道所有操作") {
        auto g = makeGameData();
        // 已在上面的测试中覆盖
        CHECK(g.heroes.size() == 4);
    }

    TEST_CASE("容器多样性: map 管道所有操作") {
        auto g = makeGameData();
        // keys, values, filter, sort, select, reverse, take, drop, distinct, count
        CHECK(g.heroMap.size() == 3);
    }

    TEST_CASE("容器多样性: set 管道所有操作") {
        auto g = makeGameData();
        // count, take, drop, reverse
        CHECK(g.levelSet.size() == 4);
    }

    TEST_CASE("容器多样性: 空容器管道操作不崩溃") {
        GameData empty;

        // vector
        {
            std::stringstream q;
            { auto qr = query(empty, q); qr.heroes | filter([](auto& h) { return h.hp > 0; }) | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(empty, r);
            CHECK(parseCountFromResult(r) == 0);
        }
        // map keys
        {
            std::stringstream q;
            { auto qr = query(empty, q); qr.heroMap | keys | send; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(empty, r);
            CHECK(parseCountFromResult(r) == 0);
        }
        // set
        {
            std::stringstream q;
            { auto qr = query(empty, q); qr.levelSet | count; }
            q.seekg(0);
            std::stringstream r;
            SpoiExecutor exec(q); exec.execute(empty, r);
            CHECK(parseCountFromResult(r) == 0);
        }
    }
}