# ============================================================
# sp-migrate — StreamPunk 数据版本演进：一次性编译的转换工具 + 静态库
#
# 两种用法：
#   1) 独立构建：
#        cmake -S tools/sp-migrate -B build/sp-migrate -DBUILD_SP_MIGRATE_DEMO=ON
#        cmake --build build/sp-migrate --config Release
#   2) 由根 CMakeLists add_subdirectory(tools/sp-migrate) 纳入（在 BUILD_TOOLS 内）
#
# 交付物：
#   sp-migrate         可执行文件（CLI：list / preview / convert / info）
#   sp-migrate-lib     静态库（include/sp_migrate/*.hpp + lib，用户链接即可调用）
# ============================================================
cmake_minimum_required(VERSION 3.16)
project(sp-migrate LANGUAGES CXX)

get_filename_component(SP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_SP_MIGRATE_DEMO "Build sp-migrate demo executables" OFF)

# 源文件为 UTF-8（含中文注释），MSVC 默认按本地代码页解析会破坏字面量与注释
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ---- 静态库：转换核心（只编译一次） ----
add_library(sp-migrate-lib STATIC src/sp_migrate_impl.cpp)
target_include_directories(sp-migrate-lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/stub
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SP_ROOT}/include)
target_compile_definitions(sp-migrate-lib PUBLIC NOMINMAX)
if(MSVC)
    target_compile_options(sp-migrate-lib PRIVATE /bigobj /FS)
endif()

# ---- 可执行文件：CLI ----
add_executable(sp-migrate src/main.cpp)
target_include_directories(sp-migrate PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/stub
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SP_ROOT}/include)
target_link_libraries(sp-migrate PRIVATE sp-migrate-lib)
target_compile_definitions(sp-migrate PRIVATE NOMINMAX)
if(MSVC)
    target_compile_options(sp-migrate PRIVATE /bigobj /FS)
endif()

# ---- demo（验证业务侧导出 + 用户侧 lib 调用） ----
if(BUILD_SP_MIGRATE_DEMO)
    add_executable(sp-migrate-demo-export demo/demo_export.cpp)
    target_include_directories(sp-migrate-demo-export PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/demo
        ${CMAKE_CURRENT_SOURCE_DIR}/stub
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${SP_ROOT}/include)
    target_link_libraries(sp-migrate-demo-export PRIVATE sp-migrate-lib)
    target_compile_definitions(sp-migrate-demo-export PRIVATE NOMINMAX)
    if(MSVC)
        target_compile_options(sp-migrate-demo-export PRIVATE /bigobj /FS)
    endif()

    add_executable(sp-migrate-demo-use demo/demo_use_lib.cpp)
    target_include_directories(sp-migrate-demo-use PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(sp-migrate-demo-use PRIVATE sp-migrate-lib)
    target_compile_definitions(sp-migrate-demo-use PRIVATE NOMINMAX)

    add_executable(sp-migrate-demo-verify demo/demo_verify.cpp)
    target_include_directories(sp-migrate-demo-verify PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/demo
        ${CMAKE_CURRENT_SOURCE_DIR}/stub
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${SP_ROOT}/include)
    target_link_libraries(sp-migrate-demo-verify PRIVATE sp-migrate-lib)
    target_compile_definitions(sp-migrate-demo-verify PRIVATE NOMINMAX)
    if(MSVC)
        target_compile_options(sp-migrate-demo-verify PRIVATE /bigobj /FS)
    endif()
endif()

# ---- 安装：lib + include（用户 install 到自己的项目） ----
include(GNUInstallDirs)
install(TARGETS sp-migrate-lib sp-migrate
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
