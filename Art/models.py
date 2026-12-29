"""Every model in Scrapheart. Sizes match the numbers in Config/DefaultGame.ini."""
from math import cos, pi, sin, radians
from kit import *

SIDES = (-1, 1)
MODELS = {}


def model(ground=True, ao=0.75):
    def wrap(fn):
        MODELS[fn.__name__] = (fn, ground, ao)
        return fn
    return wrap


SIDES = (-1, 1)

# ------------------------------------------------------------------ enemies


@model()
def CrabBody(m):  # radius 48, height 95
    m.box((-2, 0, 50), (78, 84, 34), PAINT, taper=(0.86, 0.84), bevel=6)
    m.box((-6, 0, 72), (58, 60, 16), PAINT_DARK, taper=(0.8, 0.8), bevel=4)
    m.box((0, 0, 33), (66, 72, 10), DARK)
    m.box((36, 0, 38), (14, 58, 14), STEEL, bevel=3)                       # jaw
    for i in range(5):
        m.cone((44, -22 + 11 * i, 44), 4.5, 10, BONE, seg=6)
    for s in SIDES:
        m.cyl((36, s * 19, 60), 13, 12, DARK, "x")
        m.ball((41, s * 19, 60), 18, EYE)
        m.box((33, s * 20, 76), (22, 26, 5), PAINT_DARK, rot=(s * 14, 12, 0))  # brow
        m.cyl((-34, s * 20, 72), 7, 34, STEEL, (0, -18, 0))                 # exhausts
        m.cyl((-39, s * 20, 90), 5, 4, BLACK, (0, -18, 0), bevel=0)
        m.box((-4, s * 41, 52), (44, 5, 16), PAINT_LIGHT)
        m.bolts([(-20 + 16 * i, s * 44, 52) for i in range(3)], 2.6, STEEL, "y")
    m.gear((-14, 0, 82), 15, 6, STEEL, teeth=8)


@model()
def CrabLeg(m):  # hangs from the hip at the origin, reaching out along +y
    m.ball((0, 0, 0), 15, STEEL, seg=10, rings=6)
    m.box((0, 11, -4), (11, 24, 10), PAINT_DARK, rot=(-24, 0, 0))
    m.cyl((0, 21, -9), 6, 13, STEEL, "x", seg=10)
    m.box((0, 25, -20), (9, 9, 26), DARK, rot=(14, 0, 0), taper=(1.3, 1.3))
    m.box((2, 28, -31), (15, 12, 5), STEEL)


@model(ground=False)
def Claw(m):  # hinge at the origin, reaching forwards
    m.cyl((0, 0, 0), 9, 12, STEEL, seg=10)
    m.box((16, 0, 0), (30, 9, 9), PAINT_DARK)
    m.box((36, 0, 0), (16, 20, 13), PAINT)
    for s in SIDES:
        m.push((42, s * 8, 0), (0, 0, s * -10))
        m.cone((14, 0, 0), 7, 32, BONE, "x", seg=6)
        m.pop()


@model()
def MiteBody(m):  # radius 30, height 55
    m.ball((-6, 0, 28), (56, 46, 32), PAINT, seg=14, rings=9)
    for i in range(3):
        m.ring((-20 + 13 * i, 0, 28), 21 - abs(i - 1) * 2.0, 3, 4, PAINT_DARK, "x", seg=14)
    m.ball((22, 0, 27), (22, 28, 20), DARK, seg=12, rings=7)
    m.lathe((30, 0, 23), [(7, 0), (6, 8), (3, 17), (0.4, 28)], PALE, "x", seg=8)   # drill nose
    for s in SIDES:
        m.ball((25, s * 10, 35), 12, EYE, seg=10, rings=7)
        m.pipe([(18, s * 6, 38), (22, s * 12, 50), (32, s * 15, 54)], 1.4, DARK, seg=5)
    m.cyl((-30, 0, 34), 4, 12, STEEL, (0, -60, 0), seg=8)


@model()
def MiteLeg(m):
    m.pipe([(0, 0, 0), (0, 12, 6), (3, 21, -17)], 2.6, DARK, seg=6)
    m.cone((3.5, 22, -19), 3, 8, STEEL, (180, 0, 0), seg=5)


@model()
def BruteBody(m):  # radius 85, height 170
    m.box((0, 0, 96), (112, 138, 78), PAINT, taper=(0.92, 1.08), bevel=9)
    m.box((0, 0, 54), (84, 98, 22), DARK)
    m.box((58, 0, 92), (14, 108, 56), STEEL, bevel=4)                       # chest plate
    for z in (78, 92, 106):
        m.box((66, 0, z), (6, 70, 6), DARK)
    m.bolts([(66, y, z) for y in (-46, 46) for z in (72, 112)], 5, PALE, "x")
    m.box((22, 0, 146), (58, 64, 30), PAINT_DARK, bevel=6)                  # head, sunk into the shoulders
    m.box((50, 0, 148), (8, 52, 13), BLACK)
    for s in SIDES:
        m.box((53, s * 13, 148), (7, 14, 8), EYE, bevel=1)
        m.box((0, s * 76, 128), (74, 34, 34), PAINT_LIGHT, taper=(0.8, 0.75), bevel=7)
        m.cone((0, s * 80, 152), 9, 22, BONE, seg=7)
        m.cyl((-52, s * 34, 138), 12, 60, STEEL)
        m.cyl((-52, s * 34, 170), 9, 6, BLACK, bevel=0)
        m.ring((-52, s * 34, 156), 14, 3, 6, RUST)
    m.box((-60, 0, 96), (16, 60, 44), RUST, bevel=4)
    m.gear((-70, 0, 98), 20, 7, STEEL, "x", teeth=9)


@model(ground=False)
def BruteArm(m):  # shoulder at the origin
    m.ball((0, 0, 0), 34, STEEL, seg=12, rings=8)
    m.cyl((4, 0, -26), 12, 44, DARK)
    m.box((14, 0, -58), (42, 36, 42), PAINT, bevel=6)
    m.box((26, 0, -80), (52, 42, 22), STEEL, bevel=5)
    for y in (-13, 0, 13):
        m.box((50, y, -80), (14, 10, 16), PALE, bevel=2)


@model()
def BruteLeg(m):  # hip at the origin, 50 above the ground
    m.cyl((0, 0, -14), 13, 34, DARK)
    m.ring((0, 0, -12), 17, 5, 10, STEEL)
    m.box((6, 0, -39), (66, 46, 20), PAINT_DARK, taper=(0.76, 0.84), bevel=5)
    m.box((32, 0, -43), (18, 40, 12), STEEL)


@model()
def TurretBody(m):  # radius 46, height 115
    m.lathe((0, 0, 18), [(26, 0), (38, 5), (40, 16), (33, 26), (24, 30)], PAINT, seg=12)
    m.ring((0, 0, 33), 43, 6, 8, STEEL, seg=12)
    m.cyl((0, 0, 52), 17, 12, DARK)
    m.ball((-2, 0, 78), (66, 62, 58), PAINT, seg=16, rings=10)
    m.ring((-2, 0, 78), 34, 5, 9, PAINT_DARK, "y", seg=16)
    m.cyl((40, 0, 80), 12, 40, DARK, "x")
    m.ring((60, 0, 80), 16, 7, 10, STEEL, "x")
    m.ring((36, 0, 80), 15, 5, 7, BRASS, "x")
    for s in SIDES:
        m.ball((20, s * 19, 98), 15, EYE)
        m.cyl((-26, s * 20, 90), 11, 34, Mat((0.10, 0.42, 0.08), glow=0.35), (s * 14, -14, 0))   # acid tanks
        m.cyl((-30, s * 25, 107), 12, 5, STEEL, (s * 14, -14, 0))
        m.pipe([(-22, s * 18, 70), (2, s * 34, 66), (30, s * 14, 76)], 3, BRASS, seg=6)


@model()
def RamBody(m):  # radius 62, height 110
    m.box((-10, 0, 54), (108, 78, 40), PAINT, taper=(0.86, 0.86), bevel=7)
    m.box((-26, 0, 84), (56, 58, 26), PAINT_DARK, taper=(0.72, 0.8), bevel=5)
    m.box((5, 0, 82), (6, 46, 14), BLACK, rot=(0, -22, 0))
    m.box((48, 0, 48), (16, 86, 34), STEEL, bevel=4)
    m.lathe((54, 0, 48), [(34, 0), (30, 12), (16, 40), (1, 72)], PALE, "x", seg=12)     # the drill
    for i in range(3):
        m.ring((62 + 15 * i, 0, 48), 33 - 8.5 * i, 5, 5, DARK, (0, 80, 0), seg=12)
    for s in SIDES:
        m.box((40, s * 27, 76), (18, 16, 12), EYE, rot=(s * 18, 0, 0), bevel=2)
        m.box((-6, s * 42, 58), (84, 8, 12), HAZARD)
        m.cyl((-66, s * 20, 58), 13, 28, STEEL, "x")
        m.cyl((-81, s * 20, 58), 10, 5, HOT, "x", bevel=0)
        m.box((-44, s * 32, 100), (30, 4, 26), PAINT, rot=(s * -12, 0, 0), taper=(0.5, 1))
    m.cyl((-30, 0, 100), 8, 10, DARK)


@model()
def Wheel(m):  # radius 25, axle along y
    m.lathe((0, 0, 0), [(17, -10), (24, -10), (26, -6), (26, 6), (24, 10), (17, 10)], RUBBER, "y", seg=16)
    for i in range(10):
        a = 2 * pi * i / 10
        m.box((25 * cos(a), 0, 25 * sin(a)), (5, 20, 6), RUBBER, rot=(0, -math.degrees(a), 0), bevel=0.8)
    m.cyl((0, 0, 0), 15, 18, STEEL, "y")
    m.cyl((0, 0, 0), 6, 22, BRASS, "y", seg=6)


@model()
def BombBody(m):  # radius 40, height 85
    m.ball((0, 0, 47), 72, PAINT, seg=18, rings=12)
    m.ring((0, 0, 47), 38, 5, 12, DARK, seg=18)
    for i in range(8):
        a = 2 * pi * i / 8
        m.box((37 * cos(a), 37 * sin(a), 47), (3, 12, 7), RED, rot=(0, 0, math.degrees(a)), bevel=0.8)
    m.cyl((0, 0, 82), 14, 10, STEEL)
    m.pipe([(0, 0, 86), (2, 0, 95), (8, 0, 101)], 3, WOOD, seg=6)
    m.box((31, 0, 60), (12, 42, 5), DARK, rot=(0, -32, 0))
    for s in SIDES:
        m.ball((30, s * 13, 57), 14, EYE)
        m.box((34, s * 13, 66), (12, 17, 4), PAINT_DARK, rot=(s * -22, 18, 0))
    m.bolts([(24 * cos(a), 24 * sin(a), 72) for a in (0.8, 2.4, 3.9, 5.5)], 3.5, STEEL)


@model(ground=False)
def DroneBody(m):  # radius 40, height 60
    m.ball((0, 0, 30), (66, 50, 40), PAINT, seg=16, rings=10)
    m.box((-6, 0, 50), (40, 22, 8), PAINT_DARK, bevel=2.5)
    m.cyl((26, 0, 26), 16, 14, DARK, "x")
    m.ball((33, 0, 26), 24, EYE)
    m.lathe((-28, 0, 32), [(14, 0), (11, 14), (6, 28), (1, 44)], PAINT_DARK, (0, -96, 0), seg=10)
    m.cone((-70, 0, 28), 5, 18, BONE, (0, -96, 0), seg=6)
    for s in SIDES:
        m.box((0, s * 36, 44), (12, 36, 7), DARK, rot=(s * 12, 0, 0))
        m.cyl((0, s * 54, 48), 8, 16, STEEL)
        m.ring((0, s * 54, 54), 39, 3, 6, PAINT_LIGHT, seg=18)
        m.pipe([(14, s * 14, 14), (20, s * 20, 2), (28, s * 14, -4)], 2.5, STEEL, seg=6)
    m.cyl((4, 0, 8), 7, 12, DARK)


@model(ground=False)
def Rotor(m):
    m.cyl((0, 0, 0), 6, 8, STEEL)
    for i in range(3):
        m.push(rot=(0, 0, 120 * i))
        m.box((19, 0, 2), (30, 8, 1.6), PALE, rot=(16, 0, 0), bevel=0.4)
        m.pop()


@model()
def MedicBody(m):  # radius 48, height 130
    m.lathe((0, 0, 20), [(20, 0), (34, 6), (36, 20), (36, 52), (32, 60)], PAINT, seg=16)
    m.ring((0, 0, 44), 38, 5, 8, DARK, seg=16)
    m.dome((0, 0, 82), (66, 66, 32), PAINT_LIGHT)
    m.ring((0, 0, 82), 35, 5, 7, STEEL, seg=16)
    m.box((28, 0, 96), (14, 44, 13), BLACK, rot=(0, -18, 0), bevel=3)
    for s in SIDES:
        m.ball((33, s * 11, 97), 11, EYE)
        m.cyl((-10, s * 39, 62), 9, 30, GREEN)
        m.cyl((-10, s * 39, 79), 10, 5, STEEL)
        m.cyl((-10, s * 39, 45), 10, 5, STEEL)
    m.box((36, 0, 64), (6, 28, 9), GREEN, bevel=1.5)
    m.box((36, 0, 64), (6, 9, 28), GREEN, bevel=1.5)
    m.cyl((0, 0, 118), 3, 14, STEEL)
    m.ring((0, 0, 126), 24, 4, 4, GREEN, seg=20)
    for i in range(3):
        m.box((0, 0, 126), (44, 3, 2.5), STEEL, rot=(0, 0, 60 * i), bevel=0.5)


@model()
def MortarBody(m):  # radius 60, height 110
    m.box((-2, 0, 36), (106, 98, 32), PAINT, taper=(0.84, 0.86), bevel=7)
    m.box((0, 0, 18), (90, 84, 10), DARK)
    m.cyl((0, 0, 56), 34, 12, STEEL, seg=16)
    for s in SIDES:
        m.box((-2, s * 34, 72), (30, 9, 40), PAINT_DARK, taper=(0.6, 1), bevel=3)
        m.cyl((-2, s * 40, 80), 9, 6, BRASS, "y")
        m.ball((50, s * 26, 40), 16, EYE)
        m.box((-44, s * 28, 62), (22, 18, 18), RUST, bevel=3)
    m.box((51, 0, 26), (8, 60, 10), STEEL)
    m.bolts([(x, y, 53) for x in (-40, 40) for y in (-36, 36)], 4, STEEL)


@model(ground=False)
def MortarBarrel(m):  # hinge at the origin, pointing up
    m.ball((0, 0, 0), 48, DARK)
    m.lathe((0, 0, 0), [(24, -14), (26, 0), (23, 10), (23, 46), (28, 50), (28, 60), (20, 60), (18, 40)], STEEL, seg=16)
    m.ring((0, 0, 22), 27, 5, 9, HAZARD)
    m.cyl((0, 0, 50), 19, 4, HOT, bevel=0)


@model()
def NestBody(m):  # radius 70, height 140
    m.ball((-4, 0, 68), (136, 128, 104), PAINT, seg=18, rings=12)
    m.ball((-6, 0, 76), (124, 104, 104), PAINT_DARK, seg=14, rings=9)
    for i, (yaw, up) in enumerate(((35, 30), (-35, 34), (100, 26), (-100, 30), (150, 38), (-150, 24), (0, 72))):
        d = Vector((cos(radians(yaw)) * cos(radians(up)), sin(radians(yaw)) * cos(radians(up)), sin(radians(up))))
        p = Vector((-4, 0, 68)) + Vector((d.x * 63, d.y * 59, d.z * 50))
        r = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        m.ring(p, 17, 6, 12, STEEL, r, seg=12)
        m.cyl(p, 11, 5, BLACK, r, bevel=0)
        m.ball(p + d * 1.5, 11, HOT, seg=8, rings=6)
    m.box((60, 0, 50), (16, 62, 14), STEEL, bevel=4)
    for i in range(5):
        m.cone((66, -22 + 11 * i, 41), 5, 13, BONE, (180, 0, 0), seg=6)
    for s in SIDES:
        m.ball((58, s * 22, 72), 17, EYE)


# ------------------------------------------------------------------ the boss: radius 190, height 430


@model()
def BossBody(m):
    m.box((-10, 0, 176), (330, 300, 190), PAINT, taper=(0.94, 0.94), bevel=14)
    m.box((-16, 0, 92), (300, 210, 34), DARK)
    m.box((-20, 0, 312), (250, 230, 92), PAINT, taper=(0.82, 0.86), bevel=14)       # head
    m.box((92, 0, 322), (24, 178, 46), BLACK, bevel=6)
    m.box((96, 0, 368), (60, 210, 18), PAINT_DARK, rot=(0, 8, 0), bevel=5)           # brow
    m.box((146, 0, 152), (30, 200, 92), BLACK, bevel=4)
    m.box((150, 0, 150), (26, 176, 74), HOT, bevel=3)                               # furnace mouth
    for i in range(8):                                                              # hazard stripes
        m.box((158, -122 + 35 * i, 236), (10, 17, 40), HAZARD if i % 2 else DARK, rot=(24, 0, 0), bevel=1.5)
    for s in SIDES:
        m.cyl((100, s * 58, 322), 32, 22, STEEL, "x", seg=18)
        m.ball((108, s * 58, 322), 46, EYE, seg=18, rings=12)
        m.cyl((40, s * 160, 252), 44, 60, STEEL, "y", seg=18)                       # shoulders
        m.ring((40, s * 172, 252), 52, 12, 18, HAZARD, "y", seg=18)
        m.box((-10, s * 150, 200), (190, 12, 100), PAINT_DARK, bevel=5)
        m.bolts([(x, s * 158, z) for x in (-90, -30, 60) for z in (166, 234)], 7, STEEL, "y")
        m.cyl((-130, s * 86, 380), 24, 150, RUST, seg=14)                           # chimneys
        m.ring((-130, s * 86, 446), 30, 8, 14, DARK)
        m.cyl((-130, s * 86, 454), 21, 6, HOT, bevel=0)
        m.pipe([(-60, s * 120, 268), (-90, s * 150, 300), (-130, s * 108, 340)], 10, BRASS)
        m.box((160, s * 112, 150), (24, 24, 120), STEEL, bevel=5)                   # jaw rails
    m.gear((-182, 0, 190), 74, 20, STEEL, "x", teeth=14)
    m.gear((-184, 96, 236), 40, 16, BRASS, "x", teeth=10)
    m.box((160, 0, 98), (54, 236, 34), STEEL, bevel=7)                              # lower jaw
    for i in range(6):
        m.cone((172, -92 + 37 * i, 128), 16, 38, BONE, seg=7)


@model(ground=False)
def BossJaw(m):  # the press: slides up and down
    m.box((0, 0, 0), (62, 244, 38), STEEL, bevel=7)
    m.box((4, 0, 26), (40, 150, 22), PAINT_DARK, bevel=5)
    for i in range(5):
        m.cone((10, -74 + 37 * i, -34), 16, 40, BONE, (180, 0, 0), seg=7)
    for s in SIDES:
        m.cyl((-6, s * 70, 58), 13, 60, PALE)


@model(ground=False)
def BossArm(m):  # shoulder at the origin, reaching forwards
    m.ball((0, 0, 0), 84, DARK, seg=16, rings=10)
    m.cyl((56, 0, -30), 26, 120, STEEL, (0, 116, 0))
    m.cyl((60, 0, -2), 11, 110, PALE, (0, 112, 0))
    m.ring((94, 0, -46), 34, 9, 18, HAZARD, (0, 116, 0))
    m.box((140, 0, -78), (110, 88, 104), PAINT, bevel=10)
    m.box((206, 0, -78), (32, 116, 136), STEEL, bevel=7)
    for y in (-36, 0, 36):
        for z in (-122, -78, -34):
            m.cone((228, y, z), 12, 20, PALE, "x", seg=4)


@model()
def BossTread(m):
    prof = [(-150, 26), (-128, 4), (128, 4), (152, 28), (152, 62), (120, 92), (-124, 92), (-150, 66)]
    n = len(prof)
    for i in range(n):
        (x0, z0), (x1, z1) = prof[i], prof[(i + 1) % n]
        length = math.hypot(x1 - x0, z1 - z0)
        count = max(1, round(length / 30))
        a = math.degrees(math.atan2(z1 - z0, x1 - x0))
        for k in range(count):
            t = (k + 0.5) / count
            m.box((x0 + (x1 - x0) * t, 0, z0 + (z1 - z0) * t), (length / count * 0.88, 92, 12), RUBBER, rot=(0, -a, 0), bevel=2.5)
    m.box((0, 0, 48), (256, 60, 72), DARK, bevel=8)
    for x in (-104, -36, 36, 104):
        m.cyl((x, 0, 44), 30, 84, STEEL, "y", seg=16)
        m.cyl((x, 0, 44), 10, 92, BRASS, "y", seg=6)
    m.box((0, 0, 100), (250, 96, 12), PAINT_DARK, bevel=4)


# ------------------------------------------------------------------ mini bosses


@model()
def MagnetBody(m):  # radius 110, height 260: a tow cart with a winch on its back
    m.box((-8, 0, 66), (190, 150, 46), PAINT, taper=(0.86, 0.86), bevel=9)
    m.box((0, 0, 38), (160, 120, 16), DARK)
    m.box((88, 0, 62), (18, 130, 34), HAZARD, bevel=5)
    m.box((-46, 0, 108), (76, 104, 46), PAINT_DARK, taper=(0.8, 0.85), bevel=7)
    m.cyl((-46, 0, 142), 30, 90, BRASS, "y", seg=16)                       # copper winding
    for i in range(6):
        m.ring((-46, -36 + 14.4 * i, 142), 33, 5, 6, RUST, "y", seg=16)
    m.cyl((6, 0, 126), 17, 96, STEEL)                                      # mast
    m.ring((6, 0, 100), 25, 8, 14, DARK)
    for s in SIDES:
        m.pipe([(-30, s * 48, 142), (-4, s * 44, 168), (6, s * 16, 172)], 5, RUBBER)
        m.box((54, s * 34, 100), (30, 34, 26), PAINT_LIGHT, bevel=5)
        m.ball((70, s * 34, 102), 25, EYE)
        m.box((66, s * 34, 120), (36, 40, 7), PAINT_DARK, rot=(s * 16, 10, 0), bevel=2)
        m.bolts([(x, s * 72, 74) for x in (-70, -24, 24, 62)], 5, STEEL, "y")


@model(ground=False)
def MagnetHead(m):  # a horseshoe opening forwards, turning on the origin
    m.cyl((0, 0, 0), 24, 30, STEEL, seg=14)
    for i in range(9):
        a = radians(98 + 164 * i / 8)
        m.box((30 + 74 * cos(a), 74 * sin(a), 26), (46, 32, 46), PAINT, rot=(0, 0, math.degrees(a)), bevel=5)
    for s in SIDES:
        m.box((58, s * 74, 26), (74, 46, 46), PAINT, bevel=5)
        m.box((114, s * 74, 26), (42, 48, 48), PALE, bevel=5)
        m.box((137, s * 74, 26), (6, 34, 34), CYAN, bevel=1)
        m.ring((66, s * 74, 26), 34, 5, 12, BRASS, "x", seg=8)
    m.ball((-28, 0, 54), 30, CYAN, seg=12, rings=8)


@model(ground=False)
def SawWheel(m):  # radius 108, axle along y, centre at the origin
    m.star((0, 0, 0), 108, 14, PALE, "y", points=18, inner=0.84)
    m.cyl((0, 0, 0), 78, 20, STEEL, "y", seg=20)
    m.ring((0, 0, 0), 62, 10, 26, PAINT, "y", seg=20)
    for i in range(5):
        a = 2 * pi * i / 5
        m.cyl((44 * cos(a), 0, 44 * sin(a)), 12, 24, BLACK, "y", seg=10, bevel=0)
    m.cyl((0, 0, 0), 24, 66, BRASS, "y", seg=8)


@model()
def SawYoke(m):  # radius 110, height 250: rides behind and above the blade
    for s in SIDES:
        m.box((-28, s * 48, 128), (120, 20, 34), PAINT, rot=(0, 28, 0), bevel=5)
        m.cyl((0, s * 48, 108), 27, 26, STEEL, "y", seg=14)
        m.ring((0, s * 62, 108), 24, 8, 8, HAZARD, "y", seg=14)
        m.box((-92, s * 40, 60), (26, 22, 116), DARK, rot=(0, 14, 0), bevel=4)
        m.box((-108, s * 40, 9), (60, 34, 16), STEEL, bevel=4)              # skids
        m.ball((-20, s * 27, 226), 27, EYE)
        m.box((-22, s * 28, 245), (40, 36, 8), PAINT_DARK, rot=(s * 20, 14, 0), bevel=2)
        m.cyl((-118, s * 30, 196), 12, 74, RUST, (0, -20, 0))
        m.cyl((-131, s * 30, 232), 9, 5, HOT, (0, -20, 0), bevel=0)
    m.box((-70, 0, 190), (96, 128, 66), PAINT, taper=(0.82, 0.85), bevel=9)
    m.box((-40, 0, 222), (40, 92, 34), BLACK, bevel=6)
    m.box((-14, 0, 194), (16, 100, 18), STEEL, bevel=4)
    m.gear((-122, 0, 170), 34, 12, BRASS, "x", teeth=11)


@model()
def SirenBody(m):  # radius 90, height 290: a pole of loudspeakers with a grin
    m.lathe((0, 0, 32), [(30, 0), (64, 8), (70, 32), (58, 58), (34, 70)], PAINT, seg=14)
    m.ring((0, 0, 64), 74, 10, 12, HAZARD, seg=14)
    m.box((0, 0, 142), (56, 62, 100), PAINT_DARK, taper=(0.8, 0.8), bevel=8)
    for yaw, z, k in ((0, 172, 1.25), (118, 184, 0.9), (-118, 184, 0.9)):
        m.push((0, 0, z), (0, 0, yaw))
        m.lathe((16, 0, 0), [(12, 0), (15, 22), (25, 46), (44 * k, 74), (50 * k, 78), (44 * k, 78), (16, 40)], PAINT_LIGHT, "x", seg=16)
        m.ring((93, 0, 0), 52 * k, 6, 7, STEEL, "x", seg=16)
        m.ball((62, 0, 0), 30, HOT, seg=10, rings=7)
        m.pop()
    m.cyl((0, 0, 226), 22, 60, STEEL)
    m.ring((0, 0, 246), 32, 10, 12, DARK)
    for s in SIDES:
        m.ball((58, s * 22, 84), 24, EYE)
        m.box((62, s * 22, 100), (24, 34, 7), PAINT_DARK, rot=(s * -18, 14, 0), bevel=2)
        m.pipe([(-26, s * 24, 90), (-52, s * 30, 140), (-22, s * 16, 190)], 6, RUBBER)
    m.box((66, 0, 56), (10, 62, 14), BLACK, bevel=3)
    for i in range(6):
        m.box((70, -25 + 10 * i, 56), (6, 7, 10), BONE, bevel=1)


@model(ground=False)
def SirenLamp(m):  # the turning light on top
    m.dome((0, 0, 0), (54, 54, 34), RED, seg=16)
    m.ring((0, 0, 0), 32, 8, 8, STEEL)
    for s in SIDES:
        m.box((s * 14, 0, 14), (5, 46, 26), DARK, bevel=1)


@model()
def BoilerBody(m):  # radius 120, height 260: a furnace that forgot to stop
    m.lathe((0, 0, 46), [(60, 0), (102, 12), (114, 44), (114, 108), (98, 146), (58, 164)], PAINT, seg=20)
    for z, r in ((74, 116), (148, 118), (186, 104)):
        m.ring((0, 0, z), r, 9, 12, STEEL, seg=20)
        m.bolts([(r * cos(2 * pi * i / 12), r * sin(2 * pi * i / 12), z + 8) for i in range(12)], 4.5, BRASS)
    m.box((104, 0, 92), (34, 116, 50), BLACK, bevel=8)
    m.box((112, 0, 92), (26, 96, 34), HOT, bevel=5)                         # furnace grin
    for i in range(6):
        m.box((124, -40 + 16 * i, 92), (7, 5, 44), DARK, bevel=1)
    for s in SIDES:
        m.cyl((96, s * 36, 152), 25, 24, BRASS, "x", seg=16)                # gauges for eyes
        m.ball((106, s * 36, 152), 38, EYE, seg=14, rings=9)
        m.box((100, s * 38, 178), (40, 54, 9), PAINT_DARK, rot=(s * 18, 12, 0), bevel=3)
        m.pipe([(20, s * 108, 90), (20, s * 136, 120), (10, s * 128, 172), (0, s * 84, 196)], 12, BRASS)
        m.cyl((-84, s * 58, 208), 19, 90, RUST)
        m.cyl((-84, s * 58, 254), 15, 6, HOT, bevel=0)
        m.box((-108, s * 44, 104), (26, 50, 70), PAINT_DARK, bevel=6)


@model(ground=False)
def BoilerCrown(m):  # four nozzles that turn on top
    m.cyl((0, 0, 8), 46, 24, STEEL, seg=16)
    m.dome((0, 0, 18), (70, 70, 26), PAINT_DARK)
    for i in range(4):
        m.push((0, 0, 14), (0, 0, 90 * i))
        m.cyl((58, 0, 0), 14, 60, DARK, "x")
        m.ring((86, 0, 0), 20, 7, 14, BRASS, "x")
        m.cyl((90, 0, 0), 12, 6, HOT, "x", bevel=0)
        m.pop()


# ------------------------------------------------------------------ the player: 160 tall


@model()
def BotBody(m):
    m.box((0, 0, 57), (46, 56, 56), PAINT, taper=(1.08, 1.06), bevel=8)
    m.box((0, 0, 30), (38, 46, 10), DARK)
    m.box((0, 0, 86), (52, 62, 8), ACCENT, bevel=2.5)
    m.cyl((0, 0, 94), 12, 10, DARK)
    m.cyl((23, 0, 60), 17, 7, STEEL, "x", seg=18)
    m.ring((26, 0, 60), 18, 4, 6, ACCENT, "x", seg=18)
    m.push((29, 0, 60), "x")                                                    # the scrap heart
    m.box((0, 0, 0), (13, 13, 5), HOT, rot=(0, 0, 45), bevel=1)
    for s in SIDES:
        m.cyl((-4.6, s * 4.6, 0), 6.5, 5, HOT, bevel=0)
    m.pop()
    m.bolts([(25, y, z) for y in (-21, 21) for z in (40, 76)], 2.4, STEEL, "x")
    m.box((-25, 0, 60), (12, 38, 36), PAINT_DARK, bevel=4)
    for z in (50, 60, 70):
        m.box((-31.5, 0, z), (3, 28, 4), BLACK, bevel=0.6)
    # head
    m.box((0, 0, 120), (50, 60, 42), PAINT, taper=(0.92, 0.92), bevel=9)
    m.box((23, 0, 121), (8, 50, 24), BLACK, bevel=5)
    for s in SIDES:
        m.cyl((27, s * 12.5, 122), 7.5, 4, EYE, "x", seg=16, bevel=1)
        m.cyl((0, s * 31, 120), 11, 8, ACCENT, "y", seg=14)
        m.cyl((0, s * 36, 120), 5, 6, STEEL, "y", seg=6)
        m.ball((0, s * 34, 74), 17, STEEL, seg=12, rings=8)                      # shoulders
    m.box((0, 0, 142), (34, 40, 4), ACCENT, bevel=1.5)


@model()
def BotFoot(m):  # hip at the origin, 30 above the ground
    m.cyl((0, 0, -8), 6.5, 22, STEEL, seg=10)
    m.box((4, 0, -23), (35, 21, 15), DARK, taper=(0.74, 0.86), bevel=4)
    m.box((17, 0, -25), (10, 21, 10), ACCENT, bevel=3)


@model(ground=False)
def Char_Pip(m):  # a bent antenna and a scarf
    m.pipe([(-8, 14, 142), (-10, 15, 158), (-4, 17, 172)], 1.8, STEEL, seg=6)
    m.ball((-3, 17, 175), 11, HOT, seg=10, rings=7)
    scarf = Mat((0.62, 0.10, 0.05), wear=1.2)
    m.ring((0, 0, 95), 26, 9, 9, scarf, seg=14)
    m.box((-30, -14, 82), (5, 14, 34), scarf, rot=(0, 22, 6), bevel=1.5)


@model(ground=False)
def Char_Bulwark(m):  # a bank door on the back and slab shoulders
    m.cyl((-36, 0, 74), 38, 13, STEEL, "x", seg=20)
    m.ring((-43, 0, 74), 38, 7, 5, ACCENT, "x", seg=20)
    m.ring((-46, 0, 74), 15, 3, 4, BRASS, "x", seg=14)
    for i in range(3):
        m.box((-46, 0, 74), (4, 34, 4), BRASS, rot=(60 * i, 0, 0), bevel=0.8)
    for s in SIDES:
        m.box((0, s * 43, 83), (44, 24, 26), PAINT_DARK, taper=(0.8, 0.7), bevel=5)
        m.bolts([(x, s * 50, 92) for x in (-10, 10)], 3, BRASS, (s * -25, 0, 0))
    m.box((22, 0, 138), (18, 58, 9), STEEL, bevel=2.5)


@model(ground=False)
def Char_Zipper(m):  # goggles, a fin and little wings
    m.box((-6, 0, 153), (42, 6, 24), ACCENT, rot=(0, -16, 0), taper=(0.45, 0.7), bevel=2)
    for s in SIDES:
        m.box((-32, s * 26, 74), (30, 40, 5), PAINT_LIGHT, rot=(s * 24, 0, s * 26), taper=(0.8, 0.9), bevel=1.5)
        m.cyl((-36, s * 14, 48), 8, 18, STEEL, "x")
        m.cyl((-46, s * 14, 48), 6, 3, CYAN, "x", bevel=0)
        m.ring((28, s * 12.5, 122), 11, 3, 6, STEEL, "x", seg=14)


@model(ground=False)
def Char_Tallow(m):  # a stove pipe hat and a glowing grate
    m.cyl((-6, 0, 156), 12, 30, DARK)
    m.ring((-6, 0, 170), 15, 4, 6, STEEL)
    m.cyl((-6, 0, 173), 10, 4, HOT, bevel=0)
    for z in (38, 45):
        m.box((25, 0, z), (4, 34, 3), HOT, bevel=0.6)
    for s in SIDES:
        m.cyl((-34, s * 13, 62), 10, 42, BRASS)
        m.ball((-34, s * 13, 84), 20, BRASS, seg=12, rings=8)


@model(ground=False)
def Char_Hoarder(m):  # a tower of junk on the back
    m.box((-44, 0, 72), (30, 58, 48), WOOD, bevel=3)
    for z in (56, 72, 88):
        m.box((-60, 0, z), (3, 60, 9), WOOD, bevel=1)
    m.gear((-44, -14, 104), 17, 7, BRASS, (70, 0, 20), teeth=9)
    m.cyl((-46, 15, 108), 9, 32, STEEL, (14, -12, 0))
    m.box((-42, 2, 100), (18, 14, 16), RUST, rot=(10, 24, 30))
    m.pipe([(-36, 24, 96), (-34, 30, 122), (-22, 28, 130)], 3, STEEL)
    m.lathe((-2, 0, 144), [(27, 0), (24, 3), (18, 6), (16, 18), (1, 20)], WOOD, seg=14)      # an old pot for a hat


@model(ground=False)
def Char_Fuse(m):  # it is on fire
    m.cyl((0, 0, 147), 15, 8, STEEL)
    m.pipe([(0, 0, 150), (2, 1, 162), (-4, 3, 172)], 2.6, WOOD, seg=6)
    m.ball((-5, 3, 176), 13, HOT, seg=8, rings=6)
    stick = Mat((0.62, 0.05, 0.03), wear=1.2)
    for i in range(3):
        m.cyl((-35, -13 + 13 * i, 62), 7, 40, stick)
        m.cyl((-35, -13 + 13 * i, 85), 1.5, 8, WOOD, seg=5, bevel=0)
    for z in (52, 74):
        m.box((-35, 0, z), (17, 44, 5), DARK, bevel=1)


@model(ground=False)
def Char_LoneGear(m):  # one huge gear, and one eye
    m.gear((-36, 0, 80), 46, 9, STEEL, "x", teeth=12)
    m.ring((-41, 0, 80), 30, 4, 5, ACCENT, "x", seg=18)
    m.cyl((27, 0, 122), 16, 7, DARK, "x", seg=18)
    m.cyl((31, 0, 122), 11, 4, CYAN, "x", seg=18, bevel=1)
    m.box((4, 0, 145), (40, 56, 6), PAINT_DARK, rot=(0, 6, 0), bevel=2)


@model(ground=False)
def Char_Magpie(m):  # a beak and tail feathers
    m.lathe((26, 0, 110), [(10, 0), (8, 10), (4, 22), (0.5, 34)], BRASS, (0, 104, 0), seg=8)
    for i in range(5):
        m.push((-26, 0, 50), (0, 0, -36 + 18 * i))
        m.box((-26, 0, 6), (52, 13, 3), PAINT_DARK if i % 2 else ACCENT, rot=(0, 26, 0), bevel=1)
        m.pop()
    for i in range(3):
        m.box((-6 - 9 * i, 0, 152 - 2 * i), (6, 5, 24), PAINT_DARK, rot=(0, -28 - 12 * i, 0), taper=(0.4, 0.5), bevel=1)
    m.cyl((14, -20, 60), 6, 3, BRASS, "x", seg=12)


# ------------------------------------------------------------------ weapons: grip at the origin, pointing forwards


def grip(m, x=-8, mat=DARK):
    m.box((x, 0, -11), (7.5, 6.5, 16), mat, rot=(0, 14, 0), bevel=1.6)


@model(ground=False)
def Gun_Rifle(m):
    grip(m)
    m.box((0, 0, 1), (32, 9, 12), STEEL, bevel=2)
    m.box((-19, 0, -1), (12, 7, 9), WOOD, taper=(1, 0.8), bevel=1.5)
    m.cyl((25, 0, 2), 3.6, 26, DARK, "x", seg=10)
    m.ring((37, 0, 2), 5.2, 2.4, 5, STEEL, "x", seg=10)
    m.box((4, 0, 8.5), (20, 5, 4), PAINT, bevel=1)
    m.cyl((8, 0, -9), 6.5, 6, BRASS, "y", seg=12)
    m.bolts([(x, s * 4.7, 2) for x in (-8, 4) for s in SIDES], 1.6, BRASS, "y")
    m.box((14, 0, 10.5), (2.5, 2, 4), DARK, bevel=0.4)


@model(ground=False)
def Gun_Smg(m):
    grip(m)
    m.box((0, 0, 1), (29, 10, 13), PAINT, bevel=2.4)
    m.box((0, 0, 9), (25, 8, 4), DARK, bevel=1)
    m.box((8, 0, -12), (8, 6.5, 22), STEEL, rot=(0, -10, 0), bevel=1.5)
    m.cyl((20, 0, 2), 3, 14, DARK, "x", seg=10)
    m.box((27, 0, 2), (5, 11, 5), STEEL, bevel=1)
    for i in range(4):
        m.box((-6 + 4 * i, 0, 11.5), (2, 6, 1.4), PALE, bevel=0.3)
    m.box((-17, 0, 2), (7, 4, 4), STEEL, bevel=1)


@model(ground=False)
def Gun_Shotgun(m):
    grip(m, -10, WOOD)
    m.box((-6, 0, 0), (26, 12, 12), STEEL, bevel=2.4)
    m.box((-23, 0, -4), (18, 8, 11), WOOD, rot=(0, -12, 0), bevel=2)
    for s in SIDES:
        m.cyl((23, s * 4.8, 3), 5, 38, DARK, "x", seg=12)
        m.ring((41, s * 4.8, 3), 6, 2.2, 4, STEEL, "x", seg=12)
    m.box((20, 0, -4), (20, 13, 7), PAINT, bevel=2)
    m.box((2, 0, 7), (8, 4, 3), BRASS, bevel=0.6)


@model(ground=False)
def Gun_Sniper(m):
    grip(m)
    m.box((-2, 0, 0), (36, 8, 11), DARK, bevel=2)
    m.box((-24, 0, -2), (14, 6, 12), STEEL, bevel=1.6)
    for s in SIDES:
        m.box((34, s * 3.6, 2), (56, 2.4, 6), STEEL, bevel=0.6)
        for i in range(5):
            m.box((14 + 10 * i, s * 5.2, 2), (3.6, 3, 8), PAINT_DARK, bevel=0.6)
    m.box((34, 0, 2), (56, 2.6, 2.6), Mat((1, 1, 1), paint=1, glow=0.8), bevel=0)
    m.cyl((2, 0, 13), 4, 22, DARK, "x", seg=12)
    m.cyl((13.5, 0, 13), 5, 4, STEEL, "x", seg=12)
    m.cyl((16, 0, 13), 3.6, 1.5, CYAN, "x", seg=12, bevel=0)
    m.box((2, 0, 7.5), (6, 4, 4), STEEL, bevel=0.6)


@model(ground=False)
def Gun_Launcher(m):  # a kettle with ambitions
    grip(m)
    m.ball((-2, 0, 4), (34, 31, 30), PAINT, seg=16, rings=10)
    m.ring((-2, 0, 0), 16.4, 3, 4, DARK, seg=16)
    m.cyl((-2, 0, 19), 7, 4, STEEL)
    m.ball((-2, 0, 23), 6, BRASS, seg=8, rings=6)
    m.pipe([(-14, 0, 16), (-10, 0, 31), (6, 0, 31), (10, 0, 16)], 1.8, DARK, seg=6)
    m.lathe((10, 0, 4), [(9, 0), (8, 10), (9.5, 22), (12, 28), (8, 28), (6, 16)], STEEL, "x", seg=14)
    m.pipe([(-16, 8, 0), (-22, 8, 6), (-22, 8, 14)], 1.6, BRASS, seg=6)


@model(ground=False)
def Gun_Welder(m):
    grip(m)
    m.box((-2, 0, 1), (28, 12, 14), DARK, bevel=2.4)
    m.cyl((-4, 0, 11), 5.5, 22, PAINT, "x", seg=12)
    for x in (-13, 5):
        m.ring((x, 0, 11), 6.6, 2, 3, BRASS, "x", seg=12)
    m.cyl((16, 0, 2), 6, 10, STEEL, "x")
    for i in range(3):
        a = 2 * pi * i / 3 + pi / 2
        m.push((20, 0, 2), (math.degrees(a), 0, 0))
        m.pipe([(0, 0, 5), (6, 0, 7), (13, 0, 2.6)], 1.3, BRASS, seg=6)
        m.pop()
    m.ball((29, 0, 2), 6, Mat((1, 1, 1), paint=1, glow=1), seg=10, rings=7)
    m.pipe([(-15, 4, 6), (-20, 8, 0), (-10, 9, -6), (0, 6, -5)], 1.4, RUBBER, seg=6)


@model(ground=False)
def Gun_Saw(m):
    grip(m, -12)
    m.box((-6, 0, -2), (30, 9, 11), HAZARD, bevel=2.2)
    m.cyl((-12, 0, 5), 7, 10, STEEL, seg=12)
    for s in SIDES:
        m.box((14, s * 5, 0), (24, 2.4, 5), STEEL, bevel=0.6)
    m.box((18, 0, -5), (8, 11, 3), DARK, bevel=0.8)
    m.pipe([(-20, 0, 2), (-26, 0, -4), (-20, 0, -16)], 1.8, DARK, seg=6)


@model(ground=False)
def SawBlade(m):  # radius 16, flat
    m.star((0, 0, 0), 16, 1.4, PALE, points=14, inner=0.8)
    m.cyl((0, 0, 0), 9.5, 2.2, PAINT_DARK, seg=14, bevel=0.3)
    m.cyl((0, 0, 0), 3.2, 4, BRASS, seg=6, bevel=0.4)


@model(ground=False)
def Gun_Flame(m):
    grip(m)
    m.box((0, 0, 1), (26, 9, 10), STEEL, bevel=2)
    m.cyl((-4, 0, -11), 7.5, 26, PAINT, "x", seg=14)
    m.ball((9, 0, -11), 15, PAINT, seg=14, rings=8)
    m.ring((-10, 0, -11), 8.4, 2, 3, DARK, "x", seg=14)
    m.lathe((12, 0, 2), [(4, 0), (4.5, 12), (8, 18), (9, 26), (6, 26), (5, 18)], DARK, "x", seg=12)
    m.pipe([(-14, 0, -6), (-19, 0, 0), (-12, 0, 4)], 1.8, BRASS, seg=6)
    m.cyl((34, 0, 2), 5, 2, HOT, "x", seg=12, bevel=0)
    m.cyl((28, 0, -7), 1.6, 12, BRASS, "x", seg=6)
    m.cyl((4, 0, 8), 5, 3, WHITE, seg=12)


@model(ground=False)
def Gun_Fist(m):  # the housing the fist shoots out of
    m.cyl((-8, 0, 0), 10, 24, STEEL, "x", seg=14)
    m.ring((3, 0, 0), 12, 4, 6, HAZARD, "x", seg=14)
    m.cyl((-21, 0, 0), 7, 6, DARK, "x", seg=12)
    m.cyl((-8, 0, 12), 4.5, 20, PAINT_DARK, "x", seg=10)
    m.pipe([(-18, 0, 12), (-24, 0, 8), (-22, 0, 0)], 1.8, BRASS, seg=6)


@model(ground=False)
def FistHead(m):  # knuckles forward
    m.box((0, 0, 0), (22, 27, 24), PAINT, bevel=4)
    for i in range(4):
        m.box((13, -10 + 6.6 * i, 4), (9, 6, 13), PAINT_LIGHT, bevel=2)
    m.box((4, -15, -5), (17, 7, 9), PAINT_DARK, rot=(0, 0, 16), bevel=2.4)
    m.ring((-12, 0, 0), 11, 4, 5, DARK, "x", seg=12)
    m.bolts([(0, y, 12.5) for y in (-7, 7)], 2.2, STEEL)


@model(ground=False)
def Gun_Needle(m):
    grip(m)
    m.box((-2, 0, 0), (25, 13, 11), PAINT_DARK, bevel=2.4)
    for i in range(3):
        y = -5 + 5 * i
        m.cyl((21, y, 2 + (1 - abs(i - 1)) * 3), 1.9, 24, PALE, "x", seg=8)
        m.cyl((34, y, 2 + (1 - abs(i - 1)) * 3), 1.1, 6, Mat((1, 1, 1), paint=1, glow=1), "x", seg=6, bevel=0)
        m.cyl((-6, y, 9), 2.4, 14, Mat((1, 1, 1), paint=1, glow=0.4), "x", seg=8)
    m.ring((14, 0, 3), 9, 2.4, 5, BRASS, "x", seg=12)
    m.ball((-17, 0, 2), 9, BRASS, seg=10, rings=7)


# ------------------------------------------------------------------ shots, pickups and debris


@model(ground=False)
def Shell(m):  # what the kettle and mortars throw, 34 long
    m.ball((0, 0, 0), 30, PAINT, seg=14, rings=9)
    m.ring((0, 0, 0), 15.6, 3, 5, DARK, "x", seg=14)
    m.cyl((-15, 0, 0), 5, 7, STEEL, "x")
    m.cyl((-19, 0, 0), 3.5, 3, HOT, "x", bevel=0)
    for i in range(4):
        m.box((-14, 0, 0), (12, 30, 1.6), STEEL, rot=(45 + 90 * i, 0, 0), bevel=0.3)


@model(ground=False)
def BoltDrop(m):
    b = Mat((0.95, 0.46, 0.05), glow=0.28, metal=0.5, wear=1.25)
    m.cyl((0, 0, 9), 14, 9, b, seg=6, bevel=1.6)
    m.cyl((0, 0, 14), 7.5, 3, b, seg=10, bevel=0.8)
    m.cyl((0, 0, -6), 6, 24, b, seg=8, bevel=1)
    for z in (-12, -5):
        m.ring((0, 0, z), 7.4, 2, 2.2, b, seg=8)


@model(ground=False)
def RepairKit(m):
    m.box((0, 0, 14), (44, 36, 28), WHITE, bevel=4)
    m.box((0, 0, 17), (46, 38, 3), STEEL, bevel=0.6)
    m.pipe([(0, -10, 28), (0, -9, 35), (0, 9, 35), (0, 10, 28)], 2, DARK, seg=6)
    for x in (-22.5, 22.5):
        m.box((x, 0, 13), (2.5, 17, 6), GREEN, bevel=0.5)
        m.box((x, 0, 13), (2.5, 6, 17), GREEN, bevel=0.5)
    m.box((0, 0, 28.6), (18, 6, 2.5), GREEN, bevel=0.5)
    m.box((0, 0, 28.6), (6, 18, 2.5), GREEN, bevel=0.5)


@model(ground=False)
def ChunkGear(m):
    m.gear((0, 0, 0), 10, 5, PAINT, teeth=7, depth=0.28)


@model(ground=False)
def ChunkPlate(m):
    m.box((0, 0, 0), (20, 14, 3), PAINT, rot=(0, 0, 10), bevel=0.8)
    m.box((8, 3, 2), (8, 7, 3), PAINT_DARK, rot=(0, 28, 0), bevel=0.6)
    m.bolts([(-6, -3, 2), (-6, 3, 2)], 1.6, STEEL)


@model(ground=False)
def ChunkSpring(m):
    pts = [(6 * cos(a * 1.05), 6 * sin(a * 1.05), -9 + a * 1.1) for a in range(17)]
    m.pipe(pts[::2], 1.5, STEEL, seg=4)


# ------------------------------------------------------------------ the yard


@model()
def WallPanel(m):  # 440 long along y, 190 tall, front faces -x
    m.box((0, 0, 86), (54, 438, 172), Mat((0.30, 0.105, 0.035), wear=1.6), bevel=5)
    for i in range(11):
        m.box((-28, -200 + 40 * i, 92), (8, 18, 134), Mat((0.36, 0.125, 0.04), wear=1.5), bevel=3)
    m.box((-28, 0, 18), (14, 440, 32), STEEL, bevel=4)
    for i in range(11):
        m.box((-36, -200 + 40 * i, 18), (4, 20, 30), HAZARD if i % 2 else DARK, rot=(26, 0, 0), bevel=0.8)
    m.box((-6, 0, 176), (60, 440, 14), STEEL, bevel=3)
    for y in (-214, 214):
        m.box((-16, y, 100), (44, 22, 200), DARK, bevel=5)
        m.bolts([(-39, y, z) for z in (50, 110, 170)], 5, STEEL, "x")
    m.box((-34, 0, 186), (8, 420, 6), Mat((1.0, 0.50, 0.06), glow=1), bevel=0)


@model()
def LampTower(m):
    m.cyl((0, 0, 24), 104, 48, STEEL, seg=16)
    m.lathe((0, 0, 48), [(80, 0), (62, 40), (52, 280), (60, 300)], RUST, seg=14)
    for z in (110, 200, 290):
        m.ring((0, 0, z), 70 - z * 0.03, 12, 14, DARK, seg=14)
    m.cyl((0, 0, 360), 82, 26, STEEL, seg=16)
    m.ball((0, 0, 424), 112, Mat((1.0, 0.62, 0.20), glow=1), seg=18, rings=12)
    for i in range(6):
        a = 2 * pi * i / 6
        m.pipe([(72 * cos(a), 72 * sin(a), 366), (74 * cos(a), 74 * sin(a), 424), (34 * cos(a), 34 * sin(a), 490)], 6, DARK, seg=6)
    m.lathe((0, 0, 484), [(76, 0), (70, 8), (22, 30), (6, 46)], DARK, seg=14)


@model()
def Car(m):  # a dead car, about 420 long
    m.box((0, 0, 70), (420, 176, 62), PAINT, bevel=16)
    m.box((-20, 0, 124), (214, 156, 56), PAINT, taper=(0.66, 0.84), bevel=12)
    m.box((-20, 0, 124), (190, 162, 38), BLACK, taper=(0.72, 0.84), bevel=4)
    m.box((160, 0, 100), (110, 150, 6), PAINT_DARK, rot=(0, -9, 0), bevel=2)
    for s in SIDES:
        m.cyl((206, s * 58, 74), 19, 12, STEEL, "x")
        m.box((-208, s * 62, 78), (8, 30, 16), Mat((0.3, 0.02, 0.02)), bevel=2)
        m.cyl((130, s * 84, 36), 38, 26, RUBBER, "y", seg=16)
        m.cyl((130, s * 90, 36), 18, 24, STEEL, "y")
        m.cyl((-126, s * 84, 34), 24, 22, RUST, "y")
    m.box((214, 0, 48), (14, 170, 18), STEEL, rot=(4, 0, 0), bevel=4)
    m.box((206, 0, 74), (8, 74, 22), DARK, bevel=2)


@model()
def Container(m):  # 600 x 240 x 250
    m.box((0, 0, 125), (590, 232, 242), PAINT_DARK, bevel=6)
    for i in range(14):
        for s in SIDES:
            m.box((-266 + 41 * i, s * 118, 125), (20, 8, 206), PAINT, bevel=3)
    for x in (-294, 294):
        for s in SIDES:
            m.box((x, s * 116, 125), (16, 14, 250), PAINT, bevel=3)
    for z in (6, 244):
        for s in SIDES:
            m.box((0, s * 116, z), (600, 14, 14), PAINT, bevel=3)
    for s in SIDES:
        m.box((300, s * 56, 125), (8, 104, 220), PAINT, bevel=3)
        m.cyl((307, s * 24, 125), 4, 210, STEEL, seg=6)


@model()
def Barrel(m):  # radius 30, height 90
    m.lathe((0, 0, 0), [(28, 0), (30, 3), (30, 87), (28, 90), (25, 86)], PAINT, seg=16)
    for z in (30, 60):
        m.ring((0, 0, z), 32, 4, 5, PAINT_DARK, seg=16)
    m.cyl((12, 6, 88), 5, 5, STEEL, seg=8)


@model()
def Tyres(m):
    rng = m.rng
    for i in range(4):
        m.push((rng.uniform(-8, 8), rng.uniform(-8, 8), 20 + 38 * i), (rng.uniform(-3, 3), rng.uniform(-3, 3), 40 * i))
        m.lathe((0, 0, 0), [(34, -17), (54, -18), (62, -10), (62, 10), (54, 18), (34, 17), (34, -16)], RUBBER, seg=18)
        m.pop()


@model()
def Crane(m):  # a tower crane on the skyline, 1500 tall
    for x in (-50, 50):
        for y in (-50, 50):
            m.box((x, y, 620), (16, 16, 1240), HAZARD, bevel=2)
    for i in range(12):
        z = 50 + 100 * i
        for s in SIDES:
            m.box((s * 50, 0, z + 50), (8, 138, 9), HAZARD, rot=(45 if i % 2 else -45, 0, 0), bevel=1)
            m.box((0, s * 50, z + 50), (138, 8, 9), HAZARD, rot=(0, 45 if i % 2 else -45, 0), bevel=1)
    m.box((0, 0, 1270), (170, 150, 90), RUST, bevel=8)
    m.box((88, 0, 1280), (6, 110, 44), Mat((1.0, 0.7, 0.3), glow=0.5), bevel=1)
    for y in (-34, 34):
        m.box((330, y, 1340), (1060, 12, 14), HAZARD, bevel=2)
    m.box((330, 0, 1400), (1060, 12, 14), HAZARD, bevel=2)
    for i in range(18):
        m.box((-170 + 58 * i, 0, 1370), (8, 76, 8), HAZARD, rot=(0, 40 if i % 2 else -40, 0), bevel=1)
    m.box((-230, 0, 1310), (120, 120, 90), STEEL, bevel=6)
    m.cyl((760, 0, 1120), 4, 430, DARK, seg=5, bevel=0)
    m.cyl((760, 0, 890), 90, 34, STEEL, seg=18)


@model()
def Bale(m):  # crushed scrap, 200 a side
    m.box((0, 0, 98), (176, 176, 176), RUST_DARK, bevel=4)
    rng, looks = m.rng, (RUST, STEEL, PAINT, PAINT_DARK, DARK, PALE)
    for i in range(46):
        side = i % 5
        a, b = rng.uniform(-76, 76), rng.uniform(-76, 76)
        size = (rng.uniform(12, 24), rng.uniform(30, 86), rng.uniform(20, 60))
        tilt = (rng.uniform(-40, 40), rng.uniform(-9, 9), rng.uniform(-9, 9))
        if side == 4:
            m.box((a, b, 188), (size[1], size[2], size[0]), rng.choice(looks), rot=(tilt[1], tilt[2], tilt[0]), bevel=3)
        else:
            m.push((0, 0, 98), (0, 0, 90 * side))
            m.box((90, a, b), size, rng.choice(looks), rot=tilt, bevel=3)
            m.pop()
    for y in (-46, 46):
        m.box((0, y, 98), (204, 6, 204), DARK, bevel=1)


@model()
def Heap(m):  # a hill of junk, about 700 across
    m.lathe((0, 0, -20), [(360, 0), (300, 50), (200, 130), (90, 200), (10, 226)], RUST_DARK, seg=14)
    rng, looks = m.rng, (RUST, STEEL, PAINT, PAINT_DARK, DARK, PALE, RUST, WOOD)
    for i in range(90):
        a, t = rng.uniform(0, 2 * pi), rng.random()
        r = 350 * (1 - t) + 10
        z = 205 * t ** 0.85
        rot = (rng.uniform(-60, 60), rng.uniform(-60, 60), rng.uniform(0, 360))
        at = (r * cos(a), r * sin(a), z)
        kind, look = rng.random(), rng.choice(looks)
        if kind < 0.55:
            m.box(at, (rng.uniform(30, 130), rng.uniform(20, 90), rng.uniform(10, 40)), look, rot=rot, bevel=3)
        elif kind < 0.75:
            m.cyl(at, rng.uniform(8, 26), rng.uniform(60, 170), look, rot, seg=10)
        elif kind < 0.88:
            m.gear(at, rng.uniform(28, 60), 14, look, rot, teeth=9)
        else:
            m.lathe(at, [(24, -13), (40, -14), (46, -6), (46, 6), (40, 14), (24, 13)], RUBBER, rot, seg=14)


@model()
def Smokestack(m):  # 1300 tall
    m.box((0, 0, 110), (420, 320, 220), RUST_DARK, bevel=10)
    m.lathe((0, 0, 200), [(130, 0), (105, 300), (88, 1000), (100, 1030), (100, 1080), (70, 1080)], RUST, seg=16)
    for z in (420, 760, 1120):
        m.ring((0, 0, z), 128 - z * 0.022, 20, 24, HAZARD if z == 1120 else DARK, seg=16)
    for i in range(4):
        m.box((212, -110 + 73 * i, 140), (6, 40, 50), Mat((1.0, 0.45, 0.10), glow=0.7), bevel=1)


# ------------------------------------------------------------------ small models for the shop's pictures


def picture(fn):
    return model(ground=False, ao=0.6)(fn)


@picture
def Stat_MaxHP(m):
    h = Mat((0.95, 0.10, 0.05), wear=1.2)
    m.push(rot="x")
    m.box((0, 0, 0), (40, 40, 18), h, rot=(0, 0, 45), bevel=4)
    for s in SIDES:
        m.cyl((-14, s * 14, 0), 20, 18, h, seg=20, bevel=4)
    m.pop()
    m.bolts([(10, s * 14, 14) for s in SIDES], 3, STEEL, "x")


@picture
def Stat_Regen(m):
    m.ring((0, 0, 0), 32, 9, 12, STEEL, "x", seg=20)
    m.box((4, 0, 0), (12, 40, 13), Mat((0.1, 0.8, 0.25), wear=1.2))
    m.box((4, 0, 0), (12, 13, 40), Mat((0.1, 0.8, 0.25), wear=1.2))


@picture
def Stat_LifeSteal(m):
    red = Mat((0.80, 0.03, 0.05), wear=1.3)
    m.lathe((0, 0, -12), [(1, -20), (13, -17), (21, -7), (22, 3), (17, 14), (8, 28), (1, 42)], red, seg=18)
    m.box((19, -8, -12), (5, 5, 14), Mat((1, 0.6, 0.6)), rot=(12, 0, 0), bevel=1.5)
    m.push((16, 0, -14), (0, 0, 0))
    m.box((6, 10, 0), (5, 14, 5), WHITE, bevel=1)
    m.box((6, 10, 0), (5, 5, 14), WHITE, bevel=1)
    m.pop()


@picture
def Stat_Damage(m):
    m.push(rot=(20, 0, 0))
    m.cyl((0, 0, -10), 5, 60, WOOD)
    m.box((0, 0, 24), (24, 54, 24), STEEL, bevel=5)
    m.box((0, 0, 24), (26, 12, 26), HAZARD, bevel=2)
    m.pop()


@picture
def Stat_AttackSpeed(m):
    m.poly((0, 0, 0), [(6, 40), (-22, -4), (-4, -4), (-12, -40), (22, 8), (4, 8), (18, 40)], 14, Mat((1.0, 0.58, 0.04), wear=1.2), bevel=2.5)


@picture
def Stat_CritChance(m):
    m.ring((0, 0, 0), 30, 6, 8, Mat((0.9, 0.1, 0.05), wear=1.2), "x", seg=24)
    m.ball((3, 0, 0), 14, HOT)
    for i in range(4):
        m.push(rot=(90 * i, 0, 0))
        m.box((0, 0, 30), (8, 6, 20), PALE, bevel=1)
        m.pop()


@picture
def Stat_Range(m):
    m.push(rot=(0, 0, 40))
    m.cyl((-10, 0, 0), 13, 34, BRASS, "x")
    m.cyl((18, 0, 0), 17, 30, STEEL, "x")
    m.ring((33, 0, 0), 20, 5, 6, DARK, "x")
    m.cyl((33, 0, 0), 14, 4, CYAN, "x", bevel=0)
    m.pop()


@picture
def Stat_Armor(m):
    shield = [(-26, 26), (0, 34), (26, 26), (25, -4), (16, -22), (0, -36), (-16, -22), (-25, -4)]
    m.poly((0, 0, 0), shield, 10, STEEL, bevel=3)
    m.poly((5, 0, 0), [(y * 0.74, z * 0.74) for y, z in shield], 8, Mat((0.08, 0.30, 0.75), wear=1.4), bevel=2.5)
    m.bolts([(6, y, z) for y, z in ((-22, 21), (22, 21), (0, -31))], 2.6, PALE, "x")


@picture
def Stat_Dodge(m):
    t = Mat((0.15, 0.7, 0.75), wear=1.2)
    for i in range(3):
        m.push((0, 20 - 20 * i, 0), scale=1 - 0.12 * i)
        m.box((0, -7, 9), (10, 11, 36), t, rot=(-42, 0, 0), bevel=2)
        m.box((0, -7, -9), (10, 11, 36), t, rot=(42, 0, 0), bevel=2)
        m.pop()


@picture
def Stat_Speed(m):
    m.push(rot=(0, 0, 60))
    m.box((0, 0, 4), (24, 24, 40), RUST, bevel=4)
    m.box((12, 0, -16), (52, 26, 18), RUST, bevel=5)
    m.box((10, 0, -28), (58, 30, 7), DARK, bevel=2)
    m.cyl((-20, 0, 6), 7, 24, STEEL, (0, -60, 0))
    m.cone((-34, 0, 14), 8, 22, HOT, (0, -60, 0))
    m.pop()


@picture
def Stat_Magnet(m):
    r = Mat((0.85, 0.06, 0.04), wear=1.2)
    for i in range(7):
        a = pi * i / 6
        m.box((0, 22 * cos(a), -4 - 22 * sin(a)), (14, 13, 16), r, rot=(math.degrees(-a), 0, 0), bevel=1)
    for s in SIDES:
        m.box((0, s * 22, 8), (14, 14, 22), r, bevel=1.5)
        m.box((0, s * 22, 26), (14, 14, 14), PALE, bevel=1.5)


@picture
def Stat_Luck(m):
    g = Mat((0.15, 0.65, 0.12), wear=1.2)
    for i in range(4):
        m.push(rot=(45 + 90 * i, 0, 0))
        m.gear((0, 0, 19), 17, 9, g, "x", teeth=8)
        m.pop()
    m.pipe([(-2, 0, 0), (-2, 6, -24), (-2, 12, -40)], 3, BRASS)


@picture
def Stat_Salvage(m):
    b = Mat((0.95, 0.50, 0.06), metal=0.5, wear=1.25)
    for i, (y, z) in enumerate(((-15, -22), (13, -22), (-13, -10), (15, -9), (-14, 3), (13, 4), (0, 18))):
        m.cyl((i % 3, y, z), 17, 10, b, (6 * (i % 2), 8, 20 * i), seg=6, bevel=2)


@picture
def Stat_Thorns(m):
    m.ball((0, 0, 0), 38, DARK)
    for i in range(14):
        z = 1 - 2 * (i + 0.5) / 14
        a = i * 2.39996
        d = Vector((math.sqrt(1 - z * z) * cos(a), math.sqrt(1 - z * z) * sin(a), z))
        m.cone(d * 26, 6, 24, PALE, d.to_track_quat("Z", "Y").to_matrix().to_4x4(), seg=6)


@picture
def Stat_Volatile(m):
    m.ball((0, 0, -5), 48, DARK, seg=18, rings=12)
    m.cyl((4, 6, 20), 9, 9, STEEL, (-14, 10, 0))
    m.pipe([(4, 7, 24), (5, 12, 33), (4, 20, 36)], 2.4, WOOD, seg=6)
    m.star((4, 23, 37), 11, 6, HOT, "x", points=8, inner=0.5)


@picture
def Stat_Pierce(m):
    m.box((0, 0, 0), (10, 10, 58), STEEL, rot=(0, 0, 0), bevel=2)
    m.push(rot=(-50, 0, 0))
    m.cyl((0, 0, -4), 5, 76, BRASS)
    m.cone((0, 0, 42), 12, 22, PALE, seg=8)
    m.pop()


@picture
def Stat_ExtraLives(m):
    g = Mat((0.12, 0.9, 0.25), glow=0.7, wear=1)
    m.box((0, 0, -4), (30, 40, 54), DARK, bevel=5)
    m.box((0, 0, 26), (16, 18, 9), PALE, bevel=2)
    for i in range(3):
        m.box((14, 0, -20 + 15 * i), (6, 30, 9), g, bevel=1.5)

# ------------------------------------------------------------------ more weapons


@model(ground=False)
def Gun_Revolver(m):
    grip(m, -9, WOOD)
    m.box((-1, 0, 3), (20, 8, 13), STEEL, bevel=2)
    m.cyl((3, 0, 3), 8, 14, BRASS, "x", seg=12)
    for i in range(6):
        a = pi * i / 3
        m.cyl((10.5, 5 * cos(a), 3 + 5 * sin(a)), 1.7, 1.5, BLACK, "x", seg=8, bevel=0)
    m.cyl((23, 0, 6), 3.8, 28, PAINT, "x", seg=8)
    m.box((23, 0, 0.5), (24, 4, 4), DARK, bevel=1)
    m.box((34, 0, 11), (4, 1.6, 4), BRASS, bevel=0.4)
    m.box((-12, 0, 11), (5, 3, 7), DARK, rot=(0, -30, 0), bevel=0.8)


@model(ground=False)
def Gun_Minigun(m):
    grip(m, -12)
    m.box((-6, 0, 1), (28, 15, 17), PAINT, bevel=3)
    m.cyl((11, 0, 1), 11, 8, STEEL, "x", seg=14)
    for i in range(6):
        a = pi * i / 3
        m.cyl((31, 6.5 * cos(a), 1 + 6.5 * sin(a)), 2.2, 38, DARK, "x", seg=8, bevel=0)
    for x in (28, 47):
        m.ring((x, 0, 1), 10.5, 3, 3, STEEL, "x", seg=14)
    m.cyl((-4, 13, -6), 9, 13, HAZARD, "y", seg=14)
    m.pipe([(-2, 12, 2), (6, 9, 8), (4, 5, 9)], 2.4, BRASS, seg=6)
    m.pipe([(-14, 0, 9), (-10, 0, 17), (4, 0, 17), (8, 0, 10)], 1.8, DARK, seg=6)


@model(ground=False)
def Gun_Laser(m):  # a shop scanner that got promoted
    m.box((-6, 0, -12), (9, 8, 22), DARK, rot=(0, 16, 0), bevel=2)
    m.box((3, 0, 3), (34, 15, 14), WHITE, taper=(0.86, 0.8), bevel=3)
    m.box((22, 0, 3), (8, 17, 12), DARK, bevel=2)
    m.box((26.5, 0, 3), (2, 13, 4), RED, bevel=0)
    m.cyl((36, 0, 3), 2.6, 18, STEEL, "x", seg=8)
    m.ball((45, 0, 3), 6, RED, seg=8, rings=6)
    m.box((-4, 0, 11), (12, 8, 2), CYAN, bevel=0)
    for i in range(5):
        m.box((4 + 3 * i, 0, 10.6), (1 + i % 2, 9, 1), BLACK, bevel=0)


@model(ground=False)
def Gun_Cooler(m):  # a freezer box with a nozzle
    grip(m, -14)
    m.box((-4, 0, 3), (28, 19, 18), WHITE, bevel=2.5)
    m.box((-4, 0, 13.5), (30, 21, 4), PAINT, bevel=1.4)
    m.box((11, 0, 3), (2, 13, 10), PAINT_DARK, bevel=0.6)
    m.lathe((12, 0, 3), [(5, 0), (5, 12), (10, 24), (8, 25)], STEEL, "x", seg=14)
    m.cyl((36, 0, 3), 7.5, 2, CYAN, "x", seg=14, bevel=0)
    for i, z in enumerate((5, 8, 4, 7)):
        m.cone((14 + 5 * i, 0, -5 - z / 2), 1.8, z, Mat((0.55, 0.9, 1.0), glow=0.4), (180, 0, 0), seg=5)
    m.pipe([(-16, 8, 6), (-22, 8, 0), (-14, 6, -7)], 1.8, STEEL, seg=6)


@model(ground=False)
def Gun_Bow(m):  # two bent rods and a curtain ring
    grip(m, -2, WOOD)
    m.box((4, 0, 1), (38, 5, 5), WOOD, bevel=1.2)
    for s in SIDES:
        m.pipe([(18, 0, 1), (19, s * 14, 1), (12, s * 28, 1), (-1, s * 37, 1)], 2.4, BRASS, seg=8)
        m.ball((-1, s * 38, 1), 7, PAINT, seg=10, rings=7)
        m.pipe([(-1, s * 37, 1), (-13, 0, 3)], 0.6, WHITE, seg=4)
        m.ring((8, s * 31, 1), 4.5, 1.2, 1.6, STEEL, "y", seg=10)
    m.cyl((12, 0, 5), 1.2, 52, PALE, "x", seg=6, bevel=0)
    m.cone((41, 0, 5), 3.5, 9, PAINT, "x", seg=6)
    for s in SIDES:
        m.box((-12, s * 2.4, 5), (8, 4, 0.8), RED, bevel=0)


@model(ground=False)
def Gun_Hubcap(m):  # the arm a hubcap spins on
    grip(m, -12)
    m.box((-6, 0, -1), (26, 10, 9), PAINT, bevel=2)
    m.box((12, 0, -3), (26, 6, 4), STEEL, bevel=1)
    m.cyl((20, 0, 0), 4, 7, BRASS, seg=10)
    m.pipe([(-10, 5, 2), (-2, 10, 2), (8, 6, -2)], 1.4, DARK, seg=6)
    m.lathe((-16, 0, 6), [(5, 0), (5, 6), (2, 9)], HAZARD, seg=10)


@model(ground=False)
def Hubcap(m):  # radius 16, flat
    m.lathe((0, 0, -1), [(15, -1), (16.5, 0), (16, 1.6), (12.5, 1.8), (11, 3.4), (6, 4.2), (4.5, 5.6), (0.5, 6)], PALE, seg=20)
    for i in range(7):
        a = 2 * pi * i / 7
        m.box((9.5 * cos(a), 9.5 * sin(a), 2.7), (6, 2.4, 1.6), DARK, rot=(0, 0, math.degrees(a)), bevel=0.3)
    m.cyl((0, 0, 5), 2.6, 1.6, PAINT, seg=6, bevel=0.3)


@model(ground=False)
def Gun_Rocket(m):  # three drainpipes and a grudge
    grip(m, -6)
    m.box((-2, 0, 0), (34, 8, 8), DARK, bevel=1.6)
    for y, z in ((-7.5, 6), (7.5, 6), (0, 18)):
        m.cyl((12, y, z), 7, 60, PAINT, "x", seg=14, bevel=0)
        m.ring((42, y, z), 8.2, 2.4, 5, HAZARD, "x", seg=14)
        m.cyl((41, y, z), 5, 5, BLACK, "x", seg=12, bevel=0)
        m.cone((43, y, z), 4.4, 9, RED, "x", seg=10)
        m.ring((-18, y, z), 8, 2, 5, STEEL, "x", seg=14)
    m.box((4, 0, 9), (7, 26, 26), STEEL, bevel=2)
    m.box((14, -16, 14), (9, 5, 7), DARK, bevel=1)
    m.cyl((19, -16, 14), 2.2, 2, CYAN, "x", seg=8, bevel=0)


# ------------------------------------------------------------------ hand weapons: held at the origin, pointing forwards


def handle(m, x0, x1, r, mat):
    m.cyl(((x0 + x1) / 2, 0, 0), r, x1 - x0, mat, "x", seg=10, bevel=0)
    m.cyl((x0, 0, 0), r * 1.35, 3, DARK, "x", seg=10)


@model(ground=False)
def Gun_Wrench(m):
    m.box((14, 0, 0), (54, 3.6, 8), STEEL, bevel=1.4)
    m.box((14, 0, 0), (40, 4.2, 3), PAINT, bevel=0.8)
    m.ring((-16, 0, 0), 9, 4, 4.6, STEEL, "y", seg=12)
    m.cyl((45, 0, 0), 13, 5, STEEL, "y", seg=8)
    m.box((56, 0, 9), (20, 5.4, 8), STEEL, rot=(0, -14, 0), bevel=1.4)
    m.box((56, 0, -9), (20, 5.4, 8), STEEL, rot=(0, 14, 0), bevel=1.4)
    m.cyl((43, 0, 0), 4.5, 7, BRASS, "y", seg=6)


@model(ground=False)
def Gun_Blade(m):  # a very large cleaver
    handle(m, -14, 14, 3.4, WOOD)
    m.bolts([(x, 0, 0) for x in (-6, 5)], 1.6, BRASS, "y")
    m.box((17, 0, 0), (5, 6, 12), BRASS, bevel=1)
    m.box((42, 0, -4), (48, 3, 27), STEEL, bevel=1.2)
    m.box((42, 0, -19), (48, 1.4, 5), PALE, bevel=0.4)
    m.box((42, 0, 7), (46, 3.8, 5), PAINT, bevel=0.8)
    m.cyl((59, 0, 4), 3, 4.4, BLACK, "y", seg=12, bevel=0)


@model(ground=False)
def Gun_Snips(m):
    for s in SIDES:
        m.pipe([(18, 0, 0), (2, s * 7, 0), (-14, s * 9, 0)], 3, PAINT, seg=8)
        m.push((20, 0, 0), (0, 0, s * 9))
        m.box((21, s * 3, s * 0.9), (44, 7, 1.8), STEEL, taper=(1, 0.8), bevel=0.5)
        m.cone((46, s * 3, s * 0.9), 3.4, 10, PALE, "x", seg=6)
        m.pop()
    m.cyl((20, 0, 0), 5, 7, BRASS, seg=10)
    m.cyl((8, 0, 0), 2.2, 13, STEEL, "y", seg=8)


@model(ground=False)
def Gun_Sledge(m):
    handle(m, -18, 54, 3.2, WOOD)
    m.box((56, 0, 0), (22, 19, 40), STEEL, bevel=3)
    m.box((56, 0, 0), (24, 21, 12), PAINT, bevel=2)
    for s in SIDES:
        m.box((56, 0, s * 21), (25, 22, 5), DARK, bevel=1.4)
    m.ring((36, 0, 0), 4.6, 1.4, 5, BRASS, "x", seg=10)


@model(ground=False)
def Gun_Chainsaw(m):
    grip(m, -14)
    m.box((-6, 0, 2), (30, 15, 18), PAINT, bevel=3)
    m.cyl((-8, 9, 2), 6.5, 4, STEEL, "y", seg=12)
    m.pipe([(-16, 0, 11), (-12, 0, 20), (4, 0, 20), (8, 0, 10)], 2, DARK, seg=6)
    m.cyl((-14, -9, 6), 3, 12, STEEL, (0, -60, 0), seg=8)
    m.box((34, 0, 1), (56, 2.4, 13), STEEL, bevel=0.8)
    m.cyl((62, 0, 1), 6.5, 2.4, STEEL, "y", seg=12, bevel=0)
    for i in range(10):
        for z in (-6.6, 8.6):
            m.box((12 + 5.4 * i, 0, z), (3.6, 4, 4), DARK, rot=(0, 25, 0), bevel=0.4)
    for a in (-60, -20, 20, 60):
        m.box((62 + 7.5 * cos(radians(a)), 0, 1 + 7.5 * sin(radians(a))), (3.6, 4, 4), DARK, rot=(0, -a, 0), bevel=0.4)


@model(ground=False)
def Gun_Prod(m):  # two jumper cable clamps on a pole
    handle(m, -16, 32, 3.4, RUBBER)
    m.box((34, 0, 0), (10, 24, 8), DARK, bevel=2)
    for s, c in ((-1, RED), (1, BLACK)):
        shell = Mat((0.7, 0.05, 0.03), wear=1.2) if s < 0 else DARK
        for z in SIDES:
            m.box((50, s * 9, z * 4), (26, 7, 3), BRASS, rot=(0, z * 8, 0), bevel=0.7)
            for i in range(3):
                m.cone((54 + 4 * i, s * 9, z * 2), 1.6, 3, PALE, (0, 0, 0) if z < 0 else (180, 0, 0), seg=4)
        m.cyl((40, s * 9, 0), 5.5, 9, shell, "x", seg=10)
        m.pipe([(34, s * 9, -3), (16, s * 10, -9), (-6, s * 4, -5)], 1.7, shell, seg=6)
    m.ball((62, 0, 0), 9, CYAN, seg=8, rings=6)


@model(ground=False)
def Gun_Poker(m):
    handle(m, -16, 6, 3.6, WOOD)
    m.ring((-19, 0, 0), 5, 1.6, 2, BRASS, "y", seg=10)
    m.cyl((26, 0, 0), 2.4, 42, DARK, "x", seg=8, bevel=0)
    m.cyl((56, 0, 0), 2.6, 20, HOT, "x", seg=8, bevel=0)
    m.cone((71, 0, 0), 3.4, 12, HOT, "x", seg=8)
    m.pipe([(54, 0, 0), (60, 0, 8), (67, 0, 9)], 2, HOT, seg=6)
    for x in (12, 18, 24):
        m.ball((x, 0, 0), 7, STEEL, seg=8, rings=6)


@model(ground=False)
def Gun_Pan(m):  # a dented frying pan
    handle(m, -16, 18, 3, WOOD)
    m.box((21, 0, 0), (12, 5, 4), STEEL, bevel=1)
    m.push((44, 0, 0), "y")
    m.lathe((0, 0, 0), [(17, -3), (22, 5), (20.5, 5), (16, -1), (0.5, -1)], PAINT_DARK, seg=20)
    m.cyl((0, 0, -3), 16, 2, BLACK, seg=20)
    m.cyl((0, 0, 0), 6, 1.4, PAINT, seg=14)
    m.pop()


@model(ground=False)
def Gun_Flail(m):  # a wrecking ball on a chain
    handle(m, -16, 14, 3.4, PAINT)
    for i in range(5):
        m.ring((18 + 5.5 * i, 0, 0), 4, 1.4, 1.8, STEEL, "y" if i % 2 else "z", seg=8)
    m.ball((58, 0, 0), 31, DARK, seg=16, rings=10)
    m.ring((58, 0, 0), 16.5, 3, 5, HAZARD, "x", seg=16)
    for i in range(12):
        z = 1 - 2 * (i + 0.5) / 12
        a = i * 2.39996
        d = Vector((math.sqrt(1 - z * z) * cos(a), math.sqrt(1 - z * z) * sin(a), z))
        m.cone(Vector((58, 0, 0)) + d * 18, 3.4, 8, PALE, d.to_track_quat("Z", "Y").to_matrix().to_4x4(), seg=5)


@model(ground=False)
def Gun_Mallet(m):  # a party cracker on a stick
    handle(m, -18, 48, 3, WHITE)
    for i in range(6):
        m.ring((-10 + 10 * i, 0, 0), 3.5, 0.8, 4, Mat((0.8, 0.05, 0.25), wear=1.2), "x", seg=10)
    m.cyl((54, 0, 0), 15, 40, PAINT, seg=16)
    for s in SIDES:
        m.ring((54, 0, s * 14), 16, 2.5, 5, BRASS, seg=16)
        m.lathe((54, 0, s * 20), [(6, 0), (8, 5), (16, 13), (14, 14)], Mat((0.95, 0.75, 0.1), wear=1.2), None if s > 0 else (180, 0, 0), seg=12)
    m.star((38.5, 0, 0), 9, 2, HOT, "x", points=6, inner=0.5)


@model(ground=False)
def Gun_Drill(m):
    grip(m, -12)
    m.cyl((-4, 0, 2), 11, 30, PAINT, "x", seg=14)
    m.cyl((-21, 0, 2), 9, 5, DARK, "x", seg=14)
    m.ring((13, 0, 2), 11, 4, 6, STEEL, "x", seg=14)
    m.cyl((20, 0, 2), 6, 10, BRASS, "x", seg=12)
    for i in range(7):
        r = 9.5 - 1.25 * i
        m.cyl((28 + 6 * i, 0, 2), r, 6.4, PALE if i % 2 else STEEL, (0, 90, 0), r2=r * 0.72, seg=10, bevel=0)
    m.box((-4, 0, 14), (14, 5, 4), HAZARD, bevel=1)


# ------------------------------------------------------------------ gadgets


@model()
def SentryBase(m):  # about 80 tall, the head sits at 88
    for i in range(3):
        a = 2 * pi * i / 3
        m.pipe([(0, 0, 52), (24 * cos(a), 24 * sin(a), 26), (38 * cos(a), 38 * sin(a), 4)], 4, STEEL, seg=6)
        m.box((40 * cos(a), 40 * sin(a), 3), (16, 12, 6), DARK, rot=(0, 0, math.degrees(a)), bevel=1.5)
    m.cyl((0, 0, 62), 9, 30, DARK)
    m.ring((0, 0, 54), 14, 5, 8, PAINT, seg=12)
    m.cyl((0, 0, 77), 14, 5, STEEL, seg=12)


@model(ground=False)
def SentryHead(m):
    m.box((0, 0, 0), (44, 34, 26), PAINT, taper=(0.85, 0.8), bevel=5)
    m.box((-20, 0, 2), (12, 24, 18), DARK, bevel=3)
    m.ball((20, 0, 5), 16, EYE)
    for s in SIDES:
        m.cyl((42, s * 11, -5), 4.2, 40, DARK, "x", seg=10)
        m.ring((61, s * 11, -5), 6, 2.2, 5, STEEL, "x", seg=10)
        m.box((-2, s * 20, 0), (24, 7, 14), PAINT_DARK, bevel=2)
    m.pipe([(-12, 9, 12), (-14, 10, 30)], 1.3, STEEL, seg=5)
    m.ball((-14, 10, 31), 6, HOT, seg=8, rings=6)


@model()
def Mine(m):  # a lunchbox nobody should open
    m.box((0, 0, 9), (44, 32, 17), PAINT, bevel=4)
    m.box((0, 0, 9), (45, 33, 3), DARK, bevel=1)
    m.pipe([(0, -9, 17), (0, -7, 24), (0, 7, 24), (0, 9, 17)], 2, STEEL, seg=6)
    m.cyl((12, 0, 18), 4.5, 4, RED, seg=10, bevel=0)
    m.cyl((-12, 0, 18), 4.5, 4, EYE, seg=10, bevel=0)
    for s in SIDES:
        m.box((22, s * 9, 11), (3, 5, 8), BRASS, bevel=0.8)


# ------------------------------------------------------------------ more evil clankers


@model()
def BanditBody(m):  # radius 42, height 110: a sack with somebody under it
    m.box((0, 0, 48), (34, 38, 34), PAINT, taper=(0.9, 0.85), bevel=6)
    m.ball((12, 0, 78), (38, 38, 32), PAINT_LIGHT, seg=14, rings=9)
    m.box((24, 0, 81), (12, 36, 11), BLACK, bevel=2.5)                     # mask
    for s in SIDES:
        m.ball((29, s * 8, 81), 9, EYE, seg=10, rings=7)
        m.pipe([(0, s * 20, 54), (-6, s * 27, 70), (-20, s * 16, 84)], 4, STEEL, seg=6)
    m.lathe((8, 0, 91), [(17, 0), (18, 4), (13, 12), (3, 16)], DARK, seg=12)  # hat
    sack = Mat((0.42, 0.26, 0.10), wear=1.2)
    m.ball((-28, 0, 72), (50, 58, 56), sack, seg=14, rings=9)
    m.cyl((-18, 0, 100), 8, 10, sack, (0, 20, 0), r2=12)
    m.ring((-19, 0, 96), 10, 3, 4, BRASS, (0, 20, 0), seg=10)
    m.gear((-53, 0, 72), 13, 4, Mat((1.0, 0.65, 0.05), glow=0.35), "x", teeth=8)
    for i in range(4):
        m.cyl((-30 + 9 * i, -14 + 9 * i, 101 - 2 * abs(i - 1)), 5, 5, Mat((1.0, 0.65, 0.05), glow=0.3), (30 * i, 40, 0), seg=6)


@model()
def SlinkerBody(m):  # radius 38, height 80: low, long and sharp
    m.box((2, 0, 40), (62, 34, 20), PAINT, taper=(0.8, 0.5), bevel=4)
    m.box((38, 0, 40), (28, 24, 13), PAINT_DARK, taper=(0.6, 0.5), bevel=3)
    for s in SIDES:
        m.ball((46, s * 7, 45), (13, 7, 5), EYE, seg=8, rings=6)
        m.box((56, s * 8, 32), (26, 3, 6), PALE, rot=(0, 10, s * -10), taper=(0.4, 0.4), bevel=0.8)
        m.box((-10, s * 18, 50), (44, 3, 18), PAINT_DARK, rot=(s * -35, 0, 0), taper=(0.5, 0.8), bevel=1)
    for i in range(4):
        m.box((20 - 14 * i, 0, 56 + 2 * i), (5, 3, 20), PAINT_LIGHT, rot=(0, -30, 0), taper=(0.2, 0.5), bevel=0.8)
    m.pipe([(-28, 0, 42), (-44, 0, 54), (-48, 0, 72)], 3.5, DARK, seg=6)
    m.cone((-48, 0, 77), 5, 14, EYE, seg=6)


@model()
def RiotBody(m):  # radius 62, height 140
    m.box((-6, 0, 74), (52, 74, 52), PAINT, taper=(0.9, 0.95), bevel=7)
    m.box((-6, 0, 48), (40, 58, 12), DARK, bevel=3)
    m.dome((4, 0, 104), (50, 50, 34), PAINT_DARK)
    m.box((24, 0, 111), (12, 40, 12), DARK, bevel=3)
    m.box((30, 0, 111), (3, 34, 5), EYE, bevel=0)
    m.box((4, 0, 138), (34, 6, 8), HAZARD, bevel=1.5)
    for s in SIDES:
        m.ball((-4, s * 44, 92), 34, PAINT_LIGHT, seg=12, rings=8)
        m.pipe([(0, s * 46, 84), (18, s * 48, 66), (40, s * 30, 64)], 7, STEEL, seg=8)
        m.cyl((-36, s * 18, 78), 9, 40, STEEL)
        m.ball((-36, s * 18, 99), 12, RED, seg=8, rings=6)   # where to hit it


@model(ground=False)
def RiotShield(m):  # centre at the origin, facing forwards
    m.poly((0, 0, 0), [(-46, 46), (46, 46), (50, 0), (38, -50), (-38, -50), (-50, 0)], 7, STEEL, bevel=2.5)
    m.poly((4, 0, -10), [(-36, 24), (36, 24), (38, -4), (30, -30), (-30, -30), (-38, -4)], 6, PAINT, bevel=2)
    m.box((3, 0, 28), (6, 58, 13), Mat((0.25, 0.6, 0.8), glow=0.3), bevel=1)
    for i in range(4):
        m.box((8, -27 + 18 * i, -10), (2, 8, 38), HAZARD, rot=(28, 0, 0), bevel=0.4)
    m.bolts([(5, s * 42, z) for s in SIDES for z in (38, 0)], 3, BRASS, "x")


@model()
def OilerBody(m):  # radius 55, height 115: a leaking tanker
    m.box((-2, 0, 26), (88, 56, 12), DARK, bevel=3)
    m.cyl((-10, 0, 62), 32, 70, PAINT, "x", seg=18, bevel=6)
    for x in (-34, -10, 14):
        m.ring((x, 0, 62), 34, 4, 6, STEEL, "x", seg=18)
    m.box((36, 0, 50), (24, 48, 36), PAINT_DARK, taper=(0.8, 0.9), bevel=4)
    for s in SIDES:
        m.ball((48, s * 12, 58), 15, EYE, seg=10, rings=7)
        m.pipe([(-30, s * 24, 40), (-48, s * 26, 34), (-54, s * 20, 14)], 5, BRASS, seg=7)
        m.ball((-54, s * 20, 10), 13, BLACK, seg=9, rings=6)
    m.cyl((-8, 0, 98), 11, 12, STEEL)
    m.lathe((-8, 0, 103), [(5, 0), (14, 12), (12, 12)], HAZARD, seg=12)
    m.ball((-10, -31, 62), (24, 8, 24), BLACK, seg=10, rings=7)
    m.pipe([(38, 0, 68), (52, 0, 74), (64, 0, 66)], 6, BRASS, seg=7)
    m.ring((64, 0, 66), 9, 3, 6, DARK, (0, 120, 0), seg=10)


@model()
def LongshotBody(m):  # radius 45, height 150: a barrel on stilts
    m.box((-4, 0, 60), (46, 42, 26), PAINT, taper=(0.8, 0.8), bevel=5)
    m.cyl((-4, 0, 80), 10, 18, DARK)
    m.box((-10, 0, 100), (54, 28, 26), PAINT, taper=(0.9, 0.85), bevel=5)
    m.cyl((52, 0, 98), 6, 84, DARK, "x", seg=10)
    for x in (26, 60):
        m.ring((x, 0, 98), 9, 3.5, 7, STEEL, "x", seg=12)
    m.box((92, 0, 98), (16, 18, 13), STEEL, bevel=3)
    m.cyl((2, 0, 124), 12, 34, PAINT_DARK, "x", seg=14)
    m.cyl((20, 0, 124), 13, 6, STEEL, "x", seg=14)
    m.cyl((24, 0, 124), 9, 3, EYE, "x", seg=14, bevel=0)
    m.box((-40, 0, 98), (14, 18, 22), DARK, bevel=3)
    m.box((-42, 0, 118), (4, 26, 34), HAZARD, taper=(1, 0.2), bevel=1)


@model()
def HatchBody(m):  # radius 75, height 150: a garage on legs
    m.box((-6, 0, 74), (116, 108, 70), PAINT, taper=(0.94, 0.9), bevel=8)
    m.box((-6, 0, 116), (124, 116, 16), PAINT_DARK, taper=(0.7, 0.7), bevel=5)
    m.box((-6, 0, 38), (100, 92, 10), DARK, bevel=3)
    m.box((52, 0, 62), (8, 72, 46), BLACK, bevel=1)
    for i in range(3):
        m.box((57, 0, 80 - 9 * i), (4, 74, 7), STEEL, bevel=1)              # rolled up door
    for s in SIDES:
        m.box((54, s * 40, 62), (10, 8, 52), HAZARD, bevel=1.5)
        m.ball((54, s * 24, 98), 17, EYE, seg=10, rings=7)
        m.ball((55, s * 14, 48), 9, GREEN, seg=8, rings=6)
        m.cyl((-40, s * 34, 132), 8, 34, STEEL)
        m.box((-6, s * 53, 76), (70, 6, 34), PAINT_LIGHT, bevel=2)
    m.cyl((8, 0, 130), 9, 14, RED, seg=10)


@model(ground=False)
def PinballBody(m):  # radius 50, centre at the origin
    m.ball((0, 0, 0), 92, PAINT, seg=20, rings=14)
    m.ring((0, 0, 0), 50, 8, 16, HAZARD, "y", seg=20)
    for s in SIDES:
        m.cyl((0, s * 44, 0), 20, 8, DARK, "y", seg=14)
        m.cyl((0, s * 48, 0), 12, 4, EYE, "y", seg=14, bevel=0)
    for i in range(8):
        a = 2 * pi * i / 8
        m.cone((50 * cos(a), 0, 50 * sin(a)), 7, 14, PALE, (0, 90 - math.degrees(a), 0), seg=6)
        for s in SIDES:
            m.ball((34 * cos(a), s * 29, 34 * sin(a)), 8, STEEL, seg=6, rings=5)


# ------------------------------------------------------------------ more clankers


@model(ground=False)
def Char_Octave(m):  # a halo of spare arms and an organ on its back
    for s in SIDES:
        for i, z in enumerate((52, 68, 84)):
            m.pipe([(-20, s * 20, z), (-28, s * (40 + 4 * i), z + 12), (-14, s * (52 + 4 * i), z + 4 + 6 * i)], 3.6, STEEL, seg=7)
            m.ball((-12, s * (53 + 4 * i), z + 4 + 6 * i), 12, ACCENT, seg=9, rings=6)
    for i, h in enumerate((30, 44, 56, 44, 30)):
        m.cyl((-34, -20 + 10 * i, 66 + h / 2), 4.4, h, BRASS, seg=10)
        m.cyl((-34, -20 + 10 * i, 66 + h), 3, 2, BLACK, seg=8, bevel=0)
    m.box((-34, 0, 62), (14, 54, 14), WOOD, bevel=2)


@model(ground=False)
def Char_Knuckles(m):  # a boxer: big gloves, a headband
    glove = Mat((0.70, 0.05, 0.03), wear=1.2)
    for s in SIDES:
        m.pipe([(0, s * 26, 74), (14, s * 42, 60), (32, s * 32, 74)], 5, STEEL, seg=7)
        m.ball((40, s * 28, 80), (34, 30, 30), glove, seg=14, rings=9)
        m.ball((36, s * 16, 86), 13, glove, seg=9, rings=6)
        m.ring((24, s * 32, 72), 11, 4, 9, WHITE, (0, 60, s * -20), seg=12)
    m.box((0, 0, 132), (54, 58, 9), ACCENT, bevel=2.5)
    m.box((-34, 6, 122), (3, 9, 30), ACCENT, rot=(14, 18, 0), bevel=1)
    m.box((-34, -7, 120), (3, 9, 34), ACCENT, rot=(-10, 14, 0), bevel=1)
    m.ring((0, 0, 42), 30, 6, 10, BRASS, seg=18)
    m.cyl((29, 0, 42), 11, 4, BRASS, "x", seg=14)


@model(ground=False)
def Char_Tinker(m):  # a hard hat with a lamp and a toolbox
    m.dome((-2, 0, 138), (62, 60, 24), HAZARD)
    m.cyl((4, 0, 138), 34, 4, HAZARD, seg=20)
    m.box((-2, 0, 159), (46, 8, 6), PAINT_LIGHT, bevel=1.5)
    m.cyl((30, 0, 148), 8, 8, STEEL, "x", seg=12)
    m.cyl((35, 0, 148), 6, 3, CYAN, "x", seg=12, bevel=0)
    m.box((-40, 0, 70), (28, 56, 34), Mat((0.62, 0.05, 0.03), wear=1.4), bevel=3)
    m.pipe([(-40, -14, 87), (-40, -12, 98), (-40, 12, 98), (-40, 14, 87)], 2.6, STEEL, seg=6)
    m.box((-40, 22, 98), (5, 6, 40), STEEL, rot=(-12, 0, 0), bevel=1.2)
    m.ring((-40, 27, 120), 9, 3.4, 5, STEEL, "x", seg=10)
    m.pipe([(28, 20, 60), (40, 24, 66), (50, 18, 78)], 2.6, BRASS, seg=6)
    m.ball((51, 17, 80), 8, CYAN, seg=8, rings=6)


@model(ground=False)
def Char_Gambit(m):  # a top hat, cards and a dice
    m.cyl((-2, 0, 145), 32, 4, DARK, seg=20)
    m.cyl((-2, 0, 162), 20, 32, DARK, r2=23, seg=18)
    m.ring((-2, 0, 151), 22, 3, 8, ACCENT, seg=18)
    m.box((20, 7, 160), (1.5, 13, 18), WHITE, rot=(14, 0, 0), bevel=0.5)
    m.box((21.2, 7, 160), (1, 5, 5), RED, rot=(59, 0, 0), bevel=0)
    m.box((-38, 0, 72), (32, 34, 34), WHITE, rot=(0, 0, 0), bevel=4)
    for y, z in ((-9, -9), (9, 9), (0, 0), (9, -9), (-9, 9)):
        m.cyl((-54.5, y, 72 + z), 3.4, 1.5, BLACK, "x", seg=10, bevel=0)
    m.box((27, 0, 94), (7, 12, 10), ACCENT, bevel=2)
    for s in SIDES:
        m.box((27, s * 11, 94), (6, 14, 13), ACCENT, rot=(s * 12, 0, 0), bevel=2)


@model(ground=False)
def Char_Matchbox(m):  # a box of matches on its back, one lit
    m.box((-40, 0, 74), (26, 54, 40), Mat((0.75, 0.55, 0.12), wear=1.2), bevel=2)
    m.box((-40, 0, 92), (20, 48, 12), WOOD, bevel=1)
    m.box((-54, 0, 74), (2, 30, 24), PAINT, bevel=0.5)
    for s in SIDES:
        m.box((-40, s * 28, 74), (22, 2, 30), Mat((0.16, 0.05, 0.04)), bevel=0.4)
    for i in range(6):
        y = -20 + 8 * i
        tall = 34 + 7 * (i % 3)
        m.box((-40, y, 90 + tall / 2), (4, 4, tall), Mat((0.55, 0.40, 0.20)), rot=(4 * (i - 2.5) / 2.5, 0, 0), bevel=0.6)
        m.ball((-40, y * 1.15, 92 + tall), 9, HOT if i == 2 else Mat((0.7, 0.05, 0.03)), seg=8, rings=6)
    m.cone((-40, -4.6, 148), 7, 20, HOT, seg=8)
    m.box((0, 0, 147), (30, 30, 8), Mat((0.7, 0.05, 0.03), wear=1.2), bevel=3)
    m.box((26, 0, 60), (4, 26, 26), Mat((0.75, 0.55, 0.12), wear=1.2), bevel=1)


# ------------------------------------------------------------------ pictures for items that do something special

GOLD = Mat((0.95, 0.60, 0.06), metal=0.5, wear=1.5)


@picture
def Stat_Bandits(m):  # a wanted poster
    m.box((0, 0, 0), (3, 48, 64), Mat((0.62, 0.45, 0.22), wear=1.1), rot=(5, 0, 0), bevel=1)
    m.ball((3, 0, -2), (9, 28, 28), DARK, seg=14, rings=9)
    m.box((8, 0, 2), (4, 26, 8), BLACK, bevel=1)
    for s in SIDES:
        m.ball((10, s * 6, 2), 6, HOT, seg=8, rings=6)
    m.box((3, 0, 24), (2, 36, 7), Mat((0.5, 0.05, 0.03)), bevel=0.5)
    m.box((3, 0, -25), (2, 26, 5), GOLD, bevel=0.5)


@picture
def Stat_StartHurt(m):  # a paper sign with a boot print
    m.box((0, 0, 0), (3, 60, 48), WHITE, rot=(-7, 0, 0), bevel=1)
    m.box((3, -3, 8), (3, 18, 20), RUST, rot=(-20, 0, 0), bevel=4)
    m.box((3, 4, -13), (3, 14, 11), RUST, rot=(-20, 0, 0), bevel=3)
    for s in SIDES:
        m.box((3, s * 25, 21), (2, 12, 6), HAZARD, rot=(s * -40, 0, 0), bevel=0.4)


@picture
def Stat_Interest(m):  # a jar of coins
    m.lathe((0, 0, -30), [(20, 0), (25, 5), (25, 38), (18, 46), (18, 52)], Mat((0.30, 0.55, 0.62), wear=1.2), seg=18)
    m.cyl((0, 0, 25), 21, 8, GOLD, seg=18)
    for i in range(7):
        m.cyl((26, -15 + 5 * i, -20 + 9 * (i * 3 % 4)), 7, 3, GOLD, (20 * i, 80, 0), seg=12)


@picture
def Stat_Sentry(m):
    blue = Mat((0.12, 0.42, 0.65), wear=1.3)
    m.box((0, 0, 10), (34, 36, 26), blue, bevel=5)
    m.ball((17, 0, 14), 17, CYAN)
    for s in SIDES:
        m.cyl((28, s * 12, 3), 4.5, 34, DARK, "x")
        m.pipe([(0, s * 4, -4), (0, s * 26, -38)], 4, STEEL, seg=6)
    m.pipe([(0, 0, -4), (22, 0, -38)], 4, STEEL, seg=6)


@picture
def Stat_Mines(m):
    m.box((0, 0, -5), (32, 56, 32), Mat((0.75, 0.15, 0.06), wear=1.3), bevel=5)
    m.box((0, 0, -3), (34, 58, 4), DARK, bevel=1)
    m.pipe([(0, -14, 11), (0, -12, 25), (0, 12, 25), (0, 14, 11)], 3.4, STEEL, seg=6)
    for s in SIDES:
        m.cyl((17, s * 13, 4), 5, 3, GREEN if s < 0 else RED, "x", seg=10, bevel=0)


@picture
def Stat_Orbit(m):
    m.ball((0, 0, 0), 22, Mat((0.9, 0.4, 0.05), wear=1.2))
    m.ring((0, 0, 0), 34, 2, 3, STEEL, (20, 40, 0), seg=28)
    for s in SIDES:
        m.star((0, s * 32, s * 8), 16, 3, PALE, "x", points=10, inner=0.7)


@picture
def Stat_Rage(m):  # a boiling gauge
    m.cyl((0, 0, 0), 32, 12, DARK, "x", seg=24)
    m.cyl((6, 0, 0), 27, 4, WHITE, "x", seg=24)
    m.ring((6, 0, 0), 33, 5, 8, Mat((0.85, 0.12, 0.04), wear=1.3), "x", seg=24)
    for i in range(7):
        a = radians(210 - 40 * i)
        m.box((9, 21 * cos(a), 21 * sin(a)), (2, 4, 4), RED if i > 4 else DARK, bevel=0)
    m.box((10, 8, 5), (3, 26, 4), RED, rot=(32, 0, 0), bevel=0.5)
    m.cyl((11, 0, 0), 5, 4, BRASS, "x", seg=10)


@picture
def Stat_Steady(m):  # a parking brake
    m.box((0, 0, -26), (34, 42, 12), DARK, bevel=3)
    m.push((0, -8, -20), (-24, 0, 0))
    m.cyl((0, 0, 20), 5, 40, STEEL)
    m.cyl((0, 0, 46), 8.5, 26, RUBBER)
    m.cyl((0, 0, 61), 5, 7, RED)
    m.pop()
    m.cyl((18, 8, -24), 5, 3, HOT, "x", bevel=0)


@picture
def Stat_Bubble(m):
    b = Mat((0.45, 0.75, 1.0), glow=0.12, wear=1.2)
    m.box((-4, 0, 0), (5, 58, 58), Mat((0.25, 0.45, 0.65)), rot=(6, 0, 0), bevel=2)
    for y in range(4):
        for z in range(4):
            m.ball((2, -21 + 14 * y, -21 + 14 * z), (12, 13, 13), b, seg=10, rings=7)


@picture
def Stat_Kits(m):  # a magnet holding a plaster
    red = Mat((0.80, 0.06, 0.03), wear=1.2)
    m.pipe([(0, -20, -26), (0, -20, 4), (0, -10, 20), (0, 10, 20), (0, 20, 4), (0, 20, -26)], 9, red, seg=10)
    for s in SIDES:
        m.cyl((0, s * 20, -30), 9.5, 12, PALE)
    m.box((14, 0, -2), (10, 30, 30), WHITE, bevel=3)
    for size in ((3, 20, 7), (3, 7, 20)):
        m.box((20, 0, -2), size, Mat((0.1, 0.8, 0.25)), bevel=0.4)


@picture
def Stat_Ignite(m):
    for i, a in enumerate((-24, 0, 24)):
        m.push((0, 0, -30), (a, 0, 0))
        m.box((0, 0, 24), (6, 6, 48), Mat((0.62, 0.45, 0.22)), bevel=0.8)
        m.ball((0, 0, 50), 12, Mat((0.7, 0.05, 0.03)) if i != 1 else HOT, seg=10, rings=7)
        if i == 1:
            m.lathe((0, 0, 46), [(2, 0), (11, 8), (8, 20), (1, 34)], HOT, seg=10)
        m.pop()


@picture
def Stat_FreeReroll(m):  # a dice
    m.push(rot=(22, 20, 30))
    m.box((0, 0, 0), (42, 42, 42), WHITE, bevel=6)
    for y, z in ((-11, -11), (11, 11), (0, 0), (-11, 11), (11, -11)):
        m.cyl((21, y, z), 4.4, 1.6, Mat((0.75, 0.05, 0.03)), "x", seg=10, bevel=0)
    for x, y in ((-10, -10), (10, 10)):
        m.cyl((x, y, 21), 4.4, 1.6, Mat((0.75, 0.05, 0.03)), seg=10, bevel=0)
    m.cyl((0, 21, 0), 5.5, 1.6, Mat((0.75, 0.05, 0.03)), "y", seg=10, bevel=0)
    m.pop()


@picture
def Stat_Discount(m):  # a price tag
    m.poly((0, 0, 0), [(-34, 20), (14, 20), (32, 0), (14, -20), (-34, -20)], 6, Mat((0.95, 0.45, 0.05), wear=1.2), rot=(-18, 0, 0), bevel=1.5)
    m.push(rot=(-18, 0, 0))
    m.ring((3, 17, 0), 6, 2.4, 4, STEEL, "x", seg=12)
    m.box((4, -12, 0), (3, 30, 4), WHITE, rot=(48, 0, 0), bevel=0.4)
    for s in SIDES:
        m.ring((4, -12 + s * 9, s * 7), 6, 2.4, 3, WHITE, "x", seg=12)
    m.pop()


@picture
def Stat_Learning(m):  # a book with a cap on top
    m.push(rot=(0, 0, 28))
    m.box((0, 0, -16), (44, 56, 15), Mat((0.10, 0.25, 0.55), wear=1.4), bevel=2)
    m.box((3, 0, -16), (44, 52, 10), WHITE, bevel=0.6)
    m.cyl((0, 0, 0), 15, 14, DARK, seg=14)
    m.box((0, 0, 11), (46, 46, 4), DARK, rot=(0, 0, 45), bevel=1)
    m.pipe([(0, 0, 14), (18, 12, 14), (22, 16, -4)], 1.4, GOLD, seg=5)
    m.ball((22, 16, -7), 7, GOLD, seg=8, rings=6)
    m.pop()


@picture
def Stat_BigGame(m):  # a crown in the crosshairs
    m.ring((0, 0, 0), 34, 4, 6, RED, "x", seg=26)
    for i in range(4):
        m.push(rot=(90 * i, 0, 0))
        m.box((0, 0, 34), (6, 5, 14), PALE, bevel=0.6)
        m.pop()
    m.poly((6, 0, 0), [(-19, -12), (19, -12), (22, 14), (9, 2), (0, 18), (-9, 2), (-22, 14)], 9, GOLD, bevel=1.5)


@picture
def Stat_Gadget(m):  # a remote control
    m.box((0, 0, -6), (12, 32, 58), DARK, rot=(10, 0, 0), bevel=4)
    m.push((7, 0, -6), (10, 0, 0))
    m.cyl((0, 0, 17), 7, 4, RED, "x", seg=12, bevel=0)
    for i in range(3):
        for s in SIDES:
            m.box((0, s * 7, 3 - 11 * i), (4, 9, 7), CYAN if i == 1 else PALE, bevel=1)
    m.pop()
    m.pipe([(0, -14, 22), (0, -22, 42)], 1.8, STEEL, seg=5)
    m.ball((0, -22, 43), 7, HOT, seg=8, rings=6)
