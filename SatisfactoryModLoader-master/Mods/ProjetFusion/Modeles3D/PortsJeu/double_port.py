"""Deuxième port thermique (recherche « Double raccord ») : pour chaque machine du jeu, de quel côté du premier port le poser.
Le port 2 est dans le même plan que le premier, à 78 cm ; un collecteur le relie au premier. On cherche le côté où le mur est
juste derrière (24 cm) et où rien ne gêne le câble. Sortie : roulis en degrés (0 = au-dessus, 90/270 = côtés, 180 = dessous)."""
import json, math
src = open("cherche_ports_v2.py", encoding="utf-8").read(); exec(src[:src.index("results = {}")])
PORTS = json.load(open("ports_jeu_v2.json"))
E = 78
for cls, (bp, parts) in MACHINES.items():
    r = PORTS.get(cls)
    if not r: print(cls, "pas de port"); continue
    V, F = build(parts); tree = BVHTree.FromPolygons([Vector(p) for p in V], F)
    s = 1 if r["yaw"] == 0 else -1; P = Vector(r["pos"]); out = []
    for nom, dy, dz in (("dessus", 0, E), ("dessous", 0, -E), ("gauche", -E, 0), ("droite", E, 0)):
        Q = P + Vector((0, dy * s, dz)); d = Vector((-s, 0, 0)); prof = []; gene = 0
        for a, b in [(i * 17, j * 17) for i in (-2, -1, 0, 1, 2) for j in (-2, -1, 0, 1, 2)]:
            h = tree.ray_cast(Q + Vector((s * 300, a, b)), d)[0]
            x = (Q.x - h.x) * s if h else 999
            prof.append(x)
            if x < 19: gene += 1
        prof.sort(); out.append((nom, gene, round(prof[0]), round(prof[12])))
    print(cls, out)
