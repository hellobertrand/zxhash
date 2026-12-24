#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
#
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Draws the benchmark charts of docs/images from the tables of docs/BENCHMARKS.md, so the figures
# have one source. Python 3 standard library only: `make charts`, or
# `python3 tests/bench/charts.py [repo root]`.

import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..")
SRC = os.path.join(ROOT, "docs", "BENCHMARKS.md")
OUT = os.path.join(ROOT, "docs", "images")

# Each library has one color, in every chart and for every size of hash. XXH64 has its own, since it
# shares charts with XXH3. Checked for color-blind separation, every pair, on both surfaces.
COLORS = {
    "zxh64": 0, "zxh128": 0,
    "XXH3-64": 1, "XXH3-128": 1,
    "rapidhash": 2,
    "lanehash": 3, "lanehash128": 3,
    "XXH64": 4,
}

# Short machine name and SIMD tag, per BENCHMARKS.md heading.
MACHINES = [
    ("Apple M3", "Apple M3", "NEON"),
    ("Neoverse V2", "Neoverse V2", "NEON"),
    ("EPYC 9B45", "AMD Zen 5", "AVX-512"),
    ("EPYC 7B13", "AMD Zen 3", "AVX2"),
]

# Much slower CPUs, drawn below the others: the same, then the top and the step of their own scale.
SLOWER = [
    ("Loongson 3C5000L", "Loongson 3C5000L", "LASX", 30, 10),
    ("SpacemiT X60", "SpacemiT X60", "RVV", 3, 1),
]

STYLE = (
    '<style>text{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans",Helvetica,'
    "Arial,sans-serif;font-size:11px}.t{font-size:24px;font-weight:700}.st{font-size:14px}"
    ".pt{font-size:15px;font-weight:600}.pa{font-size:13px;font-weight:400}.ax{font-size:12px}"
    ".b{font-weight:600}.lg{font-size:13px}.num{font-variant-numeric:tabular-nums}"
    ".grid,.axis{stroke-width:1}.bg{fill:#ffffff}text{fill:#1f2328}.mu{fill:#656d76}"
    ".grid{stroke:#e6e8eb}.axis{stroke:#afb8c1}"
    ".s0{fill:#1f97d8}.s1{fill:#dd4f05}.s2{fill:#e2aa12}.s3{fill:#601dd0}.s4{fill:#f12b93}"
    ".k0{stroke:#1f97d8}.k1{stroke:#dd4f05}"
    ".ln{fill:none;stroke-width:2;stroke-linejoin:round}"
    ".ring{stroke:#ffffff;stroke-width:2}"
    "@media (prefers-color-scheme:dark){.bg{fill:#0d1117}text{fill:#e6edf3}.mu{fill:#8d96a0}"
    ".grid{stroke:#21262d}.axis{stroke:#3d444d}"
    ".s0{fill:#1f9ad3}.s1{fill:#c94a08}.s2{fill:#b59a26}.s3{fill:#7a4df0}.s4{fill:#f43096}"
    ".k0{stroke:#1f9ad3}.k1{stroke:#c94a08}"
    ".ring{stroke:#0d1117}}"
    ".m{text-anchor:middle}.e{text-anchor:end}</style>"
)


def num(cell):
    """A table value; the best of each row is in bold."""
    return float(cell.strip().strip("*"))


def parse():
    """{machine heading: {row label: {hash: GB/s}}} from the "Long inputs" tables."""
    text = open(SRC, encoding="utf-8").read()
    data, machine, cols = {}, None, None
    for line in text.splitlines():
        if line.startswith("### "):
            machine, cols = line[4:].strip(), None
        elif line.startswith("## "):
            machine = None
        elif machine and line.startswith("|"):
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if cells[0] == "chunk, data":
                cols = cells[1:]
            elif cols and not set(cells[0]) <= set("-:"):
                row = data.setdefault(machine, {}).setdefault(cells[0], {})
                row.update(zip(cols, map(num, cells[1:])))
    return data


def parse_stream():
    """{machine column: {piece: (zxh64, XXH3-64)}} from the "Streaming" table."""
    text = open(SRC, encoding="utf-8").read()
    section = text.split("## Streaming", 1)[1].split("\n## ", 1)[0]
    out, cols = {}, None
    for line in section.splitlines():
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if cells[0] == "piece":
            cols = cells[1:]
        elif cols and not set(cells[0]) <= set("-:"):
            for col, v in zip(cols, cells[1:]):
                zx, xx = (num(x) for x in v.split("/"))
                out.setdefault(col, {})[cells[0]] = (zx, xx)
    if not out:
        sys.exit(f"charts.py: no streaming table in {SRC}")
    return out


def machine_rows(data, prefix):
    for heading, rows in data.items():
        if heading.startswith(prefix):
            return rows
    sys.exit(f"charts.py: no table for {prefix} in {SRC}")


def fmt(v):
    return f"{v:g}"


def bar(x, base, w, h, cls):
    """A bar with rounded top corners, anchored to the baseline."""
    r = min(3, w / 2, h)
    return (
        f'<path class="{cls}" d="M{fmt(x)} {fmt(base)}v{fmt(-(h - r))}'
        f"a{fmt(r)} {fmt(r)} 0 0 1 {fmt(r)} {fmt(-r)}h{fmt(w - 2 * r)}"
        f'a{fmt(r)} {fmt(r)} 0 0 1 {fmt(r)} {fmt(r)}v{fmt(h - r)}z"/>'
    )


def legend(x, y, names, labels=None):
    out = []
    for name, text in zip(names, labels or names):
        out.append(f'<rect class="s{COLORS[name]}" x="{x}" y="{y - 10}" width="24" height="12" rx="3"/>')
        out.append(f'<text x="{x + 32}" y="{y}" class="lg">{text}</text>')
        x += 32 + round(7.4 * len(text)) + 28
    return out


def y_axis(x0, x1, base, top, vmax, step, unit="GB/s"):
    out = []
    for v in range(0, vmax + 1, step):
        y = base - (base - top) * v / vmax
        out.append(f'<path class="grid" d="M{x0} {fmt(round(y, 1))}H{x1}"/>')
        out.append(f'<text x="{x0 - 6}" y="{fmt(round(y + 4, 1))}" class="mu num e">{v}</text>')
    out.append(f'<path class="axis" d="M{x0} {base}H{x1}"/>')
    mid = (base + top) / 2
    out.append(f'<text class="ax mu m" transform="translate({x0 - 44} {mid}) rotate(-90)">{unit}</text>')
    return out


def svg(w, h, label, body):
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
        f'role="img" aria-label="{label}"><title>{label}</title>{STYLE}'
        f'<rect class="bg" width="{w}" height="{h}" rx="8"/>' + "".join(body) + "</svg>\n"
    )


def l2_bars(data, names, machines, box, bw, gap):
    """Bars of 512 KiB chunks in L2 for `machines`, in box = (x0, x1, base, top, vmax, step)."""
    x0, x1, base, top, vmax, step = box
    row = "512 KiB, L2"
    group = len(names) * bw + (len(names) - 1) * gap
    slot = (x1 - x0) / len(machines)
    b = y_axis(x0, x1, base, top, vmax, step)
    scale = (base - top) / vmax
    for m, (prefix, name, simd) in enumerate(machines):
        vals = machine_rows(data, prefix)[row]
        gx = x0 + slot * m + (slot - group) / 2
        for i, hname in enumerate(names):
            x = gx + i * (bw + gap)
            h = vals[hname] * scale
            b.append(bar(round(x, 1), base, bw, round(h, 1), f"s{COLORS[hname]}"))
            if i == 0:
                b.append(
                    f'<text x="{fmt(round(x + bw / 2, 1))}" y="{fmt(round(base - h - 6, 1))}" '
                    f'class="num b m">{vals[hname]:.1f}</text>'
                )
        cx = fmt(round(x0 + slot * m + slot / 2, 1))
        b.append(f'<text x="{cx}" y="{base + 22}" class="pt m">{name}</text>')
        b.append(f'<text x="{cx}" y="{base + 40}" class="pa mu m">{simd}</text>')
    return b


def levels_bars(data, names, machines, box, bw, gap, ggap):
    """Bars of L1, L2 and DRAM for `machines`, one panel each, in box as for l2_bars."""
    x0, x1, base, top, vmax, step = box
    rows = [("512 bytes, L1", "L1"), ("64 KiB, L2", "L2"), ("2 MiB, DRAM", "DRAM")]
    group = len(names) * bw + (len(names) - 1) * gap
    panel = (x1 - x0) / len(machines)
    b = y_axis(x0, x1, base, top, vmax, step)
    scale = (base - top) / vmax
    inner = len(rows) * group + (len(rows) - 1) * ggap
    for m, (prefix, name, simd) in enumerate(machines):
        mrows = machine_rows(data, prefix)
        px = x0 + panel * m
        if m:
            b.append(f'<path class="axis" d="M{fmt(round(px, 1))} {top}V{base}"/>')
        gx0 = px + (panel - inner) / 2
        for r, (row, short) in enumerate(rows):
            gx = gx0 + r * (group + ggap)
            for i, hname in enumerate(names):
                h = round(mrows[row][hname] * scale, 1)
                b.append(bar(round(gx + i * (bw + gap), 1), base, bw, h,
                             f"s{COLORS[hname]}"))
            # zxhash's value, above its bar and the next one, which the label overhangs
            v = mrows[row][names[0]]
            y = base - max(v, mrows[row][names[1]]) * scale - 5
            b.append(f'<text x="{fmt(round(gx + bw / 2, 1))}" y="{fmt(round(y, 1))}" '
                     f'class="num b m" style="font-size:10px">{v:.1f}</text>')
            cx = fmt(round(gx + group / 2, 1))
            b.append(f'<text x="{cx}" y="{base + 16}" class="mu m">{short}</text>')
        cx = fmt(round(px + panel / 2, 1))
        b.append(f'<text x="{cx}" y="{base + 40}" class="pt m">{name}</text>')
        b.append(f'<text x="{cx}" y="{base + 58}" class="pa mu m">{simd}</text>')
    return b


def two_rows(data, title, note, names, bars, sizes, base, label):
    """MACHINES on one scale, and below them SLOWER, each on its own."""
    low_top = base + 130
    low_base = low_top + 160
    b = [
        f'<text x="40" y="48" class="t">{title}</text>',
        f'<text x="40" y="74" class="st mu">{note} One core, median GB/s, higher is better.</text>',
    ]
    b += legend(42, 110, names)
    b.append('<text x="920" y="110" class="st mu e">make bench · zxhash 0.1.0</text>')
    b += bars(data, names, MACHINES, (64, 930, base, 150, 140, 20), *sizes)
    b.append(f'<text x="40" y="{low_top - 26}" class="st mu">Slower CPUs, each on its own scale:</text>')
    for x0, (prefix, name, simd, vmax, step) in zip((64, 532), SLOWER):
        box = (x0, x0 + 398, low_base, low_top, vmax, step)
        b += bars(data, names, [(prefix, name, simd)], box, *sizes)
    return svg(960, low_base + 80, label, b)


def chart_l2(data, title, names):
    """README: 512 KiB chunks in L2."""
    sizes = (22, 3) if len(names) > 3 else (34, 4)
    label = (
        f"Throughput of {', '.join(names[:-1])} and {names[-1]} on 512 KiB chunks in L2 "
        "cache, on Apple M3, Neoverse V2, AMD Zen 5 and AMD Zen 3, then on Loongson 3C5000L and "
        "SpacemiT X60, each on its own scale"
    )
    return two_rows(data, title, "512 KiB chunks in the L2 cache.", names, l2_bars, sizes, 440, label)


def chart_levels(data, title, names):
    """BENCHMARKS: L1, L2 and DRAM side by side, one panel per machine."""
    sizes = (8, 2, 10) if len(names) > 3 else (12, 2, 14)
    label = (
        f"Throughput of {', '.join(names[:-1])} and {names[-1]} with data in L1, in L2 "
        "and in main memory, on four CPUs, then on Loongson 3C5000L and SpacemiT X60, each on its "
        "own scale"
    )
    note = "512-byte chunks in L1, 64 KiB chunks in L2, 2 MiB chunks in main memory (DRAM)."
    return two_rows(data, title, note, names, levels_bars, sizes, 420, label)


def chart_stream(stream):
    """BENCHMARKS: 512 KiB given to the streaming API in pieces, one panel per machine."""
    W, H = 960, 480
    x0, x1, base, top, vmax, step = 64, 930, 400, 150, 140, 20
    panel = (x1 - x0) / len(MACHINES)
    b = [
        '<text x="40" y="48" class="t">Streaming</text>',
        '<text x="40" y="74" class="st mu">512 KiB given to the update function in pieces of 64 '
        "bytes to 64 KiB. One core, median GB/s, higher is better.</text>",
    ]
    # The 128-bit hashes share the update function: their curves are the same.
    b += legend(42, 110, ["zxh64", "XXH3-64"], labels=["zxh64, zxh128", "XXH3-64, XXH3-128"])
    b.append('<text x="920" y="110" class="st mu e">make bench · zxhash 0.1.0</text>')
    b += y_axis(x0, x1, base, top, vmax, step)
    scale = (base - top) / vmax
    for m, (prefix, name, simd) in enumerate(MACHINES):
        col = next((c for c in stream if c.split(" (")[0] in name), None)
        if col is None:
            sys.exit(f"charts.py: no streaming column for {name}")
        rows = stream[col]
        px = x0 + panel * m
        if m:
            b.append(f'<path class="axis" d="M{fmt(round(px, 1))} {top}V{base}"/>')
        pad = 18
        dx = (panel - 2 * pad) / (len(rows) - 1)
        xs = [px + pad + dx * i for i in range(len(rows))]
        for k, hname in ((1, "XXH3-64"), (0, "zxh64")):  # zxh64 drawn last, on top
            c = COLORS[hname]
            pts = [(x, base - v[k] * scale) for x, v in zip(xs, rows.values())]
            d = "M" + "L".join(f"{fmt(round(x, 1))} {fmt(round(y, 1))}" for x, y in pts)
            b.append(f'<path class="ln k{c}" d="{d}"/>')
            for x, y in pts:
                b.append(f'<circle class="s{c} ring" cx="{fmt(round(x, 1))}" '
                         f'cy="{fmt(round(y, 1))}" r="4.5"/>')
        last = list(rows.values())[-1][0]
        b.append(f'<text x="{fmt(round(xs[-1], 1))}" y="{fmt(round(base - last * scale - 10, 1))}" '
                 f'class="num b m">{last:.1f}</text>')
        for x, piece in zip(xs, rows):
            short = piece.replace(" bytes", "").replace(" KiB", "K")
            b.append(f'<text x="{fmt(round(x, 1))}" y="{base + 16}" class="mu num m">{short}</text>')
        cx = fmt(round(px + panel / 2, 1))
        note = f"{simd}, {col.split('(', 1)[1].rstrip(')')}" if "(" in col else simd
        b.append(f'<text x="{cx}" y="{base + 40}" class="pt m">{name}</text>')
        b.append(f'<text x="{cx}" y="{base + 58}" class="pa mu m">{note}</text>')
    label = (
        "Streaming throughput of zxhash and XXH3, 64 and 128-bit, when 512 KiB are given in pieces of 64 bytes "
        "to 64 KiB, on four CPUs"
    )
    return svg(W, H, label, b)


def main():
    data, stream = parse(), parse_stream()
    names128 = ["zxh128", "XXH3-128", "lanehash128"]
    charts = {
        "bench-l2.svg": chart_l2(data, "Throughput on long inputs, 64-bit hashes",
                                 ["zxh64", "XXH3-64", "rapidhash", "lanehash", "XXH64"]),
        "bench-l2-128.svg": chart_l2(data, "Throughput on long inputs, 128-bit hashes", names128),
        "bench-levels.svg": chart_levels(data, "Where the data sits, 64-bit hashes",
                                         ["zxh64", "XXH3-64", "rapidhash", "lanehash"]),
        "bench-levels-128.svg": chart_levels(data, "Where the data sits, 128-bit hashes", names128),
        "bench-stream.svg": chart_stream(stream),
    }
    for name, content in charts.items():
        path = os.path.join(OUT, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write(content)
        print(os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
