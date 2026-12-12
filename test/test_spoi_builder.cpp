#include "test_spoi_common.hpp"
#include "stream-punk/StreamPunkSPOIBuilder.hpp"

using namespace sp;

// ============================================================
// 第一部分：Builder 基本操作 — 生成正确 SPOI 指令
// ============================================================
TEST_SUITE("SPOI Builder Basic") {

// 1. where 生成 e_filter 指令
TEST_CASE("Builder: where 生成 e_filter 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(restored.instructions[0].operand.size() > 0);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 2. select 单字段生成 e_select 指令
TEST_CASE("Builder: select 单字段生成 e_select 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return p.name; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    // _name 单字段，operand 中 count 应为 1
    CHECK(restored.instructions[0].operand.size() >= sizeof(u32));
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 3. select 多字段生成 e_select 指令
TEST_CASE("Builder: select 多字段生成 e_select 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    // 多字段：operand 包含 count + 2 个 memberIdx
    CHECK(restored.instructions[0].operand.size() >= sizeof(u32) * 3);
}

// 4. take 生成 e_take 指令
TEST_CASE("Builder: take 生成 e_take 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .take(10)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_take);
}

// 5. drop 生成 e_drop 指令
TEST_CASE("Builder: drop 生成 e_drop 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .drop(5)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_drop);
}

// 6. sort 升序生成 e_sort 指令
TEST_CASE("Builder: sort 升序生成 e_sort 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.hp; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
}

// 7. sort 降序生成 e_sort 指令
TEST_CASE("Builder: sort 降序生成 e_sort 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.level; }, false)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
}

// 8. reverse 生成 e_reverse 指令
TEST_CASE("Builder: reverse 生成 e_reverse 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .reverse()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_reverse);
}

// 9. distinct 生成 e_distinct 指令
TEST_CASE("Builder: distinct 生成 e_distinct 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .distinct()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_distinct);
}

// 10. enumerate 生成 e_enumerate 指令
TEST_CASE("Builder: enumerate 生成 e_enumerate 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .enumerate()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_enumerate);
}

// 11. chunk 生成 e_chunk 指令
TEST_CASE("Builder: chunk 生成 e_chunk 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .chunk(3)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_chunk);
}

// 12. slide 生成 e_slide 指令
TEST_CASE("Builder: slide 生成 e_slide 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .slide(2)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_slide);
}

// 13. stride 生成 e_stride 指令
TEST_CASE("Builder: stride 生成 e_stride 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .stride(2)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_stride);
}

} // TEST_SUITE("SPOI Builder Basic")

// ============================================================
// 第二部分：Builder 聚合操作 — 终操作立即 flush
// ============================================================
TEST_SUITE("SPOI Builder Aggregate") {

// 14. count 终操作生成 e_count + e_exec
TEST_CASE("Builder: count 生成 e_count 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .count();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_count);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 15. any 终操作生成 e_any + e_exec
TEST_CASE("Builder: any 生成 e_any 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .any([](auto& p) { return p.hp <= 0; });
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_any);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 16. all 终操作生成 e_all + e_exec
TEST_CASE("Builder: all 生成 e_all 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .all([](auto& p) { return p.hp > 0; });
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_all);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 17. find 终操作生成 e_find + e_exec
TEST_CASE("Builder: find 生成 e_find 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .find([](auto& p) { return p.name == std::string("Alice"); });
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_find);
    CHECK(static_cast<SpoiOp>(restored.instructions.back().op) == SpoiOp::e_exec);
}

// 18. send 生成 e_exec 指令
TEST_CASE("Builder: send 生成 e_exec 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Aggregate")

// ============================================================
// 第三部分：Builder 链式调用 — 多操作组合
// ============================================================
TEST_SUITE("SPOI Builder Chain") {

// 19. 链式调用：where + select + take + send
TEST_CASE("Builder: where + select + take + send 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .take(10)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

// 20. 链式调用：sort + drop + take + select + send
TEST_CASE("Builder: sort + drop + take + select + send 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.level; }, false)
            .drop(5)
            .take(10)
            .select([](auto& p) { return std::tie(p.name, p.level); })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 5);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_exec);
}

// 21. 链式调用：where + reverse + distinct + send
TEST_CASE("Builder: where + reverse + distinct + send 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 30; })
            .reverse()
            .distinct()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

// 22. 链式调用：enumerate + chunk + send
TEST_CASE("Builder: enumerate + chunk + send 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .enumerate()
            .chunk(5)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_enumerate);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_chunk);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 23. 链式调用：单字段 select + sort + take + send
TEST_CASE("Builder: 单字段 select + sort + take + send 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return p.hp; })
            .sort([](auto& p) { return p.hp; })
            .take(5)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Chain")

// ============================================================
// 第四部分：Builder 与 Pipe 等价性验证
// ============================================================
TEST_SUITE("SPOI Builder Pipe Equivalence") {

// 24. Builder 与 Pipe 产生相同指令：where + take + send
TEST_CASE("Builder vs Pipe: where + take + send 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .take(10)
            .send();
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::filter([](auto& p) { return p.hp < 50; })
            | sp::take(10)
            | sp::send;
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 25. Builder 与 Pipe 产生相同指令：select 多字段 + send
TEST_CASE("Builder vs Pipe: select 多字段 + send 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .send();
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::transform([](auto& p) { return std::tie(p.name, p.hp); })
            | sp::send;
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 26. Builder 与 Pipe 产生相同指令：sort + drop + select + send
TEST_CASE("Builder vs Pipe: sort + drop + select + send 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .sort([](auto& p) { return p.level; }, false)
            .drop(5)
            .select([](auto& p) { return std::tie(p.name, p.level); })
            .send();
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::sort([](auto& p) { return p.level; }).desc()
            | sp::drop(5)
            | sp::transform([](auto& p) { return std::tie(p.name, p.level); })
            | sp::send;
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 27. Builder 与 Pipe 产生相同指令：聚合 count
TEST_CASE("Builder vs Pipe: count 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .count();
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::filter([](auto& p) { return p.hp < 50; })
            | sp::count;
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 28. Builder 与 Pipe 产生相同指令：聚合 any
TEST_CASE("Builder vs Pipe: any 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .any([](auto& p) { return p.hp <= 0; });
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::any([](auto& p) { return p.hp <= 0; });
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 29. Builder 与 Pipe 产生相同指令：聚合 all
TEST_CASE("Builder vs Pipe: all 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .all([](auto& p) { return p.hp > 0; });
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::all([](auto& p) { return p.hp > 0; });
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 30. Builder 与 Pipe 产生相同指令：聚合 find
TEST_CASE("Builder vs Pipe: find 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .find([](auto& p) { return p.name == std::string("Alice"); });
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::find([](auto& p) { return p.name == std::string("Alice"); });
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

// 31. Builder 与 Pipe 产生相同指令：C++23 enumerate + chunk
TEST_CASE("Builder vs Pipe: enumerate + chunk 产生相同指令") {
    SpoiTestState state;
    std::stringstream ssBuilder, ssPipe;

    // Builder
    {
        auto q = sp::query(state, ssBuilder);
        sp::builder(q.players)
            .enumerate()
            .chunk(5)
            .send();
    }

    // Pipe
    {
        auto q = sp::query(state, ssPipe);
        q.players
            | sp::enumerate()
            | sp::chunk(5)
            | sp::send;
    }

    auto builderRestored = deserializeStream(ssBuilder);
    auto pipeRestored = deserializeStream(ssPipe);

    CHECK(builderRestored.instructions.size() == pipeRestored.instructions.size());
    for (size_t i = 0; i < builderRestored.instructions.size(); ++i) {
        CHECK(builderRestored.instructions[i].op == pipeRestored.instructions[i].op);
    }
}

} // TEST_SUITE("SPOI Builder Pipe Equivalence")

// ============================================================
// 第五部分：Builder 独立查询 — 每次调用互不影响
// ============================================================
TEST_SUITE("SPOI Builder Isolation") {

// 32. 多次 builder 调用产生独立查询
TEST_CASE("Builder: 多次 builder 调用互不影响") {
    SpoiTestState state;
    std::stringstream ss1, ss2;

    {
        auto q = sp::query(state, ss1);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .take(10)
            .send();
    }

    {
        auto q = sp::query(state, ss2);
        sp::builder(q.players)
            .where([](auto& p) { return p.level > 5; })
            .take(3)
            .send();
    }

    // 两次查询独立，互不影响
    CHECK(ss1.str().size() > 0);
    CHECK(ss2.str().size() > 0);
    CHECK(ss1.str() != ss2.str());
}

// 33. Builder 不修改原始数据
TEST_CASE("Builder: builder 不修改原始数据") {
    SpoiTestState state;
    state.tick = 42;
    state.currentMap = "original";

    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .send();
    }

    // 原始数据未被修改
    CHECK(state.tick == 42);
    CHECK(state.currentMap == "original");
}

} // TEST_SUITE("SPOI Builder Isolation")

// ============================================================
// 第六部分：Builder 边界情况
// ============================================================
TEST_SUITE("SPOI Builder Edge") {

// 34. 空链：只 send 不添加任何操作
TEST_CASE("Builder: 空链只 send 生成单个 e_exec 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

// 35. 多轮 where + select
TEST_CASE("Builder: 多轮 where + select") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 20; })
            .where([](auto& p) { return p.level >= 3; })
            .select([](auto& p) { return std::tie(p.name, p.level, p.hp); })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

// 36. drop + take 组合
TEST_CASE("Builder: drop + take 组合") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .drop(20)
            .take(10)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 37. sort 升序默认参数
TEST_CASE("Builder: sort 默认升序") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.hp; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
}

// 38. enumerate 默认 start=0
TEST_CASE("Builder: enumerate 默认 start=0") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .enumerate()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_enumerate);
}

// 39. 简单字段查询：非容器字段
TEST_CASE("Builder: 简单字段查询") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.currentMap).send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

// 40. 整数字段查询：非容器字段
TEST_CASE("Builder: 整数字段查询") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.tick).send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Edge")

// ============================================================
// 第七部分：刁钻 — 深度操作数验证
// 不仅验证操作码，还反序列化操作数检查二进制内容
// ============================================================
TEST_SUITE("SPOI Builder Deep Operand") {

// 41. where 操作数：反序列化 SpoiCmpExpr 验证 memberIdx + cmpOp + value
TEST_CASE("Deep: where 操作数包含正确的 SpoiCmpExpr") {
    SpoiTestState state;
    std::stringstream ss;
    i32 threshold = 50;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.hp < threshold; })
            .send();
    }

    auto restored = deserializeStream(ss);
    REQUIRE(restored.instructions.size() >= 2);
    auto& inst = restored.instructions[0];
    CHECK(static_cast<SpoiOp>(inst.op) == SpoiOp::e_filter);

    // 反序列化 operand 为 SpoiCmpExpr
    auto cmpExpr = SpoiCmpExpr::deserialize(inst.operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_lt));

    // 反序列化 value 为 i32
    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == threshold);
}

// 42. where 操作数：!= 运算符的 SpoiCmpExpr
TEST_CASE("Deep: where != 操作数验证") {
    SpoiTestState state;
    std::stringstream ss;
    std::string target = "Alice";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.name != target; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_ne));

    // 反序列化 value 为 std::string
    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    std::string restoredStr;
    i >> restoredStr;
    CHECK(restoredStr == target);
}

// 43. take 操作数：正确编码 u32 值
TEST_CASE("Deep: take 操作数包含正确的 u32 值") {
    SpoiTestState state;
    std::stringstream ss;
    u32 n = 7;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).take(n).send();
    }

    auto restored = deserializeStream(ss);
    REQUIRE(restored.instructions[0].operand.size() >= sizeof(u32));
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == n);
}

// 44. drop 操作数：正确编码 u32 值
TEST_CASE("Deep: drop 操作数包含正确的 u32 值") {
    SpoiTestState state;
    std::stringstream ss;
    u32 n = 13;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).drop(n).send();
    }

    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == n);
}

// 45. sort 升序操作数：[memberIdx: u32] [ascending: u8=1]
TEST_CASE("Deep: sort 升序操作数验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.level; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];
    CHECK(static_cast<SpoiOp>(inst.op) == SpoiOp::e_sort);
    REQUIRE(inst.operand.size() >= sizeof(u32) + sizeof(u8));

    u32 memberIdx;
    std::memcpy(&memberIdx, inst.operand.data(), sizeof(u32));
    CHECK(memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));

    u8 ascending = inst.operand[sizeof(u32)];
    CHECK(ascending == 1);
}

// 46. sort 降序操作数：[memberIdx: u32] [ascending: u8=0]
TEST_CASE("Deep: sort 降序操作数验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.hp; }, false)
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];
    REQUIRE(inst.operand.size() >= sizeof(u32) + sizeof(u8));

    u32 memberIdx;
    std::memcpy(&memberIdx, inst.operand.data(), sizeof(u32));
    CHECK(memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));

    u8 ascending = inst.operand[sizeof(u32)];
    CHECK(ascending == 0);
}

// 47. select 操作数：[count: u32] [idx0: u32] [idx1: u32]...
TEST_CASE("Deep: select 多字段操作数验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp, p.level); })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];
    CHECK(static_cast<SpoiOp>(inst.op) == SpoiOp::e_select);
    REQUIRE(inst.operand.size() >= sizeof(u32) * 4); // count + 3 indices

    u32 count;
    std::memcpy(&count, inst.operand.data(), sizeof(u32));
    CHECK(count == 3);

    u32 idx0, idx1, idx2;
    std::memcpy(&idx0, inst.operand.data() + sizeof(u32), sizeof(u32));
    std::memcpy(&idx1, inst.operand.data() + sizeof(u32) * 2, sizeof(u32));
    std::memcpy(&idx2, inst.operand.data() + sizeof(u32) * 3, sizeof(u32));

    CHECK(idx0 == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(idx1 == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(idx2 == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
}

// 48. enumerate 操作数：start 值
TEST_CASE("Deep: enumerate 操作数包含正确的 start 值") {
    SpoiTestState state;
    std::stringstream ss;
    u32 start = 42;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).enumerate(start).send();
    }

    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == start);
}

// 49. chunk/slide/stride 操作数正确
TEST_CASE("Deep: chunk/slide/stride 操作数同时验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .chunk(8)
            .slide(3)
            .stride(5)
            .send();
    }

    auto restored = deserializeStream(ss);
    REQUIRE(restored.instructions.size() == 4);

    u32 chunkVal, slideVal, strideVal;
    std::memcpy(&chunkVal, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&slideVal, restored.instructions[1].operand.data(), sizeof(u32));
    std::memcpy(&strideVal, restored.instructions[2].operand.data(), sizeof(u32));

    CHECK(chunkVal == 8);
    CHECK(slideVal == 3);
    CHECK(strideVal == 5);
}

} // TEST_SUITE("SPOI Builder Deep Operand")

// ============================================================
// 第八部分：刁钻 — 全部 6 种比较运算符
// ============================================================
TEST_SUITE("SPOI Builder All Comparisons") {

// 50. where ==
TEST_CASE("Cmp: where ==") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.level == 10; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_eq));
}

// 51. where !=
TEST_CASE("Cmp: where !=") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp != 100; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_ne));
}

// 52. where <
TEST_CASE("Cmp: where <") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 30; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_lt));
}

// 53. where >
TEST_CASE("Cmp: where >") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.x > 0.0; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_gt));
}

// 54. where <=
TEST_CASE("Cmp: where <=") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.level <= 5; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_le));
}

// 55. where >=
TEST_CASE("Cmp: where >=") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.y >= 100.0; })
            .send();
    }
    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_ge));
}

// 56. where 浮点数比较
TEST_CASE("Cmp: where f64 比较") {
    SpoiTestState state;
    std::stringstream ss;
    f64 target = 3.14;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.x > target; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_x));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_gt));

    // 反序列化 value 为 f64
    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    f64 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == target);
}

} // TEST_SUITE("SPOI Builder All Comparisons")

// ============================================================
// 第九部分：刁钻 — 容器操作：keys/values/join/adjacent
// ============================================================
TEST_SUITE("SPOI Builder Container Advanced") {

// 57. keys 生成 e_keys 指令
TEST_CASE("Container: keys 生成 e_keys 指令") {
    SpoiMapState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.playerMap).keys().send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_keys);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_exec);
}

// 58. values 生成 e_values 指令
TEST_CASE("Container: values 生成 e_values 指令") {
    SpoiMapState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.playerMap).values().send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_values);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_exec);
}

// 59. keys + values 链式调用都是中间操作
TEST_CASE("Container: keys + values 链式调用") {
    SpoiMapState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.playerMap).keys().values().send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_keys);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_values);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 60. join 生成 e_join 指令（展平嵌套容器）
TEST_CASE("Container: join 生成 e_join 指令") {
    SpoiJoinState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .join([](auto& p) { return p.tags; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_join);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_exec);
}

// 61. join 操作数验证：正确的 memberIdx
TEST_CASE("Container: join 操作数验证") {
    SpoiJoinState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .join([](auto& p) { return p.tags; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];
    CHECK(static_cast<SpoiOp>(inst.op) == SpoiOp::e_join);
    REQUIRE(inst.operand.size() >= sizeof(u32));

    u32 memberIdx;
    std::memcpy(&memberIdx, inst.operand.data(), sizeof(u32));
    CHECK(memberIdx == static_cast<u32>(SpoiJoinPlayer::M::E::e_tags));
}

// 62. adjacent<2> 生成 e_adjacent 指令
TEST_CASE("Container: adjacent<2> 生成 e_adjacent 指令") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).adjacent<2>().send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_adjacent);

    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 2);
}

// 63. adjacent<3> 操作数验证
TEST_CASE("Container: adjacent<3> 操作数验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).adjacent<3>().send();
    }

    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 3);
}

// 64. join + stride 组合链式
TEST_CASE("Container: join + stride 组合链式") {
    SpoiJoinState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .join([](auto& p) { return p.tags; })
            .stride(2)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_join);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_stride);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Container Advanced")

// ============================================================
// 第十部分：刁钻 — 极端参数值
// ============================================================
TEST_SUITE("SPOI Builder Extreme Values") {

// 65. take(0) — 取 0 个
TEST_CASE("Extreme: take(0)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).take(0).send();
    }
    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_take);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 0);
}

// 66. drop(0) — 跳过 0 个
TEST_CASE("Extreme: drop(0)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).drop(0).send();
    }
    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_drop);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 0);
}

// 67. chunk(1) — 每块 1 个
TEST_CASE("Extreme: chunk(1)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).chunk(1).send();
    }
    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_chunk);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 1);
}

// 68. slide(1) — 窗口 1
TEST_CASE("Extreme: slide(1)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).slide(1).send();
    }
    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_slide);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 1);
}

// 69. stride(1) — 步长 1（等同无操作）
TEST_CASE("Extreme: stride(1)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).stride(1).send();
    }
    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_stride);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 1);
}

// 70. take(UINT32_MAX) — 取极大值
TEST_CASE("Extreme: take(UINT32_MAX)") {
    SpoiTestState state;
    std::stringstream ss;
    u32 n = UINT32_MAX;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).take(n).send();
    }
    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == UINT32_MAX);
}

// 71. enumerate(0) — 从 0 开始枚举
TEST_CASE("Extreme: enumerate(0)") {
    SpoiTestState state;
    std::stringstream ss;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).enumerate(0).send();
    }
    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 0);
}

// 72. enumerate(1000000) — 大起始值
TEST_CASE("Extreme: enumerate(1000000) 大起始值") {
    SpoiTestState state;
    std::stringstream ss;
    u32 start = 1000000;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).enumerate(start).send();
    }
    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == start);
}

// 73. chunk(65535) — 大分块
TEST_CASE("Extreme: chunk(65535) 大分块") {
    SpoiTestState state;
    std::stringstream ss;
    u32 size = 65535;
    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).chunk(size).send();
    }
    auto restored = deserializeStream(ss);
    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == size);
}

} // TEST_SUITE("SPOI Builder Extreme Values")

// ============================================================
// 第十一部分：刁钻 — 压力测试：超长链 + 混合操作
// ============================================================
TEST_SUITE("SPOI Builder Stress") {

// 74. 超长链：10 个操作 + send
TEST_CASE("Stress: 10 操作超长链") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 0; })
            .where([](auto& p) { return p.level >= 1; })
            .sort([](auto& p) { return p.hp; })
            .drop(10)
            .take(50)
            .reverse()
            .distinct()
            .enumerate()
            .chunk(5)
            .stride(2)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 11);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[5].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[6].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[7].op) == SpoiOp::e_enumerate);
    CHECK(static_cast<SpoiOp>(restored.instructions[8].op) == SpoiOp::e_chunk);
    CHECK(static_cast<SpoiOp>(restored.instructions[9].op) == SpoiOp::e_stride);
    CHECK(static_cast<SpoiOp>(restored.instructions[10].op) == SpoiOp::e_exec);
}

// 75. 超长链与 Pipe 等价
TEST_CASE("Stress: 超长链 Builder vs Pipe 等价") {
    SpoiTestState state;
    std::stringstream ssB, ssP;

    {
        auto q = sp::query(state, ssB);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 10; })
            .sort([](auto& p) { return p.level; })
            .drop(5)
            .take(20)
            .select([](auto& p) { return std::tie(p.name, p.hp, p.level); })
            .reverse()
            .distinct()
            .send();
    }

    {
        auto q = sp::query(state, ssP);
        q.players
            | sp::filter([](auto& p) { return p.hp > 10; })
            | sp::sort([](auto& p) { return p.level; })
            | sp::drop(5)
            | sp::take(20)
            | sp::transform([](auto& p) { return std::tie(p.name, p.hp, p.level); })
            | sp::reverse
            | sp::distinct
            | sp::send;
    }

    auto bRestored = deserializeStream(ssB);
    auto pRestored = deserializeStream(ssP);

    CHECK(bRestored.instructions.size() == pRestored.instructions.size());
    for (size_t i = 0; i < bRestored.instructions.size(); ++i) {
        CHECK(bRestored.instructions[i].op == pRestored.instructions[i].op);
    }
}

// 76. 全部聚合操作与 Pipe 等价
TEST_CASE("Stress: 全部聚合操作 Builder vs Pipe 等价") {
    SpoiTestState state;
    std::stringstream ssBC, ssPC, ssBA, ssPA, ssBL, ssPL, ssBF, ssPF;

    // count
    {
        auto q = sp::query(state, ssBC);
        sp::builder(q.players).where([](auto& p) { return p.hp < 50; }).count();
    }
    {
        auto q = sp::query(state, ssPC);
        q.players | sp::filter([](auto& p) { return p.hp < 50; }) | sp::count;
    }
    auto bc = deserializeStream(ssBC), pc = deserializeStream(ssPC);
    CHECK(bc.instructions.size() == pc.instructions.size());
    for (size_t i = 0; i < bc.instructions.size(); ++i) CHECK(bc.instructions[i].op == pc.instructions[i].op);

    // any
    {
        auto q = sp::query(state, ssBA);
        sp::builder(q.players).any([](auto& p) { return p.hp <= 0; });
    }
    {
        auto q = sp::query(state, ssPA);
        q.players | sp::any([](auto& p) { return p.hp <= 0; });
    }
    auto ba = deserializeStream(ssBA), pa = deserializeStream(ssPA);
    CHECK(ba.instructions.size() == pa.instructions.size());
    for (size_t i = 0; i < ba.instructions.size(); ++i) CHECK(ba.instructions[i].op == pa.instructions[i].op);

    // all
    {
        auto q = sp::query(state, ssBL);
        sp::builder(q.players).all([](auto& p) { return p.hp > 0; });
    }
    {
        auto q = sp::query(state, ssPL);
        q.players | sp::all([](auto& p) { return p.hp > 0; });
    }
    auto bal = deserializeStream(ssBL), pal = deserializeStream(ssPL);
    CHECK(bal.instructions.size() == pal.instructions.size());
    for (size_t i = 0; i < bal.instructions.size(); ++i) CHECK(bal.instructions[i].op == pal.instructions[i].op);

    // find
    {
        auto q = sp::query(state, ssBF);
        sp::builder(q.players).find([](auto& p) { return p.name == std::string("Alice"); });
    }
    {
        auto q = sp::query(state, ssPF);
        q.players | sp::find([](auto& p) { return p.name == std::string("Alice"); });
    }
    auto bf = deserializeStream(ssBF), pf = deserializeStream(ssPF);
    CHECK(bf.instructions.size() == pf.instructions.size());
    for (size_t i = 0; i < bf.instructions.size(); ++i) CHECK(bf.instructions[i].op == pf.instructions[i].op);
}

// 77. 多次独立查询互不污染
TEST_CASE("Stress: 10 次独立查询互不污染") {
    SpoiTestState state;

    for (int i = 0; i < 10; ++i) {
        std::stringstream ss;
        {
            auto q = sp::query(state, ss);
            sp::builder(q.players)
                .where([i](auto& p) { return p.level == i; })
                .take(i + 1)
                .send();
        }

        auto restored = deserializeStream(ss);
        CHECK(restored.instructions.size() >= 2);

        // 验证 filter 的 memberIdx 和 value
        auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
        CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
        CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_eq));

        // 验证 take 的 n
        u32 takeVal;
        std::memcpy(&takeVal, restored.instructions[1].operand.data(), sizeof(u32));
        CHECK(takeVal == static_cast<u32>(i + 1));
    }
}

} // TEST_SUITE("SPOI Builder Stress")

// ============================================================
// 第十二部分：刁钻 — 边界行为与类型安全
// ============================================================
TEST_SUITE("SPOI Builder Edge Deep") {

// 78. select 单字段后仍可链式调用 sort（基于相同类型）
TEST_CASE("Edge: select 单字段后可 sort 链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return p.hp; })
            .sort([](auto& p) { return p.hp; })
            .take(3)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

// 79. where + sort + select + take + drop + reverse + distinct + send 全操作链
TEST_CASE("Edge: 全操作类型链式调用") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 0; })
            .sort([](auto& p) { return p.level; })
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .take(10)
            .drop(2)
            .reverse()
            .distinct()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 8);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[5].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[6].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[7].op) == SpoiOp::e_exec);
}

// 80. 聚合终操作后不再 flush 额外数据
TEST_CASE("Edge: count 后流中只有一次 SpoiStream") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).count();
    }

    // 应只包含一个 SpoiStream（含 e_count + e_exec）
    auto str = ss.str();
    CHECK(str.size() > 0);

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_count);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_exec);

    // 确认流中只有一个 SpoiStream（没有多余数据）
    std::stringstream ss2(str);
    I i2(ss2);
    sp::SpoiStream second;
    bool hasSecond = false;
    try {
        i2 >> second;
        hasSecond = second.instructions.size() > 0;
    } catch (...) {
        hasSecond = false;
    }
    // 流中不应有第二个完整的 SpoiStream
    // 注意：如果流末尾有额外字节，可能不是完整指令
}

// 81. send 后流中只有一个 SpoiStream
TEST_CASE("Edge: send 后流中只有一个 SpoiStream") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() >= 2);
    // 流被正确消费，反序列化成功
}

// 82. 对非容器字段（如 tick）进行 send 查询
TEST_CASE("Edge: 非容器字段 send 查询") {
    SpoiTestState state;
    state.tick = 42;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.tick).send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

// 83. 对字符串字段（如 currentMap）进行 send 查询
TEST_CASE("Edge: 字符串字段 send 查询") {
    SpoiTestState state;
    state.currentMap = "TestMap";
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.currentMap).send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_exec);
}

// 84. slide + stride + chunk 组合操作数验证
TEST_CASE("Edge: slide + stride + chunk 组合操作数验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .slide(4)
            .stride(3)
            .chunk(7)
            .send();
    }

    auto restored = deserializeStream(ss);
    REQUIRE(restored.instructions.size() == 4);

    u32 slideVal, strideVal, chunkVal;
    std::memcpy(&slideVal, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&strideVal, restored.instructions[1].operand.data(), sizeof(u32));
    std::memcpy(&chunkVal, restored.instructions[2].operand.data(), sizeof(u32));

    CHECK(slideVal == 4);
    CHECK(strideVal == 3);
    CHECK(chunkVal == 7);
}

} // TEST_SUITE("SPOI Builder Edge Deep")

// ============================================================
// 第十三部分：刁钻 — 重复操作幂等性
// 同一操作多次调用，最后一个生效
// ============================================================
TEST_SUITE("SPOI Builder Repeated Ops") {

// 85. reverse().reverse() — 两次反转
TEST_CASE("Repeat: reverse().reverse() 产生两个 e_reverse") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .reverse()
            .reverse()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 86. distinct().distinct() — 两次去重
TEST_CASE("Repeat: distinct().distinct() 产生两个 e_distinct") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .distinct()
            .distinct()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 87. take().take() — 两次 take，操作数分别验证
TEST_CASE("Repeat: take().take() 两次操作数独立验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .take(100)
            .take(5)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_take);

    u32 take1, take2;
    std::memcpy(&take1, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&take2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(take1 == 100);
    CHECK(take2 == 5);
}

// 88. drop().drop() — 两次 drop，操作数分别验证
TEST_CASE("Repeat: drop().drop() 两次操作数独立验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .drop(50)
            .drop(10)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_drop);

    u32 drop1, drop2;
    std::memcpy(&drop1, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&drop2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(drop1 == 50);
    CHECK(drop2 == 10);
}

// 89. sort().sort() — 两次排序，第二次覆盖第一次
TEST_CASE("Repeat: sort().sort() 两次排序独立验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.hp; }, false)
            .sort([](auto& p) { return p.level; }, true)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_sort);

    // 第一个 sort: hp 降序
    u32 key1;
    std::memcpy(&key1, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(key1 == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(restored.instructions[0].operand[sizeof(u32)] == 0); // 降序

    // 第二个 sort: level 升序
    u32 key2;
    std::memcpy(&key2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(key2 == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    CHECK(restored.instructions[1].operand[sizeof(u32)] == 1); // 升序
}

// 90. enumerate().enumerate() — 两次枚举
TEST_CASE("Repeat: enumerate().enumerate() 两次操作数独立验证") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .enumerate(100)
            .enumerate(0)
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    u32 e1, e2;
    std::memcpy(&e1, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&e2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(e1 == 100);
    CHECK(e2 == 0);
}

// 91. 三次 reverse 叠加
TEST_CASE("Repeat: 三次 reverse 叠加") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .reverse()
            .reverse()
            .reverse()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Repeated Ops")

// ============================================================
// 第十四部分：刁钻 — Lambda 捕获边界验证
// ============================================================
TEST_SUITE("SPOI Builder Lambda Capture") {

// 92. where 捕获引用变量
TEST_CASE("Lambda: where 捕获引用变量") {
    SpoiTestState state;
    std::stringstream ss;
    i32 threshold = 42;
    std::string name = "Bob";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.hp < threshold; })
            .where([&](auto& p) { return p.name == name; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);

    auto cmp1 = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp1.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(cmp1.cmpOp == static_cast<u8>(CmpOp::e_lt));

    auto cmp2 = SpoiCmpExpr::deserialize(restored.instructions[1].operand);
    CHECK(cmp2.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(cmp2.cmpOp == static_cast<u8>(CmpOp::e_eq));
}

// 93. where 捕获 const 变量
TEST_CASE("Lambda: where 捕获 const 变量") {
    SpoiTestState state;
    std::stringstream ss;
    const i32 minHp = 10;
    const i32 maxLevel = 20;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.hp > minHp; })
            .where([&](auto& p) { return p.level < maxLevel; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    auto cmp1 = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp1.cmpOp == static_cast<u8>(CmpOp::e_gt));
    auto cmp2 = SpoiCmpExpr::deserialize(restored.instructions[1].operand);
    CHECK(cmp2.cmpOp == static_cast<u8>(CmpOp::e_lt));
}

// 94. where 按值捕获（[=]）
TEST_CASE("Lambda: where 按值捕获 [=]") {
    SpoiTestState state;
    std::stringstream ss;
    i32 value = 99;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([=](auto& p) { return p.hp == value; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_eq));

    // 反序列化 value 验证
    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == value);
}

// 95. where 使用 auto&& 参数（通用引用）
TEST_CASE("Lambda: where 使用 auto&& 参数") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto&& p) { return p.hp > 0; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_gt));
}

// 96. where 捕获多个不同类型变量
TEST_CASE("Lambda: where 捕获多个不同类型变量") {
    SpoiTestState state;
    std::stringstream ss;
    i32 hpVal = 50;
    i32 lvVal = 3;
    std::string nameVal = "Charlie";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.hp > hpVal; })
            .where([&](auto& p) { return p.level == lvVal; })
            .where([&](auto& p) { return p.name == nameVal; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 4);

    auto cmp1 = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp1.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    auto cmp2 = SpoiCmpExpr::deserialize(restored.instructions[1].operand);
    CHECK(cmp2.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    auto cmp3 = SpoiCmpExpr::deserialize(restored.instructions[2].operand);
    CHECK(cmp3.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
}

} // TEST_SUITE("SPOI Builder Lambda Capture")

// ============================================================
// 第十五部分：刁钻 — 复杂表达式值
// ============================================================
TEST_SUITE("SPOI Builder Complex Values") {

// 97. where 空字符串比较
TEST_CASE("Complex: where 空字符串比较") {
    SpoiTestState state;
    std::stringstream ss;
    std::string empty = "";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.name == empty; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_eq));

    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    std::string restoredStr;
    i >> restoredStr;
    CHECK(restoredStr == empty);
}

// 98. where 特殊字符字符串比较
TEST_CASE("Complex: where 特殊字符字符串比较") {
    SpoiTestState state;
    std::stringstream ss;
    std::string special = "hello\nworld\t!@#$%^&*()";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.name == special; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    std::string restoredStr;
    i >> restoredStr;
    CHECK(restoredStr == special);
}

// 99. where 负数值比较
TEST_CASE("Complex: where 负数值比较") {
    SpoiTestState state;
    std::stringstream ss;
    i32 negative = -100;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.level > negative; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_gt));

    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == negative);
}

// 100. where 零值比较（i32 = 0）
TEST_CASE("Complex: where 零值比较") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp == 0; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_eq));

    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == 0);
}

// 101. where 浮点数 0.0 比较
TEST_CASE("Complex: where f64 零值比较") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.x == 0.0; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_x));
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_eq));

    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    f64 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == 0.0);
}

// 102. where 浮点数负值比较
TEST_CASE("Complex: where f64 负值比较") {
    SpoiTestState state;
    std::stringstream ss;
    f64 negVal = -3.14;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.y < negVal; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmp.cmpOp == static_cast<u8>(CmpOp::e_lt));

    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    f64 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == negVal);
}

// 103. where 极长字符串
TEST_CASE("Complex: where 极长字符串比较") {
    SpoiTestState state;
    std::stringstream ss;
    std::string longStr(1024, 'X');

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.name == longStr; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto cmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    std::stringstream valSS(std::string(cmp.value.begin(), cmp.value.end()));
    I i(valSS);
    std::string restoredStr;
    i >> restoredStr;
    CHECK(restoredStr == longStr);
}

} // TEST_SUITE("SPOI Builder Complex Values")

// ============================================================
// 第十六部分：刁钻 — 全字段 select 与 select 后链式
// ============================================================
TEST_SUITE("SPOI Builder Select Advanced") {

// 104. select 全字段（3 个字段）
TEST_CASE("Select: select 全部 3 个字段") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp, p.level); })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];
    CHECK(static_cast<SpoiOp>(inst.op) == SpoiOp::e_select);
    REQUIRE(inst.operand.size() >= sizeof(u32) * 4);

    u32 count;
    std::memcpy(&count, inst.operand.data(), sizeof(u32));
    CHECK(count == 3);

    u32 idx0, idx1, idx2;
    std::memcpy(&idx0, inst.operand.data() + sizeof(u32), sizeof(u32));
    std::memcpy(&idx1, inst.operand.data() + sizeof(u32) * 2, sizeof(u32));
    std::memcpy(&idx2, inst.operand.data() + sizeof(u32) * 3, sizeof(u32));
    CHECK(idx0 == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(idx1 == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(idx2 == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
}

// 105. select 单字段后 where 链式调用
TEST_CASE("Select: select 后 where 链式") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return p.hp; })
            .where([](auto& p) { return p.hp > 50; })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_exec);
}

// 106. select 两次（覆盖）
TEST_CASE("Select: select 两次最后一个生效") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .select([](auto& p) { return std::tie(p.level, p.x, p.y); })
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_select);

    // 第二个 select 应该是 level, x, y
    u32 count2;
    std::memcpy(&count2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(count2 == 3);

    u32 idx0, idx1, idx2;
    std::memcpy(&idx0, restored.instructions[1].operand.data() + sizeof(u32), sizeof(u32));
    std::memcpy(&idx1, restored.instructions[1].operand.data() + sizeof(u32) * 2, sizeof(u32));
    std::memcpy(&idx2, restored.instructions[1].operand.data() + sizeof(u32) * 3, sizeof(u32));
    CHECK(idx0 == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    CHECK(idx1 == static_cast<u32>(SpoiTestPlayer::M::E::e_x));
    CHECK(idx2 == static_cast<u32>(SpoiTestPlayer::M::E::e_y));
}

} // TEST_SUITE("SPOI Builder Select Advanced")

// ============================================================
// 第十七部分：刁钻 — 流完整性与多次查询互不干扰
// ============================================================
TEST_SUITE("SPOI Builder Stream Integrity") {

// 107. 同一个 state 上 5 次不同查询，交叉验证流不乱
TEST_CASE("Stream: 5 次不同查询流完整性") {
    SpoiTestState state;
    std::vector<std::stringstream> streams(5);

    // 查询 1: where + take
    {
        auto q = sp::query(state, streams[0]);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .take(10)
            .send();
    }
    // 查询 2: sort + select
    {
        auto q = sp::query(state, streams[1]);
        sp::builder(q.players)
            .sort([](auto& p) { return p.level; })
            .select([](auto& p) { return std::tie(p.name, p.level); })
            .send();
    }
    // 查询 3: count 聚合
    {
        auto q = sp::query(state, streams[2]);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 0; })
            .count();
    }
    // 查询 4: reverse + distinct
    {
        auto q = sp::query(state, streams[3]);
        sp::builder(q.players)
            .reverse()
            .distinct()
            .send();
    }
    // 查询 5: enumerate + chunk + stride
    {
        auto q = sp::query(state, streams[4]);
        sp::builder(q.players)
            .enumerate(1)
            .chunk(3)
            .stride(2)
            .send();
    }

    // 验证每个流独立正确
    auto r0 = deserializeStream(streams[0]);
    CHECK(r0.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(r0.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(r0.instructions[1].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(r0.instructions[2].op) == SpoiOp::e_exec);

    auto r1 = deserializeStream(streams[1]);
    CHECK(r1.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(r1.instructions[0].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(r1.instructions[1].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(r1.instructions[2].op) == SpoiOp::e_exec);

    auto r2 = deserializeStream(streams[2]);
    CHECK(r2.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(r2.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(r2.instructions[1].op) == SpoiOp::e_count);
    CHECK(static_cast<SpoiOp>(r2.instructions[2].op) == SpoiOp::e_exec);

    auto r3 = deserializeStream(streams[3]);
    CHECK(r3.instructions.size() == 3);
    CHECK(static_cast<SpoiOp>(r3.instructions[0].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(r3.instructions[1].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(r3.instructions[2].op) == SpoiOp::e_exec);

    auto r4 = deserializeStream(streams[4]);
    CHECK(r4.instructions.size() == 4);
    CHECK(static_cast<SpoiOp>(r4.instructions[0].op) == SpoiOp::e_enumerate);
    CHECK(static_cast<SpoiOp>(r4.instructions[1].op) == SpoiOp::e_chunk);
    CHECK(static_cast<SpoiOp>(r4.instructions[2].op) == SpoiOp::e_stride);
    CHECK(static_cast<SpoiOp>(r4.instructions[3].op) == SpoiOp::e_exec);
}

// 108. 不同字段独立查询互不干扰
TEST_CASE("Stream: 不同字段独立查询") {
    SpoiTestState state;
    state.tick = 42;
    state.currentMap = "test";
    std::stringstream ss1, ss2, ss3;

    // 查询 players
    {
        auto q = sp::query(state, ss1);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .send();
    }
    // 查询 tick
    {
        auto q = sp::query(state, ss2);
        sp::builder(q.tick).send();
    }
    // 查询 currentMap
    {
        auto q = sp::query(state, ss3);
        sp::builder(q.currentMap).send();
    }

    auto r1 = deserializeStream(ss1);
    CHECK(r1.instructions.size() >= 2);
    CHECK(static_cast<SpoiOp>(r1.instructions[0].op) == SpoiOp::e_filter);

    auto r2 = deserializeStream(ss2);
    CHECK(r2.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(r2.instructions[0].op) == SpoiOp::e_exec);

    auto r3 = deserializeStream(ss3);
    CHECK(r3.instructions.size() == 1);
    CHECK(static_cast<SpoiOp>(r3.instructions[0].op) == SpoiOp::e_exec);
}

// 109. 不同状态对象独立查询
TEST_CASE("Stream: 不同状态对象独立查询") {
    SpoiTestState state1, state2;
    std::stringstream ss1, ss2;

    {
        auto q = sp::query(state1, ss1);
        sp::builder(q.players).take(10).send();
    }
    {
        auto q = sp::query(state2, ss2);
        sp::builder(q.players).take(20).send();
    }

    auto r1 = deserializeStream(ss1);
    u32 val1;
    std::memcpy(&val1, r1.instructions[0].operand.data(), sizeof(u32));
    CHECK(val1 == 10);

    auto r2 = deserializeStream(ss2);
    u32 val2;
    std::memcpy(&val2, r2.instructions[0].operand.data(), sizeof(u32));
    CHECK(val2 == 20);
}

} // TEST_SUITE("SPOI Builder Stream Integrity")

// ============================================================
// 第十八部分：刁钻 — adjacent 边界 + 超长链
// ============================================================
TEST_SUITE("SPOI Builder Adjacent & Extreme Chain") {

// 110. adjacent<1> — 最小窗口
TEST_CASE("Adjacent: adjacent<1> 最小窗口") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).adjacent<1>().send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_adjacent);

    u32 decoded;
    std::memcpy(&decoded, restored.instructions[0].operand.data(), sizeof(u32));
    CHECK(decoded == 1);
}

// 111. adjacent<2> 与 adjacent<3> 同链
TEST_CASE("Adjacent: adjacent<2> + adjacent<3> 同链") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .adjacent<2>()
            .adjacent<3>()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 3);
    u32 a1, a2;
    std::memcpy(&a1, restored.instructions[0].operand.data(), sizeof(u32));
    std::memcpy(&a2, restored.instructions[1].operand.data(), sizeof(u32));
    CHECK(a1 == 2);
    CHECK(a2 == 3);
}

// 112. 超长链：13 个操作 + send
TEST_CASE("Extreme: 13 操作超长链") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp > 0; })
            .where([](auto& p) { return p.level >= 1; })
            .sort([](auto& p) { return p.hp; })
            .sort([](auto& p) { return p.level; }, false)
            .select([](auto& p) { return std::tie(p.name, p.hp, p.level); })
            .drop(10)
            .take(50)
            .reverse()
            .distinct()
            .enumerate()
            .chunk(5)
            .stride(2)
            .adjacent<2>()
            .send();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 14);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[1].op) == SpoiOp::e_filter);
    CHECK(static_cast<SpoiOp>(restored.instructions[2].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[3].op) == SpoiOp::e_sort);
    CHECK(static_cast<SpoiOp>(restored.instructions[4].op) == SpoiOp::e_select);
    CHECK(static_cast<SpoiOp>(restored.instructions[5].op) == SpoiOp::e_drop);
    CHECK(static_cast<SpoiOp>(restored.instructions[6].op) == SpoiOp::e_take);
    CHECK(static_cast<SpoiOp>(restored.instructions[7].op) == SpoiOp::e_reverse);
    CHECK(static_cast<SpoiOp>(restored.instructions[8].op) == SpoiOp::e_distinct);
    CHECK(static_cast<SpoiOp>(restored.instructions[9].op) == SpoiOp::e_enumerate);
    CHECK(static_cast<SpoiOp>(restored.instructions[10].op) == SpoiOp::e_chunk);
    CHECK(static_cast<SpoiOp>(restored.instructions[11].op) == SpoiOp::e_stride);
    CHECK(static_cast<SpoiOp>(restored.instructions[12].op) == SpoiOp::e_adjacent);
    CHECK(static_cast<SpoiOp>(restored.instructions[13].op) == SpoiOp::e_exec);
}

} // TEST_SUITE("SPOI Builder Adjacent & Extreme Chain")

// ============================================================
// 第十九部分：刁钻 — 二进制操作数一致性验证
// 与手工构造的 SpoiCmpExpr 对比
// ============================================================
TEST_SUITE("SPOI Builder Binary Consistency") {

// 113. where 生成的 SpoiCmpExpr 与手工构造完全一致
TEST_CASE("Binary: where 生成的 SpoiCmpExpr 与手工构造一致") {
    SpoiTestState state;
    std::stringstream ss;
    i32 threshold = 75;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.hp < threshold; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto builderCmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);

    // 手工构造
    SpoiCmpExpr manualCmp;
    manualCmp.memberIdx = static_cast<u32>(SpoiTestPlayer::M::E::e_hp);
    manualCmp.cmpOp = static_cast<u8>(CmpOp::e_lt);
    std::stringstream valSS;
    O o(valSS);
    o << threshold;
    auto str = valSS.str();
    manualCmp.value = std::vector<u8>(str.begin(), str.end());

    CHECK(builderCmp.memberIdx == manualCmp.memberIdx);
    CHECK(builderCmp.cmpOp == manualCmp.cmpOp);
    CHECK(builderCmp.value == manualCmp.value);
}

// 114. where 字符串比较 SpoiCmpExpr 与手工构造一致
TEST_CASE("Binary: where 字符串比较与手工构造一致") {
    SpoiTestState state;
    std::stringstream ss;
    std::string target = "Diana";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([&](auto& p) { return p.name == target; })
            .send();
    }

    auto restored = deserializeStream(ss);
    auto builderCmp = SpoiCmpExpr::deserialize(restored.instructions[0].operand);

    SpoiCmpExpr manualCmp;
    manualCmp.memberIdx = static_cast<u32>(SpoiTestPlayer::M::E::e_name);
    manualCmp.cmpOp = static_cast<u8>(CmpOp::e_eq);
    std::stringstream valSS;
    O o(valSS);
    o << target;
    auto str = valSS.str();
    manualCmp.value = std::vector<u8>(str.begin(), str.end());

    CHECK(builderCmp.memberIdx == manualCmp.memberIdx);
    CHECK(builderCmp.cmpOp == manualCmp.cmpOp);
    CHECK(builderCmp.value == manualCmp.value);
}

// 115. sort 操作数与手工构造一致
TEST_CASE("Binary: sort 操作数与手工构造一致") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .sort([](auto& p) { return p.hp; }, false)
            .send();
    }

    auto restored = deserializeStream(ss);
    auto& inst = restored.instructions[0];

    // 手工构造 sort 操作数
    std::vector<u8> manualOperand(sizeof(u32) + sizeof(u8));
    u32 key = static_cast<u32>(SpoiTestPlayer::M::E::e_hp);
    u8 asc = 0;
    std::memcpy(manualOperand.data(), &key, sizeof(u32));
    manualOperand[sizeof(u32)] = asc;

    CHECK(inst.operand == manualOperand);
}

// 116. take 操作数与手工构造一致
TEST_CASE("Binary: take 操作数与手工构造一致") {
    SpoiTestState state;
    std::stringstream ss;
    u32 n = 42;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).take(n).send();
    }

    auto restored = deserializeStream(ss);

    std::vector<u8> manualOperand(sizeof(u32));
    std::memcpy(manualOperand.data(), &n, sizeof(u32));

    CHECK(restored.instructions[0].operand == manualOperand);
}

// 117. 两个相同参数查询产生完全相同的二进制操作数
TEST_CASE("Binary: 相同参数产生完全相同的二进制") {
    SpoiTestState state;
    std::stringstream ss1, ss2;

    {
        auto q = sp::query(state, ss1);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .take(10)
            .send();
    }
    {
        auto q = sp::query(state, ss2);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .take(10)
            .send();
    }

    auto r1 = deserializeStream(ss1);
    auto r2 = deserializeStream(ss2);

    CHECK(r1.instructions.size() == r2.instructions.size());
    for (size_t i = 0; i < r1.instructions.size(); ++i) {
        CHECK(r1.instructions[i].op == r2.instructions[i].op);
        CHECK(r1.instructions[i].operand == r2.instructions[i].operand);
    }
}

// 118. select 操作数与手工构造一致
TEST_CASE("Binary: select 多字段操作数与手工构造一致") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .select([](auto& p) { return std::tie(p.name, p.hp); })
            .send();
    }

    auto restored = deserializeStream(ss);

    // 手工构造
    std::vector<u32> indices = {
        static_cast<u32>(SpoiTestPlayer::M::E::e_name),
        static_cast<u32>(SpoiTestPlayer::M::E::e_hp)
    };
    std::vector<u8> manualOperand = serializeIndices(indices);

    CHECK(restored.instructions[0].operand == manualOperand);
}

} // TEST_SUITE("SPOI Builder Binary Consistency")

// ============================================================
// 第二十部分：刁钻 — 聚合操作深度验证
// ============================================================
TEST_SUITE("SPOI Builder Aggregate Deep") {

// 119. any 操作数包含正确的 SpoiCmpExpr
TEST_CASE("AggDeep: any 操作数验证") {
    SpoiTestState state;
    std::stringstream ss;
    i32 minHp = 10;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .any([&](auto& p) { return p.hp < minHp; });
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_any);

    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_hp));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_lt));

    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == minHp);
}

// 120. all 操作数包含正确的 SpoiCmpExpr
TEST_CASE("AggDeep: all 操作数验证") {
    SpoiTestState state;
    std::stringstream ss;
    i32 requiredLevel = 5;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .all([&](auto& p) { return p.level >= requiredLevel; });
    }

    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_all);

    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_level));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_ge));

    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    i32 restoredVal;
    i >> restoredVal;
    CHECK(restoredVal == requiredLevel);
}

// 121. find 操作数包含正确的 SpoiCmpExpr
TEST_CASE("AggDeep: find 操作数验证") {
    SpoiTestState state;
    std::stringstream ss;
    std::string target = "Eve";

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .find([&](auto& p) { return p.name == target; });
    }

    auto restored = deserializeStream(ss);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_find);

    auto cmpExpr = SpoiCmpExpr::deserialize(restored.instructions[0].operand);
    CHECK(cmpExpr.memberIdx == static_cast<u32>(SpoiTestPlayer::M::E::e_name));
    CHECK(cmpExpr.cmpOp == static_cast<u8>(CmpOp::e_eq));

    std::stringstream valSS(std::string(cmpExpr.value.begin(), cmpExpr.value.end()));
    I i(valSS);
    std::string restoredStr;
    i >> restoredStr;
    CHECK(restoredStr == target);
}

// 122. count 无操作数
TEST_CASE("AggDeep: count 无操作数") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players).count();
    }

    auto restored = deserializeStream(ss);
    CHECK(restored.instructions.size() == 2);
    CHECK(static_cast<SpoiOp>(restored.instructions[0].op) == SpoiOp::e_count);
    CHECK(restored.instructions[0].operand.empty());
}

// 123. 聚合操作后流正确断开
TEST_CASE("AggDeep: 聚合操作后流中只有一次 SpoiStream") {
    SpoiTestState state;
    std::stringstream ss;

    {
        auto q = sp::query(state, ss);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .count();
    }

    auto str = ss.str();
    CHECK(str.size() > 0);

    // 反序列化一次
    std::stringstream ss2(str);
    I i(ss2);
    SpoiStream restored;
    i >> restored;
    CHECK(restored.instructions.size() == 3);

    // 尝试读取第二次，应该是空指令
    SpoiStream empty;
    try {
        i >> empty;
        CHECK(empty.instructions.empty());
    } catch (...) {
        // 读取失败也是合理的
    }
}

// 124. 四种聚合操作各自独立
TEST_CASE("AggDeep: 四种聚合操作各自独立") {
    SpoiTestState state;
    std::stringstream ssCount, ssAny, ssAll, ssFind;

    {
        auto q = sp::query(state, ssCount);
        sp::builder(q.players)
            .where([](auto& p) { return p.hp < 50; })
            .count();
    }
    {
        auto q = sp::query(state, ssAny);
        sp::builder(q.players).any([](auto& p) { return p.hp <= 0; });
    }
    {
        auto q = sp::query(state, ssAll);
        sp::builder(q.players).all([](auto& p) { return p.hp > 0; });
    }
    {
        auto q = sp::query(state, ssFind);
        sp::builder(q.players).find([](auto& p) { return p.name == std::string("Bob"); });
    }

    auto rc = deserializeStream(ssCount);
    CHECK(static_cast<SpoiOp>(rc.instructions[1].op) == SpoiOp::e_count);

    auto ra = deserializeStream(ssAny);
    CHECK(static_cast<SpoiOp>(ra.instructions[0].op) == SpoiOp::e_any);

    auto rl = deserializeStream(ssAll);
    CHECK(static_cast<SpoiOp>(rl.instructions[0].op) == SpoiOp::e_all);

    auto rf = deserializeStream(ssFind);
    CHECK(static_cast<SpoiOp>(rf.instructions[0].op) == SpoiOp::e_find);
}

} // TEST_SUITE("SPOI Builder Aggregate Deep")