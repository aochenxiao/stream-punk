# ============================================================
# sp-type-gui — T-40 只读 Web GUI（身份 + 策略）
#
# 只监听 127.0.0.1，纯函数 HTTP 路由 + 手写 socket，无任何写路径。
# 由根 CMakeLists 在 if(BUILD_TOOLS) 内 add_subdirectory 纳入。
# ============================================================

get_filename_component(SP_TYPE_GUI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
get_filename_component(SP_TYPE_GUI_SP_TYPE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sp-type" ABSOLUTE)

# ---- 纯函数路由库：socket 层与测试共用 ----
# T-41：把 CLI 实现（src/main.cpp）编进本库并定义 SP_TYPE_CLI_NO_MAIN，
# 让写接口可以直接调用 sp_type::run_cli()（同一套保护/锁/审批/签署语义），
# 同时不产生第二个 main()。
add_library(sp-type-gui-lib STATIC
    src/api.cpp
    src/write_api.cpp
    ${SP_TYPE_GUI_SP_TYPE_DIR}/src/main.cpp)
target_include_directories(sp-type-gui-lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SP_TYPE_GUI_SP_TYPE_DIR}/include
    ${SP_TYPE_GUI_ROOT}/include)
target_link_libraries(sp-type-gui-lib PUBLIC sp-type-core)
target_compile_definitions(sp-type-gui-lib PUBLIC NOMINMAX)
target_compile_definitions(sp-type-gui-lib PRIVATE SP_TYPE_CLI_NO_MAIN)
if(MSVC)
    target_compile_options(sp-type-gui-lib PRIVATE /bigobj /FS /utf-8)
endif()

# ---- 可执行文件：手写 socket 层 ----
add_executable(sp-type-gui src/main.cpp src/web_index.hpp src/http_server.hpp)
target_link_libraries(sp-type-gui PRIVATE sp-type-gui-lib)
if(WIN32)
    # ws2_32: 手写 socket；ole32: 系统「选择文件夹/文件」对话框（IFileOpenDialog）
    target_link_libraries(sp-type-gui PRIVATE ws2_32 ole32)
endif()
if(MSVC)
    target_compile_options(sp-type-gui PRIVATE /bigobj /FS /utf-8)
endif()

# ---- 测试：自带 main；run_cli 由 sp-type-gui-lib 提供（不再重复编译 main.cpp） ----
add_executable(test-sp-type-gui
    ${SP_TYPE_GUI_ROOT}/test/test_sp_type_gui.cpp)
target_link_libraries(test-sp-type-gui PRIVATE sp-type-gui-lib)
target_include_directories(test-sp-type-gui PRIVATE ${SP_TYPE_GUI_SP_TYPE_DIR}/include)
target_compile_definitions(test-sp-type-gui PRIVATE
    NOMINMAX
    "SP_TYPE_REPO_ROOT=\"${SP_TYPE_GUI_ROOT}\"")
if(MSVC)
    target_compile_options(test-sp-type-gui PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-gui COMMAND test-sp-type-gui)

# ---- T-41：写接口契约测试（JSON → argv → run_cli，含安全矩阵与审计） ----
add_executable(test-sp-type-gui-write
    ${SP_TYPE_GUI_ROOT}/test/test_sp_type_gui_write.cpp)
target_link_libraries(test-sp-type-gui-write PRIVATE sp-type-gui-lib)
target_include_directories(test-sp-type-gui-write PRIVATE ${SP_TYPE_GUI_SP_TYPE_DIR}/include)
target_compile_definitions(test-sp-type-gui-write PRIVATE
    NOMINMAX
    "SP_TYPE_REPO_ROOT=\"${SP_TYPE_GUI_ROOT}\"")
if(MSVC)
    target_compile_options(test-sp-type-gui-write PRIVATE /bigobj /FS /utf-8)
endif()

add_test(NAME test-sp-type-gui-write COMMAND test-sp-type-gui-write)
