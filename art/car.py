INK='#0b0d10'
def car(w,lamp,spin=False):
    def wheel(x,y):
        s=''.join(f'<path d="M{x-8} {y-12} L{x-12} {y-49} Q{x} {y-54} {x+12} {y-49} L{x+8} {y-12}Z" fill="#6b737b" stroke="{INK}" stroke-width="2.5" transform="rotate({a} {x} {y})"></path><path d="M{x-6} {y-18} L{x-9} {y-47} H{x-3} L{x-2} {y-18}Z" fill="#9aa3ab" transform="rotate({a} {x} {y})"></path>' for a in range(0,360,45))
        st=f' style="transform-box: view-box; transform-origin: {x}px {y}px; transform: rotate({{{{{{{{ spin }}}}}}}}); transition: {{{{{{{{ move }}}}}}}}"' if spin else (f' class="whl" style="transform-origin: {x}px {y}px"' if lamp else '')
        return f'<circle cx="{x}" cy="{y}" r="77" fill="#14171a"></circle><path d="M{x-68} {y-20} A71 71 0 0 1 {x+20} {y-68}" fill="none" stroke="#3a4046" stroke-width="5" stroke-linecap="round"></path><g{st}><circle cx="{x}" cy="{y}" r="60" fill="#7d868e"></circle><circle cx="{x}" cy="{y}" r="54" fill="#15181b"></circle>{s}<circle cx="{x}" cy="{y}" r="17" fill="#4b5259" stroke="{INK}" stroke-width="3"></circle><circle cx="{x}" cy="{y}" r="7" fill="#b9c0c6"></circle></g>'
    L=f'fill="none" stroke="{INK}" stroke-linejoin="round" stroke-linecap="round"'
    pop=f'<g class="pop"><path d="M1112 441 L1206 412 L1216 414 L1219 472 L1150 452Z" fill="#14171a" stroke="{INK}" stroke-width="5" stroke-linejoin="round"></path><path d="M1150 446 L1196 432 M1160 451 L1196 446" stroke="#3a4046" stroke-width="3" stroke-linecap="round"></path><path d="M1104 440 Q1150 414 1204 401 Q1217 399 1219 408 L1219 416 L1206 418 L1118 444Z" fill="#f7f8f5" stroke="{INK}" stroke-width="4" stroke-linejoin="round"></path><path d="M1118 441 L1206 414 L1218 412 L1218 416 L1206 418 L1120 444Z" fill="#bcc6d0"></path><path d="M1203 419 H1214 V466 H1203Z" fill="#8b959e" stroke="{INK}" stroke-width="3"></path><path d="M1213 420 Q1224 442 1213 465Z" fill="#fffbe8" stroke="#fffbe8" stroke-width="3" stroke-linejoin="round"></path></g>' if lamp else ''
    body='M26 520 L29 446 Q31 420 50 402 L92 393 L345 298 Q400 289 467 288 L640 290 Q664 291 680 301 L862 406 L1010 420 L1150 444 L1229 470 Q1247 478 1249 490 L1252 520Z'
    def arch(x): return f'<path d="M{x-108} 548 C{x-95} 508 {x-56} 489 {x} 489 C{x+56} 489 {x+95} 508 {x+108} 548 L{x+96} 600 H{x-96}Z" fill="#14171a"></path><path d="M{x-101} 541 C{x-88} 512 {x-52} 497 {x} 497 C{x+30} 497 {x+58} 503 {x+76} 515" fill="none" stroke="#59626b" stroke-width="5" stroke-linecap="round"></path><circle cx="{x}" cy="602" r="86" fill="#050607"></circle>'
    return f'''<svg role="img" aria-label="Panda-painted Toyota Sprinter Trueno AE86, side view" width="{w}" height="{round(w*420/1280)}" viewBox="0 270 1280 420" style="display: block; overflow: visible">
<path d="M60 676 Q640 662 1240 674 Q1180 690 640 690 Q130 690 60 676Z" fill="#000" opacity=".55"></path>
<path d="M280 540 H1020 V622 H280Z" fill="#050607"></path>
<path d="{body}" fill="#f7f8f5" stroke="{INK}" stroke-width="5" stroke-linejoin="round"></path>
<path d="M27 474 Q300 462 640 468 Q900 470 1070 468 L1206 486 L1251 500 V520 H26Z" fill="#bcc6d0"></path>
<path d="M862 408 L1010 422 L1150 446 L1229 472 L1190 471 L1010 438 L874 424Z" fill="#dbe1e6"></path>
{pop}<path d="M50 402 L92 393 L122 399 L117 407 L44 414Z" fill="#d3dae0" stroke="{INK}" stroke-width="3" stroke-linejoin="round"></path>
<path d="M680 301 L862 406 L846 412 L662 300Z" fill="#14171a"></path>
<path d="M119 402 L350 301 Q400 295 457 295 L413 423 H127 Q115 414 119 402Z" fill="#14171a"></path><path d="M134 404 L352 310 Q400 303 446 303 L407 415 H139Z" fill="#33485a"></path>
<path d="M491 295 H652 Q664 296 674 303 L837 414 V424 H466Z" fill="#14171a"></path><path d="M498 303 H648 Q658 304 666 309 L814 415 H477Z" fill="#33485a"></path>
<path d="M352 310 Q400 303 446 303 L437 330 Q360 330 262 349Z M498 303 H648 Q658 304 666 309 L696 330 H491Z" fill="#1d2b38"></path>
<path d="M496 415 Q492 372 512 366 L530 392 L536 415Z M560 415 Q548 384 574 372 Q568 340 594 337 Q618 338 616 362 L613 374 Q640 382 646 404 L690 398 L692 408 L650 415Z" fill="#0f171e"></path>
<path d="M300 332 L238 415 H262 L330 319Z M344 313 L276 415 H284 L354 309Z M722 349 L700 415 H722 L742 363Z" fill="#a9c3d3" opacity=".55"></path>
<path d="M778 392 Q778 380 790 379 L806 382 V424 H776Z" fill="#14171a"></path><path d="M783 390 Q784 385 791 385 L799 387" fill="none" stroke="#59626b" stroke-width="4"></path>
<path d="M479 291 L441 425 L429 478 V516" {L} stroke-width="3.5"></path><path d="M858 410 L868 470 V516" {L} stroke-width="3.5"></path><path d="M864 408 L1010 422 L1150 446 L1204 476" {L} stroke-width="2.5"></path>
<path d="M112 470 H162 V508 H112Z" fill="none" stroke="#7d8892" stroke-width="3"></path>
<rect x="459" y="447" width="54" height="14" rx="4" fill="#14171a"></rect><circle cx="465" cy="476" r="4" fill="#14171a"></circle>
<path d="M27 444 H40 L38 500 H26Z" fill="#d6231f" stroke="{INK}" stroke-width="3"></path><path d="M1204 486 H1248 L1250 507 H1200Z" fill="#e87a1e" stroke="{INK}" stroke-width="3"></path><path d="M1210 490 H1244 L1245 495 H1208Z" fill="#ffc07a"></path>
<path d="M25 510 H1254 V534 H25Z" fill="#14171a"></path>
<path d="M180 546 H1130 V594 L1040 612 H260 L180 600Z" fill="#14171a"></path><path d="M385 560 H915" stroke="#3a4046" stroke-width="5" stroke-linecap="round"></path><path d="M362 533 H928 V546 H362Z" fill="#f7f8f5"></path>
<path d="M429 534 V552 L450 602 M867 534 V588 L842 602" fill="none" stroke="#3a4046" stroke-width="3"></path>
<path d="M8 540 H190 V602 L80 592 Q30 589 17 567Z" fill="#14171a"></path><path d="M7 531 Q8 525 20 525 H192 L182 546 H10Z" fill="#f7f8f5"></path><path d="M9 540 H185 L182 546 H10Z" fill="#bcc6d0"></path><path d="M34 566 Q70 576 150 578" fill="none" stroke="#3a4046" stroke-width="5" stroke-linecap="round"></path>
<path d="M1104 514 H1240 Q1270 515 1271 524 L1266 556 Q1262 586 1240 590 L1206 612 L1138 624 L1110 570Z" fill="#14171a"></path><path d="M1100 511 H1238 Q1268 513 1271 523 L1268 529 H1112Z" fill="#f7f8f5"></path><path d="M1150 588 L1256 574" stroke="#3a4046" stroke-width="5" stroke-linecap="round"></path><path d="M1222 546 L1258 543 L1254 568 L1224 570Z" fill="#f5c518" stroke="{INK}" stroke-width="3"></path>
<path d="M385 616 H915" stroke="#2a2f34" stroke-width="6"></path>
{arch(275)}{arch(1025)}{wheel(275,602)}{wheel(1025,602)}
<text x="520" y="499" font-size="42" font-weight="700" textLength="240" lengthAdjust="spacingAndGlyphs" font-family="Shippori Mincho, serif" fill="{INK}">藤原とうふ店</text><text x="765" y="498" font-size="22" font-weight="700" textLength="86" lengthAdjust="spacingAndGlyphs" font-family="Shippori Mincho, serif" fill="{INK}">(自家用)</text></svg>'''
