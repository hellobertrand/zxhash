# SPDX-License-Identifier: BSD-3-Clause
# zxhash - Fast non-cryptographic hash
#
# Copyright (c) Bertrand Lebonnois.
"""Render og.png from tools/og.html, and favicon.ico from src/assets/favicon.svg."""
import pathlib
import struct
from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).resolve().parent
ASSETS = HERE.parent / "src" / "assets"
ICON_SIZES = (16, 32, 48)


def ico(pngs):
    """An .ico file that holds PNG images: {size: bytes}."""
    offset = 6 + 16 * len(pngs)
    entries, images = b"", b""
    for size, png in pngs.items():
        entries += struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(png), offset + len(images))
        images += png
    return struct.pack("<HHH", 0, 1, len(pngs)) + entries + images


with sync_playwright() as p:
    browser = p.chromium.launch()
    page = browser.new_page(viewport={"width": 1200, "height": 630})
    page.goto((HERE / "og.html").as_uri(), wait_until="networkidle")
    page.screenshot(path=str(ASSETS / "og.png"))

    svg = (ASSETS / "favicon.svg").read_text(encoding="utf-8")
    pngs = {}
    for size in ICON_SIZES:
        page.set_viewport_size({"width": size, "height": size})
        page.set_content(f"<style>*{{margin:0}}svg{{display:block;width:{size}px}}</style>{svg}")
        pngs[size] = page.screenshot(omit_background=True)
    (ASSETS / "favicon.ico").write_bytes(ico(pngs))
    browser.close()
