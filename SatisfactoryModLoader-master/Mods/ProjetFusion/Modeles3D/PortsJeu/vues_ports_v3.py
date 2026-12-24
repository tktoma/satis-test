"""Vues de face des places actuelles et proposées : python3 vues_ports_v3.py Machine... -> /tmp/vues_v3.png (jaune = port 1, vert = port 2)"""
import sys; noms = sys.argv[1:]; sys.argv = ["x"]
_t = open("cherche_ports_v3.py", encoding="utf-8").read(); exec(_t[:_t.index('if __name__ == "__main__":')])
import numpy as np, cv2
NEUF = json.load(open("ports_jeu_v3.json")); L = Vector((.35, -.4, .85)).normalized()
def vue(tree, P, s, roll, titre, R=330, pas=5):
    ny = 2 * R // pas; im = np.full((ny, ny, 3), 40, np.uint8); D = np.full((ny, ny), -9999.)
    for i in range(ny):
        for j in range(ny):
            y = P.y + s * (-R + j * pas); z = P.z + 60 + R - i * pas          # vu de l'extérieur : la droite de l'image dépend de la face
            h = tree.ray_cast(Vector((P.x + s * 700, y, z)), Vector((-s, 0, 0)))
            if h[0]:
                n = h[1] if h[1].x * s > 0 else -h[1]; g = (h[0].x - P.x) * s; D[i, j] = g
                v = 70 + 120 * max(0, n.x * s) + 50 * n.z; k = min(max(g, -300), 300); im[i, j] = np.clip([v - k * .2, v - abs(k) * .1, v + k * .35], 0, 255)
    im = cv2.resize(im, None, fx=3, fy=3, interpolation=cv2.INTER_NEAREST)
    for q, c in ((P, (0, 220, 255)), (deuxieme(P, s, roll), (0, 255, 0))):
        cx = int(((q.y - P.y) * s + R) / pas * 3); cy = int((R + 60 + P.z - q.z) / pas * 3); r = int(36 / pas * 3); cv2.rectangle(im, (cx - r, cy - r), (cx + r, cy + r), c, 2); cv2.circle(im, (cx, cy), 4, c, -1)
    sol = int((R + 60 + P.z) / pas * 3)
    if sol < im.shape[0]: cv2.line(im, (0, sol), (im.shape[1], sol), (255, 120, 0), 1)
    cv2.putText(im, titre, (6, 20), 0, .55, (0, 255, 255), 1); return im
lig = []
for n in noms:
    cls = "Build_" + n + "_C"; V, tree = arbre(cls); (x, y, z), w = SPOTS[cls]; a = vue(tree, Vector((x, y, z)), 1 if w == 0 else -1, ROLLS.get(cls, 0), n + " actuel")
    k = NEUF.get(cls); b = vue(tree, Vector(k["pos"]), 1 if k["yaw"] == 0 else -1, k["roll"], n + " propose %s" % k["pos"]) if k else np.zeros_like(a); lig.append(np.hstack([a, b]))
if len(lig) % 2: lig.append(np.zeros_like(lig[0]))
cv2.imwrite("/tmp/vues_v3.png", np.vstack([np.hstack(lig[i:i + 2]) for i in range(0, len(lig), 2)]))
