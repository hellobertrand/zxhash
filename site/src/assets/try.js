// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */
// "Try it" on the landing page: hashes a text or a file in the browser, with zxhash.h
// compiled to WebAssembly (src/wasm/try.c). Nothing is uploaded.

async function load(url) {
  const { instance } = await WebAssembly.instantiateStreaming(fetch(url));
  const wasm = instance.exports;
  const input = new Uint8Array(wasm.memory.buffer, wasm.input(), wasm.input_size());
  return {
    init: wasm.init,
    update(bytes) {
      for (let i = 0; i < bytes.length; i += input.length) {
        const piece = bytes.subarray(i, i + input.length);
        input.set(piece);
        wasm.update(piece.length);
      }
    },
    /** In hexadecimal, as zxhsum prints them. */
    digest() {
      const [h32, lo, hi] = new BigUint64Array(wasm.memory.buffer, wasm.digest(), 3);
      const hex = (v, digits) => v.toString(16).padStart(digits, "0");
      return { zxh32: hex(h32, 8), zxh64: hex(lo, 16), zxh128: hex(hi, 16) + hex(lo, 16) };
    },
  };
}

/** The seed as a BigInt, written as for zxhsum -s: decimal, or hexadecimal after 0x. */
function parseSeed(text) {
  const t = text.trim();
  if (!/^(?:\d+|0x[0-9a-f]+)$/i.test(t)) return t ? null : 0n;
  const seed = BigInt(t);
  return seed < 1n << 64n ? seed : null;
}

const count = (n) => (n === 1 ? "1 byte" : `${n.toLocaleString("en-US")} bytes`);

function init(box) {
  const text = box.querySelector("textarea");
  const seedInput = box.querySelector("[data-try-seed]");
  const picker = box.querySelector('input[type="file"]');
  const progress = box.querySelector("progress");
  const status = box.querySelector("[data-try-status]");
  const copied = box.querySelector("[data-try-copied]"); // for screen readers
  const outputs = [...box.querySelectorAll("[data-digest]")];

  const hasher = load(box.getAttribute("data-try"));
  let file = null; // null: hash the text
  let run = 0; // a new run makes the previous one stop

  const show = (digests) => outputs.forEach((el) => {
    el.querySelector("output").textContent = digests ? digests[el.getAttribute("data-digest")] : "\u2014";
    el.querySelector("button").disabled = !digests;
  });

  /** Feeds the file to the hasher. Returns its size, or null if another run took over. */
  async function readFile(h, mine) {
    const reader = file.stream().getReader();
    const { size } = file;
    let done = 0;
    for (;;) {
      const { value, done: end } = await reader.read();
      if (mine !== run) {
        reader.cancel().catch(() => {});
        return null;
      }
      if (end) return done;
      h.update(value);
      done += value.length;
      progress.value = done / size;
    }
  }

  async function refresh() {
    const mine = ++run;
    const name = file ? file.name : "Text";
    progress.hidden = true;
    const seed = parseSeed(seedInput.value);
    seedInput.setAttribute("aria-invalid", String(seed === null));
    if (seed === null) {
      show(null);
      status.textContent = "The seed is a number below 2^64, in decimal or in hexadecimal after 0x.";
      return;
    }
    let h;
    try {
      h = await hasher;
    } catch {
      show(null);
      status.textContent = "The WebAssembly module could not be loaded. It needs a browser with WebAssembly SIMD.";
      return;
    }
    if (mine !== run) return;
    try {
      h.init(seed);
      let size;
      if (file) {
        show(null);
        status.textContent = `Reading ${name}\u2026`;
        progress.value = 0;
        progress.hidden = false;
        size = await readFile(h, mine);
        if (size === null) return;
      } else {
        const bytes = new TextEncoder().encode(text.value);
        h.update(bytes);
        size = bytes.length;
      }
      show(h.digest());
      status.textContent = `${name}, ${count(size)}${file ? "" : " in UTF-8"}`;
    } catch {
      if (mine !== run) return;
      status.textContent = `${name} could not be read.`;
    }
    progress.hidden = true;
  }

  const hashFile = (f) => {
    file = f;
    refresh();
  };

  text.addEventListener("input", () => hashFile(null));
  seedInput.addEventListener("input", refresh);
  box.querySelector("[data-try-file]").addEventListener("click", () => picker.click());
  picker.addEventListener("change", () => {
    if (picker.files.length) hashFile(picker.files[0]);
    picker.value = ""; // so that the same file can be picked again
  });

  // Files only: dropping text in the text area works as usual.
  const hasFiles = (e) => e.dataTransfer.types.includes("Files");
  box.addEventListener("dragover", (e) => {
    if (!hasFiles(e)) return;
    e.preventDefault();
    box.classList.add("dropping");
  });
  box.addEventListener("dragleave", (e) => {
    if (!box.contains(e.relatedTarget)) box.classList.remove("dropping");
  });
  box.addEventListener("drop", (e) => {
    box.classList.remove("dropping");
    if (!hasFiles(e)) return;
    e.preventDefault();
    if (e.dataTransfer.files.length) hashFile(e.dataTransfer.files[0]);
  });

  outputs.forEach((el) => {
    const btn = el.querySelector("button");
    const say = (label) => {
      btn.textContent = label;
      copied.textContent = `${el.getAttribute("data-digest")}: ${label}`;
      setTimeout(() => {
        btn.textContent = "copy";
        copied.textContent = "";
      }, 1500);
    };
    btn.hidden = !navigator.clipboard;
    btn.addEventListener("click", () => {
      navigator.clipboard.writeText(el.querySelector("output").textContent)
        .then(() => say("copied"), () => say("copy failed"));
    });
  });

  box.hidden = false;
  refresh();
}

document.querySelectorAll("[data-try]").forEach(init);
