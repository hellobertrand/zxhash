#!/usr/bin/env node
// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */
// Static site generator for libzxhash.org, derived from the one of libzxc.org.
//
//   node build.mjs            -> writes ./dist
//   node build.mjs --serve    -> builds, then serves ./dist on http://localhost:8080
//
// Inputs read from the zxhash repository (the parent folder, or REPO_ROOT), so the
// site never drifts from the code:
//   src/lib/zxhash.h          library version, and the hasher of the landing page (needs
//                             clang and lld, for WebAssembly)
//   docs/*.md, docs/quality/README.md, src/cli/zxhsum.1.md, CHANGELOG
//                             documentation pages
//   docs/images/*             figures of the docs and of the landing page
//   tests/bench/curves.csv    speeds of the landing page and of /benchmarks.json
//   docs/Doxyfile.in, src/lib/
//                             Doxygen reference in /docs/doxygen/ (needs doxygen)
// and from this folder:
//   src/**                    landing page, styles, scripts, fonts
//
// Only dependency: `marked` (Markdown -> HTML). Highlighting, slugs, link
// rewriting and the sitemap are done here, with no other packages.

import { readFile, writeFile, mkdir, rm, cp, readdir } from "node:fs/promises";
import { createHash } from "node:crypto";
import { existsSync } from "node:fs";
import { spawnSync } from "node:child_process";
import { createServer } from "node:http";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { Marked } from "marked";
import { GROUPS, sizeLabel, speed, view } from "./src/assets/bench.js";

const SITE = path.dirname(fileURLToPath(import.meta.url));
// The zxhash repository this site lives in (its parent folder by default). CI points
// REPO_ROOT at a checkout of the latest release tag, so the docs match the release.
const REPO = path.resolve(process.env.REPO_ROOT || path.join(SITE, ".."));
const SRC = path.join(SITE, "src");
const OUT = path.join(SITE, "dist");
const SITE_URL = (process.env.SITE_URL || "https://libzxhash.org").replace(/\/$/, "");
const GH = "https://github.com/hellobertrand/zxhash";
const BRANCH = process.env.SOURCE_BRANCH || "main";

// ---------------------------------------------------------------------------
// Documentation pages. Order here is the order in the sidebar and on /docs/.
// ---------------------------------------------------------------------------
const DOCS = [
  { group: "Guides", slug: "install", file: "docs/INSTALL.md", title: "Installation",
    blurb: "CMake, pkg-config, release archives, and one binary for several CPUs." },
  { group: "Guides", slug: "benchmarks", file: "docs/BENCHMARKS.md", title: "Benchmarks",
    blurb: "Speed from 1 byte to 2 MiB on six processors, streaming, and where zxhash does not win." },
  { group: "Guides", slug: "quality", file: "docs/quality/README.md", title: "Quality results",
    blurb: "SMHasher3, smhasher and collision tests, with their logs." },
  { group: "Reference", slug: "api", file: "docs/API.md", title: "API reference",
    blurb: "Every function, streaming, compile-time options and run-time dispatch." },
  { group: "Reference", slug: "cli", file: "src/cli/zxhsum.1.md", title: "CLI manual",
    blurb: "The zxhsum(1) manual page: options, output formats, exit status." },
  { group: "Reference", slug: "specification", file: "docs/SPECIFICATION.md", title: "Specification",
    blurb: "The algorithm, precise enough to write another implementation, with reference values." },
  { group: "Project", slug: "changelog", file: "CHANGELOG", title: "Changelog",
    blurb: "What changed in each release." },
];
const DOC_BY_FILE = new Map(DOCS.map((d) => [d.file, d]));

// The Doxygen reference: generated HTML, listed on /docs/ but outside the page chain.
// It has no link back to the site, so it opens in a new tab.
const DOXYGEN = { group: "Reference", href: "/docs/doxygen/", title: "Doxygen reference", newTab: true,
  blurb: "Generated from the headers and sources: every symbol with its documentation and source, searchable." };

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
const esc = (s) => String(s)
  .replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
const unesc = (s) => String(s)
  .replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&quot;/g, '"').replace(/&#39;/g, "'").replace(/&amp;/g, "&");
const reEscape = (s) => String(s).replace(/[.*+?^${}()|[\]\\]/g, "\\$&");

/** GitHub-compatible heading slug, so anchors written for GitHub keep working. */
function slugify(text) {
  return text.trim().toLowerCase()
    .replace(/[^\p{L}\p{M}\p{N}\p{Pc} -]/gu, "")
    .replace(/ /g, "-");
}

async function readRepo(rel) {
  return readFile(path.join(REPO, rel), "utf8");
}

// ---------------------------------------------------------------------------
// Syntax highlighting (tiny, dependency-free, good enough for docs snippets)
// ---------------------------------------------------------------------------
const C_KW = new Set(("auto break case char const continue default do double else enum extern float for goto if " +
  "inline int long register restrict return short signed sizeof static struct switch typedef union unsigned void " +
  "volatile while bool true false NULL size_t ssize_t uint8_t uint16_t uint32_t uint64_t int8_t int16_t int32_t " +
  "int64_t uintptr_t FILE zxh128_t zxh_state_t").split(" "));

const LANGS = {
  clike: [
    [/\/\/[^\n]*/y, "com"],
    [/\/\*[\s\S]*?\*\//y, "com"],
    [/^[ \t]*#[ \t]*\w+[^\n]*/my, "pp"],
    [/"(?:\\.|[^"\\\n])*"/y, "str"],
    [/'(?:\\.|[^'\\\n])+'/y, "str"],
    [/\b(?:0x[0-9a-fA-F]+|\d+(?:\.\d+)?)(?:[uUlLfF]*)\b/y, "num"],
    [/[A-Za-z_]\w*(?=\s*\()/y, "fn"],
    [/[A-Za-z_]\w*/y, (w) => (C_KW.has(w) ? "kw" : null)],
  ],
  sh: [
    [/(?:^|(?<=\s))#[^\n]*/my, "com"],
    [/"(?:\\.|[^"\\])*"/y, "str"],
    [/'[^']*'/y, "str"],
    [/(?:^|(?<=[|;&]\s*)|(?<=\$\())[ \t]*(?:sudo[ \t]+)?[A-Za-z_][\w.-]*/my, "fn"],
    [/(?<=\s)--?[A-Za-z][\w-]*/y, "kw"],
  ],
  cmake: [
    [/#[^\n]*/y, "com"],
    [/"(?:\\.|[^"\\])*"/y, "str"],
    [/[A-Za-z_]\w*(?=\s*\()/y, "fn"],
    [/\b[A-Z][A-Z0-9_]{2,}\b/y, "kw"],
  ],
};
const LANG_ALIAS = { c: "clike", h: "clike", sh: "sh", bash: "sh", cmake: "cmake" };

function highlight(code, lang) {
  const rules = LANGS[LANG_ALIAS[(lang || "").toLowerCase()]];
  if (!rules) return esc(code);
  let out = "", i = 0, plain = "";
  const flush = () => { if (plain) { out += esc(plain); plain = ""; } };
  outer: while (i < code.length) {
    for (const [re, cls] of rules) {
      re.lastIndex = i;
      const m = re.exec(code);
      if (m && m.index === i && m[0].length) {
        const c = typeof cls === "function" ? cls(m[0]) : cls;
        if (c) { flush(); out += `<span class="tok-${c}">${esc(m[0])}</span>`; }
        else plain += m[0];
        i += m[0].length;
        continue outer;
      }
    }
    plain += code[i++];
  }
  flush();
  return out;
}

/** Highlight every <pre class="code" data-lang=".."><code>..</code></pre> in hand-written HTML. */
function highlightHtml(html) {
  return html.replace(/<pre class="code" data-lang="([\w+-]+)"><code>([\s\S]*?)<\/code><\/pre>/g,
    (_, lang, body) => `<pre class="code" data-lang="${lang}"><code>${highlight(unesc(body), lang)}</code></pre>`);
}

// ---------------------------------------------------------------------------
// Markdown rendering with repo-aware links and GitHub-style anchors
// ---------------------------------------------------------------------------
function makeMarkdown(doc) {
  const seen = new Map();
  const toc = [];
  let title = null;
  const baseDir = path.posix.dirname(doc.file);

  function uniqueSlug(text) {
    const base = slugify(text);
    const n = seen.get(base) || 0;
    seen.set(base, n + 1);
    return n ? `${base}-${n}` : base;
  }

  function rewriteHref(href, { image = false } = {}) {
    if (!href) return href;
    if (/^(?:[a-z]+:|#|\/\/)/i.test(href)) {
      // Absolute links back into this repository's docs -> local pages.
      const m = href.match(/^https:\/\/github\.com\/hellobertrand\/zxhash\/blob\/[^/]+\/([^#?]+)(#.*)?$/);
      if (m && DOC_BY_FILE.has(m[1])) return `/docs/${DOC_BY_FILE.get(m[1]).slug}/${m[2] || ""}`;
      return href;
    }
    const [rel, hash = ""] = href.split("#");
    const target = path.posix.normalize(path.posix.join(baseDir, decodeURI(rel)));
    const anchor = hash ? `#${hash}` : "";
    if (DOC_BY_FILE.has(target)) return `/docs/${DOC_BY_FILE.get(target).slug}/${anchor}`;
    if (target === "README.md") {
      // README sections that exist on the landing page; anything else stays on GitHub.
      const onLanding = { "": "", "use-cases": "#use-cases", benchmarks: "#benchmarks", install: "#download",
        "command-line": "#start", quality: "#quality" };
      return hash in onLanding ? `/${onLanding[hash]}` : `${GH}/blob/${BRANCH}/README.md${anchor}`;
    }
    if (target.startsWith("docs/images/")) return `/${target}`;
    if (target.startsWith("..")) return href;
    const kind = image ? "raw" : (path.posix.extname(target) ? "blob" : "tree");
    return `${GH}/${kind}/${BRANCH}/${target}${anchor}`;
  }

  const marked = new Marked({ gfm: true, breaks: doc.slug === "changelog" });
  marked.use({
    // Definition lists of the manual page: a line with the term, then ": definition".
    extensions: [{
      name: "deflist",
      level: "block",
      start: (src) => src.match(/^[^\n]+\n: /m)?.index,
      tokenizer(src) {
        const raw = src.match(/^(?:[^\n]+\n: [^\n]+(?:\n+|$))+/)?.[0];
        if (!raw) return undefined;
        const items = [...raw.matchAll(/([^\n]+)\n: ([^\n]+)/g)]
          .map(([, dt, dd]) => ({ dt: this.lexer.inlineTokens(dt), dd: this.lexer.inlineTokens(dd) }));
        return { type: "deflist", raw, items };
      },
      renderer({ items }) {
        return `<dl>${items.map(({ dt, dd }) =>
          `<dt>${this.parser.parseInline(dt)}</dt><dd>${this.parser.parseInline(dd)}</dd>`).join("\n")}</dl>\n`;
      },
    }],
    renderer: {
      heading({ tokens, depth }) {
        const inner = this.parser.parseInline(tokens);
        const plain = Object.create(this.parser.textRenderer);
        plain.html = () => "";
        plain.image = () => "";
        const text = unesc(this.parser.parseInline(tokens, plain));
        if (depth === 1 && title === null) { title = text; return ""; }
        const id = uniqueSlug(text);
        if (depth === 2 || (depth === 3 && doc.slug !== "changelog" && doc.slug !== "api")) {
          toc.push({ depth, id, text });
        }
        const anchor = depth > 1 ? `<a class="anchor" href="#${id}" aria-label="Link to this section">#</a>` : "";
        return `<h${depth} id="${esc(id)}">${inner}${anchor}</h${depth}>\n`;
      },
      code({ text, lang }) {
        const l = (lang || "").split(/\s+/)[0];
        return `<pre class="code"${l ? ` data-lang="${esc(l)}"` : ""}><code>${highlight(text, l)}</code></pre>\n`;
      },
      link({ href, title: t, tokens }) {
        const inner = this.parser.parseInline(tokens);
        const h = rewriteHref(href);
        const ext = /^https?:/.test(h) ? ' rel="noopener"' : "";
        return `<a href="${esc(h)}"${t ? ` title="${esc(t)}"` : ""}${ext}>${inner}</a>`;
      },
      image({ href, title: t, text }) {
        return `<img src="${esc(rewriteHref(href, { image: true }))}" alt="${esc(text)}"${t ? ` title="${esc(t)}"` : ""} loading="lazy">`;
      },
      table(token) {
        // Let marked build the table, then wrap it so wide tables scroll on phones.
        const html = marked.Renderer.prototype.table.call(this, token);
        return `<div class="table-scroll">${html}</div>\n`;
      },
    },
  });

  return {
    render(md) {
      // The sidebar already lists every section: drop hand-written TOCs.
      let src = md.replace(/^#{2,3}\s+(?:Table of Contents|Contents)\s*\n[\s\S]*?(?=^#{1,6}\s|^---\s*$)/im, "");
      if (doc.slug === "changelog") {
        // The plain-text CHANGELOG has no Markdown headings: make each
        // "[v0.1.0] - date" or "Unreleased" line a section.
        src = src.replace(/^(\[v\d+\.\d+\.\d+\] - .*|Unreleased)$/gm, "## $1");
        // Link PR / issue references to GitHub.
        src = src.replace(/\(#(\d+)\)/g, `([#$1](${GH}/pull/$1))`);
      }
      const html = marked.parse(src);
      return { html, toc, title };
    },
  };
}

// Content hashes for cache busting, so CSS/JS can be cached as immutable.
const ASSET_V = { css: "", js: "", bench: "", try: "", wasm: "" };
// Filled in by build().
const META = { version: "", stars: null, hasWasm: false };

// ---------------------------------------------------------------------------
// Page chrome (masthead with navigation, footer)
// ---------------------------------------------------------------------------
const NAV = [
  ["/#try", "Try it"],
  ["/#benchmarks", "Benchmarks"],
  ["/docs/", "Docs"],
  ["/docs/api/", "API"],
  ["/docs/specification/", "Specification"],
  ["/#quality", "Quality"],
  null, // separator
  ["/#download", "Download"],
  ["/docs/changelog/", "Changelog"],
  ["/#help", "Help"],
  [GH, "Source (GitHub)"],
];

const GH_MARK = `<svg viewBox="0 0 16 16" width="16" height="16" aria-hidden="true"><path fill="currentColor" d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27s1.36.09 2 .27c1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.01 8.01 0 0 0 16 8c0-4.42-3.58-8-8-8Z"/></svg>`;
const STAR_ICON = `<svg viewBox="0 0 16 16" width="14" height="14" role="img" aria-label="stars"><path fill="currentColor" d="M8 .25a.75.75 0 0 1 .673.418l1.882 3.815 4.21.612a.75.75 0 0 1 .416 1.279l-3.046 2.97.719 4.192a.751.751 0 0 1-1.088.791L8 12.347l-3.766 1.98a.75.75 0 0 1-1.088-.79l.72-4.194L.818 6.374a.75.75 0 0 1 .416-1.28l4.21-.611L7.327.668A.75.75 0 0 1 8 .25Z"/></svg>`;

// The GitHub star count: refreshed by site.js, hidden until known.
function starFigure() {
  const n = META.stars === null ? "" : META.stars.toLocaleString("en-US");
  return `<span class="gh-stars" data-gh-stars${META.stars === null ? " hidden" : ""}>${STAR_ICON} <span data-gh-stars-n>${n}</span></span>`;
}

function starSentence() {
  return `If zxhash is useful to you, a <a href="${GH}">star on GitHub</a> helps others find it.`;
}

function header(active) {
  const current = (href) => (active === href ? ' aria-current="page"' : "");
  const links = NAV.filter((item) => META.hasWasm || item?.[0] !== "/#try").map((item) => (item
    ? `<li><a href="${item[0]}"${current(item[0])}>${item[1]}</a></li>`
    : '<li class="sep" aria-hidden="true"></li>')).join("");
  return `<a class="skip" href="#main">Skip to content</a>
<header class="masthead">
  <div class="inner">
    <p class="site-name"><a href="/"${current("/")}><img src="/assets/favicon.svg" width="28" height="28" alt="">zxhash</a></p>
    <nav class="navbar" id="menu" popover aria-label="Main"><ul>${links}</ul></nav>
    <a class="gh-link" href="${GH}">${GH_MARK}<span class="gh-name">GitHub</span>${starFigure()}</a>
    <button type="button" class="menu-btn" popovertarget="menu">Menu</button>
  </div>
</header>`;
}

function footer() {
  const today = new Date().toISOString().slice(0, 10);
  return `<footer class="footer">
  <div class="inner">
    <p><a href="#main">Back to top</a></p>
    <p><a href="${GH}/security/policy">Security policy</a></p>
    <p>Machine-readable: <a href="/llms.txt">llms.txt</a>, <a href="/benchmarks.json">benchmarks.json</a></p>
    <p>Copyright &copy; 2026 Bertrand Lebonnois.</p>
    <p>zxhash is free software, released under the BSD 3-Clause License. This site is generated from the <a href="${GH}">zxhash repository</a>; please report problems with it on the <a href="${GH}/issues">issue tracker</a>.</p>
    <p>Updated: ${today} (zxhash ${esc(META.version)})</p>
  </div>
</footer>`;
}

function docBody(doc, { html, toc, title }, version) {
  const t = esc(title || doc.title);
  const meta = `<p class="doc-meta">zxhash ${esc(version)}. Generated from <a href="${GH}/blob/${BRANCH}/${doc.file}"><code>${esc(doc.file)}</code></a>; corrections are welcome as <a href="${GH}/edit/main/${doc.file}">pull requests</a>. ${starSentence()}</p>`;
  const contents = doc.slug === "changelog" ? "" : contentsBlock(toc);
  const pagesNav = DOCS.map((d) => `<li><a href="/docs/${d.slug}/"${d === doc ? ' aria-current="page"' : ""}>${esc(d.title)}</a></li>`).join("");
  return `<div class="inner doc">
<aside class="side"><nav class="pages" aria-label="Documentation"><ul>${pagesNav}</ul></nav>${contents}</aside>
<article class="prose">
<h1>${t}</h1>
${meta}
${html}
<hr>
${nodeNav(doc)}
</article>
</div>`;
}

function layout({ title, description, urlPath, body, active, jsonLd, modules = "" }) {
  const canonical = SITE_URL + urlPath;
  const fullTitle = urlPath === "/" ? title : `${title} - zxhash`;
  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>${esc(fullTitle)}</title>
<meta name="description" content="${esc(description)}">
<link rel="canonical" href="${canonical}">
<meta property="og:type" content="website">
<meta property="og:site_name" content="zxhash">
<meta property="og:title" content="${esc(fullTitle)}">
<meta property="og:description" content="${esc(description)}">
<meta property="og:url" content="${canonical}">
<meta property="og:image" content="${SITE_URL}/assets/og.png">
<meta property="og:image:width" content="1200">
<meta property="og:image:height" content="630">
<meta name="twitter:card" content="summary_large_image">
<link rel="icon" href="/favicon.ico" sizes="48x48">
<link rel="icon" href="/assets/favicon.svg" type="image/svg+xml">
<link rel="stylesheet" href="/assets/site.css?v=${ASSET_V.css}">
<script src="/assets/site.js?v=${ASSET_V.js}" defer></script>${modules}
${jsonLd ? `<script type="application/ld+json">${JSON.stringify(jsonLd)}</script>` : ""}
</head>
<body>
${header(active)}
<main id="main">
${body}
</main>
${footer()}
</body>
</html>
`;
}

// ---------------------------------------------------------------------------
// Landing page pieces generated from tests/bench/curves.csv
// ---------------------------------------------------------------------------
// Order and names of the processors. One that is only in the CSV comes last, under its name there.
const CPUS = [
  ["Apple M3", "Apple M3", "NEON", "Clang 21"],
  ["Neoverse V2", "Arm Neoverse V2", "SVE2", "GCC 14.4"],
  ["EPYC 9B45", "AMD EPYC 9B45 (Zen 5)", "AVX-512", "GCC 14.4"],
  ["EPYC 7B13", "AMD EPYC 7B13 (Zen 3)", "AVX2", "GCC 14.4"],
  ["Loongson 3C5000L", "Loongson 3C5000L", "LASX", "GCC 14.2"],
  ["SpacemiT X60", "SpacemiT X60", "RVV", "GCC 14.2"],
];
// Size of the inputs in the headline figures and the tables, as in the README.
const HEADLINE = 512 * 1024;

/** [{ id, label, simd, detail, rows: [{ bytes, zxh64, ... }] }] */
function parseCurves(csv) {
  const [head, ...lines] = csv.trim().split(/\r?\n/).map((l) => l.split(","));
  const missing = ["cpu", "bytes", ...GROUPS.flat()].filter((c) => !head.includes(c));
  if (missing.length) throw new Error(`curves.csv: no column ${missing.join(", ")}`);
  const byCpu = new Map();
  for (const cells of lines) {
    const { cpu, ...row } = Object.fromEntries(head.map((c, i) => [c, i ? Number(cells[i]) : cells[i]]));
    if (Object.values(row).some((v) => !(v > 0))) throw new Error(`curves.csv: bad line ${cells.join(",")}`);
    if (!byCpu.has(cpu)) byCpu.set(cpu, []);
    byCpu.get(cpu).push(row);
  }
  const known = CPUS.filter(([id]) => byCpu.has(id));
  const others = [...byCpu.keys()].filter((id) => !CPUS.some(([k]) => k === id)).map((id) => [id, id]);
  return [...known, ...others].map(([id, label, simd, compiler]) => {
    const rows = byCpu.get(id).sort((a, b) => a.bytes - b.bytes);
    if (!rows.some((r) => r.bytes === HEADLINE)) throw new Error(`curves.csv: no ${HEADLINE}-byte line for ${id}`);
    return { id, label, simd, detail: [label, simd, compiler].filter(Boolean).join(", "), rows };
  });
}

const headline = (cpu) => cpu.rows.find((r) => r.bytes === HEADLINE);
// Colour of a hash, as in the SVG charts: one per library.
const FAMILY = { zxh64: "own", zxh128: "own", "XXH3-64": "xxh3", "XXH3-128": "xxh3", rapidhash: "rapidhash",
  lanehash: "lanehash", lanehash128: "lanehash", XXH64: "xxh64" };

function renderFigure(cpus) {
  const first = cpus[0];
  const at = first.rows.indexOf(headline(first));
  const v = view(first.rows[at]);
  const size = sizeLabel(HEADLINE);
  const bar = (h) => `<div class="bar ${FAMILY[h]}" data-hash="${h}">
          <div class="bar-label"><span class="hash">${h}</span><span class="val">${v.bars[h].text}</span></div>
          <div class="track"><div class="fill" style="--w:${v.bars[h].w}"></div></div>
        </div>`;
  const groups = GROUPS.map((g, i) => `<div class="tier">
      <div class="tier-name">${i ? "128" : "64"} bits<small>chunks of <span data-size>${size}</span></small></div>
      <div class="bars">
        ${g.map(bar).join("\n        ")}
        <div class="gain" data-verdict>${v.verdicts[i]}</div>
      </div>
    </div>`).join("\n    ");
  const radios = cpus.map((c, i) => `<label><input type="radio" name="cpu" value="${i}"${i ? "" : " checked"}> ${esc(c.label)}</label>`).join("\n        ");
  // Read back by bench.js: each line is [bytes, ...speeds in the order of GROUPS].
  const data = esc(JSON.stringify(cpus.map(({ detail, rows }) => ({
    detail, rows: rows.map((r) => [r.bytes, ...GROUPS.flat().map((h) => r[h])]) }))));
  return `<figure class="bench" data-bench="${data}">
    <p class="bench-title">Speed by processor and input size</p>
    <div class="controls" data-bench-controls hidden>
      <fieldset>
        <legend>Processor:</legend>
        ${radios}
      </fieldset>
      <label class="size">Input size <input type="range" min="0" max="${first.rows.length - 1}" value="${at}" aria-valuetext="${size}"> <output data-size>${size}</output></label>
    </div>
    ${groups}
    <figcaption>Figure 1. Median speed on one core, with the data already in the CPU cache; longer bars are faster, relative to the fastest hash shown. <span data-cpu-detail>${esc(first.detail)}</span>, <code>make bench</code>, zxhash ${esc(META.version)}. How it is measured, and every number: <a href="/docs/benchmarks/">benchmarks</a>, <a href="/benchmarks.json">JSON</a>.</figcaption>
  </figure>`;
}

/** Headline figures of the landing page. */
function renderHeroFacts(cpus) {
  const ratios = cpus.map((c) => headline(c).zxh64 / headline(c)["XXH3-64"]);
  const facts = [
    [`${speed(headline(cpus[0]).zxh64)} GB/s`, `hashed on one core of an ${esc(cpus[0].label)}, with the data in cache`],
    [`${Math.min(...ratios).toFixed(2)}&times; to ${Math.max(...ratios).toFixed(2)}&times;`, `the speed of XXH3-64 on the ${cpus.length} processors measured, with chunks of ${sizeLabel(HEADLINE)}`],
    ["252 / 252", 'tests of SMHasher3 passed, at 32, 64 and 128 bits'],
  ];
  return `<dl class="facts">${facts.map(([n, t]) => `<div><dt>${n}</dt><dd>${t}</dd></div>`).join("")}</dl>`;
}

function renderBenchTable(cpus, hashes) {
  const rows = cpus.map((c) => {
    const row = headline(c);
    const best = Math.max(...hashes.map((h) => row[h]));
    const cells = hashes.map((h, i) => {
      const n = speed(row[h]);
      return `<td class="num${i ? "" : " own"}">${row[h] === best ? `<b>${n}</b>` : n}</td>`;
    }).join("");
    return `<tr><th scope="row">${esc(c.label)}${c.simd ? ` <small>${esc(c.simd)}</small>` : ""}</th>${cells}</tr>`;
  }).join("\n");
  return `<div class="table-scroll"><table>
    <thead><tr><th scope="col">Processor</th>${hashes.map((h) => `<th scope="col" class="num">${h}</th>`).join("")}</tr></thead>
    <tbody>${rows}</tbody>
  </table></div>`;
}

/** "Try it": the hasher in the page, run by try.js. */
function renderTry() {
  const row = (name) => `<div class="digest" data-digest="${name}"><code>${name}</code><output>&mdash;</output><button type="button" class="copy" aria-label="Copy ${name}" disabled>copy</button></div>`;
  return `<h2 id="try">Try it</h2>

<p>This is <code>zxhash.h</code> ${esc(META.version)} compiled to WebAssembly, running in your browser: nothing is uploaded. The results are those of the C functions and of <code>zxhsum</code>, so you can check another implementation against them.</p>
<noscript><p>It needs JavaScript.</p></noscript>
<div class="try" data-try="/assets/zxhash.wasm?v=${ASSET_V.wasm}" hidden>
  <textarea aria-label="Text to hash" spellcheck="false" autocomplete="off" autocapitalize="off">Hello, zxhash!</textarea>
  <div class="try-source">
    <button type="button" data-try-file>Hash a file&hellip;</button><input type="file" hidden>
    <span class="note">or drop one here</span>
    <label class="seed">Seed <input type="text" data-try-seed value="0" spellcheck="false" autocomplete="off" autocapitalize="off"></label>
  </div>
  <div class="try-status"><span data-try-status role="status"></span><progress max="1" aria-label="Part of the file read" hidden></progress></div>
  ${["zxh32", "zxh64", "zxh128"].map(row).join("\n  ")}
  <span class="copied" data-try-copied role="status"></span>
</div>`;
}

/** llms.txt: the documentation index and the headline speeds, as Markdown. */
function renderLlms(template, cpus, entries, version) {
  const hashes = GROUPS.flat();
  const table = [
    `GB/s on one core, chunks of ${sizeLabel(HEADLINE)} already in the CPU cache. Other sizes: [benchmarks.json](${SITE_URL}/benchmarks.json).`,
    "", `| Processor | ${hashes.join(" | ")} |`, `| --- |${" ---: |".repeat(hashes.length)}`,
    ...cpus.map((c) => `| ${c.label}${c.simd ? `, ${c.simd}` : ""} | ${hashes.map((h) => speed(headline(c)[h])).join(" | ")} |`)].join("\n");
  const docs = entries.map((d) => `- [${d.title}](${SITE_URL}${d.href}): ${d.blurb}`).join("\n");
  return template
    .replaceAll("{{VERSION}}", version)
    .replace("{{DOCS}}", () => docs)
    .replace("{{BENCH}}", () => table);
}

// ---------------------------------------------------------------------------
// Docs chrome
// ---------------------------------------------------------------------------
function nodeNav(doc) {
  const i = DOCS.indexOf(doc);
  const prev = DOCS[i - 1], next = DOCS[i + 1];
  const parts = [];
  if (next) parts.push(`Next: <a href="/docs/${next.slug}/" rel="next">${esc(next.title)}</a>`);
  if (prev) parts.push(`Previous: <a href="/docs/${prev.slug}/" rel="prev">${esc(prev.title)}</a>`);
  parts.push(`Up: <a href="/docs/" rel="up">Documentation</a>`);
  return `<div class="nodenav">${parts.join(", ")}</div>`;
}

function contentsBlock(toc) {
  if (toc.length < 3) return "";
  const items = [];
  for (const t of toc) {
    if (t.depth === 2) items.push({ ...t, kids: [] });
    else if (items.length) items[items.length - 1].kids.push(t);
  }
  const li = (t) => `<li><a href="#${esc(t.id)}">${esc(t.text)}</a>${t.kids && t.kids.length ? `<ul>${t.kids.map(li).join("")}</ul>` : ""}</li>`;
  return `<div class="contents" id="contents"><h2>On this page</h2><ul>${items.map(li).join("")}</ul></div>`;
}

// ---------------------------------------------------------------------------
// Doxygen reference
// ---------------------------------------------------------------------------
/** Runs Doxygen on docs/Doxyfile.in into OUT/docs/doxygen. Returns false if skipped. */
async function buildDoxygen(version) {
  const tpl = path.join(REPO, "docs/Doxyfile.in");
  if (!existsSync(tpl)) { console.warn("skip: docs/Doxyfile.in not found"); return false; }
  // The @VAR@ CMake would substitute, then the overrides for the site (last assignment wins).
  const conf = (await readFile(tpl, "utf8"))
    .replaceAll("@PROJECT_NAME@", "zxhash")
    .replaceAll("@PROJECT_VERSION@", version)
    .replaceAll("@PROJECT_DESCRIPTION@", "Fast non-cryptographic hash in a single C header") +
    `\nOUTPUT_DIRECTORY = "${path.join(OUT, "docs")}"\nHTML_OUTPUT = doxygen\nQUIET = YES\nWARNINGS = NO\nWARN_IF_INCOMPLETE_DOC = NO\nWARN_NO_PARAMDOC = NO\n`;
  const bin = process.env.DOXYGEN || "doxygen";
  const r = spawnSync(bin, ["-"], { cwd: REPO, input: conf, stdio: ["pipe", "inherit", "inherit"] });
  if (r.error) {
    // CI must publish the reference; a local preview can do without it.
    if (process.env.CI) throw new Error(`${bin} not found: ${r.error.message}`);
    console.warn(`skip: ${bin} not found, no Doxygen reference`);
    return false;
  }
  if (r.status !== 0) throw new Error(`${bin} exited with status ${r.status}`);
  return true;
}

// ---------------------------------------------------------------------------
// WebAssembly module of "Try it"
// ---------------------------------------------------------------------------
/** Compiles src/wasm/try.c with the zxhash.h of REPO. Returns false if skipped. */
function buildWasm(out) {
  // Apple's clang has no WebAssembly target: the one of Emscripten will do, if installed.
  const emscripten = spawnSync("em-config", ["LLVM_ROOT"], { encoding: "utf8" }).stdout?.trim();
  const bins = process.env.CLANG ? [process.env.CLANG] : ["clang", ...(emscripten ? [path.join(emscripten, "clang")] : [])];
  const args = ["--target=wasm32", "-std=c99", "-O3", "-msimd128", "-mbulk-memory", "-ffreestanding", "-nostdlib",
    "-Wl,--no-entry", "-Wl,--strip-all", `-I${path.join(REPO, "src/lib")}`, "-o", out, path.join(SRC, "wasm/try.c")];
  const errors = [];
  for (const bin of bins) {
    const r = spawnSync(bin, args, { encoding: "utf8" });
    if (r.status === 0) return true;
    errors.push(`${bin}: ${(r.error?.message || r.stderr).trim()}`);
  }
  // CI must publish it; a local preview can do without it.
  if (process.env.CI) throw new Error(`No WebAssembly module\n${errors.join("\n")}`);
  console.warn(`skip: no "Try it", it needs clang and lld with the WebAssembly target\n${errors.join("\n")}`);
  return false;
}

// ---------------------------------------------------------------------------
// Build
// ---------------------------------------------------------------------------
// Star count at build time, so the footer reads right without JavaScript;
// site.js refreshes it in the browser. Optional: an offline or rate-limited build omits it.
async function githubStars() {
  try {
    const headers = { Accept: "application/vnd.github+json", "User-Agent": "libzxhash.org-build" };
    if (process.env.GITHUB_TOKEN) headers.Authorization = `Bearer ${process.env.GITHUB_TOKEN}`;
    const res = await fetch("https://api.github.com/repos/hellobertrand/zxhash", { headers, signal: AbortSignal.timeout(5000) });
    if (!res.ok) return null;
    const n = (await res.json()).stargazers_count;
    return Number.isInteger(n) ? n : null;
  } catch {
    return null;
  }
}

async function build() {
  const t0 = Date.now();
  if (!existsSync(path.join(REPO, "src/lib/zxhash.h"))) {
    throw new Error(`No zxhash checkout at ${REPO}. Set REPO_ROOT to a checkout of hellobertrand/zxhash.`);
  }
  await rm(OUT, { recursive: true, force: true });
  await mkdir(OUT, { recursive: true });

  const lib = await readRepo("src/lib/zxhash.h");
  const version = ["MAJOR", "MINOR", "PATCH"]
    .map((k) => (lib.match(new RegExp(`#define\\s+ZXH_VERSION_${k}\\s+(\\d+)`)) || [])[1]).join(".");
  if (!/^\d+\.\d+\.\d+$/.test(version)) throw new Error("Could not read version from src/lib/zxhash.h");
  const cpus = parseCurves(await readRepo("tests/bench/curves.csv"));
  // "[v0.1.0] - date"
  const releaseDate = ((await readRepo("CHANGELOG"))
    .match(new RegExp(`^\\[v${reEscape(version)}\\] - (\\d{4}-\\d{2}-\\d{2})`, "m")) || [])[1] || "";
  META.version = version;
  META.stars = await githubStars();

  const hash8 = async (f, dir = SRC) => createHash("sha256").update(await readFile(path.join(dir, f))).digest("hex").slice(0, 8);
  ASSET_V.css = await hash8("assets/site.css");
  ASSET_V.js = await hash8("assets/site.js");
  ASSET_V.bench = await hash8("assets/bench.js");
  ASSET_V.try = await hash8("assets/try.js");

  const pages = [];
  const write = async (urlPath, html) => {
    const file = urlPath.endsWith("/") ? path.join(OUT, urlPath, "index.html") : path.join(OUT, urlPath);
    await mkdir(path.dirname(file), { recursive: true });
    await writeFile(file, html);
    if (urlPath.endsWith("/")) pages.push(urlPath);
  };

  // Static assets
  await cp(path.join(SRC, "assets"), path.join(OUT, "assets"), { recursive: true });
  await cp(path.join(SRC, "_headers"), path.join(OUT, "_headers"));
  await cp(path.join(SRC, "assets/favicon.ico"), path.join(OUT, "favicon.ico"));
  await cp(path.join(REPO, "docs/images"), path.join(OUT, "docs/images"), { recursive: true });
  META.hasWasm = buildWasm(path.join(OUT, "assets/zxhash.wasm"));
  if (META.hasWasm) ASSET_V.wasm = await hash8("assets/zxhash.wasm", OUT);

  // Landing page
  const landing = (await readFile(path.join(SRC, "index.html"), "utf8"))
    .replaceAll("{{VERSION}}", esc(version))
    .replaceAll("{{RELEASE_DATE}}", releaseDate ? `, released on ${releaseDate}` : "")
    .replaceAll("{{STARS}}", () => starSentence())
    .replace("{{HERO_FACTS}}", () => renderHeroFacts(cpus))
    .replace("{{BENCH_FIGURE}}", () => renderFigure(cpus))
    .replace("{{TRY}}", () => (META.hasWasm ? renderTry() : ""))
    .replace("{{BENCH_TABLE_64}}", () => renderBenchTable(cpus, GROUPS[0]))
    .replace("{{BENCH_TABLE_128}}", () => renderBenchTable(cpus, GROUPS[1]));
  await write("/", layout({
    title: "zxhash: Very fast non-cryptographic hash in one C header",
    description: "zxhash is a very fast 32, 64 and 128-bit non-cryptographic hash for bulk data: one C99 header, no dependency, streaming, and SIMD on x86, ARM, RISC-V, LoongArch and WebAssembly.",
    urlPath: "/",
    body: highlightHtml(landing),
    active: "/",
    modules: `\n<script type="module" src="/assets/bench.js?v=${ASSET_V.bench}"></script>` +
      (META.hasWasm ? `\n<script type="module" src="/assets/try.js?v=${ASSET_V.try}"></script>` : ""),
    jsonLd: {
      "@context": "https://schema.org",
      "@type": "SoftwareSourceCode",
      name: "zxhash",
      alternateName: "libzxhash",
      description: "Very fast non-cryptographic 32, 64 and 128-bit hash in a single C99 header.",
      codeRepository: GH,
      programmingLanguage: "C",
      license: "https://opensource.org/license/bsd-3-clause",
      version,
      author: { "@type": "Person", name: "Bertrand Lebonnois" },
      url: SITE_URL + "/",
    },
  }));

  // Documentation pages
  for (const doc of DOCS) {
    const abs = path.join(REPO, doc.file);
    if (!existsSync(abs)) { console.warn(`skip: ${doc.file} not found`); continue; }
    const { html, toc, title } = makeMarkdown(doc).render(await readFile(abs, "utf8"));
    const body = docBody(doc, { html, toc, title }, version);
    await write(`/docs/${doc.slug}/`, layout({
      title: doc.title,
      description: doc.blurb,
      urlPath: `/docs/${doc.slug}/`,
      body,
      active: NAV.some((item) => item?.[0] === `/docs/${doc.slug}/`) ? `/docs/${doc.slug}/` : "/docs/",
    }));
  }

  // Doxygen reference
  const entries = DOCS.map((d) => ({ ...d, href: `/docs/${d.slug}/` }));
  if (await buildDoxygen(version)) {
    entries.push(DOXYGEN);
    pages.push(DOXYGEN.href);
  }

  // Docs index, by group
  const groups = [...new Set(entries.map((d) => d.group))];
  const lists = groups.map((g) => `<h2>${esc(g)}</h2>
<dl class="doclist">
${entries.filter((d) => d.group === g).map((d) => `  <div><dt><a href="${d.href}"${d.newTab ? ' target="_blank" rel="noopener"' : ""}>${esc(d.title)}</a></dt>\n  <dd>${esc(d.blurb)}</dd></div>`).join("\n")}
</dl>`).join("\n");
  await write("/docs/", layout({
    title: "Documentation",
    description: "zxhash documentation: installation, API reference, zxhsum manual, specification, benchmarks and quality results.",
    urlPath: "/docs/",
    active: "/docs/",
    body: `<div class="inner">
<h1>zxhash documentation</h1>
<p>This documentation describes zxhash ${esc(version)}. It is generated from the source repository, so it always matches the released code. If you are new to zxhash, start with the <a href="/#start">quick start</a> and then the <a href="/docs/api/">API reference</a>.</p>
<p class="doc-meta">${starSentence()}</p>
${lists}
</div>`,
  }));

  // 404
  const nf = layout({
    title: "Page not found",
    description: "This page does not exist.",
    urlPath: "/404.html",
    active: "",
    body: `<div class="inner"><h1>Page not found</h1><p>There is no page at this address. It may be mistyped, or the page may have moved.</p><p>Try the <a href="/">home page</a> or the <a href="/docs/">documentation</a>.</p></div>`,
  });
  await writeFile(path.join(OUT, "404.html"), nf.replace('<meta name="description"', '<meta name="robots" content="noindex">\n<meta name="description"'));

  // SEO + hosting files
  const today = new Date().toISOString().slice(0, 10);
  await writeFile(path.join(OUT, "sitemap.xml"),
    `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n` +
    pages.map((p) => `  <url><loc>${SITE_URL}${p}</loc><lastmod>${today}</lastmod></url>`).join("\n") +
    `\n</urlset>\n`);
  await writeFile(path.join(OUT, "llms.txt"),
    renderLlms(await readFile(path.join(SRC, "llms.txt"), "utf8"), cpus, entries, version));
  await writeFile(path.join(OUT, "benchmarks.json"), JSON.stringify({
    version, unit: "GB/s", conditions: "one core, median, data already in the CPU cache",
    cpus: cpus.map(({ label, simd, rows }) => ({ cpu: label, simd, results: rows })),
  }) + "\n");
  await writeFile(path.join(OUT, "robots.txt"), `User-agent: *\nAllow: /\n\nSitemap: ${SITE_URL}/sitemap.xml\n`);

  console.log(`built ${pages.length} pages for zxhash ${version} in ${Date.now() - t0} ms -> ${path.relative(process.cwd(), OUT) || "."}`);
}

// ---------------------------------------------------------------------------
// Local preview server (no dependency)
// ---------------------------------------------------------------------------
const TYPES = { ".html": "text/html; charset=utf-8", ".css": "text/css", ".js": "text/javascript", ".svg": "image/svg+xml",
  ".png": "image/png", ".woff2": "font/woff2", ".json": "application/json", ".xml": "application/xml", ".txt": "text/plain; charset=utf-8", ".ico": "image/x-icon",
  ".wasm": "application/wasm" };

async function serve(port = Number(process.env.PORT) || 8080) {
  // The whole site is read first: requests are compared with this list, and never open a file.
  const files = [];
  for (const e of await readdir(OUT, { recursive: true, withFileTypes: true })) {
    if (!e.isFile()) continue;
    const file = path.join(e.parentPath, e.name);
    const url = `/${path.relative(OUT, file).split(path.sep).join("/")}`;
    const type = TYPES[path.extname(file)] || "application/octet-stream";
    const body = await readFile(file);
    files.push({ url, type, body });
    if (e.name === "index.html") files.push({ url: url.slice(0, -e.name.length), type, body });
  }
  const notFound = files.find((f) => f.url === "/404.html");
  createServer((req, res) => {
    let p = null;
    try { p = decodeURIComponent(new URL(req.url, "http://x").pathname); } catch { /* not found */ }
    const found = files.find((f) => f.url === p || f.url === `${p}/`);
    const { type, body } = found || notFound;
    res.writeHead(found ? 200 : 404, { "content-type": type });
    res.end(body);
  }).listen(port, "127.0.0.1", () => console.log(`preview on http://localhost:${port}`));
}

await build();
if (process.argv.includes("--serve")) await serve();
