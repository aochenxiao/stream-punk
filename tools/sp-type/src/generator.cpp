// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    sp-type 代码生成器实现（T5）

    只消费 T1 的 TypeRecord（不重复做 JSON 读取），只产出契约 C4/C8 允许的生成物：
        registry.gen.hpp             SP_GEN_TYPES / SP_GEN_INIT（无特化）
        <key>.typeid.inc             TypeID_t 显式特化（契约 C2，须在 struct 之前，C7）
        <key>.typedesc.inc           TypeDesc 显式特化（契约 C2，须在 struct 之后，C7）
        <key>.fields.inc             字段 X 宏片段（计划 §7.1，struct 体内）
*/

#include "sp_type/generator.hpp"
#include "sp_type/io_util.hpp"   // T-13：生成物原子替换写（ExactBytes 自检）

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace sp_type {
namespace {

void log(std::string const& msg) { std::cerr << "[sp-type] " << msg << "\n"; }

[[noreturn]] void fail(std::string const& what) {
    throw std::runtime_error("生成器: " + what);
}

// C++ 限定名：className 原样使用；不含 "::" 或虽有命名空间但未以 "::" 开头时补全局前缀。
// 为什么必须全限定：两个片段把特化写在 namespace sp 内（全局限定的
// `template<> struct ::sp::TypeID_t<T>` 被 GCC 拒绝），因此实参 `Player` 会被解析成
// sp::Player 而不是用户那个全局域里的 ::Player，包含即在编译期失败。
// 契约 §3.1 的样例即 ::game::Player；无命名空间的类名（`add player --class Player`）同理必须是 ::Player。
// shortcut: className 必须是可直接使用的 C++ 限定名，登记表只校验非空不做语法校验，
//           写错由编译期报错（生成器不做 C++ 语法解析，计划 §2 非目标）
std::string qual_name(std::string const& className) {
    if (className.empty()) return className;
    if (className.compare(0, 2, "::") == 0) return className;
    return "::" + className;
}

// 短类名：注册列表第二列（schema 名）与 Xt_<Name> 宏名都用它，因此去掉命名空间。
std::string short_name(std::string const& className) {
    auto pos = className.rfind("::");
    return pos == std::string::npos ? className : className.substr(pos + 2);
}

// 参与生成的类型：墓碑跳过，按 typeId 升序（同 id 再按 key，保证确定性）。
std::vector<TypeRecord const*> active_sorted(std::vector<TypeRecord> const& recs) {
    std::vector<TypeRecord const*> v;
    for (auto const& r : recs) {
        if (r.status == TypeStatus::Active) v.push_back(&r);
    }
    std::sort(v.begin(), v.end(), [](TypeRecord const* a, TypeRecord const* b) {
        if (a->typeId != b->typeId) return a->typeId < b->typeId;
        return a->key < b->key;
    });
    return v;
}

// ---- generated/registry.gen.hpp（契约 C2 §3.2 注册宏 + C8 职责边界）----
// C7 之后 TypeID_t<> 特化已移入各类型的 <key>.typeid.inc：单体文件在第一个类型定义后
// 就被包含，会为尚未定义的类型生成特化，必然编译失败。
std::string render_registry(std::vector<TypeRecord const*> const& types) {
    std::ostringstream o;
    o << kGeneratedMarker << "（sp-type render 生成；形态见 T5/T6 契约 C2 / C8）\n"
      << "//\n"
      << "// 本文件只有注册列表与 SP_GEN_INIT，不含任何类型特化：\n"
      << "//   TypeID_t<T> 在 generated/<key>.typeid.inc（必须在 struct T 之前包含，契约 C7）\n"
      << "//   TypeDesc<T> 在 generated/<key>.typedesc.inc（必须在 struct T 之后包含，契约 C7）\n"
      << "// 使用时机：放在所有类型 .hpp 之后、main 里 INIT_StreamPunk 之后调用 SP_GEN_INIT。\n"
      << "// ID 只来自各类型的显式特化，与 SP_GEN_TYPES 的列出顺序无关（契约 C5）。\n"
      << "// 登记类型不得同时出现在 Xt_CustomType 列表里（契约 C1，二选一）。\n"
      << "#pragma once\n"
      << "\n";

    std::size_t maxq = 0;
    for (auto const* t : types) maxq = std::max(maxq, qual_name(t->className).size());

    o << "#define SP_GEN_TYPES(X__)";
    if (types.empty()) {
        o << "\n";
    } else {
        o << " \\\n";
        for (std::size_t i = 0; i < types.size(); ++i) {
            std::string q = qual_name(types[i]->className);
            // 第二列对齐（与契约 §3.2 样例一致的排版，纯空白，不影响语义）
            o << "    X__(" << q << "," << std::string(maxq - q.size() + 1, ' ')
              << short_name(types[i]->className) << ")";
            if (i + 1 < types.size()) o << " \\";
            o << "\n";
        }
    }

    o << "\n"
      << "#define SP_GEN_INIT(reg) \\\n"
      << "    ::sp::detail::sp_gen_register(reg, SP_GEN_TYPES)\n";
    return o.str();
}

// ---- generated/<key>.typeid.inc（契约 C2 显式特化 + C7 位置约束之一）----
std::string render_typeid(TypeRecord const& t) {
    std::string const q = qual_name(t.className);
    std::string const s = short_name(t.className);

    std::ostringstream o;
    o << kGeneratedMarker << "（sp-type render 生成；T5/T6 契约 C2 + C7）\n"
      << "//\n"
      << "// 包含位置（契约 C7 硬约束）：必须在 struct " << s << " 定义「之前」，且在全局作用域。\n"
      << "// 原因：UseData(" << s << ") 展开的 typeID() 会立刻实例化 TypeID_t<" << s << ">，\n"
      << "//   放在 struct 之后再特化会报 \"specialization after instantiation\"。\n"
      << "// 用法（顺序不可颠倒）：\n"
      << "//   (1) 先在自己外层命名空间里前置声明 struct " << s << ";\n"
      << "//   (2) #include \"generated/" << t.key << ".typeid.inc\"         <- 本文件（定义之前）\n"
      << "//   (3) struct " << s << " : ::sp::Base { ... UseData(" << s << "); };  <- 类型定义\n"
      << "//   (4) #include \"generated/" << t.key << ".typedesc.inc\"       <- 定义之后\n"
      << "//\n"
      << "// 特化写在 namespace sp 内而不是全局写 template<> struct ::sp::TypeID_t<T>：\n"
      << "//   GCC 15 对「全局限定的类名紧接 {」直接报\n"
      << "//   \"global qualification of class name is invalid before '{' token\"\n"
      << "//   （实测 build 20261204-0107）。故本片段必须在全局作用域包含。\n"
      << "// key: " << t.key << "\n"
      << "#pragma once\n"
      << "\n"
      << "namespace sp {\n"
      << "\n"
      << "template<> struct TypeID_t<" << q << "> {\n"
      << "    constexpr inline static Sz      id   = " << t.typeId << ";\n"
      << "    constexpr inline static E_type::E kind = E_type::e_customType;\n"
      << "};\n"
      << "\n"
      << "} // namespace sp\n";
    return o.str();
}

// ---- generated/<key>.typedesc.inc（契约 C2 + C7 位置约束之二）----
std::string render_typedesc(TypeRecord const& t) {
    std::string const q = qual_name(t.className);
    std::string const s = short_name(t.className);

    std::ostringstream o;
    o << kGeneratedMarker << "（sp-type render 生成；T5/T6 契约 C2 + C7）\n"
      << "//\n"
      << "// 包含位置（契约 C7 硬约束）：必须在 struct " << s << " 定义「之后」、在全局作用域，\n"
      << "// 且在所有把 " << s << " 当字段使用的依赖方的类体展开「之前」——\n"
      << "//   依赖方（如持有 " << s << " 的 Player）在类体解析时就实例化 TypesDesc<...>，\n"
      << "//   而 UseData 展开的 _desc 需要完整的 TypeDesc<" << s << ">。\n"
      << "// 提前包含不会报错，但 TypeDescCustom 的 SFINAE 看不到 " << s << "::_desc，\n"
      << "//   会静默退化成 [typeID]，依赖方的结构描述符随之不完整。\n"
      << "// 用法：依赖方先 #include 本类型的 .hpp（其尾部即包含本片段），再定义自己。\n"
      << "// key: " << t.key << "\n"
      << "#pragma once\n"
      << "\n"
      << "namespace sp {\n"
      << "\n"
      << "template<> struct TypeDesc<" << q << "> : TypeDescCustom<" << q << "> {};\n"
      << "\n"
      << "} // namespace sp\n";
    return o.str();
}

// ---- generated/<key>.fields.inc（计划 §7.1 字段片段）----
std::string render_fields(TypeRecord const& t) {
    std::ostringstream o;
    o << kGeneratedMarker << "（sp-type render 生成；计划 §7.1 字段片段）\n"
      << "// 用法：在手写 " << t.className << " 的 struct 内 #include 本文件。\n"
      << "// key: " << t.key << "\n"
      << "// 字段顺序即 C++ 成员顺序；type / defaultValue 为 C++ 原文，原样输出。\n";

    std::string macro = "Xt_" + short_name(t.className);
    if (t.fields.empty()) {
        // 空类型：宏必须有定义（手写 .hpp 无条件 #include），且不能留续行符
        o << "#define " << macro << "(X__)\n";
        return o.str();
    }

    o << "#define " << macro << "(X__) \\\n";
    for (std::size_t i = 0; i < t.fields.size(); ++i) {
        FieldRecord const& f = t.fields[i];
        // shortcut: defaultValue 为空时输出 {}（值初始化），与计划 §7.1 的 {} 习惯一致；
        //           需要其它默认值时请在登记文件里显式填写
        std::string def = f.defaultValue.empty() ? "{}" : f.defaultValue;
        o << "    X__(" << f.type << ", " << f.name << ", " << def << ")";
        if (i + 1 < t.fields.size()) o << " \\";
        o << "\n";
    }
    return o.str();
}

} // namespace

std::vector<GeneratedFile> render(std::vector<TypeRecord> const& recs) {
    auto types = active_sorted(recs);

    std::vector<GeneratedFile> out;
    out.push_back({"registry.gen.hpp", render_registry(types)});
    for (auto const* t : types) {
        // 三个每类型片段按 C7 分两处包含：typeid 在定义前，typedesc 在定义后，
        // fields 在 struct 体内。
        out.push_back({t->key + ".typeid.inc", render_typeid(*t)});
        out.push_back({t->key + ".typedesc.inc", render_typedesc(*t)});
        out.push_back({t->key + ".fields.inc", render_fields(*t)});
    }
    std::sort(out.begin(), out.end(),
              [](GeneratedFile const& a, GeneratedFile const& b) { return a.name < b.name; });
    return out;
}

std::vector<fs::path> generate(std::vector<TypeRecord> const& recs, fs::path const& generatedDir) {
    auto files = render(recs);

    std::error_code ec;
    fs::create_directories(generatedDir, ec);
    if (ec) {
        fail("创建生成目录失败: " + generatedDir.string() + " (" + ec.message() + ")");
    }

    std::vector<fs::path> written;
    for (auto const& f : files) {
        fs::path p = generatedDir / f.name;
        // T-13：原子替换写 + ExactBytes 回读自检（生成物不是 JSON，按字节比较）
        atomic_write_file(p, f.content, AtomicVerify::ExactBytes);
        written.push_back(p);
    }
    // shortcut: 不清理 generatedDir 下的过期生成物（只写不删），避免误删手写文件；
    //           sp-type check 需要「生成物是否最新」时再补比对逻辑
    log("已生成 " + std::to_string(written.size()) + " 个文件到 " + generatedDir.string());
    return written;
}

} // namespace sp_type
