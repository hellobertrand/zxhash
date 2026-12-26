#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-3-Clause
#
# zxhash - Fast non-cryptographic checksum
#
# Copyright (c) Bertrand Lebonnois.
#
# Draws the benchmark charts of docs/images from the tables of docs/BENCHMARKS.md, and those by size
# of the input from curves.csv, medians of `make bench` in GB/s, on 2 MiB of data. Python 3 standard library only: `make charts`, or
# `python3 tests/bench/charts.py [repo root]`.

import csv
import math
import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..")
SRC = os.path.join(ROOT, "docs", "BENCHMARKS.md")
CURVES = os.path.join(ROOT, "tests", "bench", "curves.csv")
ZOOM = 64  # bytes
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

# Drawn below the others, in wider panels.
MACHINES_BELOW = [
    ("Loongson 3C5000L", "Loongson 3C5000L", "LASX"),
    ("SpacemiT X60", "SpacemiT X60", "RVV"),
]

STYLE = (
    '<style>text{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans",Helvetica,'
    "Arial,sans-serif;font-size:11px}.t{font-size:24px;font-weight:700}.st{font-size:14px}"
    ".pt{font-size:15px;font-weight:600}.pa{font-size:13px;font-weight:400}.ax{font-size:12px}"
    ".b{font-weight:600}.lg{font-size:13px}.num{font-variant-numeric:tabular-nums}"
    ".grid,.axis{stroke-width:1}.bg{fill:#ffffff}text{fill:#1f2328}.mu{fill:#656d76}"
    ".grid{stroke:#e6e8eb}.axis{stroke:#afb8c1}.win{fill:#ede9fe}.lose{fill:#eaeef2}"
    ".s0{fill:#7c3aed}.s1{fill:#dd4f05}.s2{fill:#e2aa12}.s3{fill:#1f97d8}.s4{fill:#f12b93}"
    ".k0{stroke:#7c3aed}.k1{stroke:#dd4f05}.k2{stroke:#e2aa12}.k3{stroke:#1f97d8}"
    ".ln{fill:none;stroke-width:2;stroke-linejoin:round}"
    ".ring{stroke:#ffffff;stroke-width:2}.zoom{fill:#ffffff;stroke:#d0d7de}"
    "@media (prefers-color-scheme:dark){.bg{fill:#0d1117}text{fill:#e6edf3}.mu{fill:#8d96a0}"
    ".grid{stroke:#21262d}.axis{stroke:#3d444d}.win{fill:#3b2a75}.lose{fill:#2a3038}"
    ".s0{fill:#8b5cf6}.s1{fill:#c94a08}.s2{fill:#b59a26}.s3{fill:#1f9ad3}.s4{fill:#f43096}"
    ".k0{stroke:#8b5cf6}.k1{stroke:#c94a08}.k2{stroke:#b59a26}.k3{stroke:#1f9ad3}"
    ".ring{stroke:#0d1117}.zoom{fill:#0d1117;stroke:#30363d}}"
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


def pill(cx, y, ratio, note=""):
    """Speed of zxhash over that of the fastest other hash; gray unless zxhash is ahead."""
    text = f"×{ratio:.2f}{note}"
    w = 44 if not note else round(6.3 * len(text)) + 16
    cls = "win" if round(ratio, 2) > 1 else "lose"
    return (
        f'<rect class="{cls}" x="{fmt(round(cx - w / 2, 1))}" y="{y}" width="{w}" height="18" rx="9"/>'
        f'<text x="{fmt(round(cx, 1))}" y="{y + 13}" class="b num m">{text}</text>'
    )


def panel(box, name, simd, highest):
    """Title, grid and axis of one CPU, on its own scale. Returns them, and the pixels per GB/s."""
    x, top, w, h = box
    need = highest * h / (h - 40)  # room for the pill and the value
    step = next(v for v in (0.5, 1, 2, 4, 5, 10, 20, 25, 50) if need / v <= 7)
    ticks = math.ceil(need / step)
    base = top + h
    b = [f'<text x="{x}" y="{top - 14}" class="pt">{name} <tspan class="pa mu">{simd}</tspan></text>']
    for i in range(ticks + 1):
        y = fmt(round(base - h * i / ticks, 1))
        b.append(f'<path class="{"grid" if i else "axis"}" d="M{x} {y}h{w}"/>')
        b.append(f'<text x="{x - 6}" y="{fmt(round(base - h * i / ticks + 4, 1))}" '
                 f'class="mu num e">{fmt(i * step)}</text>')
    return b, h / (ticks * step)


def boxes(top, h, below_h, below_gap):
    """(machine, box) for every CPU: four in the first row, then two."""
    out = [(m, (54 + 230 * i, top, 196, h)) for i, m in enumerate(MACHINES)]
    below = top + h + below_gap
    return out + [(m, (54 + 460 * i, below, 426, below_h)) for i, m in enumerate(MACHINES_BELOW)]


def heading(title, note, right):
    return [
        f'<text x="40" y="48" class="t">{title}</text>',
        f'<text x="40" y="74" class="st mu">{note}</text>',
        f'<text x="940" y="108" class="st mu e">{right}</text>',
    ]


def unit(top, h):
    return f'<text class="ax mu m" transform="translate(20 {fmt(top + h / 2)}) rotate(-90)">GB/s</text>'


def svg(w, h, label, body):
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
        f'role="img" aria-label="{label}"><title>{label}</title>{STYLE}'
        f'<rect class="bg" width="{w}" height="{h}" rx="8"/>' + "".join(body) + "</svg>\n"
    )


RIGHT = "one core · median · make bench · zxhash 0.1.0"


def parse_curves():
    """{CPU: {size in bytes: {hash: GB/s}}} from curves.csv, in the order of the file."""
    out = {}
    with open(CURVES, encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            cpu, size = row.pop("cpu"), int(row.pop("bytes"))
            out.setdefault(cpu, {})[size] = {name: float(v) for name, v in row.items()}
    return out


def size_text(n):
    return f"{n} B" if n < 1024 else f"{n >> 10} KiB" if n < 1 << 20 else f"{n >> 20} MiB"


def curve_plot(box, rows, names, step, every):
    """Grid, axes and curves of rows; a label every so many sizes. Returns them, and the scale."""
    x0, y0, w, h = box
    sizes = sorted(rows)
    base = y0 + h
    ticks = math.ceil(max(rows[n][k] for n in sizes for k in names) / step)
    scale = h / (ticks * step)
    xs = [round(x0 + w * i / (len(sizes) - 1), 1) for i in range(len(sizes))]
    b = []
    for i in range(ticks + 1):
        y = round(base - h * i / ticks, 1)
        b.append(f'<path class="{"grid" if i else "axis"}" d="M{x0} {fmt(y)}h{w}"/>')
        b.append(f'<text x="{x0 - 7}" y="{fmt(y + 4)}" class="mu num e">{fmt(i * step)}</text>')
    for x, n in list(zip(xs, sizes))[::every]:
        if n > 1:  # 4 KiB, the size of a memory page, stands out
            b.append(f'<path class="{"axis" if n == 4096 else "grid"}" d="M{fmt(x)} {y0}v{h}"/>')
        b.append(f'<text x="{fmt(x)}" y="{base + 17}" class="mu num m">{size_text(n)}</text>')
    for name in reversed(names):  # zxhash drawn last, on top
        c = COLORS[name]
        ys = [round(base - rows[n][name] * scale, 1) for n in sizes]
        pts = "L".join(f"{fmt(x)} {fmt(y)}" for x, y in zip(xs, ys))
        b.append(f'<path class="ln k{c}" d="M{pts}"/>')
    return b, scale


def chart_curves(curves, names):
    """README: every size from 1 byte to 2 MiB, one panel per CPU, with an inset for the short ones."""
    top, w, h, gap = 172, 384, 250, 76
    body = [unit(top, h), unit(top + h + gap, h)]
    for i, (cpu, name, simd) in enumerate(MACHINES):
        rows = curves[cpu]
        x0, y0 = 64 + (i % 2) * 456, top + (i // 2) * (h + gap)
        body.append(f'<text x="{x0}" y="{y0 - 14}" class="pt">{name} '
                    f'<tspan class="pa mu">{simd}</tspan></text>')
        highest = max(max(r[k] for k in names) for r in rows.values())
        step = next(v for v in (10, 20, 25, 50) if highest / v <= 6)
        b, scale = curve_plot((x0, y0, w, h), rows, names, step, 3)
        body += b
        last = rows[max(rows)][names[0]]
        y = round(y0 + h - last * scale, 1)
        body.append(f'<circle class="s0 ring" cx="{x0 + w}" cy="{fmt(y)}" r="4.5"/>')
        body.append(f'<text x="{x0 + w + 9}" y="{fmt(y + 4)}" class="num b">{last:.0f}</text>')
        # The curves leave this corner free. GB/s would be close to 0 there: time instead.
        body.append(f'<rect class="zoom" x="{x0 + 8}" y="{y0 + 6}" width="164" height="124" rx="6"/>')
        body.append(f'<text x="{x0 + 17}" y="{y0 + 22}" class="b">1 to {ZOOM} B: ns per hash</text>')
        body.append(f'<text x="{x0 + 17}" y="{y0 + 35}" class="mu">lower is better</text>')
        short = {n: {k: n / r[k] for k in names} for n, r in rows.items() if n <= ZOOM}
        body += curve_plot((x0 + 34, y0 + 46, 116, 60), short, names, 5, 3)[0]
    title = f"{names[0]} from 1 byte to 2 MiB"
    note = ("Speed by size of the input, higher is better. Each CPU on its own scale. "
            "Insets: short inputs.")
    label = (
        f"Throughput of {', '.join(names[:-1])} and {names[-1]} by size of the input, from 1 byte "
        "to 2 MiB, on Apple M3, Neoverse V2, AMD Zen 5 and AMD Zen 3, with the time per hash up to 64 bytes"
    )
    height = top + 2 * h + gap + 40
    return svg(960, height, label, heading(title, note, RIGHT) + legend(42, 108, names) + body)


def chart_levels(data, names):
    """BENCHMARKS: L1, L2 and DRAM side by side."""
    rows = [("512 bytes, L1", "L1"), ("64 KiB, L2", "L2"), ("2 MiB, DRAM", "DRAM")]
    top, h, below_h, below_gap = 172, 220, 160, 78
    body = [unit(top, h), unit(top + h + below_gap, below_h)]
    for (prefix, name, simd), box in boxes(top, h, below_h, below_gap):
        mrows = machine_rows(data, prefix)
        x0, y0, w, ph = box
        b, scale = panel(box, name, simd, max(mrows[r][n] for r, _ in rows for n in names))
        body += b
        slot = w / len(rows)
        bw, gap = min(18, int((slot - 10) // len(names)) - 2), 2
        for g, (r, short) in enumerate(rows):
            vals = mrows[r]
            cx = x0 + slot * (g + 0.5)
            gx = cx - (len(names) * (bw + gap) - gap) / 2
            for i, n in enumerate(names):
                x = round(gx + i * (bw + gap), 1)
                body.append(bar(x, y0 + ph, bw, round(vals[n] * scale, 1), f"s{COLORS[n]}"))
            # above its bar and the next one, which the label overhangs
            y = y0 + ph - max(vals[names[0]], vals[names[1]]) * scale - 5
            body.append(f'<text x="{fmt(round(gx + bw / 2, 1))}" y="{fmt(round(y, 1))}" '
                        f'class="num b m">{vals[names[0]]:.1f}</text>')
            body.append(pill(cx, y0 + 4, vals[names[0]] / max(vals[n] for n in names[1:])))
            body.append(f'<text x="{fmt(round(cx, 1))}" y="{y0 + ph + 17}" class="b m">{short}</text>')
    title = f"Where {names[0]} leads, and where it does not"
    note = (
        "512-byte chunks in L1, 64 KiB in L2, 2 MiB in main memory (DRAM), each CPU on its own scale. "
        "Pills: against the fastest other hash."
    )
    label = (
        f"Throughput of {', '.join(names[:-1])} and {names[-1]} with data in L1, in L2 and in main "
        "memory, on six CPUs"
    )
    height = top + h + below_gap + below_h + 40
    return svg(960, height, label, heading(title, note, RIGHT) + legend(42, 108, names) + body)


def chart_stream(stream):
    """BENCHMARKS: 512 KiB given to the streaming API in pieces, one panel per machine."""
    top, h = 172, 240
    body = [unit(top, h)]
    ahead = None  # the first piece from which zxhash leads on every CPU
    for i, (_, name, simd) in enumerate(MACHINES):
        col = next((c for c in stream if c.split(" (")[0] in name), None)
        if col is None:
            sys.exit(f"charts.py: no streaming column for {name}")
        rows = stream[col]
        pieces = list(rows)
        lead = len(pieces)
        while lead and rows[pieces[lead - 1]][0] > rows[pieces[lead - 1]][1]:
            lead -= 1
        ahead = lead if ahead is None else max(ahead, lead)
        x0, w = 54 + 230 * i, 196
        note = f"{simd}, {col.split('(', 1)[1].rstrip(')')}" if "(" in col else simd
        b, scale = panel((x0, top, w, h), name, note, max(max(v) for v in rows.values()))
        body += b
        xs = [x0 + 14 + (w - 28) * k / (len(pieces) - 1) for k in range(len(pieces))]
        for k, hname in ((1, "XXH3-64"), (0, "zxh64")):  # zxhash drawn last, on top
            c = COLORS[hname]
            pts = [(round(x, 1), round(top + h - v[k] * scale, 1)) for x, v in zip(xs, rows.values())]
            body.append(f'<path class="ln k{c}" d="M' + "L".join(f"{fmt(x)} {fmt(y)}" for x, y in pts)
                        + '"/>')
            body += [f'<circle class="s{c} ring" cx="{fmt(x)}" cy="{fmt(y)}" r="4.5"/>' for x, y in pts]
        last = rows[pieces[-1]]
        body.append(f'<text x="{fmt(round(xs[-1], 1))}" '
                    f'y="{fmt(round(top + h - last[0] * scale - 10, 1))}" class="num b m">{last[0]:.1f}</text>')
        body.append(pill(x0 + w / 2, top + 4, last[0] / last[1], " at 64 KiB"))
        for x, piece in zip(xs, pieces):
            short = piece.replace(" bytes", "").replace(" KiB", "K")
            body.append(f'<text x="{fmt(round(x, 1))}" y="{top + h + 17}" class="mu num m">{short}</text>')
    title = "Streaming"
    if ahead < len(pieces):
        title += f": faster than XXH3 from {pieces[ahead]} pieces on these four CPUs"
    note = "512 KiB given to the update function in pieces, by size of the piece, each CPU on its own scale."
    label = (
        "Streaming throughput of zxhash and XXH3, 64 and 128-bit, when 512 KiB are given in pieces "
        "of 64 bytes to 64 KiB, on four CPUs"
    )
    # The 128-bit hashes share the update function: their curves are the same.
    keys = legend(42, 108, ["zxh64", "XXH3-64"], labels=["zxh64, zxh128", "XXH3-64, XXH3-128"])
    return svg(960, top + h + 40, label, heading(title, note, RIGHT) + keys + body)


def main():
    data, stream, curves = parse(), parse_stream(), parse_curves()
    names128 = ["zxh128", "XXH3-128", "lanehash128"]
    names64 = ["zxh64", "XXH3-64", "rapidhash", "lanehash"]
    charts = {
        "bench-curves.svg": chart_curves(curves, names64),
        "bench-curves-128.svg": chart_curves(curves, names128),
        "bench-levels.svg": chart_levels(data, names64),
        "bench-levels-128.svg": chart_levels(data, names128),
        "bench-stream.svg": chart_stream(stream),
    }
    for name, content in charts.items():
        path = os.path.join(OUT, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write(content)
        print(os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
