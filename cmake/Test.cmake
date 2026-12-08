# -------------------------------
# 单元测试
#
# 使用自研的极简测试框架（test/unittest/TestFramework.*），不再依赖 googletest：
# 迁移到 C++ modules 后，任何 header-based 且自带 std 头的第三方库都会与
# `import std;` 冲突，所以测试框架必须由项目自己掌控。
# -------------------------------
if (TENSORSLOW_BUILD_TESTS)
    enable_testing()
    include_directories(${tensorslow_src_dir})

    add_library(tensorslow_testframework STATIC
        ${tensorslow_dir}/test/unittest/TestFramework.cpp
    )
    target_include_directories(tensorslow_testframework PUBLIC
        ${tensorslow_dir}/test/unittest
    )

    include(${tensorslow_dir}/test/unittest/Collections/Collections.cmake)
    include(${tensorslow_dir}/test/unittest/Object/Object.cmake)
    include(${tensorslow_dir}/test/unittest/Syntax/Syntax.cmake)
    include(${tensorslow_dir}/test/unittest/Lowering/Lowering.cmake)
else ()
    message(STATUS "TENSORSLOW_BUILD_TESTS=OFF：跳过单元测试")
endif ()
