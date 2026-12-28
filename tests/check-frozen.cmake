# The frozen code of the score must stay as it is, byte by byte, for as long as
# its scale is in use (docs/SCORE.md). A new scale (kScoreScale) comes with new
# sums here.
#
#   cmake -DDIR=src/core/score -P tests/check-frozen.cmake
set(scale 0.1)
set(x86-64-v3.s f29a9512a014db64127bc5e8952d506931b33b64d812fc3464465bff355108f4)
set(x86-64-v1.s 604f736172afc24b430566963de7654a653fc7d0f507a6b6d5efe5e5bdb95425)
set(aarch64.s 5990388a284c1958b5bcf00ed30f6bf03f85e934bc21f76160d6424a36294246)

foreach(name x86-64-v3.s x86-64-v1.s aarch64.s)
    file(SHA256 "${DIR}/${name}" sum)
    if(NOT sum STREQUAL "${${name}}")
        message(FATAL_ERROR "${name} is not the frozen code of scale ${scale}: ${sum}")
    endif()
endforeach()
file(STRINGS "${DIR}/../Score.h" line REGEX "kScoreScale = ")
if(NOT line MATCHES "\"${scale}\"")
    message(FATAL_ERROR "the sums here are those of scale ${scale}, not of ${line}")
endif()
