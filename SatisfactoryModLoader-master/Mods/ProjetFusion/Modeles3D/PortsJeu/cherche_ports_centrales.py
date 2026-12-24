"""Cherche, pour chaque machine du jeu qui chauffe, un endroit logique pour le port thermique :
une face latérale (±X : les tapis et tuyaux du jeu sont sur ±Y), plate, vers 1,5 m de haut,
loin des échelles, prises électriques, voyants et raccords. Lancer de rayons sur les maillages extraits du jeu
(transformés comme dans les Blueprints du jeu). Sortie : ports_jeu.json + rendus de contrôle."""
import bpy, json, math, os, sys
from mathutils import Vector, Matrix, Euler
from mathutils.bvhtree import BVHTree

J = "/home/claude/jeu"
OUT = "/home/claude/m3d/ports_gen/out"; os.makedirs(OUT, exist_ok=True)
BP = {}
for _n in ("Build_GeneratorCoal","Build_GeneratorFuel","Build_GeneratorNuclear","Build_FrackingSmasher"):
    L=[]
    for e in json.load(open(f"{J}/gen/{_n}.json")):
        l=(e.get("Properties") or {}).get("RelativeLocation")
        if l: L.append((e["Name"], e["Type"], (l["X"],l["Y"],l["Z"])))
    BP[_n]=L

def m(dirn, name): return f"{J}/out/{dirn}/{name}.obj"
def m2(name): return f"{J}/m2/{name}/{name}.obj"
# machine : (Blueprint, [(obj, position, lacet°)]). Vérifié avec les raccords des Blueprints du jeu (verif2.py) :
# les maillages extraits sont déjà dans le repère de la machine (décalages / rotations du proxy à ne pas appliquer).
MACHINES = {
    "Build_GeneratorCoal_C": ("Build_GeneratorCoal", [(m("GeneratorCoal", "GeneratorCoal_static"), (0, -30, 0), 0), (m("GeneratorCoal", "SM_VAT_GeneratorCoal"), (0, -600, 480), 0)]),
    "Build_GeneratorFuel_C": ("Build_GeneratorFuel", [(m("GeneratorFuel", "SM_GeneratorFuel_01"), (0, 0, 0), 0), (m("GeneratorFuel", "SM_VAT_FuelGenerator"), (0, 0, 42), 0)]),
    "Build_GeneratorNuclear_C": ("Build_GeneratorNuclear", [(m("GeneratorNuclear", "SM_Generator_Nuclear"), (0, 0, 0), 0)]),
    "Build_FrackingSmasher_C": ("Build_FrackingSmasher", [(f"{J}/gen/m/SM_Fracker_01.obj", (0, 0, 0), 0)]),
}

def load_obj(path):
    """Sommets / triangles bruts (coordonnées Unreal, cm)."""
    V, F = [], []
    for line in open(path):
        if line.startswith("v "):
            _, x, y, z = line.split()[:4]; V.append((float(x), float(y), float(z)))
        elif line.startswith("f "):
            idx = [int(t.split("/")[0]) - 1 for t in line.split()[1:]]
            for k in range(1, len(idx) - 1): F.append((idx[0], idx[k], idx[k + 1]))
    return V, F

def build(parts):
    V, F = [], []
    for path, pos, yaw in parts:
        v, f = load_obj(path)
        R = Matrix.Rotation(math.radians(yaw), 3, "Z"); T = Vector(pos)
        base = len(V)
        V += [tuple(R @ Vector(p) + T) for p in v]
        F += [(a + base, b + base, c + base) for a, b, c in f]
    return V, F

results = {}
for cls, (bp, parts) in MACHINES.items():
    V, F = build(parts)
    tree = BVHTree.FromPolygons([Vector(p) for p in V], F)
    xs = [p[0] for p in V]; ys = [p[1] for p in V]; zs = [p[2] for p in V]
    # points à éviter (échelles, prise, voyant, raccords) d'après le Blueprint du jeu
    _p, _pos, _yaw = parts[0]
    _M = Matrix.Translation(Vector(_pos)) @ Matrix.Rotation(math.radians(_yaw), 4, "Z")
    _raw = [Vector(c[2]) for c in BP.get(bp, []) if c[2] and any(k in c[0] for k in ("Power", "Indicator", "Connection", "Pipe"))]
    avoid = _raw + [_M @ v for v in _raw]
    _lad = [Vector(c[2]) for c in BP.get(bp, []) if c[2] and "Ladder" in c[0]]
    ladders = [Vector((v.x, v.y, 0)) for v in _lad] + [Vector(((_M @ v).x, (_M @ v).y, 0)) for v in _lad]
    tol, nmin = (8, 0.8) if cls == "Build_FrackingExtractor_C" else (3, 0.9)
    def search(tol, nmin, offs):
        best = None
        for side in (1, -1):
            for z in range(110, 260, 10):
                for y in range(int(min(ys)) + 40, int(max(ys)) - 40, 10):
                    if 'Nuclear' in cls and abs(y) < 1500: continue
                    o = Vector((side * (max(abs(min(xs)), abs(max(xs))) + 500), y, z)); d = Vector((-side, 0, 0))
                    hit = tree.ray_cast(o, d)
                    if hit[0] is None: continue
                    h, n = hit[0], hit[1]
                    if abs(n.x) < nmin: continue                         # face verticale face au rayon (sens des normales variable)
                    # planéité : les rayons voisins touchent la même face (à 3 cm près)
                    flat = True
                    for dy, dz in offs:
                        hh = tree.ray_cast(o + Vector((0, dy, dz)), d)
                        if hh[0] is None or abs(hh[0].x - h.x) > tol or abs(hh[1].x) < nmin: flat = False; break
                    if not flat: continue
                    near = min([(Vector((h.x, h.y, h.z)) - a).length for a in avoid] + [(Vector((h.x, h.y, 0)) - l).length for l in ladders] + [9999])
                    if near < 160: continue
                    # le câble doit pouvoir partir : rien devant le port sur 3 m (rayons depuis le port et ses bords)
                    blocked = False
                    for dy, dz in ((0, 0), (-35, 0), (35, 0), (0, -35), (0, 35)):
                        if tree.ray_cast(h + Vector((side * 2, dy, dz)), Vector((side, 0, 0)), 300)[0] is not None: blocked = True; break
                    if blocked: continue
                    outer = abs(h.x) / max(abs(min(xs)), abs(max(xs)))   # 1 = sur le bord extérieur
                    score = (0 if 'Nuclear' in cls else outer * 3) - abs(z - 150) / 100 - abs(y) / 600 + min(near, 400) / 400
                    if best is None or score > best[0]:
                        best = (score, side, h.copy())
        return best
    STRICT = ((-38, 0), (38, 0), (0, -38), (0, 38), (-30, -30), (30, 30), (-30, 30), (30, -30), (-20, 0), (20, 0))
    SOUPLE = ((-30, 0), (30, 0), (0, -30), (0, 30), (-22, -22), (22, 22), (-22, 22), (22, -22))
    TRES_SOUPLE = ((-20, 0), (20, 0), (0, -20), (0, 20))
    best = search(tol, nmin, STRICT) or search(tol, nmin, SOUPLE) or search(8, 0.75, TRES_SOUPLE)
    if best is None:
        print("AUCUN", cls); results[cls] = None; continue
    s, side, h = best
    piv = h + Vector((side * 20, 0, 0))       # le modèle du port tient dans les 24 cm derrière son point
    results[cls] = {"pos": [round(piv.x), round(piv.y), round(piv.z)], "yaw": 0 if side > 0 else 180, "score": round(s, 2)}
    print(cls, results[cls])
json.dump(results, open(os.path.join(OUT, "ports_jeu.json"), "w"), indent=1)
