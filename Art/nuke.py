"""Reactor Nine: the evil clankers that pulled the wrong lever, and what is left of the plant. Lead, glass tanks, yellow paint and waste."""
from math import cos, pi, sin, radians, degrees
from kit import *
from models import CREAM, MODELS, SIDES
from remake import maker

LEAD = Mat((0.15, 0.165, 0.18), metal=0.5, wear=1.9)
GOO = Mat((0.24, 1.0, 0.04), glow=1, wear=1)
GOO_PALE = Mat((0.72, 1.0, 0.30), glow=1, wear=1)
GOO_DIM = Mat((0.10, 0.42, 0.03), glow=0.45, wear=1)
YELLOW = Mat((0.72, 0.46, 0.01), wear=1.5)
SAFETY = Mat((0.86, 0.22, 0.01), wear=1.4)
INK = Mat((0.012, 0.012, 0.013), wear=1.6)
CONC = Mat((0.36, 0.36, 0.33), wear=1.35)
CONC_DARK = Mat((0.19, 0.19, 0.175), wear=1.5)
SUIT = Mat((0.66, 0.68, 0.62), wear=1.2)
GLASS = Mat((0.10, 0.22, 0.15), metal=0.5, wear=1.4)
BARK = Mat((0.11, 0.085, 0.065), wear=1.8)
TOOTH = Mat((0.58, 0.58, 0.44), wear=1.3)

new, again = maker("Nuke_", {HOT: GOO, CYAN: GOO, RED: SAFETY, RUST: YELLOW, STEEL: LEAD, WHITE: SUIT, CREAM: SUIT})


def ring_of(n, r, z=0, start=0):
    for i in range(n):
        a = 2 * pi * i / n + start
        yield a, r * cos(a), r * sin(a), z


def trefoil(m, at, r, rot=None, plate=YELLOW, ink=INK, thick=2.0):
    """The sign everybody knows. Faces +x unless turned."""
    m.push(at, rot)
    if plate:
        m.cyl((0, 0, 0), r, thick, plate, "x", seg=16, bevel=0)
    for i in range(3):
        a0 = radians(90 + 120 * i)
        pts = [(r * 0.30 * cos(a0 + d), r * 0.30 * sin(a0 + d)) for d in (0.5, 0, -0.5)] + [(r * 0.84 * cos(a0 + d), r * 0.84 * sin(a0 + d)) for d in (-0.52, -0.18, 0.18, 0.52)]
        m.poly((thick * 0.7, 0, 0), pts, thick * 0.7, ink, bevel=0)
    m.cyl((thick * 0.7, 0, 0), r * 0.18, thick * 0.7, ink, "x", seg=8, bevel=0)
    m.pop()


def drum(m, at, r, h, paint=YELLOW, rot=None, sign=True, leak=False):
    """A waste barrel standing on its bottom."""
    m.push(at, rot)
    m.cyl((0, 0, h / 2), r, h, paint, seg=14, bevel=r * 0.06)
    for k in (0.08, 0.36, 0.66, 0.94):
        m.ring((0, 0, h * k), r * 1.07, r * 0.14, h * 0.05, paint if k in (0.36, 0.66) else LEAD, seg=14)
    if sign:
        trefoil(m, (r * 1.01, 0, h * 0.51), r * 0.46, plate=None, thick=r * 0.05)
    if leak:
        m.cyl((0, 0, h * 0.97), r * 0.88, h * 0.05, GOO, seg=14, bevel=0)
        m.box((r * 0.55, r * 0.86, h * 0.74), (r * 0.42, r * 0.22, h * 0.52), GOO, bevel=r * 0.08)
        m.ball((r * 0.55, r * 0.9, h * 0.47), r * 0.42, GOO, seg=7, rings=5)
    m.pop()


def tank(m, at, r, h, rot=None, fill=0.8):
    """Glowing waste between two caps."""
    m.push(at, rot)
    m.cyl((0, 0, h * fill / 2), r * 0.92, h * fill, GOO, seg=12, bevel=0)
    m.cyl((0, 0, h * (1 + fill) / 2), r * 0.92, h * (1 - fill), GLASS, seg=12, bevel=0)
    for k in (0, 1):
        m.cyl((0, 0, h * k), r * 1.12, h * 0.13, LEAD, seg=12)
    for a, x, y, _ in ring_of(4, r):
        m.cyl((x, y, h / 2), r * 0.08, h, LEAD, seg=5, bevel=0)
    m.pop()


def stripes(m, at, size, n, axis="y"):
    """Yellow and black tape."""
    for i in range(n):
        d = -size[1] / 2 + size[1] * (i + 0.5) / n
        p = (at[0], at[1] + d, at[2]) if axis == "y" else (at[0] + d, at[1], at[2])
        s = (size[0], size[1] / n * 0.98, size[2]) if axis == "y" else (size[1] / n * 0.98, size[0], size[2])
        m.box(p, s, YELLOW if i % 2 else INK, bevel=0)


# ------------------------------------------------------------------ the regulars


@new()
def CrabBody(m):  # Gamma Crab: a specimen jar that got away
    m.lathe((-2, 0, 26), [(30, 0), (44, 8), (48, 20), (46, 34), (38, 40)], PAINT, seg=14)
    m.ring((-2, 0, 48), 49, 6, 9, LEAD, seg=14)
    m.dome((-6, 0, 66), (70, 70, 34), GOO)
    for a in range(3):
        m.push((-6, 0, 66), (0, 0, 60 * a + 30))
        m.pipe([(-37, 0, 0), (-29, 0, 24), (0, 0, 37), (29, 0, 24), (37, 0, 0)], 3, LEAD, seg=6)
        m.pop()
    m.box((42, 0, 38), (12, 50, 14), INK, bevel=3)
    for i in range(6):
        m.box((47, -19 + 7.6 * i, 40), (4, 6, 8), TOOTH, bevel=1)
    for s, d in ((-1, 26), (1, 19)):   # one eye grew more than the other
        m.cyl((36, s * 20, 62), d * 0.62, 12, LEAD, "x")
        m.ball((42, s * 20, 63), d, EYE)
    m.ball((30, 2, 82), 13, EYE, seg=9, rings=6)     # and there is a third one
    m.pipe([(18, 2, 74), (28, 2, 80)], 4, LEAD, seg=6)
    trefoil(m, (-6, 47, 44), 13, (0, 0, 90))
    trefoil(m, (-6, -47, 44), 13, (0, 0, -90))
    for y in (-16, 16):
        m.cyl((-46, y, 62), 6, 26, YELLOW, (0, -20, 0))
        m.cyl((-51, y, 76), 4.5, 4, GOO, (0, -20, 0), bevel=0)


@again(more={STEEL: YELLOW})
def CrabLeg(m):
    m.ring((0, 0, 0), 9, 2, 5, INK, "y", seg=10)


@again(more={BONE: YELLOW, STEEL: LEAD})
def Claw(m):
    m.ball((36, 0, 8), 14, GOO, seg=8, rings=6)


@new()
def MiteBody(m):  # Isotick: a pill with legs
    m.push((0, 0, 28), "x")
    m.cyl((0, 0, -2), 19, 34, GOO, seg=14, bevel=0)
    m.ball((0, 0, 15), (40, 40, 34), PAINT, seg=14, rings=9)
    m.ball((0, 0, -19), (40, 40, 30), LEAD, seg=14, rings=9)
    for z in (-14, -2, 10):
        m.ring((0, 0, z), 21, 3, 3, LEAD, seg=14)
    m.pop()
    for s in SIDES:
        m.ball((27, s * 9, 33), 13, EYE, seg=10, rings=7)
        m.box((28, s * 10, 41), (8, 13, 3), INK, rot=(s * -20, 10, 0), bevel=0.8)
        m.pipe([(10, s * 8, 46), (14, s * 13, 56), (22, s * 14, 60)], 1.4, LEAD, seg=5)
        m.ball((23, s * 14, 61), 5, GOO_PALE, seg=7, rings=5)
    m.box((31, 0, 23), (5, 15, 4), INK, bevel=1)
    trefoil(m, (-2, 0, 49), 8, (0, -90, 0))


@again(more={DARK: YELLOW})
def MiteLeg(m):
    pass


@new()
def BruteBody(m):  # Leadbelly: a transport cask in a hazmat hood
    m.lathe((0, 0, 46), [(38, 0), (58, 8), (66, 28), (68, 56), (60, 82), (40, 92)], PAINT, seg=18)
    for z, r in ((58, 60), (72, 68), (86, 71), (100, 71), (114, 68)):
        m.ring((0, 0, z), r, 7, 7, LEAD, seg=18)
    m.cyl((58, 0, 88), 30, 24, YELLOW, "x", seg=18, bevel=3)
    trefoil(m, (71, 0, 88), 25, plate=None, thick=3)
    m.dome((14, 0, 134), (66, 66, 38), YELLOW, seg=14)
    m.cyl((14, 0, 128), 33, 14, YELLOW, seg=14)
    m.box((42, 0, 142), (16, 48, 24), INK, bevel=6)
    for s in SIDES:
        m.box((50, s * 12, 145), (4, 15, 10), EYE, bevel=1.5)
        m.cyl((48, s * 9, 125), 8, 14, LEAD, "x", seg=10)
        m.cyl((56, s * 9, 125), 6, 3, INK, "x", seg=10, bevel=0)
        m.ball((0, s * 76, 126), 44, YELLOW, seg=12, rings=8)
        m.ring((0, s * 82, 126), 21, 5, 6, INK, "y", seg=12)
        tank(m, (-58, s * 24, 86), 15, 58)
    m.pipe([(56, 14, 122), (66, 40, 112), (30, 66, 108), (-40, 40, 126)], 5, INK, seg=6)


@again(more={PALE: YELLOW})
def BruteArm(m):
    m.ring((14, 0, -40), 24, 6, 8, INK, seg=10)
    m.ring((14, 0, -47), 25, 6, 6, YELLOW, seg=10)


@again(more={PAINT_DARK: YELLOW})
def BruteLeg(m):
    m.box((36, 0, -47), (22, 48, 6), INK, bevel=1)


@new()
def TurretBody(m):  # Glowspitter: a gas mask with opinions
    m.lathe((0, 0, 18), [(26, 0), (38, 5), (40, 14), (30, 24)], LEAD, seg=12)
    m.ball((-4, 0, 74), (72, 68, 66), PAINT, seg=16, rings=11)
    m.ring((-4, 0, 74), 37, 6, 7, INK, "y", seg=16)
    m.cyl((36, 0, 66), 20, 22, INK, "x", seg=14)
    m.ring((50, 0, 66), 22, 6, 8, LEAD, "x", seg=14)
    m.cyl((54, 0, 66), 15, 4, GOO, "x", seg=14, bevel=0)
    for s in SIDES:
        m.cyl((26, s * 21, 90), 15, 12, LEAD, (0, 78, s * 14), seg=14)
        m.ball((32, s * 22, 91), 24, EYE)
        m.cyl((26, s * 34, 54), 11, 18, YELLOW, (90, 0, s * -30), seg=12)
        m.pipe([(24, s * 38, 52), (2, s * 48, 44), (-26, s * 34, 56)], 5, INK, seg=7)
        tank(m, (-32, s * 18, 62), 13, 48, (s * 10, -14, 0))
    m.cyl((-6, 0, 108), 5, 12, LEAD, seg=8)
    m.ball((-6, 0, 117), 12, GOO_PALE, seg=9, rings=6)


@new()
def RamBody(m):  # Forkliftoff
    m.box((-22, 0, 48), (86, 74, 40), YELLOW, taper=(0.94, 0.9), bevel=7)
    m.box((-52, 0, 66), (32, 76, 44), PAINT, bevel=9)     # counterweight
    stripes(m, (-69, 0, 56), (3, 70, 16), 6)
    m.box((4, 0, 62), (30, 60, 26), PAINT_DARK, bevel=5)
    for s in SIDES:
        for x in (-42, 10):
            m.box((x, s * 28, 96), (6, 6, 56), LEAD, rot=(0, 6 if x > 0 else 0, 0), bevel=1)
        m.box((32, s * 20, 66), (8, 8, 92), LEAD, bevel=1.5)     # mast
        m.box((74, s * 20, 20), (76, 14, 7), PALE, taper=(1, 1), bevel=2)     # forks
        m.box((110, s * 20, 20), (14, 10, 4), YELLOW, bevel=1)
        m.ball((21, s * 17, 80), 17, EYE)
        m.box((22, s * 18, 91), (16, 24, 5), INK, rot=(s * -20, 10, 0), bevel=1.5)
    m.box((37, 0, 30), (7, 58, 12), LEAD, bevel=2)
    m.box((37, 0, 56), (6, 54, 8), LEAD, bevel=2)
    m.box((-16, 0, 126), (68, 66, 6), YELLOW, bevel=2)
    drum(m, (66, 0, 24), 23, 50, YELLOW, leak=True)
    m.ball((-16, 0, 134), 13, SAFETY, seg=10, rings=7)
    m.box((23, 0, 62), (4, 34, 8), INK, bevel=1)


@again()
def Wheel(m):
    m.cyl((0, 0, 0), 9, 23, YELLOW, "y", seg=3)


@new()
def BombBody(m):  # Dirty Bomb
    drum(m, (0, 0, 14), 32, 66, PAINT_LIGHT, sign=False)
    m.box((29, 0, 58), (12, 44, 6), INK, rot=(0, -20, 0), bevel=1)
    for s in SIDES:
        m.ball((30, s * 12, 52), 16, EYE)
    trefoil(m, (34, 0, 29), 13)
    m.cyl((0, 0, 81), 27, 5, GOO, seg=14, bevel=0)
    for x, y, d in ((8, 10, 16), (-10, -6, 20), (6, -14, 12)):
        m.ball((x, y, 84), d, GOO_PALE, seg=8, rings=6)
    for a, h in ((130, 34), (215, 46), (60, 22)):
        m.box((33 * cos(radians(a)), 33 * sin(radians(a)), 82 - h / 2), (7, 12, h), GOO, rot=(0, 0, a), bevel=2.5)
    for s in (-1, 0, 1):   # dynamite tape and an alarm clock
        m.cyl((-32, s * 9, 46), 5, 40, SAFETY, seg=8)
    m.ring((-2, 0, 46), 38, 3, 6, INK, seg=14)
    m.cyl((0, 0, 97), 12, 9, LEAD, "x", seg=14)
    m.cyl((5, 0, 97), 10, 2, SUIT, "x", seg=14, bevel=0)
    m.box((7, 0, 100), (1, 1.5, 8), INK, bevel=0)
    for s in SIDES:
        m.ball((0, s * 8, 109), 8, YELLOW, seg=8, rings=6)


@new(ground=False)
def DroneBody(m):  # Geigerfly
    m.ball((14, 0, 32), (40, 42, 36), PAINT, seg=14, rings=9)
    for s in SIDES:   # compound eyes
        m.ball((26, s * 14, 38), (28, 24, 30), EYE, seg=9, rings=6)
        m.ring((24, s * 16, 38), 15, 3, 4, INK, (0, 90, s * 34), seg=10)
        m.box((0, s * 36, 46), (9, 36, 6), LEAD, rot=(s * 12, 0, 0))
        m.cyl((0, s * 54, 48), 7, 16, LEAD)
        m.ring((0, s * 54, 54), 38, 3, 4, YELLOW, seg=16)
        m.pipe([(14, s * 12, 16), (20, s * 20, 4), (28, s * 16, -4)], 2.2, INK, seg=5)
        m.pipe([(28, s * 5, 50), (38, s * 9, 62), (46, s * 8, 64)], 1.3, INK, seg=5)
    for i in range(4):   # striped, full of the wrong stuff
        r = 21 - 3.4 * i
        m.cyl((-10 - 13 * i, 0, 31 - 2 * i), r, 13, GOO if i % 2 else INK, (0, -96, 0), r2=r - 2.6, seg=12, bevel=0)
    m.cone((-66, 0, 22), 4, 18, LEAD, (0, -100, 0), seg=6)
    m.cyl((8, 0, 54), 13, 5, SUIT, (0, 20, 0), seg=14)     # the gauge on its back
    m.box((10, 3, 57), (12, 1.6, 1.5), SAFETY, rot=(0, 20, 40), bevel=0)
    m.cyl((36, 0, 24), 6, 12, LEAD, "x", seg=8)


@again(more={PALE: Mat((0.45, 0.62, 0.40), metal=0.3, wear=1.3)})
def Rotor(m):
    m.ball((0, 0, 5), 8, SAFETY, seg=8, rings=6)


@new()
def MedicBody(m):  # Dr. Mutagen: a lab coat, a flask and no licence
    m.lathe((0, 0, 20), [(32, 0), (35, 6), (30, 34), (24, 52), (16, 58)], SUIT, seg=14)
    m.box((31, 0, 48), (6, 5, 54), INK, rot=(0, -10, 0), bevel=0.5)
    for i in range(3):
        m.ball((35 - 3 * i, 7, 36 + 13 * i), 4, INK, seg=6, rings=5)
    m.box((30, -14, 60), (5, 12, 12), PAINT, rot=(0, -14, 0), bevel=1)
    m.lathe((0, 0, 76), [(15, 0), (30, 9), (34, 24), (26, 38), (12, 48), (11, 58), (15, 60)], GLASS, seg=16)
    m.lathe((0, 0, 78), [(15, 0), (31, 9), (35, 23), (34, 26)], GOO, seg=16)
    for x, y, z in ((18, 18, 98), (12, -20, 92), (-20, 10, 96), (-8, -24, 100)):
        m.ball((x, y, z), 11, GOO_PALE, seg=8, rings=6)
    for s in SIDES:
        m.ring((33, s * 11, 98), 10, 2.6, 4, INK, "x", seg=12)
        m.ball((33, s * 11, 98), 14, EYE)
        m.pipe([(-2, s * 26, 62), (14, s * 40, 52), (30, s * 34, 58)], 6, SUIT, seg=7)
        m.ball((32, s * 33, 59), 12, INK, seg=8, rings=6)
    m.cyl((34, 33, 72), 5, 20, GOO, seg=9, bevel=0)     # a syringe
    m.ring((34, 33, 62), 7, 3, 3, LEAD, seg=9)
    m.cyl((34, 33, 90), 1.2, 16, PALE, seg=5, bevel=0)
    m.cyl((30, 0, 114), 8, 3, PALE, (0, 70, 0), seg=12)
    m.ring((0, 0, 126), 24, 4, 4, GREEN, seg=20)     # whoever mends must be easy to pick out
    m.box((-32, 0, 52), (7, 26, 8), GREEN, bevel=1.5)
    m.box((-32, 0, 52), (7, 8, 26), GREEN, bevel=1.5)


@new()
def MortarBody(m):  # Rod Tosser
    m.box((-2, 0, 36), (108, 96, 34), PAINT, taper=(0.88, 0.88), bevel=7)
    m.box((0, 0, 18), (90, 84, 10), INK)
    m.cyl((0, 0, 56), 34, 12, LEAD, seg=16)
    stripes(m, (52, 0, 26), (5, 72, 9), 8)
    for s in SIDES:
        m.box((-2, s * 34, 72), (28, 9, 40), LEAD, taper=(0.6, 1), bevel=3)
        m.ball((49, s * 25, 43), 17, EYE)
        m.box((50, s * 26, 54), (16, 24, 5), INK, rot=(s * -18, 10, 0), bevel=1.5)
        for k in range(2):   # spare rods
            m.push((-42 + 13 * k, s * 40, 50), (s * -8, -12, 0))
            m.cyl((0, 0, 14), 5, 50, GOO, seg=8, bevel=0)
            m.cyl((0, 0, 40), 6, 7, LEAD, seg=8)
            m.pop()
    trefoil(m, (-54, 0, 40), 16, (0, 0, 180))


@new(ground=False)
def MortarBarrel(m):
    m.ball((0, 0, 0), 46, INK)
    m.lathe((0, 0, 0), [(24, -14), (26, 0), (24, 10), (24, 52), (29, 56), (29, 64), (20, 64), (18, 42)], LEAD, seg=14)
    for z in (16, 40):
        m.ring((0, 0, z), 27, 4, 8, YELLOW, seg=14)
    m.cyl((0, 0, 56), 8, 34, GOO, seg=10, bevel=0)     # one in the pipe
    m.cyl((0, 0, 74), 9, 8, LEAD, seg=10)


@new()
def NestBody(m):  # Barrel of Laughs
    drum(m, (-4, 0, 16), 58, 104, PAINT_LIGHT, sign=False)
    m.box((50, 0, 56), (18, 70, 26), INK, bevel=8)
    for i in range(7):   # far too many teeth, in a grin
        y = -27 + 9 * i
        m.box((60, y, 62 + abs(y) * 0.12), (4, 8, 9), TOOTH, bevel=1)
        m.box((60, y, 50 + abs(y) * 0.16), (4, 8, 8), TOOTH, bevel=1)
    for s in SIDES:
        m.ball((50, s * 22, 92), 25, EYE)
        m.box((52, s * 24, 107), (16, 32, 6), INK, rot=(s * 16, 10, 0), bevel=2)
        m.pipe([(56, s * 34, 60), (52, s * 40, 72)], 4, INK, seg=6)
    m.cyl((-4, 0, 121), 48, 6, GOO, seg=16, bevel=0)
    m.cyl((-14, 0, 138), 56, 8, LEAD, (0, -26, 0), seg=16)     # the lid is up
    for s in SIDES:   # someone is looking out
        m.ball((34, s * 8, 128), 9, EYE, seg=8, rings=6)
    m.box((26, 0, 125), (16, 32, 10), INK, bevel=3)
    for a, h in ((100, 60), (190, 80), (250, 46)):
        m.box((60 * cos(radians(a)) - 4, 60 * sin(radians(a)), 122 - h / 2), (10, 18, h), GOO, rot=(0, 0, a), bevel=4)
    for y, r in ((-46, 14), (44, 16)):
        drum(m, (-44, y, 22), r + 6, 50, YELLOW, (0, -10, 0), sign=False)
    trefoil(m, (-62, 0, 66), 26, (0, 0, 180))


# ------------------------------------------------------------------ bosses


@again(more={PAINT_DARK: LEAD})
def BossBody(m):  # The Containment Breach
    m.cyl((-40, 0, 358), 92, 26, CONC, seg=22)
    m.dome((-40, 0, 370), (164, 164, 84), CONC, seg=20)
    m.rock((-10, 26, 420), (104, 96, 84), GOO, rough=0.16)     # where it burst
    for i in range(7):
        a = i * 0.9
        m.rock((-10 + 58 * cos(a), 26 + 52 * sin(a), 424 - 6 * i % 3), (34, 30, 26), CONC_DARK, rough=0.3, detail=1)
    for s in SIDES:
        trefoil(m, (-20, s * 158, 204), 42, (0, 0, 90 * s), thick=5)
        tank(m, (-172, s * 98, 118), 30, 128)
        m.box((158, s * 90, 262), (12, 24, 70), GOO, bevel=4)
    stripes(m, (98, 0, 378), (62, 196, 12), 12)


@again(more={PAINT_DARK: YELLOW})
def BossJaw(m):
    m.box((26, 0, 0), (16, 200, 12), GOO, bevel=2)


@again(more={PALE: YELLOW})
def BossArm(m):
    for y in (-48, 48):
        trefoil(m, (140, y, -78), 34, (0, 0, 90 if y > 0 else -90), thick=4)
    m.pipe([(20, 34, 10), (70, 44, -10), (120, 40, -36)], 7, INK, seg=6)


@again()
def BossTread(m):
    for s in SIDES:
        stripes(m, (0, s * 49, 100), (4, 230, 12), 12, "x")


@again(more={RUST: BRASS})
def MagnetBody(m):  # The Magnetron
    trefoil(m, (90, 0, 82), 18)
    for s in SIDES:
        tank(m, (-88, s * 44, 84), 17, 66, (0, -10, 0))
        m.ball((6, s * 22, 176), 20, GOO_PALE, seg=9, rings=6)


@again(more={PALE: YELLOW})
def MagnetHead(m):
    for i in range(5):
        a = radians(110 + 140 * i / 4)
        m.cyl((30 + 74 * cos(a), 74 * sin(a), 54), 9, 14, LEAD, seg=8)
        m.ball((30 + 74 * cos(a), 74 * sin(a), 64), 13, GOO, seg=8, rings=6)


@again(more={PALE: YELLOW, BLACK: GOO})
def SawWheel(m):  # Atom Splitter
    for i in range(3):   # orbits
        m.push((0, 0, 0), (0, 60 * i, 0))
        m.ring((0, 0, 0), 58, 5, 30, LEAD, "y", seg=18)
        m.pop()


@again()
def SawYoke(m):
    for i in range(3):   # the atom on its head
        m.push((-66, 0, 262), (60 * i, 0, 20))
        m.ring((0, 0, 0), 40, 3, 3, LEAD, (70, 0, 0), seg=18)
        m.ball((0, 38, 0), 10, GOO_PALE, seg=8, rings=6)
        m.pop()
    m.ball((-66, 0, 262), 26, GOO, seg=10, rings=7)
    m.box((-66, 0, 238), (12, 12, 30), LEAD, bevel=1)


@again(more={PAINT_LIGHT: YELLOW})
def SirenBody(m):  # Shift Supervisor: hard hat, tie and a clipboard
    m.box((31, 0, 146), (4, 14, 52), SAFETY, taper=(1, 0.5), rot=(0, 176, 0), bevel=1)
    m.box((40, -46, 128), (6, 44, 58), WOOD, rot=(0, -14, 12), bevel=1.5)
    m.box((44, -46, 126), (3, 36, 46), SUIT, rot=(0, -14, 12), bevel=0.5)
    for i in range(4):
        m.box((46.5 - i * 0.4, -46, 142 - 10 * i), (1.5, 26 - 5 * (i % 2), 3), INK, rot=(0, -14, 12), bevel=0)


@again(more={RED: GOO})
def SirenLamp(m):
    m.ring((0, 0, 2), 42, 14, 5, YELLOW, seg=18)
    m.box((0, 0, 30), (52, 8, 10), YELLOW, bevel=3)


@again(more={PAINT: LEAD})
def BoilerBody(m):  # Coolant Carol
    for a in (50, -50, 130, -130):
        x, y = 108 * cos(radians(a)), 108 * sin(radians(a))
        m.cyl((x, y, 132), 13, 96, GOO, seg=10, bevel=0)
        for z in (84, 180):
            m.cyl((x, y, z), 18, 12, YELLOW, seg=10)
    for s in SIDES:
        m.ring((-84, s * 58, 226), 24, 6, 10, YELLOW, seg=12)
        for k in range(3):   # eyelashes
            m.box((128, s * (28 + 9 * k), 174 + 2 * k), (12, 3, 10), INK, rot=(s * (4 - 14 * k), -30, 0), bevel=0)
    trefoil(m, (112, 0, 200), 17, (0, -30, 0))


@again(more={BRASS: YELLOW})
def BoilerCrown(m):
    for a, x, y, _ in ring_of(7, 22):   # curlers
        m.cyl((x, y, 46), 9, 26, (GOO_DIM, YELLOW)[int(a * 2) % 2], (90, 0, degrees(a)), seg=8)
    m.cyl((0, 0, 56), 9, 26, YELLOW, "x", seg=8)


@again(more={BRASS: LEAD, PAINT: YELLOW, RED: GOO})
def CaroBase(m):  # The Centrifuge
    for a, x, y, _ in ring_of(4, 162, start=pi / 4):
        trefoil(m, (x, y, 53), 20, (0, -90, degrees(a)), thick=3)
    for a, x, y, _ in ring_of(8, 70, start=0.39):
        if abs(y) > 30 or x < 0:
            m.cyl((x, y, 230), 7, 150, GOO, seg=8, bevel=0)


@again(more={BRASS: LEAD, PAINT: YELLOW, CREAM: LEAD})
def CaroTop(m):
    for a, x, y, _ in ring_of(6, 120):
        tank(m, (x, y, 20), 14, 42)
    m.ball((0, 0, 104), 60, GOO, seg=14, rings=10)
    for i in range(3):
        m.push((0, 0, 104), (60 * i, 0, 0))
        m.ring((0, 0, 0), 38, 5, 8, LEAD, seg=18)
        m.pop()


@new(ground=False)
def CaroHorse(m):  # test tubes that swing out. The pole is at the origin
    m.cyl((0, 0, 20), 5, 270, LEAD, seg=10)
    m.box((0, 0, 30), (22, 60, 14), YELLOW, bevel=3)
    for s in SIDES:
        m.push((0, s * 22, 26), (s * 16, 0, 0))
        m.cyl((0, 0, -30), 13, 64, GOO, seg=12, bevel=0)
        m.ball((0, 0, -62), 26, GOO, seg=12, rings=8)
        m.cyl((0, 0, 6), 16, 16, LEAD, seg=12)
        for z in (-14, -44):
            m.ring((0, 0, z), 15, 2.5, 4, LEAD, seg=12)
        m.pop()
    m.ball((14, 0, 32), 13, EYE, seg=8, rings=6)


@again()
def DredgeBody(m):  # The Cleanup Crew
    for x, y in ((-104, -86), (-50, -86), (-104, -28), (-50, -28)):
        drum(m, (x, y, 272), 25, 60, YELLOW, leak=(x + y) % 4 == 0)
    trefoil(m, (-30, 120, 176), 44, (0, 0, 90), thick=5)
    trefoil(m, (-30, -120, 176), 44, (0, 0, -90), thick=5)
    m.pipe([(120, 104, 230), (134, 118, 190), (100, 126, 150)], 9, INK, seg=7)
    m.box((118, 60, 262), (8, 96, 10), SAFETY, bevel=2)


@again(more={PAINT: YELLOW})
def DredgeArm(m):
    m.pipe([(20, -22, 34), (56, -26, 96), (108, -26, 128), (170, -22, 84)], 7, GOO, seg=6)


@again(more={PAINT: LEAD, PALE: YELLOW})
def DredgeBucket(m):
    m.box((18, 0, -46), (58, 106, 20), GOO, bevel=6)
    drum(m, (30, -22, -60), 21, 52, YELLOW, (18, 30, 0), sign=False)
    m.ball((14, 30, -34), 24, GOO_PALE, seg=8, rings=6)


@again(more={HAZARD: YELLOW, PALE: GOO_DIM})
def RexBody(m):  # Rad Rex
    for i in range(6):   # spinal plates that light up
        x = 124 - 44 * i
        if abs(x + 4) > 44:
            z = 142 - 4 * abs(i - 1.5) ** 1.6
            m.poly((x, 0, z), [(-26, -14), (26, -14), (13, 22), (0, 46), (-13, 22)], 7, GOO, rot=(0, -16, 90), bevel=1.5)
    for s in SIDES:
        trefoil(m, (30, s * 88, 30), 24, (0, 0, 90 * s), thick=4)
        for x, z, d in ((90, 86, 24), (-46, 40, 30), (-20, -20, 22), (70, 14, 18)):
            m.ball((x, s * (84 - abs(x) * 0.32), z), d, GOO_PALE, seg=8, rings=6)
    # it grew a second one, and it is hungry
    m.horn([(-60, 52, 62), (-76, 96, 84), (-56, 122, 112)], 20, PAINT, seg=8)
    m.box((-40, 124, 122), (54, 34, 24), PAINT, rot=(0, -8, 14), bevel=7)
    for s in SIDES:
        m.ball((-28, 124 + s * 14, 132), 11, EYE, seg=8, rings=6)


@again()
def RexHead(m):
    m.ball((52, 0, 72), 34, EYE, seg=12, rings=8)     # and a third eye
    m.box((50, 0, 88), (36, 40, 10), PAINT_DARK, bevel=3)
    for s in SIDES:
        m.ball((96, s * 38, 34), 16, GOO_PALE, seg=8, rings=6)
        m.box((140, s * 34, -6), (12, 8, 38), GOO, bevel=3)


@again()
def RexJaw(m):
    for x, h in ((70, 40), (110, 58)):
        m.box((x, 22, -20 - h / 2), (10, 12, h), GOO, bevel=4)


@again(more={PAINT_DARK: LEAD})
def RexLeg(m):
    m.ring((-12, 0, -128), 30, 7, 20, YELLOW, (0, 26, 0), seg=14)
    m.ball((20, 26, 8), 26, GOO_PALE, seg=8, rings=6)


@again(more={PALE: YELLOW, STEEL: GOO})
def RexTail(m):
    for i in range(4):
        m.ball((-30 - 40 * i, 38 - 8 * i, 14 + 6 * i), 18 - 2 * i, GOO_PALE, seg=8, rings=6)


@again(more={PAINT_DARK: Mat((0.035, 0.05, 0.045), wear=2.2), BRASS: YELLOW})
def LordBody(m):  # The Shareholder
    m.box((101, 0, 188), (8, 40, 22), SAFETY, bevel=3)     # a proper tie
    m.poly((106, 0, 150), [(-12, 30), (12, 30), (20, -22), (0, -44), (-20, -22)], 8, SAFETY, bevel=1.5)
    for s in SIDES:
        m.box((92, s * 74, 160), (20, 30, 84), INK, rot=(s * 14, 0, 0), bevel=5)
        for k in range(3):   # dividends
            m.box((60 - 40 * k, s * 122, 60), (28, 6, 44), Mat((0.15, 0.55, 0.22), wear=1), rot=(s * -8, 0, 0), bevel=0.5)
        tank(m, (-112, s * 56, 60), 24, 110)
    trefoil(m, (-106, 0, 100), 40, (0, 0, 180), thick=5)


@new(ground=False)
def LordHead(m):  # a cooling tower in a top hat's place. Neck at the origin
    m.cyl((0, 0, 4), 36, 16, LEAD, seg=16)
    m.lathe((4, 0, 10), [(66, 0), (58, 26), (50, 58), (47, 88), (50, 112), (56, 130), (48, 130), (44, 112)], CONC, seg=22)
    for z, r in ((22, 65), (96, 50), (138, 57)):
        m.ring((4, 0, z), r, 6, 7, CONC_DARK, seg=22)
    for a, x, y, _ in ring_of(11, 57):
        m.box((x + 4, y, 122), (7, 13, 22), SAFETY if int(a * 3) % 2 else SUIT, rot=(0, 6, degrees(a)), bevel=1)
    m.cyl((4, 0, 130), 46, 6, GOO, seg=20, bevel=0)
    for x, y, z, d in ((0, 0, 150, 62), (18, 16, 176, 50), (-14, -10, 196, 40)):   # steam, of a kind
        m.ball((x, y, z), d, Mat((0.40, 0.62, 0.30), glow=0.25, wear=1), seg=10, rings=7)
    for s in SIDES:
        m.box((54, s * 21, 76), (14, 30, 22), INK, bevel=3)
        m.box((61, s * 21, 76), (4, 24, 15), EYE, bevel=1)
        m.box((60, s * 23, 92), (16, 40, 8), CONC_DARK, rot=(s * -20, 8, 0), bevel=2)
        m.pipe([(62, s * 4, 52), (66, s * 20, 50), (62, s * 32, 60)], 5, SUIT, seg=7)     # moustache
    m.ring((63, 21, 76), 19, 3, 4, YELLOW, "x", seg=16)     # monocle
    m.pipe([(62, 40, 74), (56, 52, 46), (40, 56, 20)], 1.6, YELLOW, seg=5)
    m.box((62, 0, 36), (14, 46, 18), INK, bevel=4)
    for i in range(5):
        m.box((69, -16 + 8 * i, 40), (4, 7, 8), Mat((0.75, 0.5, 0.05), metal=0.7), bevel=1)


@again(more={PAINT_DARK: Mat((0.035, 0.05, 0.045), wear=2.2), CREAM: INK})
def LordArm(m):
    m.ring((82, 0, -84), 32, 7, 8, YELLOW, (0, 126, 0), seg=14)


@again(more={PAINT_DARK: Mat((0.035, 0.05, 0.045), wear=2.2)})
def LordLeg(m):
    m.box((40, 0, -116), (112, 62, 8), GOO, bevel=2)


@again(more={BRASS: LEAD, STEEL: YELLOW})
def LordCane(m):  # a fuel rod for a walking stick
    m.cyl((0, 0, -50), 14, 150, GOO, seg=10, bevel=0)
    for z in (-128, -76, -24, 26):
        m.ring((0, 0, z), 18, 6, 10, LEAD, seg=10)


@again(more={BRASS: YELLOW, (0.22, 0.09, 0.03): LEAD})
def LordCase(m):
    trefoil(m, (23, 0, -66), 26, thick=3)
    m.box((4, 40, -92), (12, 16, 60), GOO, bevel=4)


# ------------------------------------------------------------------ the newcomers


@again(more={(0.42, 0.26, 0.10): Mat((0.20, 0.23, 0.10), wear=1.4)})
def BanditBody(m):  # Fuel Thief
    for y, r in ((-12, -18), (2, 0), (14, 16)):
        m.push((-26, y, 92), (r, -22, 0))
        m.cyl((0, 0, 12), 5, 44, GOO, seg=8, bevel=0)
        m.cyl((0, 0, 36), 6.5, 8, LEAD, seg=8)
        m.pop()
    trefoil(m, (-54, 0, 70), 15, (0, 0, 180))


@new()
def SlinkerBody(m):  # Half-There: half of it is glass
    m.box((16, 0, 40), (44, 32, 20), PAINT, taper=(0.8, 0.5), bevel=4)
    m.box((-16, 0, 40), (30, 28, 17), GOO_DIM, taper=(0.8, 0.5), bevel=4)
    m.box((40, 0, 41), (26, 24, 14), PAINT_DARK, taper=(0.6, 0.5), bevel=3)
    for s in SIDES:
        m.ball((47, s * 7, 46), (13, 8, 7), EYE, seg=8, rings=6)
        m.box((58, s * 8, 32), (26, 3, 6), LEAD, rot=(0, 10, s * -10), taper=(0.4, 0.4), bevel=0.8)
        m.box((8, s * 18, 52), (34, 3, 20), PAINT, rot=(s * -35, 0, 0), taper=(0.5, 0.8), bevel=1)
        m.box((-24, s * 18, 52), (24, 3, 18), GOO_DIM, rot=(s * -35, 0, 0), taper=(0.5, 0.8), bevel=1)
    for i in range(3):   # coils that do the trick
        m.ring((18 - 18 * i, 0, 42), 23 - i, 3, 4, LEAD, "x", seg=14)
        m.ball((18 - 18 * i, 0, 64 - i), 8, GOO_PALE, seg=8, rings=6)
    m.pipe([(-30, 0, 42), (-44, 0, 52), (-50, 0, 70)], 3, GOO_DIM, seg=6)
    m.ball((-50, 0, 74), 11, GOO, seg=8, rings=6)


@again(more={PAINT_LIGHT: YELLOW, PAINT_DARK: YELLOW})
def RiotBody(m):  # Blast Door
    trefoil(m, (-34, 0, 80), 18, (0, 0, 180))


@new(ground=False)
def RiotShield(m):  # a vault door from the control room
    m.poly((0, 0, 0), [(-46, -50), (46, -50), (50, -20), (50, 34), (36, 50), (-36, 50), (-50, 34), (-50, -20)], 10, LEAD, bevel=2.5)
    m.cyl((5, 0, 2), 36, 8, PAINT, "x", seg=20, bevel=2)
    trefoil(m, (10, 0, 2), 30, thick=3)
    for a, y, z, _ in ring_of(8, 41):
        m.cyl((7, y, z + 2), 4, 6, PALE, "x", seg=6)
    stripes(m, (6, 0, -43), (4, 88, 9), 9)
    m.box((6, 0, 43), (6, 48, 7), GOO, bevel=1)
    for s in SIDES:
        m.box((6, s * 47, 6), (8, 7, 26), YELLOW, bevel=1.5)


@new()
def OilerBody(m):  # Leaky Pete
    m.box((-2, 0, 26), (92, 58, 12), INK, bevel=3)
    m.cyl((-10, 0, 62), 30, 62, GOO, "x", seg=16, bevel=0)
    for x in (-42, 22):
        m.ball((x, 0, 62), (28, 64, 64), PAINT, seg=16, rings=10)
    for x in (-30, -10, 10):
        m.ring((x, 0, 62), 34, 4, 6, LEAD, "x", seg=16)
    m.box((38, 0, 46), (22, 46, 28), PAINT_DARK, taper=(0.85, 0.9), bevel=4)
    for s in SIDES:
        m.ball((49, s * 13, 53), 16, EYE, seg=10, rings=7)
        m.pipe([(-34, s * 24, 44), (-50, s * 26, 34), (-54, s * 20, 14)], 5, LEAD, seg=7)
        m.ball((-54, s * 20, 10), 15, GOO, seg=9, rings=6)
        m.box((-6, s * 31, 44), (12, 5, 40), GOO, bevel=2.4)
    m.box((51, 0, 39), (4, 24, 6), INK, bevel=1)
    m.cyl((-8, 0, 98), 11, 12, LEAD)
    m.cyl((-8, 0, 108), 16, 4, YELLOW, seg=3)
    m.box((-10, 0, 94), (28, 16, 4), SUIT, rot=(0, 0, 30), bevel=1)     # a plaster on it
    m.pipe([(38, 0, 62), (52, 0, 72), (64, 0, 64)], 6, LEAD, seg=7)
    m.ball((66, 0, 58), 12, GOO, seg=8, rings=6)


@again(more={HAZARD: YELLOW})
def LongshotBody(m):  # X-Ray
    m.cyl((58, 0, 98), 9, 52, GOO, "x", seg=10, bevel=0)
    for x in (40, 58, 76):
        m.ring((x, 0, 98), 13, 4, 5, LEAD, "x", seg=12)
    m.lathe((92, 0, 98), [(7, 0), (20, 14), (22, 18), (18, 18), (6, 6)], LEAD, "x", seg=14)
    m.box((-18, 24, 104), (40, 4, 34), INK, bevel=1)     # a picture of somebody's ribs
    m.box((-18, 26.5, 104), (3, 1, 28), GOO_PALE, bevel=0)
    for z in (94, 101, 108, 115):
        m.box((-18, 26.5, z), (24, 1, 2.6), GOO_PALE, bevel=0)


@new()
def HatchBody(m):  # Waste Truck
    m.box((-6, 0, 38), (136, 74, 12), INK, bevel=3)
    m.box((46, 0, 78), (48, 88, 68), YELLOW, taper=(0.86, 0.92), bevel=9)
    m.box((66, 0, 94), (10, 72, 24), INK, rot=(0, -10, 0), bevel=3)
    for s in SIDES:
        m.ball((68, s * 18, 94), 19, EYE, seg=10, rings=7)
        m.box((70, s * 20, 107), (12, 28, 5), INK, rot=(s * -18, 8, 0), bevel=1.5)
        m.ball((68, s * 32, 60), 11, SAFETY, seg=8, rings=6)
        m.box((-32, s * 44, 72), (88, 5, 34), PAINT, bevel=2)
        stripes(m, (-32, s * 47, 58), (2, 80, 8), 8, "x")
    m.box((71, 0, 58), (6, 46, 14), INK, bevel=2)
    for i in range(5):
        m.box((74, -16 + 8 * i, 58), (3, 5, 12), LEAD, bevel=0.8)
    m.box((-78, 0, 72), (5, 88, 34), PAINT, rot=(0, 24, 0), bevel=2)
    for x, y, k in ((-10, -22, 1), (-10, 22, 0), (-50, -22, 0), (-50, 22, 1)):
        drum(m, (x, y, 46), 19, 60, YELLOW, sign=False, leak=bool(k))
    m.cyl((-30, 4, 122), 18, 46, YELLOW, (90, 0, 30), seg=12, bevel=1)
    m.cyl((44, 0, 118), 9, 12, SAFETY, seg=10)
    m.box((-50, 0, 48), (60, 80, 8), GOO, bevel=2)


@new(ground=False)
def PinballBody(m):  # Loose Neutron
    m.ball((0, 0, 0), 62, GOO, seg=16, rings=11)
    for i in range(3):   # orbits
        m.push((0, 0, 0), (0, 60 * i, 0))
        m.ring((0, 0, 0), 50, 6, 13, PAINT, "y" if i == 0 else (90, 30 * i, 0), seg=22)
        m.ball((47, 0, 0), 17, LEAD, seg=9, rings=6)
        m.pop()
    m.ring((0, 0, 0), 49, 6, 11, PAINT, seg=22)
    m.ring((0, 0, 0), 49, 6, 11, LEAD, "x", seg=22)
    for s in SIDES:
        m.cyl((0, s * 38, 0), 16, 18, INK, "y", seg=12)
        m.cyl((0, s * 48, 0), 11, 4, EYE, "y", seg=12, bevel=0)


@again(more={PAINT_DARK: YELLOW})
def DataCenterBody(m):
    m.ball((-10, 0, 112), (56, 60, 26), GOO, seg=12, rings=8)
    for y, h in ((-30, 50), (4, 70), (28, 38)):
        m.box((34, y, 112 - h / 2), (6, 11, h), GOO, bevel=2.4)
    for s in SIDES:
        trefoil(m, (0, s * 42, 62), 17, (0, 0, 90 * s))


# ------------------------------------------------------------------ the trap


@new()
def Vent(m):  # radius 100: a manhole that no longer wants to be one
    m.crag((0, 0, 0), [(112, 0), (104, 6), (88, 8)], CONC_DARK, seg=20, rough=0.06)
    m.cyl((0, 0, 4), 82, 6, INK, seg=22, bevel=0)
    m.cyl((0, 0, 6), 70, 4, GOO, seg=22, bevel=0)
    m.ring((0, 0, 9), 88, 14, 8, LEAD, seg=22)
    for i in range(12):
        a = 2 * pi * i / 12
        if i % 2:
            m.box((81 * cos(a), 81 * sin(a), 14), (13, 36, 2), YELLOW, rot=(0, 0, degrees(a)), bevel=0)
    for a, x, y, _ in ring_of(3, 40, start=0.4):
        m.box((x, y, 11), (62, 38, 5), LEAD, rot=(4, 6, degrees(a)), taper=(0.96, 0.5), bevel=1)
    m.cyl((0, 0, 14), 20, 6, LEAD, seg=6)
    for a, x, y, _ in ring_of(6, 97):
        m.cyl((x, y, 9), 5, 10, PALE, seg=6)


# ------------------------------------------------------------------ the place


@new()
def WallPanel(m):  # 440 along y, front faces -x: concrete blocks with a fence on top
    for i in range(3):
        y = -146.5 + 146.5 * i
        m.box((4, y, 58), (70, 143, 116), PAINT, taper=(0.62, 1), bevel=7)
        m.box((-24, y, 58), (6, 60, 7), CONC_DARK, rot=(0, -10, 0), bevel=1)
        for k in range(3):
            m.rock((-30 + 4 * k, y - 50 + 45 * k, 4), (26, 34, 18), CONC_DARK, rough=0.3, detail=1)
    for i in range(20):
        m.box((-36, -209 + 22 * i, 22), (5, 20, 24), YELLOW if i % 2 else INK, rot=(0, -10, 0), bevel=0)
    for y in (-216, -72, 72, 216):
        m.cyl((8, y, 160), 6, 140, LEAD, seg=7, bevel=0)
        m.pipe([(8, y, 226), (-14, y, 250)], 5, LEAD, seg=6)
    for z in (124, 224):
        m.cyl((8, 0, z), 3.4, 436, LEAD, "y", seg=6, bevel=0)
    for i in range(-14, 15):   # chain link
        m.box((8, 15 * i, 174), (1.6, 2, 134), LEAD, rot=(44, 0, 0), bevel=0) if abs(15 * i) < 168 else None
        m.box((8, 15 * i, 174), (1.6, 2, 134), LEAD, rot=(-44, 0, 0), bevel=0) if abs(15 * i) < 168 else None
    for k in range(3):   # barbed wire
        z, x = 232 + 9 * k, 2 - 8 * k
        m.cyl((x, 0, z), 1.5, 436, PALE, "y", seg=5, bevel=0)
        for i in range(15):
            m.box((x, -205 + 29 * i, z), (2, 2, 12), PALE, rot=(40 * (i % 2) - 20, 30, 0), bevel=0)
    m.poly((-2, 20, 178), [(-32, -26), (32, -26), (32, 26), (-32, 26)], 3, YELLOW, bevel=0.8)
    trefoil(m, (-4.5, 20, 182), 20, (0, 0, 180), plate=None, thick=2)
    m.box((-5, 20, 157), (1.5, 50, 5), INK, bevel=0)
    m.box((-30, -100, 100), (12, 22, 60), GOO, rot=(0, -10, 0), bevel=5)     # something seeps through
    m.box((-36, -100, 60), (10, 12, 70), GOO, rot=(0, -10, 0), bevel=4)
    m.box((-28, 0, 119), (6, 420, 4), GOO_DIM, bevel=0)


@new()
def Floodlight(m):  # one in each corner
    m.box((0, 0, 30), (190, 190, 60), CONC, taper=(0.9, 0.9), bevel=8)
    stripes(m, (0, 0, 64), (150, 150, 6), 10)
    for x in SIDES:
        for y in SIDES:
            m.cyl((x * 34, y * 34, 250), 7, 390, LEAD, (y * 2.4, x * -2.4, 0), seg=7, bevel=0)
    for i in range(5):
        z = 90 + 74 * i
        for k in range(4):
            m.push((0, 0, z), (0, 0, 90 * k))
            m.box((38 - 1.5 * i, 0, 37), (4, 4, 104), LEAD, rot=(40 if i % 2 else -40, 0, 0), bevel=0)
            m.box((38 - 1.5 * i, 0, 0), (5, 78 - 3 * i, 5), LEAD, bevel=0)
            m.pop()
    m.push((0, 0, 462), (0, 0, 225))     # looks back at the arena
    m.box((0, 0, 0), (26, 170, 104), PAINT, rot=(0, 24, 0), bevel=6)
    for y in (-54, 0, 54):
        for z in (-25, 25):
            m.push((14, y, z), (0, 24, 0))
            m.cyl((4, 0, 0), 23, 14, INK, "x", seg=12)
            m.cyl((12, 0, 0), 19, 5, Mat((0.80, 1.0, 0.62), glow=1), "x", seg=12, bevel=0)
            m.pop()
    m.pop()
    m.cyl((0, 0, 530), 14, 34, SAFETY, seg=10)
    m.box((-60, 60, 110), (60, 40, 90), YELLOW, bevel=5)
    trefoil(m, (-60, 81, 116), 20, (0, 0, 90), plate=None)


@new()
def Rubble(m):  # broken concrete, about 200 high
    for i in range(15):
        a, r = i * 2.4, 170 * ((i + 0.4) / 15) ** 0.5
        h = 170 * (1 - (r / 200) ** 1.3)
        m.box((r * cos(a), r * sin(a), h * 0.5 + 12), (110 - 3 * i, 84, max(38, h * 0.7)), PAINT if i % 3 else CONC_DARK, rot=(24 * sin(i * 2), 22 * cos(i * 3), 47 * i), bevel=5)
    for i in range(14):   # bent bars
        a, r = i * 1.7, 40 + 7 * i
        x, y, z = r * cos(a), r * sin(a), 130 * (1 - r / 190)
        m.pipe([(x, y, z), (x * 1.15, y * 1.15, z + 58), (x * 1.5 + 14, y * 1.5, z + 84)], 3, Mat((0.26, 0.10, 0.04), wear=1.6), seg=5)
    m.box((30, 20, 150), (190, 54, 26), PAINT, rot=(14, -34, 40), bevel=4)
    m.box((-70, -90, 60), (50, 60, 12), GOO, rot=(8, 6, 0), bevel=5)
    m.pipe([(60, -110, 40), (0, -120, 96), (-70, -70, 110)], 15, YELLOW, seg=9)


@new()
def Tree(m):  # nothing has grown here for a while
    m.horn([(0, 0, -6), (10, 4, 90), (-6, 14, 180), (14, 6, 280), (4, -8, 380)], 24, PAINT, seg=8)
    for i, (z, a, l) in enumerate(((110, 0.4, 100), (160, 2.6, 130), (200, 4.6, 120), (240, 1.4, 110), (280, 3.4, 90), (310, 5.4, 80))):
        x, y = l * cos(a), l * sin(a)
        m.horn([(0, 4, z), (x * 0.5, y * 0.5, z + 26), (x * 0.85, y * 0.85, z + 74), (x * 1.15, y * 1.1, z + 92)], 10 - i * 0.8, PAINT, seg=6)
        m.horn([(x * 0.5, y * 0.5, z + 26), (x * 0.8 - y * 0.3, y * 0.8 + x * 0.3, z + 40), (x * 0.95 - y * 0.5, y * 0.95 + x * 0.5, z + 78)], 5.5, PAINT, seg=5)
    for a, x, y, _ in ring_of(5, 40):
        m.horn([(x * 0.3, y * 0.3, 24), (x, y, 8), (x * 1.7, y * 1.7, -6)], 13, PAINT, seg=6)
    m.ball((14, 14, 120), 20, GOO_DIM, seg=8, rings=6)
    m.ball((-12, 22, 196), 15, GOO_DIM, seg=8, rings=6)


@new()
def Barrels(m):  # a spill
    m.crag((10, 0, 0), [(150, 0), (140, 5), (110, 7)], GOO, seg=18, rough=0.16)
    for x, y, k in ((-50, -30, 0), (-46, 40, 1), (8, -62, 0)):
        drum(m, (x, y, 0), 31, 92, PAINT, (0, 0, 50 * x), leak=bool(k))
    drum(m, (-44, 0, 94), 30, 88, PAINT, (3, 4, 20))
    drum(m, (100, 10, 30), 30, 88, PAINT, (4, -92, 30))
    drum(m, (34, 64, 31), 30, 88, PAINT, (90, 0, 70))
    m.ball((14, 20, 6), (40, 40, 16), GOO_PALE, seg=9, rings=6)


@new()
def Truck(m):  # an abandoned army lorry, 460 long
    m.box((0, 0, 58), (440, 120, 22), INK, bevel=4)
    m.box((150, 0, 116), (130, 156, 110), PAINT, taper=(0.86, 0.94), bevel=12)
    m.box((212, 0, 90), (66, 140, 60), PAINT, bevel=10)
    m.box((206, 0, 146), (14, 130, 44), Mat((0.03, 0.05, 0.045), metal=0.4), rot=(0, -12, 0), bevel=3)
    m.box((-76, 0, 88), (270, 164, 34), PAINT_DARK, bevel=4)
    for i in range(5):   # ribs, the canvas is mostly gone
        x = -198 + 60 * i
        m.pipe([(x, -78, 100), (x, -78, 190), (x, -40, 222), (x, 40, 222), (x, 78, 190), (x, 78, 100)], 4, LEAD, seg=6)
    m.box((-150, 0, 224), (120, 90, 3), PAINT_LIGHT, rot=(3, 4, 0), bevel=0)
    m.box((-150, 66, 186), (120, 3, 76), PAINT_LIGHT, rot=(24, 0, 3), bevel=0)
    for x in (-150, -70, 176):
        for s in SIDES:
            m.cyl((x, s * 78, 40), 41, 32, RUBBER, "y", seg=16)
            m.cyl((x, s * 80, 40), 21, 34, LEAD, "y", seg=10)
    for s in SIDES:
        m.cyl((246, s * 50, 92), 14, 6, SUIT, "x", seg=12)
        trefoil(m, (150, s * 78, 112), 28, (0, 0, 90 * s), thick=3)
    m.box((250, 0, 58), (16, 160, 22), LEAD, bevel=4)
    drum(m, (-60, 20, 104), 30, 88, YELLOW, leak=True)
    drum(m, (-130, -30, 104), 30, 88, YELLOW)


@new()
def Sign(m):  # keep out, 400 high
    for s in SIDES:
        m.cyl((0, s * 74, 160), 7, 330, LEAD, (s * 1.5, 0, 0), seg=8, bevel=0)
    m.poly((8, 0, 250), [(-112, -92), (112, -92), (112, 92), (-112, 92)], 6, PAINT, rot=(4, 0, 0), bevel=3)
    m.push((12, 0, 268), (4, 0, 0))
    trefoil(m, (0, 0, 0), 66, plate=None, thick=4)
    m.pop()
    for k, w in ((0, 150), (1, 104)):
        m.box((13, 0, 190 - 16 * k), (3, w, 9), INK, rot=(4, 0, 0), bevel=0)
    for i in range(9):
        a = i * 2.4
        m.cyl((13, 80 * cos(a), 250 + 66 * sin(a)), 3 + i % 3, 4, INK, "x", seg=7, bevel=0)


@new()
def Pylon(m):  # leaning, 900 high, wires gone
    for x in SIDES:
        for y in SIDES:
            m.pipe([(x * 100, y * 100, 0), (x * 34, y * 34, 520), (x * 16, y * 16, 900)], 9, PAINT, seg=6)
    for i in range(8):
        z, z2 = 60 + 104 * i, 164 + 104 * i
        r = lambda q: 100 - 66 * q / 520 if q < 520 else 34 - 18 * (q - 520) / 380
        a, b = r(z), r(min(z2, 900))
        for k in range(4):
            m.push((0, 0, 0), (0, 0, 90 * k))
            m.pipe([(a, -a, z), (b, b, z2)], 4, PAINT, seg=4)
            m.pipe([(a, a, z), (b, -b, z2)], 4, PAINT, seg=4)
            m.pop()
    for z, w in ((560, 270), (690, 220), (810, 160)):
        droop = 12 if z == 690 else 0
        m.box((0, 0, z), (24, 2 * w, 14), PAINT, rot=(droop, 0, 0), taper=(0.6, 1), bevel=2)
        for s in SIDES:
            for k in range(3):
                m.cyl((0, s * (w - 12), z - 18 - 12 * k + s * droop * 3.6), 10, 6, SUIT, seg=8, bevel=0)
            m.pipe([(0, s * (w - 12), z - 50), (30, s * (w + 30), z - 230), (10, s * (w + 60), z - 420)], 2.5, INK, seg=4)


@new()
def Reactor(m):  # reactor building number nine, open to the sky. The core sits at 330
    m.box((0, 0, 70), (640, 760, 140), CONC, bevel=10)
    m.cyl((0, 0, 210), 250, 180, PAINT, seg=30, bevel=6)
    for z in (150, 220, 290):
        m.ring((0, 0, z), 258, 14, 14, CONC_DARK, seg=30)
    n = 26
    for i in range(n):   # what is left of the dome, lowest at the front
        a = 2 * pi * i / n
        front = 0.5 + 0.5 * cos(a - 0.2)
        h = 230 * (1 - front) ** 0.8 + 34 + 26 * sin(i * 2.9)
        steps = max(1, int(h // 60))
        for k in range(steps):
            t0 = k * 60 / 330
            r = 250 * cos(t0 * 1.1)
            z = 300 + 250 * sin(t0 * 1.1) + 22
            m.box((r * cos(a), r * sin(a), z), (22, 2 * pi * r / n * 1.03, 66), PAINT if (i + k) % 5 else CONC_DARK, rot=(0, -degrees(t0 * 1.1), degrees(a)), bevel=2)
        if i % 2 == 0:
            r = 250 * cos(steps * 60 / 330 * 1.1)
            z = 300 + 250 * sin(steps * 60 / 330 * 1.1)
            m.pipe([(r * cos(a), r * sin(a), z), (r * 0.94 * cos(a), r * 0.94 * sin(a), z + 44), (r * 1.04 * cos(a), r * 1.04 * sin(a), z + 78)], 4, Mat((0.28, 0.10, 0.04), wear=1.6), seg=5)
    m.cyl((0, 0, 302), 236, 10, INK, seg=30, bevel=0)
    m.cyl((0, 0, 308), 130, 8, GOO, seg=26, bevel=0)
    for i in range(24):   # fuel channels, some shot out
        a, r = i * 2.4, 118 * ((i + 0.5) / 24) ** 0.5
        h = 40 + 46 * ((i * 7) % 5)
        m.cyl((r * cos(a), r * sin(a), 308 + h / 2), 9, h, GOO if i % 3 else LEAD, (6 * sin(i), 6 * cos(i), 0), seg=8, bevel=0)
    for i in range(9):   # the lid, thrown aside
        m.push((-120, 200, 440), (52, 14, 0))
        m.pop()
    m.cyl((60, 250, 330), 128, 34, CONC_DARK, (58, 18, 0), seg=24)
    trefoil(m, (252, 0, 210), 78, plate=YELLOW, thick=10)
    m.box((254, 0, 96), (20, 210, 92), INK, bevel=4)
    stripes(m, (264, 0, 148), (8, 230, 14), 14)
    for s in SIDES:   # annexes and pipes
        m.box((60, s * 330, 180), (300, 150, 220), PAINT, bevel=6)
        for k in range(4):
            m.box((-40 + 66 * k, s * 406, 200), (36, 6, 50), GOO if (k + s) % 3 == 0 else INK, bevel=0)
        m.pipe([(240, s * 180, 60), (300, s * 210, 60), (330, s * 300, 90), (330, s * 390, 30)], 24, YELLOW if s > 0 else LEAD, seg=10)
        for k in range(7):
            a = k * 2.4
            m.box((330 + 90 * cos(a), s * 230 + 110 * sin(a), 26), (80, 64, 50), PAINT if k % 2 else CONC_DARK, rot=(20 * sin(k), 20 * cos(k * 2), 50 * k), bevel=4)
    m.lathe((-240, -300, 100), [(34, 0), (26, 420), (30, 430), (22, 430)], SUIT, seg=14)     # the famous chimney
    for k in range(4):
        m.ring((-240, -300, 200 + 90 * k), 34 - 2 * k, 6, 40, SAFETY, seg=14)


def tower(m, seg=36, broken=False):
    prof = [(330, 40), (296, 140), (262, 260), (236, 390), (222, 520), (224, 640), (240, 780)]
    for k, ((r0, z0), (r1, z1)) in enumerate(zip(prof, prof[1:])):
        for i in range(seg):
            a, b = 2 * pi * i / seg, 2 * pi * (i + 1) / seg
            if broken:
                top = 380 + 300 * abs(sin(a * 0.5 + 0.35)) + 60 * sin(i * 2.3)
                if z0 > top:
                    continue
            mid = (a + b) / 2
            r, z = (r0 + r1) / 2, (z0 + z1) / 2
            lean = degrees(__import__("math").atan2(r1 - r0, z1 - z0))
            band = k == len(prof) - 2 and not broken
            m.box((r * cos(mid), r * sin(mid), z), (13, 2 * pi * max(r0, r1) / seg * 1.02, (z1 - z0) * 1.05), (SAFETY if (i // 3) % 2 else SUIT) if band else PAINT if (i * 5 + k * 3) % 11 else CONC_DARK, rot=(0, lean, degrees(mid)), bevel=0)
    for a, x, y, _ in ring_of(seg, 334):   # legs
        m.box((x, y, 22), (12, 10, 66), CONC_DARK, rot=(26 if int(a * 10) % 2 else -26, 0, degrees(a)), bevel=0)


@new()
def Tower(m):  # cooling tower, 780 to the rim
    tower(m)
    m.cyl((0, 0, 60), 300, 10, INK, seg=28, bevel=0)
    m.cyl((0, 0, 700), 214, 6, GOO_DIM, seg=28, bevel=0)
    trefoil(m, (246, 0, 380), 74, (0, -9, 0), thick=8)


@new()
def TowerBroken(m):
    tower(m, broken=True)
    m.cyl((0, 0, 50), 296, 16, GOO_DIM, seg=28, bevel=0)
    for i in range(20):
        a, r = i * 2.4, 300 + 14 * i
        m.box((r * cos(a * 0.35 - 1.2), r * sin(a * 0.35 - 1.2), 36), (110, 90, 60 + 20 * (i % 3)), PAINT if i % 3 else CONC_DARK, rot=(20 * sin(i), 20 * cos(i), 40 * i), bevel=4)
    for i in range(10):
        a = 0.5 * i
        m.pipe([(232 * cos(a), 232 * sin(a), 440), (236 * cos(a), 236 * sin(a), 540 + 40 * sin(i * 3)), (260 * cos(a), 260 * sin(a), 590 + 40 * sin(i * 3))], 4, Mat((0.28, 0.10, 0.04), wear=1.6), seg=4)


@new()
def Hall(m):  # the turbine hall: long, low, half the roof gone
    m.box((0, 0, 120), (260, 900, 240), PAINT, bevel=6)
    for i in range(11):
        y = -410 + 82 * i
        lit = (i * 5) % 4 == 0
        m.box((131, y, 160), (6, 46, 84), GOO if lit else INK, bevel=0)
        m.box((131, y, 58), (6, 46, 40), INK, bevel=0)
        m.box((134, y + 41, 120), (14, 10, 244), CONC_DARK, bevel=1)
    for i in range(10):
        if i in (3, 4, 7):   # bare trusses
            m.pipe([(-126, -405 + 90 * i, 240), (0, -405 + 90 * i, 300), (126, -405 + 90 * i, 240)], 8, Mat((0.28, 0.10, 0.04), wear=1.6), seg=5)
            continue
        for s in SIDES:
            m.box((s * 64, -405 + 90 * i, 268), (144, 86, 9), CONC_DARK, rot=(0, s * 24, 0), bevel=1)
    for k in range(3):
        m.lathe((-60, -300 + 260 * k, 230), [(26, 0), (22, 200), (26, 206), (18, 206)], LEAD, seg=12)
    m.pipe([(150, -430, 40), (190, -300, 40), (190, 300, 40), (150, 430, 60)], 26, YELLOW, seg=10)
    trefoil(m, (140, 0, 214), 46, thick=8)


@new()
def FerrisWheel(m):  # the town next door had a fair. 700 high
    for s in SIDES:
        for x in SIDES:
            m.pipe([(x * 170, s * 60, 0), (0, s * 42, 370)], 13, PAINT, seg=6)
        m.push((0, s * 34, 370))
        m.ring((0, 0, 0), 316, 12, 10, PAINT, "y", seg=32)
        m.ring((0, 0, 0), 210, 8, 8, PAINT, "y", seg=28)
        for i in range(12):
            m.push((0, 0, 0), (0, 30 * i, 0))
            m.box((156, 0, 0), (312, 6, 6), PAINT, bevel=0)
            m.pop()
        m.pop()
    m.cyl((0, 0, 370), 30, 110, LEAD, "y", seg=12)
    for i in range(12):
        if i in (2, 7):
            continue
        a = radians(30 * i)
        x, z = 312 * cos(a), 370 + 312 * sin(a)
        c = (YELLOW, SAFETY, Mat((0.10, 0.28, 0.34), wear=1.6))[i % 3]
        m.box((x, 0, z - 44), (58, 56, 34), c, rot=(0, 9 * sin(i * 3), 0), bevel=5)
        m.box((x, 0, z - 6), (62, 60, 6), c, bevel=2)
        m.box((x, 0, z - 22), (5, 5, 40), LEAD, bevel=0)
    m.box((250, 90, 24), (58, 56, 34), YELLOW, rot=(30, 20, 30), bevel=5)     # one came down
