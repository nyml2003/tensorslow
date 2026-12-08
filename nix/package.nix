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
    python3   # checkPhase 里跑 tools/test_js.py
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

  enableParallelBuilding = true;

  doCheck = true;

  checkPhase = ''
    runHook preCheck
    cd "$NIX_BUILD_TOP/source/build"
    ${lib.optionalString withTests "ctest --output-on-failure"}
    # 语料测试要在源码根目录跑（里面有 test/js 等相对路径）
    cd "$NIX_BUILD_TOP/source"
    TS_ENGINE="$NIX_BUILD_TOP/source/build/tensorslow_engine" python3 tools/test_js.py
    runHook postCheck
  '';

  # 项目里没有 install 规则，这里手工装可执行文件
  installPhase = ''
    runHook preInstall
    mkdir -p $out/bin
    for exe in tensorslow_interpreter tensorslow_engine; do
      install -Dm755 "build/$exe" "$out/bin/$exe"
    done
    runHook postInstall
  '';

  meta = {
    description = "用 C++ 实现的类 JS 语言解释器 / 字节码编译器";
    homepage = "https://github.com/nyml2003/tensorslow";
    license = lib.licenses.mit;
    platforms = lib.platforms.unix;
    mainProgram = "tensorslow_engine";
  };
})
