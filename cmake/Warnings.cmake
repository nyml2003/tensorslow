set(tensorslow_cxx_flags)

# -------------------------------
# 警告集合
#
# 注意：这里只对 tensorslow_common 生效（见 CMakeLists.txt 的 target_compile_options）。
#
# 不同编译器对这些开关的严格程度差别很大，必须分开配置，否则 -Werror 下
# 根本编不过（历史上这套 flag 只在 MSVC 上跑过）：
#   * -Wshadow：GCC 连“构造函数参数与成员同名”也报，Clang 默认不报；
#     用 -Wshadow=local 保留“局部变量互相遮蔽”这类真问题。
#   * -Wnull-dereference：GCC 在 `return size;` 这种语句上都会误报，不可用。
#   * -Wstrict-overflow：Clang 不支持该选项（会直接报 unknown warning option）；
#     GCC 的 =5 级别在 -O3 下噪声极大，用 =2。
# -------------------------------
list(APPEND tensorslow_cxx_flags
        -Wall -Wextra -pedantic -pedantic-errors
        -Wconversion -Wsign-conversion
        -Wdouble-promotion -Wformat=2
        -Wold-style-cast -Woverloaded-virtual -Wunused -Wunreachable-code
        -Wdeprecated -Winvalid-pch -Wstrict-aliasing -Wcast-align
        -Wmissing-declarations
)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    list(APPEND tensorslow_cxx_flags -Wshadow -Wnull-dereference -fcolor-diagnostics)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    # GCC 的 -Wshadow 会把“构造函数参数与成员同名”“lambda 参数与外层参数同名”
    # 全部算作遮蔽，代码里这种写法很多（IfStmt/ForStmt/PyPromise 等），
    # 需要一次专门的重命名清理才能开，这里先不开。
    # -Wnull-dereference 在 GCC 上误报严重（`return size;` 也报），同样不开。
    list(APPEND tensorslow_cxx_flags
            -Wstrict-overflow=2
            -fdiagnostics-color=always
    )
elseif (MSVC)
    # MSVC 不认上面那套 GCC 风格开关，交给 /W4 + /permissive-
    list(APPEND tensorslow_cxx_flags /W4 /permissive- /utf-8)
endif ()

# 把警告当错误（首次在本机跑通时可以先关掉：-DTENSORSLOW_WERROR=OFF）
option(TENSORSLOW_WERROR "把编译警告当作错误" ON)
if (TENSORSLOW_WERROR)
    list(APPEND tensorslow_cxx_flags -Werror)
endif ()

list(APPEND tensorslow_cxx_flags -fstack-protector-strong)

# -O0 下 GCC 会警告 _FORTIFY_SOURCE 需要开启优化
if (CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    list(APPEND tensorslow_cxx_flags -D_FORTIFY_SOURCE=2)
endif ()

# set(CMAKE_CXX_CLANG_TIDY "clang-tidy")

# 生成 compile_commands.json 文件
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_custom_command(
        OUTPUT ${PROJECT_SOURCE_DIR}/compile_commands.json
        COMMAND ${CMAKE_COMMAND} -E copy
        ${CMAKE_BINARY_DIR}/compile_commands.json
        ${PROJECT_SOURCE_DIR}/compile_commands.json
        DEPENDS ${CMAKE_BINARY_DIR}/compile_commands.json
)

add_custom_target(copy_compile_commands
        DEPENDS ${PROJECT_SOURCE_DIR}/compile_commands.json
)
