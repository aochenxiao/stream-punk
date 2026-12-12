# verify_stream_punk_install.cmake — 校验安装/导出产物
#
# 用法：
#   cmake -DBINARY_DIR=<构建目录> -DPREFIX=<安装前缀> -DCONFIG=<Debug|Release> \
#         -DEXE_SUFFIX=<.exe 或空> -P verify_stream_punk_install.cmake

if(NOT DEFINED BINARY_DIR OR NOT DEFINED PREFIX)
    message(FATAL_ERROR "[install] 需要 -DBINARY_DIR / -DPREFIX")
endif()

file(REMOVE_RECURSE "${PREFIX}")

execute_process(
    COMMAND "${CMAKE_COMMAND}" --install "${BINARY_DIR}" --prefix "${PREFIX}" --config "${CONFIG}"
    RESULT_VARIABLE install_result
    OUTPUT_VARIABLE install_stdout
    ERROR_VARIABLE install_stderr
)
if(NOT install_result EQUAL 0)
    message(FATAL_ERROR "[install] cmake --install 失败 (${install_result}):\n${install_stderr}${install_stdout}")
endif()

set(EXPECTED_FILES
    "include/stream-punk/StreamPunk.hpp"
    "lib/cmake/stream-punk/stream-punk-config.cmake"
    "lib/cmake/stream-punk/stream-punk-config-version.cmake"
    "lib/cmake/stream-punk/stream-punkTargets.cmake"
    "share/stream-punk/runtimes/ts/stream-punk.ts"
    "bin/sp-gen${EXE_SUFFIX}"
)

foreach(rel IN LISTS EXPECTED_FILES)
    if(NOT EXISTS "${PREFIX}/${rel}")
        message(FATAL_ERROR "[install] 缺少安装产物: ${rel}")
    endif()
endforeach()

message(STATUS "[install] 安装产物校验通过（${PREFIX}）")
