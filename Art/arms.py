"""Weapons and pictures that belong to one map."""
from math import cos, pi, sin, radians
from kit import *
from models import MODELS, SIDES, grip, handle, model, picture
from fire import ASH, CHAR, EMBER, HORN, IRON, LAVA, SOOT, TOOTH
from nuke import GLASS, GOO, GOO_PALE, INK, LEAD, SAFETY, SUIT, YELLOW, drum, stripes, trefoil

MODELS["Vent"] = MODELS["Fire_Vent"]


@model(ground=False)
def Gun_Eruptor(m):  # a small volcano on its side
    grip(m, -10)
    m.box((-8, 0, 0), (30, 12, 13), IRON, bevel=2.4)
    m.crag((-2, 0, 3), [(9, 0), (19, 4), (16, 14), (12, 26), (9.5, 36), (11, 42), (7, 42), (6, 34)], CHAR, 12, 0.07, "x")
    m.cyl((32, 0, 3), 7, 3, EMBER, "x", seg=12, bevel=0)
    for i in range(5):
        a = 2 * pi * i / 5 + 0.3
        y, z = cos(a), sin(a)
        m.pipe([(36, 9.4 * y, 3 + 9.4 * z), (26, 11 * y, 3 + 11 * z), (17, 13.6 * y, 3 + 13.6 * z), (6, 17.6 * y, 3 + 17.6 * z)], 1.3, LAVA, seg=5)
    m.cyl((-16, 0, 10), 5, 12, Mat((1, 1, 1), paint=1, glow=0.6), "x", seg=10)
    for s in SIDES:
        m.horn([(-20, s * 6, 4), (-26, s * 12, 7), (-24, s * 15, 15)], 3, HORN, TOOTH, seg=6)


@model(ground=False)
def Gun_Ladle(m):
    handle(m, -18, 40, 2.6, IRON)
    m.ring((-21, 0, 0), 5, 1.6, 2, IRON, "y", seg=10)
    m.lathe((56, 0, -4), [(5, -10), (13, -6), (17, 2), (18, 9), (15.5, 9), (14, 2)], CHAR, seg=14)
    m.cyl((56, 0, 3), 15, 3, LAVA, seg=14, bevel=0)
    m.ball((60, 3, 5), 8, EMBER, seg=8, rings=6)
    m.ball((51, -5, 5), 6, EMBER, seg=8, rings=6)
    m.box((72, 0, 0), (6, 7, 5), LAVA, bevel=1.5)
    m.box((74, 0, -7), (4, 5, 11), LAVA, bevel=1.6)


@model(ground=False)
def Gun_Nuke(m):  # shoulder-fired poor judgement
    grip(m, -4)
    m.cyl((8, 0, 8), 13, 74, YELLOW, "x", seg=16, bevel=1.5)
    for x in (-26, -6, 14):
        m.ring((x, 0, 8), 14.4, 3, 5, INK, "x", seg=16)
    m.lathe((44, 0, 8), [(13, 0), (18, 8), (19, 12), (15, 12), (12, 4)], LEAD, "x", seg=16)
    m.lathe((-29, 0, 8), [(13, 0), (17, -10), (14, -10)], LEAD, "x", seg=16)
    m.ball((52, 0, 8), (32, 25, 25), Mat((0.20, 0.27, 0.10), wear=1.5), seg=14, rings=9)     # the warhead
    m.ring((52, 0, 8), 13, 3, 3, SAFETY, "x", seg=14)
    m.cone((69, 0, 8), 5, 9, SAFETY, "x", seg=9)
    for s in SIDES:
        trefoil(m, (24, s * 13, 8), 8.5, (0, 0, 90 * s), plate=None, thick=1.2)
    m.cyl((-10, 0, 25), 3.6, 26, LEAD, "x", seg=10)
    m.cyl((4, 0, 25), 4.6, 3, GOO, "x", seg=10, bevel=0)
    m.box((-8, 11, 16), (24, 6, 10), GOO, bevel=1.5)
    m.box((16, 0, -8), (7, 6, 16), INK, bevel=1.5)
    m.ball((-20, 0, 24), 6, SAFETY, seg=8, rings=6)


@model(ground=False)
def Gun_Gamma(m):
    grip(m)
    m.box((-4, 0, 1), (30, 11, 13), LEAD, bevel=2.4)
    m.cyl((22, 0, 2), 5, 34, Mat((1, 1, 1), paint=1, glow=1), "x", seg=10, bevel=0)
    for i in range(4):
        m.ring((10 + 9 * i, 0, 2), 9 - i, 3, 3.4, YELLOW if i % 2 else LEAD, "x", seg=14)
    m.lathe((38, 0, 2), [(4, 0), (9, 7), (10, 10), (7, 10), (3, 3)], LEAD, "x", seg=12)
    m.cyl((-10, 0, 13), 6, 12, GLASS, seg=12)
    m.cyl((-10, 0, 12), 5, 9, GOO, seg=12, bevel=0)
    m.cyl((-10, 0, 20), 7, 3, YELLOW, seg=12)
    m.pipe([(-10, 6, 12), (2, 9, 10), (10, 7, 5)], 1.5, INK, seg=6)
    trefoil(m, (-4, 5.8, 1), 5, (0, 0, 90), thick=0.8)
    trefoil(m, (-4, -5.8, 1), 5, (0, 0, -90), thick=0.8)


@model(ground=False)
def Gun_FuelRod(m):
    handle(m, -18, 6, 3.4, INK)
    m.cyl((8, 0, 0), 7, 5, YELLOW, "x", seg=12)
    for i in range(3):
        a = 2 * pi * i / 3
        m.cyl((42, 3.4 * cos(a), 3.4 * sin(a)), 2.8, 62, GOO, "x", seg=8, bevel=0)
    for x in (16, 34, 52, 70):
        m.ring((x, 0, 0), 7.4, 1.6, 3.4, LEAD, "x", seg=12)
    m.cyl((76, 0, 0), 7, 5, LEAD, "x", seg=12)
    m.cone((84, 0, 0), 4, 11, YELLOW, "x", seg=8)


@model(ground=False)
def Gun_Spanner(m):  # a spanner with a little turret growing out of its head
    handle(m, -16, 10, 3.4, INK)
    m.box((26, 0, 0), (36, 4, 8), LEAD, bevel=1.4)
    m.cyl((48, 0, 0), 11, 6, YELLOW, "y", seg=8)
    for s in (-1, 1):
        m.box((60, 0, s * 8), (18, 5.4, 6), LEAD, rot=(0, -s * 14, 0), bevel=1.2)
    m.cyl((44, 0, 13), 5, 6, INK, seg=10)
    m.box((44, 0, 21), (20, 15, 11), Mat((1, 1, 1), paint=1), bevel=2)
    for s in (-1, 1):
        m.cyl((60, s * 4.5, 20), 2, 18, INK, "x", seg=8, bevel=0)


@model(ground=False)
def Gun_Plunger(m):  # a plunger with a mine stuck to it
    handle(m, -14, 46, 2.6, Mat((0.55, 0.30, 0.10)))
    m.cyl((46, 0, 0), 4.5, 6, INK, "x", seg=12)
    m.lathe((48, 0, 0), [(4, 0), (11, 6), (15, 16), (16, 20), (13, 20)], Mat((1, 1, 1), paint=1), "x", seg=20)
    m.cyl((70, 0, 0), 10, 6, LEAD, "x", seg=16)
    m.cyl((74, 0, 0), 4, 3, Mat((1, 0.08, 0.03), glow=1), "x", seg=12, bevel=0)
    for i in range(4):
        a = 2 * pi * i / 4 + .6
        m.cyl((70, 11 * cos(a), 11 * sin(a)), 1.6, 6, INK, "x", seg=6, bevel=0)


@model(ground=False)
def NukeShell(m):  # 40 long, flies along x
    m.ball((2, 0, 0), (36, 24, 24), Mat((0.20, 0.27, 0.10), wear=1.5), seg=14, rings=9)
    m.ring((4, 0, 0), 12.6, 3, 3, SAFETY, "x", seg=14)
    m.cone((21, 0, 0), 4, 8, SAFETY, "x", seg=8)
    m.cyl((-14, 0, 0), 8, 8, LEAD, "x", seg=10)
    for i in range(4):
        m.push((-16, 0, 0), (90 * i + 45, 0, 0))
        m.box((0, 0, 10), (14, 2, 13), YELLOW, taper=(0.6, 1), bevel=0.5)
        m.pop()
    m.cyl((-19, 0, 0), 6, 3, GOO, "x", seg=10, bevel=0)


# ------------------------------------------------------------------ pictures: seen from the front, about 40 across


@picture
def Item_Slippers(m):
    for s in SIDES:
        m.push((0, s * 13, 0), (0, 0, s * 8))
        m.ball((4, 0, 6), (40, 20, 14), CLOTH_RED, seg=14, rings=9)
        m.ball((-8, 0, 11), (20, 15, 8), SOOT, seg=12, rings=8)
        m.ball((14, 0, 13), 12, Mat((0.85, 0.78, 0.62)), seg=9, rings=6)
        m.flame((22, 0, 6), 4, 12, LAVA, EMBER)
        m.pop()


CLOTH_RED = Mat((0.62, 0.06, 0.05), wear=1.3)


@picture
def Item_LavaLamp(m):
    m.lathe((0, 0, 0), [(13, 0), (14, 4), (8, 14), (10, 18)], IRON, seg=16)
    m.lathe((0, 0, 18), [(10, 0), (13, 10), (12, 24), (7, 38)], Mat((0.75, 0.10, 0.03), glow=0.35), seg=16)
    m.cone((0, 0, 63), 8, 14, IRON, seg=16, tip=0.5)
    for x, y, z, d in ((9, 3, 28, 10), (9, -5, 38, 8), (8, 2, 47, 7)):
        m.ball((x, y, z), d, EMBER, seg=10, rings=7)


@picture
def Item_Bellows(m):
    m.push((0, 0, 20), (30, 0, 0))
    m.poly((0, 0, 4), [(-15, 16), (15, 16), (18, 2), (7, -18), (-7, -18), (-18, 2)], 5, WOOD, rot=(0, 0, 0), bevel=1)
    for i in range(3):
        m.poly((-5 - 5 * i, 0, 4), [(-14, 14), (14, 14), (16, 2), (6, -16), (-6, -16), (-16, 2)], 3.6, CLOTH_RED if i % 2 == 0 else SOOT, bevel=0.6)
    for s in SIDES:
        m.cyl((0, s * 9, 28), 2.4, 18, WOOD, seg=8)
    m.cyl((-4, 0, -20), 4, 10, BRASS, seg=10, r2=6)
    m.pop()
    m.flame((2, 18, -14), 8, 24, LAVA, EMBER)


@picture
def Item_Remote(m):
    m.push((0, 0, 24), (0, -10, 14))
    m.box((0, 0, 0), (9, 26, 44), INK, bevel=3)
    m.cyl((6, 0, 2), 9, 5, RED, "x", seg=16)
    m.box((5, 0, 16), (2, 16, 5), EMBER, bevel=0.6)
    stripes(m, (5, 0, -15), (1.5, 20, 6), 6)
    m.cyl((0, 8, 28), 1.2, 18, STEEL, seg=6, bevel=0)
    m.ball((0, 8, 38), 4, RED, seg=8, rings=6)
    m.pop()


@picture
def Item_Pitchfork(m):
    m.push((0, 0, 24), (18, 0, 0))
    m.cyl((0, 0, -10), 2, 48, WOOD, seg=8, bevel=0)
    for y in (-10, 0, 10):
        m.cyl((0, y, 24), 1.8, 18, LAVA, seg=8, bevel=0)
        m.cone((0, y, 36), 3.4, 8, EMBER, seg=6)
    m.box((0, 0, 15), (3.6, 24, 4), IRON, bevel=1)
    m.pop()
    m.box((-4, -13, 14), (3, 22, 28), WHITE, rot=(-8, 0, 0), bevel=0.5)     # the brief
    for i in range(4):
        m.box((-2, -13, 22 - 5 * i), (1, 15 - 4 * (i == 3), 1.6), INK, rot=(-8, 0, 0), bevel=0)


@picture
def Item_Phoenix(m):
    m.push((0, 0, 28), (24, 0, 0))
    m.cyl((0, 0, -4), 1.2, 56, BRASS, seg=6, bevel=0)
    for i in range(9):
        w = 13 * sin(pi * (i + 1.4) / 11)
        c = (LAVA, EMBER)[i % 2]
        for s in SIDES:
            m.box((0, s * w * 0.6, -10 + 4.6 * i), (1.6, w * 1.4, 4.4), c, rot=(s * 38, 0, 0), bevel=0.4)
    m.ball((2, 0, 18), (4, 9, 12), RED, seg=10, rings=7)
    m.pop()


@picture
def Item_Contract(m):
    m.push((0, 0, 26), (0, -6, 6))
    m.box((0, 0, 0), (2, 36, 46), Mat((0.80, 0.66, 0.42), wear=1), bevel=0.4)
    for s in SIDES:
        m.cyl((0, 0, s * 23), 4, 40, Mat((0.80, 0.66, 0.42), wear=1), "y", seg=10)
    for i in range(5):
        m.box((1.6, -1 + 2 * (i % 2), 14 - 5 * i), (1, 26 - 4 * (i % 3), 1.6), INK, bevel=0)
    m.cyl((2, 9, -14), 6, 2.5, RED, "x", seg=9)
    m.pop()
    for y in (-14, 12):
        m.flame((0, y, 46), 6, 18, LAVA, EMBER)


@picture
def Item_Underpants(m):
    m.poly((0, 0, 24), [(-22, 16), (22, 16), (24, -2), (9, -9), (5, -18), (-5, -18), (-9, -9), (-24, -2)], 10, LEAD, bevel=2)
    m.box((0, 0, 38), (12, 46, 6), SAFETY, bevel=1.4)
    trefoil(m, (6, 0, 24), 9, thick=1.4)
    for s in SIDES:
        m.ball((6, s * 16, 26), 4, STEEL, seg=7, rings=5)


@picture
def Item_Iodine(m):
    m.cyl((0, 0, 16), 13, 32, Mat((0.36, 0.13, 0.02), glow=0.12), seg=16, bevel=2)
    m.cyl((0, 0, 37), 11, 9, SUIT, seg=16)
    m.box((10, 0, 15), (7, 20, 16), SUIT, bevel=1)
    m.box((14, 0, 15), (1, 4, 11), SAFETY, bevel=0)
    m.box((14, 0, 15), (1, 11, 4), SAFETY, bevel=0)
    for x, y in ((12, 20), (18, 15), (14, -20)):
        m.cyl((x, y, 2), 4.5, 3, GOO_PALE, seg=10)


@picture
def Item_Geiger(m):
    m.box((0, 0, 18), (18, 38, 30), YELLOW, bevel=3)
    m.cyl((9, -6, 22), 9, 4, SUIT, "x", seg=16)
    m.box((12, -3, 24), (1, 1.6, 10), SAFETY, rot=(-40, 0, 0), bevel=0)
    trefoil(m, (10, 11, 22), 6, plate=None, thick=1)
    m.box((10, 0, 8), (2, 26, 3), INK, bevel=0)
    m.pipe([(0, -14, 33), (0, -12, 42), (0, 10, 42), (0, 12, 33)], 2.4, INK, seg=7)
    m.pipe([(4, 18, 12), (6, 28, 6), (8, 29, 20)], 1.4, INK, seg=6)
    m.cyl((8, 29, 30), 3.4, 20, STEEL, seg=9)


@picture
def Item_GlowStick(m):
    for a, mat in ((-26, GOO), (6, GOO_PALE), (34, GOO)):
        m.push((0, a * 0.12, 22), (a, 0, 0))
        m.cyl((0, 0, 2), 4, 38, mat, seg=10, bevel=0)
        m.cyl((0, 0, -19), 5, 7, INK, seg=10)
        m.pop()
    m.box((6, 0, 6), (3, 30, 6), STEEL, bevel=1)     # served with a fork
    m.cyl((0, 0, 1), 24, 2, SUIT, seg=20)


@picture
def Item_ThirdArm(m):
    m.pipe([(0, -10, 0), (0, -8, 18), (0, 6, 30)], 5, GOO, seg=9)
    m.ball((0, -8, 18), 13, YELLOW, seg=10, rings=7)
    m.box((0, 11, 37), (11, 18, 15), GOO, rot=(40, 0, 0), bevel=3)
    for i in range(4):
        m.push((0, 14, 42), (18 - 24 * i, 0, 0))
        m.cyl((0, 0, 13), 2.6, 14, GOO, seg=8)
        m.pop()
    m.ring((0, -10, 3), 8, 3, 5, INK, seg=12)


@picture
def Item_CriticalMass(m):
    for s in SIDES:
        m.push((0, s * 9, 22), (s * -90, 0, 0))
        m.dome((0, 0, 0), (36, 36, 18), STEEL, seg=18)
        m.ring((0, 0, 0), 18.6, 4, 3, YELLOW, seg=18)
        m.pop()
    m.ball((0, 0, 22), 20, GOO_PALE, seg=14, rings=9)
    m.box((14, 0, 22), (22, 3, 4), WOOD, rot=(0, 20, 0), bevel=0.8)     # a screwdriver holds them apart
    m.cyl((0, 0, 2), 20, 3, INK, seg=18)


@picture
def Item_HalfLife(m):  # the sports car, or half of it
    m.box((0, -8, 14), (26, 34, 10), SAFETY, bevel=3)
    m.box((0, -8, 22), (20, 20, 9), GLASS, taper=(0.8, 0.6), bevel=2)
    m.box((14, -12, 14), (2, 8, 3), EMBER, bevel=0.5)
    m.cyl((12, -16, 7), 6.5, 6, INK, "x", seg=12)
    m.cyl((12, 4, 7), 6.5, 6, INK, "x", seg=12)
    for i in range(9):
        a = i * 2.4
        m.box((4 * cos(a), 13 + 1.7 * i, 14 + 7 * sin(a)), (5, 5 - 0.4 * i, 5 - 0.4 * i), GOO if i % 2 else SAFETY, rot=(40 * i, 20 * i, 0), bevel=0.5)


# The rules these items use are shown with the same pictures.
for rule, item in (("HazardProof", "Slippers"), ("BurnPower", "Bellows"), ("TrapPower", "Remote"), ("Glow", "GlowStick"), ("BlastPower", "CriticalMass")):
    MODELS["Stat_" + rule] = MODELS["Item_" + item]


# ------------------------------------------------------------------ the two clankers that came with the maps

@model(ground=False)
def Char_Carter(m):  # Magma Carter: a small volcano for a hat, basalt shoulders and a leaking furnace on the back
    m.crag((0, 0, 140), [(30, 0), (25, 9), (17, 22), (12, 32), (11, 34)], CHAR, seg=16, rough=0.10, ridges=6, ridge=0.08)
    m.cyl((0, 0, 173), 10, 3, EMBER, bevel=0)
    for a in (20, 135, 250):                                  # lava running down
        c, s = cos(radians(a)), sin(radians(a))
        m.pipe([(c * 10, s * 10, 174), (c * 16, s * 16, 164), (c * 22, s * 24, 152), (c * 28, s * 27, 143)], 2.6, LAVA, seg=6)
    m.flame((0, 0, 173), 11, 34, LAVA, EMBER, tongues=4)
    for s in SIDES:                                           # rock shoulders with glowing seams
        m.rock((0, s * 41, 86), (36, 28, 28), CHAR, rough=0.2)
        m.rock((4, s * 47, 92), (18, 15, 14), LAVA, rough=0.2)
        m.rock((-10, s * 45, 98), (20, 18, 16), IRON, rough=0.25)
    m.box((-38, 0, 70), (24, 48, 50), IRON, bevel=4)          # the furnace
    for z in (56, 66, 76):
        m.box((-51, 0, z), (3, 34, 5), LAVA, bevel=1)
    for s in SIDES:
        m.pipe([(-40, s * 17, 92), (-44, s * 19, 112), (-54, s * 22, 122)], 5, IRON, seg=9)
        m.ball((-56, s * 22.5, 124), 8, EMBER, seg=8, rings=6)
    m.pipe([(32, 12, 92), (33, 5, 78), (32, 9, 64), (33, 0, 48)], 1.9, LAVA, seg=6)   # a crack in the chest
    m.pipe([(33, 5, 78), (32, -8, 70)], 1.5, LAVA, seg=6)


@model(ground=False)
def Char_Sievert(m):  # hazmat hood, breathing tanks full of something green, a counter that never shuts up
    hood = Mat((0.80, 0.52, 0.02), wear=1.3)
    m.ring((0, 0, 98), 33, 9, 12, hood, seg=20)
    m.box((-6, 0, 124), (52, 66, 46), hood, taper=(0.86, 0.86), bevel=12)
    m.box((-6, 0, 148), (34, 10, 6), INK, bevel=2)
    for s in SIDES:                                           # filters on the cheeks
        m.cyl((27, s * 20, 104), 8.5, 13, LEAD, (0, 90, s * 24), seg=14, bevel=1.5)
        m.cyl((34, s * 23, 104), 6, 3, GOO, (0, 90, s * 24), seg=14, bevel=0.5)
    m.pipe([(-8, 20, 146), (-10, 21, 162), (-8, 22, 172)], 1.8, STEEL, seg=6)          # a lamp on a stalk
    m.ball((-8, 22, 176), 11, GOO_PALE, seg=10, rings=7)
    for s in SIDES:                                           # glowing tanks
        m.cyl((-41, s * 15, 74), 12.5, 40, GOO, seg=16, bevel=3)
        for z in (54, 74, 94):
            m.ring((-41, s * 15, z), 14, 3, 6, LEAD, seg=16)
        m.dome((-41, s * 15, 96), (26, 26, 18), LEAD, seg=14, rings=6)
        m.pipe([(-41, s * 15, 104), (-30, s * 26, 116), (12, s * 34, 108), (27, s * 22, 104)], 2.8, INK, seg=7)
    m.box((-57, 0, 74), (3, 40, 9), YELLOW, bevel=1)
    trefoil(m, (34, 0, 74), 13)
    m.box((14, 45, 58), (24, 11, 30), SAFETY, bevel=2.5)      # the counter on the hip
    m.box((14, 51.5, 64), (17, 2, 11), GOO_PALE, bevel=0.6)
    m.pipe([(14, 45, 73), (20, 46, 84), (32, 44, 82)], 1.8, INK, seg=6)
    m.cyl((38, 44, 81), 3.6, 14, STEEL, "x", seg=10)


@picture
def Stat_Trail(m):  # a burning footprint
    m.poly((0, 0, -3), [(-15, -30), (15, -30), (17, -8), (12, 8), (20, 22), (15, 38), (-15, 38), (-20, 22), (-12, 8), (-17, -8)], 7, CHAR, bevel=3)
    m.poly((4, 0, -3), [(-9, -24), (9, -24), (10, -8), (6, 6), (12, 20), (8, 31), (-8, 31), (-12, 20), (-6, 6), (-10, -8)], 6, LAVA, bevel=2)
    for y, z, h in ((-17, 14, 30), (14, 20, 34), (-2, 30, 40)):
        m.flame((2, y, z), 8, h, LAVA, EMBER, tongues=3)


@picture
def Stat_Crowd(m):  # a Geiger counter
    m.box((0, 0, -4), (22, 52, 56), YELLOW, bevel=5)
    m.box((11, 0, 8), (4, 40, 24), INK, bevel=2)
    m.poly((13.5, 0, 2), [(-16, 0), (-11, 11), (0, 15), (11, 11), (16, 0)], 2, GOO_PALE, bevel=0.5)
    m.box((15, 5, 8), (2, 2.4, 18), Mat((0.8, 0.05, 0.03)), rot=(-38, 0, 0), bevel=0.4)
    for y in (-14, 0, 14):
        m.cyl((12, y, -18), 4.5, 5, LEAD, "x", seg=12, bevel=1)
    m.pipe([(0, -20, 26), (0, -20, 38), (0, 20, 38), (0, 20, 26)], 3.4, LEAD, seg=8)

# ------------------------------------------------------------------ Big Chungus: a round rabbit robot, drawn whole instead of on the normal body

FUR = Mat((0.20, 0.19, 0.21), metal=0.3, wear=1.4)
NAVY = Mat((0.020, 0.045, 0.17), wear=1.4)
ORANGE = Mat((0.90, 0.24, 0.03), wear=1.2)


@model()
def Char_Chungus(m):
    m.push((0, 0, 0), None, (1, 1.12, 1))                     # wider than deep
    m.lathe((0, 0, 0), [(22, 14), (37, 19), (45, 28), (48, 40)], WHITE, seg=26)
    m.lathe((0, 0, 0), [(48.5, 34), (50, 42), (49, 54), (43, 70), (34, 86), (22, 98)], NAVY, seg=26)
    m.pop()
    m.bolts([(43 * cos(a), 48 * sin(a), 27) for a in [2 * pi * i / 10 for i in range(10)]], 2.4, STEEL)
    m.box((-47, 0, 56), (8, 30, 24), STEEL, rot=(0, 14, 0), bevel=2)     # vents on the back
    for z in (50, 56, 62):
        m.box((-51.5 + (z - 56) * 0.25, 0, z), (3, 22, 3), HOT, bevel=0.5)
    for s in SIDES:
        m.ball((0, s * 39, 82), (34, 32, 32), ORANGE, seg=14, rings=9)   # sleeves
        m.pipe([(0, s * 42, 80), (2, s * 57, 64)], 13, ORANGE, seg=12)
        m.pipe([(2, s * 57, 64), (6, s * 63, 50)], 7, FUR, seg=10)
        m.ball((8, s * 64, 45), (21, 17, 21), WHITE, seg=12, rings=8)    # gloves
        for i in (-1, 0, 1):
            m.ball((14 + 2 * (i == 0), s * 64 + 5 * i, 35), (8, 6, 15), WHITE, seg=8, rings=6)
    # head: a black hood round a bronze face
    m.ball((0, 0, 118), (50, 50, 52), Mat((0.035, 0.037, 0.045), wear=1.6), seg=18, rings=12)
    m.ring((0, 0, 97), 26, 6, 8, ORANGE, seg=20)
    m.ball((10, 0, 115), (36, 38, 38), BRASS, seg=16, rings=10)
    for s in SIDES:
        m.ball((25, s * 8, 120), (9, 11, 9), EYE, seg=10, rings=7)
        m.box((27, s * 8, 124.5), (9, 13, 5), BRASS, rot=(0, 14, 0), bevel=1)   # sleepy lids
        m.pipe([(0, s * 11, 138), (-3, s * 14, 152)], 4, STEEL, seg=8)          # small ears
        m.ball((-5, s * 17, 169), (9, 15, 46), FUR, rot=(s * -9, 0, 0), seg=12, rings=8)
        m.ball((-1.5, s * 17, 169), (5, 9, 34), Mat((0.75, 0.30, 0.32), wear=1.1), rot=(s * -9, 0, 0), seg=10, rings=7)
    m.box((26, 0, 106), (5, 15, 2.5), DARK, bevel=0.8)


@model(ground=False)
def Foot_Chungus(m):  # hip at the origin, 30 above the ground
    m.cyl((0, 0, -6), 10, 24, FUR, seg=12)
    m.ball((11, 0, -21), (50, 26, 18), WHITE, seg=14, rings=8)
    for s in SIDES:
        m.box((32, s * 4, -19), (9, 1.6, 9), STEEL, bevel=0.4)


# ------------------------------------------------------------------ Soldier: helmet, face paint, a full pack and a belt of rounds

OLIVE = Mat((0.105, 0.135, 0.045), wear=1.5)
OLIVE_DARK = Mat((0.050, 0.068, 0.026), wear=1.5)
CANVAS = Mat((0.33, 0.25, 0.12), wear=1.3)


@model(ground=False)
def Char_Soldier(m):
    m.push((0, 0, 0), None, (1, 1.13, 1))                     # the helmet, wider than deep
    m.lathe((-1, 0, 0), [(43, 131), (44, 134), (38, 138), (36, 148), (30, 159), (19, 167), (0, 170)], OLIVE, seg=24)
    m.ring((-1, 0, 141), 37.5, 3, 5, CANVAS, seg=24)
    m.pop()
    for x, y, z, a in ((24, 15, 155, 20), (6, -27, 157, 70), (-19, 14, 160, 130), (12, 5, 166, 40)):   # camouflage
        m.ball((x, y, z), (17, 13, 9), OLIVE_DARK, rot=(0, 0, a), seg=9, rings=6)
    m.star((36.5, 0, 152), 8, 3, Mat((0.80, 0.77, 0.66), wear=1.1), rot=(0, 62, 0), points=5, inner=0.42)
    for s in SIDES:
        m.pipe([(6, s * 41, 133), (15, s * 35, 108), (20, s * 18, 97)], 2, CANVAS, seg=6)              # chin strap
        m.box((28.5, s * 21, 109), (2, 11, 3), BLACK, rot=(s * 8, 0, 0), bevel=0.5)                    # face paint
        m.box((28.5, s * 21, 104.5), (2, 9, 3), BLACK, rot=(s * 8, 0, 0), bevel=0.5)
        m.dome((0, s * 36, 80), (32, 26, 18), OLIVE, seg=14)                                           # shoulders with stripes
        for i in range(2):
            for t in SIDES:
                m.box((t * 4.5, s * 48.5, 73 - 6 * i), (11, 2, 3), Mat((0.90, 0.62, 0.10), wear=1.1), rot=(0, t * 32, 0), bevel=0.4)
        m.box((22, s * 21, 34), (13, 15, 15), CANVAS, bevel=2.5)                                       # pouches
        m.box((23, s * 21, 40), (14, 16, 4), OLIVE_DARK, bevel=1.2)
    m.box((0, 0, 34), (49, 59, 6), OLIVE_DARK, bevel=1.5)     # belt
    for i in range(9):                                        # rounds across the chest
        t = i / 8
        y, z = -25 + 50 * t, 84 - 40 * t
        if abs(t - 0.5) > 0.2:                                # not over the heart
            m.push((31, y, z), (39, 0, 0))
            m.box((-2.5, 0, 0), (4, 7, 13), CANVAS, bevel=0.8)
            m.cyl((1, 0, 0), 2.3, 12, BRASS, seg=8, bevel=0)
            m.cone((1, 0, 8), 2.3, 5, STEEL, seg=8)
            m.pop()
    m.box((-41, 0, 72), (24, 50, 44), OLIVE, bevel=5)         # the pack
    m.box((-54, 0, 62), (8, 34, 20), OLIVE_DARK, bevel=2.5)
    m.cyl((-41, 0, 103), 10, 60, CANVAS, "y", seg=14, bevel=2)   # bedroll
    for s in SIDES:
        m.ring((-41, s * 17, 103), 10.6, 2, 4, OLIVE_DARK, "y", seg=14)
    m.pipe([(-44, 21, 92), (-46, 23, 125), (-52, 25, 172)], 1.3, STEEL, seg=6)                         # radio antenna
    m.ball((-52, 25, 173), 5, RED, seg=8, rings=6)
