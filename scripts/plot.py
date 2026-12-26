#!/usr/bin/env python3
"""Print a table and draw a chart from one benchmark CSV. Needs only Python 3.

Usage: python3 scripts/plot.py results/full_<job>.csv chart.svg "Title" "where it ran"

Speedup compares medians of the same strategy with its smallest run. If that run
used more than 1 process, its own speedup is assumed to be ideal.
"""

import csv
import math
import statistics
import sys

COLORS = {"collective": "#2a78d6", "async": "#eb6834", "direct": "#2f9e62"}


def color_of(strategy):
    return COLORS.get(strategy, "#7a5cc4")


def summarize(path):
    groups = {}
    with open(path, newline="") as handle:
        for row in csv.DictReader(handle):
            key = (row["strategy"], int(row["nprocs"]))
            groups.setdefault(key, []).append(float(row["wall_seconds"]))

    summary = []
    for (strategy, p), times in groups.items():
        smallest = min(n for s, n in groups if s == strategy)
        median = statistics.median(times)
        speedup = smallest * statistics.median(groups[(strategy, smallest)]) / median
        summary.append({"strategy": strategy, "nprocs": p, "runs": len(times),
                        "median_wall_s": median, "max_wall_s": max(times),
                        "speedup": speedup, "efficiency_pct": 100 * speedup / p})
    return summary


def nice_ticks(lo, hi, count=5):
    span = hi - lo
    raw = span / count
    mag = 10 ** math.floor(math.log10(raw))
    step = min((s * mag for s in (1, 2, 2.5, 5, 10) if s * mag >= raw))
    start = math.floor(lo / step) * step
    ticks = []
    t = start
    while t <= hi + 1e-9:
        if t >= lo - 1e-9:
            ticks.append(round(t, 10))
        t += step
    return ticks


def fmt_tick(v):
    return ("%g" % v)


def panel(x0, y0, w, h, title, ylabel, series, procs, ymin, ymax, reference=None,
          ref_label=None, log_y=False):
    """One chart panel. series: {strategy: [(p, y), ...]}. x axis is log2(p).

    With log_y the y axis is log2 as well (used for speedup, so that ideal
    linear speedup is a straight diagonal); ticks are then the process counts."""
    left, right, top, bottom = 56, 14, 34, 42
    pw, ph = w - left - right, h - top - bottom
    lx = [math.log2(p) for p in procs]
    xmin, xmax = min(lx), max(lx)

    def X(p):
        return x0 + left + (math.log2(p) - xmin) / (xmax - xmin) * pw

    def Y(v):
        if log_y:
            v, lo, hi = math.log2(v), math.log2(ymin), math.log2(ymax)
        else:
            lo, hi = ymin, ymax
        return y0 + top + (1 - (v - lo) / (hi - lo)) * ph

    out = []
    out.append('<text x="%.1f" y="%.1f" class="title">%s</text>' % (x0 + left, y0 + 20, title))
    for t in (procs if log_y else nice_ticks(ymin, ymax)):
        out.append('<line x1="%.1f" x2="%.1f" y1="%.1f" y2="%.1f" class="grid"/>'
                   % (x0 + left, x0 + left + pw, Y(t), Y(t)))
        out.append('<text x="%.1f" y="%.1f" class="tick" text-anchor="end">%s</text>'
                   % (x0 + left - 6, Y(t) + 4, fmt_tick(t)))
    for p in procs:
        out.append('<text x="%.1f" y="%.1f" class="tick" text-anchor="middle">%d</text>'
                   % (X(p), y0 + top + ph + 16, p))
    out.append('<line x1="%.1f" x2="%.1f" y1="%.1f" y2="%.1f" class="axis"/>'
               % (x0 + left, x0 + left + pw, y0 + top + ph, y0 + top + ph))
    out.append('<text x="%.1f" y="%.1f" class="label" text-anchor="middle">MPI processes</text>'
               % (x0 + left + pw / 2, y0 + h - 6))
    out.append('<text transform="translate(%.1f,%.1f) rotate(-90)" class="label" '
               'text-anchor="middle">%s</text>' % (x0 + 14, y0 + top + ph / 2, ylabel))
    if reference:
        pts = " ".join("%.1f,%.1f" % (X(p), Y(v)) for p, v in reference)
        out.append('<polyline points="%s" class="ref"/>' % pts)
        if ref_label:
            p, v = reference[-1]
            out.append('<text x="%.1f" y="%.1f" class="tick" text-anchor="end">%s</text>'
                       % (X(p) - 4, Y(v) - 8, ref_label))
    for strategy, pts in series.items():
        color = color_of(strategy)
        path = " ".join("%.1f,%.1f" % (X(p), Y(v)) for p, v in pts)
        out.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="2"/>'
                   % (path, color))
        for p, v in pts:
            out.append('<circle cx="%.1f" cy="%.1f" r="4" fill="%s" stroke="#fcfcfb" '
                       'stroke-width="2"><title>%s, p=%d: %.3f</title></circle>'
                       % (X(p), Y(v), color, strategy, p, v))
    return out


def chart(summary, title, path, meta_line):
    procs = sorted({r["nprocs"] for r in summary})
    strategies = list(dict.fromkeys(r["strategy"] for r in summary))
    by = {s: [r for r in summary if r["strategy"] == s] for s in strategies}
    runs = "/".join(str(n) for n in sorted({r["runs"] for r in summary}))
    W, H = 1080, 400
    pw = W / 3
    parts = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" '
        'font-family="-apple-system, Segoe UI, Helvetica, Arial, sans-serif">' % (W, H, W, H),
        "<style>"
        ".title{font-size:14px;font-weight:600;fill:#0b0b0b}"
        ".label{font-size:12px;fill:#52514e}"
        ".tick{font-size:11px;fill:#52514e}"
        ".grid{stroke:#e4e3df;stroke-width:1}"
        ".axis{stroke:#8a8983;stroke-width:1}"
        ".ref{fill:none;stroke:#8a8983;stroke-width:1.5;stroke-dasharray:5 4}"
        "</style>",
        '<rect width="100%" height="100%" fill="#fcfcfb"/>',
        '<text x="16" y="24" class="title" style="font-size:16px">ParallelCrack — %s '
        '(median of %s runs per point)</text>' % (title, runs),
        '<text x="16" y="44" class="label">%s</text>' % meta_line,
    ]
    # Legend.
    lx = W - 10 - 120 * len(strategies)
    for i, s in enumerate(strategies):
        parts.append('<line x1="%d" x2="%d" y1="20" y2="20" stroke="%s" stroke-width="2"/>'
                     % (lx + i * 120, lx + i * 120 + 22, color_of(s)))
        parts.append('<circle cx="%d" cy="20" r="4" fill="%s"/>' % (lx + i * 120 + 11, color_of(s)))
        parts.append('<text x="%d" y="24" class="label">%s</text>' % (lx + i * 120 + 28, s))

    top = 52
    h = H - top
    tmax = max(r["max_wall_s"] for r in summary)
    parts += panel(0, top, pw, h, "Median wall time", "seconds",
                   {s: [(r["nprocs"], r["median_wall_s"]) for r in by[s]] for s in strategies},
                   procs, 0, tmax * 1.08)
    parts += panel(pw, top, pw, h, "Speedup vs. own %d-process median" % procs[0], "speedup (log scale)",
                   {s: [(r["nprocs"], r["speedup"]) for r in by[s]] for s in strategies},
                   procs, 0.9 * procs[0], max(procs) * 1.15, reference=[(p, p) for p in procs],
                   ref_label="ideal", log_y=True)
    emin = min(r["efficiency_pct"] for r in summary)
    emax = max(r["efficiency_pct"] for r in summary)
    parts += panel(2 * pw, top, pw, h, "Parallel efficiency", "efficiency (%)",
                   {s: [(r["nprocs"], r["efficiency_pct"]) for r in by[s]] for s in strategies},
                   procs, min(80, math.floor(emin / 5) * 5), max(105, math.ceil(emax / 5) * 5),
                   reference=[(p, 100) for p in procs], ref_label="ideal")
    parts.append("</svg>")
    with open(path, "w") as handle:
        handle.write("\n".join(parts) + "\n")


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    path, svg = sys.argv[1:3]
    title = sys.argv[3] if len(sys.argv) > 3 else "Results"
    subtitle = sys.argv[4] if len(sys.argv) > 4 else ""

    summary = summarize(path)
    print("| Strategy | Processes | Median time | Speedup | Efficiency |")
    print("|---|---:|---:|---:|---:|")
    for r in summary:
        print("| %s | %d | %.3f s | %.2f× | %.1f%% |" % (
            r["strategy"], r["nprocs"], r["median_wall_s"], r["speedup"], r["efficiency_pct"]))
    chart(summary, title, svg, subtitle)


if __name__ == "__main__":
    main()
