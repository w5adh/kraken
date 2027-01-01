"""Front views of the radios, drawn for this site from how each one really looks: outline, antenna and knobs, screen, and every key where it is.
No maker's name or logo is on them. Each is drawn in its own units and scaled so that all five are to scale with each other."""
K, E, P = "#15191b", "#4b5558", "#22282a"                   # a key, an edge, a panel
DEFS = ('<defs><linearGradient id="rb" x1="0" x2="1" y1="0" y2="0"><stop offset="0" stop-color="#3c4447"/><stop offset=".12" stop-color="#252b2d"/><stop offset=".88" stop-color="#1e2325"/><stop offset="1" stop-color="#363e41"/></linearGradient>'
        '<linearGradient id="ra" x1="0" x2="1" y1="0" y2="0"><stop offset="0" stop-color="#0d1011"/><stop offset=".3" stop-color="#4c5659"/><stop offset=".6" stop-color="#1b2022"/><stop offset="1" stop-color="#0a0c0d"/></linearGradient>'
        '<linearGradient id="rs" x1="0" x2="1" y1="0" y2="1"><stop offset="0" stop-color="#8d979a"/><stop offset=".5" stop-color="#666f72"/><stop offset="1" stop-color="#4d5558"/></linearGradient></defs>')


def box(x, y, x2, y2, r=0, fill=K, edge="", w=2):
    return '<rect x="%g" y="%g" width="%g" height="%g" rx="%g" fill="%s"%s/>' % (x, y, x2 - x, y2 - y, r, fill, ' stroke="%s" stroke-width="%g"' % (edge, w) if edge else "")


def poly(pts, fill, edge="", w=2):
    return '<path d="M%sZ" fill="%s"%s stroke-linejoin="round"/>' % ("L".join("%g %g" % p for p in pts), fill, ' stroke="%s" stroke-width="%g"' % (edge, w) if edge else "")


def line(d, c="#e8eeee", w=3):
    return '<path d="%s" fill="none" stroke="%s" stroke-width="%g" stroke-linecap="round" stroke-linejoin="round"/>' % (d, c, w)


def say(x, y, s, size, c="#eef3f2", anchor="middle"):
    return '<text x="%g" y="%g" font-size="%g" fill="%s" text-anchor="%s">%s</text>' % (x, y, size, c, anchor, s)


def pad(xs, ys, w, h, r, size, keys="123456789*0#", fill=K, small="#9fb0b2", edge="#3b4447"):
    """Number keys: the digit at the left, a short stroke for the small word next to it."""
    out = []
    for i, k in enumerate(keys):
        x, y = xs[i % len(xs)], ys[i // len(xs)]
        out.append(box(x, y, x + w, y + h, r, fill, edge, 1.5) + say(x + w * .28, y + h / 2 + size * .36, k, size) + line("M%g %gh%g" % (x + w * .54, y + h / 2 + 1, w * .28), small, size * .2))
    return "".join(out)


def green(x, y, k=1, c="#45c56f"): return line("M%g %gv%gh%gM%g %gh%g" % (x - 18 * k, y - 8 * k, 16 * k, 36 * k, x - 8 * k, y - 4 * k, 26 * k), c, 5 * k)
def blue(x, y, k=1): return line("M%g %gv%gh%gv%gM%g %gh%gM%g %gh%g" % (x - 18 * k, y - 2 * k, 10 * k, 36 * k, -16 * k, x - 18 * k, y - 8 * k, 12 * k, x - 1 * k, y - 8 * k, 9 * k), "#3f9be8", 5 * k)


def uv17(screen):
    s = box(355, -230, 445, 160, 12, "url(#ra)") + "".join(line("M357 %gh86" % y, "#0b0d0e", 4) for y in (4, 16, 28)) + box(578, 65, 665, 160, 14, "url(#ra)") + line("M605 78v60M622 74v66M639 78v60", "#4c5659", 4)
    s += box(304, 228, 322, 285, 6, K, E) + box(302, 375, 322, 548, 7, K, E) + box(304, 572, 322, 630, 6, K, E) + box(692, 375, 708, 630, 7, K, E)
    s += poly([(342, 150), (452, 150), (470, 141), (552, 141), (572, 155), (678, 155), (690, 192), (326, 192)], "#2b3234", E) + line("M470 148h78", "#a9b6b8", 5)
    s += poly([(326, 190), (690, 190), (702, 232), (702, 312), (690, 332), (690, 762), (702, 786), (702, 906), (692, 928), (688, 966), (326, 966), (322, 928), (312, 906), (312, 786), (325, 762), (325, 332), (312, 312), (312, 232)], "url(#rb)", E, 3)
    s += line("M322 912h370", "#0c0f10", 5) + box(357, 224, 660, 872, 34, P, "#48534f", 3) + box(371, 242, 651, 468, 26, "#030506", "#3b4447") + screen(399, 266, 616, 440)
    s += box(370, 484, 645, 528, 8, "#2c3335") + '<circle cx="631" cy="506" r="5" fill="#050606"/>'
    s += box(368, 544, 438, 591, 6, K, "#3b4447") + green(402, 567) + box(453, 544, 562, 591, 6, K, "#3b4447") + line("M466 574l12 -13l12 13M526 561l12 13l12 -13") + line("M507 552v31", "#3b4447", 3) + box(577, 544, 646, 591, 6, K, "#3b4447") + blue(612, 567)
    s += "".join(line("M%g %gh%g" % (507 - n, y, 2 * n), "#070909", 5) for y, n in ((609, 36), (675, 96), (736, 96), (797, 36)))
    return s + pad((370, 465, 560), (625, 686, 747, 808), 85, 41, 8, 32)


def k5plus(screen):
    s = box(385, -250, 468, 140, 12, "url(#ra)") + box(377, 130, 476, 160, 4, K, E) + box(583, 118, 672, 158, 4, "#2b3234", E) + box(564, 82, 686, 124, 10, K, E) + box(568, 70, 682, 88, 8, "#f28a1e") + "".join(box(x, 84, x + 16, 112, 4, "#f28a1e") for x in (590, 616, 644)) + poly([(684, 150), (690, 96), (713, 94), (713, 150), (704, 172), (680, 172)], K, E)
    s += box(330, 262, 356, 298, 5, "#f28a1e") + box(325, 332, 356, 512, 8, K, E) + box(331, 556, 356, 604, 8, K, E) + box(688, 310, 716, 580, 10, K, E)
    s += poly([(372, 152), (676, 152), (697, 172), (697, 240), (688, 256), (688, 300), (702, 322), (702, 620), (697, 640), (697, 872), (680, 890), (368, 890), (350, 872), (350, 640), (344, 620), (344, 322), (360, 300), (360, 256), (350, 240), (350, 172)], "url(#rb)", E, 3)
    s += box(386, 180, 658, 388, 14, "#030506", "#57636650") + screen(411, 199, 631, 375)
    s += poly([(510, 402), (688, 402), (688, 640), (502, 640), (446, 572), (446, 490), (474, 478)], "#343c3f", E) + poly([(516, 424), (668, 424), (668, 590), (604, 590), (604, 628), (516, 628), (470, 574), (470, 494), (492, 470)], "#121617")
    s += "".join(box(484, y, 666, y + 44, 20, "#1f2527") + "".join(line("M%g %gl22 -30" % (x, y + 37), "#566265", 8) for x in range(502, 640, 29)) for y in (474, 538))
    s += box(614, 597, 666, 628, 9, K, E) + say(640, 619, "BAND", 15) + poly([(382, 408), (464, 408), (444, 458), (430, 473), (382, 473)], K, E) + say(411, 448, "V/M", 23) + box(388, 496, 417, 531, 6, "#8fa9b5", "#0c0f10", 3) + poly([(386, 594), (446, 594), (467, 626), (467, 640), (386, 640)], K, E) + say(416, 626, "A/B", 23)
    s += box(374, 650, 672, 874, 12, "#0e1213", "#3b4447")
    top = "".join(box(x, 660, x + 58, 700, 7, P, "#3b4447") for x in (392, 461, 529, 597)) + say(421, 687, "MENU", 18) + poly([(490, 670), (500, 688), (480, 688)], "#eef3f2") + poly([(558, 688), (568, 670), (548, 670)], "#eef3f2") + say(626, 687, "EXIT", 18)
    return s + top + pad((392, 461, 529, 597), (711, 761, 811), 58, 40, 7, 28, "123*4560789#", P)


def uv21(screen):
    s = poly([(150, 96), (154, -60), (182, -60), (186, 96)], "url(#ra)") + box(136, 94, 200, 300, 8, "url(#ra)") + "".join(line("M138 %gh60" % y, "#0b0d0e", 4) for y in (126, 138, 150, 162)) + line("M137 259h62", "#f2702a", 5)
    s += box(290, 228, 358, 302, 12, "url(#ra)") + line("M310 240v52M324 236v56M338 240v52", "#4c5659", 4) + box(208, 281, 288, 306, 8, "#2b3234", E)
    s += box(95, 432, 118, 582, 11, "#f2702a") + box(104, 594, 120, 655, 6, K, E) + box(104, 664, 120, 728, 6, K, E) + box(374, 448, 388, 692, 7, K, E)
    s += poly([(136, 300), (356, 300), (370, 326), (388, 374), (378, 432), (386, 470), (386, 640), (375, 664), (375, 822), (346, 882), (150, 882), (121, 822), (121, 664), (109, 640), (109, 440), (113, 374), (128, 326)], "url(#rb)", E, 3)
    s += box(176, 311, 306, 337, 6, "#121617", "#3b4447") + poly([(162, 356), (335, 356), (352, 376), (352, 540), (330, 564), (168, 564), (146, 540), (146, 376)], "#030506", "#48534f") + screen(174, 370, 314, 532)
    s += line("M122 668q28 -2 30 -22M374 668q-26 -2 -28 -22", "#0c0f10", 4)
    s += poly([(160, 584), (202, 584), (196, 620), (206, 655), (156, 655), (150, 640), (150, 596)], "#2b3234", E) + green(170, 601, .62) + say(171, 644, "VFO", 15) + poly([(288, 584), (332, 584), (342, 596), (342, 640), (336, 655), (286, 655), (296, 620)], "#2b3234", E) + blue(321, 601, .62) + say(320, 644, "A/B", 17)
    s += '<circle cx="246" cy="620" r="41" fill="#2b3234" stroke="#070909" stroke-width="4"/><circle cx="246" cy="620" r="21" fill="#3a4346" stroke="#1a1f20" stroke-width="3"/>' + poly([(246, 585), (253, 596), (239, 596)], "#eef3f2") + poly([(246, 656), (253, 645), (239, 645)], "#eef3f2")
    for r, keys in enumerate(("123", "456", "789", "*0#")):
        y = 683 + r * 42
        s += '<path d="M172 %gQ247 %g 324 %gQ340 %g 336 %gQ332 %g 318 %gQ247 %g 176 %gQ160 %g 158 %gQ158 %g 172 %gZ" fill="%s" stroke="#4b5558" stroke-width="1.5"/>' % (y, y + 8, y, y, y + 15, y + 27, y + 27, y + 35, y + 27, y + 27, y + 13, y, y, P)
        s += line("M215 %gv25M278 %gv25" % (y + 5, y + 5), "#4b5558", 1.5) + "".join(say(x, y + 21 + (3 if c == 1 else 0), k, 21) + line("M%g %gh13" % (x + 13, y + 16 + (3 if c == 1 else 0)), "#9fb0b2", 4) for c, (x, k) in enumerate(zip((176, 235, 297), keys)))
        if r < 3:
            s += line("M%g %gq49 6 98 0" % (198, y + 35), "#070909", 3)
    return s


def uv22(screen):
    s = box(228, -62, 272, 108, 6, "url(#ra)") + "".join(line("M229 %gh42" % y, "#0b0d0e", 2) for y in (14, 20, 26, 32)) + box(168, 43, 214, 110, 7, "url(#ra)") + line("M182 50v44M191 48v46M200 50v44", "#4c5659", 2.5) + box(110, 66, 157, 112, 6, "url(#ra)") + line("M124 72v26M134 71v27M144 72v26", "#4c5659", 2.5)
    s += box(290, 172, 299, 322, 4, "#f2702a") + box(84, 138, 98, 316, 5, K, E)
    s += poly([(106, 106), (278, 103), (290, 114), (294, 170), (294, 335), (286, 372), (286, 470), (274, 486), (116, 486), (102, 470), (100, 372), (91, 335), (91, 176), (97, 164), (97, 116)], "url(#rb)", E, 1.6)
    s += box(111, 124, 272, 284, 8, "#07090a", "#3b4447", 1) + box(136, 139, 248, 152, 3, "#2c3335") + screen(120, 158, 262, 272)
    s += box(123, 298, 158, 321, 3, "#2f9e5b", "#56c482", 1) + line("M133 305h15M133 314h15M133 305v9M148 305v9", "#f1fff6", 2) + box(164, 298, 222, 321, 3, K, "#3b4447", 1) + poly([(178, 305), (184, 314), (172, 314)], "#eef3f2") + poly([(208, 314), (214, 305), (202, 305)], "#eef3f2") + box(228, 298, 262, 321, 3, "#b7303a", "#e0626a", 1) + line("M239 305h9q5 4 0 9h-9", "#fff1f1", 2)
    return s + pad((124, 173, 221), (333, 365, 397, 429), 42, 24, 4, 17)


def mini(screen):
    s = poly([(150, 250), (154, 244), (180, 244), (184, 250), (184, 400), (194, 450), (194, 506), (140, 506), (140, 450), (150, 400)], "url(#ra)") + box(239, 455, 280, 508, 5, "url(#ra)") + line("M249 460v40M256 459v41M263 459v41M270 460v40", "#4c5659", 2) + box(203, 499, 232, 511, 4, "#8fa9b5", K)
    s += "".join(box(x, 556, x + 9, 606, 4, K, E, 1) + box(x, 612, x + 9, 700, 4, K, E, 1) for x in (118, 297))
    s += poly([(138, 506), (286, 506), (300, 520), (303, 548), (297, 560), (297, 716), (303, 730), (303, 812), (288, 836), (138, 836), (123, 812), (123, 730), (129, 716), (129, 560), (123, 548), (126, 520)], "url(#rb)", E, 1.6)
    s += poly([(148, 514), (278, 514), (290, 528), (290, 640), (284, 656), (284, 708), (292, 722), (292, 806), (276, 830), (150, 830), (135, 806), (135, 722), (143, 708), (143, 656), (137, 640), (137, 528)], "url(#rs)", "#a4aeb0", 1.2)
    s += box(150, 530, 277, 652, 9, "#07090a", "#2a3133", 1.5) + screen(160, 537, 267, 644)
    s += box(156, 665, 187, 686, 4, K) + say(171.5, 680, "V/M", 12) + box(193, 665, 238, 686, 4, K) + line("M209 671h-3v9h3M222 671h3v9h-3M211 675.500h9", "#3f9be8", 1.8) + box(243, 665, 274, 686, 4, K) + say(258.500, 680, "A/B", 12) + box(159, 693, 271, 711, 3, "#4a5356", "#8d979a", 1)
    s += box(157, 723, 185, 741, 4, K) + say(171, 736, "MENU", 8.500) + box(189, 723, 243, 741, 4, K) + poly([(202, 728), (208, 736), (196, 736)], "#eef3f2") + poly([(230, 736), (236, 728), (224, 728)], "#eef3f2") + box(247, 723, 274, 741, 4, K) + say(260.500, 736, "EXIT", 8.500)
    return s + pad((157, 187, 217, 247), (745, 766, 787), 27, 17.500, 4, 13, "123*4560789#", K, "#3f9be8", "#2a3133")


# drawing, the middle of the body, its foot, units to a millimeter, screen: the picture's shape is landscape but for the UV-21
RADIOS = {"uv17": (uv17, 507, 966, 816 / 135), "k5plus": (k5plus, 524, 890, 738 / 135), "uv21": (uv21, 247, 882, 582 / 130), "uv22": (uv22, 193, 486, 383 / 127), "mini": (mini, 213, 836, 330 / 108)}


def draw(name, picture, octopus):
    """picture: a screen's file, or none for the octopus on a dark screen."""
    make, mid, foot, unit = RADIOS[name]

    def screen(x, y, x2, y2):
        if picture:
            return '<image href="%s" x="%g" y="%g" width="%g" height="%g" preserveAspectRatio="xMidYMid slice"/>' % (picture, x, y, x2 - x, y2 - y)
        w = (x2 - x) * .84
        return box(x, y, x2, y2, 0, "#000d14") + octopus.replace("<svg ", '<svg x="%g" y="%g" width="%g" height="%g" ' % ((x + x2 - w) / 2, (y + y2 - w * .8) / 2, w, w * .8), 1)
    k = 2 / unit
    return '<svg viewBox="0 0 152 396" aria-hidden="true">%s<g transform="translate(%.2f %.2f) scale(%.4f)">%s</g></svg>' % (DEFS if name == "uv17" else "", 76 - mid * k, 393 - foot * k, k, make(screen))
