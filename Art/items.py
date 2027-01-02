"""A picture of its own for every item, named Item_<the item's Id>. Only for pictures, so they can have as many parts as they like. Seen from the front: x comes towards you."""
import math
from kit import *
from models import MODELS, SIDES


def picture(fn):
    MODELS["Item_" + fn.__name__] = (fn, False, 0.6)
    return fn


def C(r, g, b, metal=0.0, glow=0.0, wear=1.3):
    return Mat((r, g, b), metal=metal, glow=glow, wear=wear)


RD, BL, GR, YL = C(.68, .05, .04), C(.05, .22, .62), C(.08, .42, .10), C(.85, .55, .04)
OR, PU, PK, TE = C(.85, .26, .03), C(.27, .07, .50), C(.85, .25, .38), C(.04, .42, .42)
CR, BR, TAN, NAVY = C(.80, .74, .60), C(.22, .10, .04), C(.52, .33, .16), C(.03, .06, .20)
INK, GRY, SIL, GOLD = C(.02, .02, .025), C(.20, .21, .24), C(.55, .57, .62, .75), C(.80, .48, .06, .7)
COP, GLASS, LEAF, SKIN = C(.62, .24, .09, .7), C(.45, .72, .85), C(.10, .55, .08), C(.80, .48, .32)
FIRE, SUN, ICE, LIME = C(1, .22, .02, glow=1), C(1, .72, .08, glow=1), C(.35, .85, 1, glow=1), C(.45, 1, .08, glow=1)
WH = C(.82, .82, .80)


# --- parts used again and again
def arc(cy, cz, r, a0, a1, n=10, ry=None):
    return [(cy + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)), cz + (ry or r) * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def heart(m, at, s, mat, depth=10, rot=None):
    m.poly(at, [(0, -s)] + arc(s * .48, s * .28, s * .52, -25, 165, 9) + arc(-s * .48, s * .28, s * .52, 15, 205, 9), depth, mat, rot, bevel=s * .09)


def clover(m, at, s=7):
    """The badge on lucky things."""
    m.push(at, (0, 0, 0), s / 7)
    for i in range(4):
        a = math.radians(45 + 90 * i)
        m.ball((0, 4.6 * math.cos(a), 4.6 * math.sin(a)), (4, 8, 8), LEAF, seg=12, rings=8)
    m.pipe([(0, 0, 0), (0, 2, -9), (0, 5, -13)], 1.2, GR, seg=6)
    m.ball((2, 0, 0), 3, SUN, seg=8, rings=6)
    m.pop()


def zap(m, at, s, mat, depth=7, rot=None):
    m.poly(at, [(y * s, z * s) for y, z in ((.15, 1), (-.5, -.08), (-.08, -.08), (-.3, -1), (.5, .2), (.08, .2), (.45, 1))], depth, mat, rot, bevel=s * .06)


def paper(m, at, w, h, mat=CR, rot=None, lines=4, ink=INK, depth=3):
    m.push(at, rot)
    m.box((0, 0, 0), (depth, w, h), mat, bevel=.8)
    for i in range(lines):
        m.box((depth * .6, -w * .06 * (i % 2), h * (.30 - .15 * i)), (1, w * (.7 - .12 * (i % 2)), h * .045), ink, bevel=0)
    m.pop()


def seal(m, at, r, mat=RD):
    m.star(at, r, 2.5, mat, "x", points=12, inner=.84)
    m.cyl(at, r * .62, 4, mat, "x", seg=14)


def spring(m, a, b, r, mat, turns=5, thick=1.8):
    a, b = Vector(a), Vector(b)
    q = (b - a).to_track_quat("Z", "Y").to_matrix()
    n = turns * 10
    m.pipe([a.lerp(b, i / n) + q @ Vector((r * math.cos(i * .6283), r * math.sin(i * .6283), 0)) for i in range(n + 1)], thick, mat, seg=6)


def jar(m, r, h, glass, lid):
    m.lathe((0, 0, 0), [(r * .92, 0), (r, 4), (r, h - 9), (r * .72, h)], glass, seg=22)
    m.cyl((0, 0, h + 4), r * .80, 9, lid, seg=22, bevel=1)


def wheel(m, at, r, w, mat=RUBBER, hub=SIL, rot="y"):
    m.cyl(at, r, w, mat, rot, seg=20, bevel=1.4)
    m.cyl(at, r * .55, w * 1.12, hub, rot, seg=14, bevel=.6)


def screw(m, at, s, mat, rot=None, head=None):
    m.push(at, rot, s)
    m.cyl((0, 0, 16), 10, 7, head or mat, seg=6)
    m.cyl((0, 0, -2), 4.6, 32, mat, seg=12)
    for i in range(6):
        m.ring((0, 0, -15 + 4.2 * i), 6.2, 2.2, 1.8, mat, seg=14)
    m.pop()


def eye(m, at, r, iris, rot=None):
    m.push(at, rot)
    m.ball((0, 0, 0), r * 2, WH, seg=20, rings=14)
    m.cyl((r * .86, 0, 0), r * .56, r * .22, iris, "x", seg=18, bevel=.4)
    m.cyl((r * .98, 0, 0), r * .28, r * .14, INK, "x", seg=14, bevel=0)
    m.ball((r * 1.02, -r * .2, r * .24), r * .22, C(1, 1, 1, glow=1), seg=8, rings=6)
    m.pop()


# --- common
@picture
def FerrousHeart(m):
    heart(m, (0, 0, 0), 26, C(.30, .32, .37, .8), 12)
    for s in SIDES:
        m.box((0, s * 13, 25), (14, 13, 8), RD, bevel=1)
    m.bolts([(7, 9, 2), (7, -9, 2), (7, 0, -14)], 2.6, SIL, "x")
    for y, z, r in ((-30, 8, 20), (31, -4, 70), (-24, -18, 10)):
        m.ring((4, y, z), 5, 2, 3, GOLD, (0, 90, r), seg=6)


@picture
def GreasedJoints(m):
    m.push((0, 0, 0), (35, 0, 0))
    for s in SIDES:
        m.box((0, 0, s * 19), (9, 11, 26), SIL, bevel=1.5)
        m.ring((0, 0, s * 33), 9, 4, 9, SIL, "x", seg=16)
    m.cyl((0, 0, 0), 11, 16, COP, "x", seg=20)
    m.cyl((9, 0, 0), 5, 4, INK, "x", seg=12)
    m.pop()
    for y, z, d in ((12, -14, 9), (4, -22, 7), (15, -25, 5)):
        m.ball((7, y, z), (d, d, d * 1.5), C(.90, .60, .05, .2), seg=12, rings=9)


@picture
def RustyMedal(m):
    for s in SIDES:
        m.poly((0, s * 8, 24), [(-6, -16), (6, -16), (6, 16), (-6, 16)], 3, RD if s > 0 else BL, (s * -18, 0, 0), bevel=.5)
    m.cyl((2, 0, -8), 20, 6, RUST, "x", seg=24, bevel=1.4)
    m.star((5, 0, -8), 14, 4, C(.62, .27, .08, .4), "x", points=5, inner=.45)
    m.ball((6, 9, -20), (3, 8, 6), RUST_DARK, seg=8, rings=6)


@picture
def LooseWire(m):
    m.pipe([(0, -30, -20), (0, -14, -22), (0, -6, -8), (0, -16, 6), (0, -4, 16), (0, 8, 8)], 4, RD, seg=10)
    m.pipe([(0, 8, 8), (0, 17, 13)], 2.6, COP, seg=8)
    for a in (-30, 0, 30):
        m.pipe([(0, 16, 12), (3, 24, 16 + a * .3)], 1, COP, seg=5)
    m.star((2, 28, 17), 15, 3, SUN, "x", points=9, inner=.42)
    m.star((4, 28, 17), 8, 3, C(1, 1, .8, glow=1), "x", points=9, inner=.42)


@picture
def TinSoldier(m):
    for s in SIDES:
        m.box((0, s * 5, 8), (9, 8, 18), NAVY, bevel=1)
        m.box((2, s * 5, 1), (13, 8, 5), INK, bevel=1)
        m.cyl((0, s * 14, 26), 3.4, 20, RD, (s * -8, 0, 0), seg=10)
        m.box((6, s * 6, 34), (3, 5, 2), GOLD, bevel=0)
    m.box((0, 0, 27), (12, 20, 22), RD, bevel=2)
    m.box((6.4, 0, 27), (1.5, 3, 20), WH, bevel=0)
    m.ball((0, 0, 45), 16, SKIN, seg=16, rings=12)
    m.cyl((0, 0, 59), 8.6, 20, INK, seg=18, bevel=1.5)
    m.star((9, 0, 60), 5, 2, GOLD, "x", points=6, inner=.5)
    for s in SIDES:
        m.ball((7.4, s * 3.2, 46), 2.4, INK, seg=8, rings=6)
    m.gear((-8, 0, 28), 12, 3, GOLD, "x", teeth=8)


@picture
def BentCoin(m):
    m.push((0, 0, 0), (-18, 0, 0))
    m.poly((0, 0, 0), arc(0, 0, 25, 0, 180, 18), 6, GOLD, bevel=1.2)
    m.poly((0, 0, 0), arc(0, 0, 25, 180, 360, 18), 6, GOLD, (0, 34, 0), bevel=1.2)
    m.poly((3.4, 0, 1), arc(0, 0, 19, 0, 180, 16), 2, C(.95, .62, .12, .6), bevel=.4)
    m.poly((3, 0, -1), arc(0, 0, 19, 180, 360, 16), 2, C(.95, .62, .12, .6), (0, 34, 0), bevel=.4)
    m.push((6, 0, 9), (0, 0, 0))
    m.box((0, 0, 0), (3, 4, 13), BR, bevel=.6)
    m.box((0, 0, 4), (3, 11, 3.6), BR, bevel=.6)
    m.pop()
    m.pop()


@picture
def OilCan(m):
    m.lathe((0, 0, 0), [(20, 0), (21, 3), (19, 17), (7, 30), (6, 35)], RD, seg=22)
    m.cone((0, 4, 48), 5, 34, SIL, (-32, 0, 0), seg=12, tip=.3)
    m.pipe([(0, -17, 8), (0, -30, 14), (0, -28, 28), (0, -11, 27)], 2.6, INK, seg=8)
    m.ring((0, 0, 9), 21.5, 2, 7, CR, seg=22)
    m.ball((2, 24, 52), (7, 7, 11), INK, seg=12, rings=9)


@picture
def MagnifyingGlass(m):
    m.push((0, 0, 8), (38, 0, 0))
    m.ring((0, 0, 10), 21, 4.5, 8, GOLD, "x", seg=26)
    m.cyl((0, 0, 10), 17, 3, GLASS, "x", seg=24, bevel=.5)
    m.poly((2.4, -5, 15), [(-5, -5), (-2, -6), (6, 6), (3, 7)], 1, WH, bevel=0)
    m.cyl((0, 0, -15), 3, 10, GOLD, seg=10)
    m.cyl((0, 0, -31), 5, 26, BR, seg=12, bevel=1.4)
    m.pop()
    for s in SIDES:
        m.ball((-2, s * 4 + 8, 18), (3, 5, 4), INK, seg=8, rings=6)


@picture
def PiggyTank(m):
    m.ball((0, 0, 22), (34, 44, 32), PK, seg=20, rings=14)
    m.push((12, 14, 22), (0, 0, 25))
    m.cyl((9, 0, 0), 8, 8, C(.95, .40, .50), "x", seg=16)
    for s in SIDES:
        m.cyl((13.4, s * 3, 0), 1.7, 1, INK, "x", seg=8, bevel=0)
        m.ball((6, s * 8, 9), 4, INK, seg=8, rings=6)
        m.cone((0, s * 8, 18), 6, 10, PK, (0, 0, 0), seg=8, tip=.2)
    m.pop()
    for y in (-15, 15):
        wheel(m, (12, y, 5), 8, 7, rot="x")
    m.box((0, -3, 38), (4, 14, 2), INK, bevel=0)
    m.cyl((0, -3, 46), 9, 3, GOLD, "x", seg=18)
    m.cyl((17, -9, 26), 3.4, 26, GRY, "x", seg=12)


# --- uncommon
@picture
def HotCapacitor(m):
    m.cyl((0, 0, 24), 15, 36, BL, seg=22, bevel=2)
    m.cyl((0, 0, 43), 13, 3, SIL, seg=22, bevel=.6)
    m.box((14, -5, 24), (3, 7, 34), CR, bevel=0)
    for s in SIDES:
        m.cyl((0, s * 6, -2), 1.4, 18, SIL, seg=6, bevel=0)
    zap(m, (17, 5, 24), 11, SUN, 3)
    m.flame((0, 0, 44), 13, 24, FIRE, SUN, 4)


@picture
def BoilerCore(m):
    m.cyl((0, 0, 24), 18, 34, COP, seg=22, bevel=2)
    m.dome((0, 0, 41), (36, 36, 10), COP)
    for z in (11, 37):
        m.ring((0, 0, z), 19.4, 3, 4, GRY, seg=22)
    m.cyl((16, 0, 23), 10, 6, GRY, "x", seg=18)
    m.cyl((19, 0, 23), 7, 3, FIRE, "x", seg=16)
    heart(m, (21, 0, 23), 4.5, SUN, 2)
    m.pipe([(0, 17, 40), (0, 26, 40), (0, 26, 10), (0, 17, 10)], 3, SIL)
    m.cyl((0, 0, 54), 4, 8, GRY, seg=12)
    m.ball((0, 0, 60), 8, RD, seg=12, rings=8)


@picture
def LeechCoil(m):
    spring(m, (0, 0, 2), (0, 0, 34), 15, COP, 4, 3)
    m.cyl((0, 0, 0), 19, 5, GRY, seg=22)
    m.horn([(6, 0, 34), (4, -8, 44), (0, 2, 54), (6, 14, 52), (12, 18, 42)], 8, C(.42, .03, .12), seg=10)
    m.ball((13, 19, 41), 9, RD, seg=12, rings=9)
    m.ball((6, 1, 58), 3.4, SUN, seg=8, rings=6)
    m.ball((13, 21, 28), (6, 6, 9), RD, seg=10, rings=8)


@picture
def CrackedScope(m):
    m.push((0, 0, 0), (0, 0, -28))
    m.cyl((-6, 0, 0), 9, 46, INK, "x", seg=20)
    m.cyl((20, 0, 0), 15, 14, GRY, "x", seg=22, bevel=2)
    m.cyl((26.5, 0, 0), 12, 3, C(.25, .75, .95, glow=.5), "x", seg=20, bevel=0)
    for pts in ([(28.4, 0, 0), (28.4, 5, 5), (28.4, 4, 11)], [(28.4, 0, 0), (28.4, -8, 3), (28.4, -11, 2)], [(28.4, 0, 0), (28.4, 2, -7), (28.4, 7, -9)], [(28.4, 5, 5), (28.4, 11, 4)]):
        m.pipe(pts, .7, WH, seg=5)
    m.cyl((0, 0, 13), 5, 8, GRY, seg=12)
    m.box((0, 0, -11), (24, 6, 8), GRY, bevel=1)
    m.pop()


@picture
def GremlinOil(m):
    m.lathe((0, 0, 0), [(15, 0), (16, 3), (16, 24), (6, 34), (6, 42)], C(.10, .45, .08), seg=20)
    m.cyl((0, 0, 46), 7, 8, BR, seg=14)
    m.push((15, 0, 15))
    for s in SIDES:
        m.ball((1, s * 5, 4), (4, 7, 5), SUN, rot=(s * 20, 0, 0), seg=10, rings=7)
        m.ball((3, s * 5, 4), 2.2, INK, seg=6, rings=5)
        m.poly((-9, s * 19, 10), [(0, -5), (s * 13, 7), (0, 5)], 3, C(.10, .45, .08), bevel=.4)
    m.poly((1, 0, -5), [(-8, 2), (8, 2), (5, -3), (-5, -3)], 2, INK, bevel=0)
    for y in (-5, 0, 5):
        m.cone((2.4, y, -4.2), 1.6, 4, WH, (180, 0, 0), seg=5)
    m.pop()


@picture
def ScrapContract(m):
    paper(m, (0, 0, 8), 34, 46, CR, (0, 0, 0), 5)
    m.gear((4, 9, -8), 7, 3, GOLD, "x", teeth=8)
    m.push((8, -12, -4), (-32, 0, 0))
    m.cyl((0, 0, 6), 2.4, 28, NAVY, seg=10)
    m.cone((0, 0, -11), 2.4, 7, GOLD, (180, 0, 0), seg=8)
    m.pop()


@picture
def RocketSkates(m):
    m.poly((0, 0, 24), [(-20, -10), (18, -10), (18, -2), (4, 3), (0, 20), (-18, 20)], 18, RD, bevel=3)
    m.box((0, -2, 11), (20, 42, 4), WH, bevel=1)
    for y in (-15, 12):
        wheel(m, (8, y, 4), 6.5, 6, YL, SIL, "x")
    m.cyl((0, -26, 26), 7, 22, SIL, (72, 0, 0), seg=16, r2=5)
    m.flame((0, -38, 21), 8, 3, FIRE, SUN, 2)
    m.push((0, -37, 22), (108, 0, 0))
    m.flame((0, 0, 0), 9, 26, FIRE, SUN, 3)
    m.pop()
    for z in (24, 30, 36):
        m.box((9.6, -1 - (z - 24) * .4, z), (1.5, 14, 2), WH, bevel=0)


@picture
def WeldedShut(m):
    m.box((0, 0, 0), (8, 42, 42), GRY, bevel=2)
    for a in (45, -45):
        m.box((5, 0, 0), (4, 52, 8), C(.38, .40, .45, .7), (a, 0, 0), bevel=1)
    for y, z in ((-14, 14), (14, 14), (-14, -14), (14, -14)):
        m.cyl((8, y, z), 3.4, 3, SIL, "x", seg=6)
    for i in range(7):
        m.ball((8, -9 + 3 * i, -9 + 3 * i), 4.6, FIRE if i > 3 else COP, seg=8, rings=6)
    m.star((10, 13, 12), 10, 2, SUN, "x", points=8, inner=.35)


@picture
def FourLeafGear(m):
    for i in range(4):
        a = math.radians(45 + 90 * i)
        heart(m, (0, 14 * math.cos(a), 14 * math.sin(a)), 13, C(.10, .50, .16, .5), 8, (45 + 90 * i - 90, 0, 0))
    m.gear((3, 0, 0), 12, 8, GOLD, "x", teeth=9)
    m.pipe([(-2, 3, -10), (-2, 8, -26), (-2, 16, -34)], 2.6, GR, seg=8)


# --- rare
@picture
def OverloadedFuse(m):
    m.push((0, 0, 0), (24, 0, 0))
    m.cyl((0, 0, 0), 11, 32, C(1, .50, .10, glow=.55), seg=20, bevel=0)
    for s in SIDES:
        m.cyl((0, 0, s * 21), 13, 13, SIL, seg=20, bevel=1.6)
        m.box((0, 0, s * 33), (3, 12, 12), COP, bevel=.6)
    m.pipe([(12, 0, -14), (12, 5, -4), (12, -5, 4), (12, 1, 14)], 1.5, C(1, 1, .7, glow=1), seg=6)
    m.pop()
    for y, z in ((-24, 8), (24, -10), (20, 26)):
        zap(m, (4, y, z), 10, SUN, 3, (y, 0, 0))


@picture
def ChainReaction(m):
    for i, (y, z) in enumerate(((-24, -14), (0, 2), (24, 18))):
        m.ball((0, y, z), 21, INK if i < 2 else C(.25, .03, .02), seg=18, rings=12)
        m.cyl((0, y + 5, z + 11), 4, 5, SIL, (-25, 0, 0), seg=10)
        if i < 2:
            m.pipe([(0, y + 6, z + 13), (0, y + 12, z + 20), (0, y + 19, z + 15), (0, y + 21, z + 9)], 1.4, CR, seg=6)
    m.star((8, 24, 18), 20, 3, FIRE, "x", points=10, inner=.5)
    m.star((10, 24, 18), 12, 3, SUN, "x", points=10, inner=.5)


@picture
def ShortFuse(m):
    for y in (-11, 0, 11):
        m.cyl((0, y, 18), 6.4, 40, RD, seg=16, bevel=1)
        m.cyl((0, y, 38.6), 5, 1.6, CR, seg=14, bevel=0)
    for z in (9, 27):
        m.box((0, 0, z), (15, 37, 4), INK, bevel=.6)
    m.pipe([(0, 0, 38), (0, 2, 43)], 1.5, CR, seg=6)
    m.star((2, 3, 47), 11, 3, FIRE, "x", points=9, inner=.45)
    m.star((4, 3, 47), 6.5, 3, SUN, "x", points=9, inner=.45)


@picture
def DemolitionPermit(m):
    paper(m, (0, -7, 10), 34, 44, C(.82, .66, .32), (6, 0, 0), 3)
    m.ball((8, 15, -8), 24, C(.10, .11, .13, .7), seg=20, rings=14)
    m.cyl((8, 15, 5), 4, 4, SIL, seg=10)
    for i in range(4):
        m.ring((8, 15 + i * 2, 11 + i * 6), 4, 1.5, 2, SIL, "x" if i % 2 else (0, 90, 60), seg=12)
    seal(m, (4, -16, -6), 8)


@picture
def SharpenedEverything(m):
    m.push((0, -13, 0), (18, 0, 0))
    m.cyl((0, 0, -6), 6, 34, YL, seg=6, bevel=.4)
    m.cone((0, 0, 18), 6, 14, CR, seg=6, tip=.2)
    m.cone((0, 0, 25), 2, 6, INK, seg=6)
    m.cyl((0, 0, -26), 6, 7, PK, seg=12)
    m.pop()
    m.push((0, 13, 0), (-18, 0, 0))
    m.poly((0, 0, 8), [(-6, -14), (6, -14), (6, 12), (0, 26), (-3, 14)], 3, SIL, bevel=1)
    m.box((0, 0, -9), (6, 18, 4), GOLD, bevel=.8)
    m.cyl((0, 0, -20), 3.6, 18, BR, seg=10)
    m.pop()
    for y, z in ((0, 33), (30, 22), (-31, 18)):
        m.star((6, y, z), 5, 1.5, C(1, 1, .9, glow=1), "x", points=4, inner=.25)


@picture
def NurseBot(m):
    m.box((0, 0, 14), (24, 30, 26), WH, bevel=5)
    m.box((0, 0, 38), (22, 28, 20), WH, bevel=5)
    m.box((10.6, 0, 38), (3, 21, 11), INK, bevel=1.4)
    for s in SIDES:
        m.ball((12.6, s * 5, 39), 5, ICE, seg=10, rings=8)
        m.cyl((0, s * 18, 16), 3.6, 20, GRY, (s * -14, 0, 0), seg=10)
    m.poly((0, 0, 53), [(-12, -4), (12, -4), (15, 8), (-15, 8)], 15, WH, bevel=1.4)
    for z, r in ((54, 1), (14, 1.7)):
        m.box((9.5 if z > 50 else 13, 0, z), (2, 3 * r, 9 * r), RD, bevel=0)
        m.box((9.5 if z > 50 else 13, 0, z), (2, 9 * r, 3 * r), RD, bevel=0)


@picture
def TitanFrame(m):
    m.box((0, 0, 26), (18, 34, 26), C(.32, .36, .46, .7), bevel=4, taper=(1, 1.25))
    for s in SIDES:
        m.ball((0, s * 26, 38), 20, C(.40, .44, .55, .7), seg=16, rings=10)
        m.cyl((0, s * 30, 20), 6, 22, GRY, (s * -8, 0, 0), seg=12)
        m.box((2, s * 32, 6), (13, 12, 12), C(.32, .36, .46, .7), bevel=2)
        m.box((0, s * 9, 6), (14, 12, 18), GRY, bevel=2)
    m.box((0, 0, 47), (12, 13, 12), C(.40, .44, .55, .7), bevel=2)
    m.box((6, 0, 48), (2, 9, 3), FIRE, bevel=0)
    m.cyl((10, 0, 29), 7, 4, ICE, "x", seg=16)


@picture
def BottledLightning(m):
    m.lathe((0, 0, 0), [(17, 0), (19, 4), (19, 28), (8, 40), (8, 48)], C(.16, .30, .55), seg=22)
    m.cyl((0, 0, 52), 9, 9, BR, seg=14)
    zap(m, (18, 0, 20), 19, SUN, 5)
    for y, z in ((-20, 46), (21, 44)):
        zap(m, (0, y, z), 9, SUN, 3, (-y * 2, 0, 0))


@picture
def AssassinLens(m):
    m.ring((0, 0, 0), 23, 5, 9, GOLD, "x", seg=28)
    m.cyl((0, 0, 0), 19, 4, C(.45, .02, .06, .2), "x", seg=26, bevel=0)
    m.poly((3, 0, 0), arc(0, -9, 18, 30, 150, 10) + arc(0, 9, 18, 210, 330, 10), 2, WH, bevel=0)
    m.cyl((4.4, 0, 0), 7, 2, RD, "x", seg=18, bevel=0)
    m.box((5.8, 0, 0), (1, 2.6, 13), INK, bevel=0)
    m.pipe([(0, 22, -6), (0, 30, -18), (0, 24, -32), (0, 30, -42)], 1.4, GOLD, seg=6)


@picture
def HeartOfTheYard(m):
    heart(m, (0, 0, 2), 27, RD, 16)
    heart(m, (7, 0, 2), 17, FIRE, 6)
    m.gear((11, 0, 4), 10, 4, GOLD, "x", teeth=9)
    for s in SIDES:
        m.pipe([(0, s * 8, 22), (0, s * 10, 32), (0, s * 20, 36)], 4, GRY, seg=10)
        m.ring((0, s * 21, 36), 5.6, 2, 4, SIL, "y", seg=12)
        m.box((4, s * 22, -8), (18, 5, 10), GRY, (s * 38, 0, 0), bevel=1)


@picture
def OpenTill(m):
    m.box((-4, 0, 22), (26, 38, 22), C(.12, .33, .28), bevel=2, taper=(.7, .94))
    m.box((0, 0, 5), (34, 42, 11), C(.09, .25, .21), bevel=1)
    m.box((18, 0, 5), (16, 36, 8), SIL, bevel=1)
    for i in range(3):
        m.box((18, -11 + 11 * i, 9.4), (11, 8, 3), LEAF if i != 1 else GOLD, bevel=.6)
    for i in range(6):
        m.cyl((8.4, -9 + 9 * (i % 3), 19 + 7 * (i // 3)), 2.6, 4, CR if i % 2 else RD, (0, 72, 0), seg=10)
    m.box((-8, 0, 40), (6, 28, 12), INK, bevel=1)
    m.box((-4.6, 0, 40), (1, 22, 6), LIME, bevel=0)


def tripod(m):
    for a in (30, 150, 270):
        x, y = math.cos(math.radians(a)), math.sin(math.radians(a))
        m.pipe([(0, 0, 4), (x * 22, y * 22, -26)], 3, GRY, seg=8)


@picture
def NurseBolts(m):  # a white turret with a green cross and a little cap
    tripod(m)
    m.box((0, 0, 14), (30, 34, 26), SIL, bevel=4)
    m.box((16, 0, 13), (2, 20, 6), C(.05, .7, .15, glow=.3), bevel=.5)
    m.box((16, 0, 13), (2, 6, 20), C(.05, .7, .15, glow=.3), bevel=.5)
    m.box((0, 0, 31), (18, 24, 8), SIL, bevel=2)
    m.box((10, 0, 31), (1.5, 9, 3), RD, bevel=.3)


@picture
def GrillSergeant(m):  # a round grill on legs that shoots flames
    tripod(m)
    m.ball((0, 0, 14), 34, RD)
    m.ring((0, 0, 15), 17.5, 2.4, 3, INK, seg=26)
    m.cyl((20, 0, 14), 6, 20, INK, "x", seg=14)
    m.ball((34, 0, 14), 12, C(1, .3, .03, glow=.6))
    m.cyl((0, 0, 33), 3, 7, INK, seg=12)


@picture
def TwinTurrets(m):
    for s in SIDES:
        m.push((0, s * 17, 0), (0, 0, s * 12), .82)
        for a in (30, 150, 270):
            x, y = math.cos(math.radians(a)), math.sin(math.radians(a))
            m.pipe([(0, 0, 24), (x * 16, y * 16, 0)], 2.4, GRY, seg=8)
        m.box((0, 0, 34), (22, 22, 18), RD if s > 0 else BL, bevel=3)
        m.cyl((12, 0, 36), 6, 5, SUN, "x", seg=14)
        for t in SIDES:
            m.cyl((18, t * 8, 29), 2.8, 22, INK, "x", seg=10)
        m.pop()


@picture
def CeilingFan(m):
    m.push((0, 0, 0), (0, 52, 0))
    m.cyl((0, 0, 8), 10, 12, GOLD, seg=20)
    for i in range(4):
        a = 90 * i + 20
        m.box((26 * math.cos(math.radians(a)), 26 * math.sin(math.radians(a)), 6), (36, 14, 2.4), C(.62, .64, .70, .7), (12, 0, a), bevel=.8)
        m.box((10 * math.cos(math.radians(a)), 10 * math.sin(math.radians(a)), 8), (10, 6, 3), GOLD, (12, 0, a), bevel=.6)
    m.ball((0, 0, 18), 15, SUN, seg=18, rings=12)
    m.pop()


@picture
def MoonOnAChain(m):
    m.poly((0, 0, -8), arc(0, 0, 24, 55, 305, 22) + arc(13.2, 0, 19.7, 269, 91, 18), 11, C(.90, .82, .45), bevel=1.6)
    for y, z, r in ((-15, 1, 3.2), (-11, -13, 2.4), (-13, 12, 2)):
        m.cyl((5.6, y, z - 8), r, 1.6, C(.60, .50, .22), "x", seg=12, bevel=0)
    for i in range(4):
        m.ring((0, 6, 17 + i * 7), 5, 1.7, 2.4, SIL, "x" if i % 2 else (0, 90, 65), seg=12)
    m.ball((4, 10, -6), 5, SUN, seg=10, rings=7)


@picture
def LabGoggles(m):
    m.poly((-8, 0, 0), [(-34, 7), (34, 7), (34, -7), (-34, -7)], 5, INK, bevel=1)
    for s in SIDES:
        m.cyl((0, s * 14, 0), 14, 14, GRY, "x", seg=24, bevel=2)
        m.cyl((7, s * 14, 0), 10.6, 3, LIME, "x", seg=22, bevel=0)
        m.poly((9, s * 14 - 3, 3), [(-3, -3), (-1, -4), (4, 4), (2, 5)], 1, WH, bevel=0)
    m.box((3, 0, 0), (8, 6, 6), GOLD, bevel=1)


@picture
def ChiliOil(m):
    m.lathe((0, 0, 0), [(12, 0), (13, 3), (13, 28), (5, 38), (5, 46)], C(.75, .10, .02, .1), seg=20)
    m.cyl((0, 0, 50), 6, 8, INK, seg=12)
    m.box((12, 0, 17), (3, 17, 17), CR, bevel=.6)
    m.horn([(15, -5, 22), (15, 2, 21), (15, 6, 15), (15, 5, 10)], 4, RD, seg=9)
    m.pipe([(15, -5, 22), (15, -8, 25)], 1.4, GR, seg=6)
    m.horn([(4, 17, 24), (4, 26, 20), (4, 29, 9), (4, 25, 0)], 6, RD, seg=10)
    m.pipe([(4, 17, 24), (4, 13, 28)], 2, GR, seg=6)


@picture
def LoyaltyCard(m):
    m.push((0, 0, 0), (12, 0, 0))
    m.box((0, 0, 0), (3, 48, 32), PU, bevel=1.4)
    m.box((2, 0, 11), (1, 44, 5), GOLD, bevel=0)
    for i in range(8):
        y, z = -16.5 + 11 * (i % 4), 1 - 10 * (i // 4)
        m.cyl((1.8, y, z), 4, 1.4, CR, "x", seg=14, bevel=0)
        if i < 6:
            m.star((3, y, z), 3.4, 1.4, RD, "x", points=5, inner=.5)
    m.pop()


@picture
def CompanyCar(m):
    paper(m, (-3, 0, 12), 42, 34, C(.60, .78, .55), (0, 0, 0), 0)
    m.ring((0, 0, 14), 9, 2, 3, GR, "x", seg=18)
    for i, h in enumerate((9, 15, 12, 24, 34)):
        m.box((8, -18 + 9 * i, -8 + h / 2), (6, 6.4, h), LEAF if i > 2 else GOLD, bevel=.7)
    m.pipe([(13, -20, 4), (13, -8, 12), (13, 2, 8), (13, 18, 30)], 1.6, RD, seg=7)
    m.cone((13, 21, 34), 5, 9, RD, (-38, 0, 0), seg=8)


@picture
def OwnersManual(m):
    m.push((0, 0, 0), (0, 0, 14))
    m.box((0, 0, 0), (12, 34, 44), WH, bevel=.6)
    for x in (-7, 7):
        m.box((x, 0, 0), (2.6, 37, 47), BL, bevel=.8)
    m.box((0, -18, 0), (16, 3, 47), NAVY, bevel=1)
    m.gear((9, 2, 5), 11, 3, GOLD, "x", teeth=9)
    m.box((9, 2, -14), (1.4, 24, 3), CR, bevel=0)
    m.box((9, 2, -19), (1.4, 16, 2), CR, bevel=0)
    m.box((3, 9, -27), (1.4, 5, 12), RD, bevel=0)
    m.pop()


@picture
def GiantsCard(m):
    m.push((0, 5, 6), (10, 0, 0))
    m.box((0, 0, 0), (3, 44, 28), CR, bevel=.8)
    m.star((2.4, -12, 3), 7, 2, GOLD, "x", points=5, inner=.45)
    for i, w in enumerate((18, 14, 16)):
        m.box((2, 9, 7 - 6 * i), (1, w, 2.4), INK, bevel=0)
    m.pop()
    m.ball((4, -14, -17), (18, 24, 18), SKIN, seg=16, rings=11)
    m.horn([(9, -9, -16), (11, -4, -8), (9, -3, 1)], 8.4, SKIN, seg=12)
    for i in range(3):
        m.ball((10, -20 + 6 * i, -20), (12, 7, 15), SKIN, seg=12, rings=8)


@picture
def GrowingPains(m):
    m.lathe((0, 0, 0), [(11, 0), (15, 16), (17, 16), (17, 21)], C(.62, .25, .11), seg=20)
    m.cyl((0, 0, 21), 15, 2, BR, seg=20, bevel=0)
    m.pipe([(0, 0, 20), (0, -3, 32), (0, 1, 42)], 2.6, GR, seg=8)
    for s, z in ((1, 32), (-1, 38)):
        m.ball((0, s * 11, z), (5, 18, 9), LEAF, (s * 28, 0, 0), seg=14, rings=8)
    heart(m, (2, 1, 51), 11, RD, 7)
    m.box((12, 7, 52), (2, 15, 4.6), CR, (-35, 0, 0), bevel=.6)
    m.box((13.4, 7, 52), (1, 5, 5), PK, (-35, 0, 0), bevel=0)


@picture
def ProteinGrease(m):
    m.cyl((0, 0, 20), 18, 36, INK, seg=22, bevel=2)
    m.cyl((0, 0, 42), 19, 9, RD, seg=22, bevel=1)
    m.ring((0, 0, 20), 18.8, 2, 22, YL, seg=22)
    m.push((19, 0, 20))
    m.cyl((0, 0, 0), 1.8, 18, INK, "y", seg=8, bevel=0)
    for s in SIDES:
        m.cyl((0, s * 9, 0), 6, 3, INK, "y", seg=12, bevel=.4)
        m.cyl((0, s * 12, 0), 4, 3, INK, "y", seg=12, bevel=.4)
    m.pop()
    m.ball((4, 12, 47), (13, 11, 8), C(.85, .70, .30), seg=12, rings=8)
    m.ball((13, 14, 40), (7, 7, 15), C(.85, .70, .30), seg=10, rings=8)


@picture
def LuckyRust(m):
    m.box((0, 0, 2), (22, 44, 5), BR, bevel=1)
    m.box((-9, 0, 16), (4, 44, 28), C(.14, .06, .03), bevel=1)
    m.gear((-4, -12, 20), 9, 4, RUST, "x", teeth=8)
    screw(m, (0, 4, 14), .55, RUST)
    m.ring((0, 16, 12), 7, 3, 4, C(.45, .16, .05, .3), "x", seg=6)
    m.ring((-4, 14, 25), 5, 2, 3, RUST_DARK, "x", seg=14)
    m.rock((4, -12, 7), (11, 12, 8), RUST, detail=1)


@picture
def SlowLeak(m):
    m.pipe([(0, -28, 14), (0, 4, 14), (0, 14, 14), (0, 14, 2)], 7, COP, seg=14)
    m.ring((0, -12, 14), 9.6, 3, 7, GRY, "y", seg=16)
    m.ring((0, 14, -1), 9.4, 3, 6, GRY, seg=16)
    m.cyl((0, -2, 25), 2.4, 10, GRY, seg=8)
    m.ring((0, -2, 31), 10, 2.6, 3, RD, seg=16)
    m.box((0, -2, 31), (17, 2.6, 2.4), RD, bevel=0)
    m.ball((0, 14, -13), (8, 8, 12), C(.15, .70, .95, .1), seg=12, rings=9)
    m.ball((0, 14, -26), (22, 26, 4), C(.15, .60, .90, .1), seg=16, rings=6)


@picture
def GlassJaw(m):
    for z, k, mat in ((8, 1, 1), (-8, -1, 1)):
        m.poly((0, 0, z), arc(0, 0, 24, 0, 180 * k, 12, 15), 16, C(.50, .82, .92), bevel=2)
    for i in range(5):
        m.box((9, -14 + 7 * i, 5), (4, 6, 9), WH, bevel=1.2)
        m.box((9, -14 + 7 * i, -6), (4, 6, 8), WH, bevel=1.2)
    for pts in ([(9, 6, 22), (9, 10, 15), (9, 6, 11)], [(9, 10, 15), (9, 16, 13)], [(9, -9, -21), (9, -6, -15), (9, -11, -11)]):
        m.pipe(pts, 1, NAVY, seg=5)


@picture
def MarchingBoots(m):
    for s in SIDES:
        m.push((s * 5, s * 12, 0 if s > 0 else 7), (0, 0, 28))
        m.box((-4, 0, 22), (15, 14, 26), C(.16, .20, .07), bevel=2.5)
        m.ball((7, 0, 8), (24, 15, 15), C(.16, .20, .07), seg=14, rings=10)
        m.box((3, 0, 1.6), (32, 16, 4), INK, bevel=1)
        m.box((-4, 0, 34), (17, 16, 5), TAN, bevel=1.4)
        for z in (14, 19, 24, 29):
            m.box((4, 0, z), (2, 10, 1.6), CR, bevel=0)
        m.pop()


@picture
def SecondHandEye(m):
    eye(m, (0, 0, 8), 20, C(.10, .45, .75), (0, 0, 0))
    m.pipe([(-14, 6, -6), (-10, 12, -20), (-4, 4, -28)], 2.2, RD, seg=7)
    m.box((4, 17, -10), (2, 20, 13), YL, (-20, 0, 0), bevel=.8)
    m.pipe([(0, 9, -6), (4, 12, -7)], 1, CR, seg=5)
    for i in range(3):
        m.box((5.4, 14 + 4 * i, -9 - 1.6 * i), (1, 1.8, 7), INK, (-20, 0, 0), bevel=0)


@picture
def TapShoes(m):
    for s in SIDES:
        m.push((s * 3, s * 13, 0 if s > 0 else 8), (0, 18 if s < 0 else 0, 34))
        m.ball((5, 0, 9), (36, 15, 15), INK, seg=16, rings=10)
        m.ball((-7, 0, 13), (17, 11, 10), RD, seg=12, rings=8)
        m.box((3, 0, 2), (35, 14, 3), SIL, bevel=1)
        m.box((-10, 0, -1), (9, 13, 5), SIL, bevel=.8)
        m.box((6, 0, 16.4), (3, 9, 3), WH, bevel=.8)
        m.pop()
    for y, z in ((-30, 0), (32, 4), (-31, 14)):
        m.box((4, y, z), (2, 9, 2), SUN, (y * 1.2, 0, 0), bevel=0)


@picture
def OldBlanket(m):
    for i, (c, w) in enumerate(((C(.45, .10, .08), 46), (C(.55, .40, .12), 44), (C(.45, .10, .08), 42))):
        m.box((0, 0, 5 + 8 * i), (32, w, 8), c, bevel=3)
        for y in (-12, 0, 12):
            m.box((0, y, 5 + 8 * i), (32.6, 3, 8.2), CR if i % 2 == 0 else TE, bevel=2)
    m.box((14, 10, 24), (12, 12, 2), BL, (0, 20, 10), bevel=.5)
    for i in range(5):
        m.box((17, -18 + 9 * i, 0), (2, 2, 5), CR, bevel=0)


@picture
def StickyFingers(m):
    m.ball((0, 0, 8), (14, 28, 28), C(.85, .82, .25), seg=16, rings=12)
    for i, (y, z, a) in enumerate(((-11, 24, 16), (-3.6, 29, 5), (4, 28, -5), (11, 23, -16))):
        m.cyl((0, y, z), 4, 20, C(.85, .82, .25), (a, 0, 0), seg=12)
        m.ball((0, y - a * .16, z + 10), 8.6, C(.85, .82, .25), seg=12, rings=9)
    m.cyl((0, -18, 8), 4, 16, C(.85, .82, .25), (60, 0, 0), seg=12)
    m.cyl((0, 0, -9), 11, 9, OR, seg=18)
    m.cyl((9, 3, 9), 9, 3, GOLD, "x", seg=18)
    for y, z in ((8, 14), (14, 8), (-3, 4)):
        m.ball((8, y, z - 7), (5, 5, 13), LIME, seg=9, rings=8)


@picture
def VendingKey(m):
    m.push((0, 0, 0), (-38, 0, 0))
    m.ring((0, 0, 20), 11, 4.4, 5, GOLD, "x", seg=20)
    m.cyl((0, 0, -7), 3, 34, GOLD, seg=10)
    for z, w in ((-21, 9), (-15, 6), (-10, 9)):
        m.box((0, w / 2 + 1, z), (4, w, 4), GOLD, bevel=.5)
    m.pop()
    m.push((3, -19, -8), (8, 0, 0))
    m.box((0, 0, 0), (6, 18, 28), RD, bevel=1.4)
    m.box((3, -2, 4), (2, 11, 15), GLASS, bevel=0)
    for i in range(6):
        m.box((4.4, -5 + 6 * (i % 2), 9 - 5 * (i // 2)), (1, 3.4, 3), (GOLD, LEAF, OR)[i % 3], bevel=0)
    m.box((3.4, 0, -10), (1.4, 12, 3), INK, bevel=0)
    m.pop()


@picture
def TowerCrane(m):
    c = C(.90, .35, .45)
    m.poly((0, 0, 0), [(-14, 0), (0, 12), (14, 0), (0, -12)], 9, c, bevel=0)
    for s in SIDES:
        m.poly((-2, 0, 4), [(s * 2, 0), (s * 36, 26), (s * 14, -4)], 2.4, PK if s > 0 else C(.95, .55, .60), (0, s * 14, 0), bevel=0)
    m.poly((2, 0, 0), [(-10, 0), (-22, 27), (-15, 25), (-4, 5)], 3, c, bevel=0)
    m.poly((2, 0, 0), [(-22, 27), (-34, 20), (-15, 25)], 3, OR, bevel=0)
    m.poly((-3, 0, 0), [(8, 2), (30, -14), (12, -6)], 3, c, bevel=0)


@picture
def AdrenalinePump(m):
    m.push((0, 0, 4), (40, 0, 0))
    m.cyl((0, 0, 0), 9, 34, GLASS, seg=18, bevel=.6)
    m.cyl((0, 0, -5), 9.6, 22, C(.95, .12, .30, glow=.4), seg=18, bevel=0)
    m.cyl((0, 0, 18), 12, 3, WH, seg=16)
    m.cyl((0, 0, 26), 3, 16, SIL, seg=10)
    m.cyl((0, 0, 35), 9, 4, RD, seg=16)
    m.cone((0, 0, -20), 6, 8, WH, (180, 0, 0), seg=12, tip=.3)
    m.cyl((0, 0, -32), 1, 20, SIL, seg=6, bevel=0)
    m.pop()
    zap(m, (12, -16, 18), 13, SUN, 4)


@picture
def SpareRibs(m):
    m.ball((-4, 0, 0), (12, 50, 34), C(.42, .13, .04), seg=18, rings=12)
    for i in range(5):
        y = -18 + 9 * i
        m.pipe([(3, y, -22), (8, y, -8), (8, y, 8), (3, y, 24)], 2.6, CR, seg=8)
        m.ball((3, y, 25), 7, CR, seg=10, rings=7)
        m.box((7, y + 4.4, 0), (5, 4, 24), C(.55, .19, .06), bevel=1.6)


@picture
def BloodDiesel(m):
    m.box((0, 0, 18), (20, 34, 38), RD, bevel=3)
    m.cyl((0, 10, 40), 5, 8, INK, seg=12)
    m.pipe([(0, -13, 36), (0, -13, 44), (0, 1, 44), (0, 1, 36)], 2.6, RD, seg=8)
    m.poly((10.6, 0, 16), [(0, 13)] + arc(0, -4, 8, 30, -210, 12), 2, WH, bevel=0)
    m.poly((12, 0, 15), [(0, 8)] + arc(0, -4, 5, 30, -210, 12), 2, C(.50, .01, .03), bevel=0)
    m.pipe([(0, 10, 44), (3, 20, 47), (5, 24, 38)], 3, INK, seg=8)
    m.ball((5, 25, 28), (7, 7, 11), RD, seg=10, rings=8)


# --- the rest of the shop
@picture
def GhostPaint(m):
    m.cyl((0, 0, 14), 17, 28, SIL, seg=24, bevel=1)
    m.ring((0, 0, 14), 17.8, 2, 16, PU, seg=24)
    m.pipe([(0, -17, 26), (4, -10, 38), (4, 10, 38), (0, 17, 26)], 1.2, GRY, seg=6)
    m.lathe((0, 0, 28), [(15, -4), (11, 4), (10, 15), (6, 21), (1, 23)], WH, seg=20)
    for s in SIDES:
        m.ball((9, s * 4, 43), (4, 4.4, 7), INK, seg=10, rings=8)
        m.ball((2, s * 13, 38), (7, 9, 6), WH, seg=10, rings=7)
    m.ball((17, 6, 21), (4, 7, 14), WH, seg=10, rings=8)


@picture
def FortKnocks(m):
    st = C(.36, .36, .40)
    m.box((0, 0, 14), (20, 34, 28), st, bevel=1)
    for s in SIDES:
        m.cyl((2, s * 20, 19), 8, 38, st, seg=16, bevel=.6)
        for i in range(5):
            a = math.radians(72 * i)
            m.box((2 + 6.5 * math.cos(a), s * 20 + 6.5 * math.sin(a), 40), (4, 4, 6), st, (0, 0, 72 * i), bevel=.4)
    for i in range(3):
        m.box((8, -9 + 9 * i, 31), (4, 5.4, 7), st, bevel=.4)
    m.poly((10.6, 0, 1), [(8, 0)] + arc(0, 11, 8, 0, 180, 10) + [(-8, 0)], 2, BR, bevel=.4)
    m.ring((13, 0, 9), 4, 1.3, 2, GOLD, "x", seg=14)
    m.cyl((13, 0, 14), 1.8, 3, GOLD, "x", seg=10)


@picture
def GoldenScrew(m):
    screw(m, (0, 0, 0), 1.35, GOLD, (24, 0, 0), C(.95, .62, .12, .6))
    for y, z, r in ((-22, 14, 7), (22, -12, 6), (20, 20, 4)):
        m.star((6, y, z), r, 1.5, C(1, 1, .8, glow=1), "x", points=4, inner=.25)


@picture
def DrillSergeant(m):
    m.push((0, 0, 0), (0, 0, 40))
    m.cyl((-10, 0, 0), 11, 26, GR, "x", seg=18, bevel=2)
    m.cyl((6, 0, 0), 8, 8, GRY, "x", seg=16)
    m.cone((26, 0, 0), 8, 34, SIL, "x", seg=14)
    for i in range(5):
        m.ring((13 + 5.4 * i, 0, 0), 8.4 - 1.5 * i, 1.8, 1.8, GRY, (0, 78, 0), seg=14)
    m.box((-12, 0, -16), (9, 8, 20), INK, (0, 14, 0), bevel=1.6)
    m.cyl((-10, 0, 12), 17, 3, C(.20, .22, .08), seg=22)
    m.cyl((-10, 0, 18), 9, 11, C(.20, .22, .08), seg=18, bevel=2)
    m.ring((-10, 0, 14.6), 9.8, 1.6, 3, INK, seg=18)
    m.star((0, 0, 18), 4, 2, GOLD, "x", points=5, inner=.45)
    m.pop()


@picture
def PerpetualMotion(m):
    m.box((0, 0, 2), (24, 48, 4), BR, bevel=1)
    for s in SIDES:
        for x in (-9, 9):
            m.cyl((x, s * 21, 21), 1.6, 36, GOLD, seg=8, bevel=0)
        m.cyl((0, s * 21, 39), 1.6, 20, GOLD, "x", seg=8, bevel=0)
    for x in (-9, 9):
        m.cyl((x, 0, 39), 1.6, 42, GOLD, "y", seg=8, bevel=0)
    for i in range(5):
        y, dy, z = -13 + 6.5 * i, (-12 if i == 0 else 0), (18 if i == 0 else 13)
        for x in (-9, 9):
            m.pipe([(x, y, 39), (0, y + dy, z)], .5, WH, seg=5)
        m.ball((0, y + dy, z), 7, SIL if i else ICE, seg=14, rings=10)
    m.poly((2, -27, 30), arc(0, 0, 9, 100, 200, 7) + arc(0, 0, 6.4, 200, 100, 7), 1.5, ICE, bevel=0)


@picture
def CrownOfBolts(m):
    m.ring((0, 0, 6), 23, 3, 11, GOLD, seg=28)
    for i in range(8):
        a = 45 * i + 10
        x, y = 21.5 * math.cos(math.radians(a)), 21.5 * math.sin(math.radians(a))
        m.cyl((x, y, 19), 3, 18, GOLD, seg=10, bevel=0)
        m.cyl((x, y, 30), 5.4, 5, C(.95, .62, .12, .6), seg=6)
        m.ball((23 * math.cos(math.radians(a + 22)), 23 * math.sin(math.radians(a + 22)), 6), 6, RD if i % 2 else ICE, seg=10, rings=7)


@picture
def TitaniumGrin(m):
    m.poly((0, 0, 0), [(-27, 11)] + arc(0, 18, 28, 196, 344, 14, 30) + [(27, 11)] , 10, RD, bevel=2)
    for i in range(6):
        y = -17.5 + 7 * i
        k = abs(y) * .22
        m.box((6, y, 6), (6, 6.4, 10), C(.70, .74, .82, .8), bevel=1.2)
        m.box((6, y, -5 + k), (6, 6.4, 10 - k), C(.70, .74, .82, .8), bevel=1.2)
    m.box((9.4, 10.5, 6), (2, 6.6, 10.4), GOLD, bevel=1)
    m.star((12, -11, 9), 8, 1.5, C(1, 1, 1, glow=1), "x", points=4, inner=.22)


@picture
def Dustpan(m):
    m.poly((0, 0, 0), [(-20, -16), (20, -16), (16, 8), (-16, 8)], 4, TE, (0, 34, 0), bevel=1)
    for s in SIDES:
        m.box((4, s * 18, -3), (10, 3, 24), TE, (0, 34, s * 4), bevel=.8)
    m.cyl((-9, 0, 18), 3.4, 24, TE, (0, 20, 0), seg=12)
    for y, z in ((-8, -8), (3, -5), (9, -11)):
        m.ring((9 - z * .3, y, z), 4.6, 2, 3, GOLD, (0, 60, y * 9), seg=6)
    m.push((12, 14, 2), (-38, 0, 0))
    m.cyl((0, 0, 20), 2.6, 26, WOOD, seg=10)
    m.box((0, 0, 5), (6, 24, 6), WOOD, bevel=1)
    for i in range(6):
        m.box((0, -10 + 4 * i, -4), (5, 3.4, 13), YL, bevel=.6)
    m.pop()


@picture
def NightCleaner(m):
    m.cyl((0, -8, 11), 14, 22, BL, seg=22, r2=16, bevel=1)
    m.ring((0, -8, 22), 17, 3, 3, SIL, seg=22)
    m.cyl((0, -8, 21), 14, 2, C(.55, .85, .95, glow=.3), seg=20, bevel=0)
    for x, y, d in ((4, -13, 8), (6, -5, 6), (0, -3, 9), (-2, -12, 7)):
        m.ball((x, y, 24), d, WH, seg=10, rings=8)
    m.push((4, 14, 24), (-14, 0, 0))
    m.cyl((0, 0, 8), 1.8, 50, WOOD, seg=8, bevel=0)
    m.cyl((0, 0, -16), 4, 6, RD, seg=12)
    for i in range(7):
        a = math.radians(51.4 * i)
        m.pipe([(0, 0, -18), (6 * math.cos(a), 6 * math.sin(a), -24), (8 * math.cos(a), 8 * math.sin(a), -33)], 2.2, CR, seg=6)
    m.pop()
    m.poly((-4, -18, 48), arc(0, 0, 10, 60, 300, 14) + arc(5.4, 0, 8.4, 262, 98, 12), 3, SUN, bevel=.4)


@picture
def CombineHarvester(m):
    m.push((0, 0, 0), (0, 0, 20))
    m.box((-6, 0, 24), (34, 26, 22), GR, bevel=2)
    m.box((4, 0, 40), (15, 20, 14), GLASS, bevel=1.4)
    m.box((4, 0, 48), (18, 23, 3), GR, bevel=.8)
    for s in SIDES:
        wheel(m, (8, s * 16, 12), 12, 8, RUBBER, YL)
        wheel(m, (-20, s * 14, 8), 8, 6, RUBBER, YL)
    m.cyl((28, 0, 10), 4, 48, GRY, "y", seg=12)
    for i in range(6):
        a = math.radians(60 * i)
        m.box((28 + 10 * math.cos(a), 0, 12 + 10 * math.sin(a)), (3, 46, 3), RD, bevel=.4)
    for s in SIDES:
        m.star((28, s * 24, 12), 13, 2, YL, "y", points=6, inner=.4)
    m.pipe([(-10, 6, 34), (-12, 10, 50), (-12, 26, 54)], 3, YL, seg=10)
    m.pop()


@picture
def ChickenFeed(m):
    m.box((0, 0, 18), (20, 30, 34), TAN, bevel=4)
    m.poly((0, 0, 38), [(-13, -4), (13, -4), (17, 5), (9, 3), (3, 7), (-6, 3), (-16, 6)], 16, TAN, bevel=1.4)
    m.box((10, 0, 18), (2, 22, 20), CR, bevel=.6)
    m.ball((11, -1, 19), (4, 12, 11), WH, seg=12, rings=8)
    m.cone((12, 6, 19), 2.4, 6, OR, (-90, 0, 0), seg=6)
    m.ball((11, -1, 26), (3, 5, 5), RD, seg=8, rings=6)
    m.ball((13, 1.5, 21), 2, INK, seg=6, rings=5)
    for y, x in ((-16, 14), (-9, 19), (0, 17), (8, 20), (16, 14), (21, 8), (-20, 8)):
        m.ball((x, y, 1), (5, 5, 4), YL, seg=8, rings=6)


@picture
def SteelBeak(m):
    m.push((0, 0, 0), (0, 0, 62))
    st = C(.62, .65, .72, .8)
    m.horn([(-8, 0, 10), (8, 0, 9), (22, 5, 3), (28, 9, -9)], 17, st, seg=14)
    m.horn([(-8, 0, -8), (6, 1, -10), (17, 4, -13)], 11, C(.42, .44, .50, .8), seg=12)
    m.ring((-12, 0, 2), 22, 5, 9, RD, "x", seg=22)
    for a in range(0, 360, 60):
        m.cyl((-7, 19 * math.cos(math.radians(a)), 2 + 19 * math.sin(math.radians(a))), 2.4, 3, GOLD, "x", seg=6)
    m.ball((6, -9, 17), (5, 3, 3), INK, seg=8, rings=6)
    m.star((26, 12, 16), 9, 1.5, C(1, 1, 1, glow=1), "x", points=4, inner=.22)
    m.pop()


@picture
def RoosterMode(m):
    m.ball((0, 0, 0), (34, 34, 36), RD, seg=20, rings=14)
    for y, z, d in ((-10, 21, 12), (0, 25, 15), (10, 21, 12)):
        m.flame((0, y, z - 4), d * .5, d * 1.8, FIRE, SUN, 2)
    m.cone((19, 0, -1), 7, 15, GOLD, "x", seg=8)
    m.ball((14, 0, -13), (7, 7, 13), C(.85, .10, .10), seg=10, rings=8)
    for s in SIDES:
        m.ball((13, s * 8, 6), 9, SUN, seg=12, rings=9)
        m.box((15.6, s * 8, 11), (6, 13, 4.4), INK, (s * 24, 0, 0), bevel=.8)
        m.flame((-6, s * 20, -14), 7, 26, FIRE, SUN, 2)


@picture
def SecondNest(m):
    for i in range(3):
        m.ring((0, 0, 4 + 5 * i), 20 + 3 * i, 7, 6, (BR, TAN, WOOD)[i], seg=18)
    for i in range(16):
        a = 22.5 * i
        m.cyl((23 * math.cos(math.radians(a)), 23 * math.sin(math.radians(a)), 8 + i % 3 * 3), 1, 22, TAN if i % 2 else CR, (68, 0, a + (i % 5) * 9), seg=5, bevel=0)
    for x, y, c in ((0, -9, WH), (4, 9, SIL)):
        m.ball((x, y, 21), (17, 17, 24), c, seg=16, rings=12)
    m.gear((12, 10, 22), 5, 2, GOLD, "x", teeth=8)
    m.pipe([(9, -13, 28), (9, -9, 24), (9, -12, 20), (9, -7, 16)], .8, INK, seg=5)


@picture
def BentAntenna(m):
    m.box((0, 0, 8), (18, 34, 18), WOOD, bevel=2)
    m.box((9, -4, 8), (2, 20, 13), C(.35, .55, .50, glow=.4), bevel=1)
    for z in (4, 12):
        m.cyl((9.6, 11, z), 2.6, 3, GOLD, "x", seg=10)
    m.dome((0, 0, 17), (12, 14, 5), INK)
    m.pipe([(0, -3, 18), (0, -14, 32), (0, -11, 40), (0, -22, 52)], 1.2, SIL, seg=7)
    m.pipe([(0, 3, 18), (0, 16, 50)], 1.2, SIL, seg=7)
    m.ball((0, -22, 52), 5, RD, seg=10, rings=7)
    m.ball((0, 16, 50), 5, RD, seg=10, rings=7)
    for r in (8, 13):
        m.poly((0, 16, 50), arc(0, 0, r, 20, 75, 6) + arc(0, 0, r - 2, 75, 20, 6), 1.5, SUN, bevel=0)


@picture
def PaperUmbrella(m):
    m.push((0, 0, 0), (-22, 0, 0))
    for i in range(12):
        a, b = math.radians(30 * i), math.radians(30 * i + 30)
        bm_c = (PK if i % 2 else SUN) if False else (C(.90, .20, .32) if i % 2 else C(.95, .75, .25))
        m.push((0, 0, 16), (0, 0, 30 * i + 15))
        m.poly((13, 0, 0), [(-7, -13), (7, -13), (0, 13)], 1.6, bm_c, (0, -62, 0), bevel=0)
        m.pop()
    m.cyl((0, 0, -4), 1.5, 54, TAN, seg=8, bevel=0)
    m.ball((0, 0, 24), 5, RD, seg=10, rings=7)
    m.pop()


@picture
def RubberBandBall(m):
    m.ball((0, 0, 0), 41, C(.60, .30, .12), seg=22, rings=16)
    cs = (RD, BL, GR, YL, OR, PU, TE, PK)
    for i in range(16):
        m.ring((0, 0, 0), 21.6 + (i % 3) * .5, 2, 3.6, cs[i % 8], (i * 37 % 180, i * 61 % 180, i * 23), seg=26)


@picture
def VampireBattery(m):
    m.push((0, 0, 0), (0, 0, 0))
    m.cyl((0, 0, 20), 13, 34, INK, seg=22, bevel=1.5)
    m.cyl((0, 0, 32), 13.4, 8, RD, seg=22, bevel=.6)
    m.cyl((0, 0, 39), 5, 5, SIL, seg=14)
    for s in SIDES:
        m.ball((12, s * 5, 25), (4, 5, 4), RD if False else C(1, .1, .05, glow=1), (s * 20, 0, 0), seg=10, rings=7)
        m.cone((13, s * 3.4, 12), 1.7, 6, WH, (180, 0, 0), seg=6)
        m.poly((-6, s * 12, 28), [(0, 8), (s * 10, 13), (s * 22, 8), (s * 17, 2), (s * 15, -5), (s * 9, -2), (0, -9)], 3, C(.38, .02, .06), bevel=.4)
    m.box((13, 0, 15.6), (2, 12, 1.6), WH, bevel=0)
    m.pop()


@picture
def TrafficCone(m):
    m.box((0, 0, 2), (36, 36, 5), OR, bevel=1.5)
    m.lathe((0, 0, 4), [(14, 0), (10.4, 13)], OR, seg=20)
    m.lathe((0, 0, 17), [(10.8, 0), (8.2, 9)], WH, seg=20)
    m.lathe((0, 0, 26), [(8, 0), (6.2, 7)], OR, seg=20)
    m.lathe((0, 0, 33), [(6.4, 0), (4.6, 6)], WH, seg=20)
    m.lathe((0, 0, 39), [(4.4, 0), (2.6, 8)], OR, seg=20)


@picture
def TaxRefund(m):
    m.poly((0, 0, 0), [(-24, -15), (24, -15), (24, 14), (-24, 14)], 4, TAN, bevel=.8)
    m.poly((3, 0, 0), [(-24, 14), (24, 14), (0, -3)], 2, C(.62, .42, .22), bevel=.4)
    m.box((-1, 2, 17), (2, 38, 22), C(.35, .60, .32), (6, 0, 0), bevel=.4)
    m.cyl((.6, 2, 21), 5, 1.4, CR, "x", seg=14, bevel=0)
    m.box((-3, -4, 21), (2, 38, 22), LEAF, (-8, 0, 0), bevel=.4)
    for y, z in ((-12, -14), (-4, -19), (6, -15)):
        m.cyl((7, y, z), 6, 3, GOLD, (0, 78, y), seg=18, bevel=.6)
    seal(m, (5, 0, -2), 7)


@picture
def GrandfatherClock(m):
    m.box((0, 0, 3), (18, 26, 7), WOOD, bevel=1.4)
    m.box((0, 0, 24), (14, 19, 38), WOOD, bevel=1.4)
    m.box((0, 0, 52), (17, 26, 24), WOOD, bevel=1.6)
    m.poly((0, 0, 66), [(-15, -3), (15, -3), (9, 5), (0, 9), (-9, 5)], 17, WOOD, bevel=1)
    m.cyl((9, 0, 52), 9.6, 2, CR, "x", seg=22, bevel=0)
    m.ring((9.4, 0, 52), 11, 2, 3, GOLD, "x", seg=22)
    m.box((11, 0, 55), (1, 1.6, 7), INK, bevel=0)
    m.box((11, 2.4, 52), (1, 5.4, 1.6), INK, bevel=0)
    m.box((7, 0, 23), (2, 12, 29), INK, bevel=.5)
    m.box((9, 1.4, 27), (1, 1.4, 18), GOLD, (6, 0, 0), bevel=0)
    m.cyl((9.4, 2.6, 16), 4, 2, GOLD, "x", seg=16)


@picture
def JetKettle(m):
    m.push((0, 0, 0), (12, 0, 0))
    m.lathe((0, 0, 0), [(15, 0), (18, 6), (16, 20), (8, 28)], RD, seg=22)
    m.ball((0, 0, 30), 6, INK, seg=10, rings=8)
    m.pipe([(0, 14, 10), (0, 24, 16), (0, 29, 26)], 3.4, RD, seg=10)
    m.pipe([(0, -10, 24), (0, -8, 38), (0, 8, 38), (0, 10, 24)], 2.2, INK, seg=8)
    for x in (-13, 13):
        m.cyl((x, -13, 9), 6, 18, SIL, (90, 0, 0), seg=14)
        m.push((x, -22, 9), (92, 0, 0))
        m.flame((0, 0, 0), 6, 22, FIRE, SUN, 3)
        m.pop()
    for y, z, d in ((31, 33, 8), (35, 40, 6)):
        m.ball((0, y, z), d, WH, seg=10, rings=7)
    m.pop()


@picture
def LongFuse(m):
    m.ball((0, -12, -8), 28, C(.05, .05, .07), seg=22, rings=16)
    m.cyl((0, -12, 7), 5, 5, SIL, seg=12)
    pts = [(0, -12, 9), (0, -10, 18), (0, 2, 22), (0, 8, 14), (0, 6, 2), (0, 14, -6), (0, 24, 0), (0, 22, 12), (0, 28, 22)]
    m.pipe(pts, 1.8, CR, seg=8)
    m.star((2, 29, 25), 10, 3, FIRE, "x", points=9, inner=.45)
    m.star((4, 29, 25), 6, 3, SUN, "x", points=9, inner=.45)


@picture
def SnakeOil(m):
    m.lathe((0, 0, 0), [(12, 0), (13, 3), (13, 28), (5, 36), (5, 43)], C(.50, .22, .04, .1), seg=20)
    m.cyl((0, 0, 46), 6, 7, TAN, seg=12)
    pts = []
    for i in range(27):
        a = i * .48
        pts.append((16 * math.cos(a), 16 * math.sin(a), 3 + i * 1.15))
    m.pipe(pts, 3.4, GR, seg=8)
    x, y, z = pts[-1]
    m.pipe([pts[-1], (18, 6, 38), (20, 4, 42)], 3.2, GR, seg=8)
    m.ball((22, 4, 43), (13, 10, 8), LEAF, seg=12, rings=8)
    for s in SIDES:
        m.ball((25, 4 + s * 3.4, 46), 3, SUN, seg=8, rings=6)
    m.pipe([(28, 4, 42), (33, 5, 41), (36, 7, 42)], .7, RD, seg=5)


@picture
def KnittingNeedles(m):
    m.ball((0, 0, -4), 33, TE, seg=20, rings=14)
    for i in range(9):
        m.ring((0, 0, -4), 17.2, 1.8, 3, C(.10, .60, .58) if i % 2 else TE, (20 + i * 8, 30 + i * 21, i * 15), seg=24)
    for s in SIDES:
        m.push((-1, 0, 2), (s * 38, 0, 0))
        m.cyl((s * 4, 0, 4), 1.7, 66, SIL, seg=8, bevel=0)
        m.cone((s * 4, 0, 41), 1.7, 8, SIL, seg=8)
        m.ball((s * 4, 0, -30), 7, RD, seg=10, rings=8)
        m.pop()
    m.pipe([(8, 10, -17), (10, 22, -21), (10, 32, -17)], 1.4, TE, seg=6)


@picture
def SelfHelpTape(m):
    m.box((0, 0, 0), (7, 50, 32), C(.12, .12, .15), bevel=2)
    m.box((4, 0, 3), (1.4, 42, 20), C(.95, .70, .20), bevel=.4)
    m.box((4.6, 0, 1), (1.4, 28, 9), INK, bevel=1)
    for s in SIDES:
        m.cyl((5.4, s * 9, 1), 4, 1.6, WH, "x", seg=14, bevel=0)
        m.star((6.4, s * 9, 1), 2.4, 1, INK, "x", points=6, inner=.6)
    m.poly((5, 0, -12), [(-14, -4), (14, -4), (11, 4), (-11, 4)], 1.6, GRY, bevel=.3)
    m.push((5.6, 0, 9.4), None, .5)
    for i in range(3):
        m.star((0, -14 + 14 * i, 0), 6, 2, RD, "x", points=5, inner=.45)
    m.pop()


@picture
def CompostHeater(m):
    for i in range(4):
        m.box((0, 0, 4 + 8 * i), (30, 36, 6), WOOD, bevel=.8)
    m.ball((0, 0, 33), (28, 34, 16), C(.12, .06, .02), seg=16, rings=9)
    m.pipe([(6, 4, 38), (8, 6, 48)], 1.4, GR, seg=6)
    for s in SIDES:
        m.ball((8, 6 + s * 5, 51), (4, 11, 6), LEAF, (s * 28, 0, 0), seg=10, rings=7)
    m.horn([(8, -13, 36), (10, -8, 42), (12, -12, 48)], 4, C(.90, .75, .20), seg=8)
    m.ball((13, -3, 38), 9, RD, seg=12, rings=8)
    m.cyl((16, 0, 16), 7, 3, INK, "x", seg=16)
    m.cyl((17.6, 0, 16), 5, 2, FIRE, "x", seg=14, bevel=0)


@picture
def MarbleStatue(m):
    mb = C(.74, .74, .78)
    m.box((0, 0, 4), (26, 28, 8), mb, bevel=1.4)
    m.box((0, 0, 10), (21, 23, 5), GOLD, bevel=.8)
    m.lathe((0, 0, 12), [(9, 0), (15, 8), (17, 13), (8, 19), (6, 26)], mb, seg=20)
    m.box((0, 0, 46), (17, 19, 19), mb, bevel=4)
    for s in SIDES:
        m.ball((8.4, s * 4.4, 48), (3, 5, 3), GRY, seg=10, rings=6)
        m.cyl((0, s * 10.6, 46), 3.6, 3, mb, "y", seg=12)
    m.box((8.6, 0, 41), (2, 9, 1.6), GRY, bevel=0)
    for i in range(9):
        a = math.radians(-20 + 27.5 * i)
        m.ball((1, 11 * math.cos(a), 53 + 5 * math.sin(a)), (4, 7, 4), GOLD, (math.degrees(a), 0, 0), seg=8, rings=6)


@picture
def StormInAJar(m):
    jar(m, 19, 40, C(.12, .16, .32), SIL)
    for y, z, d in ((-9, 31, 14), (2, 34, 17), (11, 30, 13)):
        m.ball((15, y, z), (12, d, d * .8), C(.50, .54, .66), seg=14, rings=9)
    zap(m, (21, 1, 15), 13, SUN, 4)
    for y, z in ((-11, 16), (12, 14), (-7, 8), (9, 6)):
        m.ball((19, y, z), (3, 2.4, 6), ICE, (12, 0, 0), seg=8, rings=6)


@picture
def TheBigRedButton(m):
    m.box((0, 0, 6), (44, 44, 12), GRY, bevel=2)
    for i in range(6):
        m.box((22.4, -18.5 + 7.4 * i, 6), (1, 4, 9), YL if i % 2 == 0 else INK, (18, 0, 0), bevel=0)
        m.box((-18.5 + 7.4 * i, 22.4, 6), (4, 1, 9), YL if i % 2 == 0 else INK, bevel=0)
    m.cyl((0, 0, 14), 19, 5, SIL, seg=26)
    m.cyl((0, 0, 20), 15, 9, RD, seg=26, bevel=1)
    m.dome((0, 0, 24), (30, 30, 9), C(1, .06, .03, glow=.35), seg=26)


@picture
def OffSwitch(m):  # a big lever on a wall plate, pushed up, with a green light on
    m.box((0, 0, 0), (6, 40, 56), SIL, bevel=3)
    for s in SIDES:
        for t in SIDES:
            m.cyl((3.6, s * 15, t * 23), 2.2, 2, INK, "x", seg=10)
    m.box((4, 0, -2), (4, 14, 30), INK, bevel=1.5)
    m.push((7, 0, -2), (0, -34, 0))
    m.box((6, 0, 0), (16, 7, 7), GRY, bevel=1.5)
    m.ball((17, 0, 0), 7.5, RD)
    m.pop()
    m.ball((4, 0, 21), 5, C(.1, .9, .2, glow=.8))


@picture
def ExtensionCord(m):
    for r, z in ((19, 0), (17, 5), (15, 10)):
        m.ring((0, -6, z), r, 4.4, 5, OR, seg=26)
    m.pipe([(14, -6, 10), (18, 10, 16), (12, 20, 24)], 2.2, OR, seg=8)
    m.push((10, 24, 30), (-38, 0, 0))
    m.box((0, 0, 0), (9, 12, 15), INK, bevel=2)
    for s in SIDES:
        m.box((0, s * 3, 11), (2, 2, 10), SIL, bevel=0)
    m.pop()
    m.box((-2, -10, 24), (11, 30, 12), CR, (0, 0, 8), bevel=2)
    for s in SIDES:
        for t in SIDES:
            m.box((4.4, -10 + s * 7 + t * 2, 24), (1.4, 1.4, 5), INK, (0, 0, 8), bevel=0)
    m.star((6, 5, 40), 9, 2, SUN, "x", points=8, inner=.4)


@picture
def VentureCapital(m):
    m.box((0, 0, 0), (12, 46, 30), BR, bevel=2.5)
    m.box((0, 0, 4), (13, 47, 2), INK, bevel=0)
    m.pipe([(0, -8, 14), (0, -8, 22), (0, 8, 22), (0, 8, 14)], 2.2, INK, seg=8)
    m.push((7, 0, 0))
    m.box((0, 0, 0), (2, 16, 14), C(.10, .30, .55), bevel=.6)
    for i in range(3):
        m.box((1.4, 0, 4 - 4 * i), (1, 12, 2), LIME if i != 1 else ICE, bevel=0)
    m.pop()
    for y, z, a in ((-17, 18, 20), (17, 19, -18), (22, 13, -40)):
        m.box((-2, y, z), (2, 12, 18), LEAF, (a, 0, 0), bevel=.4)
    for i in range(3):
        m.cyl((10, -19, -17 + 4 * i), 7, 3.4, GOLD, seg=18, bevel=.6)


@picture
def OliveBranch(m):
    m.pipe([(0, -28, -16), (0, -10, -8), (0, 8, 2), (0, 26, 18)], 1.7, BR, seg=8)
    for y, z, a in ((-18, -4, 70), (-12, -18, -20), (-4, 5, 75), (4, -8, -10), (10, 14, 80), (19, 4, 0), (30, 25, 40)):
        m.ball((0, y, z), (4, 20, 8), C(.22, .40, .12), (a, 0, 0), seg=12, rings=8)
    for y, z in ((-3, -9), (13, 1), (-20, -17)):
        m.ball((5, y, z), (8, 8, 11), C(.12, .10, .20), seg=12, rings=9)
    m.ring((0, -25, -14.6), 4, 2, 4, RD, "y", seg=12)


@picture
def StainedGlass(m):
    m.ball((-6, 0, 2), (36, 40, 42), GRY, seg=20, rings=14)
    cs = (C(.85, .10, .08, glow=.35), C(.95, .65, .08, glow=.35), C(.08, .30, .85, glow=.35), C(.12, .60, .20, glow=.35), C(.55, .12, .70, glow=.35), C(.10, .65, .75, glow=.35))
    for i in range(6):
        y, z = (-11 + 11 * (i % 3)), 7 - 9 * (i // 3)
        m.box((13.4 - abs(y) * .32, y, z), (4, 10, 8), cs[i], (0, 0, y * 2.2), bevel=.4)
    m.box((14.4, 0, 2.4), (5, 35, 1.6), GOLD, bevel=0)
    for s in SIDES:
        m.box((13.4, s * 5.6, 2.4), (5, 1.6, 20), GOLD, bevel=0)
        m.cyl((-4, s * 20, 2), 5, 4, GOLD, "y", seg=14)
    m.poly((-6, 0, 26), [(0, -6)] + arc(0, 6, 9, -20, 200, 10), 6, RD, bevel=1)


@picture
def RudeSticker(m):
    m.push((0, 0, 0), (-8, 0, 0))
    m.box((0, 0, 0), (2.4, 60, 30), YL, bevel=.6)
    m.box((1.4, 0, 0), (1, 56, 26), INK, bevel=0)
    m.cyl((2.4, -14, 0), 10, 2, YL, "x", seg=20, bevel=0)
    for s in SIDES:
        m.box((4, -14 + s * 4, 3), (1, 3, 4), INK, bevel=0)
    m.ball((4, -14, -4), (4, 6, 9), RD, seg=10, rings=7)
    for i, w in enumerate((26, 20, 24)):
        m.box((2.4, 13 - (26 - w) / 2, 7 - 7 * i), (1, w, 3.6), WH if i != 1 else RD, bevel=0)
    m.pop()
    m.poly((3, 29, 13), [(-7, 3), (4, 3), (4, -8)], 2, CR, bevel=0)


@picture
def Ceasefire(m):
    paper(m, (-4, 0, 6), 36, 44, CR, None, 3)
    for s in SIDES:
        m.cyl((4, s * 17, -9), 6, 16, BL if s > 0 else RD, "y", seg=14)
        m.ball((4, s * 7, -8), (12, 15, 12), SKIN if s > 0 else SIL, seg=14, rings=10)
        for i in range(3):
            m.ball((9, s * 1.6 - s * 5, -4 - 4 * i), (6, 11, 4.4), SKIN if s < 0 else SIL, seg=10, rings=7) if s > 0 else None
    m.ball((6, -14, 23), (4, 9, 7), WH, seg=10, rings=7)


@picture
def DiplomaticImmunity(m):
    m.push((0, 0, 0), (0, 0, 0))
    m.box((0, 0, 0), (7, 38, 48), C(.08, .10, .34), bevel=2)
    m.box((4, 0, 0), (1, 32, 42), GOLD, bevel=0)
    m.box((4.4, 0, 0), (1, 30, 40), C(.08, .10, .34), bevel=0)
    m.ring((5.4, 0, 5), 11, 1.6, 2, GOLD, "x", seg=22)
    m.ring((5.4, 0, 5), 11, 1.4, 2, GOLD, (0, 90, 0), seg=22)
    m.cyl((5.4, 0, 5), .9, 21, GOLD, seg=6, bevel=0)
    m.cyl((5.4, 0, 5), .9, 21, GOLD, "y", seg=6, bevel=0)
    m.poly((5.2, 0, 5), arc(0, 0, 5.6, 0, 360, 16), 1.4, GOLD, bevel=0)
    for z, w in ((-13, 24), (18, 20)):
        m.box((5, 0, z), (1.4, w, 3), GOLD, bevel=0)
    m.pop()
    seal(m, (8, 14, -17), 9)
    for s in SIDES:
        m.box((6, 14 + s * 4, -28), (1.6, 6, 14), RD, (s * 14, 0, 0), bevel=.3)


@picture
def Whetstone(m):
    m.box((0, 0, -10), (22, 44, 9), C(.36, .37, .42), bevel=1.4)
    m.box((0, 0, -4), (22, 44, 4), C(.60, .42, .28), bevel=.8)
    m.push((4, 2, 8), (62, 0, 0))
    m.poly((0, 0, 12), [(-6, -16), (6, -16), (6, 16), (-6, 26)], 2.4, SIL, bevel=.8)
    m.cyl((0, 0, -12), 3.6, 17, BR, seg=10)
    m.pop()
    for y, z, r in ((-16, 5, 9), (-24, 12, 5), (-9, 14, 5)):
        m.star((12, y, z), r, 1.6, SUN, "x", points=6, inner=.3)


@picture
def AmmoBelt(m):
    for i in range(9):
        t = i / 8
        a = 200 + 140 * t
        y, z = 32 * math.cos(math.radians(a)), 24 + 30 * math.sin(math.radians(a))
        m.push((0, y, z), (a - 270, 0, 0))
        m.cyl((0, 0, -2), 3.4, 19, GOLD, seg=12, bevel=.4)
        m.cone((0, 0, 12), 3.2, 10, COP, seg=12, tip=.1)
        m.cyl((0, 0, -12), 3.8, 2, C(.60, .35, .05, .7), seg=12, bevel=0)
        m.box((0, 0, 1), (9, 8.6, 4), GR, bevel=.8)
        m.box((0, 0, -6), (9, 8.6, 4), GR, bevel=.8)
        m.pop()


@picture
def SousChef(m):
    m.cyl((0, 0, 7), 14, 14, WH, seg=24, bevel=1)
    for x, y, z, d in ((0, 0, 24, 26), (4, -13, 21, 20), (4, 13, 21, 20), (12, 0, 21, 18), (-9, 8, 21, 18), (-9, -8, 21, 18)):
        m.ball((x, y, z), d, WH, seg=16, rings=12)
    m.ring((0, 0, 2), 14.8, 2, 4, RD, seg=24)
    m.push((14, 5, 14), (-42, 0, 0))
    m.cyl((0, 0, -4), 1.6, 26, WOOD, seg=8, bevel=0)
    m.ball((0, 0, 12), (5, 10, 14), WOOD, seg=12, rings=8)
    m.pop()


@picture
def HazmatSuit(m):
    m.box((0, 0, 8), (20, 32, 20), YL, bevel=5)
    m.ball((0, 0, 28), (30, 32, 34), YL, seg=20, rings=14)
    m.box((13, 0, 30), (6, 21, 13), GRY, bevel=2.4)
    m.box((15, 0, 30), (4, 17, 9), C(.25, .75, .85, glow=.4), bevel=1.4)
    m.cyl((15, 0, 17), 6, 8, GRY, "x", seg=16)
    m.cyl((19.6, 0, 17), 4, 2, INK, "x", seg=14, bevel=0)
    for s in SIDES:
        m.cyl((11, s * 10, 15), 4, 6, GRY, (0, 90, s * 35), seg=12)
        m.box((10.4, s * 9, 3), (1.4, 5, 7), INK, (s * 24, 0, 0), bevel=0)


@picture
def ToolBelt(m):
    m.ring((0, 0, 0), 27, 3, 9, BR, (0, 12, 0), seg=28)
    m.box((26, 0, -5), (4, 13, 11), GOLD, (0, 12, 0), bevel=1)
    for s in SIDES:
        m.box((21, s * 17, -10), (9, 14, 17), TAN, (0, 0, s * 38), bevel=1.6)
    m.push((21, -17, 8), (6, 0, 0))
    m.cyl((0, 0, 0), 2, 20, WOOD, seg=8, bevel=0)
    m.box((0, 0, 12), (6, 18, 7), SIL, bevel=1.2)
    m.pop()
    m.push((21, 17, 8), (-8, 0, 0))
    m.box((0, 0, 0), (3, 5, 22), RD, bevel=.8)
    m.ring((0, 0, 14), 6.4, 3, 4, SIL, "x", seg=6)
    m.pop()


@picture
def CatchersMitt(m):
    lt = C(.45, .19, .06)
    m.ball((0, 0, 0), (18, 42, 40), lt, seg=20, rings=14)
    m.ball((8, 0, -2), (10, 26, 24), C(.28, .11, .035), seg=18, rings=12)
    for y, z, a in ((-15, 18, 22), (-5, 23, 7), (6, 22, -9), (15, 16, -26)):
        m.ball((0, y, z), (15, 12, 25), lt, (a, 0, 0), seg=14, rings=10)
    m.ball((3, -21, 0), (14, 13, 24), lt, (38, 0, 0), seg=14, rings=10)
    m.ball((13, 0, -1), 17, WH, seg=18, rings=12)
    for s in SIDES:
        m.pipe([(20, s * 7, 5), (21.4, s * 4, 0), (20, s * 7, -7)], .7, RD, seg=5)


@picture
def SpotterScope(m):
    m.push((0, 0, 26), (0, -8, 34))
    m.cyl((0, 0, 0), 7, 34, GR, "x", seg=18, bevel=1)
    m.cyl((20, 0, 0), 10, 12, GR, "x", seg=20, bevel=1.4)
    m.cyl((26, 0, 0), 8, 2, C(.95, .55, .15, glow=.5), "x", seg=18, bevel=0)
    m.cyl((-19, 0, 3), 4.6, 10, INK, (0, 70, 0), seg=14)
    m.ring((4, 0, 0), 8, 2, 4, GOLD, "x", seg=18)
    m.pop()
    for a in (0, 120, 240):
        x, y = math.cos(math.radians(a + 30)), math.sin(math.radians(a + 30))
        m.pipe([(0, 0, 20), (17 * x, 17 * y, -10)], 1.8, INK, seg=7)
    m.cyl((0, 0, 19), 4, 5, SIL, seg=12)


@picture
def GoodSilverware(m):
    sv = C(.72, .74, .80, .75)
    m.push((0, -13, 0), (10, 0, 0))
    m.box((0, 0, -10), (3, 4, 30), sv, bevel=1)
    m.box((0, 0, 8), (3, 13, 7), sv, bevel=1.4)
    for i in range(4):
        m.box((0, -5.2 + 3.5 * i, 17), (2.4, 2, 15), sv, bevel=.5)
    m.pop()
    m.push((3, 1, 0))
    m.box((0, 0, -13), (4, 5, 25), sv, bevel=1.2)
    m.poly((0, 0, 14), [(-3, -14), (4, -14), (4, 14), (0, 18), (-3, 8)], 2.4, sv, bevel=.6)
    m.pop()
    m.push((0, 15, 0), (-10, 0, 0))
    m.box((0, 0, -10), (3, 4, 30), sv, bevel=1)
    m.ball((0, 0, 14), (7, 14, 21), sv, seg=16, rings=10)
    m.pop()
    m.box((3.4, 0, -10), (6, 36, 6), RD, bevel=1)
    m.ball((8, 0, -10), 7, GOLD, seg=10, rings=7)


@picture
def BlastWaiver(m):
    m.box((-2, 0, 0), (3, 38, 50), BR, bevel=1.4)
    m.box((1, 0, 24), (5, 16, 7), SIL, bevel=1.2)
    paper(m, (1, 0, -2), 32, 42, CR, None, 4)
    m.star((4, 5, -7), 14, 2, FIRE, "x", points=11, inner=.6)
    m.star((5.6, 5, -7), 9, 2, SUN, "x", points=11, inner=.6)
    m.poly((3, 14, -21), [(-9, -5), (6, -5), (6, 9)], 2, INK, bevel=0)


@picture
def GymMembership(m):
    m.push((0, 0, 0), (18, 0, 0))
    m.cyl((0, 0, 0), 2.6, 60, SIL, "y", seg=12, bevel=0)
    for s in SIDES:
        m.cyl((0, s * 15, 0), 17, 6, INK, "y", seg=24, bevel=1.4)
        m.cyl((0, s * 21, 0), 13, 5, RD, "y", seg=22, bevel=1.2)
        m.cyl((0, s * 26, 0), 4, 5, GOLD, "y", seg=12)
    m.pop()
    m.push((17, 2, -13), (-6, 0, 0))
    m.box((0, 0, 0), (2, 30, 18), BL, bevel=1)
    m.box((1.4, -8, 1), (1, 9, 10), SKIN, bevel=0)
    for i in range(2):
        m.box((1.4, 6, 3 - 6 * i), (1, 13, 2.4), WH, bevel=0)
    m.pop()


@picture
def Metronome(m):
    m.poly((0, 0, 0), [(-19, -20), (19, -20), (8, 28), (-8, 28)], 20, WOOD, bevel=2)
    m.poly((10.4, 0, 0), [(-13, -10), (13, -10), (5.4, 24), (-5.4, 24)], 2, CR, bevel=.4)
    m.push((13, 0, -10), (-22, 0, 0))
    m.cyl((0, 0, 20), 1.2, 44, SIL, seg=7, bevel=0)
    m.box((0, 0, 27), (4, 9, 8), GOLD, bevel=1)
    m.pop()
    for s in SIDES:
        m.ball((12.4, s * 5, 4), 5, WH, seg=10, rings=7)
        m.ball((14.6, s * 4.4, 3.6), 2, INK, seg=7, rings=5)
        m.box((13.4, s * 5, 8.4), (3, 8, 2.4), RD, (s * 26, 0, 0), bevel=.4)
    m.box((11, 0, -15.4), (2, 22, 4), GOLD, bevel=.6)


@picture
def RammingSpeed(m):
    m.push((0, 0, 0), (0, 0, 24))
    m.box((-12, 0, 0), (26, 34, 18), RD, bevel=3)
    m.box((3, 0, -3), (8, 44, 11), SIL, bevel=2)
    for s in SIDES:
        m.cyl((4, s * 14, 6), 4.6, 5, SUN, "x", seg=14)
    m.ball((14, 0, 2), (18, 19, 19), C(.45, .47, .53, .7), seg=16, rings=12)
    for s in SIDES:
        m.horn([(12, s * 8, 7), (10, s * 19, 11), (17, s * 23, 3), (25, s * 19, -1)], 5, CR, seg=10)
        m.ball((22, s * 4, 4), 3.4, C(1, .1, .05, glow=1), seg=8, rings=6)
    m.pop()


@picture
def BigHearted(m):
    m.box((0, 0, -6), (22, 34, 24), GRY, bevel=2)
    heart(m, (6, 0, 10), 21, RD, 12)
    for i in range(3):
        m.box((13, 0, 14 - 7 * i), (3, 24 - 5 * i, 3), SIL, bevel=.6)
    for s in SIDES:
        for i in range(2):
            m.pipe([(-4 + 8 * i, s * 15, -2), (-4 + 8 * i, s * 26, 2), (-4 + 8 * i, s * 27, 14)], 3, COP, seg=9)
    m.gear((14, 0, -12), 8, 4, GOLD, "x", teeth=9)
    m.flame((0, 27, 14), 5, 14, FIRE, SUN, 2)
    m.flame((0, -27, 14), 5, 14, FIRE, SUN, 2)


@picture
def Tailwind(m):
    m.lathe((0, 0, 0), [(16, 0), (18, 4), (18, 24), (8, 36), (8, 44)], C(.30, .62, .66), seg=22)
    for i, (z, r) in enumerate(((10, 15), (17, 17), (24, 13))):
        m.ring((2, 0, z), 18.6 + i * .1, 1.6, 2.6, WH, (8 * (i - 1), 6, 0), seg=24)
    m.push((0, 0, 46), (0, 0, 0))
    m.pipe([(0, 0, 0), (0, 4, 8), (0, 16, 11), (0, 25, 7), (0, 24, 0), (0, 17, 1)], 2.4, WH, seg=9)
    m.pipe([(0, 0, 0), (0, -5, 11), (0, -17, 16), (0, -25, 11), (0, -21, 5)], 2.4, C(.65, .90, .95), seg=9)
    m.pop()
    m.cyl((8, -20, 4), 6, 8, BR, (60, 0, 20), seg=12)


@picture
def BalletShoes(m):
    st = C(.60, .62, .70, .8)
    for s in SIDES:
        m.push((s * 5, s * 12, 0 if s > 0 else 5), (s * -7, 0, 0))
        m.lathe((0, 0, -20), [(4.6, 0), (5.4, 5), (8, 16), (9, 27), (7.4, 33)], st, seg=18)
        m.cyl((0, 0, -19), 5.4, 5, GOLD, seg=16, bevel=.8)
        m.ball((3, 0, 13), (12, 13, 5), INK, seg=14, rings=7)
        for k in SIDES:
            m.pipe([(7, k * 5, 8), (6, -k * 4, 18), (6, k * 4, 27), (5, -k * 3, 35)], 1.5, PK, seg=7)
            m.ball((6, k * 6, 38), (4, 12, 8), PK, (k * 24, 0, 0), seg=12, rings=8)
            m.pipe([(6, k * 1, 37), (7, k * 5, 30)], 1.2, PK, seg=6)
        m.ball((7, 0, 37), 5, C(.95, .40, .50), seg=9, rings=7)
        m.pop()


@picture
def RabbitsFoot(m):
    m.ball((0, 0, -8), (19, 21, 34), C(.62, .62, .68, .5), seg=18, rings=12)
    for y in (-6, 0, 6):
        m.ball((6, y, -22), (12, 7, 9), C(.72, .72, .78, .5), seg=12, rings=8)
        m.cone((12, y, -25), 1.4, 5, INK, (150, 0, 0), seg=6)
    m.cyl((0, 0, 10), 8, 9, GOLD, seg=18, bevel=1)
    m.gear((10, 0, -5), 6, 3, COP, "x", teeth=8)
    for i in range(4):
        m.ring((0, 2 * i, 18 + 6 * i), 4.4, 1.5, 2.2, GOLD, "x" if i % 2 else (0, 90, 60), seg=12)
    m.ring((0, 10, 44), 10, 2, 2.6, SIL, "x", seg=20)


@picture
def OverflowValve(m):
    m.cyl((0, 0, -6), 9, 50, GRY, "y", seg=18, bevel=0)
    for s in SIDES:
        m.cyl((0, s * 24, -6), 13, 5, C(.30, .32, .36, .6), "y", seg=18, bevel=1)
    m.cyl((0, 0, 4), 10, 12, COP, seg=18, bevel=1)
    m.cyl((0, 0, 13), 2.6, 12, SIL, seg=10)
    m.ring((0, 0, 20), 16, 3, 4, C(.10, .55, .25), (0, 22, 0), seg=22)
    for a in (0, 60, 120):
        m.box((0, 0, 20), (28, 2.6, 2.4), C(.10, .55, .25), Euler((0, math.radians(22), 0)).to_matrix().to_4x4() @ Euler((0, 0, math.radians(a))).to_matrix().to_4x4(), bevel=0)
    for y, z, d in ((-14, 10, 9), (-18, 17, 6), (15, 11, 8), (19, 19, 6), (13, 23, 4)):
        m.ball((6, y, z), (d, d, d * 1.3), C(.15, 1, .45, glow=.6), seg=10, rings=8)
    m.ball((9, 0, -17), (7, 7, 11), C(.15, 1, .45, glow=.6), seg=10, rings=8)


@picture
def LongStory(m):
    cols = (BL, RD, GR, PU, OR)
    for i, (w, c, a) in enumerate(((42, cols[0], 0), (38, cols[1], 8), (43, cols[2], -6), (36, cols[3], 10), (40, cols[4], -3))):
        z = 4 + 8.6 * i
        m.push((0, 0, z), (0, 0, a))
        m.box((0, 0, 0), (27, w - 2, 5.6), CR, bevel=.4)
        for t in SIDES:
            m.box((1, 0, t * 3.4), (30, w, 1.6), c, bevel=.4)
        m.box((14.6, 0, 0), (2, w, 8), c, bevel=.8)
        m.box((16, 0, 0), (1, w * .45, 2.6), GOLD, bevel=0)
        m.pop()
    m.box((10, 9, 45), (18, 3, 1.4), RD, bevel=0)


@picture
def PayrollBonus(m):
    m.lathe((0, 0, 0), [(16, 0), (21, 8), (20, 20), (8, 31), (7, 35), (12, 41)], TAN, seg=22)
    m.ring((0, 0, 32.4), 9, 2.4, 3.6, RD, seg=18)
    m.push((20, 0, 14))
    m.cyl((0, 0, 0), 9, 2, GOLD, "x", seg=20)
    m.pipe([(2, 4, 4.4), (2, 0, 6), (2, -4, 3.6), (2, 0, 0), (2, 4, -3.6), (2, 0, -6), (2, -4, -4.4)], 1, INK, seg=6)
    m.box((2, 0, 0), (1.4, 1.6, 16), INK, bevel=0)
    m.pop()
    for i in range(3):
        m.cyl((12, 24, 2 + 4 * i), 7, 3.4, GOLD, seg=18, bevel=.6)
    m.cyl((16, -21, 2), 7, 3.4, GOLD, seg=18, bevel=.6)
    m.star((8, 19, 36), 8, 1.6, C(1, 1, .8, glow=1), "x", points=4, inner=.22)


# --- lucky things, each with a clover on it
@picture
def LuckyRegen(m):
    m.push((0, 0, 0), (38, 0, 0))
    m.box((0, 0, 0), (4, 21, 62), C(.80, .52, .36), bevel=1.8)
    for s in SIDES:
        m.cyl((0, 0, s * 29), 10.5, 4, C(.80, .52, .36), "x", seg=20, bevel=1)
        for i in range(6):
            m.cyl((2.6, -5 + 5 * (i % 3), s * (20 + 6 * (i // 3))), 1.2, 1, BR, "x", seg=8, bevel=0)
    m.box((1.4, 0, 0), (4, 20, 22), CR, bevel=1)
    m.pop()
    clover(m, (5, 0, 1), 8)


@picture
def LuckyAttackSpeed(m):
    m.push((0, 0, 0), (0, 0, 0))
    m.box((0, 0, 14), (12, 48, 13), GRY, bevel=2)
    m.ring((0, 2, 0), 13, 3, 6, GRY, "x", seg=20)
    m.pipe([(0, 3, 9), (0, 5, 2), (0, 0, -7)], 3, GOLD, seg=10)
    m.box((0, -20, -5), (10, 13, 30), WOOD, (-16, 0, 0), bevel=2.4)
    m.pop()
    clover(m, (8, -12, 14), 8)


@picture
def LuckyDodge(m):
    y1 = C(.95, .75, .08)
    m.cyl((0, 0, 24), 3, 10, BR, seg=8)
    for i in range(4):
        a = 90 * i + 40
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        m.horn([(0, 0, 22), (10 * c, 10 * s, 17), (20 * c, 20 * s, 5), (30 * c, 30 * s, 2)], 8.6, y1, seg=8)
        m.ball((31 * c, 31 * s, 2), 3.4, BR, seg=7, rings=5)
    m.ball((0, 0, 19), (17, 17, 15), y1, seg=14, rings=9)
    clover(m, (11, 1, 18), 6)


@picture
def LuckySpeed(m):
    m.pipe([(0, 0, 0), (0, -10, 10), (0, -23, 12), (0, -25, 2), (0, -14, -3), (0, 0, 0)], 2.6, RD, seg=9)
    m.pipe([(0, 0, 0), (0, 10, 10), (0, 23, 12), (0, 25, 2), (0, 14, -3), (0, 0, 0)], 2.6, RD, seg=9)
    m.pipe([(1, 0, 0), (2, -7, -14), (2, -13, -26)], 2.6, RD, seg=9)
    m.pipe([(1, 0, 0), (2, 8, -13), (2, 16, -24)], 2.6, RD, seg=9)
    m.cyl((2, -15, -30), 2.8, 9, WH, (-26, 0, 0), seg=9, bevel=0)
    m.cyl((2, 18.6, -28), 2.8, 9, WH, (32, 0, 0), seg=9, bevel=0)
    m.ball((2, 0, 0), (10, 11, 11), RD, seg=12, rings=8)
    clover(m, (9, 0, 0), 7)


@picture
def LuckyLuck(m):
    m.poly((0, 0, 0), [(-15, -24), (-22, -20)] + arc(0, 4, 24, 200, -20, 18) + [(22, -20), (15, -24), (12, -14)] + arc(0, 4, 13, -20, 200, 16) + [(-12, -14)], 8, GOLD, bevel=1.4)
    for a in (-8, 30, 65, 115, 150, 188):
        m.cyl((5, 18.4 * math.cos(math.radians(a)), 4 + 18.4 * math.sin(math.radians(a))), 1.8, 2, INK, "x", seg=8, bevel=0)
    clover(m, (3, 0, 0), 9)


@picture
def LuckyLifeSteal(m):
    m.ball((0, -9, 2), (13, 30, 14), RD, (-18, 0, 0), seg=16, rings=10)
    m.ball((0, 9, 8), 15, C(.18, .16, .20), seg=14, rings=10)
    m.ball((0, 20, 8), 11, C(.18, .16, .20), seg=14, rings=10)
    m.cyl((0, 30, 0), .9, 20, SIL, (52, 0, 0), seg=7, bevel=0)
    for s in SIDES:
        m.ball((s * 4 + 1, 22, 11), 5, SUN, seg=10, rings=7)
        m.ball((s * 9, 0, 25), (6, 14, 28), C(.60, .80, .88), (22, s * 16, 0), seg=12, rings=8)
        for y in (2, 8, 14):
            m.pipe([(0, y, 4), (s * 12, y + (y - 8) * 1.4, 10), (s * 15, y + (y - 8) * 2, -14)], .9, INK, seg=5)
    clover(m, (8, -10, 2), 6)


@picture
def LuckyCritChance(m):
    m.push((0, 0, 0), (-48, 0, 0))
    m.cyl((0, 0, 0), 3.6, 24, GOLD, seg=14, bevel=.6)
    m.cone((0, 0, 24), 1.8, 24, SIL, seg=8)
    m.cyl((0, 0, -18), 1.8, 14, INK, seg=8, bevel=0)
    for a in (0, 90):
        m.poly((0, 0, -28), [(0, 8), (11, 0), (11, -14), (0, -8), (-11, -14), (-11, 0)], 1.6, RD if a else GR, (0, 0, a + 20), bevel=.3)
    m.pop()
    clover(m, (6, 0, 0), 7)


@picture
def LuckyHarvest(m):
    m.lathe((0, 0, 0), [(1, 0), (7, 6), (13, 16), (14, 25)], C(.55, .28, .08), seg=20)
    m.dome((0, 0, 24), (34, 34, 14), BR)
    for i in range(3):
        m.ring((0, 0, 26 + 3.4 * i), 17.4 - 3 * i, 2.4, 3, C(.32, .16, .06), seg=20)
    m.pipe([(0, 0, 37), (0, 3, 44)], 2, BR, seg=8)
    clover(m, (14, 0, 15), 7)


@picture
def LuckySalvage(m):
    m.cyl((0, 0, 0), 25, 6, COP, "x", seg=30, bevel=1.4)
    m.ring((3, 0, 0), 23, 2.4, 3, C(.80, .36, .15, .7), "x", seg=30)
    clover(m, (5, 0, 1), 13)
    m.star((8, 17, 17), 9, 1.6, C(1, 1, .9, glow=1), "x", points=4, inner=.22)


@picture
def LuckyExplosive(m):
    m.box((0, 0, 0), (13, 40, 26), C(.10, .30, .16), bevel=1)
    m.box((0, 0, 3), (14, 40.6, 2), GOLD, bevel=0)
    m.box((0, 0, -13), (13.6, 41, 5), INK, bevel=.4)
    m.box((0, 0, 14), (11, 37, 7), CR, bevel=.6)
    for i in range(5):
        m.cyl((0, -13 + 6.5 * i, 21), 1.2, 14, TAN, seg=6, bevel=0)
        m.ball((0, -13 + 6.5 * i, 29), (5, 5, 7), RD if i != 3 else SUN, seg=10, rings=7)
    m.flame((0, 6.5, 29), 5, 16, FIRE, SUN, 2)
    clover(m, (8, 0, -3), 8)


@picture
def LuckyPierce(m):
    m.push((0, 0, 0), (-36, 0, 0))
    m.cone((0, 0, 6), 2.4, 64, SIL, seg=12)
    m.ring((0, 0, -28), 5, 1.7, 3, SIL, "x", seg=14)
    m.pop()
    m.pipe([(0, -17, -24), (0, -24, -8), (0, -12, 2), (0, -20, 14), (0, -8, 22)], 1.3, RD, seg=7)
    m.cyl((0, 12, -16), 8, 16, WH, seg=16, bevel=0)
    for s in SIDES:
        m.cyl((0, 12, -16 + s * 9), 10, 3, WOOD, seg=16)
    m.cyl((0, 12, -16), 9, 14, RD, seg=16, bevel=.6)
    clover(m, (10, 12, -15), 5.4)


@picture
@picture
def LuckyEnemyDamage(m):
    m.lathe((0, 0, 0), [(20, 0), (22, 4), (18, 4)], GOLD, seg=22)
    m.ring((0, 24, 6), 6, 1.8, 3, GOLD, "x", seg=14)
    m.cyl((0, 0, 20), 9.4, 32, CR, seg=18, bevel=1)
    m.ball((7, 5, 30), (5, 5, 15), CR, seg=9, rings=8)
    m.ball((7, -6, 33), (5, 5, 10), CR, seg=9, rings=8)
    m.cyl((0, 0, 38), .8, 5, INK, seg=6, bevel=0)
    m.flame((0, 0, 38), 6, 22, FIRE, SUN, 3)
    clover(m, (11, 0, 16), 7)


# --- what used to be plain upgrades
@picture
def UpPlating(m):  # three plates bolted on top of each other
    for i in range(3):
        m.push((-7 + 7 * i, 5 - 5 * i, 5 - 5 * i), (6 - 6 * i, 0, 0))
        m.box((0, 0, 0), (6, 42, 42), (RUST, GRY, SIL)[i], bevel=2)
        m.bolts([(4, y * 16, z * 16) for y in SIDES for z in SIDES], 2.6, GOLD if i == 2 else INK, "x")
        m.pop()
    m.box((11, -5, -5), (2, 22, 5), YL, (45, 0, 0), bevel=.4)


@picture
def UpDamage(m):  # fat rivets
    for y, z, a, s in ((-15, -4, 14, 1), (14, -6, -12, 1), (0, 12, 2, 1.15)):
        m.push((z * .3, y, z), (a, 0, 0), s)
        m.cyl((0, 0, -8), 6, 26, SIL, seg=16, bevel=1)
        m.dome((0, 0, 5), (26, 26, 18), COP)
        m.cyl((0, 0, 4), 13, 3, COP, seg=20, bevel=.8)
        m.pop()


@picture
def UpTrigger(m):  # a trigger with a drop of oil
    m.box((0, 2, 20), (12, 46, 12), GRY, bevel=2)
    m.ring((0, 2, 2), 17, 3.4, 7, GRY, "x", seg=24)
    m.pipe([(0, 6, 15), (0, 9, 6), (0, 4, -7)], 3.4, SIL, seg=10)
    m.ball((6, -13, 5), (8, 9, 13), C(.90, .60, .05, .2), seg=12, rings=9)
    m.cone((6, -13, 15), 3, 9, C(.90, .60, .05, .2), seg=10)


@picture
def UpServos(m):  # a servo with its horn
    m.box((0, -2, -8), (22, 40, 28), BL, bevel=2)
    m.box((0, -2, -2), (24, 54, 4), BL, bevel=1)
    m.cyl((0, 9, 9), 8, 8, GOLD, seg=18)
    m.box((0, 9, 15), (9, 44, 4), WH, (0, 0, 24), bevel=1.6)
    m.cyl((0, 9, 18), 4, 3, SIL, seg=6)
    for i, c in enumerate((RD, OR, BR)):
        m.pipe([(6, -20, -16 + 4 * i), (8, -31, -18 + 4 * i), (8, -34, -27 + 3 * i)], 1.5, c, seg=6)


@picture
def UpArmor(m):  # a welded patch
    m.poly((0, 0, 0), [(-22, 20), (20, 24), (24, -16), (4, -24), (-24, -18)], 6, RUST, bevel=1.4)
    m.box((5, 0, 1), (5, 28, 26), SIL, (12, 0, 0), bevel=1.2)
    for i in range(7):
        for s in SIDES:
            t = -12 + 4 * i
            m.ball((7, t * .98 - s * 13 * .2, s * 13 + t * .2 + 1), 4.2, OR, seg=8, rings=6)
            m.ball((7, s * 14 - t * .2, t * .9 + s * 3 + 1), 4.2, OR, seg=8, rings=6)
    zap(m, (11, 2, 2), 10, SUN, 2)


@picture
def UpRepair(m):  # a checklist with a plaster
    m.box((0, 0, 0), (4, 38, 50), BR, bevel=2)
    paper(m, (4, 0, -2), 32, 42, CR, None, 0)
    m.box((5, 0, 24), (6, 16, 6), SIL, bevel=1)
    for i, z in enumerate((11, 0, -11)):
        m.box((6, 5, z), (1, 16, 3), INK, bevel=0)
        m.pipe([(7, -12, z), (7, -9, z - 3), (7, -4, z + 5)], 1.3, GR, seg=6)
    m.box((8, 12, -19), (3, 9, 26), C(.80, .52, .36), (55, 0, 0), bevel=1.4)
    m.box((9.5, 12, -19), (2, 8, 8), CR, (55, 0, 0), bevel=.6)


@picture
def UpOptics(m):  # a lens and a cloth
    m.poly((-6, 7, -10), [(-22, -12), (-8, -18), (6, -12), (20, -17), (22, 6), (8, 12), (-10, 8), (-22, 12)], 4, C(.20, .48, .72), (10, 0, 0), bevel=1.2)
    m.ring((2, -3, 5), 21, 4, 8, INK, "x", seg=30)
    m.cyl((2, -3, 5), 18, 5, GLASS, "x", seg=30, bevel=1.5)
    m.pipe([(6, -14, 9), (6, -10, 15), (6, -4, 18)], 1.6, C(1, 1, 1, glow=1), seg=6)
    m.star((8, 12, 20), 9, 1.6, C(1, 1, .9, glow=1), "x", points=4, inner=.2)


@picture
def UpRange(m):  # a very long barrel with a ruler
    m.push((0, 0, 4), (38, 0, 0))
    m.cyl((0, 0, 4), 5, 68, GRY, seg=18, bevel=1)
    m.cyl((0, 0, 36), 7.4, 11, INK, seg=18, bevel=1.4)
    m.cyl((0, 0, -25), 9, 14, WOOD, seg=18, bevel=1.4)
    m.pop()
    m.push((7, 9, -8), (38, 0, 0))
    m.box((0, 0, 0), (2.4, 9, 54), YL, bevel=.5)
    for i in range(9):
        m.box((1.6, -2.4 + (i % 2), -23 + 5.8 * i), (.8, 4 - 2 * (i % 2), 1), INK, bevel=0)
    m.pop()


@picture
def UpDodge(m):  # a bearing that lost its balls
    m.ring((0, -4, 6), 22, 4, 9, SIL, "x", seg=30)
    m.ring((0, -4, 6), 10, 3.4, 9, SIL, "x", seg=24)
    for a in (20, 80, 150, 215):
        m.ball((2, -4 + 15.6 * math.cos(math.radians(a)), 6 + 15.6 * math.sin(math.radians(a))), 8.4, GOLD, seg=14, rings=10)
    for y, z, d in ((15, -19, 9), (24, -11, 9), (4, -26, 9)):
        m.ball((6, y, z), d, GOLD, seg=14, rings=10)


@picture
def UpLeech(m):  # a hose that drinks
    red = C(.55, .03, .03)
    m.pipe([(0, -26, 22), (0, -12, 25), (0, 2, 18), (0, 2, 4), (0, -12, -2), (0, -18, -12), (0, -8, -20), (0, 8, -18)], 5, INK, seg=12)
    for p, r in (((0, -5, 23), 20), ((0, -5, 0), -25), ((0, -17, -15), 60)):
        m.ring(p, 5.4, 1.6, 4, SIL, (0, 90, r), seg=12)
    m.cyl((0, -28, 22), 6.5, 8, GOLD, "y", seg=14)
    m.cyl((0, 14, -17), 6.5, 10, GOLD, "y", seg=14)
    m.ball((2, 25, -17), (12, 13, 12), red, seg=14, rings=10)
    m.ball((3, 20, 6), (10, 11, 15), red, seg=14, rings=10)
    m.cone((3, 20, 17), 3.6, 11, red, seg=10)


@picture
def UpLuck(m):  # a washer with a clover cut into it
    m.ring((0, 0, 0), 19, 9, 7, GOLD, "x", seg=32)
    for i in range(8):
        a = math.radians(45 * i)
        m.ball((4, 19 * math.cos(a), 19 * math.sin(a)), 2.6, COP, seg=8, rings=6)
    clover(m, (2, 0, 1), 10)


@picture
def UpSalvage(m):  # a stamped permit with a bolt
    paper(m, (0, -2, 2), 40, 50, CR, (6, 0, 0), 4)
    seal(m, (5, 10, -13), 10, RD)
    m.cyl((7, -14, -15), 9, 7, SIL, "x", seg=6, bevel=1)
    m.cyl((11, -14, -15), 4.6, 5, INK, "x", seg=14, bevel=0)


@picture
def UpHarvest(m):  # a rake with bolts in its teeth
    m.push((0, 0, 0), (28, 0, 0))
    m.cyl((0, 0, 14), 2.4, 52, WOOD, seg=10)
    m.box((0, 0, -13), (5, 42, 5), RD, bevel=1)
    for i in range(7):
        m.pipe([(0, -18 + 6 * i, -14), (3, -18 + 6 * i, -24), (8, -18 + 6 * i, -27)], 1.3, SIL, seg=6)
    m.pop()
    for y, z in ((2, -25), (16, -19), (23, -28)):
        m.cyl((10, y, z), 5, 4, GOLD, (20, 70, 0), seg=6, bevel=.6)


@picture
def UpExplosive(m):  # a small keg with a spoon of powder
    m.lathe((0, 0, -22), [(13, 0), (17, 10), (18, 20), (17, 30), (13, 40)], WOOD, seg=24)
    for z in (-15, 11):
        m.ring((0, 0, z), 16.6, 2, 3, INK, seg=24)
    m.star((17, 0, -2), 11, 2.5, OR, "x", points=8, inner=.5)
    m.ball((0, 0, 19), (22, 22, 9), INK, seg=14, rings=8)
    m.pipe([(4, 8, 20), (4, 15, 27), (4, 22, 30)], 1.6, CR, seg=6)
    m.star((4, 24, 31), 8, 3, SUN, "x", points=8, inner=.45)


# --- melee, ranged, fire and engineering
@picture
def WorkGloves(m):
    for s in SIDES:
        g = YL if s > 0 else OR
        m.push((s * 5, s * 12, -s * 2), (s * -12, 0, 0))
        m.box((0, 0, 0), (10, 21, 20), g, bevel=4)
        for i in range(4):
            m.cyl((0, -7.6 + 5.1 * i, 15 - abs(i - 1.5) * 1.5), 2.9, 17, g, seg=10, bevel=1.4)
        m.cyl((0, -s * 13, 1), 3, 15, g, (s * 38, 0, 0), seg=10, bevel=1.4)
        m.box((0, 0, -14), (12, 22, 9), BL, bevel=1.6)
        m.box((5, 0, 1), (2, 13, 12), BR, bevel=.6)
        m.pop()


@picture
def HotSauce(m):
    m.lathe((0, 0, -28), [(11, 0), (12, 3), (12, 28), (5, 38), (5, 48)], C(.80, .07, .02), seg=24)
    m.cyl((0, 0, 24), 6, 10, GR, seg=16, bevel=1)
    m.cyl((0, 0, -12), 12.5, 20, CR, seg=24, bevel=.4)
    m.flame((13, 0, -19), 4.4, 15, FIRE, SUN, 3)


@picture
def DuctTape(m):
    m.ring((0, -3, 4), 15, 10, 16, GRY, "x", seg=32)
    m.ring((0, -3, 4), 9.4, 2, 17, TAN, "x", seg=28)
    for r in (14, 17):
        m.ring((8.2, -3, 4), r, .6, .8, SIL, "x", seg=30)
    m.box((0, 17, -17), (16, 30, 1.6), GRY, (-14, 0, 0), bevel=.3)
    for i in range(4):
        m.box((-6 + 4 * i, 33, -21), (3, 4, 1.6), GRY, (-14, 0, 45), bevel=0)


@picture
def BrassKnuckles(m):
    for i in range(4):
        y = -18 + 12 * i
        z = 7 - abs(i - 1.5) * 2.4
        m.ring((0, y, z), 7, 3.4, 9, GOLD, "x", seg=20)
        m.cone((0, y, z + 12), 4, 8, GOLD, seg=10)
    m.pipe([(0, -21, -3), (0, -15, -15), (0, 0, -19), (0, 15, -15), (0, 21, -3)], 4.6, GOLD, seg=12)
    m.star((7, 12, 15), 8, 1.4, C(1, 1, .9, glow=1), "x", points=4, inner=.2)


@picture
def Sandbag(m):
    for y, z, a in ((-13, -14, 4), (14, -14, -4), (0, 4, 2)):
        m.push((z * .2, y, z), (a, 0, 0))
        m.ball((0, 0, 0), (26, 33, 19), TAN, seg=18, rings=12)
        m.box((0, 16, 0), (10, 5, 10), TAN, bevel=1.6)
        m.ring((0, 14, 0), 5, 1.4, 2, BR, "y", seg=12)
        m.pop()
    for i in range(4):
        m.ball((12 + i, 21 + 2 * i, -25), (5, 6, 3), SUN if i == 1 else YL, seg=8, rings=5)


@picture
def CampfireStories(m):
    for i in range(3):
        m.cyl((0, 0, -19), 4.6, 46, WOOD, (78, 0, 60 * i + 20), seg=12, bevel=1)
    m.flame((0, 0, -16), 13, 40, FIRE, SUN, 5)
    m.pipe([(12, 30, -12), (10, 16, 4), (9, 9, 12)], 1.1, BR, seg=6)
    m.cyl((9, 8, 13), 5, 9, WH, (50, 0, 0), seg=14, bevel=1.6)


@picture
def Blueprints(m):
    m.box((0, 0, 0), (3, 46, 36), BL, (6, 0, 0), bevel=.6)
    m.cyl((3, -3, 20), 4, 48, BL, (96, 0, 0), seg=14, bevel=.6)
    m.push((3, 0, -2), (6, 0, 0))
    m.ring((0, -9, 1), 8, .9, 1, WH, "x", seg=24)
    m.ring((0, -9, 1), 3, .9, 1, WH, "x", seg=16)
    for z in (9, 1, -7):
        m.box((0, 12, z), (1, 15, 1.2), WH, bevel=0)
    m.box((0, 5, 1), (1, 1.2, 17), WH, bevel=0)
    m.box((0, 19, 1), (1, 1.2, 17), WH, bevel=0)
    m.box((1, 2, -9), (1.6, 24, 11), INK, (25, 0, 0), bevel=4)
    m.pop()


@picture
def TeflonCoating(m):  # a pan with an egg that will not stay
    m.cyl((0, -6, -4), 21, 6, INK, "x", seg=30, bevel=2)
    m.cyl((3, -6, -4), 18, 3, GRY, "x", seg=30, bevel=1)
    m.box((0, 24, 12), (6, 30, 7), BR, (30, 0, 0), bevel=2.4)
    m.ball((7, -9, 1), (4, 24, 20), WH, seg=18, rings=8)
    m.ball((9, -8, 2), (6, 10, 10), SUN, seg=14, rings=10)
    for i in range(3):
        m.pipe([(9, -24 + 7 * i, 24 - 2 * i), (9, -22 + 7 * i, 17 - 2 * i)], 1, C(.6, .9, 1, glow=1), seg=5)


@picture
def OddCouple(m):  # a hammer and a gun, arm in arm
    m.push((3, 0, 0), (38, 0, 0))
    m.cyl((0, 0, -4), 2.8, 50, WOOD, seg=10)
    m.box((0, 0, 20), (13, 30, 13), SIL, bevel=2)
    m.pop()
    m.push((-3, 0, 0), (-38, 0, 0))
    m.box((0, 0, 9), (10, 11, 38), BL, bevel=2)
    m.cyl((0, 0, 31), 3, 10, INK, seg=12)
    m.box((0, 9, -12), (8, 20, 10), WOOD, (-14, 0, 0), bevel=2)
    m.pop()
    heart(m, (12, 0, 0), 9, RD, 4)


@picture
def UnionContract(m):
    paper(m, (0, 0, 2), 42, 52, CR, (-5, 0, 0), 3)
    m.cyl((4, 0, -12), 9, 3, GOLD, "x", seg=24, bevel=.6)
    m.gear((6, 0, -12), 8, 2.4, BL, "x", teeth=9)
    m.push((7, 15, -14), (-40, 0, 0))
    m.cyl((0, 0, 8), 2, 26, NAVY, seg=10)
    m.cone((0, 0, -8), 2, 7, GOLD, (180, 0, 0), seg=8)
    m.pop()


@picture
def Anvil(m):
    m.box((0, 0, 13), (17, 38, 12), GRY, bevel=2)
    m.cone((0, 29, 13), 7, 24, GRY, (-90, 0, 0), seg=14)
    m.box((0, 0, 1), (11, 18, 16), GRY, bevel=2, taper=(.8, .8))
    m.box((0, 0, -12), (20, 32, 10), GRY, bevel=2)
    m.pipe([(0, -14, 18), (0, -11, 31), (0, 8, 31), (0, 11, 18)], 2.6, RD, seg=10)


@picture
def CameraTripod(m):
    for a in (90, 210, 330):
        m.pipe([(0, 0, 2), (20 * math.cos(math.radians(a)) + 4, 20 * math.sin(math.radians(a)), -31)], 2.3, GRY, seg=9)
    m.cyl((0, 0, 3), 6, 6, INK, seg=16)
    m.box((0, 0, 16), (16, 34, 21), INK, bevel=2.4)
    m.box((0, -6, 28), (10, 12, 5), GRY, bevel=1.2)
    m.cyl((11, 2, 16), 9, 10, GRY, "x", seg=22, bevel=1)
    m.cyl((16, 2, 16), 6.6, 3, GLASS, "x", seg=20, bevel=1)
    m.ball((9, -12, 23), 4, RD, seg=10, rings=7)


@picture
def EngineeringDegree(m):  # a rolled degree and a cap
    m.cyl((0, 0, -15), 7, 44, CR, (90, 0, 0), seg=18, bevel=.6)
    m.ring((0, 2, -15), 7.2, 2, 6, RD, "y", seg=18)
    seal(m, (8, 2, -15), 7, GOLD)
    m.cyl((0, 0, 4), 12, 10, NAVY, seg=18)
    m.box((0, 0, 12), (36, 36, 3), NAVY, (0, 0, 45), bevel=.8)
    m.pipe([(0, 0, 14), (14, 12, 14), (17, 15, 1)], 1.1, GOLD, seg=6)
    m.ball((17, 15, -2), 6, GOLD, seg=10, rings=7)


@picture
def LaserLevel(m):
    m.box((0, -6, 0), (15, 40, 17), YL, bevel=2)
    m.box((8, -10, 2), (2, 18, 8), INK, bevel=.6)
    m.cyl((9, -10, 2), 3, 16, LIME, "y", seg=12)
    m.ball((11.6, -9, 3), 3, WH, seg=8, rings=6)
    m.cyl((0, 15, 0), 5, 4, INK, "y", seg=14)
    m.cyl((0, 27, 0), 1.4, 22, C(1, .05, .03, glow=1), "y", seg=8, bevel=0)
    m.star((1, 37, 0), 8, 2, C(1, .25, .15, glow=1), "x", points=8, inner=.4)


@picture
def BackyardRocketry(m):  # a homemade rocket on a stick
    m.push((0, 0, 2), (-20, 0, 0))
    m.cyl((0, 0, 2), 8, 34, WH, seg=20, bevel=.6)
    m.ring((0, 0, 9), 8, 1.2, 5, BL, seg=20)
    m.cone((0, 0, 27), 9, 18, RD, seg=20)
    for a in (0, 90, 180, 270):
        m.push((0, 0, -12), (0, 0, a))
        m.poly((0, 0, 0), [(7, 9), (18, -7), (18, -13), (7, -5)], 2.4, RD, bevel=.5)
        m.pop()
    m.flame((0, 0, -16), 5.6, -18, FIRE, SUN, 3)
    m.pop()


@picture
def PinballLicense(m):  # a flipper and a ball that has been everywhere
    m.push((0, 0, 0))
    m.box((-4, 0, 0), (4, 50, 54), PU, bevel=3)
    for y, z, c in ((-13, 14, RD), (13, 16, YL)):
        m.cyl((0, y, z), 8, 5, c, "x", seg=20, bevel=1)
        m.cyl((3, y, z), 5, 4, WH, "x", seg=18, bevel=.6)
    for s in SIDES:
        m.box((1, s * 10, -18), (5, 18, 6), OR, (s * 26, 0, 0), bevel=2.6)
    m.pipe([(3, -6, -14), (3, -18, 0), (3, -3, 10), (3, 18, 1), (3, 2, -5)], .8, ICE, seg=6)
    m.ball((6, 2, -5), 10, SIL, seg=18, rings=12)
    m.pop()


@picture
def LetterOpener(m):  # a sword in an envelope
    m.push((-3, 0, 4), (24, 0, 0))
    m.poly((0, 0, 11), [(-4, -28), (4, -28), (4, 20), (0, 28), (-4, 20)], 3, SIL, bevel=1)
    m.box((0, 0, -19), (6, 24, 5), GOLD, bevel=1.4)
    m.cyl((0, 0, -27), 3, 12, BR, seg=12)
    m.ball((0, 0, -34), 8, RD, seg=12, rings=8)
    m.pop()
    m.box((5, -2, -4), (4, 44, 27), CR, bevel=.8)
    for s in SIDES:
        m.pipe([(8, -2 + s * 21, 8), (8, -2, -5)], .7, TAN, seg=5)
    seal(m, (8, -2, -4), 6, RD)


@picture
def TankBarrel(m):
    m.push((0, 0, 0), (52, 0, 0))
    m.cyl((0, 0, 4), 8, 54, GR, seg=22, bevel=1)
    m.cyl((0, 0, 32), 12, 15, GR, seg=22, bevel=2)
    m.cyl((0, 0, 41), 6, 4, INK, seg=18, bevel=0)
    for s in SIDES:
        m.box((9, 0, 32), (8, 6, 6), INK, bevel=.5)
    m.cyl((0, 0, -23), 13, 11, GRY, seg=22, bevel=1.4)
    m.ring((0, 0, 8), 8, 1.6, 4, YL, seg=22)
    m.pop()


@picture
def PocketSun(m):  # a sun peeking out of a jeans pocket
    for i in range(7):
        a = math.radians(-20 + 36.6 * i)
        m.cone((0, 23 * math.cos(a), 8 + 23 * math.sin(a)), 4.4, 12, OR, (math.degrees(a) - 90, 0, 0), seg=8)
    m.ball((0, 0, 8), 34, SUN, seg=24, rings=16)
    m.poly((9, 0, -13), [(-20, 15), (20, 15), (20, -8), (0, -18), (-20, -8)], 12, BL, bevel=2)
    m.pipe([(16, -17, 11), (16, -17, -5), (16, 0, -14), (16, 17, -5), (16, 17, 11)], .8, OR, seg=5)
    for s in SIDES:
        m.cyl((16, s * 17, -1), 1.8, 2, GOLD, "x", seg=10, bevel=0)


@picture
def LuckyMelee(m):  # a boxing glove
    m.ball((0, 0, 8), (26, 34, 32), RD, seg=20, rings=14)
    m.ball((6, -15, 3), (16, 13, 22), RD, seg=14, rings=10)
    m.cyl((0, 2, -13), 11, 18, RD, seg=18, bevel=1.4)
    m.cyl((0, 2, -20), 12, 7, WH, seg=18, bevel=1.4)
    clover(m, (14, 3, 9), 8)


@picture
def LuckyRanged(m):  # a big bullet
    m.push((0, 0, 0), (-18, 0, 0))
    m.cyl((0, 0, -11), 11, 30, GOLD, seg=22, bevel=1)
    m.cyl((0, 0, -26), 12.4, 4, GOLD, seg=22, bevel=1)
    m.lathe((0, 0, 4), [(10, 0), (10, 9), (7, 20), (1, 27)], COP, seg=22)
    m.pop()
    clover(m, (13, 2, -8), 8)


@picture
def LuckyFire(m):  # a chili
    m.horn([(0, -14, 20), (0, -6, 12), (0, 2, 0), (0, 4, -14), (0, -4, -28)], 11, C(.82, .05, .02), seg=14)
    m.ball((0, -14, 21), (19, 19, 11), GR, seg=14, rings=8)
    m.pipe([(0, -14, 24), (0, -17, 31), (0, -24, 34)], 2.2, GR, seg=8)
    clover(m, (11, 3, 1), 8)


@picture
def LuckyEngineering(m):  # a screwdriver
    m.push((0, 0, 0), (40, 0, 0))
    m.cyl((0, 0, -16), 8, 28, OR, seg=10, bevel=2.4)
    m.cyl((0, 0, 0), 5, 5, INK, seg=14)
    m.cyl((0, 0, 17), 2.5, 32, SIL, seg=12, bevel=0)
    m.box((0, 0, 35), (2, 8, 6), SIL, bevel=.5)
    m.pop()
    clover(m, (10, 9, -11), 8)
