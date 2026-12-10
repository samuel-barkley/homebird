#!/usr/bin/env python3
# Copyright (c) 2026, the Homebird developers.
#
# SPDX-License-Identifier: BSD-2-Clause

"""Draws the placeholder Homebird icons, until there is real artwork.

The mark is a plain bird made of ellipses and triangles. It is not derived from the Ladybird logo, which is
trademarked. Run this from anywhere; it needs ImageMagick (`magick`) with its SVG renderer, and rewrites:

  UI/Icons/homebird/homebird.png, homebird-private.png        (the Qt window icons)
  Meta/CMake/freedesktop/org.homebird.Homebird.svg            (the Linux icon)
  UI/Icons/homebird/macos/app_icon.iconset/*.png              (macOS and Windows icons)
  UI/Icons/homebird/macos/AppIcon.icon/Assets/mark*.svg       (macOS Icon Composer layers)
"""

import pathlib
import subprocess

SOURCE_DIR = pathlib.Path(__file__).resolve().parents[3]
ICONS = SOURCE_DIR / "UI" / "Icons" / "homebird"

TEAL_TOP = "#2bb5a0"
TEAL_BOTTOM = "#126b75"
NIGHT_TOP = "#3a3552"
NIGHT_BOTTOM = "#1a1730"

# The bird, in a 1024x1024 box. The wing and the eye are cut out of it, so the background shows through.
BIRD_SHAPES = """
    <ellipse cx="470" cy="600" rx="290" ry="220"/>
    <circle cx="690" cy="410" r="140"/>
    <polygon points="800,360 935,418 806,472"/>
    <polygon points="250,520 90,395 120,650"/>
"""
BIRD_CUTS = """
    <path d="M 340 610 Q 470 720 610 585" fill="none" stroke="#000" stroke-width="30" stroke-linecap="round"/>
    <circle cx="718" cy="392" r="24" fill="#000"/>
"""


def bird(fill: str, mask_id: str) -> str:
    return f"""<mask id="{mask_id}" maskUnits="userSpaceOnUse" x="0" y="0" width="1024" height="1024">
    <g fill="#fff">{BIRD_SHAPES}</g>
    {BIRD_CUTS}
  </mask>
  <rect width="1024" height="1024" fill="{fill}" mask="url(#{mask_id})"/>"""


def mark_svg(fill: str) -> str:
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">
  {bird(fill, "bird")}
</svg>
"""


def icon_svg(top: str, bottom: str, inset: int, radius: int, bird_fill: str = "#ffffff") -> str:
    size = 1024 - 2 * inset
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">
  <defs>
    <linearGradient id="bg" x1="0" y1="{inset}" x2="0" y2="{1024 - inset}" gradientUnits="userSpaceOnUse">
      <stop offset="0" stop-color="{top}"/>
      <stop offset="1" stop-color="{bottom}"/>
    </linearGradient>
  </defs>
  <rect x="{inset}" y="{inset}" width="{size}" height="{size}" rx="{radius}" fill="url(#bg)"/>
  <g transform="translate(512 512) scale(0.62) translate(-512 -512)">
  {bird(bird_fill, "bird")}
  </g>
</svg>
"""


def render(svg: pathlib.Path, png: pathlib.Path, size: int) -> None:
    png.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["magick", "-background", "none", "-density", "384", str(svg), "-resize", f"{size}x{size}",
                    f"PNG32:{png}"], check=True)


def write(path: pathlib.Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def main() -> None:
    work = ICONS / ".work"
    work.mkdir(exist_ok=True)

    # Linux: the scalable icon, and the Qt window icons that stand in for ladybird.png and ladybird-private.png.
    linux = icon_svg(TEAL_TOP, TEAL_BOTTOM, inset=48, radius=210)
    write(SOURCE_DIR / "Meta/CMake/freedesktop/org.homebird.Homebird.svg", linux)
    write(work / "normal.svg", linux)
    write(work / "private.svg", icon_svg(NIGHT_TOP, NIGHT_BOTTOM, inset=48, radius=210, bird_fill="#d6d0f0"))
    render(work / "normal.svg", ICONS / "homebird.png", 256)
    render(work / "private.svg", ICONS / "homebird-private.png", 256)

    # macOS (and the Windows .ico, which is packed from the same PNGs): the app has to leave the margin itself.
    mac = icon_svg(TEAL_TOP, TEAL_BOTTOM, inset=100, radius=185)
    write(work / "mac.svg", mac)
    iconset = ICONS / "macos" / "app_icon.iconset"
    for size in (16, 32, 128, 256, 512):
        render(work / "mac.svg", iconset / f"icon_{size}x{size}.png", size)
        render(work / "mac.svg", iconset / f"icon_{size}x{size}@2x.png", size * 2)

    # macOS Icon Composer layers, drawn over the fills in icon.json.
    assets = ICONS / "macos" / "AppIcon.icon" / "Assets"
    write(assets / "mark.svg", mark_svg("#0f6f78"))
    write(assets / "mark-dark.svg", mark_svg("#5fd6c4"))
    write(assets / "mark-mono.svg", mark_svg("#000000"))

    for leftover in work.iterdir():
        leftover.unlink()
    work.rmdir()


if __name__ == "__main__":
    main()
