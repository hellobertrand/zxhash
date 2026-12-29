// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */
// libzxhash.org: small progressive enhancements. Every page works without this file.
(function () {
  "use strict";

  // Copy buttons on code blocks.
  if (navigator.clipboard) {
    document.querySelectorAll("pre.code").forEach(function (pre) {
      var btn = document.createElement("button");
      btn.type = "button";
      btn.className = "copy";
      btn.textContent = "copy";
      var say = function (text) {
        btn.textContent = text;
        setTimeout(function () { btn.textContent = "copy"; }, 1500);
      };
      btn.addEventListener("click", function () {
        var code = pre.querySelector("code");
        navigator.clipboard.writeText((code || pre).innerText.replace(/\n$/, ""))
          .then(function () { say("copied"); }, function () { say("copy failed"); });
      });
      pre.appendChild(btn);
    });
  }

  // Narrow screens: close the menu after following a link to the same page,
  // or when the window becomes wide enough for the full row.
  var menu = document.getElementById("menu");
  if (menu && menu.hidePopover) {
    var closeMenu = function () { if (menu.matches(":popover-open")) menu.hidePopover(); };
    menu.addEventListener("click", function (e) { if (e.target.closest("a")) closeMenu(); });
    window.matchMedia("(max-width: 70rem)").addEventListener("change", closeMenu);
  }

  // GitHub star count: refresh the build-time figure,
  // at most once an hour per browser.
  var stars = document.querySelectorAll("[data-gh-stars]");
  if (stars.length && window.fetch) {
    var CACHE = "zxhash-gh-stars", HOUR = 3600 * 1000;
    var show = function (n) {
      stars.forEach(function (el) {
        el.querySelector("[data-gh-stars-n]").textContent = n.toLocaleString("en-US");
        el.hidden = false;
      });
    };
    var cached = null;
    try { cached = JSON.parse(localStorage.getItem(CACHE)); } catch (e) { cached = null; }
    if (cached && typeof cached.n === "number" && Date.now() - cached.t < HOUR) {
      show(cached.n);
    } else {
      fetch("https://api.github.com/repos/hellobertrand/zxhash")
        .then(function (r) { return r.ok ? r.json() : null; })
        .then(function (d) {
          if (!d || typeof d.stargazers_count !== "number") return;
          show(d.stargazers_count);
          try { localStorage.setItem(CACHE, JSON.stringify({ n: d.stargazers_count, t: Date.now() })); } catch (e) {}
        })
        .catch(function () {});
    }
  }
})();
