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

# Fixed order: each hash keeps its color in every chart. Checked for colour-blind separation on
# both surfaces, adjacent pairs, like the bars are drawn. zxh128 is the paler blue on the light
# surface, the deeper one on the dark: the tables carry its values.
HASHES = ["zxh64", "zxh128", "XXH3-64", "rapidhash", "lanehash", "XXH64"]

# Short machine name and SIMD tag, per BENCHMARKS.md heading.
MACHINES = [
    ("Apple M3", "Apple M3", "NEON"),
    ("Neoverse V2", "Neoverse V2", "NEON"),
    ("EPYC 9B45", "AMD Zen 5", "AVX-512"),
    ("Xeon Platinum 8581C", "Emerald Rapids", "AVX-512"),
    ("EPYC 7B13", "AMD Zen 3", "AVX2"),
]

STYLE = (
    '<style>text{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans",Helvetica,'
    "Arial,sans-serif;font-size:11px}.t{font-size:24px;font-weight:700}.st{font-size:14px}"
    ".pt{font-size:15px;font-weight:600}.pa{font-size:13px;font-weight:400}.ax{font-size:12px}"
    ".b{font-weight:600}.lg{font-size:13px}.num{font-variant-numeric:tabular-nums}"
    ".grid,.axis{stroke-width:1}.bg{fill:#ffffff}text{fill:#1f2328}.mu{fill:#656d76}"
    ".grid{stroke:#e6e8eb}.axis{stroke:#afb8c1}"
    ".s0{fill:#0969da}.s1{fill:#54aeff}.s2{fill:#bc4c00}.s3{fill:#a475f9}.s4{fill:#1a7f37}"
    ".s5{fill:#bf3989}.k0{stroke:#0969da}.k2{stroke:#bc4c00}.ln{fill:none;stroke-width:2;stroke-linejoin:round}"
    ".ring{stroke:#ffffff;stroke-width:2}"
    "@media (prefers-color-scheme:dark){.bg{fill:#0d1117}text{fill:#e6edf3}.mu{fill:#8d96a0}"
    ".grid{stroke:#21262d}.axis{stroke:#3d444d}"
    ".s0{fill:#4493f8}.s1{fill:#2058d8}.s2{fill:#db6d28}.s3{fill:#a371f7}.s4{fill:#3fb950}"
    ".s5{fill:#db61a2}.k0{stroke:#4493f8}.k2{stroke:#db6d28}.ring{stroke:#0d1117}}"
    ".m{text-anchor:middle}.e{text-anchor:end}.mute{fill-opacity:.7}</style>"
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
                data.setdefault(machine, {})[cells[0]] = dict(zip(cols, map(num, cells[1:])))
    return data


def parse_short():
    """{"chained" | "independent": {length: {hash: ns}}} from the "Short keys" table."""
    text = open(SRC, encoding="utf-8").read()
    section = text.split("## Short keys", 1)[1].split("\n## ", 1)[0]
    out, cols = {"chained": {}, "independent": {}}, None
    for line in section.splitlines():
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if cells[0] == "length":
            cols, mode = [], None
            for c in cells[1:]:
                if ":" in c:
                    mode, c = (x.strip() for x in c.split(":", 1))
                cols.append((mode, "zxh64" if c == "zxhash" else c))
        elif cols and not set(cells[0]) <= set("-:"):
            for (mode, name), v in zip(cols, cells[1:]):
                out[mode].setdefault(cells[0], {})[name] = num(v)
    if not out["chained"]:
        sys.exit(f"charts.py: no short-key table in {SRC}")
    return out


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


def legend(x, y, names=HASHES, mute=()):
    out = []
    for name in names:
        cls = f"s{HASHES.index(name)}" + (" mute" if name in mute else "")
        out.append(f'<rect class="{cls}" x="{x}" y="{y - 10}" width="24" height="12" rx="3"/>')
        out.append(f'<text x="{x + 32}" y="{y}" class="lg">{name}</text>')
        x += 32 + round(7.4 * len(name)) + 28
    return out


def y_axis(x0, x1, base, top, vmax, step, unit="GB/s"):
    out = []
    for v in range(0, vmax + 1, step):
        y = base - (base - top) * v / vmax
        out.append(f'<path class="grid" d="M{x0} {fmt(round(y, 1))}H{x1}"/>')
        out.append(f'<text x="{x0 - 6}" y="{fmt(round(y + 4, 1))}" class="mu num e">{v}</text>')
    out.append(f'<path class="axis" d="M{x0} {base}H{x1}"/>')
    mid = (base + top) / 2
    out.append(f'<text class="ax mu m" transform="translate(20 {mid}) rotate(-90)">{unit}</text>')
    return out


def svg(w, h, label, body):
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
        f'role="img" aria-label="{label}"><title>{label}</title>{STYLE}'
        f'<rect class="bg" width="{w}" height="{h}" rx="8"/>' + "".join(body) + "</svg>\n"
    )


def chart_l2(data):
    """README: 512 KiB chunks in L2, every machine on one scale."""
    row = "512 KiB, L2"
    names = ["zxh64", "XXH3-64", "rapidhash", "lanehash", "XXH64"]
    W, H = 960, 520
    x0, x1, base, top, vmax, step = 64, 930, 440, 150, 140, 20
    bw, gap = 22, 3
    group = len(names) * bw + (len(names) - 1) * gap
    slot = (x1 - x0) / len(MACHINES)
    b = [
        '<text x="40" y="48" class="t">Throughput on long inputs</text>',
        '<text x="40" y="74" class="st mu">512 KiB chunks in the L2 cache, one core, median GB/s, '
        "higher is better.</text>",
    ]
    others = names[1:]  # zxh64 in full color, the others muted
    b += legend(42, 110, names, others)
    b.append('<text x="920" y="110" class="st mu e">make bench · zxhash 0.1.0</text>')
    b += y_axis(x0, x1, base, top, vmax, step)
    scale = (base - top) / vmax
    for m, (prefix, name, simd) in enumerate(MACHINES):
        vals = machine_rows(data, prefix)[row]
        gx = x0 + slot * m + (slot - group) / 2
        for i, hname in enumerate(names):
            x = gx + i * (bw + gap)
            h = vals[hname] * scale
            cls = f"s{HASHES.index(hname)}" + (" mute" if hname in others else "")
            b.append(bar(round(x, 1), base, bw, round(h, 1), cls))
            if i == 0:
                b.append(
                    f'<text x="{fmt(round(x + bw / 2, 1))}" y="{fmt(round(base - h - 6, 1))}" '
                    f'class="num b m">{vals[hname]:.1f}</text>'
                )
        cx = fmt(round(x0 + slot * m + slot / 2, 1))
        b.append(f'<text x="{cx}" y="{base + 22}" class="pt m">{name}</text>')
        b.append(f'<text x="{cx}" y="{base + 40}" class="pa mu m">{simd}</text>')
    label = (
        "Throughput of zxh64, XXH3-64, rapidhash, lanehash and XXH64 on 512 KiB chunks in L2 "
        "cache, on Apple M3, Neoverse V2, AMD Zen 5, Emerald Rapids and AMD Zen 3"
    )
    return svg(W, H, label, b)


def chart_levels(data):
    """BENCHMARKS: L1, L2 and DRAM side by side, one panel per machine, one scale."""
    rows = [("512 bytes, L1", "L1"), ("64 KiB, L2", "L2"), ("2 MiB, DRAM", "DRAM")]
    names = ["zxh64", "XXH3-64", "rapidhash", "lanehash"]
    W, H = 960, 500
    x0, x1, base, top, vmax, step = 64, 930, 420, 150, 140, 20
    bw, gap, ggap = 8, 2, 10
    group = len(names) * bw + (len(names) - 1) * gap
    panel = (x1 - x0) / len(MACHINES)
    b = [
        '<text x="40" y="48" class="t">Where the data sits</text>',
        '<text x="40" y="74" class="st mu">512-byte chunks in L1, 64 KiB chunks in L2, 2 MiB chunks in '
        "main memory (DRAM). One core, median GB/s, higher is better.</text>",
    ]
    others = names[1:]  # zxh64 in full color, the others muted: the eye follows zxhash
    b += legend(42, 110, names, others)
    b.append('<text x="920" y="110" class="st mu e">make bench · zxhash 0.1.0</text>')
    b += y_axis(x0, x1, base, top, vmax, step)
    scale = (base - top) / vmax
    inner = len(rows) * group + (len(rows) - 1) * ggap
    for m, (prefix, name, simd) in enumerate(MACHINES):
        mrows = machine_rows(data, prefix)
        px = x0 + panel * m
        if m:
            b.append(f'<path class="axis" d="M{fmt(round(px, 1))} {top}V{base}"/>')
        gx0 = px + (panel - inner) / 2
        for r, (row, short) in enumerate(rows):
            gx = gx0 + r * (group + ggap)
            for i, hname in enumerate(names):
                x = gx + i * (bw + gap)
                h = round(mrows[row][hname] * scale, 1)
                cls = f"s{HASHES.index(hname)}" + (" mute" if hname in others else "")
                b.append(bar(round(x, 1), base, bw, h, cls))
            # zxh64's value, above its bar and the next one, which the label overhangs
            v = mrows[row]["zxh64"]
            y = base - max(v, mrows[row][names[1]]) * scale - 5
            b.append(f'<text x="{fmt(round(gx + bw / 2, 1))}" y="{fmt(round(y, 1))}" '
                     f'class="num b m" style="font-size:10px">{v:.1f}</text>')
            cx = fmt(round(gx + group / 2, 1))
            b.append(f'<text x="{cx}" y="{base + 16}" class="mu m">{short}</text>')
        cx = fmt(round(px + panel / 2, 1))
        b.append(f'<text x="{cx}" y="{base + 40}" class="pt m">{name}</text>')
        b.append(f'<text x="{cx}" y="{base + 58}" class="pa mu m">{simd}</text>')
    label = (
        "Throughput of zxh64, XXH3-64, rapidhash and lanehash with data in L1, in L2 "
        "and in main memory, on five CPUs"
    )
    return svg(W, H, label, b)


def hbar(x, y, w, h, cls):
    """A horizontal bar with rounded right corners, anchored to the axis on the left."""
    r = min(3, h / 2, w)
    return (
        f'<path class="{cls}" d="M{fmt(x)} {fmt(y)}h{fmt(w - r)}'
        f"a{fmt(r)} {fmt(r)} 0 0 1 {fmt(r)} {fmt(r)}v{fmt(h - 2 * r)}"
        f'a{fmt(r)} {fmt(r)} 0 0 1 {fmt(-r)} {fmt(r)}h{fmt(-(w - r))}z"/>'
    )


def chart_short(short):
    """BENCHMARKS: short keys on Apple M3, ns per hash. Horizontal, so that it is not read as the
    vertical GB/s charts."""
    names = ["zxh64", "XXH3-64", "rapidhash"]
    W, H = 960, 490
    vmax, step, pw = 20, 5, 330
    bh, gap, pitch, top = 11, 2, 52, 176
    panels = [("chained", "Chained", "each hash seeds the next", 120),
              ("independent", "Independent", "no wait between hashes", 580)]
    b = [
        '<text x="40" y="48" class="t">Short keys</text>',
        '<text x="40" y="74" class="st mu">Apple M3, median ns per hash, lower is better. '
        "Key length in bytes; the last row draws it at random from 1 to 64.</text>",
    ]
    b += legend(42, 110, names)
    b.append('<text x="920" y="110" class="st mu e">zxhash 0.1.0</text>')
    scale = pw / vmax
    for mode, title, note, px in panels:
        rows = short[mode]
        bottom = top + pitch * len(rows) - (pitch - (3 * bh + 2 * gap)) + 8
        b.append(f'<text x="{px}" y="{top - 16}" class="pt">{title} '
                 f'<tspan class="pa mu">{note}</tspan></text>')
        for v in range(0, vmax + 1, step):
            x = fmt(round(px + v * scale, 1))
            b.append(f'<path class="grid" d="M{x} {top - 6}V{bottom}"/>')
            b.append(f'<text x="{x}" y="{bottom + 16}" class="mu num m">{v}</text>')
        b.append(f'<path class="axis" d="M{px} {top - 6}V{bottom}"/>')
        b.append(f'<text x="{fmt(px + pw / 2)}" y="{bottom + 36}" class="ax mu m">ns per hash</text>')
        for r, (length, vals) in enumerate(rows.items()):
            gy = top + r * pitch
            label = "1–64" if "random" in length else length.replace(" bytes", "")
            b.append(f'<text x="{px - 10}" y="{gy + 22}" class="mu num e">{label}</text>')
            for i, hname in enumerate(names):
                y = gy + i * (bh + gap)
                w = vals[hname] * scale
                b.append(hbar(px, y, round(w, 1), bh, f"s{HASHES.index(hname)}"))
                if i == 0:
                    b.append(f'<text x="{fmt(round(px + w + 6, 1))}" y="{y + 10}" '
                             f'class="num b">{vals[hname]:.1f}</text>')
    label = (
        "Nanoseconds per hash of zxh64, XXH3-64 and rapidhash on keys of 8 to 256 bytes on "
        "Apple M3, chained and independent, as horizontal bars"
    )
    return svg(W, H, label, b)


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
    b += legend(42, 110, ["zxh64", "XXH3-64"])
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
            c = HASHES.index(hname)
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
        "Streaming throughput of zxh64 and XXH3-64 when 512 KiB are given in pieces of 64 bytes "
        "to 64 KiB, on five CPUs"
    )
    return svg(W, H, label, b)


def main():
    data, short, stream = parse(), parse_short(), parse_stream()
    os.makedirs(OUT, exist_ok=True)
    for name, draw, src in (
        ("bench-l2.svg", chart_l2, data),
        ("bench-levels.svg", chart_levels, data),
        ("bench-short.svg", chart_short, short),
        ("bench-stream.svg", chart_stream, stream),
    ):
        path = os.path.join(OUT, name)
        with open(path, "w", encoding="utf-8") as f:
            f.write(draw(src))
        print(os.path.relpath(path, ROOT))


if __name__ == "__main__":
    main()
