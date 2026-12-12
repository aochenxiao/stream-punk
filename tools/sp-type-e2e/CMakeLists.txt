# ============================================================
# sp-type-e2e — T9 端到端集成样例（契约 C9 的验收物）
#
# 链路：手写 registry/types/*.json
#       → sp-type-e2e-generate（调 T5 公开 API）构建期生成 generated/
#       → include/game/{Inventory,Player}.hpp 按契约 C7 顺序包含片段
#       → sp-type-e2e 编译并运行（序列化 / 反序列化 / Base* 多态往返）
#
# 由根 CMakeLists 在 if(BUILD_TOOLS) 内 add_subdirectory 纳入；
# 依赖 tools/sp-type/CMakeLists.txt 已定义的静态库 sp-type-lib（含 generator.cpp）。
# ============================================================

set(SP_E2E_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")

# ---- 1) 生成器驱动：只调 T5 公开 API（Registry::load_all + sp_type::generate）----
add_executable(sp-type-e2e-generate generate_main.cpp)
target_link_libraries(sp-type-e2e-generate PRIVATE sp-type-lib)
target_compile_definitions(sp-type-e2e-generate PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-e2e-generate PRIVATE /bigobj /FS /utf-8)
endif()

# ---- 2) 构建期生成 generated/ ----
# 用 always-run 的 custom target + add_dependencies 保证顺序：生成一定发生在样例编译之前。
# shortcut: 每次构建都重跑生成器（不做输入/输出比对的增量判定），
#           类型数量级在数百以内、生成是纯内存字符串拼接，代价可忽略；
#           等 sp-type check 具备生成物比对后可以改成 add_custom_command(OUTPUT ...)
add_custom_target(sp-type-e2e-generated
    COMMAND $<TARGET_FILE:sp-type-e2e-generate>
            "${CMAKE_CURRENT_SOURCE_DIR}/registry"
            "${SP_E2E_GEN_DIR}"
    DEPENDS sp-type-e2e-generate
    COMMENT "sp-type-e2e: 用 T5 生成器重新生成 generated/")

# ---- 3) 端到端样例 ----
add_executable(sp-type-e2e main.cpp)
add_dependencies(sp-type-e2e sp-type-e2e-generated)
target_include_directories(sp-type-e2e PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}          # generated/ 的父目录：契约写法 #include "generated/..."
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(sp-type-e2e PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-e2e PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME sp-type-e2e COMMAND sp-type-e2e)
