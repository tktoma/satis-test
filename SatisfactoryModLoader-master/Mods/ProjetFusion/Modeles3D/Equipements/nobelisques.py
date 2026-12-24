# -*- coding: utf-8 -*-
"""Nobélisques et marais (2026-12-24, tktoma) : nobélisque à trou noir, nobélisque à neutrons, fuite de gaz, et les effets de leurs explosions.
Même atelier que equipements.py (repris par exec) : pièces séparées, texture commune, icône, contrôle des faces à l'envers.
Repère des nobélisques : celui de SK_NobeliskBomb_* du jeu (Z = axe, cœur à l'origine, de z = -16 à 19, 7 à 8,5 cm de rayon) ; pièces :
  Base (corps, cage, antenne), Coeur, Anneau et Anneau2 (cardans), Petale (x4, charnière en x = 6,6 z = 7,5) ; mouvements : PFNobelisks.cpp.
Fuite de gaz (cm) : Base (croûte et cheminée), Plaque (x5, charnière en x = 88 z = 14) ; mouvements : PFGasLeak.cpp.
python3 nobelisques.py -- <dossier des icônes> [Nom ...]   APERCU=1 : aperçu rapide dans /tmp/pf_design"""
import os
_ici = os.path.dirname(os.path.abspath(__file__))
_s = open(os.path.join(_ici, "equipements.py"), encoding="utf-8").read()
_a, _r = _s.split("# nom : dessin, montage", 1)
_b = _r[_r.index("def assemble("):].replace("{\"HoverMk2\": 0.45, \"Bouclier\": 0.6}.get(nom, 1.4)", "ECH_SOL.get(nom, 1.0)")
_b = _b[:_b.index("# ================================================================== effets")]
__file__ = os.path.join(_ici, "equipements.py")
exec(compile(_a, "equipements_a", "exec"))

def tourne4(f, n=4, dec=0.0):
    for k in range(n): tourne(groupe(f), 2 * PI / n * k + dec, "Z")
def courbe_z(pts, larg, ep, mat, bevel=0.25):
    """Lame dans le plan XZ : contour (x, z) extrudé en Y."""
    o = prisme(pts, larg, mat=mat, bevel=bevel); o.data.transform(Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))); return o

def bombe(trou):
    vif = matiere("vif", (255, 150, 50) if trou else (120, 215, 255), lum=4.5, lum_rgb=(255, 120, 30) if trou else (70, 190, 255))
    cuivre = matiere("cuivre", (196, 104, 56), met=1.0, rug=0.32, usure=0.3)
    violet = matiere("violet", (70, 48, 120), met=0.55, rug=0.35); plomb = matiere("plomb", (92, 98, 108), met=0.8, rug=0.5)
    CORPS, COL = (violet, ORANGE) if trou else (JAUNE, SOMBRE)
    # --- corps : culot, bobine, collerette
    revol([(0, -16), (4.2, -16), (5.6, -14.8), (6.2, -13.4), (6.2, -11.6), (5.4, -10.6), (0, -10.6)], SOMBRE, n=32)
    revol([(0, -11.2), (5.0, -11.2), (6.6, -10.0), (7.0, -8.6), (7.0, -7.4), (6.0, -6.2), (0, -6.2)], CORPS, n=32)
    for z in (-10.9, -6.6): tore_(5.55, 0.42, (0, 0, z), mat=cuivre if trou else ACIER, n=32, m=8)
    tore_(6.25, 0.28, (0, 0, -12.5), mat=vif, n=32, m=6)
    revol([(3.0, -6.4), (4.6, -6.4), (4.9, -5.4), (3.6, -4.9), (3.0, -5.2), (3.0, -6.4)], ACIER, n=28)       # coupelle sous le cœur
    tourne4(lambda: (boite(2.6, 3.4, 5.6, loc=(6.2, 0, -12.6), mat=COL, bevel=0.5), boite(0.5, 1.9, 2.2, loc=(7.6, 0, -11.9), mat=vif, bevel=0.0),
                     boite(3.2, 2.2, 1.5, loc=(6.4, 0, -15.6), mat=ACIER, bevel=0.35)))                                          # griffes magnétiques
    # --- cage : 4 montants courbes qui passent hors des anneaux et portent la couronne du haut
    def montant():
        courbe_z([(5.2, -8.4), (7.3, -6.4), (8.3, -3.0), (8.5, 0.6), (8.1, 4.2), (7.0, 7.0), (6.2, 6.6), (7.2, 3.8), (7.55, 0.6), (7.4, -2.6), (6.5, -5.2), (4.7, -6.8)], 1.5, 0, ACIER, 0.2)
        boite(0.5, 0.7, 5.0, loc=(8.55, 0, 0.2), mat=vif, bevel=0.0)
    tourne4(montant, dec=PI / 4)
    revol([(5.2, 6.0), (7.0, 6.0), (7.6, 6.7), (7.4, 7.6), (6.6, 8.2), (5.2, 8.2), (5.2, 6.0)], COL, n=36)
    tore_(7.35, 0.24, (0, 0, 6.9), mat=vif, n=36, m=6)
    tourne4(lambda: (cyl(0.75, 3.0, loc=(6.6, 0, 7.9), rot=(PI / 2, 0, 0), mat=ACIER, n=14),))                                      # charnières
    # antenne d'amorçage, sous les pétales
    revol([(0, 6.4), (2.4, 6.4), (2.8, 7.4), (2.0, 8.6), (1.0, 9.2), (0.9, 14.6), (0, 14.6)], SOMBRE, n=20)
    for z in (10.2, 11.7, 13.2): tore_(1.25, 0.26, (0, 0, z), mat=cuivre, n=18, m=6)
    sphere(1.35, (0, 0, 15.4), mat=vif, n=18)
    for k in range(4):
        w = PI / 4 + PI / 2 * k; tube_courbe([(2.2 * math.cos(w), 2.2 * math.sin(w), 6.8), (4.4 * math.cos(w), 4.4 * math.sin(w), 7.0), (5.6 * math.cos(w), 5.6 * math.sin(w), 6.9)], 0.42, CAOUTCHOUC, res=6, bev=1)
    if not trou:                                # ailettes de plomb
        tourne4(lambda: boite(2.2, 0.7, 3.4, loc=(7.0, 0, -8.6), mat=plomb, bevel=0.2), 8, PI / 8)

    # --- cœur
    piece("Coeur", (0, 0, 0))
    if trou:
        noir = matiere("abime", (4, 3, 8), rug=0.08, usure=0.0, salete=0.0, bruit=0.0)
        sphere(2.9, mat=noir, n=30)
        for a, b, z in ((3.15, 4.6, 0.0),): revol([(a, -0.16), (b, -0.05), (b, 0.05), (a, 0.16), (a, -0.16)], vif, Matrix.Rotation(0.32, 4, "X"), n=36)
        tore_(3.02, 0.13, (0, 0, 0), rot=(PI / 2, 0, 0.4), mat=vif, n=36, m=6)
    else:
        for k in range(7):
            x, y = (0, 0) if k == 6 else (1.75 * math.cos(PI / 3 * k), 1.75 * math.sin(PI / 3 * k))
            cyl(0.78, 6.4, loc=(x, y, 0), mat=vif, n=14, bevel=0.2)
            for z in (-3.4, 3.4): cyl(0.95, 0.9, loc=(x, y, z), mat=ACIER, n=14)
        for z in (-2.0, 2.0): revol([(2.5, z - 0.3), (3.3, z - 0.3), (3.3, z + 0.3), (2.5, z + 0.3), (2.5, z - 0.3)], SOMBRE, n=28)

    # --- cardans : deux anneaux croisés
    def cardan(R, ep, mat, n):
        revol([(R - ep, -ep), (R - ep * .2, -ep * 1.35), (R + ep, -ep * .8), (R + ep, ep * .8), (R - ep * .2, ep * 1.35), (R - ep, ep), (R - ep, -ep)], mat, n=40)
        for k in range(n):
            tourne(groupe(lambda: (boite(ep * 2.9, 1.5, ep * 3.0, loc=(R, 0, 0), mat=COL if k % 2 else ACIER, bevel=0.2), boite(0.25, 0.8, ep * 1.7, loc=(R - ep * 1.45, 0, 0), mat=vif))), 2 * PI / n * k)
    piece("Anneau", (0, 0, 0)); cardan(6.35, 0.55, ACIER, 6)
    piece("Anneau2", (0, 0, 0)); cardan(5.0, 0.45, cuivre if trou else BLANC, 4)

    # --- pétale : écaille du dôme, charnière en (6,6 ; 7,5) ; les quatre ferment la pointe
    piece("Petale", (0, 0, 0))
    ext = [(7.1, 8.3), (7.2, 10.4), (6.3, 13.2), (4.6, 16.0), (2.4, 18.2), (0.7, 18.9)]; n_ = 7
    bm = bmesh.new()
    def couche(d):
        L = []
        for r, z in ext:
            r = max(r - d, 0.35); L.append([bm.verts.new((r * math.cos(a), r * math.sin(a), z - d * .5)) for a in [(-PI / 4 + .045) + (PI / 2 - .09) * i / (n_ - 1) for i in range(n_)]])
        return L
    A, B = couche(0.0), couche(0.75)
    for j in range(len(ext) - 1):
        for i in range(n_ - 1): bm.faces.new((A[j][i], A[j][i + 1], A[j + 1][i + 1], A[j + 1][i])); bm.faces.new((B[j][i], B[j + 1][i], B[j + 1][i + 1], B[j][i + 1]))
    for i in range(n_ - 1): bm.faces.new((A[0][i], B[0][i], B[0][i + 1], A[0][i + 1])); bm.faces.new((A[-1][i], A[-1][i + 1], B[-1][i + 1], B[-1][i]))
    for j in range(len(ext) - 1): bm.faces.new((A[j][0], A[j + 1][0], B[j + 1][0], B[j][0])); bm.faces.new((A[j][-1], B[j][-1], B[j + 1][-1], A[j + 1][-1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new("petale"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("petale", me); SC.collection.objects.link(o); fin(o, CORPS if trou else BLANC)
    courbe_z([(7.0, 8.6), (7.75, 9.2), (7.75, 10.8), (6.8, 13.6), (5.1, 16.3), (3.6, 17.6), (3.2, 17.0), (4.6, 15.7), (6.1, 13.2), (7.0, 10.4)], 1.7, 0, COL, 0.2)                                    # nervure
    courbe_z([(7.7, 9.6), (7.95, 9.8), (7.95, 10.8), (7.0, 13.6), (5.7, 15.7), (5.5, 15.5), (6.7, 13.5), (7.7, 10.7)], 0.55, 0, vif, 0.0)
    boite(2.0, 2.4, 1.6, loc=(6.9, 0, 8.4), mat=ACIER, bevel=0.35)
    if not trou:                                # trèfle radioactif de chaque côté de la nervure
        for s in (-1, 1):
            w = s * 0.47; M_ = Matrix.Rotation(w, 4, "Z") @ Matrix.Translation((6.93, 0, 11.6)) @ Matrix.Rotation(math.radians(72), 4, "Y") @ Matrix.Rotation(PI / 2, 4, "Z")
            etiquette("", 2.3, 2.3, (0, 0, 0), M=M_, fond=(240, 190, 30), dessin=_trefle, sale=0.2)

def _trefle(d, W, H):
    c = W / 2; r = W * .46
    d.ellipse((c - r, c - r, c + r, c + r), fill=(240, 190, 30), outline=(20, 20, 22), width=max(1, int(W * .03)))
    for k in range(3): d.pieslice((c - r * .86, c - r * .86, c + r * .86, c + r * .86), 60 + 120 * k, 120 + 120 * k, fill=(20, 20, 22))
    d.ellipse((c - r * .30, c - r * .30, c + r * .30, c + r * .30), fill=(240, 190, 30)); d.ellipse((c - r * .19, c - r * .19, c + r * .19, c + r * .19), fill=(20, 20, 22))

def NobeliskTrouNoir(): bombe(True)
def NobeliskNeutrons(): bombe(False)

def monte_bombe(P):
    I = Matrix.Identity(4)
    r = [("Base", (0, 0, 0), 1, I), ("Coeur", (0, 0, 0), 1, I), ("Anneau", (0, 0, 0), 1, Matrix.Rotation(0.9, 4, "Y")), ("Anneau2", (0, 0, 0), 1, Matrix.Rotation(-0.8, 4, "X"))]
    return r + [("Petale", (0, 0, 0), 1, Matrix.Rotation(PI / 2 * k, 4, "Z")) for k in range(4)]

# ================================================================== FUITE DE GAZ
def FuiteGaz():
    vase = matiere("vase", (74, 66, 52), rug=0.85, usure=0.15, bruit=0.25, relief=0.5, fissures=0.6)
    roc = matiere("roc", (92, 86, 78), rug=0.8, usure=0.35, bruit=0.22, relief=0.6)
    soufre = matiere("soufre", (214, 190, 52), rug=0.6, usure=0.2, bruit=0.2)
    lueur = matiere("lueur_gaz", (170, 230, 60), lum=2.6, lum_rgb=(150, 220, 40), rug=0.6)
    fond = matiere("fond", (14, 14, 10), rug=0.95, usure=0.0)
    rnd = random.Random(12)
    # croûte : bourrelet irrégulier autour de la cheminée, qui s'enfonce dans le sol
    n = 40; prof = [(205, -30), (178, 1), (140, 9), (112, 17), (96, 20), (84, 13), (78, -6), (74, -60)]
    al = [[1 + rnd.uniform(-.10, .10) if 0 < j < 5 else 1 for _ in range(n)] for j in range(len(prof))]; hz = [[rnd.uniform(-3.5, 3.5) if 0 < j < 5 else 0 for _ in range(n)] for j in range(len(prof))]
    lobe = [1 + .13 * math.sin(3 * 2 * PI * i / n + .7) + .08 * math.sin(5 * 2 * PI * i / n) for i in range(n)]
    bm = bmesh.new(); G = []
    for j, (r, z) in enumerate(prof):
        G.append([bm.verts.new(((r * (lobe[i] if j < 3 else 1) * al[j][i]) * math.cos(2 * PI * i / n), (r * (lobe[i] if j < 3 else 1) * al[j][i]) * math.sin(2 * PI * i / n), z + hz[j][i])) for i in range(n)])
    for j in range(len(prof) - 1):
        for i in range(n): bm.faces.new((G[j][i], G[j][(i + 1) % n], G[j + 1][(i + 1) % n], G[j + 1][i]))
    me = bpy.data.meshes.new("croute"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("croute", me); SC.collection.objects.link(o); fin(o, vase)
    # fond de la cheminée : lueur dans le noir
    revol([(0, -58), (30, -56), (52, -50), (76, -46), (76, -60), (0, -60)], fond, n=28); revol([(0, -52), (18, -51), (30, -54), (0, -55)], lueur, n=20)
    for k in range(7):                                    # fentes lumineuses qui rayonnent dans la croûte
        w = 2 * PI * k / 7 + rnd.uniform(-.2, .2); L = rnd.uniform(38, 62)
        g = groupe(lambda: prisme([(98, -3.2), (112, -4.4), (98 + L * .6, -1.6), (98 + L, 0.4), (98 + L * .6, 2.4), (112, 3.6), (98, 3.0)], 7, loc=(0, 0, 13), mat=lueur)); place(g, Matrix.Rotation(w, 4, "Z") @ Matrix.Translation((0, 0, 11)) @ Matrix.Rotation(math.radians(6.0), 4, "Y"))
    for k in range(13):                                   # blocs basculés autour
        w = 2 * PI * k / 13 + rnd.uniform(-.18, .18); r = rnd.uniform(112, 176); t = rnd.uniform(11, 27)
        roche(t, (r * math.cos(w), r * math.sin(w), t * .25), roc, graine=k + 3, aplati=.75, irreg=.45, subdiv=2)
    for k in range(16):                                   # cristaux de soufre sur le bord
        w = 2 * PI * k / 16 + rnd.uniform(-.15, .15); r = rnd.uniform(90, 106); d = Vector((math.cos(w) * rnd.uniform(.0, .7), math.sin(w) * rnd.uniform(.0, .7), 1))
        cristal_pointe((r * math.cos(w), r * math.sin(w), 13), tuple(d.normalized()), rnd.uniform(9, 21), rnd.uniform(2.6, 5), soufre)
    # plaque : quartier de croûte, posé sur le trou ; charnière au bord extérieur
    piece("Plaque", (0, 0, 0))
    m = 6; a0 = PI / 5 - .05; bm = bmesh.new(); H, B = [], []
    for j, r in enumerate((9, 34, 62, 90)):
        H.append([bm.verts.new((r * (1 + rnd.uniform(-.05, .05)) * math.cos(-a0 + 2 * a0 * i / m), r * math.sin(-a0 + 2 * a0 * i / m), (30, 27, 24, 17)[j] + rnd.uniform(-2.4, 2.4))) for i in range(m + 1)])
        B.append([bm.verts.new((r * math.cos(-a0 + 2 * a0 * i / m) * .98, r * math.sin(-a0 + 2 * a0 * i / m) * .94, (17, 13, 9, 3)[j])) for i in range(m + 1)])
    for j in range(3):
        for i in range(m): bm.faces.new((H[j][i], H[j + 1][i], H[j + 1][i + 1], H[j][i + 1])); bm.faces.new((B[j][i], B[j][i + 1], B[j + 1][i + 1], B[j + 1][i]))
        bm.faces.new((H[j][0], B[j][0], B[j + 1][0], H[j + 1][0])); bm.faces.new((H[j][m], H[j + 1][m], B[j + 1][m], B[j][m]))
    for i in range(m): bm.faces.new((H[0][i], H[0][i + 1], B[0][i + 1], B[0][i])); bm.faces.new((H[3][i], B[3][i], B[3][i + 1], H[3][i + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new("plaque"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("plaque", me); SC.collection.objects.link(o); fin(o, roc)
    for r, w in ((30, .1), (52, -.32), (70, .3), (60, .02)): roche(rnd.uniform(6, 9), (r * math.cos(w), r * math.sin(w), 25), roc, graine=int(r), aplati=.6, irreg=.4, subdiv=2)
    for r, w in ((22, -.3), (44, .38), (76, -.1)): cristal_pointe((r * math.cos(w), r * math.sin(w), 23), (.15, .1, 1), rnd.uniform(8, 14), 2.8, soufre)

def monte_fuite(P): return [("Base", (0, 0, 0), 1, Matrix.Identity(4))] + [("Plaque", (0, 0, 0), 1, Matrix.Rotation(2 * PI / 5 * k, 4, "Z")) for k in range(5)]

ECH_SOL = {"NobeliskTrouNoir": 1.75, "NobeliskNeutrons": 1.75, "FuiteGaz": 1.0}
EQUIPEMENTS = {"NobeliskTrouNoir": (NobeliskTrouNoir, monte_bombe, 1.0, 0.8, (0.9, -1.2, 0.35)), "NobeliskNeutrons": (NobeliskNeutrons, monte_bombe, 1.0, 0.8, (0.9, -1.2, 0.35)),
               "FuiteGaz": (FuiteGaz, monte_fuite, 1.0, 0.8, (1.0, -1.1, 1.0))}
exec(compile(_b, "equipements_b", "exec"))

# ================================================================== effets : maillages nus (matériaux : pf_equipements.py)
def effets():
    """SM_PF_Sphere : rayon 100 (UV.x longitude, UV.y latitude). SM_PF_Disque : disque d'accrétion, rayon 58 à 150 (UV.x du bord intérieur au bord
    extérieur, UV.y autour). SM_PF_Geyser : trois nappes évasées, 900 de haut (UV.x autour, UV.y de bas en haut)."""
    prepare(1.0, "modele")
    def sort_(nom, bm):
        me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(nom, me); SC.collection.objects.link(o)
        for p in me.polygons: p.use_smooth = True
        me.materials.append(bpy.data.materials.new("PF_Effet")); print("EFFET", nom, sum(len(p.vertices) - 2 for p in me.polygons)); ecrit_fbx(o, os.path.join(EQ, nom + ".fbx"), "PF_Effet")
    def nappe(bm, uv, prof, n, us):
        """Surface de révolution : prof = [(rayon, z)], us = coordonnée le long du profil."""
        g = [[bm.verts.new((r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), z)) for i in range(n)] for r, z in prof]
        for j in range(len(prof) - 1):
            for i in range(n):
                f = bm.faces.new((g[j][i], g[j][(i + 1) % n], g[j + 1][(i + 1) % n], g[j + 1][i]))
                for q, (a, b) in zip(f.loops, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))): q[uv].uv = (a / n, us[b])
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap"); m = 24
    nappe(bm, uv, [(max(100 * math.sin(PI * j / m), 0.02), -100 * math.cos(PI * j / m)) for j in range(m + 1)], 48, [j / m for j in range(m + 1)])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); sort_("SM_PF_Sphere", bm)
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap"); rs = [58, 66, 78, 96, 120, 150]
    nappe(bm, uv, [(r, 5 * (1 - (r - 58) / 92) ** 2) for r in rs], 72, [(r - 58) / 92 for r in rs])
    for f in bm.faces:                                    # ici UV.x = rayon, UV.y = tour
        for q in f.loops: a, b = q[uv].uv; q[uv].uv = (b, a)
    sort_("SM_PF_Disque", bm)
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
    for k, e in enumerate((1.0, .66, .36)):
        zs = [0, 60, 160, 300, 480, 690, 900]; nappe(bm, uv, [((26 + 205 * (z / 900) ** .75) * e, z * (1 - .08 * k)) for z in zs], 28, [z / 900 for z in zs])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); sort_("SM_PF_Geyser", bm)
if not APERCU and (not SEULS or "Effets" in SEULS): effets()
