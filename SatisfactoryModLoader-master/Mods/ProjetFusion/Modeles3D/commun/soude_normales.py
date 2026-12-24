"""Soude les normales presque pareilles (24/12) : après une réduction de polygones, les coins d'un même sommet ont des normales qui
diffèrent de quelques degrés, et le moteur garde alors un sommet par coin. Ici, les normales d'un sommet qui diffèrent de moins de 12°
deviennent une seule normale (leur moyenne, pondérée par l'angle du coin). Les vraies arêtes restent nettes. Ni forme, ni UV touchés.
python3 soude_normales.py [--essai] modele.fbx …      le fichier n'est réécrit que si le nombre de sommets baisse de plus de 5 %
"""
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from allege_fbx import ouvre, ecrit

SEUIL = 12.0


def compte(m, nn):
    n = len(m.loops); vi = np.empty(n, int); m.loops.foreach_get("vertex_index", vi); L = [vi[:, None], np.round(nn * 100)]
    for u in m.uv_layers:
        a = np.empty(n * 2); u.data.foreach_get("uv", a); L.append(np.round(a.reshape(-1, 2) * 4000))
    return len(np.unique(np.concatenate(L, 1), axis=0))


def soude(o, seuil=SEUIL):
    m = o.data; n = len(m.loops); vi = np.empty(n, int); m.loops.foreach_get("vertex_index", vi)
    nn = np.empty(n * 3); m.corner_normals.foreach_get("vector", nn); nn = nn.reshape(-1, 3); avant = compte(m, nn)
    co = np.empty(len(m.vertices) * 3); m.vertices.foreach_get("co", co); co = co.reshape(-1, 3); poids = np.ones(n)
    for p in m.polygons:
        l = np.arange(p.loop_start, p.loop_start + p.loop_total); P = co[vi[l]]; a = np.roll(P, 1, 0) - P; b = np.roll(P, -1, 0) - P
        d = np.linalg.norm(a, axis=1) * np.linalg.norm(b, axis=1); poids[l] = np.arccos(np.clip((a * b).sum(1) / np.maximum(d, 1e-12), -1, 1)) + 1e-3
    c = np.cos(np.radians(seuil)); out = nn.copy(); ordre = np.argsort(vi, kind="stable"); bornes = np.flatnonzero(np.diff(vi[ordre])) + 1
    for g in np.split(ordre, bornes):
        if len(g) < 2: continue
        reste = g[np.argsort(-poids[g])]
        while len(reste):
            moy = nn[reste[0]]; pres = nn[reste] @ moy > c; pres[0] = True          # normale nulle : jamais de boucle sans fin
            s = (nn[reste[pres]] * poids[reste[pres]][:, None]).sum(0); s /= max(np.linalg.norm(s), 1e-9)
            out[reste[pres]] = s; reste = reste[~pres]
    if len(out): m.normals_split_custom_set([tuple(map(float, x)) for x in out])
    m.update(); fin = np.empty(n * 3); m.corner_normals.foreach_get("vector", fin); return avant, compte(m, fin.reshape(-1, 3))


if __name__ == "__main__":
    essai = "--essai" in sys.argv; T = [0, 0]
    for p in [x for x in sys.argv[1:] if x.endswith(".fbx")]:
        p = os.path.abspath(p); r = np.zeros(2, int)
        for o in ouvre(p): r += soude(o)
        ok = r[1] < .95 * r[0]
        if ok and not essai: ecrit(p)
        T[0] += r[0]; T[1] += r[1] if ok else r[0]; print("SOUDE" if ok else "PAREIL", os.path.basename(p), *r, flush=True)
    print("TOTAL", *T, flush=True)
