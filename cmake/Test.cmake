# -------------------------------
# 单元测试（googletest）
#
# Nix 构建沙箱里没有网络，所以必须优先使用包管理器提供的 GTest。
# 找不到时才退回 FetchContent（本地开发方便，但需要联网）。
# -------------------------------
if (TENSORSLOW_BUILD_TESTS)
    find_package(GTest QUIET)
    if (GTest_FOUND)
        message(STATUS "使用系统提供的 googletest: ${GTest_DIR}")
        # 测试脚本里统一链接的是 gtest / gtest_main，这里做一层别名，
        # 这样 test/unittest 下的 8 个 cmake 文件不用改。
        if (NOT TARGET gtest)
            add_library(gtest ALIAS GTest::gtest)
        endif ()
        if (NOT TARGET gtest_main)
            add_library(gtest_main ALIAS GTest::gtest_main)
        endif ()
    else ()
        include(FetchContent)
        message(WARNING "未找到系统 googletest，退回 FetchContent（需要网络）")
        FetchContent_Declare(
                googletest
                GIT_REPOSITORY https://github.com/google/googletest.git
                GIT_TAG release-1.12.1
        )
        FetchContent_MakeAvailable(googletest)
    endif ()

    enable_testing()
    include_directories(${tensorslow_src_dir})
    include(${tensorslow_dir}/test/unittest/Collections/Collections.cmake)
    include(${tensorslow_dir}/test/unittest/Object/Object.cmake)
    include(${tensorslow_dir}/test/unittest/Syntax/Syntax.cmake)
    include(${tensorslow_dir}/test/unittest/Lowering/Lowering.cmake)
else ()
    message(STATUS "TENSORSLOW_BUILD_TESTS=OFF：跳过 googletest 单元测试")
endif ()
