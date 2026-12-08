{
  description = "tensorslow：用 C++ 实现的 Python 子集解释器 / 字节码编译器";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      supportedSystems = [
        "x86_64-linux"
        "aarch64-linux"
        "x86_64-darwin"
        "aarch64-darwin"
      ];

      forAllSystems = f:
        nixpkgs.lib.genAttrs supportedSystems
          (system: f nixpkgs.legacyPackages.${system});

      # -------------------------------
      # 工具链集中在这里：devShell / 构建 / 检查三者共用同一份
      # -------------------------------
      mkToolchain = pkgs: {
        # 想上 modules 时：换成 pkgs.gcc15（或 pkgs.clang_20），
        # 同时把下面 mkPackage 的 cxxStandard 改成 "23"。
        gcc = pkgs.gcc;
        jdk = pkgs.jdk;         # 仅 ANTLR 代码生成需要，改手写 parser 后可删
        python = pkgs.python3;
        gtest = pkgs.gtest;
      };

      # 只把需要的文件拷进 store：排除构建产物、nix 输出、ANTLR 生成物
      mkSrc = pkgs: pkgs.lib.cleanSourceWith {
        src = ./.;
        filter = path: type:
          let
            base = baseNameOf path;
          in
          !(builtins.elem base [
            ".git"
            "build"
            ".direnv"
            ".cache"
            "result"
            "compile_commands.json"
          ])
          && !(nixpkgs.lib.hasPrefix "result-" base)
          && !(nixpkgs.lib.hasInfix "antlr-runtime/generated" path);
      };

      mkPackage = pkgs: pkgs.callPackage ./nix/package.nix {
        src = mkSrc pkgs;
      };
    in
    {
      # nix build / nix run
      packages = forAllSystems (pkgs: {
        default = mkPackage pkgs;
      });

      apps = forAllSystems (pkgs: {
        default = {
          type = "app";
          program = "${mkPackage pkgs}/bin/tensorslow_engine";
        };
      });

      # nix flake check：构建 + 单元测试 + 集成测试
      checks = forAllSystems (pkgs: {
        default = mkPackage pkgs;
      });

      # nix develop
      devShells = forAllSystems (pkgs:
        let
          tk = mkToolchain pkgs;
        in
        {
          default = pkgs.mkShell {
            packages = [
              pkgs.cmake
              pkgs.ninja
              tk.gcc
              tk.jdk
              tk.python
              tk.gtest        # 让 find_package(GTest) 直接命中，不用联网 FetchContent
              pkgs.clang-tools # 仓库自带 .clangd / .clang-tidy / .clang-format
              pkgs.gdb         # 排查崩溃（本项目验证过的几个崩溃点都用得上）
            ];

            # 钉住 nix 提供的编译器，避免 CMake 抓到宿主残留的 /usr/bin/cc
            CC = "${tk.gcc}/bin/gcc";
            CXX = "${tk.gcc}/bin/g++";

            shellHook = ''
              echo "== tensorslow devShell =="
              echo "  compiler : $($CXX --version | head -n 1)"
              echo "  cmake    : $(cmake --version | head -n 1)"
              echo "  java     : $(java -version 2>&1 | head -n 1)"
              echo "  构建     : python3 tools/build.py"
              echo "  测试     : (cd build/Release && ctest) && python3 tools/test.py -r -a"
            '';
          };
        });

      formatter = forAllSystems (pkgs: pkgs.nixfmt-rfc-style);
    };
}
