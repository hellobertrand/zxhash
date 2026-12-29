// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */
// Figure 1 of the landing page. build.mjs imports this module to write the default
// view in the page; the browser runs it to switch processor and input size.

/** Hashes compared together, zxhash first. */
export const GROUPS = [
  ["zxh64", "XXH3-64", "rapidhash", "lanehash", "XXH64"],
  ["zxh128", "XXH3-128", "lanehash128"],
];

/** Three digits, as in docs/BENCHMARKS.md. */
export function speed(v) {
  return v.toFixed(v >= 10 ? 1 : v >= 1 ? 2 : 3);
}

export function sizeLabel(bytes) {
  if (bytes >= 1 << 20) return `${bytes / (1 << 20)} MiB`;
  if (bytes >= 1024) return `${bytes / 1024} KiB`;
  return bytes === 1 ? "1 byte" : `${bytes} bytes`;
}

/** One sentence on the first hash of a group against the others. */
function verdict(row, [own, ...others]) {
  const best = others.reduce((a, b) => (row[b] > row[a] ? b : a));
  const x = row[own] / row[best];
  const pct = Math.round(x * 100);
  if (pct < 100) return `<b>${best} is ahead here</b>: ${own} runs at ${pct}&#8239;% of its speed.`;
  if (pct === 100) return `<b>${own} and ${best} are level here.</b>`;
  return `<b>${x.toFixed(2)}&times; the speed of ${best}</b>, the fastest of the others here.`;
}

/** What to show for one line of the results: {hash: GB/s}. Bars are relative to the fastest hash. */
export function view(row) {
  const max = Math.max(...GROUPS.flat().map((h) => row[h]));
  const bars = {};
  for (const h of GROUPS.flat()) bars[h] = { w: +(row[h] / max).toFixed(4), text: `${speed(row[h])} GB/s` };
  return { bars, verdicts: GROUPS.map((g) => verdict(row, g)) };
}

function init(fig) {
  const cpus = JSON.parse(fig.getAttribute("data-bench"));
  const size = fig.querySelector('input[type="range"]');
  const update = () => {
    const cpu = cpus[fig.querySelector('input[name="cpu"]:checked').value];
    const [bytes, ...speeds] = cpu.rows[size.value];
    const v = view(Object.fromEntries(GROUPS.flat().map((h, i) => [h, speeds[i]])));
    const label = sizeLabel(bytes);
    size.setAttribute("aria-valuetext", label);
    fig.querySelectorAll("[data-size]").forEach((el) => { el.textContent = label; });
    fig.querySelector("[data-cpu-detail]").textContent = cpu.detail;
    fig.querySelectorAll("[data-hash]").forEach((el) => {
      const bar = v.bars[el.getAttribute("data-hash")];
      el.querySelector(".fill").style.setProperty("--w", bar.w);
      el.querySelector(".val").textContent = bar.text;
    });
    fig.querySelectorAll("[data-verdict]").forEach((el, i) => { el.innerHTML = v.verdicts[i]; });
  };
  fig.addEventListener("input", update);
  fig.querySelector("[data-bench-controls]").hidden = false;
  update(); // the browser may have kept the controls of an earlier visit
}

if (typeof document !== "undefined") document.querySelectorAll("[data-bench]").forEach(init);
