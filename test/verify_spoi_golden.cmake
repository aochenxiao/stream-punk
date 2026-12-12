# verify_spoi_golden.cmake — SPOI 生成物黄金文件回归
#
# 用法：
#   cmake -DSP_GEN=<sp-gen 可执行文件> -DSRC_DIR=<源码根> -DOUT_DIR=<临时输出目录> -P verify_spoi_golden.cmake
#
# 用固定元数据（test/golden/spoi/meta.bin）运行全部 14 个生成目标，
# 与 test/golden/spoi/ 下的基准文件逐字节比较。
# 任何生成器改动导致输出漂移，这里都会失败——这是表驱动重构的回归保护网。

if(NOT DEFINED SP_GEN OR NOT DEFINED SRC_DIR OR NOT DEFINED OUT_DIR)
    message(FATAL_ERROR "[golden] 需要 -DSP_GEN / -DSRC_DIR / -DOUT_DIR")
endif()

set(GOLDEN_DIR "${SRC_DIR}/test/golden/spoi")
set(META "${GOLDEN_DIR}/meta.bin")

if(NOT EXISTS "${SP_GEN}")
    message(FATAL_ERROR "[golden] 找不到 sp-gen: ${SP_GEN}")
endif()
if(NOT EXISTS "${META}")
    message(FATAL_ERROR "[golden] 找不到元数据: ${META}")
endif()

file(MAKE_DIRECTORY "${OUT_DIR}")

set(TARGETS
    spoi-ts
    spoi-js
    spoi-py
    spoi-java
    spoi-go
    spoi-rust
    spoi-kotlin
    spoi-ts-accessor
    spoi-js-accessor
    spoi-py-accessor
    spoi-java-accessor
    spoi-go-accessor
    spoi-rust-accessor
    spoi-kotlin-accessor
)

foreach(target IN LISTS TARGETS)
    set(generated "${OUT_DIR}/${target}.txt")
    set(golden "${GOLDEN_DIR}/${target}.txt")

    if(NOT EXISTS "${golden}")
        message(FATAL_ERROR "[golden] 缺少基准文件: ${golden}")
    endif()

    execute_process(
        COMMAND "${SP_GEN}" -t "${target}" -m "${META}" -p "${generated}"
        RESULT_VARIABLE gen_result
        OUTPUT_VARIABLE gen_stdout
        ERROR_VARIABLE gen_stderr
    )
    if(NOT gen_result EQUAL 0)
        message(FATAL_ERROR "[golden] ${target} 生成失败 (${gen_result}): ${gen_stderr}")
    endif()

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E compare_files "${generated}" "${golden}"
        RESULT_VARIABLE cmp_result
    )
    if(NOT cmp_result EQUAL 0)
        message(FATAL_ERROR
            "[golden] ${target} 输出与基准不一致。\n"
            "  实际: ${generated}\n"
            "  基准: ${golden}\n"
            "  若确认是预期变更，请更新 test/golden/spoi/${target}.txt。")
    endif()
endforeach()

message(STATUS "[golden] 14 个 SPOI 生成物与基准一致")
