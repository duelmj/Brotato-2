"""Hellforge: the evil clankers that moved in with the volcano, and the place itself. Black iron, basalt, horns and lava."""
from math import cos, pi, sin, radians, degrees
from kit import *
from models import CREAM, MODELS, SIDES
from remake import maker

CHAR = Mat((0.045, 0.034, 0.036), metal=0.15, wear=3.0)
IRON = Mat((0.10, 0.085, 0.09), metal=0.6, wear=2.4)
ASH = Mat((0.26, 0.23, 0.22), wear=1.5)
LAVA = Mat((1.0, 0.20, 0.015), glow=1, wear=1)
EMBER = Mat((1.0, 0.52, 0.08), glow=1, wear=1)
HORN = Mat((0.20, 0.13, 0.10), wear=2.0)
TOOTH = Mat((0.62, 0.50, 0.36), wear=1.3)
BRICK = Mat((0.23, 0.06, 0.035), wear=1.9)
SOOT = Mat((0.014, 0.011, 0.012), wear=2.2)
CLOTH = Mat((0.32, 0.012, 0.012), wear=1.5)

new, again = maker("Fire_", {STEEL: IRON, PALE: ASH, DARK: SOOT, RUBBER: SOOT, HAZARD: LAVA, BONE: TOOTH, RUST: BRICK, WHITE: ASH, CREAM: ASH, BRASS: Mat((0.40, 0.13, 0.03), metal=0.7, wear=1.9), CYAN: EMBER, GREEN: EMBER, RED: LAVA})


def horns(m, x, y, z, out, up, r, fwd=0.0, tip=TOOTH):
    """A pair, curling out and up."""
    for s in SIDES:
        m.horn([(x, s * y, z), (x + fwd * 0.3, s * (y + out * 0.75), z + up * 0.18), (x + fwd * 0.7, s * (y + out), z + up * 0.6), (x + fwd, s * (y + out * 0.82), z + up)], r, HORN, tip)


def crack(m, points, r=2.0, mat=LAVA):
    m.pipe(points, r, mat, seg=5)


def ring_of(n, r, z=0, start=0):
    for i in range(n):
        a = 2 * pi * i / n + start
        yield a, r * cos(a), r * sin(a), z


# ------------------------------------------------------------------ the regulars


@new()
def CrabBody(m):  # Cinderclaw: a boulder with a furnace in it
    m.rock((-4, 0, 52), (88, 92, 54), PAINT, rough=0.09)
    m.rock((-12, 0, 72), (58, 62, 34), CHAR, rough=0.13)
    m.box((0, 0, 32), (62, 66, 10), SOOT)
    m.box((37, 0, 42), (16, 56, 18), SOOT, bevel=4)
    m.box((40, 0, 42), (12, 46, 10), LAVA, bevel=2)
    for i in range(5):
        m.cone((47, -20 + 10 * i, 50), 4.6, 13, TOOTH, (180, 0, 0), seg=5)
        m.cone((47, -15 + 10 * i, 34), 4, 10, TOOTH, seg=5)
    for s in SIDES:
        m.ball((37, s * 19, 62), 19, EYE)
        m.box((38, s * 21, 73), (22, 28, 7), CHAR, rot=(s * -24, 14, 0), bevel=2)
        crack(m, [(26, s * 40, 58), (8, s * 47, 50), (-14, s * 45, 60), (-34, s * 34, 52)])
        crack(m, [(8, s * 47, 50), (2, s * 44, 36)], 1.6)
    horns(m, 18, 26, 74, 22, 34, 8, 14)
    for i, (x, y, h) in enumerate(((-6, 0, 30), (-24, 12, 26), (-24, -13, 24), (-38, 2, 20), (6, 15, 17), (6, -15, 17))):
        m.cone((x, y, 88 + h * 0.2), 9, h, CHAR, (y * -0.9, -14, 0), seg=5)
        m.cone((x - 2, y, 88 + h * 0.62), 3, h * 0.4, EMBER, (y * -0.9, -14, 0), seg=5)


@again()
def CrabLeg(m):
    m.ball((0, 14, 1), 9, LAVA, seg=8, rings=6)
    m.cone((2, 29, -27), 6, 14, HORN, (150, 0, 0), seg=5)


@new(ground=False)
def Claw(m):
    m.ball((0, 0, 0), 18, IRON, seg=8, rings=6)
    m.rock((17, 0, 0), (30, 15, 15), CHAR, rough=0.1, detail=1)
    m.rock((36, 0, 0), (24, 27, 19), PAINT, rough=0.08)
    crack(m, [(26, 0, 9), (40, 0, 9)], 2)
    for s in SIDES:
        m.horn([(42, s * 9, 0), (54, s * 16, 0), (68, s * 11, 0), (78, s * 3, 0)], 7, HORN, EMBER, seg=6)


@new()
def MiteBody(m):  # Emberling: a coal with ambitions
    m.rock((-4, 0, 28), (50, 46, 38), CHAR, rough=0.12)
    m.rock((-4, 0, 27), (46, 42, 41), LAVA, rough=0.17)
    m.box((21, 0, 20), (8, 22, 5), EMBER, bevel=1)
    for s in SIDES:
        m.ball((18, s * 10, 32), 15, EYE, seg=10, rings=7)
        m.box((22, s * 11, 40), (9, 14, 3.5), CHAR, rot=(s * -26, 10, 0), bevel=1)
        m.horn([(4, s * 11, 42), (6, s * 18, 50), (12, s * 17, 58)], 4.2, HORN, TOOTH, seg=5)
    m.flame((-8, 0, 40), 13, 34, LAVA, EMBER)


@again()
def MiteLeg(m):
    m.ball((0, 12, 6), 6, LAVA, seg=6, rings=5)


@new()
def BruteBody(m):  # Slaghulk: a crucible that learned to walk
    m.lathe((-4, 0, 46), [(34, 0), (50, 8), (60, 34), (66, 70), (70, 92), (74, 94), (74, 104), (60, 104), (58, 96)], PAINT, seg=16)
    for z, r in ((62, 56), (100, 67), (140, 75)):
        m.ring((-4, 0, z), r, 7, 9, IRON, seg=16)
    for a, x, y, _ in ring_of(12, 74):
        m.cyl((x - 4, y, 140), 4, 6, ASH, (90, 0, degrees(a) + 90), seg=6, bevel=0)
    m.cyl((-4, 0, 140), 60, 8, LAVA, seg=16, bevel=0)
    for x, y, d in ((14, 30, 22), (-34, -14, 26), (-26, 32, 16), (-10, -40, 18)):
        m.ball((x, y, 144), (d, d, d * 0.6), EMBER, seg=8, rings=6)
    for a, h in ((35, 46), (-50, 34), (150, 52), (205, 30)):   # what runs over
        x, y = 74 * cos(radians(a)) - 4, 74 * sin(radians(a))
        m.box((x, y, 144 - h / 2), (10, 15, h), LAVA, rot=(0, 0, a), bevel=3)
        m.ball((x, y, 144 - h), 14, LAVA, seg=7, rings=5)
    m.box((62, 0, 122), (52, 70, 46), CHAR, taper=(0.86, 0.86), bevel=8)
    m.box((88, 0, 109), (8, 52, 14), LAVA, bevel=2)
    for i in range(5):
        m.cone((92, -20 + 10 * i, 117), 4.6, 13, TOOTH, (180, 0, 0), seg=5)
    for s in SIDES:
        m.box((88, s * 16, 132), (7, 20, 11), EYE, bevel=1)
        m.box((86, s * 18, 143), (18, 32, 8), IRON, rot=(s * -20, 10, 0), bevel=2)
        m.ball((-2, s * 78, 126), (44, 40, 40), CHAR, seg=12, rings=8)
        for k in range(3):
            m.cone((-14 + 14 * k, s * 88, 146), 6, 22, HORN, (s * -28, 0, 0), seg=5)
    horns(m, 60, 30, 142, 32, 50, 12, 22)
    m.box((56, 0, 76), (12, 48, 34), SOOT, bevel=3)
    for i in range(4):
        m.box((60, -16.5 + 11 * i, 76), (6, 6, 28), LAVA, bevel=1)


@again(more={PAINT: CHAR})
def BruteArm(m):
    m.ring((12, 0, -40), 21, 5, 9, LAVA, seg=10)
    for y in (-13, 0, 13):
        m.cone((60, y, -80), 6, 22, HORN, "x", seg=5)


@again()
def BruteLeg(m):
    for y in (-13, 0, 13):
        m.cone((46, y, -43), 6, 18, HORN, "x", seg=5)


@new()
def TurretBody(m):  # Cindergob: a cast iron toad with a bad cough
    m.lathe((0, 0, 18), [(26, 0), (42, 6), (46, 22), (36, 32)], CHAR, seg=12)
    m.rock((-6, 0, 68), (76, 78, 56), PAINT, rough=0.05)
    m.box((26, 0, 60), (30, 62, 20), SOOT, bevel=6)
    m.box((32, 0, 60), (22, 50, 10), LAVA, bevel=2)
    for i, y in enumerate((-20, 0, 20)):   # three throats
        z = 74 if i == 1 else 70
        m.push((26, y, z), (0, 0, y * 0.8))
        m.lathe((0, 0, 0), [(8, 0), (9, 18), (12, 26), (12, 32), (8, 32), (7, 20)], IRON, "x", seg=10)
        m.cyl((27, 0, 0), 8, 3, EMBER, "x", seg=10, bevel=0)
        m.pop()
    for s in SIDES:
        m.ball((12, s * 24, 98), 24, CHAR, seg=10, rings=7)
        m.ball((20, s * 25, 99), 19, EYE)
        m.box((20, s * 25, 110), (24, 26, 6), CHAR, rot=(s * -18, 12, 0), bevel=2)
        crack(m, [(8, s * 38, 80), (-14, s * 42, 70), (-34, s * 32, 82)])
    for i in range(5):
        x = -8 - 9 * i
        m.cone((x, 0, 98 - 2.2 * i * i * 0.6), 6, 18, HORN, (0, -18 - 8 * i, 0), seg=5)
    horns(m, -2, 30, 104, 16, 22, 6, 8)


@new()
def RamBody(m):  # Scorchhorn: a bull made of boiler plate
    m.box((-14, 0, 56), (104, 72, 46), PAINT, taper=(0.86, 0.8), bevel=10)
    m.rock((8, 0, 74), (66, 74, 48), CHAR, rough=0.08)
    m.box((46, 0, 58), (44, 48, 40), PAINT_DARK, taper=(0.9, 0.8), bevel=8)
    m.box((70, 0, 48), (18, 36, 24), IRON, bevel=5)
    m.ring((82, 0, 38), 11, 3.4, 4, Mat((0.7, 0.36, 0.05), metal=0.7), "x", seg=12)
    for s in SIDES:
        m.cyl((80, s * 10, 50), 5, 4, LAVA, "x", seg=8, bevel=0)
        m.ball((58, s * 22, 70), 15, EYE)
        m.box((56, s * 24, 79), (26, 18, 6), CHAR, rot=(s * -22, 16, 0), bevel=2)
        m.horn([(40, s * 22, 84), (42, s * 48, 92), (62, s * 60, 92), (88, s * 50, 98), (104, s * 40, 108)], 12, HORN, EMBER)
        m.cyl((-64, s * 20, 60), 13, 28, IRON, "x")
        m.cyl((-79, s * 20, 60), 10, 5, LAVA, "x", bevel=0)
        crack(m, [(10, s * 40, 68), (-14, s * 38, 58), (-36, s * 38, 68), (-52, s * 34, 56)])
    for i in range(4):
        m.cone((4 - 17 * i, 0, 98 - 5 * i), 8, 24, HORN, (0, -22, 0), seg=5)
    m.pipe([(-64, 0, 74), (-84, 0, 86), (-92, 0, 74)], 3, SOOT, seg=6)
    m.flame((-92, 0, 72), 8, 24, LAVA, EMBER)


@again(more={BRASS: LAVA})
def Wheel(m):
    m.ring((0, 0, 0), 21, 3, 21, LAVA, "y", seg=14)
    for a, x, z, _ in ring_of(6, 27):
        m.cone((x, 0, z), 4, 8, HORN, (0, 90 - degrees(a), 0), seg=5)


@new()
def BombBody(m):  # Powder Keg
    wood = Mat((0.24, 0.10, 0.045), paint=0, wear=1.5)
    m.lathe((0, 0, 14), [(24, 0), (32, 12), (36, 32), (32, 54), (25, 66)], wood, seg=14)
    for a, x, y, _ in ring_of(14, 35):
        m.box((x, y, 47), (2, 1.6, 52), SOOT, rot=(0, 0, degrees(a)), bevel=0)
    for z, r in ((24, 32.5), (47, 38), (70, 32)):
        m.ring((0, 0, z), r, 4, 7, IRON, seg=14)
    m.cyl((0, 0, 80), 23, 4, Mat((0.33, 0.16, 0.08), wear=1.3), seg=14)
    m.pipe([(0, 0, 80), (-3, 3, 90), (7, 0, 97), (8, 0, 100)], 2.6, ASH, seg=6)
    m.box((31, 0, 34), (10, 30, 9), SOOT, bevel=2)
    for i in range(4):
        m.box((36, -10.5 + 7 * i, 34), (3, 5.5, 9), TOOTH, bevel=0.8)
    for s in SIDES:
        m.cyl((32, s * 12, 53), 10, 7, SOOT, "x", seg=10)
        m.ball((35, s * 12, 53), 14, EYE)
        m.box((34, s * 13, 63), (9, 17, 4), IRON, rot=(s * -24, 8, 0), bevel=1)
        m.horn([(6, s * 22, 78), (8, s * 34, 84), (14, s * 34, 96)], 5, HORN, TOOTH, seg=6)
    m.poly((-36, 0, 48), [(-10, -10), (10, -10), (0, 11)], 3, EMBER, bevel=0.5)


@new(ground=False)
def DroneBody(m):  # Ashwing: an imp with a propeller licence
    m.ball((0, 0, 32), (56, 50, 46), PAINT, seg=14, rings=9)
    m.ball((-14, 0, 42), (44, 40, 32), CHAR, seg=12, rings=8)
    m.box((24, 0, 22), (14, 32, 9), SOOT, bevel=2)
    for i in range(4):
        m.cone((31, -10.5 + 7 * i, 25), 2.8, 8, TOOTH, (180, 0, 0), seg=5)
    for s in SIDES:
        m.ball((21, s * 11, 38), 17, EYE)
        m.box((25, s * 12, 48), (12, 19, 4), CHAR, rot=(s * -26, 14, 0), bevel=1)
        m.horn([(4, s * 14, 50), (6, s * 24, 60), (14, s * 24, 74)], 6, HORN, EMBER, seg=6)
        m.box((0, s * 36, 46), (9, 36, 6), IRON, rot=(s * 14, 0, 0))
        m.cyl((0, s * 54, 48), 7, 16, IRON)
        for k in (-1, 0, 1):   # torn wings around the rotor
            m.poly((-8 + 13 * k, s * 62, 40), [(-16, 2), (18 * 1, 8), (12, -14 - 5 * abs(k)), (-6, -8)] if s > 0 else [(16, 2), (-18, 8), (-12, -14 - 5 * abs(k)), (6, -8)], 1.6, CLOTH, bevel=0)
        m.pipe([(8, s * 12, 12), (14, s * 15, 2), (22, s * 12, -4)], 2.6, HORN, seg=5)
    m.pipe([(-24, 0, 28), (-44, 0, 20), (-58, 0, 30), (-66, 0, 44)], 3, CHAR, seg=6)
    m.poly((-68, 0, 50), [(-9, -6), (9, -6), (0, 13)], 4, LAVA, rot=(0, -20, 90), bevel=0.8)
    m.cyl((2, 0, 6), 11, 8, IRON, seg=10)
    m.ball((2, 0, 1), 16, LAVA, seg=9, rings=6)     # the next bomb


@again(more={PALE: CHAR})
def Rotor(m):
    for i in range(3):
        a = radians(120 * i)
        m.box((33 * cos(a), 33 * sin(a), 2), (9, 9, 2.4), EMBER, rot=(16, 0, 120 * i), bevel=0.4)


@new()
def MedicBody(m):  # Stoker: a pot-bellied stove with a shovel
    m.lathe((0, 0, 20), [(20, 0), (36, 8), (41, 26), (37, 46), (28, 58), (30, 62), (24, 66)], PAINT, seg=16)
    m.ring((0, 0, 32), 41, 6, 7, IRON, seg=16)
    m.ring((0, 0, 76), 33, 6, 6, IRON, seg=16)
    m.box((34, 0, 48), (16, 40, 28), IRON, bevel=5)
    m.box((41, 0, 48), (6, 30, 20), EMBER, bevel=2)
    for i in range(4):
        m.box((45, -11 + 7.4 * i, 48), (3, 2.6, 22), SOOT, bevel=0.4)
    m.lathe((0, 0, 86), [(24, 0), (26, 8), (20, 22), (8, 28)], CHAR, seg=14)
    m.cyl((-4, 0, 120), 8, 22, IRON)
    m.lathe((-4, 0, 130), [(8, 0), (14, 4), (12, 8), (6, 8)], SOOT, seg=12)
    for s in SIDES:
        m.ball((22, s * 11, 97), 13, EYE)
        m.box((24, s * 12, 105), (12, 17, 4), IRON, rot=(s * -16, 12, 0), bevel=1)
        m.box((30, s * 12, 88), (5, 20, 4), ASH, rot=(s * 10, 0, 0), bevel=1.2)     # moustache
    m.pipe([(4, 38, 60), (20, 48, 52), (30, 46, 62)], 4, IRON, seg=6)
    m.cyl((32, 46, 74), 2.6, 74, WOOD, (0, 8, 0), seg=8)
    m.box((39, 46, 114), (4, 20, 26), IRON, rot=(0, 8, 0), taper=(1, 0.7), bevel=1.5)
    m.box((40, 46, 116), (4, 13, 15), EMBER, rot=(0, 8, 0), bevel=1)
    # The green cross stays: whoever wears it must be easy to pick out.
    m.box((-34, 0, 54), (8, 28, 9), GREEN, bevel=1.5)
    m.box((-34, 0, 54), (8, 9, 28), GREEN, bevel=1.5)
    m.ring((0, 0, 126), 24, 4, 4, GREEN, seg=20)


@new()
def MortarBody(m):  # Magmortar: carries its own little volcano
    m.rock((-2, 0, 40), (112, 104, 44), CHAR, rough=0.08)
    m.box((0, 0, 20), (92, 84, 12), SOOT)
    m.box((0, 0, 32), (104, 92, 14), PAINT, bevel=4)
    m.crag((-2, 0, 52), [(44, 0), (38, 8), (32, 16)], PAINT_DARK, seg=14, rough=0.06)
    for s in SIDES:
        m.box((-2, s * 36, 70), (32, 9, 38), IRON, taper=(0.6, 1), bevel=3)
        m.ball((48, s * 25, 44), 18, EYE)
        m.box((50, s * 26, 55), (18, 26, 6), CHAR, rot=(s * -20, 12, 0), bevel=2)
        crack(m, [(36, s * 44, 46), (10, s * 50, 40), (-16, s * 48, 50), (-40, s * 40, 42)])
        m.horn([(26, s * 34, 60), (32, s * 48, 66), (46, s * 48, 80)], 6, HORN, TOOTH, seg=6)
    m.box((55, 0, 28), (10, 46, 9), LAVA, bevel=1.5)
    for i in range(5):
        m.cone((60, -18 + 9 * i, 34), 4, 11, TOOTH, (180, 0, 0), seg=5)


@new(ground=False)
def MortarBarrel(m):
    m.ball((0, 0, 0), 46, SOOT)
    m.crag((0, 0, -12), [(29, 0), (32, 12), (26, 30), (21, 48), (24, 58), (26, 66), (17, 68)], CHAR, seg=12, rough=0.07)
    for a, x, y, _ in ring_of(4, 25):
        crack(m, [(x * 0.95, y * 0.95, 54), (x * 1.08, y * 1.08, 30), (x * 1.2 + 4, y * 1.2, 12)], 2.4)
    m.cyl((0, 0, 55), 19, 5, LAVA, seg=12, bevel=0)
    m.ball((3, 2, 58), 18, EMBER, seg=8, rings=6)


@new()
def NestBody(m):  # Broodfurnace: a brick kiln full of children
    m.lathe((-4, 0, 16), [(56, 0), (66, 12), (68, 40), (60, 72), (42, 98), (20, 112)], BRICK, seg=18)
    for i, z in enumerate((28, 44, 60, 76, 92)):
        m.ring((-4, 0, z + 2), (68, 70, 67, 61, 53)[i], 5, 2.5, SOOT, seg=18)
    m.lathe((-4, 0, 124), [(20, 0), (24, 6), (18, 16), (24, 22), (24, 26), (14, 26)], IRON, seg=12)
    m.cyl((-4, 0, 149), 15, 4, LAVA, seg=12, bevel=0)
    m.flame((-4, 0, 146), 12, 30, LAVA, EMBER)
    for yaw in (72, -72, 118, -118, 165, -165):
        d = Vector((cos(radians(yaw)), sin(radians(yaw)), 0))
        p = Vector((-4, 0, 58 + 14 * (abs(yaw) == 118))) + d * 63
        r = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        m.ring(p, 16, 5, 12, IRON, r, seg=10)
        m.cyl(p, 11, 6, LAVA, r, bevel=0)
        m.ball(p + d * 3, (9, 9, 9), SOOT, seg=7, rings=5)
    m.box((56, 0, 46), (22, 54, 34), IRON, bevel=6)
    m.box((63, 0, 46), (14, 44, 24), LAVA, bevel=3)
    for i in range(5):
        m.cone((71, -17 + 8.5 * i, 55), 4.4, 13, TOOTH, (180, 0, 0), seg=5)
        m.cone((71, -13 + 8.5 * i, 36), 3.8, 10, TOOTH, seg=5)
    for s in SIDES:
        m.ball((54, s * 23, 78), 20, EYE)
        m.box((57, s * 24, 90), (18, 28, 7), CHAR, rot=(s * -20, 16, 0), bevel=2)
        m.horn([(30, s * 32, 94), (34, s * 50, 102), (50, s * 52, 122)], 9, HORN, TOOTH)


# ------------------------------------------------------------------ bosses


@again(more={HOT: LAVA})
def BossBody(m):  # The Hellpress
    for s in SIDES:
        m.horn([(20, s * 96, 350), (30, s * 168, 372), (62, s * 192, 430), (120, s * 160, 500)], 32, HORN, EMBER, seg=10)
        crack(m, [(100, s * 154, 256), (40, s * 158, 196), (-20, s * 156, 232), (-90, s * 154, 180), (-140, s * 150, 226)], 5)
        crack(m, [(40, s * 158, 196), (52, s * 158, 130)], 4)
        m.flame((-130, s * 86, 452), 22, 78, LAVA, EMBER, 4)
        for i in range(4):
            m.cone((-110 + 50 * i, s * 104, 366), 14, 50, HORN, (s * -30, -10, 0), seg=6)
    for i in range(5):
        m.cone((-150 + 44 * i, 0, 372), 16, 56, HORN, (0, -14, 0), seg=6)
    m.poly((122, 0, 352), [(-26, 0), (0, -24), (26, 0), (0, 24)], 14, LAVA, bevel=2)


@again()
def BossJaw(m):
    m.box((26, 0, 0), (16, 200, 14), LAVA, bevel=2)


@again(more={PALE: HORN})
def BossArm(m):
    crack(m, [(110, 46, -50), (140, 46, -90), (180, 46, -60)], 4)
    crack(m, [(110, -46, -50), (140, -46, -90), (180, -46, -60)], 4)
    for a in (-50, 0, 50):
        m.cone((0, 0, 0) if a else (-6, 0, 40), 14, 54, HORN, (a, 0, 0), seg=6)


@again()
def BossTread(m):
    for x in (-104, -36, 36, 104):
        for s in SIDES:
            m.cyl((x, s * 46, 44), 16, 4, LAVA, "y", seg=10, bevel=0)


@again(more={PALE: HORN})
def MagnetBody(m):  # The Soul Tow
    horns(m, 52, 44, 118, 34, 52, 13, 26)
    m.flame((-88, 0, 110), 18, 54, LAVA, EMBER)
    for s in SIDES:
        crack(m, [(70, s * 76, 70), (20, s * 76, 56), (-30, s * 74, 78), (-80, s * 72, 60)], 3)
    for i in range(6):
        m.cone((97, -50 + 20 * i, 44), 7, 20, TOOTH, (180, 0, 0), seg=5)


@again(more={PAINT: CHAR, PALE: LAVA})
def MagnetHead(m):
    for s in SIDES:
        m.cone((100, s * 104, 26), 12, 34, HORN, (s * -90, 0, 0), seg=6)
        m.cone((60, s * 104, 26), 12, 34, HORN, (s * -90, 0, 0), seg=6)
    m.ball((-28, 0, 60), 44, SOOT, seg=10, rings=7)     # a skull for a hub
    for s in SIDES:
        m.ball((-10, s * 10, 64), 14, EMBER, seg=8, rings=6)


@again(more={PALE: HORN})
def SawWheel(m):  # Hellwheel
    m.ring((0, 0, 0), 84, 9, 18, LAVA, "y", seg=20)
    for a, x, z, _ in ring_of(9, 96):
        m.cone((x, 0, z), 9, 34, EMBER, (0, 90 - degrees(a), 0), seg=5)


@again()
def SawYoke(m):
    horns(m, -40, 40, 246, 40, 56, 14, 30)
    for s in SIDES:
        m.flame((-134, s * 30, 232), 13, 44, LAVA, EMBER)


@again(more={PAINT_LIGHT: BRICK})
def SirenBody(m):  # The Overseer
    horns(m, 6, 26, 214, 46, 62, 13, 22)
    for s in SIDES:
        crack(m, [(28, s * 32, 178), (26, s * 34, 150), (28, s * 32, 118)], 3)
    m.poly((29, 0, 118), [(-14, 10), (14, 10), (0, -14)], 6, LAVA, bevel=1)


@again()
def SirenLamp(m):
    m.flame((0, 0, 24), 17, 46, LAVA, EMBER)


@again(more={PAINT: CHAR})
def BoilerBody(m):  # Grandma Cauldron
    m.ring((0, 0, 206), 74, 14, 16, IRON, seg=20)
    m.cyl((0, 0, 210), 60, 8, LAVA, seg=18, bevel=0)
    for a, x, y, _ in ring_of(6, 40, start=0.3):
        m.ball((x, y, 214), 20 + 8 * (int(a * 3) % 2), EMBER, seg=8, rings=6)
    for a, h in ((60, 60), (140, 84), (215, 54), (300, 70)):
        m.box((108 * cos(radians(a)), 108 * sin(radians(a)), 176 - h / 2), (16, 20, h), LAVA, rot=(0, 0, a), bevel=5)
    for s in SIDES:   # reading glasses, still in place
        m.ring((130, s * 36, 152), 27, 4, 4, Mat((0.6, 0.3, 0.05), metal=0.7), "x", seg=16)
    m.box((130, 0, 156), (4, 22, 4), Mat((0.6, 0.3, 0.05), metal=0.7), bevel=0.8)


@again()
def BoilerCrown(m):
    m.ball((-4, 0, 44), 46, ASH, seg=12, rings=8)     # the bun
    m.pipe([(-34, -22, 40), (26, 20, 56)], 3, LAVA, seg=6)


@again(more={PAINT: Mat((0.22, 0.012, 0.012), wear=1.8), BRASS: Mat((0.62, 0.26, 0.04), metal=0.7, wear=1.5)})
def CaroBase(m):  # The Infernal Fair
    horns(m, 30, 44, 306, 44, 60, 15, 26)
    for a, x, y, _ in ring_of(12, 184):
        m.cone((x, y, 62), 9, 34, HORN, (0, 20, degrees(a)), seg=5)
    for a, x, y, _ in ring_of(8, 178, start=0.39):
        m.cyl((x, y, 40), 12, 8, LAVA, (0, 90, degrees(a)), seg=8, bevel=0)


@again(more={PAINT: CLOTH, CREAM: SOOT, BRASS: IRON})
def CaroTop(m):
    for a, x, y, _ in ring_of(6, 150):
        m.flame((x, y, 14), 15, 50, LAVA, EMBER)
    m.flame((0, 0, 92), 30, 100, LAVA, EMBER, 4)


@again(more={WHITE: CHAR, RED: LAVA, DARK: IRON})
def CaroHorse(m):  # a nightmare, in the old sense
    for s in SIDES:
        for i in range(3):   # ribs
            m.pipe([(-12 + 12 * i, s * 8, 20), (-12 + 12 * i, s * 21, 2), (-12 + 12 * i, s * 9, -18)], 2, TOOTH, seg=5)
        m.horn([(56, s * 7, 62), (58, s * 16, 72), (68, s * 16, 82)], 4, HORN, EMBER, seg=5)
    m.flame((22, 0, 42), 10, 34, LAVA, EMBER)
    m.flame((-58, 0, 0), 9, 32, LAVA, EMBER)


@again()
def DredgeBody(m):  # Lavamaw
    horns(m, 40, 44, 360, 34, 62, 16, 26)
    m.push((0, 60, 0))
    m.pop()
    m.box((126, 60, 240), (24, 84, 16), LAVA, bevel=3)
    for s in SIDES:
        crack(m, [(100, s * 118, 200), (40, s * 120, 150), (-30, s * 119, 206), (-100, s * 122, 160)], 5)
    m.flame((-100, 84, 358), 18, 70, LAVA, EMBER)
    for i in range(6):
        m.cone((-170 + 40 * i, -40, 292), 13, 46, HORN, (0, -16, 0), seg=6)


@again()
def DredgeArm(m):
    crack(m, [(30, -22, 20), (60, -22, 74), (104, -20, 128)], 4)
    for i in range(3):
        m.cone((44 + 22 * i, 0, 104 + 26 * i), 10, 36, HORN, (0, -50, 0), seg=5)


@again(more={PALE: HORN})
def DredgeBucket(m):  # full to the brim
    m.box((18, 0, -46), (58, 106, 20), LAVA, bevel=6)
    for y in (-34, 4, 36):
        m.ball((20, y, -36), 24, EMBER, seg=8, rings=6)
    for y in (-40, 14):
        m.box((66, y, -88), (8, 14, 40), LAVA, bevel=3)


@again(more={CREAM: CHAR, PALE: ASH})
def RexBody(m):  # Tyrannosaurus Hex
    for i in range(7):   # a burning spine
        x = 120 - 38 * i
        z = 146 - 6 * abs(i - 1.5) ** 1.5
        if abs(x + 4) > 44:
            m.cone((x, 0, z), 15, 62, HORN, (0, -20, 0), seg=5)
            m.cone((x - 9, 0, z + 27), 6, 26, EMBER, (0, -20, 0), seg=5)
    for s in SIDES:
        crack(m, [(120, s * 58, 88), (80, s * 72, 62), (30, s * 88, 70), (-20, s * 82, 36), (-80, s * 60, 44)], 5)
        crack(m, [(30, s * 88, 70), (16, s * 90, 0), (-10, s * 76, -40)], 4)
        m.flame((-80, s * 50, 132), 16, 62, LAVA, EMBER)


@again()
def RexHead(m):
    for s in SIDES:
        m.horn([(14, s * 36, 62), (0, s * 74, 78), (18, s * 100, 112), (60, s * 96, 144)], 20, HORN, EMBER, seg=9)
        m.cyl((162, s * 18, 36), 6, 6, LAVA, "x", seg=8, bevel=0)
        crack(m, [(140, s * 40, 30), (100, s * 46, 40), (76, s * 48, 24)], 3)
    # a pointed hat, because of the name
    m.cyl((18, 0, 74), 58, 7, SOOT, (0, -10, 0), seg=18)
    m.horn([(16, 0, 72), (6, 0, 112), (-6, 0, 148), (-34, 0, 168)], 34, SOOT, SOOT, seg=12)
    m.ring((14, 0, 82), 33, 5, 10, LAVA, (0, -10, 0), seg=14)


@again()
def RexJaw(m):
    m.horn([(120, 0, -16), (140, 0, -34), (136, 0, -58)], 12, HORN, EMBER, seg=6)


@again()
def RexLeg(m):
    for s in SIDES:
        crack(m, [(10, s * 32, 10), (-8, s * 34, -30), (16, s * 30, -64)], 4)
    m.cone((-44, 0, -120), 11, 40, HORN, (0, -80, 0), seg=5)


@again(more={PALE: HORN})
def RexTail(m):
    m.flame((-240, 0, 42), 26, 78, LAVA, EMBER, 4)


@again(more={PAINT: Mat((0.24, 0.012, 0.014), wear=1.7), PAINT_DARK: SOOT})
def LordBody(m):  # The Underlandlord
    m.poly((101, 0, 178), [(-30, 22), (0, 8), (30, 22), (30, -2), (0, -10), (-30, -2)], 14, LAVA, bevel=2)     # a bow tie
    for s in SIDES:
        m.box((92, s * 72, 160), (22, 30, 84), SOOT, rot=(s * 14, 0, 0), bevel=5)     # lapels
        for k in range(3):
            m.cone((-26 + 26 * k, s * 140, 204), 13, 50, HORN, (s * -26, 0, 0), seg=6)
        crack(m, [(40, s * 116, 120), (10, s * 119, 80), (-40, s * 116, 104), (-70, s * 110, 50)], 4)
    m.pipe([(-96, 0, 30), (-140, 0, 0), (-190, 0, 20), (-216, 0, 70)], 9, CLOTH, seg=8)
    m.poly((-222, 0, 92), [(-24, -14), (24, -14), (0, 36)], 10, LAVA, rot=(0, -18, 90), bevel=2)


@again(more={WHITE: IRON, (0.42, 0.13, 0.07): Mat((0.17, 0.035, 0.022), wear=2.0), (0.06, 0.16, 0.17): Mat((0.05, 0.03, 0.035), wear=2.4)})
def LordHead(m):  # the house is on fire. The house is always on fire
    for s in SIDES:
        m.horn([(14, s * 52, 120), (10, s * 98, 132), (28, s * 124, 172), (76, s * 112, 214)], 19, HORN, EMBER, seg=9)
        m.flame((56, s * 34, 88), 14, 46, LAVA, EMBER)
    m.flame((-24, 36, 190), 14, 60, LAVA, EMBER, 4)
    m.flame((10, -10, 160), 22, 70, LAVA, EMBER, 4)
    m.box((62, 0, 31), (6, 30, 30), LAVA, bevel=2)


@again(more={PAINT: Mat((0.24, 0.012, 0.014), wear=1.7), PAINT_DARK: SOOT, CREAM: CHAR})
def LordArm(m):
    for k in (-14, 0, 14):
        m.horn([(116, k, -104), (134, k * 1.2, -114), (142, k * 1.2, -130)], 6, HORN, EMBER, seg=5)


@again(more={PAINT_DARK: Mat((0.16, 0.012, 0.014), wear=1.7), BLACK: HORN})
def LordLeg(m):  # hooves
    m.box((74, 0, -110), (12, 6, 26), SOOT, bevel=1)


@again(more={BRASS: Mat((0.10, 0.05, 0.045), metal=0.6, wear=2.4), STEEL: LAVA})
def LordCane(m):  # half key, half pitchfork
    for y in (-24, 0, 24):
        m.horn([(0, y * 0.4, 106), (0, y, 128), (0, y * 0.94, 166 + 14 * (y == 0))], 8, HORN, EMBER, seg=6)


@again()
def LordCase(m):
    m.flame((0, -28, -16), 18, 66, LAVA, EMBER, 4)
    m.flame((0, 26, -16), 18, 56, LAVA, EMBER, 4)


# ------------------------------------------------------------------ the newcomers


@again()
def BanditBody(m):  # Cash Burner
    m.flame((-28, 0, 96), 17, 48, LAVA, EMBER, 4)
    for s in SIDES:
        m.horn([(10, s * 14, 96), (10, s * 24, 104), (16, s * 24, 116)], 5, HORN, EMBER, seg=5)


@new()
def SlinkerBody(m):  # Smokestalker: a hound made of grates and smoke
    m.box((0, 0, 40), (62, 28, 20), CHAR, taper=(0.86, 0.6), bevel=5)
    for i in range(5):
        for s in SIDES:
            m.pipe([(20 - 11 * i, s * 3, 53), (20 - 11 * i, s * 17, 42), (20 - 11 * i, s * 9, 30)], 2.2, ASH, seg=5)
    m.box((0, 0, 39), (54, 20, 12), LAVA, bevel=3)
    m.box((42, 0, 46), (34, 22, 16), PAINT, taper=(0.7, 0.6), bevel=4)
    m.box((52, 0, 36), (24, 16, 6), PAINT_DARK, rot=(0, 14, 0), bevel=1.5)
    for s in SIDES:
        m.ball((48, s * 9, 52), (12, 7, 6), EYE, seg=8, rings=6)
        m.cone((26, s * 9, 62), 5, 22, CHAR, (s * -12, -24, 0), seg=5)
        for i in range(3):
            m.cone((50 + 6 * i, s * 7, 40), 2, 7, TOOTH, (180, 0, 0), seg=4)
    for i in range(5):
        m.cone((20 - 11 * i, 0, 58), 4.5, 20, HORN, (0, -28, 0), seg=5)
    m.horn([(-28, 0, 44), (-44, 0, 50), (-54, 0, 62), (-56, 0, 80)], 6, CHAR, LAVA, seg=6)


@again(more={PAINT: CHAR})
def RiotBody(m):  # Hellgate: a gargoyle behind a gate
    horns(m, 6, 18, 120, 22, 34, 9, 14)
    for s in SIDES:
        m.cone((-4, s * 50, 112), 8, 24, HORN, (s * -30, 0, 0), seg=5)
        crack(m, [(22, s * 30, 88), (22, s * 20, 70), (22, s * 28, 56)], 2.4)


@new(ground=False)
def RiotShield(m):  # a gate to somewhere warmer
    m.poly((0, 0, 0), [(-46, -50), (46, -50), (48, 20), (30, 48), (0, 60), (-30, 48), (-48, 20)], 8, CHAR, bevel=2.5)
    m.poly((3, 0, -2), [(-34, -42), (34, -42), (36, 16), (22, 36), (0, 46), (-22, 36), (-36, 16)], 6, LAVA, bevel=1)
    for i in range(6):
        y = -30 + 12 * i
        top = 44 - abs(y) * 0.42
        m.cyl((8, y, (top - 46) / 2), 2.8, top + 46, IRON, seg=6, bevel=0)
        m.cone((8, y, top + 6), 5, 14, IRON, seg=4)
    for z in (-34, 14):
        m.box((8, 0, z), (6, 84, 6), IRON, bevel=1)
    m.ball((11, 0, -8), (14, 26, 26), ASH, seg=10, rings=8)     # the knocker is a skull
    for s in SIDES:
        m.ball((17, s * 6, -5), 7, SOOT, seg=7, rings=5)
        m.horn([(6, s * 28, 48), (8, s * 48, 56), (18, s * 50, 76)], 8, HORN, EMBER, seg=6)
    m.ring((16, 0, -24), 10, 2.6, 4, Mat((0.6, 0.3, 0.05), metal=0.7), "x", seg=12)


@new()
def OilerBody(m):  # Lavaleak: a crucible on wheels
    m.box((-2, 0, 26), (92, 58, 12), SOOT, bevel=3)
    m.lathe((-12, 0, 32), [(24, 0), (34, 10), (38, 40), (42, 56), (42, 62), (34, 62), (32, 54)], PAINT, seg=14)
    m.ring((-12, 0, 62), 40, 5, 7, IRON, seg=14)
    m.cyl((-12, 0, 88), 33, 5, LAVA, seg=14, bevel=0)
    for x, y, d in ((-24, 10, 16), (0, -12, 20), (-8, 16, 12)):
        m.ball((x, y, 91), d, EMBER, seg=8, rings=6)
    m.box((24, 0, 88), (20, 20, 6), IRON, rot=(0, 14, 0), bevel=1.5)
    m.box((37, 0, 70), (7, 14, 34), LAVA, bevel=3)
    m.box((38, 0, 46), (22, 48, 30), CHAR, taper=(0.85, 0.9), bevel=4)
    for s in SIDES:
        m.ball((49, s * 14, 50), 15, EYE, seg=10, rings=7)
        m.box((49, s * 15, 59), (12, 20, 4), IRON, rot=(s * -20, 10, 0), bevel=1)
        m.box((-12, s * 44, 66), (12, 8, 24), IRON, bevel=2)
        m.horn([(32, s * 22, 60), (36, s * 34, 66), (48, s * 34, 78)], 5, HORN, TOOTH, seg=5)
        m.box((-40, s * 26, 66), (8, 10, 36), LAVA, bevel=3)


@again()
def LongshotBody(m):  # Brimshot
    horns(m, 6, 12, 108, 18, 32, 6, 10)
    for i in range(3):
        m.ring((36 + 14 * i, 0, 98), 11, 3, 5, LAVA, "x", seg=10)
    m.cone((104, 0, 104), 5, 16, HORN, (0, -20, 0), seg=5)
    m.box((102, 0, 98), (4, 10, 7), LAVA, bevel=0.8)


@new()
def HatchBody(m):  # Hearseback
    m.box((-6, 0, 62), (136, 84, 44), PAINT, taper=(0.96, 0.92), bevel=9)
    m.box((-20, 0, 102), (100, 74, 40), PAINT_DARK, taper=(0.84, 0.8), bevel=8)
    m.box((-20, 0, 124), (96, 66, 6), IRON, bevel=2)
    m.box((-6, 0, 38), (116, 76, 10), SOOT, bevel=3)
    for s in SIDES:
        m.box((-28, s * 34, 102), (64, 5, 24), LAVA, bevel=2)
        for x in (-52, -28, -4):
            m.box((x, s * 37, 102), (4, 4, 30), IRON, bevel=1)
        m.ball((61, s * 28, 70), 18, EYE, seg=10, rings=7)
        m.box((62, s * 29, 82), (14, 26, 5), CHAR, rot=(s * -18, 10, 0), bevel=1.5)
        m.horn([(26, s * 32, 118), (30, s * 48, 126), (46, s * 50, 146)], 8, HORN, EMBER, seg=6)
        for x in (-62, 20):
            m.cyl((x, s * 32, 134), 3, 16, IRON, seg=6)
            m.flame((x, s * 32, 140), 6, 18, LAVA, EMBER)
    m.box((64, 0, 54), (8, 46, 18), SOOT, bevel=2)
    for i in range(5):
        m.box((68, -16 + 8 * i, 54), (4, 5, 16), TOOTH, bevel=1)
    m.poly((-20, 0, 146), [(-12, 0), (12, 0), (14, 22), (0, 34), (-14, 22)], 7, ASH, bevel=1.5)


@new(ground=False)
def PinballBody(m):  # Meteorball
    m.ball((0, 0, 0), 82, LAVA, seg=14, rings=10)
    for i in range(22):
        z = 1 - 2 * (i + 0.5) / 22
        a, r = i * 2.4, (1 - z * z) ** 0.5
        d = Vector((r * cos(a), r * sin(a), z))
        m.rock(tuple(d * 39), (31, 31, 22), PAINT if i % 3 == 0 else CHAR, d.to_track_quat("Z", "Y").to_matrix().to_4x4(), rough=0.2, detail=1)
    for s in SIDES:
        m.cyl((0, s * 45, 0), 16, 8, SOOT, "y", seg=10)
        m.cyl((0, s * 49, 0), 11, 4, EYE, "y", seg=10, bevel=0)


@again(more={PAINT: CHAR, PAINT_DARK: BRICK})
def DataCenterBody(m):
    for s in SIDES:
        crack(m, [(32, s * 41, 90), (4, s * 42, 70), (18, s * 42, 46), (-14, s * 42, 20)], 2.2)
        m.box((36, s * 20, 34), (3, 26, 8), LAVA, bevel=1)
    m.flame((-8, 14, 112), 13, 38, LAVA, EMBER)
    m.flame((10, -18, 108), 11, 30, LAVA, EMBER)


# ------------------------------------------------------------------ the trap


@new()
def Vent(m):  # radius 100: a grate over a very deep hole
    m.crag((0, 0, 0), [(112, 0), (104, 7), (90, 10), (84, 6)], CHAR, seg=22, rough=0.05)
    m.cyl((0, 0, 3), 86, 5, SOOT, seg=22, bevel=0)
    m.cyl((0, 0, 5), 78, 3, LAVA, seg=22, bevel=0)
    m.ring((0, 0, 9), 90, 10, 9, IRON, seg=22)
    for i in range(-3, 4):
        w = 2 * (84 * 84 - (i * 24) ** 2) ** 0.5
        m.box((0, i * 24, 9), (w, 9, 7), IRON, bevel=1.5)
    m.box((0, 0, 11), (12, 164, 6), IRON, bevel=1.5)
    for a, x, y, _ in ring_of(8, 96):
        m.cone((x, y, 14), 9, 22, HORN, (0, 24, degrees(a)), seg=5)


# ------------------------------------------------------------------ the place


@new()
def WallPanel(m):  # 440 long along y, front faces -x: barricades of basalt and stolen fences
    for i in range(6):
        m.rock((6, -184 + 73 * i, 62), (72, 92, 150 + 26 * (i % 2)), CHAR, rough=0.1)
    m.box((-22, 0, 20), (22, 440, 38), IRON, bevel=5)
    m.box((-30, 0, 38), (10, 436, 7), LAVA, bevel=1)
    for i in range(9):
        y = -196 + 49 * i
        m.box((-26, y, 92), (13, 17, 150 + 12 * (i % 3)), PAINT, bevel=3)
        m.cone((-26, y, 180 + 6 * (i % 3)), 10, 40, IRON, seg=4)
    m.box((-28, 0, 138), (10, 440, 13), IRON, bevel=2)
    m.box((-28, 0, 76), (10, 440, 11), IRON, bevel=2)
    for y in (-214, 214):
        m.box((-14, y, 104), (46, 24, 208), SOOT, bevel=5)
        m.cone((-14, y, 226), 17, 40, HORN, seg=5)
    m.ball((-36, 0, 112), (30, 48, 50), TOOTH, seg=12, rings=9)     # skull over the middle
    m.box((-42, 0, 88), (20, 30, 12), TOOTH, bevel=3)
    for s in SIDES:
        m.ball((-48, s * 11, 114), 14, LAVA, seg=8, rings=6)
        m.horn([(-34, s * 20, 126), (-36, s * 42, 134), (-44, s * 46, 160)], 9, HORN, EMBER, seg=6)
        crack(m, [(-26, s * 60, 60), (-30, s * 90, 104), (-26, s * 128, 66), (-30, s * 164, 118)], 3)
    m.box((-34, 0, 172), (6, 426, 5), LAVA, bevel=0)


@new()
def Brazier(m):  # stands in each corner, the fire is lit at 385
    m.crag((0, 0, 0), [(110, 0), (92, 30), (70, 44)], CHAR, seg=14, rough=0.08)
    m.lathe((0, 0, 40), [(60, 0), (40, 34), (34, 200), (46, 262)], IRON, seg=8)
    for z in (100, 190, 268):
        m.ring((0, 0, z), 50, 12, 14, SOOT, seg=8)
    for a, x, y, _ in ring_of(4, 38, start=pi / 4):
        crack(m, [(x, y, 90), (x * 0.95, y * 0.95, 180), (x, y, 260)], 4)
        m.horn([(x * 1.1, y * 1.1, 300), (x * 2.5, y * 2.5, 330), (x * 3.0, y * 3.0, 400), (x * 2.6, y * 2.6, 460)], 17, HORN, EMBER)
    m.lathe((0, 0, 300), [(34, 0), (84, 34), (104, 78), (108, 86), (92, 86), (86, 74)], IRON, seg=14)
    m.cyl((0, 0, 380), 88, 8, LAVA, seg=14, bevel=0)
    for i in range(9):
        a = i * 2.4
        m.rock((58 * (i / 9) ** 0.5 * cos(a), 58 * (i / 9) ** 0.5 * sin(a), 390), 40, CHAR if i % 2 else LAVA, rough=0.2, detail=1)


@new()
def Heap(m):  # burning scrap, 210 high
    for i in range(16):
        a, r = i * 2.4, 175 * ((i + 0.5) / 16) ** 0.5
        h = 190 * (1 - (r / 205) ** 1.4)
        m.rock((r * cos(a), r * sin(a), h * 0.45), (130, 120, max(40, h)), CHAR if i % 3 else PAINT, (20 * sin(i), 15 * cos(i), 40 * i), rough=0.18, detail=1)
    for i in range(12):
        a, r = i * 2.1 + 1, 70 + 100 * (i / 12)
        h = 185 * (1 - (r / 215) ** 1.3)
        m.box((r * cos(a), r * sin(a), h), (90 - 3 * i, 20, 12), (IRON, PAINT, BRICK)[i % 3], rot=(30 * sin(i * 3), -30 - 5 * i % 30, 50 * i), bevel=2)
    m.gear((-40, 70, 150), 58, 16, IRON, (50, 20, 0), teeth=12)
    for a, x, y, _ in ring_of(7, 110):
        m.rock((x, y, 86), (44, 44, 40), LAVA, rough=0.2, detail=1)
    m.rock((0, 0, 150), (110, 100, 130), CHAR, rough=0.15, detail=1)
    m.rock((8, 0, 178), (70, 66, 74), LAVA, rough=0.2, detail=1)


@new()
def Rock(m):
    m.rock((0, 0, 60), (240, 200, 190), CHAR, rough=0.13)
    m.rock((90, 70, 30), (130, 120, 110), CHAR, rough=0.16)
    m.rock((-80, -80, 26), (120, 130, 90), PAINT, rough=0.16)
    m.rock((0, 0, 56), (232, 192, 186), LAVA, rough=0.15)
    for i in range(5):
        a = i * 1.35
        m.cone((40 * cos(a), 40 * sin(a), 150), 26, 90, CHAR, (25 * sin(a), 25 * cos(a), 0), seg=6)


@new()
def Spire(m):  # basalt columns, snapped off at different heights
    for i in range(13):
        a, r = i * 2.4, 95 * ((i + 0.3) / 13) ** 0.5
        h = 420 * (1 - (r / 120) ** 1.3) + 90 + 60 * sin(i * 2.7)
        m.push((r * cos(a), r * sin(a), 0), (5 * sin(a), -5 * cos(a), 13 * i))
        m.cyl((0, 0, h / 2), 32, h, CHAR if i % 3 else PAINT, seg=6, r2=27, bevel=3)
        m.cyl((0, 0, h * 0.45), 32.5, 7, LAVA, seg=6, bevel=0) if i % 4 == 1 else None
        m.pop()
    for a, x, y, _ in ring_of(6, 104):
        m.rock((x, y, 16), (70, 60, 50), CHAR, rough=0.2, detail=1)
    m.cyl((0, 0, 5), 118, 8, LAVA, seg=12, bevel=0)


@new()
def Car(m):  # burnt out, 420 long
    m.box((0, 0, 52), (400, 164, 44), PAINT, bevel=14, taper=(0.97, 0.94))
    m.box((-14, 0, 92), (190, 140, 44), SOOT, bevel=10, taper=(0.72, 0.84))
    m.box((-14, 0, 92), (160, 144, 28), LAVA, bevel=6, taper=(0.72, 0.84))
    for x in (-84, -14, 58):
        for s in SIDES:
            m.box((x, s * 66, 94), (12, 12, 50), PAINT_DARK, bevel=3)
    m.box((-14, 0, 116), (150, 128, 8), PAINT_DARK, bevel=3)
    m.box((146, 0, 80), (106, 138, 7), PAINT_DARK, rot=(0, -26, 0), bevel=3)     # the bonnet popped
    m.box((146, 0, 72), (84, 116, 10), LAVA, bevel=3)
    for x in (-128, 128):
        for s in SIDES:
            m.ring((x, s * 78, 26), 32, 10, 24, SOOT, "y", seg=14)
            m.cyl((x, s * 78, 26), 18, 20, IRON, "y", seg=10)
    for s in SIDES:
        m.cyl((201, s * 54, 56), 14, 6, SOOT, "x", seg=10)
        m.box((-202, s * 58, 58), (6, 26, 14), LAVA, bevel=1.5)
    m.box((204, 0, 34), (14, 160, 16), IRON, rot=(0, 0, 4), bevel=3)


@new()
def Banner(m):  # the clankers' flag, on a pike
    m.cyl((0, 0, 190), 7, 380, IRON, seg=8)
    m.cone((0, 0, 402), 14, 54, HORN, seg=4)
    m.box((0, 0, 352), (10, 190, 10), IRON, bevel=2)
    pts = [(-84, 348), (84, 348), (84, 150), (56, 112), (34, 142), (4, 84), (-26, 132), (-52, 100), (-84, 146)]
    m.poly((6, 0, 0), pts, 5, PAINT, bevel=0)
    m.gear((11, 0, 246), 58, 5, SOOT, "x", teeth=9)
    m.ball((13, 0, 252), (12, 50, 50), TOOTH, seg=12, rings=9)
    m.box((14, 0, 224), (10, 30, 14), TOOTH, bevel=3)
    for s in SIDES:
        m.ball((18, s * 12, 252), 14, LAVA, seg=8, rings=6)
        m.horn([(12, s * 22, 266), (12, s * 46, 276), (14, s * 48, 304)], 9, HORN, seg=6)
        m.cone((0, s * 95, 336), 8, 26, IRON, (180, 0, 0), seg=4)


@new()
def Ruin(m):  # half an apartment block, on fire at 250 and 560
    for k, (h, y) in enumerate(((620, -90), (470, 30), (740, 130))):
        m.box((0, y, h / 2), (230, 118, h), PAINT, bevel=3)
        for f in range(int(h // 92)):
            z = 58 + 92 * f
            for s in SIDES:
                for j in (-1, 0, 1):
                    lit = (f * 7 + j * 3 + k * 5 + s) % 4 == 0
                    m.box((s * 115, y + 36 * j, z), (6, 22, 44), LAVA if lit else SOOT, bevel=0)
            for j in (-1, 0, 1):
                e = -1 if k == 0 else 1 if k == 2 else 0
                if e:
                    m.box((70 * j, y + e * 59, z), (30, 6, 44), LAVA if (f + j + k) % 3 == 0 else SOOT, bevel=0)
            m.box((0, y, z + 40), (238, 124, 7), CHAR, bevel=1)
        for i in range(8):   # torn top with bent bars
            a = i * 2.4
            m.rock((90 * cos(a), y + 44 * sin(a), h), (70, 56, 50 + 40 * (i % 3)), PAINT_DARK, rough=0.25, detail=1)
            m.pipe([(88 * cos(a), y + 42 * sin(a), h), (96 * cos(a), y + 46 * sin(a), h + 60), (120 * cos(a), y + 50 * sin(a), h + 84)], 3, IRON, seg=4)
    for i in range(12):
        a = i * 2.4
        m.rock((150 * cos(a), 230 * sin(a) + 20, 20), (110, 90, 80), CHAR, rough=0.2, detail=1)


@new()
def Volcano(m):  # 905 to the crater, drawn at more than seven times the size
    m.crag((0, 0, 0), [(1080, 0), (900, 90), (700, 240), (520, 430), (380, 620), (280, 790), (215, 900), (190, 935), (150, 915), (120, 880)], CHAR, seg=44, rough=0.035, ridges=11, ridge=0.07)
    m.cyl((0, 0, 890), 160, 20, LAVA, seg=20, bevel=0)
    for j, a0 in enumerate((0.1, 0.9, 1.9, 2.8, 3.7, 4.6, 5.5)):   # rivers
        pts = []
        for t in range(9):
            z = 930 - 930 * (t / 8) ** 0.9 * (1 if j % 2 == 0 else 0.72)
            r = 1080 - (1080 - 205) * (z / 930) ** 0.52 if z > 0 else 1080
            for (r0, z0), (r1, z1) in zip([(1080, 0), (900, 90), (700, 240), (520, 430), (380, 620), (280, 790), (215, 900), (190, 936)], [(900, 90), (700, 240), (520, 430), (380, 620), (280, 790), (215, 900), (190, 936)]):
                if z0 <= z <= z1:
                    r = r0 + (r1 - r0) * (z - z0) / (z1 - z0)
            a = a0 + 0.13 * sin(t * 1.4 + j * 2)
            pts.append((r * 1.03 * cos(a), r * 1.03 * sin(a), z + 8))
        m.pipe(pts, 17 + 5 * (j % 3), LAVA, seg=6)
        m.pipe(pts[2:7], 11, EMBER, seg=5) if j % 2 == 0 else None
    for i in range(26):
        a, r = i * 2.4, 820 + 260 * ((i * 7) % 10) / 10
        m.rock((r * cos(a), r * sin(a), 50), (170, 150, 140), CHAR, rough=0.2, detail=1)


@new()
def Idol(m):  # an evil clanker holding fire in both hands, 480 high
    m.crag((0, 0, 0), [(200, 0), (170, 40), (130, 60)], CHAR, seg=12, rough=0.08)
    m.box((0, 0, 170), (130, 170, 230), PAINT, taper=(1.05, 1.25), bevel=16)
    m.box((62, 0, 190), (20, 100, 100), SOOT, bevel=6)
    for i in range(4):
        m.box((70, -33 + 22 * i, 190), (12, 11, 84), LAVA, bevel=2)
    m.box((14, 0, 350), (140, 140, 120), PAINT_DARK, taper=(0.86, 0.86), bevel=16)
    m.box((86, 0, 318), (16, 96, 26), LAVA, bevel=4)
    for i in range(6):
        m.cone((92, -38 + 15.2 * i, 332), 8, 26, TOOTH, (180, 0, 0), seg=5)
    for s in SIDES:
        m.ball((82, s * 32, 366), 34, EMBER, seg=12, rings=8)
        m.box((84, s * 36, 390), (34, 56, 15), CHAR, rot=(s * -22, 10, 0), bevel=4)
        m.horn([(6, s * 52, 390), (0, s * 112, 410), (20, s * 142, 466), (60, s * 128, 520)], 28, HORN, EMBER, seg=9)
        m.ball((0, s * 118, 262), 88, CHAR, seg=12, rings=8)
        m.pipe([(0, s * 130, 250), (10, s * 172, 180), (40, s * 190, 212)], 24, PAINT, seg=9)
        m.lathe((40, s * 190, 216), [(16, 0), (44, 20), (52, 42), (44, 42), (40, 34)], IRON, seg=12)
        m.cyl((40, s * 190, 254), 42, 6, LAVA, seg=12, bevel=0)
    for i in range(4):
        m.cone((-50, 0, 200 + 70 * i), 22, 64, HORN, (0, -62, 0), seg=6)
