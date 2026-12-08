# tensorslow 的 Nix 构建定义
#
# 由 flake.nix 通过 callPackage 注入依赖。也可以单独使用：
#   nix-build -E 'with import <nixpkgs> {}; callPackage ./nix/package.nix { src = ./.; }'
#
# 可覆盖参数（用于迁移到 modules / C++26）：
#   cxxStandard = "23"    # 或 "26"
#   withTests   = false   # 不构建 googletest 单测
#   werror      = false   # 关掉 -Werror（换编译器时常见）
{ lib
, stdenv
, cmake
, ninja
, jdk
, python3
, gtest
, src
, cxxStandard ? "20"
, withTests ? true
, werror ? true
}:

stdenv.mkDerivation (finalAttrs: {
  pname = "tensorslow";
  version = "0.1.0";

  inherit src;

  nativeBuildInputs = [
    cmake
    ninja
    jdk       # configure 阶段用 java -jar 生成 ANTLR 分析器
    python3   # checkPhase 里跑 tools/test.py
  ];

  buildInputs = lib.optionals withTests [ gtest ];

  # 注意：nixpkgs 的 CMake 钩子固定把构建树放在 ./build，
  # 所以下面 check/install 阶段都按 build/ 取产物，而不是 build/Release/。

  cmakeFlags = [
    "-DCMAKE_BUILD_TYPE=Release"
    "-DTENSORSLOW_CXX_STANDARD=${cxxStandard}"
    "-DTENSORSLOW_BUILD_TESTS=${if withTests then "ON" else "OFF"}"
    "-DTENSORSLOW_WERROR=${if werror then "ON" else "OFF"}"
  ];

  # Nix 沙箱里 HOME=/homeless-shelter 不可写，JVM 在这一步会出问题
  preConfigure = ''
    export HOME=$TMPDIR
  '';

  enableParallelBuilding = true;

  doCheck = true;

  checkPhase = ''
    runHook preCheck
    cd "$NIX_BUILD_TOP/source/build"
    ${lib.optionalString withTests "ctest --output-on-failure"}
    # 集成测试要在源码根目录跑（里面有 test/base 等相对路径），
    # 产物目录通过 TS_BIN_DIR 指过去
    cd "$NIX_BUILD_TOP/source"
    TS_BIN_DIR="$NIX_BUILD_TOP/source/build" python3 tools/test.py -r -a
    # 类 JS 语料（走新前端，不经过 ANTLR）
    TS_ENGINE="$NIX_BUILD_TOP/source/build/tensorslow_engine" python3 tools/test_js.py
    runHook postCheck
  '';

  # 项目里没有 install 规则，这里手工装三个可执行文件
  installPhase = ''
    runHook preInstall
    mkdir -p $out/bin
    for exe in tensorslow_compiler tensorslow_interpreter tensorslow_engine; do
      install -Dm755 "build/$exe" "$out/bin/$exe"
    done
    runHook postInstall
  '';

  meta = {
    description = "用 C++ 实现的 Python 子集解释器 / 字节码编译器";
    homepage = "https://github.com/nyml2003/tensorslow";
    license = lib.licenses.mit;
    platforms = lib.platforms.unix;
    mainProgram = "tensorslow_engine";
  };
})
