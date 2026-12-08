#!/usr/bin/env python3
"""tensorslow vs CPython（可选 numpy）的基准对比。

用法: python3 bench/run.py [--numpy]
"""
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE = os.environ.get("TS_ENGINE", os.path.join(ROOT, "build/Release/tensorslow_engine"))
CASES = ["fib", "loop", "matmul"]
REPEAT = 3


def run_once(cmd):
    start = time.perf_counter()
    result = subprocess.run(cmd, capture_output=True, text=True)
    elapsed = time.perf_counter() - start
    if result.returncode != 0:
        return None, (result.stderr or result.stdout).strip()[:160]
    return elapsed, result.stdout.strip()


def best(cmd):
    times = []
    out = ""
    for _ in range(REPEAT):
        elapsed, out = run_once(cmd)
        if elapsed is None:
            return None, out
        times.append(elapsed)
    return min(times), out


def main():
    if not os.path.exists(ENGINE):
        print(f"找不到引擎: {ENGINE}")
        return 1
    rows = []
    for case in CASES:
        js = os.path.join(ROOT, f"bench/cases/{case}.js")
        py = os.path.join(ROOT, f"bench/cases/{case}.py")
        ours, ours_out = best([ENGINE, "--file=" + js, "--interpret"])
        cpython, py_out = best([sys.executable, py])
        if ours is None:
            rows.append((case, None, cpython, ours_out))
            continue
        rows.append((case, ours, cpython, None))

    print(f"{'case':10s} {'tensorslow':>12s} {'CPython':>10s} {'倍率':>9s}")
    for case, ours, cpython, err in rows:
        if ours is None or cpython is None:
            ours_text = "FAILED" if ours is None else f"{ours*1000:.1f}ms"
            note = "（未装 numpy，仅记录本实现耗时）" if cpython is None else err
            print(f"{case:10s} {ours_text:>12s} {'n/a':>10s} {'n/a':>9s}  {note}")
            continue
        ratio = ours / cpython if cpython else float("inf")
        print(f"{case:10s} {ours*1000:10.1f}ms {cpython*1000:8.1f}ms {ratio:8.1f}x")
    return 0


if __name__ == "__main__":
    sys.exit(main())
