"""Allège un FBX déjà fait sans changer son aspect (22/12) : python3 allege_fbx.py [options] <fichier.fbx> …
Essaie des simplifications de plus en plus fortes et garde la plus forte dont l'image reste la même (6 vues, objet plein cadre).
Les collisions UCX, les noms, les emplacements de matériau, les UV et l'échelle ne changent pas.
T_<Nom>_BC.png est lu à côté du FBX s'il existe.   --essai : n'écrit rien.
--garde-cachees : ne retire aucune face cachée (trains : une baie ouverte y perdait son fond, trou visible en jeu).
--rapide : trois essais seulement (gros modèles).
Pas pour les maillages courbés par le jeu (câbles, convoyeur, tuyaux) : ils ont besoin de leurs anneaux intermédiaires."""
import sys, os, json
import bpy, numpy as np
from mathutils import Matrix
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [ICI]
import pf_allege as A
import pf_compare as W

# seuils : écart moyen de couleur (%), pixels nettement différents (%), contour (%), puis pire petit carré de l'image : contour, couleur (%)
LIMITES = (0.9, 2.6, 0.55, 14.0, 36.0)


def ouvre(p):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=p)
    return [o for o in bpy.data.objects if o.type == "MESH" and not o.name.startswith("UCX")]


def ecrit(p):
    # même en-tête que les FBX d'origine (UnitScaleFactor 1, objets à l'échelle 1) : sinon Unreal importe cent fois trop petit
    bpy.context.scene.unit_settings.system = "METRIC"; bpy.context.scene.unit_settings.scale_length = 0.01
    for o in bpy.data.objects:
        if o.parent is None: o.matrix_world = Matrix.Scale(100, 4) @ o.matrix_world
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.export_scene.fbx(filepath=p, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Z", axis_up="Y",
                             mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)


def allege(p, essai=False, ech=100.0, cachees=True, rapide=False):
    nom = os.path.splitext(os.path.basename(p))[0]; tex = os.path.join(os.path.dirname(p), nom.replace("SM_", "T_", 1) + "_BC.png")
    a = W.charge(p, tex, ech); RES = 800 if (a.mx - a.mn).max() > 250 else 420; V = W.vues(a, k=6, rel=.95); ref = [W.image(a, o, c, 50, (RES, RES)) for o, c in V]; taille = float((a.mx - a.mn).max()); n0 = len(a.P)
    tmp = "/tmp/allege_%d.fbx" % os.getpid()
    bas, haut = 0, 14
    paliers = [taille * .0006 * 1.45 ** k for k in range(haut)]                 # de 0,06 % à 7,5 % de la taille
    cach = [cachees]
    def mesure(b):
        L = [(r, W.image(b, o, c, 50, (RES, RES))) for r, (o, c) in zip(ref, V)]; e = np.array([W.ecart(*q) for q in L]); f = np.array([W.pire_carre(*q) for q in L])
        return (*e.mean(0), *f.max(0))
    def tente(k):
        obs = ouvre(p)
        for o in obs:
            m = o.matrix_world.to_scale().x; f = ech * m                       # unités du maillage → cm
            if cach[0]: A.retire_cachees(o, jeu=.05 * taille, pas=.03 * taille, ech=ech)
            if k >= 0: A.simplifie(o, paliers[k] / ech, rad=.035 * taille / ech, uv=.9 * taille / ech)
        ecrit(tmp); b = W.charge(tmp, tex, ech); E = mesure(b)
        e = E; boite = max(np.abs(a.mn - b.mn).max(), np.abs(a.mx - b.mx).max())
        return len(b.P), e, boite
    def bon(r): return all(x <= y for x, y in zip(r[1], LIMITES)) and r[2] < .012 * taille
    r = (n0, (9e9,) * 5, 9e9) if rapide else tente(-1); cach[0] = cachees and bon(r)
    if cachees and not cach[0]: r = tente(-1)                                            # coques ouvertes : les faces cachées y sont mal reconnues, on les garde
    garde = (-1, r) if bon(r) else None
    if garde:
        while bas < haut:                                                      # dichotomie sur la force
            k = (bas + haut) // 2; r = tente(k)
            if bon(r): garde = (k, r); bas = k + 1
            else: haut = k
    base = garde[0] if garde else -2; ratio = None
    def tente2(r_):                                                          # en plus : fusion d'arêtes à travers les coutures UV
        obs = ouvre(p)
        for o in obs:
            if cach[0]: A.retire_cachees(o, jeu=.05 * taille, pas=.03 * taille, ech=ech)
            if A.tris(o.data) > 24: A.decime(o, r_)
        ecrit(tmp); b = W.charge(tmp, tex, ech); e = mesure(b)
        return len(b.P), e, max(np.abs(a.mn - b.mn).max(), np.abs(a.mx - b.mx).max())
    b0, b1 = .2, 1.0
    for essai_ in range(3 if rapide else 6):
        m_ = (.62, .74, .86)[essai_] if rapide else (b0 + b1) / 2; r = tente2(m_)
        if bon(r):
            b1 = m_
            if not garde or r[0] < garde[1][0]: garde = (base, r); ratio = m_
            if rapide: break
        else: b0 = m_
    if garde and garde[1][0] < n0:
        r = tente2(ratio) if ratio else tente(garde[0])
        if not essai: os.replace(tmp, p)
        print("OK", nom, n0, "->", r[0], "fusion %.2f" % ratio if ratio else "palier %d" % garde[0], "écart", [round(float(x), 2) for x in r[1]], flush=True); return n0, r[0]
    print("INCHANGE", nom, n0, flush=True); return n0, n0


if __name__ == "__main__":
    essai = "--essai" in sys.argv; cachees = "--garde-cachees" not in sys.argv; tot = [0, 0]
    for p in [x for x in sys.argv[1:] if x.endswith(".fbx")]:
        n, m = allege(os.path.abspath(p), essai, cachees=cachees, rapide="--rapide" in sys.argv); tot[0] += n; tot[1] += m
    print("TOTAL", tot)
