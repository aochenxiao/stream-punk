#include "test_common.hpp"
#include "stream-punk/StreamPunkSPOIShadow.hpp"
#include "stream-punk/StreamPunkSPOIExecutor.hpp"
#include <sstream>
#include <fstream>
#include <deque>
#include <list>
#include <forward_list>
#include <set>
#include <unordered_set>

using namespace sp;

// ===== 类型注册 =====
UseSPOIShadow(MousePosition, Xt_MousePosition);
UseSPOIShadow(Test, Xt_Test);
UseSPOIShadow(ShadowTestData, Xt_ShadowTestData);

// ===== 容器操作测试用包装结构体 =====
struct VecW : public Base {
    #define Xt_VecW(X__) X__(std::vector<i32>, data, {})
    UseData(VecW);
};

struct DeqW : public Base {
    #define Xt_DeqW(X__) X__(std::deque<i32>, data, {})
    UseData(DeqW);
};

struct LstW : public Base {
    #define Xt_LstW(X__) X__(std::list<i32>, data, {})
    UseData(LstW);
};

struct FlstW : public Base {
    #define Xt_FlstW(X__) X__(std::forward_list<i32>, data, {})
    UseData(FlstW);
};

struct SetW : public Base {
    #define Xt_SetW(X__) X__(std::set<i32>, data, {})
    UseData(SetW);
};

struct USetW : public Base {
    #define Xt_USetW(X__) X__(std::unordered_set<i32>, data, {})
    UseData(USetW);
};

struct MapW : public Base {
    #define Xt_MapW(X__) X__(std::map<i32 DH std::string>, data, {})
    UseData(MapW);
};

struct UMapW : public Base {
    #define Xt_UMapW(X__) X__(std::unordered_map<i32 DH std::string>, data, {})
    UseData(UMapW);
};

struct OptW : public Base {
    #define Xt_OptW(X__) X__(std::optional<i32>, data, std::nullopt)
    UseData(OptW);
};

struct SPtrW : public Base {
    #define Xt_SPtrW(X__) X__(Sptr<i32>, data, {})
    UseData(SPtrW);
};

struct UPtrW : public Base {
    #define Xt_UPtrW(X__) X__(Uptr<i32>, data, {})
    UseData(UPtrW);
};

// ===== 辅助函数 =====

// 从 istream 读取 SpoiStream
SpoiStream readSpoiStream(std::istream& is) {
    SpoiStream stream;
    I i(is);
    i >> stream;
    return stream;
}

// 序列化值到 bytes
template<typename T>
std::vector<u8> serializeVal(T const& val) {
    std::stringstream ss;
    O o(ss);
    o << val;
    auto str = ss.str();
    return {str.begin(), str.end()};
}

// 将单个 SpoiInstruction 写入流并应用到目标对象
template<typename T>
void applySingleSpoi(T& obj, SpoiOp op, std::vector<u32> path, std::vector<u8> operand) {
    SpoiInstruction inst;
    inst.op = static_cast<u8>(op);
    inst.path = std::move(path);
    inst.operand = std::move(operand);

    SpoiStream stream;
    stream.instructions.push_back(std::move(inst));

    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> obj;
}

// 将 SpoiStream 序列化后通过 SpoiExecutor 应用到目标
template<typename T>
void applyStream(T& obj, SpoiStream& stream) {
    std::stringstream ss;
    O o(ss);
    o << stream;

    SpoiExecutor executor(ss);
    executor >> obj;
}

// 辅助函数：创建 MousePosition（UseData 阻止了聚合初始化）
inline MousePosition makePos(i32 x, i32 y) {
    MousePosition p;
    p.x = x;
    p.y = y;
    return p;
}

// 序列化 std::pair 为 operand bytes（key + value 分别序列化）
template<typename K, typename V>
std::vector<u8> serializePair(K const& key, V const& val) {
    std::stringstream ss;
    O o(ss);
    o << key;
    o << val;
    auto str = ss.str();
    return {str.begin(), str.end()};
}

// ============================================================
// 第一部分：SPOI Shadow Mode
// ============================================================
TEST_SUITE("SPOI Shadow Mode") {

// 1. 基本字段赋值通过 SpoiExecutor 回放
TEST_CASE("SPOI Shadow: 基本字段赋值通过 SpoiExecutor 回放") {
    MousePosition pos;
    pos.x = 100;
    pos.y = 200;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        s.x = 150;
    }
    CHECK(pos.x == 100);  // spoi 不修改原始对象

    SpoiExecutor(ss) >> pos;
    CHECK(pos.x == 150);
    CHECK(pos.y == 200);

    // 第二个字段
    std::stringstream ss2;
    {
        auto s = spoi(pos, ss2);
        s.y = 250;
    }
    SpoiExecutor(ss2) >> pos;
    CHECK(pos.x == 150);
    CHECK(pos.y == 250);
}

// 2. SpoiStream 指令写入流中
TEST_CASE("SPOI Shadow: SpoiStream 指令写入流中") {
    MousePosition pos;
    pos.x = 100;
    pos.y = 200;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        CHECK(ss.str().empty());  // spoi 作用域内流为空
        s.x = 150;
    }
    // 析构后流中有数据
    CHECK(!ss.str().empty());

    auto stream = readSpoiStream(ss);
    CHECK(stream.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(stream.instructions[0].op) == SpoiOp::e_set);
    CHECK(stream.instructions[0].path.size() == 1);
    CHECK(stream.instructions[0].path[0] == static_cast<u32>(MousePosition::M::E::e_x));
}

// 3. SpoiExecutor 应用指令到另一个对象
TEST_CASE("SPOI Shadow: SpoiExecutor 应用指令到另一个对象") {
    MousePosition serverPos;
    serverPos.x = 10;
    serverPos.y = 20;

    std::stringstream ss;
    {
        auto s = spoi(serverPos, ss);
        s.x = 99;
    }

    MousePosition clientPos;
    clientPos.x = 10;
    clientPos.y = 20;

    SpoiExecutor(ss) >> clientPos;
    CHECK(clientPos.x == 99);
    CHECK(clientPos.y == 20);
}

// 4. 多个字段修改
TEST_CASE("SPOI Shadow: 多个字段修改") {
    MousePosition pos;
    pos.x = 0;
    pos.y = 0;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        s.x = 10;
        s.y = 20;
        s.x = 30;
    }

    SpoiExecutor(ss) >> pos;
    CHECK(pos.x == 30);
    CHECK(pos.y == 20);

    // 验证指令数量
    auto streamData = ss.str();
    std::stringstream verifySS(streamData);
    auto stream = readSpoiStream(verifySS);
    CHECK(stream.instructions.size() == 3);
}

// 5. 复合赋值运算符（+= 直接映射，其他通过本地变量计算）
TEST_CASE("SPOI Shadow: 复合赋值运算符") {
    MousePosition pos;
    pos.x = 100;
    pos.y = 200;

    i32 curX = pos.x;
    i32 curY = pos.y;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        s.x = (curX += 50);   // 150
        s.y = (curY -= 30);   // 170
        s.x = (curX *= 2);    // 300
        s.x = (curX /= 3);    // 100
        s.x = (curX += 1);    // 101 (++)
        s.y = (curY += 1);    // 171 (++)
    }

    SpoiExecutor(ss) >> pos;
    CHECK(pos.x == 101);
    CHECK(pos.y == 171);
}

// 6. 字段赋值缓冲指令
TEST_CASE("SPOI Shadow: 字段赋值缓冲指令") {
    MousePosition pos;
    pos.x = 100;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        s.x = 100;  // 赋相同值也缓冲指令
    }
    // 新 API 不去重，每次赋值都缓冲
    auto stream = readSpoiStream(ss);
    CHECK(stream.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(stream.instructions[0].op) == SpoiOp::e_set);
}

// 7. std::string 字段
TEST_CASE("SPOI Shadow: std::string 字段") {
    Test obj;
    obj.name = "hello";

    std::stringstream ss;
    {
        auto s = spoi(obj, ss);
        s.name = "world";
    }

    SpoiExecutor(ss) >> obj;
    CHECK(obj.name == "world");

    std::stringstream ss2;
    {
        auto s = spoi(obj, ss2);
        s.name = std::string("world!");
    }
    SpoiExecutor(ss2) >> obj;
    CHECK(obj.name == "world!");
}

// 8. SpoiExecutor 往返测试
TEST_CASE("SPOI Shadow: SpoiExecutor 往返测试") {
    MousePosition original;
    original.x = 42;
    original.y = 84;

    std::stringstream ss;
    {
        auto s = spoi(original, ss);
        s.x = 99;
        s.y = 123;
    }

    MousePosition restored;
    restored.x = 42;
    restored.y = 84;

    SpoiExecutor(ss) >> restored;
    CHECK(restored.x == 99);
    CHECK(restored.y == 123);
}

// 9. 嵌套结构体整体赋值
TEST_CASE("SPOI Shadow: 嵌套结构体整体赋值") {
    ShadowTestData data;
    data.pos.x = 10;
    data.pos.y = 20;

    std::stringstream ss;
    {
        auto s = spoi(data, ss);
        s.pos = makePos(99, 20);
    }

    auto streamData = ss.str();
    SpoiExecutor(ss) >> data;
    CHECK(data.pos.x == 99);
    CHECK(data.pos.y == 20);

    // 再次修改
    std::stringstream ss2;
    {
        auto s = spoi(data, ss2);
        s.pos = makePos(99, 88);
    }
    SpoiExecutor(ss2) >> data;
    CHECK(data.pos.x == 99);
    CHECK(data.pos.y == 88);

    // 验证指令路径
    std::stringstream verifySS(streamData);
    auto stream = readSpoiStream(verifySS);
    CHECK(stream.instructions.size() == 1);
    CHECK(stream.instructions[0].path.size() == 1);
    CHECK(stream.instructions[0].path[0] == static_cast<u32>(ShadowTestData::M::E::e_pos));
}

// 10. 嵌套结构体 SpoiExecutor 往返
TEST_CASE("SPOI Shadow: 嵌套结构体 SpoiExecutor 往返") {
    ShadowTestData serverData;
    serverData.pos.x = 5;
    serverData.pos.y = 10;

    std::stringstream ss;
    {
        auto s = spoi(serverData, ss);
        s.pos = makePos(77, 88);
    }

    ShadowTestData clientData;
    clientData.pos.x = 5;
    clientData.pos.y = 10;

    SpoiExecutor(ss) >> clientData;
    CHECK(clientData.pos.x == 77);
    CHECK(clientData.pos.y == 88);
}

// 11. SPOIShadowField append 和 remove
TEST_CASE("SPOI Shadow: SPOIShadowField append 和 remove") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};

    SPOIShadowField<std::vector<i32>> container{buf, path};
    container.append(4);
    container.append(5);
    container.remove(0);

    CHECK(buf.size() == 3);
    CHECK(static_cast<SpoiOp>(buf[0].op) == SpoiOp::e_append);
    CHECK(static_cast<SpoiOp>(buf[2].op) == SpoiOp::e_remove);

    ShadowTestData data;
    data.numbers = {1, 2, 3};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 4);
    CHECK(data.numbers[0] == 2);
    CHECK(data.numbers[1] == 3);
    CHECK(data.numbers[2] == 4);
    CHECK(data.numbers[3] == 5);
}

// 12. SPOIShadowField remove 和 clear
TEST_CASE("SPOI Shadow: SPOIShadowField remove 和 clear") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};

    SPOIShadowField<std::vector<i32>> container{buf, path};
    container.remove(2);   // 删除索引 2（值 30）
    container.remove(3);   // 删除索引 3（原索引 4 的值 50，在第一次删除后变成索引 3）

    CHECK(buf.size() == 2);
    CHECK(static_cast<SpoiOp>(buf[0].op) == SpoiOp::e_remove);
    CHECK(static_cast<SpoiOp>(buf[1].op) == SpoiOp::e_remove);

    ShadowTestData data;
    data.numbers = {10, 20, 30, 40, 50};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 3);
    CHECK(data.numbers[0] == 10);
    CHECK(data.numbers[1] == 20);
    CHECK(data.numbers[2] == 40);
}

// 15. optional set 和 reset
TEST_CASE("SPOI Shadow: optional set 和 reset") {
    ShadowTestData data;
    data.optVal = std::nullopt;

    // set
    std::stringstream ss1;
    {
        auto s = spoi(data, ss1);
        s.optVal = std::optional<i32>(100);
    }
    auto streamData1 = ss1.str();
    SpoiExecutor(ss1) >> data;
    CHECK(data.optVal.has_value());
    CHECK(data.optVal.value() == 100);

    std::stringstream verifySS1(streamData1);
    auto stream1 = readSpoiStream(verifySS1);
    CHECK(stream1.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(stream1.instructions[0].op) == SpoiOp::e_set);

    // reset（通过 nullopt）
    std::stringstream ss2;
    {
        auto s = spoi(data, ss2);
        s.optVal = std::optional<i32>(std::nullopt);
    }
    SpoiExecutor(ss2) >> data;
    CHECK(!data.optVal.has_value());
}

// 16. 压力测试 50 次连续修改
TEST_CASE("SPOI Shadow: 压力测试 50 次连续修改") {
    MousePosition pos;
    pos.x = -1;
    pos.y = -1;

    std::stringstream ss;
    i32 curX = pos.x;
    i32 curY = pos.y;
    {
        auto s = spoi(pos, ss);
        for (int i = 0; i < 50; ++i) {
            if (i % 2 == 0) {
                s.x = (curX = i);
            } else {
                s.y = (curY = i);
            }
        }
    }

    auto streamData = ss.str();
    SpoiExecutor(ss) >> pos;
    CHECK(pos.x == 48);
    CHECK(pos.y == 49);

    std::stringstream verifySS(streamData);
    auto stream = readSpoiStream(verifySS);
    CHECK(stream.instructions.size() == 50);
}

// 17. SpoiExecutor 多次增量应用
TEST_CASE("SPOI Shadow: SpoiExecutor 多次增量应用") {
    MousePosition serverPos;
    serverPos.x = 0;
    serverPos.y = 0;

    std::stringstream ss1;
    {
        auto s = spoi(serverPos, ss1);
        s.x = 10;
        s.y = 20;
    }

    std::stringstream ss2;
    {
        auto s = spoi(serverPos, ss2);
        s.x = 30;
    }

    MousePosition clientPos;
    clientPos.x = 0;
    clientPos.y = 0;

    SpoiExecutor(ss1) >> clientPos;
    CHECK(clientPos.x == 10);
    CHECK(clientPos.y == 20);

    SpoiExecutor(ss2) >> clientPos;
    CHECK(clientPos.x == 30);
    CHECK(clientPos.y == 20);
}

// 18. 嵌套结构体整体赋值
TEST_CASE("SPOI Shadow: 嵌套结构体整体赋值验证指令") {
    ShadowTestData data;
    data.pos.x = 50;
    data.pos.y = 100;

    std::stringstream ss;
    {
        auto s = spoi(data, ss);
        s.pos = makePos(150, 100);  // 赋相同值
    }
    auto stream = readSpoiStream(ss);
    CHECK(stream.instructions.size() == 1);  // 新 API 不去重

    std::stringstream ss2;
    {
        auto s = spoi(data, ss2);
        s.pos = makePos(60, 100);  // 赋不同值
    }
    auto stream2 = readSpoiStream(ss2);
    CHECK(stream2.instructions.size() == 1);
}

// 19. 嵌套结构体复合赋值
TEST_CASE("SPOI Shadow: 嵌套结构体复合赋值") {
    ShadowTestData data;
    data.pos.x = 100;
    data.pos.y = 200;

    i32 curX = data.pos.x;
    i32 curY = data.pos.y;

    std::stringstream ss;
    {
        auto s = spoi(data, ss);
        s.pos = makePos(curX += 50, curY);      // 150, 200
    }
    std::stringstream ss2;
    {
        auto s = spoi(data, ss2);
        s.pos = makePos(curX, curY -= 80);      // 150, 120
    }
    std::stringstream ss3;
    {
        auto s = spoi(data, ss3);
        s.pos = makePos(curX *= 2, curY);       // 300, 120
    }
    std::stringstream ss4;
    {
        auto s = spoi(data, ss4);
        s.pos = makePos(curX /= 5, curY);       // 60, 120
    }
    std::stringstream ss5;
    {
        auto s = spoi(data, ss5);
        s.pos = makePos(curX += 1, curY);       // 61, 120
    }
    std::stringstream ss6;
    {
        auto s = spoi(data, ss6);
        s.pos = makePos(curX, curY += 1);       // 61, 121
    }

    SpoiExecutor(ss) >> data;
    SpoiExecutor(ss2) >> data;
    SpoiExecutor(ss3) >> data;
    SpoiExecutor(ss4) >> data;
    SpoiExecutor(ss5) >> data;
    SpoiExecutor(ss6) >> data;

    CHECK(data.pos.x == 61);
    CHECK(data.pos.y == 121);
}

// 20. 全结构体字段往返 SpoiExecutor
TEST_CASE("SPOI Shadow: 全结构体字段往返 SpoiExecutor") {
    ShadowTestData serverData;
    serverData.pos.x = 1;
    serverData.pos.y = 2;
    serverData.numbers = {10, 20};

    std::stringstream ss;
    std::vector<SpoiInstruction> buf;
    {
        auto s = spoi(serverData, ss);
        s.pos = makePos(11, 22);
    }

    // 容器操作通过 SPOIShadowField
    SpoiStream stream;
    {
        auto s = readSpoiStream(ss);
        stream.instructions = std::move(s.instructions);
    }

    std::vector<u32> numPath = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> numContainer{buf, numPath};
    numContainer.append(30);
    numContainer.remove(0);

    for (auto& inst : buf) stream.instructions.push_back(std::move(inst));

    // 第 4 个操作：修改 numbers[0]（通过整体赋值）
    serverData.numbers = {99, 20, 30};
    std::stringstream ss2;
    {
        auto s = spoi(serverData, ss2);
        s.numbers = std::vector<i32>{99, 20, 30};
    }
    auto stream2 = readSpoiStream(ss2);
    for (auto& inst : stream2.instructions) stream.instructions.push_back(std::move(inst));

    ShadowTestData clientData;
    clientData.pos.x = 1;
    clientData.pos.y = 2;
    clientData.numbers = {10, 20};

    applyStream(clientData, stream);

    CHECK(clientData.pos.x == 11);
    CHECK(clientData.pos.y == 22);
    CHECK(clientData.numbers.size() == 3);
    CHECK(clientData.numbers[0] == 99);
}

// 21. 压力测试 100 次 container append
TEST_CASE("SPOI Shadow: 压力测试 100 次 container append") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    constexpr int N = 100;
    for (int i = 0; i < N; ++i) {
        container.append(i);
    }
    CHECK(buf.size() == N);

    ShadowTestData data;
    data.numbers = {};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == N);
    for (int i = 0; i < N; ++i) {
        CHECK(data.numbers[i] == i);
    }
}

// 22. container 交错操作 + SpoiExecutor
TEST_CASE("SPOI Shadow: container 交错操作 + SpoiExecutor") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    container.append(40);       // 追加
    container.remove(0);        // 删索引 0
    container.append(50);       // 追加
    container.remove(1);        // 删索引 1

    // 手动构造 SET 指令修改 numbers[0]
    SpoiInstruction setInst;
    setInst.op = static_cast<u8>(SpoiOp::e_set);
    setInst.path = {static_cast<u32>(ShadowTestData::M::E::e_numbers), 0};
    setInst.operand = serializeVal(i32{99});
    buf.push_back(std::move(setInst));

    CHECK(buf.size() == 5);

    ShadowTestData data;
    data.numbers = {10, 20, 30};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    // 操作序列: append(40) → [10,20,30,40] → remove(0) → [20,30,40] → append(50) → [20,30,40,50] → remove(1) → [20,40,50] → set [0]=99 → [99,40,50]
    CHECK(data.numbers.size() == 3);
    CHECK(data.numbers[0] == 99);
    CHECK(data.numbers[1] == 40);
    CHECK(data.numbers[2] == 50);
}

// 23. 混合操作：容器和嵌套结构体
TEST_CASE("SPOI Shadow: 混合操作容器和嵌套结构体") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> numPath = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> numContainer{buf, numPath};
    numContainer.append(30);

    // pos 整体赋值
    SpoiInstruction posInst;
    posInst.op = static_cast<u8>(SpoiOp::e_set);
    posInst.path = {static_cast<u32>(ShadowTestData::M::E::e_pos)};
    posInst.operand = serializeVal(makePos(42, 99));
    buf.push_back(std::move(posInst));

    CHECK(buf.size() == 2);

    ShadowTestData data;
    data.pos.x = 0;
    data.pos.y = 0;
    data.numbers = {10, 20};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.pos.x == 42);
    CHECK(data.pos.y == 99);
    CHECK(data.numbers.size() == 3);
    CHECK(data.numbers[2] == 30);
}

// 24. 压力测试容器操作
TEST_CASE("SPOI Shadow: 压力测试容器操作") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    for (int i = 0; i < 50; ++i) {
        container.append(i);
    }

    for (int i = 0; i < 50; i += 2) {
        SpoiInstruction inst;
        inst.op = static_cast<u8>(SpoiOp::e_set);
        inst.path = {static_cast<u32>(ShadowTestData::M::E::e_numbers), static_cast<u32>(i)};
        inst.operand = serializeVal(i32{i * 100});
        buf.push_back(std::move(inst));
    }

    CHECK(buf.size() == 75);

    ShadowTestData data;
    data.numbers = {};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 50);
    for (int i = 0; i < 50; ++i) {
        if (i % 2 == 0) {
            CHECK(data.numbers[i] == i * 100);
        } else {
            CHECK(data.numbers[i] == i);
        }
    }
}

// 25. 空 vector append 和 SpoiExecutor
TEST_CASE("SPOI Shadow: 空 vector append 和 SpoiExecutor") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    container.append(42);
    container.append(84);

    ShadowTestData data;
    data.numbers = {};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 2);
    CHECK(data.numbers[0] == 42);
    CHECK(data.numbers[1] == 84);
}

// 26. container remove 和 append 清空再填充
TEST_CASE("SPOI Shadow: container remove 和 append 清空再填充") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    // 逐个删除所有元素
    container.remove(4);
    container.remove(3);
    container.remove(2);
    container.remove(1);
    container.remove(0);

    // 重新填充
    container.append(100);
    container.append(200);
    container.append(300);

    CHECK(buf.size() == 8);

    ShadowTestData data;
    data.numbers = {1, 2, 3, 4, 5};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 3);
    CHECK(data.numbers[0] == 100);
    CHECK(data.numbers[1] == 200);
    CHECK(data.numbers[2] == 300);
}

// 28. 两次连续 spoi 会话 + SpoiExecutor
TEST_CASE("SPOI Shadow: 两次连续 spoi 会话 + SpoiExecutor") {
    MousePosition serverPos;
    serverPos.x = 0;
    serverPos.y = 0;

    std::stringstream ss1;
    {
        auto s = spoi(serverPos, ss1);
        s.x = 10;
        s.y = 20;
    }

    std::stringstream ss2;
    {
        auto s = spoi(serverPos, ss2);
        s.x = 30;
        s.y = 50;
        s.x = 40;
    }

    MousePosition clientPos;
    clientPos.x = 0;
    clientPos.y = 0;

    SpoiExecutor(ss1) >> clientPos;
    CHECK(clientPos.x == 10);
    CHECK(clientPos.y == 20);

    SpoiExecutor(ss2) >> clientPos;
    CHECK(clientPos.x == 40);
    CHECK(clientPos.y == 50);
}

// 29. SpoiExecutor 空流无操作
TEST_CASE("SPOI Shadow: SpoiExecutor 空流无操作") {
    MousePosition clientPos;
    clientPos.x = 42;
    clientPos.y = 84;

    // 构造一个空指令流
    SpoiStream emptyStream;
    std::stringstream ss;
    O o(ss);
    o << emptyStream;

    SpoiExecutor executor(ss);
    executor >> clientPos;

    CHECK(clientPos.x == 42);
    CHECK(clientPos.y == 84);
}

// 30. 全结构体所有字段往返
TEST_CASE("SPOI Shadow: 全结构体所有字段往返") {
    std::vector<SpoiInstruction> buf;

    // pos 修改
    SpoiInstruction posInst;
    posInst.op = static_cast<u8>(SpoiOp::e_set);
    posInst.path = {static_cast<u32>(ShadowTestData::M::E::e_pos)};
    posInst.operand = serializeVal(makePos(11, 22));
    buf.push_back(std::move(posInst));

    // numbers append
    SpoiInstruction appendInst;
    appendInst.op = static_cast<u8>(SpoiOp::e_append);
    appendInst.path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    appendInst.operand = serializeVal(i32{40});
    buf.push_back(std::move(appendInst));

    // numbers[0] = 99
    SpoiInstruction setNum0;
    setNum0.op = static_cast<u8>(SpoiOp::e_set);
    setNum0.path = {static_cast<u32>(ShadowTestData::M::E::e_numbers), 0};
    setNum0.operand = serializeVal(i32{99});
    buf.push_back(std::move(setNum0));

    // numbers[2] = 333
    SpoiInstruction setNum2;
    setNum2.op = static_cast<u8>(SpoiOp::e_set);
    setNum2.path = {static_cast<u32>(ShadowTestData::M::E::e_numbers), 2};
    setNum2.operand = serializeVal(i32{333});
    buf.push_back(std::move(setNum2));

    // optVal = 777
    SpoiInstruction setOpt;
    setOpt.op = static_cast<u8>(SpoiOp::e_set);
    setOpt.path = {static_cast<u32>(ShadowTestData::M::E::e_optVal)};
    setOpt.operand = serializeVal(i32{777});
    buf.push_back(std::move(setOpt));

    CHECK(buf.size() == 5);

    ShadowTestData data;
    data.pos.x = 1;
    data.pos.y = 2;
    data.numbers = {10, 20, 30};
    data.optVal = std::nullopt;

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.pos.x == 11);
    CHECK(data.pos.y == 22);
    CHECK(data.numbers.size() == 4);
    CHECK(data.numbers[0] == 99);
    CHECK(data.numbers[2] == 333);
    CHECK(data.optVal.has_value());
    CHECK(data.optVal.value() == 777);
}

// 31. container 单元素擦除和重新 append
TEST_CASE("SPOI Shadow: container 单元素擦除和重新 append") {
    std::vector<SpoiInstruction> buf;
    std::vector<u32> path = {static_cast<u32>(ShadowTestData::M::E::e_numbers)};
    SPOIShadowField<std::vector<i32>> container{buf, path};

    container.remove(0);
    container.append(99);

    CHECK(buf.size() == 2);

    ShadowTestData data;
    data.numbers = {42};

    SpoiStream stream;
    stream.instructions = buf;
    applyStream(data, stream);

    CHECK(data.numbers.size() == 1);
    CHECK(data.numbers[0] == 99);
}

// 32. 压力测试 200 次交错修改
TEST_CASE("SPOI Shadow: 压力测试 200 次交错修改") {
    MousePosition pos;
    pos.x = -1;
    pos.y = -1;

    i32 curX = pos.x;
    i32 curY = pos.y;

    std::stringstream ss;
    {
        auto s = spoi(pos, ss);
        for (int i = 0; i < 200; ++i) {
            switch (i % 4) {
                case 0: s.x = (curX = i); break;
                case 1: s.y = (curY = i); break;
                case 2: s.x = (curX += 1); break;
                case 3: s.y = (curY -= 1); break;
            }
        }
    }

    auto streamData = ss.str();
    SpoiExecutor(ss) >> pos;
    CHECK(pos.x == 197);

    std::stringstream verifySS(streamData);
    auto stream = readSpoiStream(verifySS);
    CHECK(stream.instructions.size() == 200);
}

// 33. 嵌套结构体整体赋值路径验证
TEST_CASE("SPOI Shadow: 嵌套结构体整体赋值路径验证") {
    ShadowTestData data;
    data.pos.x = 10;
    data.pos.y = 20;

    std::stringstream ss;
    {
        auto s = spoi(data, ss);
        s.pos = makePos(30, 40);
    }

    auto stream = readSpoiStream(ss);
    CHECK(stream.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(stream.instructions[0].op) == SpoiOp::e_set);
    CHECK(stream.instructions[0].path.size() == 1);
    CHECK(stream.instructions[0].path[0] == static_cast<u32>(ShadowTestData::M::E::e_pos));
}

} // TEST_SUITE("SPOI Shadow Mode")

// ============================================================
// 第二部分：SPOI Executor Operations
// 手动构造 SpoiInstruction 并验证 SpoiExecutor 能正确应用
// ============================================================
TEST_SUITE("SPOI Executor Operations") {

// 34. SpoiExecutor Insert on vector
TEST_CASE("SPOI Executor: Insert on vector") {
    VecW w;
    w.data = {10, 20, 30};

    auto operand = serializeVal(i32{99});
    applySingleSpoi(w, SpoiOp::e_insert, {0, 1}, operand);

    CHECK(w.data.size() == 4);
    CHECK(w.data[0] == 10);
    CHECK(w.data[1] == 99);
    CHECK(w.data[2] == 20);
    CHECK(w.data[3] == 30);
}

// 35. SpoiExecutor Insert at beginning
TEST_CASE("SPOI Executor: Insert at beginning of vector") {
    VecW w;
    w.data = {10, 20, 30};

    auto operand = serializeVal(i32{5});
    applySingleSpoi(w, SpoiOp::e_insert, {0, 0}, operand);

    CHECK(w.data.size() == 4);
    CHECK(w.data[0] == 5);
    CHECK(w.data[1] == 10);
}

// 36. SpoiExecutor Replace on vector
TEST_CASE("SPOI Executor: Replace on vector") {
    VecW w;
    w.data = {10, 20, 30};

    auto operand = serializeVal(i32{99});
    applySingleSpoi(w, SpoiOp::e_replace, {0, 1}, operand);

    CHECK(w.data.size() == 3);
    CHECK(w.data[0] == 10);
    CHECK(w.data[1] == 99);
    CHECK(w.data[2] == 30);
}

// 37. SpoiExecutor Add on arithmetic type
TEST_CASE("SPOI Executor: Add on arithmetic type") {
    MousePosition pos;
    pos.x = 100;
    pos.y = 200;

    auto operand = serializeVal(i32{50});
    applySingleSpoi(pos, SpoiOp::e_add, {0}, operand);

    CHECK(pos.x == 150);
    CHECK(pos.y == 200);
}

// 38. SpoiExecutor Add negative delta
TEST_CASE("SPOI Executor: Add negative delta") {
    MousePosition pos;
    pos.x = 100;
    pos.y = 200;

    auto operand = serializeVal(i32{-30});
    applySingleSpoi(pos, SpoiOp::e_add, {0}, operand);

    CHECK(pos.x == 70);
}

// 39. SpoiExecutor Add on std::string
TEST_CASE("SPOI Executor: Add on std::string") {
    Test obj;
    obj.name = "hello";

    auto operand = serializeVal(std::string(" world"));
    applySingleSpoi(obj, SpoiOp::e_add, {0}, operand);

    CHECK(obj.name == "hello world");
}

// 40. SpoiExecutor Append on deque
TEST_CASE("SPOI Executor: Append on deque") {
    DeqW w;
    w.data = {10, 20};

    auto operand = serializeVal(i32{30});
    applySingleSpoi(w, SpoiOp::e_append, {0}, operand);

    CHECK(w.data.size() == 3);
    CHECK(w.data[2] == 30);
    CHECK(w.data[0] == 10);
}

// 41. SpoiExecutor Append on list
TEST_CASE("SPOI Executor: Append on list") {
    LstW w;
    w.data = {10, 20};

    auto operand = serializeVal(i32{30});
    applySingleSpoi(w, SpoiOp::e_append, {0}, operand);

    CHECK(w.data.size() == 3);
    auto it = w.data.begin();
    std::advance(it, 2);
    CHECK(*it == 30);
}

// 42. SpoiExecutor Append on forward_list（append 添加到末尾）
TEST_CASE("SPOI Executor: Append on forward_list") {
    FlstW w;
    w.data = {20, 30};

    auto operand = serializeVal(i32{10});
    applySingleSpoi(w, SpoiOp::e_append, {0}, operand);

    auto it = w.data.begin();
    CHECK(*it == 20);
    ++it;
    CHECK(*it == 30);
    ++it;
    CHECK(*it == 10);
}

// 43. SpoiExecutor Append on set
TEST_CASE("SPOI Executor: Append on set") {
    SetW w;
    w.data = {10, 20, 30};

    auto operand = serializeVal(i32{25});
    applySingleSpoi(w, SpoiOp::e_append, {0}, operand);

    CHECK(w.data.size() == 4);
    CHECK(w.data.count(25) == 1);
}

// 44. SpoiExecutor Append on unordered_set
TEST_CASE("SPOI Executor: Append on unordered_set") {
    USetW w;
    w.data = {10, 20, 30};

    auto operand = serializeVal(i32{25});
    applySingleSpoi(w, SpoiOp::e_append, {0}, operand);

    CHECK(w.data.size() == 4);
    CHECK(w.data.count(25) == 1);
}

// 48. SpoiExecutor Remove on deque by index
TEST_CASE("SPOI Executor: Remove on deque by index") {
    DeqW w;
    w.data = {10, 20, 30, 40};

    applySingleSpoi(w, SpoiOp::e_remove, {0, 2}, {});

    CHECK(w.data.size() == 3);
    CHECK(w.data[0] == 10);
    CHECK(w.data[1] == 20);
    CHECK(w.data[2] == 40);
}

// 49. SpoiExecutor Remove on deque pop_back
TEST_CASE("SPOI Executor: Remove on deque pop_back") {
    DeqW w;
    w.data = {10, 20, 30};

    // SpoiExecutor: path 最后一个元素是索引，pop_back 用 remove(0) 模拟
    applySingleSpoi(w, SpoiOp::e_remove, {0, 2}, {});

    CHECK(w.data.size() == 2);
    CHECK(w.data[0] == 10);
    CHECK(w.data[1] == 20);
}

// 50. SpoiExecutor Remove on list by index
TEST_CASE("SPOI Executor: Remove on list by index") {
    LstW w;
    w.data = {10, 20, 30, 40};

    applySingleSpoi(w, SpoiOp::e_remove, {0, 1}, {});

    CHECK(w.data.size() == 3);
    auto it = w.data.begin();
    CHECK(*it == 10);
    ++it;
    CHECK(*it == 30);
    ++it;
    CHECK(*it == 40);
}

// 51. SpoiExecutor Remove on forward_list by index
TEST_CASE("SPOI Executor: Remove on forward_list by index") {
    FlstW w;
    w.data = {10, 20, 30, 40};

    applySingleSpoi(w, SpoiOp::e_remove, {0, 1}, {});

    auto it = w.data.begin();
    CHECK(*it == 10);
    ++it;
    CHECK(*it == 30);
    ++it;
    CHECK(*it == 40);
}

// 52. SpoiExecutor Remove on forward_list pop_front
TEST_CASE("SPOI Executor: Remove on forward_list pop_front") {
    FlstW w;
    w.data = {10, 20, 30};

    applySingleSpoi(w, SpoiOp::e_remove, {0, 0}, {});

    auto it = w.data.begin();
    CHECK(*it == 20);
    ++it;
    CHECK(*it == 30);
}

// 53. SpoiExecutor Remove on set by value
TEST_CASE("SPOI Executor: Remove on set by value") {
    SetW w;
    w.data = {10, 20, 30, 40};

    // SpoiExecutor Remove on set: 按索引（set 已排序，索引 1 对应值 20）
    applySingleSpoi(w, SpoiOp::e_remove, {0, 1}, {});

    CHECK(w.data.size() == 3);
    CHECK(w.data.count(20) == 0);
    CHECK(w.data.count(10) == 1);
}

// 54. SpoiExecutor Remove on unordered_set by value
TEST_CASE("SPOI Executor: Remove on unordered_set by value") {
    USetW w;
    w.data = {10, 20, 30, 40};

    // unordered_set 按索引删除
    applySingleSpoi(w, SpoiOp::e_remove, {0, 0}, {});

    CHECK(w.data.size() == 3);
}

// 55. SpoiExecutor Remove on map by key
TEST_CASE("SPOI Executor: Remove on map by key") {
    MapW w;
    w.data = {{1, "one"}, {2, "two"}, {3, "three"}};

    // map 按索引删除（索引 1 = 第二个 key = 2）
    applySingleSpoi(w, SpoiOp::e_remove, {0, 1}, {});

    CHECK(w.data.size() == 2);
    CHECK(w.data.find(2) == w.data.end());
}

// 56. SpoiExecutor Remove on unordered_map by key
TEST_CASE("SPOI Executor: Remove on unordered_map by key") {
    UMapW w;
    w.data = {{1, "one"}, {2, "two"}, {3, "three"}};

    applySingleSpoi(w, SpoiOp::e_remove, {0, 0}, {});

    CHECK(w.data.size() == 2);
}

// 57. SpoiExecutor Reset on optional
TEST_CASE("SPOI Executor: Reset on optional") {
    OptW w;
    w.data = 42;

    applySingleSpoi(w, SpoiOp::e_reset, {0}, {});

    CHECK(!w.data.has_value());
}

// 58. SpoiExecutor Reset on shared_ptr
TEST_CASE("SPOI Executor: Reset on shared_ptr") {
    SPtrW w;
    w.data = std::make_shared<i32>(42);

    applySingleSpoi(w, SpoiOp::e_reset, {0}, {});

    CHECK(w.data == nullptr);
}

// 59. SpoiExecutor Reset on unique_ptr
TEST_CASE("SPOI Executor: Reset on unique_ptr") {
    UPtrW w;
    w.data = std::make_unique<i32>(42);

    applySingleSpoi(w, SpoiOp::e_reset, {0}, {});

    CHECK(w.data == nullptr);
}

// 60. SpoiExecutor SetNull on shared_ptr
TEST_CASE("SPOI Executor: SetNull on shared_ptr") {
    SPtrW w;
    w.data = std::make_shared<i32>(42);

    applySingleSpoi(w, SpoiOp::e_setnull, {0}, {});

    CHECK(w.data == nullptr);
}

} // TEST_SUITE("SPOI Executor Operations")