"""Draws the launcher's images as PNG files, using Microsoft Edge or Chrome.

    python art/render.py [path to browser]

The car is drawn from a photo by Tokumeigakarinoaoshima (see README, Credits).
"""
import math
import os
import random
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from car import car

ROOT = Path(__file__).resolve().parent.parent
BROWSERS = [
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
]
FONT = ('<link rel="stylesheet" href="https://fonts.googleapis.com/css2?'
        'family=Shippori+Mincho:wght@700;800&display=swap">')


def ridge(seed, base, amp, height, step):
    """A tree-lined skyline, 960 wide."""
    r = random.Random(seed)
    d, x = f"M0 544 L0 {base}", 0
    while x < 970:
        y = base - amp * (math.sin(x / 170 + seed) + .5 * math.sin(x / 71 + seed * 2))
        t, w = height * r.uniform(.55, 1.15), step * r.uniform(.8, 1.3)
        d += f" L{x + w * .5:.0f} {y - t:.0f} L{x + w:.0f} {y:.0f}"
        x += w
    return d + " L970 544Z"


def road():
    posts = "".join(f'<rect x="{x}" y="428" width="6" height="22" fill="#5a6168"/>'
                    for x in range(36, 960, 116))
    return f'''<svg width="480" height="107" viewBox="0 330 960 214" style="display:block">
<defs><linearGradient id="s" x1="0" y1="0" x2="0" y2="544" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#1a242e"/><stop offset="1" stop-color="#52636f"/></linearGradient>
<linearGradient id="m" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#8fa0ae" stop-opacity="0"/><stop offset="1" stop-color="#8fa0ae" stop-opacity=".34"/></linearGradient>
<linearGradient id="r" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#24272b"/><stop offset="1" stop-color="#3c4046"/></linearGradient></defs>
<rect width="960" height="544" fill="url(#s)"/><path d="{ridge(1, 345, 26, 13, 9)}" fill="#33414d"/><rect y="330" width="960" height="70" fill="url(#m)"/>
<path d="{ridge(4, 405, 16, 26, 15)}" fill="#1a242b"/><rect y="380" width="960" height="66" fill="url(#m)" opacity=".6"/>
<path d="{ridge(7, 440, 7, 44, 24)}" fill="#0d1317"/><rect y="446" width="960" height="98" fill="url(#r)"/>
<rect y="428" width="960" height="5" fill="#a4abb1"/><rect y="433" width="960" height="5" fill="#646b72"/><rect y="438" width="960" height="4" fill="#8b9298"/>{posts}
<path d="M0 530 H960" stroke="#d9dad5" stroke-width="4" stroke-dasharray="74 52"/></svg>'''


def images():
    svg = car(165, False)
    wheels = re.findall(r"<g>.*?</g>", svg, re.S)
    body = re.sub(r"<g>.*?</g>", "", svg, flags=re.S)
    yield "car", 168, 56, body
    yield "wheel", 32, 32, (f'<svg width="32" height="32" viewBox="213 540 124 124" '
                            f'style="display:block">{wheels[0]}</svg>')
    yield "road", 480, 107, road()
    yield "sign", 104, 34, ('<div style="font-family:\'Shippori Mincho\';font-weight:800;'
                            'color:#111;text-align:center;line-height:1.05"><div style="font-size:17px">'
                            '藤原とうふ店</div><div style="font-size:11px">（自家用）</div></div>')
    yield "cup", 18, 21, ('<svg width="17" height="20.4" viewBox="0 0 40 48" style="display:block">'
                          '<path d="M5 3 H35 L31 45 H9Z" fill="none" stroke="#111" stroke-width="3.6" '
                          'stroke-linejoin="round"/></svg>')
    yield "icon0", 144, 80, (
        '<div style="position:relative;width:144px;height:80px;background:#f4f4f0;overflow:hidden">'
        '<div style="position:absolute;top:38px;width:144px;height:42px;background:#1d2329"></div>'
        '<div style="position:absolute;top:66px;left:6px;width:132px;border-top:1px dashed #d9dad5"></div>'
        '<div style="position:absolute;left:9px;top:2px;font:800 30px/1 \'Shippori Mincho\';color:#111">峠</div>'
        f'<div style="position:absolute;left:8px;top:27px">{car(128, False)}</div></div>')


def main():
    browser = sys.argv[1] if len(sys.argv) > 1 else next(b for b in BROWSERS if os.path.exists(b))
    (ROOT / "assets").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        for name, w, h, html in images():
            page, png = Path(tmp) / f"{name}.html", Path(tmp) / f"{name}.png"
            # Browsers have a minimum window size, so draw in a corner and crop there.
            page.write_text(f'<!doctype html><meta charset="utf-8">{FONT}<style>html,body{{margin:0;'
                            f'background:transparent;overflow:hidden}}</style>{html}', encoding="utf-8")
            subprocess.run([browser, "--headless", "--disable-gpu", "--no-first-run", "--hide-scrollbars", "--disable-lcd-text",
                            "--default-background-color=00000000", f"--user-data-dir={tmp}/profile",
                            f"--window-size={w},{h}", "--timeout=5000", f"--screenshot={png}",
                            page.as_uri()], check=True, capture_output=True, timeout=60)
            for _ in range(20):
                if png.exists():
                    break
                time.sleep(.5)
            out = ROOT / ("ICON0.PNG" if name == "icon0" else f"assets/{name}.png")
            out.write_bytes(png.read_bytes())
            print(out.name, w, h, len(out.read_bytes()))


main()
