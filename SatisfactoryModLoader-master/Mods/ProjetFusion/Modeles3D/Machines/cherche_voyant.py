"""Cherche où poser le voyant du jeu (plaque 38 × 67 cm, mât de 3,3 m) sur une machine dont le modèle ne change pas (22/12).
Pour chaque face, balaye des points : la plaque doit reposer à plat (rayons au même recul, normale vers l'extérieur) et le mât doit
être libre au-dessus. Affiche les meilleures places (repère Unreal). python3 cherche_voyant.py -- <fbx> [demi-côté max]"""
import bpy, sys, math
from mathutils import Vector
from mathutils.bvhtree import BVHTree
A = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.scale_length = 0.01
bpy.ops.import_scene.fbx(filepath=A[0]); V, F = [], []
for o in bpy.data.objects:
    if o.type != "MESH" or o.name.startswith("UCX"): continue
    b = len(V); mw = o.matrix_world; e = mw.to_scale().x; k = 1 / 0.01 if e < .05 and max(o.dimensions) < 100 else 1
    V += [(mw @ v.co) * k for v in o.data.vertices]; F += [[b + i for i in p.vertices] for p in o.data.polygons]
mx = [max(abs(v[i]) for v in V) for i in range(3)]; T = BVHTree.FromPolygons(V, F); print("taille", [round(x) for x in mx])
res = []
for f, n, u in (("+X", Vector((1, 0, 0)), Vector((0, 1, 0))), ("-X", Vector((-1, 0, 0)), Vector((0, 1, 0))), ("+Y", Vector((0, 1, 0)), Vector((1, 0, 0))), ("-Y", Vector((0, -1, 0)), Vector((1, 0, 0)))):
    lim = mx[1] if f[1] == "X" else mx[0]; loin = 5000
    for iu in range(int(-lim / 20), int(lim / 20) + 1):
        for z in range(70, 560, 20):
            c = u * (iu * 20) + Vector((0, 0, z)); d = []
            for a in (-16, 0, 16):
                for h in (-3, 28, 58):
                    p, nn, _, dist = T.ray_cast(c + n * loin + u * a + Vector((0, 0, h)), -n)
                    if p is None or nn.dot(n) < .97: d = None; break
                    d.append(p.dot(n))
                if d is None: break
            if not d or max(d) - min(d) > 1.5: continue
            w = max(d); libre = all(T.ray_cast(c + n * (w + 24) + Vector((0, 0, h)), Vector((0, 0, 1)), 330 - h)[0] is None for h in (70,)) and all((T.ray_cast(c + n * loin + Vector((0, 0, h)), -n)[0] or Vector()).dot(n) < w + 4 for h in (120, 200, 300))
            if libre: res.append((round(-w + abs(z - 200) * .3 + abs(iu * 20) * .02 + (0 if f == "+X" else 60)), f, iu * 20, z, round(w)))
res.sort(); vus = []
for r in res:
    if all(r[1] != q[1] or abs(r[2] - q[2]) > 120 for q in vus): vus.append(r)
for s, f, iu, z, w in vus[:7]:
    n = {"+X": (1, 0), "-X": (-1, 0), "+Y": (0, 1), "-Y": (0, -1)}[f]; p = (n[0] * w, n[1] * w + iu, z) if f[1] == "X" else (iu, n[1] * w, z)
    print("PLACE", f, "UE pos", [p[0], -p[1], p[2]], "yaw", round(math.degrees(math.atan2(n[0], n[1]))))
