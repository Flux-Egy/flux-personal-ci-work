#!/usr/bin/env python3
"""Summarise BGFX_PERF lines from a device log into a small table.

The bgfx backend emits one line per reporting window when
GGC_BGFX_PERF_LOG is enabled in a diagnostic-tools build:

    BGFX_PERF: 12.3s fps=41.2 cpu=18.40ms draws=812 uploads=3 \
        texMem=184320KB transVB=524288 transIB=131072 instSaved=96

Usage:
    bgfx_perf_summary.py generals-stderr.log [more.log ...]
    adb logcat -d | bgfx_perf_summary.py -

Exit code is non-zero when no BGFX_PERF lines are found, so a capture that
never enabled the perf log fails loudly instead of looking like a result.
"""

import re
import statistics
import sys

LINE = re.compile(
    r"BGFX_PERF:\s+(?P<elapsed>[\d.]+)s\s+fps=(?P<fps>[\d.]+)\s+"
    r"cpu=(?P<cpu>[\d.]+)ms\s+"
    r"(?:gpu=(?P<gpu>[-\d.]+)ms\s+waitSub=(?P<waitsub>[-\d.]+)ms\s+"
    r"waitRen=(?P<waitren>[-\d.]+)ms\s+frameP95=(?P<framep95>[\d.]+)ms\s+"
    r"worst=(?P<worst>[\d.]+)ms\s+hitch25=(?P<hitch25>\d+)\s+"
    r"hitch50=(?P<hitch50>\d+)\s+)?"
    r"draws=(?P<draws>\d+)\s+(?:skipped=(?P<skipped>\d+)\s+submits=(?P<submits>\d+)\s+)?"
    r"uploads=(?P<uploads>[\d.]+)\s+texMem=(?P<texmem>-?\d+)KB\s+"
    r"transVB=(?P<transvb>[\d.]+)\s+transIB=(?P<transib>[\d.]+)\s+"
    r"instSaved=(?P<instsaved>\d+)"
)

FIELDS = ["fps", "cpu", "gpu", "waitsub", "waitren", "framep95", "worst",
          "hitch25", "hitch50", "draws", "skipped", "submits", "uploads",
          "texmem", "transvb", "transib", "instsaved"]
LABELS = {
    "fps": "fps",
    "cpu": "cpu ms",
    "gpu": "gpu ms",
    "waitsub": "wait submit ms",
    "waitren": "wait render ms",
    "framep95": "frame p95 ms",
    "worst": "worst frame ms",
    "hitch25": "frames >25ms/window",
    "hitch50": "frames >50ms/window",
    "draws": "draws/frame",
    "skipped": "skipped draws/frame",
    "submits": "submits/frame",
    "uploads": "tex uploads/frame",
    "texmem": "texture KB",
    "transvb": "transient VB B/frame",
    "transib": "transient IB B/frame",
    "instsaved": "instancing saved draws",
}


def percentile(values, pct):
    ordered = sorted(values)
    rank = (len(ordered) - 1) * pct / 100.0
    low = int(rank)
    high = min(low + 1, len(ordered) - 1)
    frac = rank - low
    return ordered[low] * (1.0 - frac) + ordered[high] * frac


def main(argv):
    paths = argv[1:] or ["-"]
    rows = []
    for path in paths:
        stream = sys.stdin if path == "-" else open(path, "r", errors="replace")
        with stream:
            for line in stream:
                match = LINE.search(line)
                if match:
                    rows.append({k: float(v) for k, v in match.groupdict().items() if v is not None})

    if not rows:
        print("no BGFX_PERF lines found: perf log was not enabled in this capture",
              file=sys.stderr)
        return 1

    # The first window covers loading and shader warm-up; report it apart.
    warmup, steady = rows[0], rows[1:] or rows
    print(f"windows: {len(rows)} (first treated as warm-up, excluded below)")
    print(f"warm-up window: fps={warmup['fps']:.1f} cpu={warmup['cpu']:.2f}ms "
          f"draws={warmup['draws']:.0f}")
    print(f"{'metric':<26} {'avg':>12} {'p50':>12} {'p95':>12} {'min':>12} {'max':>12}")
    for field in FIELDS:
        values = [row[field] for row in steady if field in row]
        if not values:
            continue
        print(f"{LABELS[field]:<26} {statistics.fmean(values):>12.2f} "
              f"{percentile(values, 50):>12.2f} {percentile(values, 95):>12.2f} "
              f"{min(values):>12.2f} {max(values):>12.2f}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
