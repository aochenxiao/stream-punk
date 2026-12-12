# ============================================================
# sp-type — 类型登记与数据版本演进工具链
#
# T1 交付：类型模型 + 登记表读写/校验核心（model.hpp / registry.hpp / registry.cpp）
# 分配器(T2)、CLI(T3)、字段命令(T4)、生成器(T5) 后续任务补充，
# 因此本目录当前不定义 sp-type 可执行文件。
#
# 由根 CMakeLists 在 if(BUILD_TOOLS) 内 add_subdirectory 纳入。
# test-sp-type 不受任何 option 门控：编译主机用默认配置即可验证 T1。
# ============================================================

get_filename_component(SP_TYPE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

# ---- 静态库：类型登记核心 ----
# 根 CMakeLists 已全局 include_directories(include) 与 (examples)，
# StreamPunk.hpp 硬编码 include 的 custom_type.hpp 由 examples/ 版本提供（空注册），
# 因此本目录不需要额外的占位头，也不引入 test/ 到 include 路径。
add_library(sp-type-lib STATIC src/registry.cpp src/error_code.cpp)
target_include_directories(sp-type-lib
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(sp-type-lib PUBLIC NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-lib PRIVATE /bigobj /FS)
endif()

# ---- 测试：自带 main，不链接 test/test_main.cpp，不引入 test/ 到 include 路径 ----
add_executable(test-sp-type ${SP_TYPE_ROOT}/test/test_sp_type_registry.cpp)
target_link_libraries(test-sp-type PRIVATE sp-type-lib)
if(MSVC)
    target_compile_options(test-sp-type PRIVATE /bigobj /FS)
endif()

add_test(NAME test-sp-type COMMAND test-sp-type)

# ---- T2：ID 分配器（计划 §6 / §11 Task 2）----
# 本地分配器与（客户端侧）服务分配器；服务端见 T7 的 tools/sp-type-service/。
add_library(sp-type-allocator STATIC
    src/allocator_local.cpp
    src/allocator_service.cpp)
target_link_libraries(sp-type-allocator PUBLIC sp-type-lib)
# allocator_service.cpp 复用 sp::JsonVal 解析服务响应（与 registry.cpp 同一份实现）
target_include_directories(sp-type-allocator PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(sp-type-allocator PUBLIC NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-allocator PRIVATE /bigobj /FS)
endif()

# ---- 测试：同样自带 main，不链接 test/test_main.cpp ----
add_executable(test-sp-type-allocator ${SP_TYPE_ROOT}/test/test_sp_type_allocator.cpp)
target_link_libraries(test-sp-type-allocator PRIVATE sp-type-allocator)
if(MSVC)
    target_compile_options(test-sp-type-allocator PRIVATE /bigobj /FS)
endif()

add_test(NAME test-sp-type-allocator COMMAND test-sp-type-allocator)

# ============================================================
# T-10：Core API（有类型的读写契约，run_cli 的薄适配层之下的那一层）
#
# 依赖方向：sp-type-core → sp-type-allocator → sp-type-lib
#   sp-type-lib       registry / generator / version_store / error_code（校验规则唯一实现处）
#   sp-type-allocator ID 分配（LocalAllocator 被 Core 用于 add 命令）
#   sp-type-core      core.cpp：工作区视图、读取、校验、预览、提交、状态指纹
#
# 单独成库（而不是塞进 sp-type-lib）的理由：core.cpp 需要 LocalAllocator，
# 而 sp-type-allocator 已经依赖 sp-type-lib，把 core.cpp 放进 sp-type-lib 会形成环。
#
# 定义必须早于下面三处 target_link_libraries(... sp-type-core)：CMake 只按名字解析，
# 目标不存在时会被当成裸库名，直到链接期才炸。
# ============================================================
add_library(sp-type-core STATIC src/core.cpp)
target_link_libraries(sp-type-core PUBLIC sp-type-allocator)
target_compile_definitions(sp-type-core PUBLIC NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-core PRIVATE /bigobj /FS)
endif()

# ============================================================
# T5：代码生成器（字段片段 + 注册表）
# 只在文件末尾追加，不改动上面的 T1 定义。
# generator.cpp 归入 sp-type-lib，供后续 CLI(T3) 与测试共用。
# ============================================================
target_sources(sp-type-lib PRIVATE src/generator.cpp)

# ---- 测试：自带 main，不链接 test/test_main.cpp，不依赖 doctest ----
add_executable(test-sp-type-generator ${SP_TYPE_ROOT}/test/test_sp_type_generator.cpp)
target_link_libraries(test-sp-type-generator PRIVATE sp-type-lib)
if(MSVC)
    target_compile_options(test-sp-type-generator PRIVATE /bigobj /FS)
endif()

add_test(NAME test-sp-type-generator COMMAND test-sp-type-generator)

# ============================================================
# T3：CLI（sp-type 可执行文件 + CLI 测试）
# 只在文件末尾追加，不改动上面的 T1/T2/T5 定义。
#
# 命令实现与 main() 都在 src/main.cpp：测试用 SP_TYPE_CLI_NO_MAIN 关掉 main()，
# 与可执行文件共用同一份实现，避免把命令逻辑复制一遍。
# 依赖 sp-type-allocator 即可间接拿到登记表(T1)与生成器(T5)。
# ============================================================
add_executable(sp-type src/main.cpp)
target_link_libraries(sp-type PRIVATE sp-type-core)
target_include_directories(sp-type PRIVATE ${SP_TYPE_ROOT}/include)
if(MSVC)
    target_compile_options(sp-type PRIVATE /bigobj /FS /utf-8)
endif()

# ---- 测试：自带 main，不链接 test/test_main.cpp，不依赖 doctest ----
add_executable(test-sp-type-cli ${SP_TYPE_ROOT}/test/test_sp_type_cli.cpp src/main.cpp)
target_link_libraries(test-sp-type-cli PRIVATE sp-type-core)
target_include_directories(test-sp-type-cli PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-cli PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-cli PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-cli COMMAND test-sp-type-cli)

# ============================================================
# T4：字段与版本命令（version_store + 测试）
# 只在文件末尾追加，不改动上面的 T1/T2/T3/T5 定义。
# version_store.cpp 归入 sp-type-lib（main.cpp 与测试共用）；
# 测试复用 test-sp-type-cli 的做法：链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()。
# ============================================================
target_sources(sp-type-lib PRIVATE src/version_store.cpp)

# ---- 测试：自带 main，不链接 test/test_main.cpp，不依赖 doctest ----
add_executable(test-sp-type-field-version
    ${SP_TYPE_ROOT}/test/test_sp_type_field_version.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-field-version PRIVATE sp-type-core)
target_include_directories(test-sp-type-field-version PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-field-version PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-field-version PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-field-version COMMAND test-sp-type-field-version)

# ============================================================
# T-11：Core 层单元测试（T-10 的遗留项）
#
# 为什么单独一个测试：CLI 测试走的是「不带期望指纹」的提交路径，因此
# preview 不落盘 / fingerprint 随内容变化 / 过期指纹被拒 / 校验规则同源
# 这四条从来没有被直接断言过。本测试只依赖 Core + Registry + Model 的公开 API，
# 不链接 src/main.cpp（不需要 SP_TYPE_CLI_NO_MAIN），也不引入 test/ 到 include 路径。
# 只追加在文件末尾，不改动上面的任何 target 定义。
# ============================================================
add_executable(test-sp-type-core ${SP_TYPE_ROOT}/test/test_sp_type_core.cpp)
target_link_libraries(test-sp-type-core PRIVATE sp-type-core)
target_include_directories(test-sp-type-core PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-core PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(test-sp-type-core PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-core COMMAND test-sp-type-core)

# ============================================================
# T-12：v1 -> v2 登记文件批量迁移（migrate / migrate --dry-run）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()，与可执行文件共用实现。
# ============================================================
add_executable(test-sp-type-migrate
    ${SP_TYPE_ROOT}/test/test_sp_type_migrate.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-migrate PRIVATE sp-type-core)
target_include_directories(test-sp-type-migrate PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-migrate PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-migrate PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-migrate COMMAND test-sp-type-migrate)
# ============================================================
# T-13：原子写 + 跨进程写锁（io_util.cpp + 单元测试）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试自带 main，不链接 test/test_main.cpp，不依赖 doctest。
# 覆盖：原子写成功/自检失败保留原文件/ExactBytes/rename 失败/锁超时。
# ============================================================
add_executable(test-sp-type-atomic-io ${SP_TYPE_ROOT}/test/test_sp_type_atomic_io.cpp)
target_link_libraries(test-sp-type-atomic-io PRIVATE sp-type-lib)
target_include_directories(test-sp-type-atomic-io PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-atomic-io PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(test-sp-type-atomic-io PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-atomic-io COMMAND test-sp-type-atomic-io)

# io_util（原子写 + 文件锁）归入 sp-type-lib：五处写点都在它的依赖链上
# （registry / core / version_store / allocator_local / generator 均链接本库）。
target_sources(sp-type-lib PRIVATE src/io_util.cpp)
# ============================================================
# T-20：保护策略模型 + 存储（protect set / protect show）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()，与可执行文件共用实现。
# ============================================================
add_executable(test-sp-type-protection
    ${SP_TYPE_ROOT}/test/test_sp_type_protection.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-protection PRIVATE sp-type-core)
target_include_directories(test-sp-type-protection PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-protection PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-protection PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-protection COMMAND test-sp-type-protection)

# ============================================================
# T-21 / T-22：保护策略执行判定（六类绕过负向矩阵）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()，与可执行文件共用实现。
# ============================================================
target_sources(sp-type-lib PRIVATE src/protection.cpp)

add_executable(test-sp-type-protection-enforce
    ${SP_TYPE_ROOT}/test/test_sp_type_protection_enforce.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-protection-enforce PRIVATE sp-type-core)
target_include_directories(test-sp-type-protection-enforce PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-protection-enforce PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-protection-enforce PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-protection-enforce COMMAND test-sp-type-protection-enforce)

# ============================================================
# T-30：全局 --json + 结构化错误码（JSON 摘要 / 错误 / check --json）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()，与可执行文件共用实现。
# ============================================================
add_executable(test-sp-type-json
    ${SP_TYPE_ROOT}/test/test_sp_type_json.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-json PRIVATE sp-type-core)
target_include_directories(test-sp-type-json PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-json PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-json PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-json COMMAND test-sp-type-json)

# ============================================================
# T-31：写命令 --dry-run（preview 不落盘）
# 只追加在文件末尾，不改动上面的任何 target 定义。
# 测试链接 src/main.cpp 并用 SP_TYPE_CLI_NO_MAIN 关掉 main()，与可执行文件共用实现。
# ============================================================
add_executable(test-sp-type-dry-run
    ${SP_TYPE_ROOT}/test/test_sp_type_dry_run.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-dry-run PRIVATE sp-type-core)
target_include_directories(test-sp-type-dry-run PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-dry-run PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-dry-run PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-dry-run COMMAND test-sp-type-dry-run)
# ============================================================
# T-50 / B1：描述符生成（descriptor.cpp）+ export-meta / check 集成
# 复用 sp-migrate 的存档格式（sp-migrate-lib），不复制格式定义。
# 根 CMake 中 tools/sp-migrate 先于 tools/sp-type 加入，target 已存在。
# 只追加在文件末尾，不改动上面的任何 target 定义。
# ============================================================
target_sources(sp-type-lib PRIVATE src/descriptor.cpp)
target_link_libraries(sp-type-lib PUBLIC sp-migrate-lib)

add_executable(test-sp-type-descriptor
    ${SP_TYPE_ROOT}/test/test_sp_type_descriptor.cpp
    src/main.cpp)
target_link_libraries(test-sp-type-descriptor PRIVATE sp-type-core)
target_include_directories(test-sp-type-descriptor PRIVATE ${SP_TYPE_ROOT}/include)
target_compile_definitions(test-sp-type-descriptor PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(test-sp-type-descriptor PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-descriptor COMMAND test-sp-type-descriptor)