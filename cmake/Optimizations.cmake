# 针对当前 CPU 的指令集扩展（AVX2/AVX-512 等）。
# 默认关闭以保证 Nix 产物可复现；本机跑基准时用 -DTENSORSLOW_NATIVE=ON 打开。
option(TENSORSLOW_NATIVE "用 -march=native 编译（可复现性会让步于性能）" OFF)
if (TENSORSLOW_NATIVE AND NOT MSVC)
    add_compile_options(-march=native)
    message(STATUS "已启用 -march=native")
endif()

# 链接时间优化
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_result OUTPUT ipo_output)
if (NOT ipo_result)
    message(WARNING "IPO / LTO is not supported: ${ipo_output}")
else()
    message(STATUS "IPO / LTO is supported. Enabling for targets.")
endif()
