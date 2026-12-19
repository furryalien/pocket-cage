#!/usr/bin/env python3
"""gen_cage_art.py - draw the cage's own pictures into assets/cage_icons/ (pocket-cage, 2026-12-15).

The tank's pictures that show a fish, a sand dollar or the sea get a bird cage's instead: the birds' badges, the
cage's badges, the money (a feather coin), the menu's cages, the card's personality poles. The birds are the cage's
own, cut from the sim's sprite sheets (sim/selftest_cage.c's "sprites_*" shots: cage_draw_sprite, outlined as in the
cage); the props round them are drawn here, outlined the same way.

    cd sim && make CAGE=1 TALL=1 && CAGE_SHOT=/tmp/art/t ./cagesim-tall --selftest-cage
    python3 tools/gen_cage_art.py /tmp/art/t          # -> assets/cage_icons/*.png
    python3 tools/gen_cage_icons.py                   # -> common/cage_icons.c / .h

Each picture is named for the tank icon it stands for (cage.c's ICON_SWAP pairs them up).
"""
import math, os, sys
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "cage_icons")

EDGE = (34, 26, 30, 255)          # the outline, the cage birds' BIRD_EDGE's family
GOLD, GOLD_D, GOLD_L = (232, 182, 58, 255), (176, 124, 30, 255), (250, 222, 120, 255)
CREAM, CREAM_D = (250, 240, 214, 255), (214, 196, 160, 255)
WOOD, WOOD_D, WOOD_L = (150, 98, 52, 255), (110, 70, 36, 255), (190, 134, 80, 255)
SKIN, SKIN_D = (244, 196, 160, 255), (214, 156, 120, 255)
SEED, SEED_D = (226, 196, 130, 255), (170, 136, 80, 255)
MILLET, MILLET_D = (236, 196, 86, 255), (184, 140, 44, 255)
DISH, DISH_D = (226, 236, 242, 255), (150, 176, 196, 255)
WATER, WATER_L = (90, 170, 236, 255), (170, 220, 255, 255)
BRASS, BRASS_D = (214, 170, 80, 255), (150, 110, 40, 255)
CLOTH, CLOTH_D, CLOTH_L = (112, 72, 150, 255), (78, 48, 108, 255), (146, 104, 184, 255)
TEAL = (90, 210, 200, 255)
RED, RED_D = (226, 72, 64, 255), (160, 40, 40, 255)
WHITE = (255, 255, 255, 255)

# ---- the birds ------------------------------------------------------------------------------------------------------
SPECIES = {"budgie": 0, "canary": 1, "lovebird": 2, "cockatiel": 3}
POSES = {"sit": 0, "flyup": 1, "flydown": 2, "sleep": 3, "peck": 4, "sitleft": 5}
SHEETS = {}


def sheet(prefix, size):
    if size not in SHEETS:
        SHEETS[size] = Image.open(f"{prefix}_sprites_{size}.ppm").convert("RGBA")
    return SHEETS[size]


def bird(prefix, species="budgie", pose="sit", size=62, flip=False):
    """the bird cut from its cell: (sprite, feet x, feet y) - the feet in the sprite's own pixels"""
    sh = sheet(prefix, size)
    r, c = SPECIES[species], POSES[pose]
    cell = sh.crop((64 * c, 64 * r, 64 * c + 64, 64 * r + 64))
    px = cell.load()
    for y in range(64):
        for x in range(64):
            p = px[x, y]
            if p[0] > 240 and p[1] < 16 and p[2] > 240:
                px[x, y] = (0, 0, 0, 0)
    bb = cell.getbbox()
    spr = cell.crop(bb)
    fx, fy = 36 - bb[0], 44 - bb[1]
    if flip:
        spr = spr.transpose(Image.FLIP_LEFT_RIGHT)
        fx = spr.width - 1 - fx
    return spr, fx, fy


def put(img, spr, x, y):
    """spr's top-left at (x, y)"""
    img.alpha_composite(spr, (int(x), int(y)))


def put_bird(img, prefix, feet_x, feet_y, **kw):
    spr, fx, fy = bird(prefix, **kw)
    put(img, spr, feet_x - fx, feet_y - fy)
    return spr.width, spr.height


# ---- drawing ----------------------------------------------------------------------------------------------------------
def layer(w, h):
    return Image.new("RGBA", (w, h), (0, 0, 0, 0))


def outlined(img, lay, edge=EDGE):
    """lay onto img with a one-pixel outline round its shape (4 ways), as the tank's art and the cage's birds have"""
    w, h = lay.size
    a = lay.split()[3].load()
    o = layer(w, h)
    op = o.load()
    for y in range(h):
        for x in range(w):
            if a[x, y]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if 0 <= xx < w and 0 <= yy < h and a[xx, yy]:
                    op[x, y] = edge
                    break
    img.alpha_composite(o)
    img.alpha_composite(lay)


def disc(d, cx, cy, r, fill):
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)


def feather(d, x0, y0, x1, y1, wid, fill, shaft):
    """a feather from quill (x0, y0) to tip (x1, y1), wid at its widest"""
    L = math.hypot(x1 - x0, y1 - y0)
    ux, uy = (x1 - x0) / L, (y1 - y0) / L
    nx, ny = -uy, ux
    pts = []
    for i in range(0, 13):
        t = 0.18 + 0.82 * i / 12
        w = wid * math.sin(math.pi * min(1, (t - 0.18) / 0.82)) ** 0.7
        pts.append((x0 + ux * L * t + nx * w, y0 + uy * L * t + ny * w))
    for i in range(12, -1, -1):
        t = 0.18 + 0.82 * i / 12
        w = wid * math.sin(math.pi * min(1, (t - 0.18) / 0.82)) ** 0.7
        pts.append((x0 + ux * L * t - nx * w * 0.8, y0 + uy * L * t - ny * w * 0.8))
    d.polygon(pts, fill=fill)
    d.line((x0, y0, x1 - ux * 1.5, y1 - uy * 1.5), fill=shaft, width=1)


def coin(size):
    """THE MONEY: a gold coin with a cream feather on it, for the sand dollar"""
    img = layer(size, size)
    lay = layer(size, size)
    d = ImageDraw.Draw(lay)
    m = max(1, size // 16)
    d.ellipse((m, m, size - 1 - m, size - 1 - m), fill=GOLD_D)
    i = max(2, size // 9)
    d.ellipse((m + i // 2, m + i // 2, size - 1 - m - i // 2, size - 1 - m - i // 2), fill=GOLD)
    if size >= 32:
        d.arc((m + i // 2, m + i // 2, size - 1 - m - i // 2, size - 1 - m - i // 2), 200, 300, fill=GOLD_L, width=max(1, size // 24))
    c = size / 2
    feather(d, c - size * 0.24, c + size * 0.24, c + size * 0.22, c - size * 0.24, size * 0.13, CREAM, CREAM_D if size >= 24 else GOLD_D)
    outlined(img, lay)
    return img


def hand_open(d, x, y, s=1.0, fill=SKIN, shade=SKIN_D):
    """an open palm, fingers to the right: (x, y) the heel"""
    d.rounded_rectangle((x, y - 4 * s, x + 12 * s, y + 1 * s), radius=int(2 * s), fill=fill)
    for k in range(3):
        d.rectangle((x + 11 * s, y - 4 * s + k * 1.7 * s, x + 16 * s, y - 3 * s + k * 1.7 * s), fill=fill)
    d.rectangle((x + 3 * s, y - 6 * s, x + 7 * s, y - 4 * s), fill=fill)       # the thumb
    d.line((x + 2 * s, y, x + 11 * s, y), fill=shade)


def finger(d, x0, y, x1, fill=SKIN, shade=SKIN_D):
    """a pointing finger from the left edge to x1"""
    d.rounded_rectangle((x0, y - 2, x1, y + 2), radius=2, fill=fill)
    d.line((x0, y + 2, x1 - 2, y + 2), fill=shade)
    d.line((x1 - 3, y - 1, x1 - 3, y - 1), fill=shade)


def millet(d, x, y0, y1, bead=MILLET, dark=MILLET_D):
    """a millet spray hanging from (x, y0) to y1"""
    d.line((x, y0 - 2, x, y1), fill=dark)
    for yy in range(y0, y1 + 1, 2):
        w = 2 if (y1 - yy) > 2 else 1
        d.rectangle((x - w, yy, x + w, yy), fill=bead)
        d.point((x - w, yy + 1), fill=dark)
        d.point((x + w, yy + 1), fill=dark)


def seed_cup(d, cx, y, w=14, fill=DISH, shade=DISH_D, seeds=True):
    """the seed cup: a white dish, seed heaped in it; y its rim"""
    if seeds:
        d.ellipse((cx - w / 2 + 2, y - 3, cx + w / 2 - 2, y + 2), fill=SEED)
        for sx in range(int(cx - w / 2 + 3), int(cx + w / 2 - 2), 3):
            d.point((sx, y - 1), fill=SEED_D)
    d.polygon([(cx - w / 2, y), (cx + w / 2, y), (cx + w / 2 - 2, y + 5), (cx - w / 2 + 2, y + 5)], fill=fill)
    d.line((cx - w / 2 + 1, y + 3, cx + w / 2 - 1, y + 3), fill=shade)


def sparkle(d, x, y, r=2, fill=GOLD_L):
    d.line((x - r, y, x + r, y), fill=fill)
    d.line((x, y - r, x, y + r), fill=fill)


def cage_shape(d, x0, y0, x1, y1, bars=4, fill=None, bar=BRASS, frame=BRASS_D):
    """a small bird cage: a domed top over bars, a tray"""
    w = x1 - x0
    dome = w * 0.45
    if fill:
        d.pieslice((x0, y0, x1, y0 + dome * 2), 180, 360, fill=fill)
        d.rectangle((x0, y0 + dome, x1, y1), fill=fill)
    for k in range(bars + 1):
        bx = x0 + w * k / bars
        u = (bx - (x0 + w / 2)) / (w / 2)
        top = y0 + dome - dome * math.sqrt(max(0, 1 - u * u))
        d.line((bx, top, bx, y1), fill=bar)
    d.arc((x0, y0, x1, y0 + dome * 2), 180, 360, fill=frame)
    d.line((x0, y0 + dome, x1, y0 + dome), fill=frame)
    d.rectangle((x0 - 1, y1, x1 + 1, y1 + 2), fill=frame)
    disc(d, x0 + w / 2, y0 - 1, 1, frame)


# ---- the pictures ----------------------------------------------------------------------------------------------------
def make(prefix):
    P = {}

    # the money
    P["ms_sand_dollar"] = coin(32)
    P["foot_sand_dollar"] = coin(36)
    P["shop_sand_dollar_64"] = coin(64)
    P["shop_sand_dollar_16"] = coin(16)

    # FIRST MEAL FROM YOU: seed on an open hand, a bird pecking it
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    hand_open(d, 1, 27, 1.0)
    for sx in (10, 13, 16):
        d.point((sx, 22), fill=SEED_D); d.point((sx + 1, 22), fill=SEED)
    outlined(img, lay)
    put_bird(img, prefix, 23, 24, species="budgie", pose="sitleft", size=80)
    P["ms_first_meal"] = img

    # FIRST HOLD: the bird steps up onto a finger
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    finger(d, 0, 24, 26)
    outlined(img, lay)
    put_bird(img, prefix, 18, 22, species="canary", pose="sitleft", size=80)
    P["ms_first_hold_approach"] = img

    # FIRST MILLET (the seagrass's): a bird at a millet spray
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    millet(d, 8, 4, 27)
    outlined(img, lay)
    put_bird(img, prefix, 22, 28, species="lovebird", pose="sitleft", size=80)
    P["ms_first_seagrass"] = img

    # FIRST FOLLOW: one bird after another
    img = layer(32, 32)
    put_bird(img, prefix, 22, 13, species="budgie", pose="flyup", size=62)
    put_bird(img, prefix, 12, 27, species="canary", pose="flydown", size=62)
    P["ms_first_follow"] = img

    # FIRST DART: a quick flight, its wake behind
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    for k, yy in enumerate((12, 17, 22)):
        d.line((1 + 2 * k, yy, 9 + k, yy), fill=(150, 210, 255, 255))
    img.alpha_composite(lay)
    put_bird(img, prefix, 21, 21, species="lovebird", pose="flydown", size=80)
    P["ms_first_dart"] = img

    # THE CAGE's: FIRST FEEDING - seed poured into the cup
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    seed_cup(d, 16, 21, 20)
    for sx, sy in ((14, 6), (17, 9), (15, 12), (18, 14), (16, 3)):
        d.rectangle((sx, sy, sx + 1, sy), fill=SEED)
    outlined(img, lay)
    P["ms_first_feeding"] = img

    # FIRST TRIMMING: the scissors (the tool's own picture) by a millet spray
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    millet(d, 24, 3, 26)
    outlined(img, lay)
    sc = Image.open(os.path.join(ROOT, "assets", "icons", "tool_scissors.png")).convert("RGBA")
    img.alpha_composite(sc, (0, 32 - sc.height))
    P["ms_first_trimming"] = img

    # FIRST CLEANING (the glass's): the floor swept - the tray, a sponge, a shine
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.rectangle((2, 24, 29, 27), fill=(120, 150, 180, 255))
    d.line((2, 24, 29, 24), fill=(170, 200, 224, 255))
    d.rectangle((10, 14, 22, 21), fill=(246, 210, 70, 255))
    d.rectangle((10, 12, 22, 14), fill=(110, 190, 80, 255))
    d.line((10, 21, 22, 21), fill=(200, 160, 40, 255))
    outlined(img, lay)
    d2 = ImageDraw.Draw(img)
    sparkle(d2, 6, 8, 2, WHITE); sparkle(d2, 26, 10, 2, WHITE); sparkle(d2, 27, 19, 1, WHITE)
    P["ms_first_glass_cleaning"] = img

    # FIRST QUIET NIGHT: the cage under its cover, the moon up
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.pieslice((4, 7, 26, 27), 180, 360, fill=CLOTH)
    d.rectangle((4, 17, 26, 28), fill=CLOTH)
    for fx in (9, 15, 21):
        d.line((fx, 14, fx, 28), fill=CLOTH_D)
    d.line((5, 17, 12, 11), fill=CLOTH_L)
    d.rectangle((3, 28, 27, 29), fill=BRASS_D)
    disc(d, 15, 6, 1, BRASS_D)
    outlined(img, lay)
    lay = layer(32, 32); d = ImageDraw.Draw(lay)
    disc(d, 27, 5, 4, (250, 236, 150, 255)); disc(d, 29, 3, 3, (0, 0, 0, 0))
    img.alpha_composite(lay)
    P["ms_first_quiet_night"] = img

    # FIRST PLAY: a bird and the rattle ball
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    disc(d, 23, 23, 6, RED)
    d.line((17, 23, 29, 23), fill=(250, 214, 80, 255))
    disc(d, 23, 23, 2, (250, 214, 80, 255))
    d.point((21, 20), fill=(255, 170, 160, 255))
    outlined(img, lay)
    d2 = ImageDraw.Draw(img)
    d2.arc((26, 14, 32, 20), 270, 360, fill=WHITE)
    put_bird(img, prefix, 10, 29, species="canary", pose="sit", size=80)
    P["ms_first_play_session"] = img

    # CHANGED SOMEONE: a bird, a sparkle round it
    img = layer(32, 32)
    put_bird(img, prefix, 15, 29, species="cockatiel", pose="sit", size=80)
    d2 = ImageDraw.Draw(img)
    sparkle(d2, 26, 6, 2); sparkle(d2, 5, 10, 2); sparkle(d2, 27, 19, 1)
    P["ms_tank_changed_someone"] = img

    # FIRST BATH (the reef's): a bird in the bath, the drops thrown up
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.polygon([(3, 21), (29, 21), (25, 26), (7, 26)], fill=DISH)
    d.rectangle((13, 26, 19, 29), fill=DISH_D)
    d.rectangle((9, 29, 23, 30), fill=DISH_D)
    outlined(img, lay)
    put_bird(img, prefix, 17, 23, species="budgie", pose="sit", size=62)
    lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.rectangle((4, 21, 28, 22), fill=WATER)
    for x, y in ((6, 15), (9, 11), (26, 13), (28, 17), (23, 9)):
        d.rectangle((x, y, x, y + 1), fill=WATER_L)
    img.alpha_composite(lay)
    P["ms_first_reef"] = img

    # FIRST SALE: a bird and a coin
    img = layer(32, 32)
    put_bird(img, prefix, 11, 28, species="lovebird", pose="sit", size=80)
    img.alpha_composite(coin(14), (17, 16))
    P["ms_first_sale"] = img

    # THE HAND PERCH (the seahorse's): a bird on the T of the hand perch, a seed held up
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.rectangle((5, 18, 27, 20), fill=WOOD)
    d.line((5, 18, 27, 18), fill=WOOD_L)
    d.rectangle((15, 20, 17, 30), fill=WOOD_D)
    outlined(img, lay)
    put_bird(img, prefix, 15, 18, species="canary", pose="peck", size=62)
    d2 = ImageDraw.Draw(img)
    d2.rectangle((25, 13, 26, 14), fill=SEED)
    P["ms_seahorse_fed"] = img

    # THE MENU: MY CAGES (the tanks on a shelf)
    img = layer(36, 36); lay = layer(36, 36); d = ImageDraw.Draw(lay)
    d.rectangle((1, 29, 34, 32), fill=WOOD)
    d.line((1, 29, 34, 29), fill=WOOD_L)
    cage_shape(d, 3, 8, 16, 27, 3, fill=(244, 236, 214, 255))
    cage_shape(d, 19, 12, 32, 27, 3, fill=(244, 236, 214, 255))
    outlined(img, lay)
    put_bird(img, prefix, 10, 25, species="budgie", pose="sit", size=42)
    put_bird(img, prefix, 26, 25, species="canary", pose="sit", size=42)
    lay = layer(36, 36); d = ImageDraw.Draw(lay)
    cage_shape(d, 3, 8, 16, 27, 3); cage_shape(d, 19, 12, 32, 27, 3)
    img.alpha_composite(lay)
    P["foot_my_tanks"] = img

    # SIDE BY SIDE (settings' link): two cages and the signal between
    img = layer(36, 36); lay = layer(36, 36); d = ImageDraw.Draw(lay)
    cage_shape(d, 2, 14, 14, 31, 3, fill=(244, 236, 214, 255))
    cage_shape(d, 22, 14, 34, 31, 3, fill=(244, 236, 214, 255))
    outlined(img, lay)
    d2 = ImageDraw.Draw(img)
    for r in (3, 6, 9):
        d2.arc((18 - r, 12 - r, 18 + r, 12 + r), 220, 320, fill=TEAL)
    disc(d2, 18, 12, 1, TEAL)
    P["settings_link"] = img

    # GIVE: a bird on an open hand
    img = layer(36, 36); lay = layer(36, 36); d = ImageDraw.Draw(lay)
    hand_open(d, 3, 31, 1.6)
    outlined(img, lay)
    put_bird(img, prefix, 19, 23, species="budgie", pose="sit", size=80)
    P["tool_give"] = img

    # BREED: two birds by the nest, a heart over them
    def nest_pair(n, big):
        img = layer(n, n); lay = layer(n, n); d = ImageDraw.Draw(lay)
        cy = n - 5
        d.ellipse((2, cy - 4, n - 3, cy + 3), fill=(176, 130, 70, 255))
        for k in range(3, n - 4, 3):
            d.point((k, cy - 2), fill=(214, 176, 110, 255)); d.point((k + 1, cy), fill=(130, 90, 46, 255))
        outlined(img, lay)
        sz = 62 if big else 42
        put_bird(img, prefix, n * 0.3, cy - 2, species="budgie", pose="sit", size=sz)
        put_bird(img, prefix, n * 0.7, cy - 2, species="canary", pose="sitleft", size=sz)
        d2 = ImageDraw.Draw(img)
        hx, hy, hr = n / 2, 4 if big else 3, 2 if big else 1
        disc(d2, hx - hr, hy, hr, RED); disc(d2, hx + hr, hy, hr, RED)
        d2.polygon([(hx - 2 * hr - 0.5, hy), (hx + 2 * hr + 0.5, hy), (hx, hy + 2 * hr + 1)], fill=RED)
        return img
    P["shop_breed"] = nest_pair(32, True)
    P["tool_breed"] = nest_pair(24, False)

    # THE CUTTLEBONE (the snail's card)
    img = layer(32, 32); lay = layer(32, 32); d = ImageDraw.Draw(lay)
    d.ellipse((9, 4, 23, 30), fill=(248, 246, 236, 255))
    d.ellipse((12, 7, 20, 27), fill=(232, 228, 214, 255))
    for yy in range(9, 27, 3):
        d.line((13, yy, 19, yy), fill=(214, 208, 192, 255))
    d.rectangle((14, 1, 18, 5), fill=(170, 176, 186, 255))
    outlined(img, lay)
    P["snail_upright"] = img

    # THE CARD's personality poles, 16 / 24 / 32 (the vicons': shy-bold, solo-social, cautious-curious)
    for n, sz in ((16, 42), (24, 62), (32, 80)):
        # SHY: a bird peeking out from behind a millet spray
        img = layer(n, n)
        put_bird(img, prefix, n * 0.62, n - 1, species="budgie", pose="sitleft", size=sz)
        lay = layer(n, n); d = ImageDraw.Draw(lay)
        millet(d, int(n * 0.3), 1, n - 2)
        outlined(img, lay)
        P[f"vi_shy_{n}"] = img
        # BOLD: a bird up tall, a shout over it
        img = layer(n, n)
        put_bird(img, prefix, n * 0.45, n - 1, species="lovebird", pose="sit", size=sz)
        d2 = ImageDraw.Draw(img)
        d2.line((n - 3, 1, n - 3, n * 0.3), fill=(255, 214, 80, 255)); d2.point((n - 3, n * 0.3 + 2), fill=(255, 214, 80, 255))
        P[f"vi_bold_{n}"] = img
        # SOLO: one bird
        img = layer(n, n)
        put_bird(img, prefix, n * 0.5, n - 1, species="budgie", pose="sit", size=sz)
        P[f"vi_solo_{n}"] = img
        # SOCIAL: two birds side by side
        img = layer(n, n)
        s2 = {42: 42, 62: 42, 80: 62}[sz]
        put_bird(img, prefix, n * 0.3, n - 1, species="budgie", pose="sit", size=s2)
        put_bird(img, prefix, n * 0.72, n - 1, species="canary", pose="sitleft", size=s2)
        P[f"vi_social_{n}"] = img
        # CAUTIOUS: a bird asleep, tucked in
        img = layer(n, n)
        put_bird(img, prefix, n * 0.5, n - 1, species="cockatiel", pose="sleep", size=sz)
        P[f"vi_cautious_{n}"] = img
        # CURIOUS: a bird and a question over it
        img = layer(n, n)
        put_bird(img, prefix, n * 0.4, n - 1, species="cockatiel", pose="sit", size=sz)
        d2 = ImageDraw.Draw(img)
        q = max(1, n // 16)
        x0, y0 = n - 5 * q, 1
        d2.line((x0, y0, x0 + 2 * q, y0), fill=WHITE); d2.line((x0 + 3 * q, y0 + q, x0 + 3 * q, y0 + 2 * q), fill=WHITE)
        d2.line((x0 + q, y0 + 3 * q, x0 + 2 * q, y0 + 3 * q), fill=WHITE); d2.line((x0 + q, y0 + 4 * q, x0 + q, y0 + 4 * q), fill=WHITE)
        d2.point((x0 + q, y0 + 6 * q), fill=WHITE)
        P[f"vi_curious_{n}"] = img

    os.makedirs(OUT, exist_ok=True)
    for name, img in P.items():
        img.save(os.path.join(OUT, name + ".png"))
    print(f"wrote {len(P)} pictures to assets/cage_icons/")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    make(sys.argv[1])
