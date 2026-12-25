# -*- coding: utf-8 -*-
"""Équipements du joueur (2026-12-24, tktoma) : hover pack Mk2, bouclier électrique, pistolet laser. Modèles faits à la main dans le
style du jeu, animés par le C++ (PFEquipmentFx / PFLaserPistol / PFEnergyShield). Boîte à outils : Modeles3D/Objets/design_objets.py.
  - toutes les pièces d'un équipement partagent la même texture (T_<Nom>_BC couleur, T_<Nom>_MRE : R métal, G rugosité, B lumière, comme
    les cartes « Refl » des équipements du jeu : le pistolet utilise ainsi le matériau 1re personne du jeu) ;
  - SM_<Nom>_<Piece>.fbx : une pièce, origine à son pivot ; SM_<Nom>.fbx : l'ensemble monté (objet au sol, sur les tapis) ;
  - icône T_<Nom>.png.
Repères (cm) : hover et bouclier = squelette du personnage (face vers -Y ici, +Y dans Unreal ; dos vers +Y), pistolet = pistolet à clous du
jeu (poignée à l'origine, canon vers -Y). Blender (x, y, z) = Unreal (x, -y, z).
python3 equipements.py -- <dossier des icônes> [Nom ...]   APERCU=1 : géométrie et icône rapide, rien d'écrit dans le mod
"""
import os, sys
EQ = os.path.dirname(os.path.abspath(__file__))
OBJETS = os.path.join(os.path.dirname(EQ), "Objets")
_src = open(os.path.join(OBJETS, "design_objets.py"), encoding="utf-8").read().split("jpath = os.path.join")[0]
__file__ = os.path.join(OBJETS, "design_objets.py")
exec(compile(_src, "design_objets.py", "exec"))
DESIGNS.clear()
TEX = 2048
APERCU = os.environ.get("APERCU")
PI = math.pi
COURANTE = ["Base"]          # pièce en cours
PIVOTS = {}                  # pièce -> pivot
def piece(nom, pivot=(0, 0, 0)):
    """Tout ce qui est dessiné ensuite appartient à cette pièce."""
    _marque(); COURANTE[0] = nom; PIVOTS[nom] = Vector(pivot)
def _marque():
    for o in OBJS:
        if "piece" not in o: o["piece"] = COURANTE[0]
def tourne(objs, angle, axe="Z", centre=(0, 0, 0)):
    place(objs, Matrix.Translation(centre) @ Matrix.Rotation(angle, 4, axe) @ Matrix.Translation(-Vector(centre)))
def groupe(f):
    """Objets créés par f()."""
    n = len(OBJS); f(); return OBJS[n:]
def tore_(R, r, loc, rot=(0, 0, 0), mat=None, n=40, m=10): return tore(R, r, loc=loc, rot=rot, mat=mat, n=n, m=m)
def revol(points, mat, M=None, n=40):
    o = fin(profil_revolution(points, n), mat); aretes_vives(o, 35)
    if M is not None: o.data.transform(M)
    return o
# Modèle tenu devant les yeux (pistolet, 2026-12-24, tktoma : « lisse le modèle ») : rondes deux fois plus fines, arêtes toutes arrondies,
# normales pondérées par la surface (les faces plates restent plates, seuls les arrondis dégradent la lumière).
LISSE = False
BMIN = 0.35                  # arrondi donné aux arêtes qui n'en avaient pas (dessin 4 fois plus grand : moins de 1 mm)
_seg, _fin, _tube = seg_, fin, tube_courbe
def seg_(n, mini=6): return _seg(n, mini) if not LISSE or n <= 6 else max(16, int(round(n * 1.8)))
def fin(o, mat, lisse=True, bevel=0.0, seg=2): return _fin(o, mat, lisse, bevel * 1.35 if bevel > 0 else BMIN, 3 if bevel > 0 else 1) if LISSE else _fin(o, mat, lisse, bevel, seg)
def tube_courbe(points, r, mat, r_fin=None, res=12, bev=3): return _tube(points, r, mat, r_fin, res * 2 if LISSE else res, bev + 1 if LISSE else bev)
def normales(o):
    if LISSE: m = o.modifiers.new("n", "WEIGHTED_NORMAL"); m.keep_sharp = True; m.weight = 60
def ovale(a, b, n=40, e=2.7):
    """Contour ovale un peu carré (section de poignée)."""
    return [(a * math.copysign(abs(math.cos(t)) ** (2 / e), math.cos(t)), b * math.copysign(abs(math.sin(t)) ** (2 / e), math.sin(t))) for t in [2 * PI * i / n for i in range(n)]]
def arrondi(pts, tours=2):
    """Contour adouci : chaque angle est coupé deux fois (Chaikin)."""
    for _ in range(tours): pts = [tuple(a * (1 - t) + b * t for a, b in zip(p, q)) for p, q in zip(pts, pts[1:] + pts[:1]) for t in (0.25, 0.75)]
    return pts
AXE_Y = Matrix.Rotation(PI / 2, 4, "X")        # Z -> -Y
def plaque(pts, ep, mat, M, bevel=0.4):
    o = prisme(pts, ep, mat=mat, bevel=bevel); o.data.transform(M); return o


# ------------------------------------------------------------------ finesse du pistolet (2026-12-25, tktoma : « toujours en basse qualité en main »)
def surface_fine(nom):
    """Grain de la matière en relief (carte normale) et rugosité qui varie, au lieu d'une valeur plate partout."""
    d = MATS[nom]; m = bpy.data.materials[nom]; nt = m.node_tree; N = nt.nodes; L = nt.links
    tc = N.new("ShaderNodeTexCoord").outputs["Object"]
    def bruit_(ech, etire=(1, 1, 1), detail=3):
        mp = N.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = etire; L.new(tc, mp.inputs["Vector"])
        n = N.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = ech; n.inputs["Detail"].default_value = detail; L.new(mp.outputs[0], n.inputs["Vector"]); return n.outputs["Fac"]
    if d["lum"] > 0: return
    if nom == "caoutchouc":                          # quadrillage antidérapant : deux trames croisées à 45°
        v = []
        for s in (1, -1):
            mp = N.new("ShaderNodeMapping"); mp.inputs["Rotation"].default_value = (s * PI / 4, 0, 0); L.new(tc, mp.inputs["Vector"])
            w = N.new("ShaderNodeTexWave"); w.bands_direction = "Z"; w.inputs["Scale"].default_value = 0.46; L.new(mp.outputs[0], w.inputs["Vector"]); v.append(w.outputs["Fac"])
        h = N.new("ShaderNodeMath"); h.operation = "MINIMUM"; L.new(v[0], h.inputs[0]); L.new(v[1], h.inputs[1]); h = h.outputs[0]; dist = 0.16
    elif d["met"] >= 0.9: h = bruit_(1.0, (5.0, 0.35, 5.0), 4); dist = 0.045          # brossé dans la longueur
    else: h = bruit_(2.4, detail=2); dist = 0.035                                     # peinture légèrement granuleuse
    b = N.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.8; b.inputs["Distance"].default_value = dist; L.new(h, b.inputs["Height"]); L.new(b.outputs["Normal"], d["p"].inputs["Normal"])
    d["relief"] = 1.0
    g = N.new("ShaderNodeMapRange"); g.inputs["From Min"].default_value = 0.32; g.inputs["From Max"].default_value = 0.68
    g.inputs["To Min"].default_value = max(0.12, d["rug"] - 0.14); g.inputs["To Max"].default_value = min(1.0, d["rug"] + 0.13)
    L.new(bruit_(0.35, (1, 1, 1), 7), g.inputs["Value"]); d["rug_noeud"] = g.outputs["Result"]; L.new(g.outputs["Result"], d["p"].inputs["Roughness"])

def lueur_nette(nom):
    """Le matériau d'équipement du jeu éclaire toute la surface où le canal B est plein, sans regarder la couleur : l'écran devenait un
    rectangle blanc (vu en jeu, 25/12). La lueur suit donc la clarté du dessin, et la pile photonique est adoucie pour ne pas saturer."""
    import numpy as np
    bc = np.asarray(Image.open(os.path.join(EQ, "T_%s_BC.png" % nom)).convert("RGB")).astype(np.uint8); p_ = os.path.join(EQ, "T_%s_MRE.png" % nom)
    m = np.asarray(Image.open(p_).convert("RGB")).copy()
    if bc.shape != m.shape: bc = np.asarray(Image.fromarray(bc).resize(m.shape[1::-1], Image.LANCZOS))
    vif = np.clip((bc.max(axis=2).astype(np.float32) / 255 - 0.3) / 0.4, 0, 1); pale = bc.min(axis=2) > 90
    m[..., 2] = (m[..., 2] * vif * np.where(pale, 0.45, 1.0)).astype(np.uint8)
    m[..., 0] = np.minimum(m[..., 0], 205)            # métal pur = noir dans l'ombre : les tiges disparaissaient
    Image.fromarray(m).save(p_)

def finesse_pistolet(K, k, axe, E_, ZA, Yb, pile, rouge, cuivre):
    """Visserie, joints, rainures, collerettes : ce qu'on voit de près, surtout de l'arrière (vue à la première personne)."""
    global LISSE
    LISSE = False                                    # petites pièces : arrondis réglés une par une, sans doubler les triangles
    pi2 = 2 * PI; R = lambda a, r_: (r_ * K * math.cos(a), r_ * K * math.sin(a))
    def vis(M_, ray=0.3, h=0.28):                    # tête à six pans creux
        cyl_ = cyl(ray * K, h * K, mat=ACIER, n=18, bevel=0.12); c = cyl(ray * 0.52 * K, 0.05 * K, loc=(0, 0, h * 0.5 * K), mat=NOIR, n=6); place([cyl_, c], M_)
    # culasse, face au joueur
    F = axe(0.0) @ Matrix.Translation((0, 0, 0.6 * K)); AR = F @ Matrix.Rotation(PI, 4, "X")            # AR : Z local vers le joueur
    dents = []
    for i in range(40):
        for da, ray in ((0.0, 3.32), (0.18, 3.55), (0.62, 3.55), (0.8, 3.32)): dents.append(R(pi2 * (i + da) / 40, ray))
    o = prisme(dents, 1.3 * K, mat=ORANGE, bevel=0.12); o.data.transform(F @ Matrix.Translation((0, 0, -10.7 * K)))
    g = groupe(lambda: [revol([(0.0, 11.2 * K), (2.95 * K, 11.2 * K), (2.95 * K, 11.42 * K), (2.8 * K, 11.55 * K), (2.0 * K, 11.55 * K), (1.95 * K, 11.42 * K), (0.0, 11.42 * K)], SOMBRE, n=48), tore_(3.0 * K, 0.11 * K, (0, 0, 11.4 * K), mat=ACIER, n=48, m=8),
                        tore_(1.72 * K, 0.17 * K, (0, 0, 11.46 * K), mat=pile, n=40, m=8),
                        revol([(0.0, 11.3 * K), (1.42 * K, 11.3 * K), (1.42 * K, 11.72 * K), (1.3 * K, 11.84 * K), (1.08 * K, 11.88 * K), (1.08 * K, 12.4 * K), (0.94 * K, 12.55 * K), (0.0, 12.55 * K)], ACIER, n=40),
                        boite(1.5 * K, 0.26 * K, 0.12 * K, loc=(0, 0, 12.53 * K), mat=NOIR)])
    place(g, AR)
    for i in range(6):
        a = pi2 * i / 6; x, y = R(a, 2.4); vis(AR @ Matrix.Translation((x, y, 11.62 * K)), 0.27, 0.22)
        x, y = R(a + pi2 / 12, 2.4); g = [boite(0.86 * K, 0.2 * K, 0.08 * K, mat=NOIR)]; place(g, AR @ Matrix.Translation((x, y, 11.56 * K)) @ Matrix.Rotation(a + pi2 / 12 + PI / 2, 4, "Z"))
    for z in (7.0, 8.3, 9.6): place([tore_(2.62 * K, 0.1 * K, (0, 0, z * K), mat=SOMBRE, n=36, m=8)], AR)
    place([tore_(3.5 * K, 0.12 * K, (0, 0, 5.9 * K), mat=ORANGE, n=48, m=8)], AR)
    # boîtier : joints d'assemblage, voyants arrière
    for y in (3.7, -4.1):
        q = [(a * 1.008 * K, b * 1.008 * K) for a, b in [(-4.4, -2.8), (-2.8, -4.4), (2.8, -4.4), (4.4, -2.8), (4.4, 2.8), (2.8, 4.4), (-2.8, 4.4), (-4.4, 2.8)]]
        o = prisme(q, 0.13 * K, mat=NOIR, bevel=0.05); o.data.transform(axe(y))
    for i in range(3): boite(0.62 * K, 0.14 * K, 0.24 * K, loc=k((i - 1) * 0.95, 5.12, ZA + 3.98), mat=rouge if i == 0 else pile, bevel=0.1)
    # capot du dessus : vis et rainures ; rail cranté
    for x in (-1, 1):
        for y in (-4.25, 3.45): vis(Matrix.Translation(k(x * 2.65, y, ZA + 5.45)), 0.26, 0.2)
        boite(0.1 * K, 6.3 * K, 0.06 * K, loc=k(x * 1.75, -0.4, ZA + 5.41), mat=NOIR)
        for y in (-3.6, -0.4, 2.8): boite(0.06 * K, 1.6 * K, 0.12 * K, loc=k(x * 3.21, y, ZA + 4.7), mat=NOIR)
    for i in range(6): boite(2.05 * K, 0.46 * K, 0.36 * K, loc=k(0, -4.62 + i * 0.86, ZA + 6.03), mat=SOMBRE, bevel=0.25)
    # flancs : fond sombre derrière les ouïes, vis, nervures du dessous
    for x in (-1, 1):
        boite(0.07 * K, 4.15 * K, 3.8 * K, loc=k(x * 5.17, 1.38, ZA), mat=SOMBRE, bevel=0.1)
        for y in (3.15, -4.35):
            for z in (-2.12, 2.12): vis(Matrix.Translation(k(x * 5.2, y if y < 0 else 3.32, ZA + z)) @ Matrix.Rotation(x * PI / 2, 4, "Y"), 0.17, 0.12)
        for y in range(7): boite(0.16 * K, 0.34 * K, 1.15 * K, loc=k(x * 2.52, -3.9 + y * 1.15, ZA - 4.75), mat=SOMBRE, bevel=0.2)
    # écran : visière, vis, liseré
    place([boite(4.95 * K, 1.45 * K, 0.3 * K, loc=(0, 0.3 * K, 1.62 * K), mat=SOMBRE, bevel=0.35), boite(4.0 * K, 0.12 * K, 0.16 * K, loc=(0, 0.47 * K, -1.34 * K), mat=ORANGE, bevel=0.1),
           cyl(0.34 * K, 5.1 * K, loc=(0, -0.1 * K, -1.35 * K), rot=(0, PI / 2, 0), mat=ACIER, n=20, bevel=0.2)], E_)
    for x in (-2.13, 2.13):
        for z in (-0.95, 1.1): vis(E_ @ Matrix.Translation((x * K, 0.47 * K, z * K)) @ Matrix.Rotation(-PI / 2, 4, "X"), 0.12, 0.1)
    # cage du barreau : écrous des tirants, évents cerclés, filet sombre sur la tranche
    for i in range(4):
        a = PI / 4 + PI / 2 * i; x, y = R(a, 3.55)
        place([cyl(0.68 * K, 0.42 * K, loc=(x, y, -0.88 * K), mat=ACIER, n=6, bevel=0.2)], axe(Yb - 9.6)); place([cyl(0.66 * K, 0.5 * K, loc=(x, y, 0), mat=ACIER, n=22, bevel=0.25)], axe(-5.72))
        x, y = R(PI / 2 * i, 3.2); place([cyl(0.46 * K, 1.44 * K, loc=(x, y, 0), mat=NOIR, n=22)] + [tore_(0.5 * K, 0.09 * K, (x, y, s * 0.71 * K), mat=ACIER, n=22, m=6) for s in (-1, 1)], axe(Yb - 9.6))
    place([tore_(4.6 * K, 0.08 * K, (0, 0, s * 0.28 * K), mat=NOIR, n=56, m=6) for s in (-1, 1)], axe(Yb - 9.6))
    # embouts des câbles
    for q, ray in (((3.2, 4.2, ZA + 3.5), 0.62), ((2.6, -6.3, ZA + 2.35), 0.62), ((2.4, 4.4, ZA + 4.1), 0.54), ((2.0, -7.7, ZA + 2.3), 0.54)):
        o = cyl(ray * K, 0.8 * K, mat=SOMBRE, n=20, bevel=0.2); o.data.transform(Matrix.Translation(k(*q)) @ AXE_Y); o = tore_(ray * K, 0.08 * K, (0, 0, 0), mat=cuivre, n=20, m=6); o.data.transform(Matrix.Translation(k(*q)) @ AXE_Y)

# ================================================================== HOVER MK2
def HoverMk2():
    """Quatre turbines carénées sur cardans (deux grosses aux épaules, deux petites à la taille), cœur photonique vertical entouré de deux
    couronnes qui tournent en sens inverse, deux volets de queue, batteries de chaque côté."""
    coeur = matiere("coeur", (150, 235, 255), lum=4.0, lum_rgb=(90, 215, 255)); cuivre = matiere("cuivre", (196, 104, 56), met=1.0, rug=0.32, usure=0.3)
    lueur = matiere("lueur", (90, 205, 255), lum=2.6, lum_rgb=(70, 200, 255))
    Y0 = 18.5                                   # le dos du personnage arrive à y = 18
    # plaque dorsale : contre le dos, épouse les omoplates
    prisme([(-17, 112), (17, 112), (21, 120), (21, 150), (15, 160), (-15, 160), (-21, 150), (-21, 120)], 5, mat=SOMBRE, bevel=0.8)
    place(OBJS[-1:], Matrix.Translation((0, Y0 + 2.5, 0)) @ Matrix.Rotation(PI / 2, 4, "X"))
    prisme([(-13, 116), (13, 116), (17, 122), (17, 149), (12, 156), (-12, 156), (-17, 149), (-17, 122)], 8, mat=GRIS, bevel=1.0)
    place(OBJS[-1:], Matrix.Translation((0, Y0 + 8, 0)) @ Matrix.Rotation(PI / 2, 4, "X"))
    for x in (-1, 1):                           # rembourrage et sangles qui passent sur les épaules
        boite(9, 3, 30, loc=(x * 9, Y0 - 0.4, 136), mat=CAOUTCHOUC, bevel=1.0)
        tube_courbe([(x * 10, Y0 + 3, 156), (x * 11.5, 9, 161.5), (x * 12.5, -3, 159.5), (x * 12.5, -10, 154)], 1.5, NOIR, res=8, bev=1)
    # cœur photonique : tube lumineux vertical dans une cage
    C = (0, Y0 + 20, 137)
    cyl(5.4, 30, loc=C, mat=coeur, n=28)
    for z, r in ((-17, 9.0), (17, 9.0)): cyl(r, 5, loc=(0, C[1], C[2] + z), mat=ORANGE, n=32, bevel=0.8); cyl(r * .72, 9, loc=(0, C[1], C[2] + z * 1.12), mat=SOMBRE, n=28, bevel=0.6)
    cyl(4.0, 5, loc=(0, C[1], C[2] + 25.5), mat=ACIER, n=20, bevel=0.5); cyl(4.0, 5, loc=(0, C[1], C[2] - 25.5), mat=ACIER, n=20, bevel=0.5)
    for k in range(4):
        a = PI / 4 + PI / 2 * k; barre((7.6 * math.cos(a), C[1] + 7.6 * math.sin(a), C[2] - 15), (7.6 * math.cos(a), C[1] + 7.6 * math.sin(a), C[2] + 15), 0.75, ACIER, n=8)
    for z in (-19, 19): boite(12, 11, 5, loc=(0, Y0 + 12.5, C[2] + z), mat=SOMBRE, bevel=0.7)       # le cœur tient à la plaque
    # batteries : deux fûts de chaque côté, jauge lumineuse
    for x in (-1, 1):
        P = (x * 15.5, Y0 + 14.5, 131)
        cyl(5.0, 24, loc=P, mat=BLANC, n=24, bevel=0.6)
        for z in (-12.5, 12.5): cyl(5.6, 3.4, loc=(P[0], P[1], P[2] + z), mat=ORANGE, n=24, bevel=0.5)
        for i in range(5): boite(4.2, 1.0, 1.7, loc=(P[0] + x * 1.2, P[1] + 4.7, P[2] - 7 + i * 3.4), mat=lueur)
        cable([(P[0], P[1], P[2] + 14), (P[0] * .95, P[1] + 1, P[2] + 21), (x * 8, C[1] - 2, C[2] + 19)], 0.9, CAOUTCHOUC); cyl(2.0, 3, loc=(P[0], P[1], P[2] + 14.6), mat=cuivre, n=16)
        fic(9, (x * 15.5 + x * 5.15, P[1], 131), rot=(PI / 2, PI / 2, x * PI / 2), fond=(226, 228, 230))
    # bras des grosses turbines : épaulement, vérin, rotule
    for x in (-1, 1):
        prisme([(13, 146), (22, 144), (37, 148), (37, 154), (24, 160), (13, 158)], 9, mat=ORANGE, bevel=1.0)
        place(OBJS[-1:], Matrix.Translation((0, Y0 + 7, 0)) @ Matrix.Rotation(PI / 2, 4, "X"))
        if x < 0: o = OBJS[-1]; o.data.transform(Matrix.Scale(-1, 4, (1, 0, 0))); o.data.flip_normals()
        cyl(4.2, 11, loc=(x * 37, Y0 + 7, 151), rot=(0, PI / 2, 0), mat=SOMBRE, n=24, bevel=0.6); cyl(2.6, 4, loc=(x * 41.5, Y0 + 7, 151), rot=(0, PI / 2, 0), mat=ACIER, n=18)
        barre((x * 16, Y0 + 12.5, 141), (x * 31, Y0 + 12.5, 148), 1.5, ACIER); barre((x * 16, Y0 + 12.5, 141), (x * 24, Y0 + 12.5, 144.8), 2.3, SOMBRE)
        for i in range(3): boite(2.0, 9.6, 5.4, loc=(x * (21 + i * 4.2), Y0 + 7, 151.6 + i * .3), mat=NOIR, bevel=0.3)       # ouïes
        # bras des petites turbines
        barre((x * 14, Y0 + 8, 119), (x * 25, Y0 + 9, 114), 2.6, SOMBRE, n=16); cyl(3.0, 7, loc=(x * 25.5, Y0 + 9, 113.6), rot=(0, PI / 2, 0), mat=ORANGE, n=20, bevel=0.5)
    # dessus : poignée, prise d'air, feu
    poignee(16, 6, (0, Y0 + 8, 156), mat=SOMBRE, ep=2.4); boite(18, 7, 3, loc=(0, Y0 + 8, 156), mat=ORANGE, bevel=0.7)
    for x in (-1, 1): cyl(1.5, 2.4, loc=(x * 6.3, Y0 + 12.2, 157.4), rot=(PI / 2, 0, 0), mat=lueur, n=14)
    # bas : charnières des volets, bloc de puissance
    boite(28, 11, 9, loc=(0, Y0 + 8, 112), mat=GRIS, bevel=1.0); etiquette("HOVER Mk2", 18, 4.6, (0, Y0 + 13.6, 112), rot=(PI / 2, 0, PI), fond=(240, 190, 30))
    for x in (-1, 1): cyl(2.4, 8, loc=(x * 10, Y0 + 11, 105.6), rot=(0, PI / 2, 0), mat=ACIER, n=18)
    danger(5.4, (12.2, Y0 + 12.15, 149), rot=(PI / 2, 0, PI), signe="eclair"); danger(5.4, (-12.2, Y0 + 12.15, 149), rot=(PI / 2, 0, PI), signe="eclair")

    # couronnes : tournent autour du cœur
    piece("Couronne", C)
    revol([(8.6, C[2] - 2.0), (11.6, C[2] - 2.4), (12.6, C[2] - 1.2), (12.6, C[2] + 1.2), (11.6, C[2] + 2.4), (8.6, C[2] + 2.0), (8.6, C[2] - 2.0)], SOMBRE, Matrix.Translation((0, C[1], 0)), n=36)
    for k in range(6):
        g = groupe(lambda: (boite(4.4, 3.4, 5.4, loc=(0, C[1] + 12.4, C[2]), mat=ORANGE if k % 2 == 0 else ACIER, bevel=0.5), boite(2.4, 1.0, 3.0, loc=(0, C[1] + 14.4, C[2]), mat=lueur)))
        tourne(g, PI / 3 * k, "Z", C)

    # nacelle : anneau caréné sur cardan (axe vertical en vol)
    N = (57, Y0 + 7, 151)
    piece("Nacelle", N)
    T = Matrix.Translation((N[0], N[1], 0))
    revol([(13.2, N[2] - 6), (13.2, N[2] + 5), (14.4, N[2] + 7.4), (16.4, N[2] + 7.2), (17.6, N[2] + 5), (17.4, N[2] - 3), (15.8, N[2] - 6.6), (13.2, N[2] - 6)], ORANGE, T, n=44)
    revol([(17.35, N[2] - 2.6), (18.3, N[2] - 2.2), (18.4, N[2] + 1.6), (17.5, N[2] + 2.0)], SOMBRE, T, n=44)
    revol([(13.25, N[2] - 6.1), (14.0, N[2] - 7.4), (15.4, N[2] - 7.3), (15.7, N[2] - 6.55), (13.25, N[2] - 6.1)], lueur, T, n=44)      # lèvre lumineuse du dessous
    for k in range(3):                          # aubes fixes et moyeu
        a = 2 * PI / 3 * k + PI / 6; barre((N[0] + 3 * math.cos(a), N[1] + 3 * math.sin(a), N[2] - 3.4), (N[0] + 13.6 * math.cos(a), N[1] + 13.6 * math.sin(a), N[2] - 3.4), 0.8, ACIER, n=8)
    revol([(0, N[2] - 7), (2.2, N[2] - 6), (3.8, N[2] - 3.4), (3.8, N[2] - 1.0), (0, N[2] - 1.0)], SOMBRE, T, n=20)
    for a in (0.9, -0.9, PI - .9, PI + .9):     # écopes autour de l'anneau
        g = groupe(lambda: boite(3.2, 7, 6.5, loc=(N[0] + 18.6, N[1], N[2] + 0.4), mat=GRIS, bevel=0.6)); tourne(g, a, "Z", N)
        g = groupe(lambda: boite(1.0, 5, 1.2, loc=(N[0] + 20.0, N[1], N[2] + 0.6), mat=lueur)); tourne(g, a, "Z", N)
    cyl(3.6, 5, loc=(N[0] - 18.6, N[1], N[2]), rot=(0, PI / 2, 0), mat=ACIER, n=20, bevel=0.5)      # tourillon côté bras

    # hélice : 7 pales courbes
    piece("Helice", N)
    for k in range(7):
        pale = prisme([(3.2, -1.7), (8, -2.6), (12.7, -1.4), (12.9, 1.0), (8, 1.9), (3.2, 1.4)], 0.5, mat=ACIER if k % 7 else ORANGE)
        for v in pale.data.vertices:
            r = v.co.x; ang = math.radians(38 - 1.6 * r); y, z = v.co.y, v.co.z
            v.co.y = y * math.cos(ang) - z * math.sin(ang); v.co.z = y * math.sin(ang) + z * math.cos(ang)
        pale.data.transform(Matrix.Translation((N[0], N[1], N[2] + 1.4)) @ Matrix.Rotation(2 * PI / 7 * k, 4, "Z"))
    revol([(0, N[2] - 0.8), (3.7, N[2] - 0.8), (3.7, N[2] + 2.2), (2.6, N[2] + 4.2), (0, N[2] + 5.4)], ORANGE, T, n=22)

    # volet de queue : lame articulée
    V = (10, Y0 + 11, 105.6)
    piece("Volet", V)
    M = Matrix.Translation((V[0], V[1], V[2])) @ Matrix.Rotation(PI / 2, 4, "Y") @ Matrix.Rotation(PI, 4, "Z")
    pts = [(-2.5, -3), (4, -4), (30, -1), (37, 6), (31, 16), (22, 14), (4, 5), (-2.5, 3)]                # x' = vers le bas, y' = vers l'arrière
    def lame(pts, ep, mat, b=0.35):
        o = prisme([(p[1], -p[0]) for p in pts], ep, mat=mat, bevel=b)
        o.data.transform(Matrix.Translation(V) @ Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))); return o
    lame(pts, 1.7, GRIS); lame([(6, -2.6), (28, 0), (33, 6), (29, 12.4), (22, 11), (7, 3.6)], 2.5, ORANGE)
    lame([(30.6, 1.6), (35.6, 6.6), (31.4, 13.4), (30.4, 12.4), (33.6, 6.8), (29.6, 2.6)], 3.0, lueur, 0)
    cyl(2.9, 3.4, loc=V, rot=(0, PI / 2, 0), mat=SOMBRE, n=18, bevel=0.4)

GRANDE, PETITE = 1.0, 0.62
def monte_hover(P):
    """Position des pièces : (pièce, pivot dans le personnage, échelle, rotation) ; reprises dans PFEquipmentFx.cpp."""
    Y = 18.5
    r = [("Base", (0, 0, 0), 1, Matrix.Identity(4))]
    for z, a in ((-7.5, 0.0), (7.5, PI / 6)): r.append(("Couronne", (0, Y + 20, 137 + z), 1, Matrix.Rotation(a, 4, "Z")))
    for x in (-1, 1):
        R = Matrix.Rotation(0 if x > 0 else PI, 4, "Z")
        r += [("Nacelle", (x * 57, Y + 7, 151), GRANDE, R), ("Helice", (x * 57, Y + 7, 151), GRANDE, R)]
        r += [("Nacelle", (x * 40.5, Y + 9, 113.6), PETITE, R), ("Helice", (x * 40.5, Y + 9, 113.6), PETITE, R)]
        r.append(("Volet", (x * 10, Y + 11, 105.6), 1, Matrix.Rotation(math.radians(14 * x), 4, "Z") @ Matrix.Rotation(math.radians(18), 4, "X")))
    return r


# ================================================================== BOUCLIER (dessiné 2 fois plus grand)
def Bouclier():
    """Harnais : réacteur de poitrine à couronne tournante, deux bobines d'épaule à couronne, ceinture de condensateurs."""
    K = 2.0
    arc = matiere("arc", (130, 215, 255), lum=4.0, lum_rgb=(80, 190, 255)); cuivre = matiere("cuivre", (196, 104, 56), met=1.0, rug=0.3, usure=0.3)
    ceram = matiere("ceramique", (222, 224, 220), rug=0.25, usure=0.15)
    k = lambda *p: tuple(x * K for x in p)
    # plastron : deux plaques qui suivent la poitrine, cadre sombre dessous, renforts et boulons
    def poitrine(pts, ep, mat, av, b=0.0, x=1):
        """Plaque du côté droit (x > 0) dans le plan de la poitrine, avancée de av vers l'avant ; x < 0 : son reflet."""
        o = prisme([(p[0] * K, p[1] * K) for p in pts], ep * K, mat=mat, bevel=0.0); fin_b(o, b)
        o.data.transform(PLAN @ Matrix.Translation((0, 0, av * K)))
        if x < 0: o.data.transform(Matrix.Scale(-1, 4, (1, 0, 0))); o.data.flip_normals()
        return o
    PLAN = Matrix.Translation(k(0, -20.6, 0)) @ Matrix.Rotation(math.radians(9), 4, "Z") @ Matrix.Translation(k(0, 0, 134.5)) @ Matrix.Rotation(math.radians(5), 4, "X") @ Matrix.Rotation(PI / 2, 4, "X")
    for x in (-1, 1):
        poitrine([(1, -13.5), (12, -11.6), (15.8, -3), (15.2, 8.5), (9, 13), (1, 10.6)], 1.8, SOMBRE, 0, 1.0, x)
        poitrine([(2, -11.8), (11, -10.2), (14.2, -3), (13.8, 0.6), (2, 0.6)], 1.6, ORANGE, 1.1, 0.9, x)
        poitrine([(2, 1.8), (13.8, 1.8), (13.6, 7.4), (8.4, 11.2), (2, 9.2)], 1.6, ORANGE, 1.1, 0.9, x)
        for bx, by in ((4.0, -10.4), (10.6, -8.9), (12.6, 6.4), (8.0, 9.4)):
            o = cyl(0.6 * K, 0.7 * K, mat=ACIER, n=6); o.data.transform(PLAN @ Matrix.Translation((bx * K, by * K, 2.0 * K)))
            if x < 0: o.data.transform(Matrix.Scale(-1, 4, (1, 0, 0))); o.data.flip_normals()
        poitrine([(9.6, -0.2), (13.4, -0.2), (13.4, 2.6), (9.6, 2.6)], 0.8, SOMBRE, 2.0, 0.6, x); poitrine([(10.4, 0.7), (12.6, 0.7), (12.6, 1.7), (10.4, 1.7)], 0.5, arc, 2.5, 0, x)
        M_ = Matrix.Diagonal((x, 1, 1, 1)) @ PLAN @ Matrix.Translation((8.6 * K, -5.2 * K, 2.0 * K)) @ Matrix.Diagonal((x, 1, 1, 1))
        if x > 0: etiquette("FICSIT", 7.4 * K, 2.4 * K, (0, 0, 0), M=M_, fond=(226, 228, 230), encre=(30, 30, 34))
        else: danger(4.4 * K, (0, 0, 0)); OBJS[-1].data.transform(M_ @ Matrix.Rotation(-PI / 2, 4, "X"))
        # sangles : épaule, côté
        tube_courbe([k(x * 11.5, -16.5, 146), k(x * 12.5, -8.5, 154.5), k(x * 12.5, 1, 159), k(x * 11.5, 11, 157), k(x * 9, 18.4, 147)], 1.5 * K, NOIR, res=8, bev=1)
        tube_courbe([k(x * 14, -15.5, 130), k(x * 19.8, -7, 127), k(x * 19.8, 4, 128), k(x * 14, 12, 132), k(x * 8, 18.0, 136)], 1.2 * K, NOIR, res=8, bev=1)
        boite(5 * K, 2 * K, 4 * K, loc=k(x * 11.8, -16.8, 146), rot=(math.radians(28), 0, 0), mat=ACIER, bevel=0.8)
        # bobine d'épaule : socle, isolateur, bobinage, éclateur
        S = (x * 20.5, 2, 153.0)
        boite(11 * K, 13 * K, 3.4 * K, loc=k(S[0], S[1], S[2] + 1.6), rot=(0, math.radians(17 * x), 0), mat=ORANGE, bevel=1.6)
        boite(8 * K, 10 * K, 2.4 * K, loc=k(S[0] + x * .8, S[1], S[2] + 4), rot=(0, math.radians(17 * x), 0), mat=SOMBRE, bevel=1.2)
        A = Matrix.Translation(k(S[0] + x * 1.6, S[1], S[2] + 4.6)) @ Matrix.Rotation(math.radians(22 * x), 4, "Y")
        g = groupe(lambda: [cyl(3.3 * K, 1.6 * K, loc=(0, 0, 0.8 * K), mat=ceram, n=24, bevel=0.6), cyl(2.0 * K, 9 * K, loc=(0, 0, 5 * K), mat=cuivre, n=22)]
                   + [tore_(2.15 * K, 0.42 * K, (0, 0, (2.2 + i * 1.05) * K), mat=cuivre, n=22, m=6) for i in range(6)]
                   + [cyl(2.7 * K, 1.2 * K, loc=(0, 0, 9.4 * K), mat=ceram, n=24, bevel=0.5), cyl(1.2 * K, 2 * K, loc=(0, 0, 10.8 * K), mat=ACIER, n=16), sphere(2.0 * K, loc=(0, 0, 13 * K), mat=arc, n=18)])
        place(g, A)
        cable([k(S[0] - x * 2, S[1] - 5, S[2] + 3), k(x * 15.5, -11, 152), k(x * 9, -18.6, 143)], 0.7 * K, CAOUTCHOUC)
    # réacteur de poitrine (axe vers l'avant, un peu relevé)
    R = Matrix.Translation(k(0, -21.6, 135)) @ Matrix.Rotation(math.radians(5), 4, "X") @ AXE_Y
    g = groupe(lambda: [prisme(hexa(8.6 * K), 3.0 * K, loc=(0, 0, 1.0 * K), mat=GRIS, bevel=1.2), cyl(6.9 * K, 1.6 * K, loc=(0, 0, 3.0 * K), mat=SOMBRE, n=36, bevel=0.6),
                        revol([(0, 3.2 * K), (3.3 * K, 3.2 * K), (3.3 * K, 4.2 * K), (2.2 * K, 5.0 * K), (0, 5.3 * K)], arc, n=28)]
               + [cyl(0.7 * K, 0.8 * K, loc=(7.6 * K * math.cos(PI / 3 * i + PI / 6), 7.6 * K * math.sin(PI / 3 * i + PI / 6), 2.8 * K), mat=ACIER, n=6) for i in range(6)])
    place(g, R)
    boite(20 * K, 3 * K, 14 * K, loc=k(0, 18.0, 141), mat=SOMBRE, bevel=1.0)          # plaque de dos, mince : le sac se met par-dessus
    # couronne : la même pour la poitrine (1) et les bobines (0,62)
    piece("Couronne", (0, 0, 0))
    P0 = groupe(lambda: [revol([(4.0 * K, -0.7 * K), (5.9 * K, -0.9 * K), (6.3 * K, 0), (5.9 * K, 0.9 * K), (4.0 * K, 0.7 * K), (4.0 * K, -0.7 * K)], SOMBRE, n=40)])
    for i in range(8):
        g = groupe(lambda: [boite(1.9 * K, 1.5 * K, 2.2 * K, loc=(5.6 * K, 0, 0), mat=ORANGE if i % 2 else cuivre, bevel=0.5), boite(0.6 * K, 0.9 * K, 1.3 * K, loc=(6.55 * K, 0, 0), mat=arc)]); tourne(g, PI / 4 * i)
    # ceinture : suit le bassin, 2 condensateurs de chaque côté
    piece("Ceinture", k(0, 1.2, 101.3))
    z = 104.0
    n = 28; ell = [(21.6 * math.cos(2 * PI * i / n), 0.2 + 17.6 * math.sin(2 * PI * i / n)) for i in range(n)]
    ext = [(x * 1.06, y * 1.07) for x, y in ell]
    bm = bmesh.new(); H = 2.2
    an = [[bm.verts.new(k(x, y, z + h)) for x, y in c] for c, h in ((ell, -H), (ext, -H * .8), (ext, H * .8), (ell, H))]
    for A_, B_ in zip(an, an[1:] + an[:1]):
        for i in range(n): bm.faces.new((A_[i], A_[(i + 1) % n], B_[(i + 1) % n], B_[i]))
    me = bpy.data.meshes.new("ceint"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("ceint", me); SC.collection.objects.link(o); fin(o, NOIR)
    boite(9 * K, 2.6 * K, 6 * K, loc=k(0, -18.6, z), mat=ORANGE, bevel=1.2); boite(5 * K, 0.6 * K, 1.4 * K, loc=k(0, -20.1, z), mat=arc, bevel=0)
    for x in (-1, 1):
        for y in (-7.5, 0.5):
            g = groupe(lambda: [cyl(2.7 * K, 9 * K, loc=k(23.6, y, z - .5), mat=ceram, n=22, bevel=0.6)] + [cyl(3.0 * K, 1.4 * K, loc=k(23.6, y, z - .5 + s * 4.4), mat=ORANGE, n=22, bevel=0.5) for s in (-1, 1)]
                       + [cyl(1.0 * K, 1.6 * K, loc=k(23.6, y, z + 5.2), mat=cuivre, n=12), boite(0.8 * K, 1.6 * K, 5.0 * K, loc=k(26.15, y, z - .5), mat=arc)])
            if x < 0:
                for q in g: q.data.transform(Matrix.Scale(-1, 4, (1, 0, 0))); q.data.flip_normals()
        boite(2.4 * K, 13 * K, 4 * K, loc=k(x * 22.0, -3.5, z), mat=SOMBRE, bevel=0.8)

def fin_b(o, larg):
    if larg <= 0 or (Q < 1 and larg < 0.9): return o
    b = o.modifiers.new("b", "BEVEL"); b.width = larg; b.segments = 2 if Q >= 1 else 1; b.limit_method = "ANGLE"
    bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="b"); return o

def monte_bouclier(P):
    A = lambda x: Matrix.Rotation(math.radians(22 * x), 4, "Y")
    r = [("Base", (0, 0, 0), 1, Matrix.Identity(4)), ("Ceinture", (0, 1.2, 101.3), 1, Matrix.Identity(4)),
         ("Couronne", tuple(Matrix.Translation((0, -21.6, 135)) @ Matrix.Rotation(math.radians(5), 4, "X") @ AXE_Y @ Vector((0, 0, 4.1))), 1, Matrix.Rotation(math.radians(5), 4, "X") @ AXE_Y)]
    for x in (-1, 1): r.append(("Couronne", tuple(Matrix.Translation((x * 22.1, 2, 157.6)) @ A(x) @ Vector((0, 0, 6.6))), 0.72, A(x)))
    return r


# ================================================================== PISTOLET LASER (dessiné 4 fois plus grand)
def PistoletLaser():
    """Pistolet : barreau laser à nu entre quatre tirants, trois bobines, couronne d'aimants qui tourne, buse à trois griffes qui
    s'ouvrent au tir, pile photonique à l'arrière, écran d'énergie face au tireur."""
    K = 4.0
    rouge = matiere("barreau", (255, 70, 40), lum=4.0, lum_rgb=(255, 60, 30)); pile = matiere("pile", (255, 224, 150), lum=3.0, lum_rgb=(255, 205, 120))
    cuivre = matiere("cuivre", (196, 104, 56), met=1.0, rug=0.3, usure=0.35); ceram = matiere("ceramique", (222, 224, 220), rug=0.28, usure=0.25)
    k = lambda *p: tuple(x * K for x in p)
    ZA = 5.8                                    # hauteur de l'axe du canon
    def axe(y): return Matrix.Translation(k(0, y, ZA)) @ AXE_Y       # Z local vers l'avant (-Y)
    # poignée : mêmes place et inclinaison que celle du pistolet à clous (la main tombe dessus)
    G = Matrix.Translation(k(0, 2.3, -0.6)) @ Matrix.Rotation(math.radians(17), 4, "X")
    for i in range(6):
        o = prisme(ovale(1.62 * K, 1.95 * K), 1.72 * K, mat=CAOUTCHOUC if i % 2 else NOIR, bevel=0.9 if i % 2 else 0.3)
        o.data.transform(G @ Matrix.Translation((0, 0, (-1.4 - i * 1.75) * K)) @ Matrix.Diagonal((1.0 if i % 2 else 0.94, 1.0 if i % 2 else 0.94, 1, 1)))
    o = boite(3.7 * K, 4.3 * K, 1.5 * K, mat=ORANGE, bevel=1.0); o.data.transform(G @ Matrix.Translation((0, 0, -12.2 * K)))
    o = boite(1.0 * K, 0.7 * K, 9.5 * K, mat=ORANGE, bevel=0.5); o.data.transform(G @ Matrix.Translation((0, 2.0 * K, -6.0 * K)))
    # pontet et détente
    tube_courbe([k(0, -4.4, 0.6), k(0, -5.0, -3.6), k(0, -2.6, -5.6), k(0, 1.6, -5.2)], 0.42 * K, SOMBRE, res=8, bev=2)
    o = prisme(arrondi([(-0.6 * K, 0.6 * K), (0.5 * K, 0.6 * K), (0.35 * K, -1.0 * K), (0.2 * K, -2.4 * K), (-0.75 * K, -3.1 * K), (-0.15 * K, -1.4 * K)]), 1.1 * K, mat=ORANGE, bevel=0.4)
    o.data.transform(Matrix.Translation(k(0, -1.4, 0.2)) @ Matrix.Rotation(PI / 2, 4, "Z") @ Matrix.Rotation(PI / 2, 4, "X"))
    # boîtier : octogone allongé, capots
    oct_ = [(-4.4, -2.8), (-2.8, -4.4), (2.8, -4.4), (4.4, -2.8), (4.4, 2.8), (2.8, 4.4), (-2.8, 4.4), (-4.4, 2.8)]
    o = prisme([(a * K, b * K) for a, b in oct_], 10.6 * K, mat=GRIS, bevel=2.6); o.data.transform(axe(-0.2))
    boite(6.4 * K, 8.8 * K, 1.4 * K, loc=k(0, -0.4, ZA + 4.7), mat=ORANGE, bevel=1.0); boite(5.0 * K, 9.4 * K, 1.8 * K, loc=k(0, 0, ZA - 4.7), mat=SOMBRE, bevel=0.8)
    for x in (-1, 1):
        boite(0.9 * K, 8.2 * K, 5.0 * K, loc=k(x * 4.7, -0.6, ZA), mat=BLANC, bevel=1.0)
        for i in range(4): boite(0.6 * K, 0.55 * K, 3.4 * K, loc=k(x * 5.15, 2.9 - i * 1.0, ZA), rot=(math.radians(18), 0, 0), mat=NOIR, bevel=0)       # ouïes
        etiquette("FICSIT", 3.8 * K, 1.25 * K, k(x * 5.2, -2.9, ZA + 1.1), rot=(PI / 2, 0, x * PI / 2), fond=(250, 149, 73), encre=(30, 30, 34))
        danger(1.8 * K, k(x * 5.2, -2.9, ZA - 1.1), rot=(PI / 2, 0, x * PI / 2), signe="eclair")
    for x in (-1, 1):
        for zz in (-1, 1):
            for y in (-5.0, 4.6): o = cyl(0.42 * K, 0.5 * K, mat=ACIER, n=6); o.data.transform(Matrix.Translation(k(x * 3.5, y + (0.35 if y > 0 else -0.6), ZA + zz * 3.5)) @ AXE_Y)
    # pile photonique : barillet à l'arrière
    g = groupe(lambda: [cyl(3.5 * K, 1.4 * K, loc=(0, 0, -5.9 * K), mat=SOMBRE, n=30, bevel=0.6), cyl(2.6 * K, 4.2 * K, loc=(0, 0, -8.3 * K), mat=pile, n=26), ] + [barre((3.0 * K * math.cos(a), 3.0 * K * math.sin(a), -10.6 * K), (3.0 * K * math.cos(a), 3.0 * K * math.sin(a), -5.6 * K), 0.36 * K, ACIER, n=8) for a in [PI / 3 * i for i in range(6)]])
    place(g, axe(0.0) @ Matrix.Translation((0, 0, 0.6 * K)))
    # barreau et cage
    Yb = -5.4
    o = cyl(1.25 * K, 9.6 * K, mat=rouge, n=22); o.data.transform(axe(Yb - 4.8))
    for i in range(3):
        y = Yb - 1.2 - i * 1.55
        o = tore_(2.15 * K, 0.52 * K, (0, 0, 0), mat=cuivre, n=30, m=8); o.data.transform(axe(y)); o = cyl(1.8 * K, 0.5 * K, mat=ceram, n=26); o.data.transform(axe(y))
    for i in range(4):
        a = PI / 4 + PI / 2 * i; dx, dz = 3.55 * math.cos(a), 3.55 * math.sin(a)
        barre(k(dx, Yb + 0.6, ZA + dz), k(dx, Yb - 9.4, ZA + dz), 0.4 * K, ACIER, n=8)
    g = groupe(lambda: [revol([(1.7 * K, -0.7 * K), (4.6 * K, -0.7 * K), (4.6 * K, 0.7 * K), (1.7 * K, 0.7 * K), (1.7 * K, -0.7 * K)], ORANGE, n=34)]); place(g, axe(Yb - 9.6))
    # buse
    g = groupe(lambda: [revol([(1.5 * K, 0.5 * K), (3.6 * K, 0.5 * K), (3.0 * K, 1.9 * K), (2.1 * K, 2.9 * K), (1.5 * K, 2.9 * K), (1.35 * K, 1.0 * K)], SOMBRE, n=30), cyl(1.42 * K, 0.4 * K, loc=(0, 0, 1.5 * K), mat=rouge, n=22)]); place(g, axe(Yb - 9.6))
    # dessus : écran d'énergie face au tireur, rail, câbles
    boite(1.8 * K, 5.4 * K, 0.7 * K, loc=k(0, -2.4, ZA + 5.6), mat=SOMBRE, bevel=0.5)
    E_ = Matrix.Translation(k(0, 2.8, ZA + 6.9)) @ Matrix.Rotation(math.radians(-28), 4, "X")
    o = boite(4.6 * K, 0.9 * K, 3.0 * K, mat=SOMBRE, bevel=0.7); o.data.transform(E_)
    etiquette("", 3.9 * K, 2.3 * K, (0, 0, 0), M=E_ @ Matrix.Translation((0, 0.5 * K, 0)) @ Matrix.Rotation(PI, 4, "Z") @ Matrix.Rotation(PI / 2, 4, "X"), fond=(16, 18, 20), lum=3.0, sale=0, place_uv=2.4,
              dessin=lambda d, W, H: [d.rectangle((W * (.08 + .145 * i), H * .5, W * (.19 + .145 * i), H * .9), fill=(255, 120, 60)) for i in range(5)] + [d.rectangle((W * .80, H * .5, W * .91, H * .9), fill=(70, 40, 34)), d.line((W * .08, H * .28, W * .5, H * .28), fill=(255, 190, 120), width=9), d.line((W * .6, H * .28, W * .9, H * .28), fill=(255, 190, 120), width=9)])
    cable([k(3.2, 4.4, ZA + 3.4), k(5.4, 2.0, ZA + 6.4), k(5.2, -3.0, ZA + 5.6), k(2.6, -6.6, ZA + 2.2)], 0.42 * K, CAOUTCHOUC); cable([k(2.4, 4.6, ZA + 4.0), k(4.0, 1.6, ZA + 7.2), k(3.8, -4.2, ZA + 6.0), k(2.0, -8.0, ZA + 2.2)], 0.36 * K, rouge_mat())
    cyl(1.2 * K, 2.0 * K, loc=k(3.3, 4.2, ZA + 3.6), rot=(0, math.radians(35), 0), mat=cuivre, n=16, bevel=0.4)

    finesse_pistolet(K, k, axe, E_, ZA, Yb, pile, rouge, cuivre); globals()["LISSE"] = True

    # couronne d'aimants : tourne autour du barreau, entre les bobines et la buse
    piece("Couronne", k(0, Yb - 7.0, ZA))
    g = groupe(lambda: [revol([(1.9 * K, -0.8 * K), (2.9 * K, -0.8 * K), (2.9 * K, 0.8 * K), (1.9 * K, 0.8 * K), (1.9 * K, -0.8 * K)], SOMBRE, n=30)]); place(g, axe(Yb - 7.0))
    for i in range(3):
        g = groupe(lambda: [boite(1.5 * K, 0.7 * K, 1.9 * K, loc=(0, 2.75 * K, 0), mat=ORANGE if i % 2 == 0 else ORANGE, bevel=0.5), boite(0.8 * K, 0.25 * K, 1.1 * K, loc=(0, 3.15 * K, 0), mat=rouge)]); place(g, axe(Yb - 7.0) @ Matrix.Rotation(2 * PI / 3 * i, 4, "Z"))
    # griffe : pivot sur le bord de la buse, trois exemplaires
    Pv = k(0, Yb - 10.3, ZA + 3.0)
    piece("Griffe", Pv)
    o = prisme(arrondi([(-0.9, -0.5), (1.0, -0.9), (4.2, -1.3), (6.1, -2.7), (5.6, -0.8), (4.1, 0.5), (1.2, 0.8), (-0.9, 0.5)]), 1.3 * K, mat=ORANGE, bevel=1e-5)
    for v in o.data.vertices: v.co.x *= K; v.co.y *= K
    fin_b(o, 0.8); o.data.transform(Matrix.Translation(Pv) @ Matrix(((0, 0, 1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1))))
    o = prisme([(1.4, -1.25), (4.0, -1.62), (5.2, -2.3), (4.1, -1.2), (1.4, -0.85)], 0.7 * K, mat=rouge, bevel=1e-5)
    for v in o.data.vertices: v.co.x *= K; v.co.y *= K
    o.data.transform(Matrix.Translation(Pv) @ Matrix(((0, 0, 1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1))))
    cyl(0.62 * K, 2.0 * K, loc=Pv, rot=(0, PI / 2, 0), mat=ACIER, n=14)

def rouge_mat(): return bpy.data.materials["cable_r"] if "cable_r" in MATS else matiere("cable_r", (176, 40, 30), rug=0.6, usure=0.1)

def monte_pistolet(P):
    ZA, Yb = 5.8, -5.4
    r = [("Base", (0, 0, 0), 1, Matrix.Identity(4)), ("Couronne", (0, Yb - 7.0, ZA), 1, Matrix.Identity(4))]
    for i in range(3):
        R = Matrix.Rotation(2 * PI / 3 * i, 4, "Y"); r.append(("Griffe", tuple(Vector((0, Yb - 10.3, ZA)) + R @ Vector((0, 0, 3.0))), 1, R))
    return r


# nom : dessin, montage, échelle, détail du modèle, direction de l'icône, pose de l'icône
EQUIPEMENTS = {"HoverMk2": (HoverMk2, monte_hover, 1.0, 0.72, (1.0, 1.35, 0.45)),
               "Bouclier": (Bouclier, monte_bouclier, 0.5, 0.72, (0.55, -1.3, 0.35)),
               "PistoletLaser": (PistoletLaser, monte_pistolet, 0.25, 1.0, (1.5, -0.55, 0.5))}

def assemble(nom, P, montage, mat):
    objs = []
    for pn, pos, ech, R in montage(P):
        o = bpy.data.objects.new("m_" + pn, P[pn].data); SC.collection.objects.link(o); o.matrix_world = Matrix.Translation(pos) @ R @ Matrix.Scale(ech, 4); normales(o); objs.append(o)
    bpy.context.view_layer.update(); return objs

def rend(objs, direction, fichier, taille, echant, haut=(0, 0, 1)):
    cam = eclairage(); d = Vector(direction).normalized(); q_ = (-d).to_track_quat("-Z", "Y")
    dr, ht = q_ @ Vector((1, 0, 0)), q_ @ Vector((0, 1, 0)); pts = [x.matrix_world @ v.co for x in objs for v in x.data.vertices]
    us = [p.dot(dr) for p in pts]; vs = [p.dot(ht) for p in pts]; prof = max(p.dot(d) for p in pts); e = max(max(us) - min(us), max(vs) - min(vs))
    cam.location = dr * ((min(us) + max(us)) / 2) + ht * ((min(vs) + max(vs)) / 2) + d * (prof + 200); cam.rotation_euler = q_.to_euler(); cam.data.ortho_scale = e * 1.03; cam.data.clip_end = 5000
    # le soleil et le panneau suivent la vue : l'objet est toujours éclairé de trois quarts comme les icônes du jeu
    for l in [x for x in SC.objects if x.type == "LIGHT"]:
        if l.data.type == "SUN": l.rotation_euler = (d * 1.0 + dr * -0.75 + ht * 1.1).to_track_quat("Z", "Y").to_euler()
        else: l.location = cam.location * 0 + Vector(cam.location) + dr * 160 - d * 40; l.rotation_euler = (d * 1.0 + dr * 1.0).to_track_quat("Z", "Y").to_euler()
    SC.cycles.samples = echant; SC.cycles.use_denoising = True; SC.render.resolution_x = SC.render.resolution_y = taille; SC.render.filepath = fichier; bpy.ops.render.render(write_still=True)

def ecrit_fbx(o, chemin, mat):
    c = o.copy(); c.data = o.data.copy(); SC.collection.objects.link(c); me = c.data
    for p in me.polygons: p.material_index = 0
    for c_ in [u for u in me.uv_layers if u.name != "UVMap"]: me.uv_layers.remove(c_)
    me.materials.clear(); me.materials.append(bpy.data.materials.get(mat) or bpy.data.materials.new(mat))
    bpy.ops.object.select_all(action="DESELECT"); c.select_set(True); bpy.context.view_layer.objects.active = c; c.name = os.path.basename(chemin)[:-4]; c.modifiers.clear(); normales(c)
    bpy.ops.export_scene.fbx(filepath=chemin, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
    bpy.data.objects.remove(c, do_unlink=True)

def redresse(me):
    """Pièces fermées retournées (symétries) : faces remises vers l'extérieur. Le jeu ne dessine que l'avant des faces."""
    bm = bmesh.new(); bm.from_mesh(me); vus = set(); n = 0
    for f0 in bm.faces:
        if f0 in vus: continue
        ile = [f0]; vus.add(f0)
        for f in ile:
            for e in f.edges:
                for g in e.link_faces:
                    if g not in vus: vus.add(g); ile.append(g)
        if any(len(e.link_faces) != 2 for f in ile for e in f.edges): continue
        c0 = ile[0].verts[0].co.copy(); vol = 0
        for f in ile:
            v = [x.co - c0 for x in f.verts]
            for i in range(1, len(v) - 1): vol += v[0].dot(v[i].cross(v[i + 1]))
        if vol < 0: bmesh.ops.reverse_faces(bm, faces=ile); n += 1
    bm.to_mesh(me); bm.free(); return n

def envers(objs, n=60000):
    """Rayons venus de partout : part des impacts sur l'arrière d'une face (un trou, dans le jeu)."""
    from mathutils.bvhtree import BVHTree
    rnd = random.Random(4); vs, fs, noms_, base = [], [], [], 0
    for o in objs:
        vs += [o.matrix_world @ v.co for v in o.data.vertices]
        for p in o.data.polygons: fs.append([i + base for i in p.vertices]); noms_.append((o.name, o.data.materials[p.material_index].name if o.data.materials else ""))
        base += len(o.data.vertices)
    t = BVHTree.FromPolygons(vs, fs); lo = Vector([min(v[i] for v in vs) for i in range(3)]); hi = Vector([max(v[i] for v in vs) for i in range(3)]); R = (hi - lo).length
    mal = {}; tot = 0
    for _ in range(n):
        d = Vector((rnd.gauss(0, 1), rnd.gauss(0, 1), rnd.gauss(0, 1))).normalized(); c = Vector([rnd.uniform(lo[i], hi[i]) for i in range(3)])
        h = t.ray_cast(c - d * R, d)
        if h[0] is None: continue
        tot += 1; f = fs[h[2]]; nrm = (vs[f[1]] - vs[f[0]]).cross(vs[f[2]] - vs[f[0]])
        if nrm.dot(d) > 1e-6: mal[noms_[h[2]]] = mal.get(noms_[h[2]], 0) + 1
    return tot, sum(mal.values()), sorted(mal.items(), key=lambda x: -x[1])[:6]

import time
for nom, (dessin, montage, ech, detail, vue) in EQUIPEMENTS.items():
    if SEULS and nom not in SEULS: continue
    t0 = time.time(); LISSE = nom == "PistoletLaser"
    prepare(1.0 if APERCU else detail, "modele"); PIVOTS.clear(); PIVOTS["Base"] = Vector((0, 0, 0)); COURANTE[0] = "Base"
    dessin(); _marque()
    noms = list(dict.fromkeys(o["piece"] for o in OBJS))
    for o in OBJS:
        a = o.data.attributes.new("piece", "INT", "FACE"); v = noms.index(o["piece"])
        for d_ in a.data: d_.value = v
    # joint_objets recale l'origine : ici on garde le repère du personnage
    bpy.ops.object.select_all(action="DESELECT")
    for o in OBJS: o.select_set(True)
    bpy.context.view_layer.objects.active = OBJS[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = nom
    for p in o.data.polygons: p.use_smooth = True
    retournees = redresse(o.data); aretes_vives(o, 38)
    imgs = None
    if not APERCU:
        deplie(o)
        if LISSE:                                      # tenu devant les yeux : planche serrée et deux fois plus fine, avec relief
            for m_ in list(MATS): surface_fine(m_)
            bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
            bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT")
            bpy.ops.uv.pack_islands(shape_method="CONCAVE", rotate=True, margin_method="FRACTION", margin=0.0014); bpy.ops.object.mode_set(mode="OBJECT")
            print("planche rangée %.0f s" % (time.time() - t0), flush=True)
        TEX = 4096 if LISSE else 2048; ICI = EQ; imgs = cuisson(o, nom); ICI = OBJETS
        if LISSE:
            lueur_nette(nom)
            for s_ in ("MRE", "N"): f_ = os.path.join(EQ, "T_%s_%s.png" % (nom, s_)); Image.open(f_).convert("RGB").resize((2048, 2048), Image.LANCZOS).save(f_)
        mc = mat_cuit(nom, imgs)
    P = {}
    for k, pn in enumerate(noms):
        me = o.data.copy(); bm = bmesh.new(); bm.from_mesh(me); la = bm.faces.layers.int["piece"]
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[la] != k], context="FACES"); bm.to_mesh(me); bm.free()
        me.transform(Matrix.Scale(ech, 4) @ Matrix.Translation(-PIVOTS[pn]))
        x = bpy.data.objects.new("P_" + pn, me); SC.collection.objects.link(x); P[pn] = x; x.hide_render = True
        if not APERCU:
            for i in range(len(me.materials)): me.materials[i] = mc
    o.hide_render = True
    objs = assemble(nom, P, montage, None)
    tris = {pn: sum(len(p.vertices) - 2 for p in x.data.polygons) for pn, x in P.items()}
    total = sum(sum(len(p.vertices) - 2 for p in x.data.polygons) for x in objs)
    print("ENVERS", nom, "%d pièce(s) redressée(s)," % retournees, "impacts %d, sur l'envers %d" % envers(objs)[:2], envers(objs)[2], flush=True)
    if APERCU:
        for i, v in enumerate((vue, (-vue[0], vue[1], vue[2]), (vue[0] * .6, -vue[1], vue[2]), (0, 0.01, 1) if nom == "PistoletLaser" else (1, 0, 0))):
            rend(objs, v, os.path.join(TMP, "ap_%s_%d.png" % (nom, i)), 480, 10)
            for l in [x for x in SC.objects if x.type in ("LIGHT", "CAMERA")]: bpy.data.objects.remove(l, do_unlink=True)
        im = Image.new("RGB", (960, 960), (70, 74, 80))
        for i in range(4): a = Image.open(os.path.join(TMP, "ap_%s_%d.png" % (nom, i))); im.paste(a, ((i % 2) * 480, (i // 2) * 480), a)
        im.save(os.path.join(TMP, "ap_%s.png" % nom)); bpy.ops.wm.save_as_mainfile(filepath=os.path.join(TMP, "ap_%s.blend" % nom))
    else:
        rend(objs, vue, os.path.join(TMP, "ico_%s.png" % nom), 512, 32)
        Image.open(os.path.join(TMP, "ico_%s.png" % nom)).resize((256, 256), Image.LANCZOS).save(os.path.join(OUT_ICO, "T_%s.png" % nom))
        for pn, x in P.items(): ecrit_fbx(x, os.path.join(EQ, "SM_%s_%s.fbx" % (nom, pn)), "PF_%s_0" % nom)
        # ensemble monté, posé au sol, centré : objet lâché ou sur un tapis
        bpy.ops.object.select_all(action="DESELECT"); cs = []
        for x in objs: c = x.copy(); c.data = x.data.copy(); SC.collection.objects.link(c); c.select_set(True); cs.append(c)
        bpy.context.view_layer.objects.active = cs[0]; bpy.ops.object.join(); c = bpy.context.object; c.data.transform(c.matrix_world); c.matrix_world = Matrix.Identity(4)
        if nom == "PistoletLaser": c.data.transform(Matrix.Rotation(PI / 2, 4, "Y"))        # couché sur le côté
        c.data.transform(Matrix.Scale({"HoverMk2": 0.45, "Bouclier": 0.6}.get(nom, 1.4), 4))                # à la taille des objets sur les tapis
        vs = [v.co for v in c.data.vertices]; c.data.transform(Matrix.Translation(-Vector(((min(v.x for v in vs) + max(v.x for v in vs)) / 2, (min(v.y for v in vs) + max(v.y for v in vs)) / 2, min(v.z for v in vs)))))
        if LISSE:                                      # au sol ou sur un tapis, il y en a parfois beaucoup : version allégée
            n_ = sum(len(p.vertices) - 2 for p in c.data.polygons); c.modifiers.clear(); m_ = c.modifiers.new("d", "DECIMATE"); m_.ratio = min(1.0, 9000 / n_)
            bpy.context.view_layer.objects.active = c; bpy.ops.object.modifier_apply(modifier="d")
        ecrit_fbx(c, os.path.join(EQ, "SM_%s.fbx" % nom), "PF_%s_0" % nom); bpy.data.objects.remove(c, do_unlink=True)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(TMP, nom + ".blend"))
    print("EQUIPEMENT", nom, tris, "monté", total, "%.0f s" % (time.time() - t0), flush=True)


# ================================================================== effets : maillages nus, matériaux lumineux créés par pf_equipements.py
def effets():
    """SM_PF_Dome : sphère à cellules (UV.x = 0 au centre d'une cellule, 1 sur son bord ; UV.y = numéro au hasard), rayon 100.
    SM_PF_Rayon : cylindre le long de X (Unreal), longueur 100, rayon 1 (UV.x autour, UV.y le long). SM_PF_Jet : flamme vers le bas, longueur 100, rayon 10."""
    prepare(1.0, "modele"); rnd = random.Random(7)
    def sort_(nom, bm):
        me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(nom, me); SC.collection.objects.link(o)
        for p in me.polygons: p.use_smooth = True
        me.materials.append(bpy.data.materials.new("PF_Effet")); print("EFFET", nom, sum(len(p.vertices) - 2 for p in me.polygons)); ecrit_fbx(o, os.path.join(EQ, nom + ".fbx"), "PF_Effet")
    b = bmesh.new(); bmesh.ops.create_icosphere(b, subdivisions=4, radius=100); b.verts.ensure_lookup_table()
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
    for v in b.verts:
        if len(v.link_faces) < 5: continue
        cs = []; f = v.link_faces[0]; l = next(q for q in f.loops if q.vert == v); l0 = l
        while True:
            cs.append(l.face.calc_center_median().normalized() * 100); l = l.link_loop_prev.link_loop_radial_next
            if l == l0: break
        h = rnd.random(); c = bm.verts.new(v.co.normalized() * 100); r = [bm.verts.new(p) for p in cs]
        for i in range(len(r)):
            f = bm.faces.new((c, r[i], r[(i + 1) % len(r)]))
            if f.calc_area() and (r[i].co - c.co).cross(r[(i + 1) % len(r)].co - c.co).dot(c.co) < 0: f.normal_flip()
            for q in f.loops: q[uv].uv = (0.0 if q.vert == c else 1.0, h)
    sort_("SM_PF_Dome", bm); b.free()
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap"); n = 12; seg = 6
    g = [[bm.verts.new((100 * j / seg, math.cos(2 * PI * i / n), math.sin(2 * PI * i / n))) for i in range(n)] for j in range(seg + 1)]
    for j in range(seg):
        for i in range(n):
            f = bm.faces.new((g[j][i], g[j + 1][i], g[j + 1][(i + 1) % n], g[j][(i + 1) % n]))
            place_ = {g[j][i]: (i / n, j / seg), g[j + 1][i]: (i / n, (j + 1) / seg), g[j + 1][(i + 1) % n]: ((i + 1) / n, (j + 1) / seg), g[j][(i + 1) % n]: ((i + 1) / n, j / seg)}
            for q in f.loops: q[uv].uv = place_[q.vert]      # 24/12 : les coordonnées étaient mélangées d'un sommet à l'autre
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); sort_("SM_PF_Rayon", bm)
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap"); n = 20; prof = [(9.6, 0), (10, -8), (8.6, -25), (6.0, -50), (3.0, -78), (0.6, -100)]
    g = [[bm.verts.new((r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), z)) for i in range(n)] for r, z in prof]
    for j in range(len(prof) - 1):
        for i in range(n):
            vs = (g[j][i], g[j + 1][i], g[j + 1][(i + 1) % n], g[j][(i + 1) % n]); f = bm.faces.new(vs)
            for q, u in zip(f.loops, ((i / n, -prof[j][1] / 100), (i / n, -prof[j + 1][1] / 100), ((i + 1) / n, -prof[j + 1][1] / 100), ((i + 1) / n, -prof[j][1] / 100))): q[uv].uv = u
    sort_("SM_PF_Jet", bm)
if not APERCU and (not SEULS or "Effets" in SEULS): effets()
