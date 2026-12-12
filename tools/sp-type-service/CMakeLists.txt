# ============================================================
# sp-type-service — 可选 ID 分配服务（计划 §6.2，T7）
#
# 只在多人 / 多 Agent 并发新增类型时才需要部署。
# 服务只做原子分配 typeId，不保存类型定义、不生成代码。
#
# 由根 CMakeLists 在 if(BUILD_TOOLS) 内 add_subdirectory 纳入。
# ============================================================

get_filename_component(SP_TYPE_SERVICE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
get_filename_component(SP_TYPE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sp-type" ABSOLUTE)

# ---- 分配核心（加锁 + 追加日志持久化），HTTP 层与测试共用 ----
add_library(sp-type-service-core STATIC src/allocator.cpp)
target_include_directories(sp-type-service-core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SP_TYPE_DIR}/include
    ${SP_TYPE_SERVICE_ROOT}/include)
target_compile_definitions(sp-type-service-core PUBLIC NOMINMAX)
if(MSVC)
    target_compile_options(sp-type-service-core PRIVATE /bigobj /FS)
endif()

# ---- HTTP 服务可执行文件 ----
add_executable(sp-type-service src/main.cpp)
target_link_libraries(sp-type-service PRIVATE sp-type-service-core)
if(WIN32)
    target_link_libraries(sp-type-service PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(sp-type-service PRIVATE /bigobj /FS)
endif()

# ---- 测试：自带 main，不链接 test/test_main.cpp，不依赖 doctest ----
add_executable(test-sp-type-service ${SP_TYPE_SERVICE_ROOT}/test/test_sp_type_service.cpp)
target_link_libraries(test-sp-type-service PRIVATE sp-type-service-core)
if(MSVC)
    target_compile_options(test-sp-type-service PRIVATE /bigobj /FS)
endif()

add_test(NAME test-sp-type-service COMMAND test-sp-type-service)
