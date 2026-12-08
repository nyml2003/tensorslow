# -*- coding: utf-8 -*-
"""类 JS 语料的测试入口。

每个用例是 test/js/<name>/main.js + <name>.expected，
用新前端（--syntax=js）跑出 stdout 后与期望逐行比较。
"""
import os
import subprocess
import sys

TS_ENGINE = os.environ.get("TS_ENGINE", "build/Release/tensorslow_engine")
TEST_ROOT = "test/js"


def main():
    if not os.path.exists(TS_ENGINE):
        print(f"[JS] 找不到引擎: {TS_ENGINE}")
        return 1
    if not os.path.isdir(TEST_ROOT):
        print(f"[JS] 找不到语料目录: {TEST_ROOT}")
        return 1

    cases = sorted(
        name for name in os.listdir(TEST_ROOT)
        if os.path.isdir(os.path.join(TEST_ROOT, name))
    )
    passed = []
    failed = []
    print(f"[JS] 用例总数: {len(cases)}")

    for name in cases:
        case_dir = os.path.join(TEST_ROOT, name)
        source = os.path.join(case_dir, "main.js")
        expected_path = os.path.join(case_dir, f"{name}.expected")
        if not (os.path.exists(source) and os.path.exists(expected_path)):
            failed.append((name, "缺少 main.js 或 .expected"))
            continue

        result = subprocess.run(
            [TS_ENGINE, "--file=" + source, "--interpret", "--syntax=js"],
            capture_output=True, text=True,
        )
        expected = open(expected_path, encoding="utf-8").read()
        if result.returncode != 0:
            failed.append((name, f"退出码 {result.returncode}: "
                                 f"{(result.stderr or result.stdout).strip()[:200]}"))
            print(f"[JS] [FAIL] {name}")
            continue
        if result.stdout != expected:
            failed.append((name, f"输出不匹配\n实际: {result.stdout!r}\n期望: {expected!r}"))
            print(f"[JS] [FAIL] {name}")
            continue
        passed.append(name)
        print(f"[JS] [PASS] {name}")

    total = len(cases)
    rate = round(len(passed) / total * 100, 2) if total else 0.0
    print(f"[JS RESULT] 通过率: {len(passed)} / {total} = {rate}%")
    for name, reason in failed:
        print(f"[JS] {name}: {reason}")
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())
