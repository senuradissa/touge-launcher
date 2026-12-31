"""Draws the launcher's images as PNG files, using Microsoft Edge or Chrome.

    python art/render.py [path to browser] [names of the images to draw]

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
from mountain import mountain, write_route

ROOT = Path(__file__).resolve().parent.parent
BROWSERS = [
    "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe",
    "C:/Program Files/Google/Chrome/Application/chrome.exe",
]
FONT = ('<link rel="stylesheet" href="https://fonts.googleapis.com/css2?'
        'family=Shippori+Mincho:wght@700;800&display=swap">')

BEAM = '''<svg aria-hidden="true" width="136" height="98" viewBox="690 318 272 196" style="display:block">
<defs>
<linearGradient id="beam" x1="698" y1="0" x2="960" y2="0" gradientUnits="userSpaceOnUse">
<stop offset="0" stop-color="#fff4c9" stop-opacity=".62"/>
<stop offset=".45" stop-color="#fff0bd" stop-opacity=".26"/>
<stop offset="1" stop-color="#fff0bd" stop-opacity=".04"/>
</linearGradient>
<radialGradient id="pool">
<stop offset="0" stop-color="#fff0bd" stop-opacity=".42"/>
<stop offset="1" stop-color="#fff0bd" stop-opacity="0"/>
</radialGradient>
</defs>
<path d="M695 350 L960 322 V474 L695 373Z" fill="url(#beam)"/>
<path d="M696 354 L960 356 V436 L696 369Z" fill="url(#beam)"/>
<ellipse cx="880" cy="486" rx="170" ry="24" fill="url(#pool)"/>
</svg>'''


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


def road(sky, top):
    """The guardrail road from the side, cut off above top."""
    posts = "".join(f'<rect x="{x}" y="428" width="6" height="22" fill="#5a6168"/>'
                    for x in range(36, 960, 116))
    return f'''<svg width="480" height="{(544 - top) // 2}" viewBox="0 {top} 960 {544 - top}" style="display:block">
<defs><linearGradient id="s" x1="0" y1="0" x2="0" y2="544" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="{sky[0]}"/><stop offset="1" stop-color="{sky[1]}"/></linearGradient>
<linearGradient id="m" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#8fa0ae" stop-opacity="0"/><stop offset="1" stop-color="#8fa0ae" stop-opacity=".34"/></linearGradient>
<linearGradient id="r" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#24272b"/><stop offset="1" stop-color="#3c4046"/></linearGradient></defs>
<rect width="960" height="544" fill="url(#s)"/><path d="{ridge(1, 345, 26, 13, 9)}" fill="#33414d"/><rect y="330" width="960" height="70" fill="url(#m)"/>
<path d="{ridge(4, 405, 16, 26, 15)}" fill="#1a242b"/><rect y="380" width="960" height="66" fill="url(#m)" opacity=".6"/>
<path d="{ridge(7, 440, 7, 44, 24)}" fill="#0d1317"/><rect y="446" width="960" height="98" fill="url(#r)"/>
<rect y="428" width="960" height="5" fill="#a4abb1"/><rect y="433" width="960" height="5" fill="#646b72"/><rect y="438" width="960" height="4" fill="#8b9298"/>{posts}
<path d="M0 530 H960" stroke="#d9dad5" stroke-width="4" stroke-dasharray="74 52"/></svg>'''


def tacho():
    """The rev counter's face, 0 to 8 thousand over 270 degrees. The needle is
    drawn by the launcher."""
    def at(rpm, radius):
        a = math.radians(135 + 270 * rpm / 8)
        return f"{84 + radius * math.cos(a):.1f} {84 + radius * math.sin(a):.1f}"
    marks = "".join(f'<path d="M{at(i / 2, 74)} L{at(i / 2, 60 if i % 2 == 0 else 67)}" '
                    f'stroke="{"#ff4a3d" if i >= 15 else "#e6e7e3"}" stroke-width="{4 if i % 2 == 0 else 2.5}"/>'
                    for i in range(17))
    numbers = "".join('<text x="{}" y="{}" dy="6.5">{}</text>'.format(*at(i, 46).split(), i) for i in range(9))
    return f'''<svg width="84" height="84" viewBox="0 0 168 168" style="display:block">
<circle cx="84" cy="84" r="81" fill="#0b0e11" fill-opacity=".86" stroke="#8b9298" stroke-width="3"/>
<path d="M{at(7.5, 74)} A74 74 0 0 1 {at(8, 74)}" fill="none" stroke="#ff4a3d" stroke-width="5"/>{marks}
<g fill="#e6e7e3" font-family="Arial" font-weight="700" font-size="18" text-anchor="middle">{numbers}</g>
<text x="84" y="142" fill="#9ba1a8" font-family="Arial" font-size="12" text-anchor="middle">x1000</text></svg>'''


def dial():
    """The rev counter for the processor speed, 0 to 400 MHz over 270 degrees."""
    def at(mhz, radius):
        a = math.radians(135 + 270 * mhz / 400)
        return f"{90 + radius * math.cos(a):.1f} {90 + radius * math.sin(a):.1f}"
    marks = "".join(f'<path d="M{at(m, 81)} L{at(m, 68 if m % 100 == 0 else 75)}" '
                    f'stroke="{"#ff4a3d" if m > 340 else "#e6e7e3"}" stroke-width="{3 if m % 100 == 0 else 1.6}"/>'
                    for m in range(0, 401, 20))
    numbers = "".join('<text x="{}" y="{}" dy="5">{}</text>'.format(*at(m, 53).split(), m)
                      for m in range(0, 401, 100))
    return f'''<svg width="180" height="180" viewBox="0 0 180 180" style="display:block">
<circle cx="90" cy="90" r="87.5" fill="#0b0e11" stroke="#8b9298" stroke-width="2.5"/>
<path d="M{at(340, 81)} A81 81 0 0 1 {at(400, 81)}" fill="none" stroke="#ff4a3d" stroke-width="4"/>{marks}
<g fill="#e6e7e3" font-family="Arial" font-weight="700" font-size="14" text-anchor="middle">{numbers}</g>
<circle cx="90" cy="90" r="9" fill="#2b3137"/></svg>'''


def images():
    svg = car(165, False)
    wheels = re.findall(r"<g>.*?</g>", svg, re.S)
    body = re.sub(r"<g>.*?</g>", "", svg, flags=re.S)
    yield "car", 168, 56, body
    yield "wheel", 32, 32, (f'<svg width="32" height="32" viewBox="213 540 124 124" '
                            f'style="display:block">{wheels[0]}</svg>')
    yield "road", 480, 107, road(("#1a242e", "#52636f"), 330)
    yield "sign", 104, 34, ('<div style="font-family:\'Shippori Mincho\';font-weight:800;'
                            'color:#fff;text-align:center;line-height:1.05"><div style="font-size:17px">'
                            '藤原とうふ店</div><div style="font-size:11px">（自家用）</div></div>')
    yield "cup", 18, 21, ('<svg width="17" height="20.4" viewBox="0 0 40 48" style="display:block">'
                          '<path d="M5 3 H35 L31 45 H9Z" fill="none" stroke="#fff" stroke-width="3.6" '
                          'stroke-linejoin="round"/></svg>')
    yield "night", 480, 272, road(("#0b1016", "#2b3a47"), 0)
    yield "bigcar", 340, 112, re.sub(r"<g>.*?</g>", "", car(340, False), flags=re.S)
    # The pop-up light, centred on its hinge so it can turn around it.
    popup = re.search(r'<g class="pop">.*?</g>', car(340, True), re.S)[0]
    yield "popup", 72, 72, ('<svg width="72" height="72" viewBox="968.5 304.5 271 271" '
                            f'style="display:block">{popup}</svg>')
    yield "beam", 136, 98, BEAM
    yield "tacho", 84, 84, tacho()
    yield "dial", 180, 180, dial()
    scene, lights = mountain(ridge)
    yield "mountain", 480, 272, scene
    yield "lights", 200, 120, lights
    yield "icon0", 144, 80, (
        '<div style="position:relative;width:144px;height:80px;background:#f4f4f0;overflow:hidden">'
        '<div style="position:absolute;top:38px;width:144px;height:42px;background:#1d2329"></div>'
        '<div style="position:absolute;top:66px;left:6px;width:132px;border-top:1px dashed #d9dad5"></div>'
        '<div style="position:absolute;left:9px;top:2px;font:800 30px/1 \'Shippori Mincho\';color:#111">峠</div>'
        f'<div style="position:absolute;left:8px;top:27px">{car(128, False)}</div></div>')


def main():
    names = [a for a in sys.argv[1:] if not os.path.exists(a)]
    browser = next(b for b in sys.argv[1:] + BROWSERS if os.path.exists(b))
    (ROOT / "assets").mkdir(exist_ok=True)
    write_route(ROOT / "src/route.h")
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        for name, w, h, html in images():
            if names and name not in names:
                continue
            page, png = Path(tmp) / f"{name}.html", Path(tmp) / f"{name}.png"
            # Browsers have a minimum window size, so draw in a corner and crop there.
            page.write_text(f'<!doctype html><meta charset="utf-8">{FONT}<style>html,body{{margin:0;'
                            f'background:transparent;overflow:hidden}}</style>{html}', encoding="utf-8")
            for attempt in range(4):    # now and then the browser exits without a picture
                subprocess.run([browser, "--headless", "--disable-gpu", "--no-first-run",
                                "--hide-scrollbars", "--disable-lcd-text",
                                "--default-background-color=00000000",
                                f"--user-data-dir={tmp}/{name}{attempt}", f"--window-size={w},{h}",
                                "--timeout=5000", f"--screenshot={png}", page.as_uri()],
                               check=True, capture_output=True, timeout=60)
                for _ in range(8):
                    if png.exists():
                        break
                    time.sleep(.5)
                if png.exists():
                    break
            out = ROOT / ("ICON0.PNG" if name == "icon0" else f"assets/{name}.png")
            out.write_bytes(png.read_bytes())
            print(out.name, w, h, len(out.read_bytes()))


main()
