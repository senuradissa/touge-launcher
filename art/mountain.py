"""The mountain with its hairpin road, and the route the car's lights follow."""
import math
import random

# The road, downhill from the top. One curve per leg, 960 x 544.
LEGS = [
    [(520, 132), (600, 160), (655, 182), (640, 205), (622, 230), (420, 205), (370, 240)],
    [(370, 240), (330, 270), (420, 285), (520, 290), (680, 298), (765, 320), (740, 350)],
    [(740, 350), (710, 385), (380, 345), (260, 390)],
    [(260, 390), (185, 422), (300, 446), (480, 454), (660, 462), (860, 474), (1010, 532)],
]
WIDTHS = [8, 9.5, 11, 12.5]
SKYLINE = [(0, 420), (60, 380), (150, 340), (240, 262), (330, 190), (420, 128), (480, 96),
           (530, 84), (590, 104), (660, 160), (740, 214), (820, 290), (900, 330), (960, 366)]
ROUTE_POINTS = 160

LIGHTS = '''<svg width="200" height="120" viewBox="-100 -60 200 120" style="display: block">
<defs>
<radialGradient id="hl">
<stop offset="0" stop-color="#fff4c9" stop-opacity=".95"/>
<stop offset=".25" stop-color="#ffe9a3" stop-opacity=".4"/>
<stop offset="1" stop-color="#ffe9a3" stop-opacity="0"/>
</radialGradient>
<linearGradient id="hb" x1="0" y1="0" x2="1" y2="0">
<stop offset="0" stop-color="#fff4c9" stop-opacity=".85"/>
<stop offset="1" stop-color="#fff4c9" stop-opacity="0"/>
</linearGradient>
</defs>
<circle r="38" fill="url(#hl)"/>
<path d="M6 -3 L96 -24 V24 L6 3Z" fill="url(#hb)"/>
<rect x="-11" y="-4" width="17" height="8" rx="2.5" fill="#f7f8f5"/>
<rect x="-5" y="-3" width="7" height="6" fill="#14171a"/>
<rect x="-12" y="-4" width="3" height="8" fill="#ff3b30"/>
<circle cx="7" cy="-2.5" r="2.2" fill="#fffdf0"/>
<circle cx="7" cy="2.5" r="2.2" fill="#fffdf0"/>
</svg>'''


def curve_points(steps):
    points = []
    for leg in LEGS:
        for k in range(0, len(leg) - 1, 3):
            a, b, c, d = leg[k:k + 4]
            for q in range(steps + 1):
                t = q / steps
                points.append(tuple((1 - t) ** 3 * a[z] + 3 * (1 - t) ** 2 * t * b[z] +
                                    3 * (1 - t) * t * t * c[z] + t ** 3 * d[z] for z in (0, 1)))
    return points


def skyline(x):
    for (x0, y0), (x1, y1) in zip(SKYLINE, SKYLINE[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)


def trees():
    rng, road, placed = random.Random(86), curve_points(40), []
    for _ in range(2600):
        x = rng.uniform(4, 956)
        y = rng.uniform(skyline(x) + 3, 535)
        h = 9 + (y - 84) / 451 * 25
        w = h * .34
        if any(abs(x - u) < w + 9 and y - h - 9 < v < y + 10 for u, v in road):
            continue
        if any(abs(x - u) < w * 1.2 and abs(y - v) < h * .36 for u, v, _h in placed):
            continue
        placed.append((x, y, h))
    placed.sort(key=lambda tree: tree[1])
    shades = ["", "", ""]
    for n, (x, y, h) in enumerate(placed):
        shades[n % 3] += f"M{x - h * .34:.0f} {y:.0f}L{x:.0f} {y - h:.0f}L{x + h * .34:.0f} {y:.0f}Z"
    return "".join(f'<path d="{d}" fill="{c}"/>'
                   for d, c in zip(shades, ("#101a20", "#16232a", "#1c2c34")))


def path(leg):
    return f"M{leg[0][0]} {leg[0][1]} C" + " ".join(f"{x} {y}" for x, y in leg[1:])


def mountain(ridge):
    """Returns the scene and the car's lights as SVG."""
    def road(color, extra):
        return "".join(f'<path d="{path(leg)}" fill="none" stroke="{color}" '
                       f'stroke-width="{w + extra}" stroke-linecap="round"/>'
                       for leg, w in zip(LEGS, WIDTHS))
    rail = "".join(f'<path d="{path(leg)}" transform="translate(0 -8)" fill="none" '
                   'stroke="#8b98a3" stroke-width="1.8"/>' for leg in LEGS)
    hill = "M0 544 L" + " L".join(f"{x} {y}" for x, y in SKYLINE) + " V544Z"
    scene = f'''<svg width="480" height="272" viewBox="0 0 960 544" style="display:block">
<defs><linearGradient id="s" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0b1016"/><stop offset="1" stop-color="#32444f"/></linearGradient>
<linearGradient id="h" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#22313b"/><stop offset="1" stop-color="#121b21"/></linearGradient></defs>
<rect width="960" height="544" fill="url(#s)"/><path d="{ridge(2, 250, 30, 12, 10)}" fill="#24343f"/><path d="{hill}" fill="url(#h)"/>
{trees()}{road("#0a0f13", 7)}{road("#46525c", 0)}{rail}<path d="{ridge(9, 560, 8, 58, 26)}" fill="#070b0e"/></svg>'''
    return scene, LIGHTS


def write_route(out):
    """Writes evenly spaced points along the road, in screen pixels and radians."""
    fine = curve_points(400)
    far = [0]
    for p, q in zip(fine, fine[1:]):
        far.append(far[-1] + math.dist(p, q))
    points, at = [], 0
    for n in range(ROUTE_POINTS):
        want = far[-1] * n / (ROUTE_POINTS - 1)
        while at < len(far) - 1 and far[at] < want:
            at += 1
        points.append(fine[at])
    rows, turn = [], None
    for n, (x, y) in enumerate(points):
        a, b = points[max(n - 1, 0)], points[min(n + 1, ROUTE_POINTS - 1)]
        angle = math.atan2(b[1] - a[1], b[0] - a[0])
        if turn is not None:    # keep turning the same way instead of jumping by a full circle
            angle += 2 * math.pi * round((turn - angle) / (2 * math.pi))
        turn = angle
        rows.append(f"    {{ {x / 2:.1f}f, {y / 2:.1f}f, {angle:.3f}f }},\n")
    out.write_text("/* Made by art/render.py. x, y and direction of the car on the mountain road. */\n"
                   f"#define ROUTE_POINTS {ROUTE_POINTS}\n"
                   "static const float route[ROUTE_POINTS][3] = {\n" + "".join(rows) + "};\n",
                   encoding="utf-8", newline="\n")
