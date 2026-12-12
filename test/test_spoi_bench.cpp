/*
    SPOI 网络传输场景性能基准测试
    测量：序列化 → 传输大小 → 反序列化 → 执行 的完整往返耗时
*/
#include "test_spoi_common.hpp"
#include "stream-punk/StreamPunkSPOIShadow.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"
#include <sstream>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <vector>
#include <optional>

using namespace sp;
using namespace std::chrono;

UseSPOIShadow(SpoiTestState, Xt_SpoiTestState);

// 辅助：计时器
struct Timer {
    high_resolution_clock::time_point start = high_resolution_clock::now();
    double elapsed_us() {
        auto end = high_resolution_clock::now();
        return static_cast<double>(duration_cast<nanoseconds>(end - start).count()) / 1000.0;
    }
};

// 辅助：构建 SET 指令
template<typename T>
SpoiInstruction makeSetInst(std::vector<u32> path, T const& val) {
    std::stringstream vss;
    O o(vss); o << val;
    auto s = vss.str();
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = std::move(path);
    inst.operand = std::vector<u8>(s.begin(), s.end());
    return inst;
}

// 构建 SpoiStream 并序列化为字符串
std::string serializeStream(std::vector<SpoiInstruction> const& insts) {
    SpoiStream stream;
    stream.instructions = insts;
    std::stringstream ss;
    O o(ss); o << stream;
    return ss.str();
}

static const u32 E_PLAYERS = static_cast<u32>(SpoiTestState::M::E::e_players);
static const u32 E_HP = static_cast<u32>(SpoiTestPlayer::M::E::e_hp);
static const u32 E_X = static_cast<u32>(SpoiTestPlayer::M::E::e_x);
static const u32 E_Y = static_cast<u32>(SpoiTestPlayer::M::E::e_y);
static const u32 E_LEVEL = static_cast<u32>(SpoiTestPlayer::M::E::e_level);
static const u32 E_TICK = static_cast<u32>(SpoiTestState::M::E::e_tick);
static const u32 E_CURRENTMAP = static_cast<u32>(SpoiTestState::M::E::e_currentMap);

TEST_SUITE("SPOI 性能回归测试") {

TEST_CASE("性能回归: 201条SET指令 序列化→反序列化→执行") {
    // 201 条 SET 指令 (tick + 100*hp + 100*x)
    std::vector<SpoiInstruction> insts;
    insts.push_back(makeSetInst({E_TICK}, i32{42}));
    for (int i = 0; i < 100; ++i) {
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_HP}, i32{80 + i % 20}));
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_X}, f64{i * 1.5}));
    }

    std::string serialized = serializeStream(insts);
    size_t dataSize = serialized.size();

    std::cout << "\n[SPOI 性能] 201条SET指令: " << dataSize << " bytes (" << std::fixed << std::setprecision(1)
              << (dataSize / 1024.0) << " KB)" << std::endl;

    // 序列化大小应在合理范围 (2000-8000 bytes)
    CHECK(dataSize >= 2000);
    CHECK(dataSize < 8000);

    SpoiTestState clientState;
    for (int i = 0; i < 100; ++i) {
        SpoiTestPlayer p;
        p.name = "player_" + std::to_string(i);
        p.hp = 100;
        p.level = 1;
        p.x = static_cast<f64>(i);
        p.y = 0.0;
        clientState.players.push_back(p);
    }

    // 性能回归：反序列化+执行 201 条指令应在 10ms 内完成
    const int ITER = 1000;
    double total_us = 0;
    for (int i = 0; i < ITER; ++i) {
        SpoiTestState state = clientState;
        Timer t;
        std::stringstream ss(serialized);
        SpoiExecutor(ss) >> state;
        total_us += t.elapsed_us();
    }

    double avg_us = total_us / ITER;
    std::cout << "  反序列化+执行 1000次平均: " << std::fixed << std::setprecision(1) << avg_us << " μs" << std::endl;
    CHECK(avg_us < 10000.0);  // 性能回归阈值：10ms

    // 验证执行结果正确
    SpoiTestState finalState = clientState;
    {
        std::stringstream ss(serialized);
        SpoiExecutor(ss) >> finalState;
    }
    CHECK(finalState.tick == 42);
    CHECK(finalState.players.size() == 100);
    CHECK(finalState.players[0].hp == 80);
    CHECK(finalState.players[50].x == doctest::Approx(75.0));
}

TEST_CASE("性能回归: 单字段更新 序列化大小") {
    std::string spoiData = serializeStream({makeSetInst({E_TICK}, i32{42})});
    std::cout << "\n[SPOI 性能] 单字段SET: " << spoiData.size() << " bytes" << std::endl;

    // 单字段序列化应远小于等效 SQL 语句长度
    std::string mysqlSQL = "UPDATE game_state SET tick=42 WHERE id=1";
    CHECK(spoiData.size() < static_cast<size_t>(mysqlSQL.size()));
    CHECK(spoiData.size() > 0);
}

TEST_CASE("性能回归: 100玩家位置更新 序列化大小") {
    std::vector<SpoiInstruction> insts;
    for (int i = 0; i < 100; ++i) {
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_X}, f64{i * 1.5}));
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_Y}, f64{i * 2.5}));
    }

    auto spoiData = serializeStream(insts);
    std::cout << "\n[SPOI 性能] 200条SET(100玩家位置): " << spoiData.size() << " bytes ("
              << std::fixed << std::setprecision(1) << (spoiData.size() / 1024.0) << " KB)" << std::endl;

    // 200条SET指令序列化后应在合理范围内
    CHECK(spoiData.size() >= 3000);
    CHECK(spoiData.size() < 8000);
}

TEST_CASE("性能回归: 完整帧同步 402条SET指令") {
    // 100玩家，每帧更新 hp, x, y, level + tick + mapName = 402 条 SET
    std::vector<SpoiInstruction> insts;
    insts.push_back(makeSetInst({E_TICK}, i32{12345}));
    insts.push_back(makeSetInst({E_CURRENTMAP}, std::string("battlefield_01")));
    for (int i = 0; i < 100; ++i) {
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_HP}, i32{80 + i % 20}));
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_X}, f64{i * 1.5}));
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_Y}, f64{i * 2.5}));
        insts.push_back(makeSetInst({E_PLAYERS, static_cast<u32>(i), E_LEVEL}, i32{5 + i % 10}));
    }

    auto spoiData = serializeStream(insts);
    size_t dataSize = spoiData.size();

    std::cout << "\n[SPOI 性能] 402条SET(帧同步): " << dataSize << " bytes (" << std::fixed << std::setprecision(1)
              << (dataSize / 1024.0) << " KB)" << std::endl;

    // 402条SET指令序列化后应在合理范围
    CHECK(dataSize >= 6000);
    CHECK(dataSize < 15000);

    SpoiTestState clientState;
    for (int i = 0; i < 100; ++i)
        clientState.players.push_back(SpoiTestPlayer{});

    // 性能回归：反序列化+执行 402 条指令应在 20ms 内完成
    const int ITER = 1000;
    double total_us = 0;
    for (int i = 0; i < ITER; ++i) {
        SpoiTestState state = clientState;
        Timer t;
        std::stringstream ss(spoiData);
        SpoiExecutor(ss) >> state;
        total_us += t.elapsed_us();
    }

    double avg_us = total_us / ITER;
    std::cout << "  反序列化+执行 1000次平均: " << std::fixed << std::setprecision(1) << avg_us << " μs" << std::endl;
    CHECK(avg_us < 20000.0);  // 性能回归阈值：20ms

    // 验证帧同步执行结果正确
    SpoiTestState finalState = clientState;
    {
        std::stringstream ss(spoiData);
        SpoiExecutor(ss) >> finalState;
    }
    CHECK(finalState.tick == 12345);
    CHECK(finalState.currentMap == "battlefield_01");
    CHECK(finalState.players.size() == 100);
}

TEST_CASE("性能回归: 查询 filter/sort/take 1000元素") {
    SpoiTestState state;
    for (int i = 0; i < 1000; ++i) {
        SpoiTestPlayer p;
        p.name = "player_" + std::to_string(i);
        p.hp = 50 + i % 100;
        p.level = 1 + i % 20;
        p.x = static_cast<f64>(i);
        p.y = 0.0;
        state.players.push_back(p);
    }

    std::string queryData;
    {
        std::stringstream q;
        {
            auto qr = query(state, q);
            qr.players
                | filter([](auto& p) { return p.hp > 80; })
                | sort([](auto& p) { return p.level; })
                | take(10)
                | send;
        }
        queryData = q.str();
    }

    std::cout << "\n[SPOI 性能] 查询(filter+sort+take 1000元素): " << queryData.size() << " bytes" << std::endl;

    // 性能回归：查询 1000 元素应在 10ms 内完成
    const int ITER = 1000;
    double total_us = 0;
    for (int i = 0; i < ITER; ++i) {
        std::stringstream q(queryData);
        std::stringstream result;
        Timer t;
        SpoiExecutor exec(q);
        exec.execute(state, result);
        total_us += t.elapsed_us();
    }

    double avg_us = total_us / ITER;
    std::cout << "  查询执行 1000次平均: " << std::fixed << std::setprecision(1) << avg_us << " μs" << std::endl;
    CHECK(avg_us < 10000.0);  // 性能回归阈值：10ms

    // 验证查询产生了正确结果
    {
        std::stringstream q(queryData);
        std::stringstream result;
        SpoiExecutor exec(q);
        exec.execute(state, result);
        CHECK(result.str().size() > 0);
    }
}

} // TEST_SUITE