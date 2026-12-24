"""Ports thermiques des machines du jeu, version 3 (2026-12-25, captures de tktoma : fonderie, ports derrière les ailettes ; foreuse Mk1, le
2e port dépasse du bord). On juge les DEUX ports ensemble, avec la vraie taille des plaques (72 cm) et 78 cm entre les deux.
Corrigé par rapport à la v2 : la partie animée (VAT) est dans le même repère que la partie fixe, donc tournée comme elle.
python3 cherche_ports_v3.py            juge les places du code (PFThermalNetwork.cpp)
python3 cherche_ports_v3.py chercher   propose une place pour celles qui ne vont pas -> ports_jeu_v3.json"""
import re, sys
_s = open("cherche_ports_v2.py", encoding="utf-8").read(); exec(_s[:_s.index("results = {}")])
_c = open("cherche_ports_centrales.py", encoding="utf-8").read()
_g = {}; exec(_c[:_c.index("results = {}")], _g); MACHINES.update(_g["MACHINES"]); BP.update(_g["BP"])
def _an(cls, *parts): MACHINES[cls] = (MACHINES[cls][0], list(parts))
F_ = MACHINES["Build_FoundryMk1_C"][1]; _an("Build_FoundryMk1_C", F_[0], (F_[1][0], (0, 0, 38), 180), (F_[1][0], (0, -40, 38), 180))
F_ = MACHINES["Build_SmelterMk1_C"][1]; _an("Build_SmelterMk1_C", F_[0], (F_[1][0], (0, 0, 5), 180), (F_[1][0], (0, -30, 5), 180), F_[1])
F_ = MACHINES["Build_OilPump_C"][1]; _an("Build_OilPump_C", F_[0], (f"{J}/mm/SM_VAT_OilPump.obj", (0, 0, 0), 0), (f"{J}/mm/SM_VAT_OilPump.obj", (0, 110, 0), 0))
F_ = MACHINES["Build_WaterPump_C"][1]; _an("Build_WaterPump_C", F_[0], (f"{J}/mm/SM_VA_WaterPump.obj", (0, 0, 0), 0))

CPP = open("../../Source/ProjetFusion/Private/Thermal/PFThermalNetwork.cpp", encoding="utf-8-sig").read()
SPOTS = {c: ((float(x), float(y), float(z)), float(w)) for c, x, y, z, w in re.findall(r'\{ TEXT\("(\w+)"\), FVector\(([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f\), ([-\d.]+)f \}', CPP)}
ROLLS = {c: float(r) for c, r in re.findall(r'\{ TEXT\("(\w+)"\), ([-\d.]+)f \}', CPP[CPP.index("SecondPorts[]"):])}
GAP = 78.0
G = [-35, -24, -12, 0, 12, 24, 35]

def deuxieme(P, s, roll):
    a = math.radians(roll); return P + Vector((0, s * GAP * math.sin(a), GAP * math.cos(a)))

def juge(tree, Q, s):
    """(part de la plaque bien posée, points où la machine passe devant, pire vide derrière en cm, câble libre)"""
    pose = devant = 0; pire = 0
    for a in G:
        for b in G:
            h = tree.ray_cast(Vector((Q.x + s * 150, Q.y + a, Q.z + b)), Vector((-s, 0, 0)))[0]
            g = (Q.x - h.x) * s if h else 999
            if g < 13: devant += 1
            elif g <= 28: pose += 1
            pire = max(pire, g)
    libre = all(tree.ray_cast(Q + Vector((s * 2, a, b)), Vector((s, 0, 0)), 300)[0] is None for a, b in ((0, 0), (-28, 0), (28, 0), (0, -28), (0, 28), (-20, -20), (20, 20), (-20, 20), (20, -20)))
    return pose / len(G) ** 2, devant, min(pire, 999), libre

def arbre(cls):
    V, F = build(MACHINES[cls][1]); return V, BVHTree.FromPolygons([Vector(p) for p in V], F)

def bon(j): return j[0] >= .8 and j[1] == 0 and j[3]

if __name__ == "__main__":
    for cls in MACHINES:
        if cls not in SPOTS: print(cls, "absent du code"); continue
        V, tree = arbre(cls); (x, y, z), w = SPOTS[cls]; s = 1 if w == 0 else -1; P = Vector((x, y, z)); r = ROLLS.get(cls, 0)
        a, b = juge(tree, P, s), juge(tree, deuxieme(P, s, r), s)
        f = lambda j: "%3.0f%% posé, %2d gênes, vide %3.0f cm%s" % (j[0] * 100, j[1], j[2], "" if j[3] else ", câble gêné")
        print("%-28s %-6s port 1 : %-46s port 2 (%4.0f) : %s" % (cls[6:-2], "OK" if bon(a) and bon(b) else "NON", f(a), r, f(b)))

def eviter(cls):
    bp, parts = MACHINES[cls]; _, pos, yaw = parts[0]; M = Matrix.Translation(Vector(pos)) @ Matrix.Rotation(math.radians(yaw), 4, "Z")
    pts = [Vector(c[2]) for c in BP.get(bp, []) if c[2] and any(k in c[0] for k in ("Power", "Indicator", "Connection", "Pipe"))]
    ech = [Vector(c[2]) for c in BP.get(bp, []) if c[2] and "Ladder" in c[0]]
    return pts + [M @ v for v in pts], ech + [M @ v for v in ech]

def cherche(cls, garder=True):
    """Meilleures places (note, P, s, roulis, juge1, juge2). Le 1er port garde sa place s'il est bon et qu'un côté va pour le 2e."""
    V, tree = arbre(cls); pts, ech = eviter(cls); (x, y, z), w = SPOTS[cls]; P0 = Vector((x, y, z)); xm = max(abs(p[0]) for p in V); ys = [p[1] for p in V]
    def paires(P, s, mini):
        a = juge(tree, P, s)
        if a[0] < mini or a[1] or not a[3]: return
        for r in (0, 90, -90, 180):
            Q = deuxieme(P, s, r)
            if Q.z < 75 or Q.z > 330: continue
            b = juge(tree, Q, s)
            if b[0] < mini or b[1] or not b[3]: continue
            d = min([(q - p).length for q in (P, Q) for p in pts] + [999]); e = min([math.hypot(q.x - p.x, q.y - p.y) for q in (P, Q) for p in ech] + [999])
            if d < 95 or e < 95: continue
            yield (a[0] + b[0]) * 3 + (abs(P.x) / xm) * 2 - abs(P.z - 160) / 120 - abs(P.y) / 700 - min((P - P0).length, 900) / 220 + (.4 if r in (90, -90) else .2 if r == 0 else 0) + min(d, e, 300) / 600, P.copy(), s, r, a, b
    s0 = 1 if w == 0 else -1
    if garder:
        l = [c for m_ in (.97, .9, .8) for c in paires(P0, s0, m_)]
        if l: return max(l, key=lambda c: c[4][0] + c[5][0]), "gardé"
    for mini in (.97, .9, .8):
        l = []
        for s in (1, -1):
            for zz in range(100, 300, 8):
                for yy in range(int(min(ys)) + 30, int(max(ys)) - 30, 8):
                    if "Nuclear" in cls and abs(yy) < 1500: continue
                    h = tree.ray_cast(Vector((s * (xm + 500), yy, zz)), Vector((-s, 0, 0)))[0]
                    if h: l += list(paires(Vector((round(h.x + s * 20), yy, zz)), s, mini))
        if l: return max(l, key=lambda c: c[0]), "déplacé"
    return None, "RIEN"

if __name__ == "__main__" and "chercher" in sys.argv:
    print("---"); out = {}
    for cls in [c for c in MACHINES if c in SPOTS]:
        V, tree = arbre(cls); (x, y, z), w = SPOTS[cls]; s = 1 if w == 0 else -1; P = Vector((x, y, z)); Q = deuxieme(P, s, ROLLS.get(cls, 0))
        if bon(juge(tree, P, s)) and bon(juge(tree, Q, s)): continue
        c, quoi = cherche(cls)
        if c: out[cls] = dict(pos=[round(v) for v in c[1]], yaw=0 if c[2] > 0 else 180, roll=c[3])
        print("%-22s %-8s %s" % (cls[6:-2], quoi, c and "%s lacet %d roulis %d  posé %.0f%% / %.0f%%" % (tuple(round(v) for v in c[1]), 0 if c[2] > 0 else 180, c[3], c[4][0] * 100, c[5][0] * 100)), flush=True)
    json.dump(out, open("ports_jeu_v3.json", "w"), indent=1)
