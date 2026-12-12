// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T9 端到端样例主程序：契约 C9 的验收物

    链路：手写 registry/types/*.json → T5 生成器（构建期）→ generated/ →
          手写 Inventory.hpp / Player.hpp（按 C7 顺序包含片段）→ 编译 → 运行。

    覆盖：
      1 非连续 typeId（1101 / 1102）生效
      2 值语义往返：Player 含嵌套 Inventory，字段逐个还原
      3 Base* 多态往返：显式通道的 creator 由 SP_GEN_INIT 注册，dynamic_cast 回到 Player
      4 全局命名空间裸类名（Vault，className 不含 "::"）：同一可执行目标内真实编译 + 往返
*/

#include "game/Player.hpp"   // 已按 C7 先包含 game/Inventory.hpp
#include "Vault.hpp"         // T13：全局命名空间（裸类名）类型
#include "generated/registry.gen.hpp"

#include "stream-punk/StreamPunk.hpp"
// Base 的 key function（第一个非 inline 虚函数）Base::fromJsonStream 定义在这里，
// 缺了它链接期会报 "vtable for sp::Base" / "undefined reference to Base::fromJsonStream"。
#include "stream-punk/StreamPunkJson.hpp"

#include <iostream>
#include <sstream>
#include <string>

namespace {

int g_checks = 0;
int g_failed = 0;

#define E2E_CHECK(cond)                                                   \
    do {                                                                  \
        ++g_checks;                                                       \
        if (!(cond)) {                                                    \
            ++g_failed;                                                   \
            std::cerr << "  FAIL line " << __LINE__ << ": " #cond "\n";   \
        }                                                                 \
    } while (0)

using Bytes = std::string;

template <typename T>
Bytes writeBytes(T const& v) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    {
        sp::O o(ss);
        o << v;
    }
    return ss.str();
}

template <typename T>
T readValue(Bytes const& b) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(b.data(), static_cast<std::streamsize>(b.size()));
    ss.seekg(0);
    sp::I in(ss);
    T v;
    in >> v;
    return v;
}

// Base* 读回：走 typeID → creator 映射，真实多态路由
sp::Base* readPolymorphic(Bytes const& b) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(b.data(), static_cast<std::streamsize>(b.size()));
    ss.seekg(0);
    sp::I in(ss);
    sp::Base* p = nullptr;
    in >> p;
    return p;
}

} // namespace

int main() {
    // 同一个注册表：遗留通道（Xt_CustomType）+ 显式 ID 通道（SP_GEN_INIT）
    sp::SpRegistry reg;
    INIT_StreamPunk(&reg);
    SP_GEN_INIT(&reg);

    std::cout << "=== sp-type-e2e：T5 生成物 → 手写 hpp → 编译 → 运行 ===\n";

    // ---- 1 非连续 typeId ----
    std::cout << "[1] TypeID_t：Inventory=" << sp::TypeID_t<game::Inventory>::id
              << " Player=" << sp::TypeID_t<game::Player>::id << "\n";
    E2E_CHECK(sp::TypeID_t<game::Inventory>::id == 1101);
    E2E_CHECK(sp::TypeID_t<game::Player>::id == 1102);
    E2E_CHECK((sp::TypeID_t<game::Inventory>::kind == sp::E_type::e_customType));

    // ---- 2 值语义往返（含嵌套 Inventory）----
    game::Player src;
    src.name    = "hero";
    src.level   = 7;
    src.inventory.hp    = 42;
    src.inventory.gold  = 900;
    src.inventory.label = "starter";

    Bytes const bytes = writeBytes(src);
    std::cout << "[2] 序列化 Player（含嵌套 Inventory）= " << bytes.size() << " 字节\n";

    game::Player dst = readValue<game::Player>(bytes);
    std::cout << "[2] 反序列化：name=" << dst.name << " level=" << dst.level
              << " inventory{hp=" << dst.inventory.hp << ", gold=" << dst.inventory.gold
              << ", label=" << dst.inventory.label << "}\n";
    E2E_CHECK(dst.name == "hero");
    E2E_CHECK(dst.level == 7);
    E2E_CHECK(dst.inventory.hp == 42);
    E2E_CHECK(dst.inventory.gold == 900);
    E2E_CHECK(dst.inventory.label == "starter");
    E2E_CHECK(dst.typeID() == 1102);

    // ---- 3 Base* 多态往返 ----
    sp::Base* p = new game::Player{};
    auto*     ps = static_cast<game::Player*>(p);
    ps->name = "poly";
    ps->level = 3;
    ps->inventory.hp    = 11;
    ps->inventory.gold  = 5;
    ps->inventory.label = "bag";

    Bytes const pbytes = writeBytes(p);
    std::cout << "[3] 以 Base* 写出 Player = " << pbytes.size() << " 字节\n";

    sp::Base* q = readPolymorphic(pbytes);
    auto*     back = dynamic_cast<game::Player*>(q);
    E2E_CHECK(q != nullptr);
    E2E_CHECK(back != nullptr);
    if (back != nullptr) {
        std::cout << "[3] dynamic_cast<Player*> 成功：name=" << back->name
                  << " level=" << back->level
                  << " inventory{hp=" << back->inventory.hp << ", gold=" << back->inventory.gold
                  << ", label=" << back->inventory.label << "}\n";
        E2E_CHECK(back->name == "poly");
        E2E_CHECK(back->level == 3);
        E2E_CHECK(back->inventory.hp == 11);
        E2E_CHECK(back->inventory.gold == 5);
        E2E_CHECK(back->inventory.label == "bag");
        E2E_CHECK(q->typeID() == 1102);
        E2E_CHECK(std::string(q->getClassName()) == "Player");
    }
    delete q;
    delete p;

    // ---- 4 全局命名空间（裸类名）类型：className 不含 "::" ----
    // 计划 §9.4 的官方写法 `sp-type add player --class Player`；
    // 若生成物把特化写成 sp::Vault，本文件根本编译不过 —— 断言的价值在于「先编译通过」。
    std::cout << "[4] TypeID_t：Vault=" << sp::TypeID_t<Vault>::id << "（className 为裸名 Vault）\n";
    E2E_CHECK((sp::TypeID_t<Vault>::id == 1201));

    Vault vsrc;
    vsrc.code     = "v-77";
    vsrc.capacity = 640;
    Bytes const vbytes = writeBytes(vsrc);
    Vault vdst = readValue<Vault>(vbytes);
    std::cout << "[4] 反序列化 Vault：code=" << vdst.code << " capacity=" << vdst.capacity << "\n";
    E2E_CHECK(vdst.code == "v-77");
    E2E_CHECK(vdst.capacity == 640);
    E2E_CHECK((vdst.typeID() == 1201));

    sp::Base* vp = new Vault{};
    static_cast<Vault*>(vp)->code = "poly-v";
    Bytes const vpbytes = writeBytes(vp);
    sp::Base* vq = readPolymorphic(vpbytes);
    auto*     vback = dynamic_cast<Vault*>(vq);
    E2E_CHECK(vq != nullptr);
    E2E_CHECK(vback != nullptr);
    if (vback != nullptr) {
        E2E_CHECK(vback->code == "poly-v");
        E2E_CHECK(vq->typeID() == 1201);
        std::cout << "[4] dynamic_cast<Vault*> 成功：code=" << vback->code << "\n";
    }
    delete vq;
    delete vp;

    std::cout << "[summary] checks=" << g_checks << " failed=" << g_failed << "\n";
    if (g_failed != 0) {
        std::cerr << "sp-type-e2e: FAILED\n";
        return 1;
    }
    std::cout << "sp-type-e2e: ALL PASSED\n";
    return 0;
}
