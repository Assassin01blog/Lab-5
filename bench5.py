#!/usr/bin/env python3
"""
bench5.py — замеры Р5: время поиска и построения от K.
Читает stderr (строки «Построение бора», «Поиск сигнатур»),
7 повторов, медиана + IQR.
"""
import subprocess, re, statistics, sys
from pathlib import Path

SOLUTION = "solution.exe"
SEED = 734704
SIZE = 200000
KS = [500, 1000, 2000, 4000, 8000, 16000]
METHODS = ["naive", "ac"]          # добавь "kmp" для повышенного
REPEATS = 7
TIMEOUT = 300
OUT_TMP = Path("_bench5_tmp.out")

RE_READ   = re.compile(r"Чтение и разбор:\s+([\d.]+)\s*мс")
RE_BUILD  = re.compile(r"Построение[^:]*:\s+([\d.]+)\s*мс")
RE_SEARCH = re.compile(r"Поиск сигнатур:\s+([\d.]+)\s*мс")


def gen_input(k: int, path: Path):
    """Сгенерировать вход через --gen, если его ещё нет."""
    if path.exists() and path.stat().st_size > 0:
        return True
    r = subprocess.run(
        [SOLUTION, "--gen", str(k), "--seed", str(SEED),
         "--size", str(SIZE), str(path)],
        capture_output=True, text=True, encoding="utf-8", errors="replace",
    )
    if r.returncode != 0:
        print(f"  gen упал на K={k}: {r.stderr[:200]}")
        return False
    return path.exists()


def run_once(method: str, inp: Path):
    try:
        r = subprocess.run(
            [SOLUTION, "--method", method, str(inp), str(OUT_TMP)],
            capture_output=True, text=True, timeout=TIMEOUT,
            encoding="utf-8", errors="replace",
        )
    except subprocess.TimeoutExpired:
        return None
    if r.returncode != 0:
        return None
    m_b = RE_BUILD.search(r.stderr)
    m_s = RE_SEARCH.search(r.stderr)
    build = float(m_b.group(1)) if m_b else 0.0
    search = float(m_s.group(1)) if m_s else None
    return (build, search)


def stats(vals):
    vals = [v for v in vals if v is not None]
    if not vals:
        return None, None
    med = statistics.median(vals)
    if len(vals) >= 4:
        q = statistics.quantiles(vals, n=4)
        iqr = q[2] - q[0]
    else:
        iqr = 0.0
    return med, iqr


def main():
    print(f"{'K':>7} {'method':>7} {'build med':>10} {'build IQR':>10} "
          f"{'search med':>10} {'search IQR':>10}")
    for k in KS:
        inp = Path(f"bench_k{k}.in")
        if not gen_input(k, inp):
            print(f"{k:>7} НЕ СГЕНЕРИРОВАН: {inp}")
            continue
        for method in METHODS:
            builds, searches = [], []
            for _ in range(REPEATS):
                res = run_once(method, inp)
                if res is None:
                    continue
                b, s = res
                builds.append(b); searches.append(s)
            bmed, biqr = stats(builds)
            smed, siqr = stats(searches)
            if smed is None:
                print(f"{k:>7} {method:>7} FAIL")
            else:
                print(f"{k:>7} {method:>7} {bmed:>10.3f} {biqr:>10.3f} "
                      f"{smed:>10.3f} {siqr:>10.3f}")


if __name__ == "__main__":
    main()