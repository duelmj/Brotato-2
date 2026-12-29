"""Small modelling toolkit for Scrapheart. Runs inside Blender.

Models are written in the game's own terms: centimetres, x forward, y right, z up, feet at z = 0.
Nothing uses textures. Each corner carries a baked colour (with soft shadows and worn edges), and
two UV maps carry switches the game's material reads:
    UV0.x  1 = takes the machine's paint colour       UV0.y  how strongly it glows
    UV1.x  1 = takes the machine's accent colour      UV1.y  how metallic it is
"""
import math
import random
import bmesh
import bpy
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree


class Mat:
    def __init__(self, rgb=(1, 1, 1), paint=0, accent=0, glow=0, metal=0.0, wear=1.5):
        self.rgb, self.paint, self.accent, self.glow, self.metal, self.wear = rgb, paint, accent, glow, metal, wear


PAINT = Mat((0.70,) * 3, paint=1, wear=1.38)
PAINT_DARK = Mat((0.42,) * 3, paint=1, wear=1.5)
PAINT_LIGHT = Mat((0.92,) * 3, paint=1, wear=1.08)
ACCENT = Mat((0.75,) * 3, accent=1, wear=1.3)
EYE = Mat((1, 1, 1), accent=1, glow=1, wear=1)
DARK = Mat((0.030, 0.031, 0.040), metal=0.2, wear=2.6)
RUBBER = Mat((0.018, 0.018, 0.020), wear=1.8)
STEEL = Mat((0.27, 0.29, 0.33), metal=0.7, wear=1.7)
PALE = Mat((0.46, 0.47, 0.49), metal=0.6, wear=1.5)
BRASS = Mat((0.52, 0.30, 0.07), metal=0.7, wear=1.6)
RUST = Mat((0.24, 0.085, 0.03), metal=0.2, wear=1.7)
RUST_DARK = Mat((0.11, 0.045, 0.022), wear=1.8)
BONE = Mat((0.50, 0.46, 0.40), metal=0.4, wear=1.3)
WOOD = Mat((0.20, 0.085, 0.030), wear=1.5)
HAZARD = Mat((0.75, 0.36, 0.02), wear=1.3)
WHITE = Mat((0.68, 0.66, 0.60), wear=1.2)
HOT = Mat((1.0, 0.30, 0.04), glow=1, wear=1)
CYAN = Mat((0.25, 0.85, 1.0), glow=1, wear=1)
GREEN = Mat((0.12, 1.0, 0.28), glow=1, wear=1)
RED = Mat((1.0, 0.05, 0.03), glow=1, wear=1)
BLACK = Mat((0.006, 0.006, 0.008), wear=1.5)

AXIS = {"z": Euler((0, 0, 0)), "x": Euler((0, math.pi / 2, 0)), "y": Euler((math.pi / 2, 0, 0))}


def turn(rot):
    """Degrees around x, y and z, or an axis name for things that start out pointing up."""
    if rot is None:
        return Matrix.Identity(4)
    if isinstance(rot, str):
        return AXIS[rot].to_matrix().to_4x4()
    if isinstance(rot, Matrix):
        return rot
    return Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()


class Model:
    def __init__(self, name, ground=True, ao=0.75):
        self.name, self.ground, self.ao = name, ground, ao
        self.verts, self.faces, self.mats, self.worn, self.shade = [], [], [], [], []
        self.stack = [Matrix.Identity(4)]
        self.rng = random.Random(name)

    # --- placing groups of parts together
    def push(self, at=(0, 0, 0), rot=None, scale=1.0):
        s = scale if hasattr(scale, "__len__") else (scale,) * 3
        self.stack.append(self.stack[-1] @ Matrix.Translation(at) @ turn(rot) @ Matrix.Diagonal((*s, 1)))
        return self

    def pop(self):
        self.stack.pop()

    def _add(self, bm, mat, at, rot, bevel, sharp=50):
        worn = set()
        if bevel:
            edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(sharp)]
            made = bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=1, profile=0.5, affect="EDGES", clamp_overlap=True)
            worn = set(made["faces"])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        m = self.stack[-1] @ Matrix.Translation(at) @ turn(rot)
        flip = m.determinant() < 0
        base = len(self.verts)
        bm.verts.index_update()
        self.verts += [m @ v.co for v in bm.verts]
        shade = self.rng.uniform(0.93, 1.05)
        for f in bm.faces:
            ids = [base + v.index for v in f.verts]
            self.faces.append(ids[::-1] if flip else ids)
            self.mats.append(mat)
            self.worn.append(f in worn)
            self.shade.append(shade)
        bm.free()

    # --- parts
    def box(self, at, size, mat, rot=None, bevel=None, taper=None):
        """taper = (x, y): how much narrower the top is."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1)
        for v in bm.verts:
            k = taper if taper and v.co.z > 0 else (1, 1)
            v.co = Vector((v.co.x * size[0] * k[0], v.co.y * size[1] * k[1], v.co.z * size[2]))
        self._add(bm, mat, at, rot, min(size) * 0.13 if bevel is None else bevel)

    def cyl(self, at, r, h, mat, rot="z", r2=None, seg=14, bevel=None):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h)
        self._add(bm, mat, at, rot, min(r, h) * 0.14 if bevel is None else bevel)

    def cone(self, at, r, h, mat, rot="z", seg=10, tip=0.04):
        self.cyl(at, r, h, mat, rot, r2=r * tip, seg=seg, bevel=0)

    def ball(self, at, size, mat, rot=None, seg=14, rings=8):
        s = size if hasattr(size, "__len__") else (size,) * 3
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=0.5)
        for v in bm.verts:
            v.co = Vector((v.co.x * s[0], v.co.y * s[1], v.co.z * s[2]))
        self._add(bm, mat, at, rot, 0)

    def dome(self, at, size, mat, rot=None, seg=16, rings=10):
        """Upper half of a ball, closed underneath."""
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=0.5)
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 0), plane_no=(0, 0, -1), clear_outer=True)
        bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary])
        for v in bm.verts:
            v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2] * 2))
        self._add(bm, mat, at, rot, 0)

    def lathe(self, at, profile, mat, rot="z", seg=16):
        """Spins (radius, height) points around the axis."""
        bm = bmesh.new()
        rows = []
        for r, z in profile:
            rows.append([bm.verts.new((max(r, 0.01) * math.cos(2 * math.pi * i / seg), max(r, 0.01) * math.sin(2 * math.pi * i / seg), z)) for i in range(seg)])
        for a, b in zip(rows, rows[1:]):
            for i in range(seg):
                bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])
        self._add(bm, mat, at, rot, 0)

    def ring(self, at, r, thick, h, mat, rot="z", seg=16):
        """A band with a hole through it."""
        i = r - thick
        c = min(thick, h) * 0.22
        bm = bmesh.new()
        prof = [(i, -h / 2), (r - c, -h / 2), (r, -h / 2 + c), (r, h / 2 - c), (r - c, h / 2), (i, h / 2)]
        rows = [[bm.verts.new((p * math.cos(2 * math.pi * k / seg), p * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)] for p, z in prof]
        for a, b in zip(rows, rows[1:] + rows[:1]):
            for k in range(seg):
                bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
        self._add(bm, mat, at, rot, 0)

    def gear(self, at, r, h, mat, rot="z", teeth=10, depth=0.2, bevel=None):
        bm = bmesh.new()
        pts = []
        for t in range(teeth):
            for f, k in ((0.0, 1 - depth), (0.22, 1 - depth), (0.32, 1), (0.68, 1), (0.78, 1 - depth)):
                a = 2 * math.pi * (t + f) / teeth
                pts.append((r * k * math.cos(a), r * k * math.sin(a)))
        low = [bm.verts.new((x, y, -h / 2)) for x, y in pts]
        high = [bm.verts.new((x, y, h / 2)) for x, y in pts]
        for i in range(len(pts)):
            j = (i + 1) % len(pts)
            bm.faces.new((low[i], low[j], high[j], high[i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.faces.new(high)
        bm.faces.new(low[::-1])
        self._add(bm, mat, at, rot, 0)
        self.cyl(at, r * 0.55, h * 1.25, mat, rot, seg=12)
        self.cyl(at, r * 0.2, h * 1.5, DARK, rot, seg=8)

    def pipe(self, points, r, mat, seg=8):
        """A round pipe through points, with a ball at each bend."""
        pts = [Vector(p) for p in points]
        for i, (a, b) in enumerate(zip(pts, pts[1:])):
            d = b - a
            self.cyl((a + b) / 2, r, d.length, mat, d.to_track_quat("Z", "Y").to_matrix().to_4x4(), seg=seg, bevel=0)
            if i:
                self.ball(a, r * 2.1, mat, seg=seg, rings=6)

    def bolts(self, spots, r, mat, rot="z"):
        for p in spots:
            self.cyl(p, r, r * 1.1, mat, rot, seg=6, bevel=0)

    def star(self, at, r, h, mat, rot="z", points=16, inner=0.8):
        """A saw blade or cog-like star, thin."""
        bm = bmesh.new()
        pts = []
        for i in range(points):
            for f, k in ((0, inner), (0.75, 1)):
                a = 2 * math.pi * (i + f) / points
                pts.append((r * k * math.cos(a), r * k * math.sin(a)))
        low = [bm.verts.new((x, y, -h / 2)) for x, y in pts]
        high = [bm.verts.new((x, y, h / 2)) for x, y in pts]
        for i in range(len(pts)):
            j = (i + 1) % len(pts)
            bm.faces.new((low[i], low[j], high[j], high[i]))
        bm.faces.new(high)
        bm.faces.new(low[::-1])
        self._add(bm, mat, at, rot, 0)

    def poly(self, at, points, depth, mat, rot=None, bevel=2.0):
        """A flat outline of (y, z) points, given thickness along x."""
        bm = bmesh.new()
        back = [bm.verts.new((-depth / 2, y, z)) for y, z in points]
        front = [bm.verts.new((depth / 2, y, z)) for y, z in points]
        for i in range(len(points)):
            j = (i + 1) % len(points)
            bm.faces.new((back[i], back[j], front[j], front[i]))
        bm.faces.new(front)
        bm.faces.new(back[::-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        self._add(bm, mat, at, rot, bevel, sharp=60)

    # --- rough things
    def rock(self, at, size, mat, rot=None, rough=0.22, detail=2, flat=False):
        """A boulder: a ball with random dents. flat leaves the facets sharp."""
        s = size if hasattr(size, "__len__") else (size,) * 3
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=0.5)
        for v in bm.verts:
            k = 1 + self.rng.uniform(-rough, rough)
            v.co = Vector((v.co.x * s[0] * k, v.co.y * s[1] * k, v.co.z * s[2] * k))
        self._add(bm, mat, at, rot, 0)

    def crag(self, at, profile, mat, seg=20, rough=0.12, rot="z", ridges=0, ridge=0.0):
        """Like lathe, but weathered. ridges adds that many folds running down the sides."""
        bm = bmesh.new()
        rows = []
        for k, (r, z) in enumerate(profile):
            row = []
            for i in range(seg):
                a = 2 * math.pi * i / seg
                q = max(r, 0.01) * (1 + self.rng.uniform(-rough, rough) + ridge * math.cos(a * ridges + 0.5 * math.sin(k * 1.3)))
                row.append(bm.verts.new((q * math.cos(a), q * math.sin(a), z)))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(seg):
                bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
        bm.faces.new(rows[0][::-1])
        bm.faces.new(rows[-1])
        self._add(bm, mat, at, rot, 0)

    def horn(self, points, r, mat, tip=None, seg=8):
        """A tapering curved horn through points. tip is the material of the last piece."""
        pts = [Vector(p) for p in points]
        n = len(pts) - 1
        for i, (a, b) in enumerate(zip(pts, pts[1:])):
            d = b - a
            r0, r1 = r * (1 - i / n) + r * 0.05, r * (1 - (i + 1) / n) + r * 0.05
            what = tip if tip and i == n - 1 else mat
            self.cyl((a + b) / 2, r0, d.length * 1.04, what, d.to_track_quat("Z", "Y").to_matrix().to_4x4(), r2=r1, seg=seg, bevel=0)
            if i:
                self.ball(a, r0 * 2.02, what, seg=seg, rings=6)

    def flame(self, at, r, h, outer, inner, tongues=3):
        """A cartoon flame: a few leaning tongues round a bright heart."""
        for i in range(tongues):
            a = 2 * math.pi * i / tongues + self.rng.uniform(0, 1)
            x, y = r * 0.42 * math.cos(a), r * 0.42 * math.sin(a)
            k = self.rng.uniform(0.6, 0.85)
            self.horn([(at[0] + x, at[1] + y, at[2]), (at[0] + x * 1.7, at[1] + y * 1.7, at[2] + h * 0.35 * k), (at[0] + x * 0.8, at[1] + y * 0.8, at[2] + h * k)], r * 0.55, outer, seg=6)
        self.horn([(at[0], at[1], at[2]), (at[0] + r * 0.12, at[1], at[2] + h * 0.45), (at[0] - r * 0.1, at[1], at[2] + h)], r * 0.6, inner, seg=7)

    # --- finishing
    def build(self):
        """Bakes colour and returns a Blender object, in metres and mirrored so the game reads it the right way round."""
        size = max((max(v[i] for v in self.verts) - min(v[i] for v in self.verts)) for i in range(3))
        verts, faces = list(self.verts), [list(f) for f in self.faces]
        if self.ground:
            far, n = size * 4, len(verts)
            verts += [Vector((x, y, -0.5)) for x, y in ((-far, -far), (far, -far), (far, far), (-far, far))]
            faces.append([n, n + 1, n + 2, n + 3])
        tree = BVHTree.FromPolygons(verts, faces)
        rays = []
        for i in range(24):
            z = math.sqrt((i + 0.5) / 24)
            a, s = i * 2.39996, math.sqrt(1 - z * z)
            rays.append(Vector((s * math.cos(a), s * math.sin(a), z)))
        lowest = min(v.z for v in self.verts)
        height = max(1.0, max(v.z for v in self.verts) - lowest)

        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata([(v.x * 0.01, -v.y * 0.01, v.z * 0.01) for v in self.verts], [], [f[::-1] for f in self.faces])
        col = mesh.color_attributes.new("Col", "FLOAT_COLOR", "CORNER")
        mesh.color_attributes.active_color = col
        uv0, uv1 = mesh.uv_layers.new(name="UV0"), mesh.uv_layers.new(name="UV1")
        loop = 0
        for ids, mat, worn, shade in zip(self.faces, self.mats, self.worn, self.shade):
            p = [self.verts[i] for i in ids]
            centre = sum(p, Vector()) / len(p)
            normal = Vector()
            for a, b in zip(p, p[1:] + p[:1]):
                normal += (a - centre).cross(b - centre)
            normal = normal.normalized() if normal.length > 1e-9 else Vector((0, 0, 1))
            basis = normal.to_track_quat("Z", "Y").to_matrix()
            for v in p[::-1]:
                light = 1.0
                if not mat.glow:
                    start = v.lerp(centre, 0.06) + normal * size * 0.004
                    hits = sum(1.0 for r in rays if tree.ray_cast(start, basis @ r, size * 0.45)[0] is not None)
                    light = 1 - self.ao * (hits / len(rays)) ** 0.9
                    light *= shade * (0.82 + 0.18 * min(1, (v.z - lowest) / height * 1.6))
                    if worn:
                        light *= mat.wear
                rgb = [max(0.0, min(1.0, c * light)) for c in mat.rgb]
                # Stored as square roots, so dark colours keep their detail in 8 bits. The material squares them.
                col.data[loop].color = (*[math.sqrt(c) for c in rgb], 1)
                uv0.data[loop].uv = (mat.paint, mat.glow)
                uv1.data[loop].uv = (mat.accent, mat.metal)
                loop += 1
        mesh.validate(clean_customdata=False)
        mesh.shade_smooth()
        mesh.set_sharp_from_angle(angle=math.radians(38))
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        return obj
