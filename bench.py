"""
bench.py — сравнение AVL / Red-Black / B-tree по:
  - времени построения индекса
  - времени поиска (одно слово / несколько слов)
"""
import argparse
import json
import subprocess
import sys
import time
from pathlib import Path
BINARY = Path(__file__).parent / ("app.exe" if sys.platform == "win32" else "app")
QUERIES_DEFAULT = ["python", "list sort", "memory leak c", "async await", "segmentation fault"]


def run(cmd: list[str]) -> tuple[float, str, str]:
    t0 = time.monotonic()
    p = subprocess.run(cmd, capture_output=True, text=True)
    return time.monotonic() - t0, p.stdout, p.stderr


def bench_index(tree_type: str, data: Path, idx: Path) -> float:
    wall, _, err = run([str(BINARY), "index", f"--type={tree_type}",
                        f"--data={data}", f"--index={idx}"])
    if err:
        last = [l for l in err.strip().splitlines() if l][-1] if err.strip() else ""
        print(f"    {last}", file=sys.stderr)
    return wall


def bench_search(tree_type: str, idx: Path, query: str) -> tuple[float, int]:
    wall, stdout, _ = run([str(BINARY), "search", f"--type={tree_type}",
                           f"--index={idx}", "--json", query])
    try:
        data = json.loads(stdout)
        idx_ms = data.get("time_ms", wall * 1000)
        total  = data.get("total", 0)
    except Exception:
        idx_ms = wall * 1000
        total  = 0
    return idx_ms, total


def format_table(rows: list[list], headers: list[str]) -> str:
    widths = [max(len(str(r[i])) for r in [headers] + rows) for i in range(len(headers))]
    sep = "+-" + "-+-".join("-" * w for w in widths) + "-+"
    fmt = "| " + " | ".join(f"{{:<{w}}}" for w in widths) + " |"
    lines = [sep, fmt.format(*headers), sep]
    for row in rows:
        lines.append(fmt.format(*[str(x) for x in row]))
    lines.append(sep)
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data",    default="data/processed/docs.jsonl", type=Path)
    parser.add_argument("--queries", nargs="+", default=QUERIES_DEFAULT)
    parser.add_argument("--plot",    action="store_true")
    args = parser.parse_args()

    if not BINARY.exists():
        print(f"Binary not found: {BINARY}. Run `make app` first.", file=sys.stderr)
        sys.exit(1)
    if not args.data.exists():
        print(f"Data not found: {args.data}. Run preprocess.py first.", file=sys.stderr)
        sys.exit(1)

    types   = ["avl", "rb", "btree"]
    tmp_dir = Path("data/bench_tmp")
    tmp_dir.mkdir(parents=True, exist_ok=True)
    idx_paths = {t: tmp_dir / f"idx_{t}.txt" for t in types}

    print("\n" + "=" * 60)
    print("  INDEXING BENCHMARK")
    print("=" * 60)
    index_times: dict[str, float] = {}
    for t in types:
        print(f"  Building {t:6s} index ...", end=" ", flush=True)
        w = bench_index(t, args.data, idx_paths[t])
        index_times[t] = w
        print(f"{w:.3f}s")

    rows = [[t, f"{index_times[t]:.3f}s",
             f"{index_times[t]/index_times['avl']*100:.0f}%"] for t in types]
    print("\n" + format_table(rows, ["tree", "time", "vs AVL"]))
    print("\n" + "=" * 60)
    print("  SEARCH BENCHMARK")
    print("=" * 60)

    search_rows = []
    search_data: dict[str, dict[str, float]] = {t: {} for t in types}

    for q in args.queries:
        print(f"\n  Query: \"{q}\"")
        for t in types:
            ms, total = bench_search(t, idx_paths[t], q)
            search_data[t][q] = ms
            print(f"    {t:6s}: {ms:7.2f} ms  ({total} docs)")
        row_avl = search_data["avl"][q]
        search_rows.append([
            f'"{q}"',
            f"{search_data['avl'][q]:.2f}ms",
            f"{search_data['rb'][q]:.2f}ms",
            f"{search_data['btree'][q]:.2f}ms",
        ])

    print("\n" + format_table(search_rows, ["query", "avl", "rb", "btree"]))

    if args.plot:
        try:
            import matplotlib.pyplot as plt
            import numpy as np

            fig, axes = plt.subplots(1, 2, figsize=(14, 5))
            fig.suptitle("Search Index Benchmark: AVL vs RB-tree vs B-tree", fontsize=14)
            ax = axes[0]
            bars = ax.bar(types, [index_times[t] for t in types],
                          color=["#4e79a7", "#f28e2b", "#59a14f"])
            ax.set_title("Index Build Time (s)")
            ax.set_ylabel("seconds")
            for bar in bars:
                ax.text(bar.get_x() + bar.get_width() / 2,
                        bar.get_height() + 0.01,
                        f"{bar.get_height():.2f}s", ha="center", fontsize=9)
            ax2 = axes[1]
            x   = np.arange(len(args.queries))
            w   = 0.25
            colors = ["#ff68d2", "#41ffd3", "#78e837"]
            for i, t in enumerate(types):
                vals = [search_data[t][q] for q in args.queries]
                ax2.bar(x + i * w, vals, w, label=t, color=colors[i])
            ax2.set_xticks(x + w)
            ax2.set_xticklabels([f'"{q[:15]}"' for q in args.queries],
                                rotation=20, ha="right", fontsize=8)
            ax2.set_title("Search Time per Query (ms)")
            ax2.set_ylabel("milliseconds")
            ax2.legend()

            plt.tight_layout()
            out = Path("data/bench_results.png")
            plt.savefig(out, dpi=150)
            print(f"\n  Plot saved to {out}")
            plt.show()
        except ImportError:
            print("\n  matplotlib not installed, skipping plot. Run: pip install matplotlib numpy")

    print("\nDone.")


if __name__ == "__main__":
    main()