# libFuzzer targets for the parsers that read data from outside the app:
# HTTP requests from the network, the helper's request lines, binary blobs
# from devices (EDID, SPD, SMART, EFI, wtmp, netlink), text from /sys, /proc
# and /etc, and the debug files and scores of other people. Clang only; built by
# the audit workflow, not by default.
#
#   cmake -S . -B build-fuzz -DCMAKE_CXX_COMPILER=clang++ -DLHWMON_BUILD_APP=OFF \
#         -DBUILD_TESTING=OFF -DLHWMON_BUILD_FUZZERS=ON
#   build-fuzz/fuzz/fuzz_http -max_total_time=60
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "LHWMON_BUILD_FUZZERS needs clang (libFuzzer)")
endif()

set(LHWMON_FUZZ_FLAGS -fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
target_compile_options(lhwcore PRIVATE ${LHWMON_FUZZ_FLAGS})
target_link_options(lhwcore PUBLIC -fsanitize=address,undefined)

foreach(target fuzz_http fuzz_helper fuzz_binary fuzz_text fuzz_debugfile fuzz_score)
    add_executable(${target} ${target}.cpp)
    target_compile_options(${target} PRIVATE ${LHWMON_FUZZ_FLAGS})
    target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
    target_link_libraries(${target} PRIVATE lhwcore)
endforeach()
