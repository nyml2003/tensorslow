# 生成器必须在 project() 之前由命令行决定（cmake -G Ninja ...），
# 在这里 set(CMAKE_GENERATOR ...) 是无效的，所以只做检查。
if (NOT CMAKE_GENERATOR MATCHES "Ninja")
    message(WARNING
            "推荐使用 Ninja 生成器：cmake -G Ninja ..\n"
            "Nix devShell 里已经提供 ninja（nix develop 后直接用 tools/build.py 即可）。")
endif ()
