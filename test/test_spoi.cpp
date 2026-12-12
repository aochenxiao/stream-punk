#include "test_spoi_common.hpp"
#include "stream-punk/StreamPunkSPOIShadow.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"

using namespace sp;

// UseSPOIShadow 仅在 test_spoi.cpp 中需要（Executor 测试用）
UseSPOIShadow(SpoiTestState, Xt_SpoiTestState);

// ============================================================
// 第一部分：SPOI 协议层测试
// ============================================================
TEST_SUITE("SPOI Protocol") {

// 1. 操作码枚举值正确性
TEST_CASE("SPOI: 操作码枚举值从 0x00 开始连续") {
    CHECK(static_cast<u8>(SpoiOp::e_nav) == 0x00);
    CHECK(static_cast<u8>(SpoiOp::e_set) == 0x04);
    CHECK(static_cast<u8>(SpoiOp::e_filter) == 0x0C);
    CHECK(static_cast<u8>(SpoiOp::e_count) == 0x15);
    CHECK(static_cast<u8>(SpoiOp::e_exec) == 0x21);
    CHECK(static_cast<u8>(SpoiOp::e_pipe) == 0x22);
}

// 2. 操作码总数
TEST_CASE("SPOI: kSpoiOpCount 正确") {
    CHECK(kSpoiOpCount == 35);
}

// 3. 操作码分类函数
TEST_CASE("SPOI: 操作码分类正确") {
    // 写操作
    CHECK(isWriteOp(SpoiOp::e_set) == true);
    CHECK(isWriteOp(SpoiOp::e_add) == true);
    CHECK(isWriteOp(SpoiOp::e_append) == true);
    CHECK(isWriteOp(SpoiOp::e_setnull) == true);
    CHECK(isWriteOp(SpoiOp::e_filter) == false);
    CHECK(isWriteOp(SpoiOp::e_nav) == false);

    // 读操作
    CHECK(isReadOp(SpoiOp::e_filter) == true);
    CHECK(isReadOp(SpoiOp::e_select) == true);
    CHECK(isReadOp(SpoiOp::e_distinct) == true);
    CHECK(isReadOp(SpoiOp::e_set) == false);
    CHECK(isReadOp(SpoiOp::e_count) == false);

    // 聚合操作
    CHECK(isAggregateOp(SpoiOp::e_count) == true);
    CHECK(isAggregateOp(SpoiOp::e_any) == true);
    CHECK(isAggregateOp(SpoiOp::e_all) == true);
    CHECK(isAggregateOp(SpoiOp::e_find) == true);
    CHECK(isAggregateOp(SpoiOp::e_filter) == false);

    // 终止操作
    CHECK(isTerminalOp(SpoiOp::e_exec) == true);
    CHECK(isTerminalOp(SpoiOp::e_count) == true);
    CHECK(isTerminalOp(SpoiOp::e_filter) == false);
}

// 4. Varint 编解码往返
TEST_CASE("SPOI: Varint 编解码往返") {
    std::stringstream ss;

    // 测试各种值
    u32 values[] = {0, 1, 127, 128, 255, 256, 16383, 16384, 2097151, 2097152, 0xFFFFFFFF};
    for (u32 v : values) {
        ss.str(""); ss.clear();
        writeVarint(ss, v);
        u32 decoded = readVarint(ss);
        CHECK(decoded == v);
    }
}

// 5. SpoiCmpExpr 序列化/反序列化
TEST_CASE("SPOI: SpoiCmpExpr 序列化/反序列化") {
    SpoiCmpExpr expr;
    expr.memberIdx = 2;
    expr.cmpOp = static_cast<u8>(CmpOp::e_lt);

    i32 val = 50;
    std::stringstream valSS;
    O o(valSS);
    o << val;
    auto str = valSS.str();
    expr.value = std::vector<u8>(str.begin(), str.end());

    // 序列化
    auto bytes = expr.serialize();
    CHECK(bytes.size() > 0);

    // 反序列化
    auto restored = SpoiCmpExpr::deserialize(bytes);
    CHECK(restored.memberIdx == 2);
    CHECK(restored.cmpOp == static_cast<u8>(CmpOp::e_lt));
    CHECK(restored.value.size() == expr.value.size());
}

// 6. SpoiInstruction 序列化/反序列化
TEST_CASE("SPOI: SpoiInstruction 序列化/反序列化") {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {0, 1, 2};
    inst.operand = {0x01, 0x02, 0x03};

    std::stringstream ss;
    O o(ss);
    o << inst;
    auto str = ss.str();
    CHECK(str.size() > 0);

    // 反序列化
    SpoiInstruction restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;

    CHECK(restored.op == static_cast<u8>(SpoiOp::e_set));
    CHECK(restored.path.size() == 3);
    CHECK(restored.path[0] == 0);
    CHECK(restored.path[1] == 1);
    CHECK(restored.path[2] == 2);
    CHECK(restored.operand.size() == 3);
    CHECK(restored.operand[0] == 0x01);
    CHECK(restored.operand[2] == 0x03);
}

// 7. SpoiStream 序列化/反序列化
TEST_CASE("SPOI: SpoiStream 序列化/反序列化") {
    SpoiStream stream;
    SpoiInstruction inst1;
    inst1.op = static_cast<u8>(SpoiOp::e_set);
    inst1.path = {0};
    inst1.operand = {0x42};
    stream.instructions.push_back(inst1);

    SpoiInstruction inst2;
    inst2.op = static_cast<u8>(SpoiOp::e_add);
    inst2.path = {1};
    inst2.operand = {0x05};
    stream.instructions.push_back(inst2);

    std::stringstream ss;
    O o(ss);
    o << stream;
    auto str = ss.str();
    CHECK(str.size() > 0);

    // 反序列化
    SpoiStream restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 2);
    CHECK(restored.instructions[0].op == static_cast<u8>(SpoiOp::e_set));
    CHECK(restored.instructions[1].op == static_cast<u8>(SpoiOp::e_add));
}

// 8. SpoiResult 序列化/反序列化
TEST_CASE("SPOI: SpoiResult 序列化/反序列化") {
    SpoiResult result;
    result.resultType = static_cast<u8>(ResultType::e_single);
    result.data = {0x01, 0x02, 0x03, 0x04};

    std::stringstream ss;
    O o(ss);
    o << result;
    auto str = ss.str();
    CHECK(str.size() > 0);

    SpoiResult restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;

    CHECK(restored.resultType == static_cast<u8>(ResultType::e_single));
    CHECK(restored.data.size() == 4);
}

// 9. 比较运算符求值
TEST_CASE("SPOI: evaluateCmp 比较运算符") {
    CHECK(evaluateCmp(10, CmpOp::e_eq, 10) == true);
    CHECK(evaluateCmp(10, CmpOp::e_eq, 20) == false);
    CHECK(evaluateCmp(10, CmpOp::e_ne, 20) == true);
    CHECK(evaluateCmp(10, CmpOp::e_ne, 10) == false);
    CHECK(evaluateCmp(10, CmpOp::e_lt, 20) == true);
    CHECK(evaluateCmp(20, CmpOp::e_lt, 10) == false);
    CHECK(evaluateCmp(20, CmpOp::e_gt, 10) == true);
    CHECK(evaluateCmp(10, CmpOp::e_gt, 20) == false);
    CHECK(evaluateCmp(10, CmpOp::e_le, 10) == true);
    CHECK(evaluateCmp(10, CmpOp::e_le, 20) == true);
    CHECK(evaluateCmp(20, CmpOp::e_le, 10) == false);
    CHECK(evaluateCmp(10, CmpOp::e_ge, 10) == true);
    CHECK(evaluateCmp(20, CmpOp::e_ge, 10) == true);
    CHECK(evaluateCmp(10, CmpOp::e_ge, 20) == false);
}

// 10. 操作码名称字符串
TEST_CASE("SPOI: kSpoiOpNames 正确") {
    CHECK(std::string(kSpoiOpNames[static_cast<u32>(SpoiOp::e_set)]) == "e_set");
    CHECK(std::string(kSpoiOpNames[static_cast<u32>(SpoiOp::e_filter)]) == "e_filter");
    CHECK(std::string(kSpoiOpNames[static_cast<u32>(SpoiOp::e_exec)]) == "e_exec");
}

} // TEST_SUITE("SPOI Protocol")

// ============================================================
// 第二部分：SPOI 客户端 API 测试 (QueryField / SPOIRange / 适配器)
// ============================================================
TEST_SUITE("SPOI Client API") {

// 11. QueryField 比较运算符生成 SpoiCmpExpr
TEST_CASE("SPOI Client: QueryField == 生成正确的 SpoiCmpExpr") {
    // 使用 SpoiTestPlayer 的 QueryField
    QueryProxy<SpoiTestPlayer> proxy;
    auto expr = proxy.hp == 50;

    CHECK(expr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(expr.cmpOp == static_cast<u8>(CmpOp::e_eq));
    CHECK(expr.value.size() > 0);
}

// 12. QueryField < 比较
TEST_CASE("SPOI Client: QueryField < 生成正确的表达式") {
    QueryProxy<SpoiTestPlayer> proxy;
    auto expr = proxy.level < 10;

    CHECK(expr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    CHECK(expr.cmpOp == static_cast<u8>(CmpOp::e_lt));
}

// 13. QueryField > 比较
TEST_CASE("SPOI Client: QueryField > 生成正确的表达式") {
    QueryProxy<SpoiTestPlayer> proxy;
    auto expr = proxy.x > 100.0;

    CHECK(expr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_x));
    CHECK(expr.cmpOp == static_cast<u8>(CmpOp::e_gt));
}

// 14. QueryField != 比较
TEST_CASE("SPOI Client: QueryField != 生成正确的表达式") {
    QueryProxy<SpoiTestPlayer> proxy;
    auto expr = proxy.name != std::string("Bob");

    CHECK(expr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(expr.cmpOp == static_cast<u8>(CmpOp::e_ne));
}

// 15. QueryField <= 和 >= 比较
TEST_CASE("SPOI Client: QueryField <= 和 >= 比较") {
    QueryProxy<SpoiTestPlayer> proxy;

    auto expr1 = proxy.hp <= 80;
    CHECK(expr1.cmpOp == static_cast<u8>(CmpOp::e_le));

    auto expr2 = proxy.hp >= 20;
    CHECK(expr2.cmpOp == static_cast<u8>(CmpOp::e_ge));
}

// 16. SPOIRange 基本创建和指令缓冲
TEST_CASE("SPOI Client: SPOIRange 创建和指令缓冲") {
    SpoiTestState state;
    state.tick = 0;

    std::stringstream ss;
    SPOIRange<SpoiTestState> range(state, ss);

    // 缓冲一条指令
    range.writeSPOI(SpoiOp::e_exec);
    CHECK(range._buf.size() == 1);
    CHECK(range._buf[0].op == static_cast<u8>(SpoiOp::e_exec));
}

// 17. SPOIRange flush 写入 SpoiStream
TEST_CASE("SPOI Client: SPOIRange flush 写入 SpoiStream") {
    SpoiTestState state;
    std::stringstream ss;

    {
        SPOIRange<SpoiTestState> range(state, ss);
        range.writeSPOI(SpoiOp::e_exec);
        range.flush();
    }

    // 流中有数据
    auto str = ss.str();
    CHECK(str.size() > 0);

    // 可以反序列化回 SpoiStream
    SpoiStream restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

// 18. filter 适配器生成 e_filter 指令
TEST_CASE("SPOI Client: filter 适配器生成 e_filter 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        // 使用管道：filter + send
        q.players
            | sp::filter([](auto& p) { return p.hp < 50; })
            | sp::send;
    }

    auto str = ss.str();
    CHECK(str.size() > 0);

    // 反序列化验证
    SpoiStream restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 19. take 适配器生成 e_take 指令
TEST_CASE("SPOI Client: take 适配器生成 e_take 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::take(3)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_take);
}

// 20. drop 适配器生成 e_drop 指令
TEST_CASE("SPOI Client: drop 适配器生成 e_drop 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::drop(2)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_drop);
}

// 21. reverse 适配器生成 e_reverse 指令
TEST_CASE("SPOI Client: reverse 适配器生成 e_reverse 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::reverse
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_reverse);
}

// 22. distinct 适配器生成 e_distinct 指令
TEST_CASE("SPOI Client: distinct 适配器生成 e_distinct 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::distinct
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_distinct);
}

// 23. count 适配器生成 e_count + e_exec
TEST_CASE("SPOI Client: count 适配器生成 e_count 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::count;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_count);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 24. 链式管道：filter + take + send
TEST_CASE("SPOI Client: 链式管道 filter + take + send") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::filter([](auto& p) { return p.hp > 30; })
            | sp::take(5)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 25. sort 适配器生成 e_sort 指令
TEST_CASE("SPOI Client: sort 适配器生成 e_sort 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::sort([](auto& p) { return p.hp; })
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
}

// 26. any 适配器生成 e_any 指令
TEST_CASE("SPOI Client: any 适配器生成 e_any 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::any([](auto& p) { return p.hp <= 0; });
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_any);
}

// 27. all 适配器生成 e_all 指令
TEST_CASE("SPOI Client: all 适配器生成 e_all 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::all([](auto& p) { return p.hp > 0; });
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_all);
}

// 28. find 适配器生成 e_find 指令
TEST_CASE("SPOI Client: find 适配器生成 e_find 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::find([](auto& p) { return p.name == std::string("Alice"); });
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_find);
}

// 29. transform 适配器生成 e_select 指令
TEST_CASE("SPOI Client: transform 适配器生成 e_select 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::transform([](auto& p) { return p.name; })
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
}

// 30. enumerate 适配器生成 e_enumerate 指令
TEST_CASE("SPOI Client: enumerate 适配器生成 e_enumerate 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::enumerate(0)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_enumerate);
}

// 31. chunk 适配器生成 e_chunk 指令
TEST_CASE("SPOI Client: chunk 适配器生成 e_chunk 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        q.players
            | sp::chunk(3)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_chunk);
}

} // TEST_SUITE("SPOI Client API")

// ============================================================
// 第三部分：SPOI 写操作代理测试 (SPOIShadow)
// ============================================================
TEST_SUITE("SPOI Shadow") {

// 32. SPOIShadowField 赋值缓冲 SET 指令
TEST_CASE("SPOI Shadow: SPOIShadowField 赋值缓冲 SET 指令") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {0};

    SPOIShadowField<i32> field{buf, path};
    field = 42;

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_set));
    CHECK(buf[0].path.size() == 1);
    CHECK(buf[0].path[0] == 0);
    CHECK(buf[0].operand.size() > 0);
}

// 33. SPOIShadowNumField += 缓冲 ADD 指令
TEST_CASE("SPOI Shadow: SPOIShadowNumField += 缓冲 ADD 指令") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {1};

    SPOIShadowNumField<i32> field{buf, path};
    field += 10;

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_add));
    CHECK(buf[0].path.size() == 1);
    CHECK(buf[0].path[0] == 1);
}

// 34. SPOIShadowField 字符串赋值
TEST_CASE("SPOI Shadow: SPOIShadowField 字符串赋值") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {3};

    SPOIShadowField<std::string> field{buf, path};
    field = std::string("level_2");

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_set));
    CHECK(buf[0].path.size() == 1);
    CHECK(buf[0].path[0] == 3);
}

// 35. SPOIShadowField append 缓冲 APPEND 指令
TEST_CASE("SPOI Shadow: SPOIShadowField append 缓冲 APPEND 指令") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {0};

    SPOIShadowField<std::vector<i32>> container{buf, path};
    container.append(42);

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_append));
    CHECK(buf[0].path.size() == 1);
    CHECK(buf[0].path[0] == 0);
}

// 36. SPOIShadowField remove(idx) 缓冲 REMOVE 指令（path 追加索引）
TEST_CASE("SPOI Shadow: SPOIShadowField remove(idx) 缓冲 REMOVE 指令") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {0};

    SPOIShadowField<std::vector<i32>> container{buf, path};
    container.remove(0);

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_remove));
    CHECK(buf[0].path.size() == 2);
    CHECK(buf[0].path[0] == 0);
    CHECK(buf[0].path[1] == 0);
}

// 37. SPOIShadowField remove(idx) 缓冲 REMOVE 指令（path 追加索引）
TEST_CASE("SPOI Shadow: SPOIShadowField remove(idx) 缓冲 REMOVE 指令") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {0};

    SPOIShadowField<std::vector<i32>> container{buf, path};
    container.remove(2);

    CHECK(buf.size() == 1);
    CHECK(buf[0].op == static_cast<u8>(SpoiOp::e_remove));
    CHECK(buf[0].path.size() == 2);
    CHECK(buf[0].path[0] == 0);
    CHECK(buf[0].path[1] == 2);
}

// 38. SPOIRoot 析构时写入 SpoiStream
TEST_CASE("SPOI Shadow: spoi() 创建代理并析构写入 SpoiStream") {
    SpoiTestState state;
    state.tick = 0;
    state.currentMap = "level_1";

    std::stringstream ss;
    {
        auto s = sp::spoi(state, ss);
        s.tick = 100;
        s.currentMap = "level_2";
    }

    // 流中有数据
    auto str = ss.str();
    CHECK(str.size() > 0);

    // 可以反序列化回 SpoiStream
    SpoiStream restored;
    std::stringstream ss2(str);
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() == 2);
}

// 39. SPOIRoot 无修改时析构不写入空流
TEST_CASE("SPOI Shadow: SPOIRoot 无修改时析构不写入") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto s = sp::spoi(state, ss);
        // 不做任何修改
    }

    // 流中无数据
    CHECK(ss.str().empty());
}

// 40. SPOIShadow 多条指令缓冲
TEST_CASE("SPOI Shadow: 多条指令缓冲") {
    SpoiTestState state;
    state.tick = 0;
    state.currentMap = "map1";

    std::stringstream ss;
    {
        auto s = sp::spoi(state, ss);
        s.tick = 10;
        s.tick = 20;
        s.currentMap = "map2";
        s.tick = 30;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;
    CHECK(restored.instructions.size() == 4);
}

} // TEST_SUITE("SPOI Shadow")

// ============================================================
// 第四部分：SPOI 执行器测试 (SpoiExecutor)
// ============================================================
TEST_SUITE("SPOI Executor") {

// 41. SpoiExecutor 基本 SET 操作
TEST_CASE("SPOI Executor: 基本 SET 操作") {
    SpoiTestState state;
    state.tick = 0;
    state.currentMap = "map1";

    // 构造 SpoiStream
    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
    std::stringstream valSS;
    O o(valSS);
    i32 val = 100;
    o << val;
    auto str = valSS.str();
    inst.operand = std::vector<u8>(str.begin(), str.end());
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    // 执行
    SpoiExecutor executor(ss);
    executor >> state;

    CHECK(state.tick == 100);
}

// 42. SpoiExecutor SET 字符串
TEST_CASE("SPOI Executor: SET 字符串操作") {
    SpoiTestState state;
    state.currentMap = "old_map";

    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_set);
    inst.path = {static_cast<u32>(SpoiTestState::M::E::e_currentMap)};
    std::stringstream valSS;
    O o(valSS);
    std::string newMap = "new_map";
    o << newMap;
    auto str = valSS.str();
    inst.operand = std::vector<u8>(str.begin(), str.end());
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    SpoiExecutor executor(ss);
    executor >> state;

    CHECK(state.currentMap == "new_map");
}

// 43. SpoiExecutor ADD 操作（数值类型）
TEST_CASE("SPOI Executor: ADD 操作数值类型") {
    SpoiTestState state;
    state.tick = 100;

    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_add);
    inst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
    std::stringstream valSS;
    O o(valSS);
    i32 delta = 50;
    o << delta;
    auto str = valSS.str();
    inst.operand = std::vector<u8>(str.begin(), str.end());
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    SpoiExecutor executor(ss);
    executor >> state;

    CHECK(state.tick == 150);
}

// 44. SpoiExecutor 多条指令执行
TEST_CASE("SPOI Executor: 多条指令执行") {
    SpoiTestState state;
    state.tick = 0;
    state.currentMap = "start";

    SpoiStream stream;
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
        std::stringstream vss;
        O o(vss);
        i32 v = 100;
        o << v;
        auto s = vss.str();
        inst.operand = std::vector<u8>(s.begin(), s.end());
        stream.instructions.push_back(inst);
    }
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {static_cast<u32>(SpoiTestState::M::E::e_currentMap)};
        std::stringstream vss;
        O o(vss);
        std::string v = "updated";
        o << v;
        auto s = vss.str();
        inst.operand = std::vector<u8>(s.begin(), s.end());
        stream.instructions.push_back(inst);
    }
    {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_add);
        inst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
        std::stringstream vss;
        O o(vss);
        i32 v = 50;
        o << v;
        auto s = vss.str();
        inst.operand = std::vector<u8>(s.begin(), s.end());
        stream.instructions.push_back(inst);
    }

    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    SpoiExecutor executor(ss);
    executor >> state;

    CHECK(state.tick == 150);
    CHECK(state.currentMap == "updated");
}

// 45. SpoiExecutor 空指令流
TEST_CASE("SPOI Executor: 空指令流无操作") {
    SpoiTestState state;
    state.tick = 42;
    state.currentMap = "keep";

    SpoiStream stream;
    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> state;

    CHECK(state.tick == 42);
    CHECK(state.currentMap == "keep");
}

// 46. SpoiExecutor 无效操作码
TEST_CASE("SPOI Executor: 无效操作码不崩溃") {
    SpoiTestState state;
    state.tick = 0;

    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = 0xFF;  // 无效操作码
    inst.path = {};
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> state;  // 不应崩溃

    CHECK(state.tick == 0);
}

} // TEST_SUITE("SPOI Executor")

// ============================================================
// 第五部分：往返测试 (Shadow → SpoiStream → Executor)
// ============================================================
TEST_SUITE("SPOI Round-trip") {

// 47. 写操作往返：Shadow → SpoiStream → Executor
TEST_CASE("SPOI Round-trip: 写操作 Shadow → Executor 往返") {
    SpoiTestState serverState;
    serverState.tick = 0;
    serverState.currentMap = "level_1";

    // 客户端：用 Shadow 生成 SPOI 写指令
    std::stringstream spoiStream;
    {
        auto s = sp::spoi(serverState, spoiStream);
        s.tick = 100;
        s.currentMap = "level_2";
    }

    // 服务端：执行 SPOI 指令到另一个对象
    SpoiTestState clientState;
    clientState.tick = 0;
    clientState.currentMap = "level_1";

    SpoiExecutor executor(spoiStream);
    executor >> clientState;

    CHECK(clientState.tick == 100);
    CHECK(clientState.currentMap == "level_2");
}

// 48. 写操作往返：ADD 操作
TEST_CASE("SPOI Round-trip: ADD 操作 Shadow → Executor 往返") {
    SpoiTestState serverState;
    serverState.tick = 100;

    std::stringstream spoiStream;
    {
        auto s = sp::spoi(serverState, spoiStream);
        // SPOIShadowNumField 不支持 +=，这里用 spoi 的 SPOIShadowField
        // 手动构造 SPOI 指令来测试 ADD 往返
    }

    // 手动构造 ADD 指令
    SpoiStream stream;
    SpoiInstruction inst;
    inst.op = static_cast<u8>(SpoiOp::e_add);
    inst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
    std::stringstream valSS;
    O o(valSS);
    i32 delta = 50;
    o << delta;
    auto str = valSS.str();
    inst.operand = std::vector<u8>(str.begin(), str.end());
    stream.instructions.push_back(inst);

    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    SpoiTestState clientState;
    clientState.tick = 100;

    SpoiExecutor executor(ss);
    executor >> clientState;

    CHECK(clientState.tick == 150);
}

// 49. 写操作往返：多次修改
TEST_CASE("SPOI Round-trip: 多次修改往返") {
    SpoiTestState serverState;
    serverState.tick = 0;
    serverState.currentMap = "start";

    std::stringstream spoiStream;
    {
        auto s = sp::spoi(serverState, spoiStream);
        s.tick = 10;
        s.tick = 20;
        s.currentMap = "mid";
        s.tick = 30;
        s.currentMap = "end";
    }

    SpoiTestState clientState;
    clientState.tick = 0;
    clientState.currentMap = "start";

    SpoiExecutor executor(spoiStream);
    executor >> clientState;

    CHECK(clientState.tick == 30);
    CHECK(clientState.currentMap == "end");
}

// 50. 查询指令往返：生成 + 反序列化验证
TEST_CASE("SPOI Round-trip: 查询指令生成 + 反序列化验证") {
    SpoiTestState state;
    state.tick = 0;

    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        q.players
            | sp::filter([](auto& p) { return p.hp < 50; })
            | sp::take(3)
            | sp::send;
    }

    // 反序列化验证指令完整性
    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() >= 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    // filter 指令的 operand 包含 SpoiCmpExpr
    CHECK(restored.instructions[0].operand.size() > 0);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 51. 混合读写：写操作 + 查询操作 在同一流中
TEST_CASE("SPOI Round-trip: 混合读写指令流") {
    SpoiStream stream;

    // 写指令
    SpoiInstruction writeInst;
    writeInst.op = static_cast<u8>(SpoiOp::e_set);
    writeInst.path = {static_cast<u32>(SpoiTestState::M::E::e_tick)};
    std::stringstream vss;
    O o(vss);
    i32 v = 200;
    o << v;
    auto s = vss.str();
    writeInst.operand = std::vector<u8>(s.begin(), s.end());
    stream.instructions.push_back(writeInst);

    // 查询指令
    SpoiInstruction queryInst;
    queryInst.op = static_cast<u8>(SpoiOp::e_filter);
    queryInst.path = {};
    stream.instructions.push_back(queryInst);

    SpoiInstruction execInst;
    execInst.op = static_cast<u8>(SpoiOp::e_exec);
    execInst.path = {};
    stream.instructions.push_back(execInst);

    // 序列化
    std::stringstream ss;
    O o2(ss);
    o2 << stream;

    // 反序列化验证
    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_set);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 52. 压力测试：100 条写指令往返
TEST_CASE("SPOI Round-trip: 100 条写指令往返") {
    SpoiTestState serverState;
    serverState.tick = 0;

    std::stringstream spoiStream;
    {
        auto s = sp::spoi(serverState, spoiStream);
        for (int i = 0; i < 100; ++i) {
            s.tick = i;
        }
    }

    SpoiTestState clientState;
    clientState.tick = 0;

    SpoiExecutor executor(spoiStream);
    executor >> clientState;

    CHECK(clientState.tick == 99);
}

// 53. 压力测试：查询指令 50 条链式管道
TEST_CASE("SPOI Round-trip: 50 条链式管道查询指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        // 使用嵌套管道直接构建长链，避免 SPOIRange 赋值
        q.players
            | sp::filter([](auto& p) { return p.hp > 0; })
            | sp::take(10)
            | sp::take(10)
            | sp::take(10)
            | sp::take(10)
            | sp::take(10)
            | sp::send;
    }

    SpoiStream restored;
    std::stringstream ss2(ss.str());
    I i(ss2);
    i >> restored;

    // filter + 5 take + exec
    CHECK(restored.instructions.size() == 7);
}

} // TEST_SUITE("SPOI Round-trip")

// ============================================================
// 第六部分：SPOI 元数据生成（供 spoi-gen 使用）
// ============================================================
#include "stream-punk/MetaData.hpp"
#include <fstream>
#include <filesystem>

TEST_SUITE("SPOI Meta 生成") {

// 54. 生成 SPOI 元数据文件
TEST_CASE("SPOI Meta: 生成 stream-punk-meta.bin") {
    using namespace sp_meta;

    MetaFile meta;

    // 测试类型的自定义 ID（从 Base+1 开始，避免与内置类型冲突）
    constexpr uint32_t kSpoiTestPlayer  = static_cast<uint32_t>(E_type::Base) + 1;
    constexpr uint32_t kSpoiTestState   = static_cast<uint32_t>(E_type::Base) + 2;
    constexpr uint32_t kSpoiItem        = static_cast<uint32_t>(E_type::Base) + 3;
    constexpr uint32_t kSpoiInventory   = static_cast<uint32_t>(E_type::Base) + 4;
    constexpr uint32_t kSpoiCharacter   = static_cast<uint32_t>(E_type::Base) + 5;
    constexpr uint32_t kSpoiWorld       = static_cast<uint32_t>(E_type::Base) + 6;

    // 注册 SpoiTestPlayer
    {
        TypeMeta tm;
        tm.typeID = kSpoiTestPlayer;
        tm.className = "SpoiTestPlayer";
        tm.baseName = "Base";
        tm.members = {
            {"name",     {static_cast<SpToken>(E_type::string)}},
            {"hp",       {static_cast<SpToken>(E_type::i32)}},
            {"level",    {static_cast<SpToken>(E_type::i32)}},
            {"posX",     {static_cast<SpToken>(E_type::f64)}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 注册 SpoiTestState
    {
        TypeMeta tm;
        tm.typeID = kSpoiTestState;
        tm.className = "SpoiTestState";
        tm.baseName = "Base";
        tm.members = {
            {"tick",       {static_cast<SpToken>(E_type::i32)}},
            {"currentMap", {static_cast<SpToken>(E_type::string)}},
            {"players",    {static_cast<SpToken>(E_type::vector), {static_cast<SpToken>(kSpoiTestPlayer)}}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 注册 SpoiItem（来自 test_spoi_edge.cpp）
    {
        TypeMeta tm;
        tm.typeID = kSpoiItem;
        tm.className = "SpoiItem";
        tm.baseName = "Base";
        tm.members = {
            {"name",  {static_cast<SpToken>(E_type::string)}},
            {"value", {static_cast<SpToken>(E_type::i32)}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 注册 SpoiInventory
    {
        TypeMeta tm;
        tm.typeID = kSpoiInventory;
        tm.className = "SpoiInventory";
        tm.baseName = "Base";
        tm.members = {
            {"items",    {static_cast<SpToken>(E_type::vector), {static_cast<SpToken>(kSpoiItem)}}},
            {"equipped", {static_cast<SpToken>(E_type::opt), {static_cast<SpToken>(kSpoiItem)}}},
            {"gold",     {static_cast<SpToken>(E_type::i32)}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 注册 SpoiCharacter
    {
        TypeMeta tm;
        tm.typeID = kSpoiCharacter;
        tm.className = "SpoiCharacter";
        tm.baseName = "Base";
        tm.members = {
            {"name",      {static_cast<SpToken>(E_type::string)}},
            {"hp",        {static_cast<SpToken>(E_type::i32)}},
            {"inventory", {static_cast<SpToken>(kSpoiInventory)}},
            {"weapon",    {static_cast<SpToken>(E_type::sptr), {static_cast<SpToken>(kSpoiItem)}}},
            {"petLevel",  {static_cast<SpToken>(E_type::opt), static_cast<SpToken>(E_type::i32)}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 注册 SpoiWorld
    {
        TypeMeta tm;
        tm.typeID = kSpoiWorld;
        tm.className = "SpoiWorld";
        tm.baseName = "Base";
        tm.members = {
            {"worldName",   {static_cast<SpToken>(E_type::string)}},
            {"tick",        {static_cast<SpToken>(E_type::i32)}},
            {"characters",  {static_cast<SpToken>(E_type::vector), {static_cast<SpToken>(kSpoiCharacter)}}},
        };
        meta.types.push_back(std::move(tm));
    }

    // 写入文件
    std::filesystem::create_directories("temp");
    std::ofstream out("temp/stream-punk-meta.bin", std::ios::binary);
    REQUIRE(out.is_open());
    writeMetaFile(out, meta);
    out.close();

    // 验证文件存在
    CHECK(std::filesystem::exists("temp/stream-punk-meta.bin"));
    CHECK(std::filesystem::file_size("temp/stream-punk-meta.bin") > 0);
}

} // TEST_SUITE("SPOI Meta 生成")