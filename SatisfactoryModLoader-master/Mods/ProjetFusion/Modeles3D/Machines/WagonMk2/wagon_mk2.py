"""Wagon de fret Mk2 du Projet Fusion (2026-12-24, tktoma : « wagons Mk2 dans le style de la locomotive »). Même coque, même ligne de lumière,
mêmes bogies, roues et attelages que la locomotive Mk2 (locomotive_mk2.py, repris par exec), sur les os du wagon du jeu.

  Caisse      châssis bas : longerons, baie des volants de stabilisation, berceau du conteneur, et les 2 têtes carénées (avant, arrière)
  Conteneur   objets : coque de la locomotive, arceaux, trappes de toit            Citerne   fluide : cuve cerclée sous arceaux, tubes de niveau
  Verrou      6 griffes qui tiennent le conteneur (ouvertes à quai)                 Volet     4 aérofreins sur les têtes
  Volant      2 volants de stabilisation, sur les flancs                            Barre     lumières de remplissage (épine du conteneur)
  Niveau      niveau du fluide dans les tubes de la citerne : un tube par cuve (s'allonge avec le remplissage)
  Prises      8 crochets de levage où se logent les pinces de la grue du quai (25/12) ; maillage à part, car le conteneur se resserre sur la grue
  PrisesCuve  les mêmes pour la citerne, 54 cm plus bas : le quai à fluide a ses propres animations (LiquidLoad_01, LiquidUnload_01 et 02)
Sorties : SM_WagonMk2_<Piece>.fbx, SM_WagonMk2.fbx (tout assemblé), pieces.json → genere_wagon.py → PFWagonMk2Table.inl.
PF_CITERNE=1 : rendus avec la citerne."""
import os, sys
ICI0 = os.path.dirname(os.path.abspath(__file__))
LOCO = os.path.join(ICI0, "..", "LocomotiveMk2", "locomotive_mk2.py")
_s = open(LOCO, encoding="utf-8").read()
MARQUE = "# ================================================================= "
_outils = _s[:_s.index(MARQUE + "CAISSE")].replace('NOM = "LocomotiveMk2"', 'NOM = "WagonMk2"')
_bogies = _s[_s.index("# --- bogie magnétique"):_s.index(MARQUE + "assemblage")]
_fin = _s[_s.index(MARQUE + "assemblage"):]
__file__ = LOCO
exec(compile(_outils, "loco_outils", "exec"))
import bmesh

# ---------------------------------------------------------------- profils : têtes (celui de la queue de la locomotive, aux deux bouts) et conteneur
def profil_de(xs, **k): return {n: (PchipInterpolator(xs, v[0]), PchipInterpolator(xs, v[1])) for n, v in k.items()}
_x = [-797, -735, -660, 660, 735, 797]
def _d(q, m, p): return [q, m, p, p, m, q]
TETES = profil_de(_x, A=(_d(110, 145, 150), _d(262, 240, 236)), B=(_d(196, 240, 250), _d(262, 240, 236)), C=(_d(246, 292, 300), _d(300, 284, 280)), D=(_d(238, 285, 294), _d(462, 470, 472)),
                  E=(_d(184, 216, 222), _d(548, 572, 578)), F=(_d(92, 110, 114), _d(594, 622, 630)), G=([0] * 6, _d(600, 629, 637)))
_c = lambda v: [v] * 6
BOITE = profil_de(_x, A=(_c(150), _c(272)), B=(_c(262), _c(272)), C=(_c(300), _c(306)), D=(_c(294), _c(472)), E=(_c(222), _c(578)), F=(_c(114), _c(630)), G=(_c(0), _c(637)))
SP = TETES
GRILLE = sorted(set([-797 + 45 * i for i in range(36)] + [-797, -768, -606, 606, 768, 797]))
XC, XT0, XT1 = 596, 608, 768                                  # demi-longueur du conteneur ; têtes de XT0 à XT1
CIT = bool(os.environ.get("PF_CITERNE"))
def surf_sur(pr, *a, **k):
    global SP
    s = SP; SP = pr
    try: return surf(*a, **k)
    finally: SP = s

# ================================================================= CAISSE : châssis
box((1240, 250, 26), (0, 0, 238), "acier", 3)                                                                     # tablier
for s in (-1, 1):
    box((1236, 44, 32), (0, s * 262, 240), "gris", 4)                                                             # longerons
    box((1210, 5, 9), (0, s * 285.5, 233), "lumiere_vive", 0.5); box((1222, 5, 15), (0, s * 283.5, 233), "acier", 0.5)
    for x in (-560, -300, -160, 160, 300, 560): box((46, 40, 12), (x, s * 214, 257), "caoutchouc", 2)             # patins du berceau
    for x in (-508, -230, 230, 508): decal((150, 16), (x, s * 284.8, 250), HAZARD, "+Y" if s > 0 else "-Y")
    tube((-600, s * 168, 224), (600, s * 168, 224), 7, "chrome", verts=10); tube((-600, s * 150, 222), (600, s * 150, 222), 4, "caoutchouc", verts=8)
box((1180, 60, 14), (0, 0, 256), "gris", 3)                                                                       # épine du berceau, avec sa ligne de charge
for k in range(9): box((70, 26, 3), (-520 + 130 * k, 0, 264), "lumiere_vive", 0.5)
for x in (-389, 389): cyl(74, 12, (x, 0, 224), "acier", 1, verts=32)                                              # pivots des bogies

# --- baie des volants de stabilisation, entre les bogies : un volant par flanc, axe en travers
prisme([(x, y, 228) for x in (-122, 122) for y in (-216, 216)], [(x, y, 126) for x in (-100, 100) for y in (-196, 196)], "gris")
YV = 236                                                      # plan des volants
for s in (-1, 1):
    g = []
    lathe([(196, 78), (214, 82), (252, 82), (262, 74), (262, 66)], 40, "primaire", g, lisse=False, axe="Y"); lathe([(200, 66), (262, 66)], 40, "acier", g, interieur=True, axe="Y")
    lathe([(262.6, 72), (262.6, 68)], 40, "lumiere_vive", g, axe="Y"); cyl(67, 4, (0, 202, 0), "caoutchouc", 0.5, rot=RY, verts=36, group=g)
    bpy.context.view_layer.update()
    for o in g:
        o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4)
        if s < 0: o.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
        o.data.transform(Matrix.Translation((0, 0, 176))); P.append(o)
    for x in (-98, 98): box((18, 60, 74), (x, s * 214, 182), "secondaire", 4); cyl(8, 6, (x, s * 246, 182), "chrome", 0.5, rot=RY, verts=14)
    decal_tri(24, (106, s * 245.2, 206), "attention", "+Y" if s > 0 else "-Y")

# ================================================================= CAISSE : têtes (avant et arrière), dans la ligne de la locomotive
for e in (-1, 1):
    a, b = sorted((e * XT0, e * XT1)); k_ = dict()
    tour(a, b, "caoutchouc", ("dessous", "ch_b")); tour(a, b, "gris", ("bas", "ch_c")); tour(a, b, "secondaire", ("flanc",)); tour(a, b, "acier", ("ch_d",))
    tour(a, b, "primaire", ("epaule", "ch_e", "toit", "ch_f")); surf("crete", a, b, "secondaire", nt=2)
    nx = decoupe(a, b, True); pv = [profil(x)[0] for x in nx]
    me = bpy.data.meshes.new("ventre"); me.from_pydata([(x, s * q[0], q[1]) for x, q in zip(nx, pv) for s in (-1, 1)], [], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(len(nx) - 1)]); me.update(); me.uv_layers.new(name="UVMap")
    if me.polygons[0].normal.z > 0: me.flip_normals()
    o = bpy.data.objects.new("ventre", me); C.sc.collection.objects.link(o); C.finish(o, "caoutchouc", 0, P)
    section(e * XT0, "secondaire", sens=-e); section(e * XT1, "secondaire", sens=e)
    # ligne de lumière et panneaux de la locomotive
    surf("ch_d", a, b, "lumiere_vive", .24, .76, off=1.0); surf("flanc", a + 12, b - 12, "primaire", .12, .88, ep=3.5); surf("ch_c", a, b, "acier", .1, .9, off=1.2)
    surf("bas", a + 8, b - 8, "secondaire", .14, .86, ep=3)
    for k in range(4): surf("flanc", a + 34 + 24 * k, a + 46 + 24 * k, "acier", .26, .74, off=3.2, ep=1.4, biais=(12, 12))
    # logement des aérofreins : fond noir et radiateur lumineux (le volet le ferme)
    surf("epaule", a + 14, b - 14, "caoutchouc", .06, .94, off=1.0); surf("epaule", a + 26, b - 26, "lumiere_vive", .20, .28, off=1.6); surf("epaule", a + 26, b - 26, "lumiere_vive", .72, .80, off=1.6)
    for t in (.36, .46, .56): surf("epaule", a + 22, b - 22, "gris", t, t + .05, off=1.4, ep=2)
    # face vers le conteneur : cadre, broches de guidage, contacts lumineux
    xi = e * (XT0 - 1)
    for s in (-1, 1):
        box((8, 26, 150), (xi, s * 230, 390), "acier", 2); box((5, 10, 126), (xi - e * 4, s * 230, 390), "lumiere_vive", 0.5)
        cyl(16, 22, (xi - e * 4, s * 150, 330), "chrome", 2, rot=RX, verts=20); cyl(16, 22, (xi - e * 4, s * 150, 510), "chrome", 2, rot=RX, verts=20)
    # face extérieure : soufflet d'intercirculation, anneau d'amortissement magnétique, feux
    xe = e * XT1
    box((8, 210, 210), (xe + e * 1, 0, 400), "acier", 6)
    for k in range(3): box((7, 176 - 8 * k, 196 - 8 * k), (xe + e * (7 + 7 * k), 0, 400), "caoutchouc", 2.5)
    tore(84, 9, (xe + e * 6, 0, 400), "chrome", rot=RX, segs=(32, 8)); tore(66, 5, (xe + e * 25, 0, 400), "lumiere_vive", rot=RX, segs=(32, 6)); cyl(58, 8, (xe + e * 24, 0, 400), "caoutchouc", 0.5, rot=RX, verts=28)
    for q in range(4):
        w = math.pi / 4 + q * math.pi / 2; box((14, 40, 40), (xe + e * 4, 124 * math.cos(w), 400 + 124 * math.sin(w)), "primaire", 4, rot=(w, 0, 0))
    for s in (-1, 1): box((6, 26, 96), (xe + e * 3, s * 190, 400), "lumiere_vive", 0.5); box((5, 38, 108), (xe + e * 1, s * 190, 400), "acier", 0.5)
    box((8, 150, 16), (xe, 0, 540), "acier", 2); box((4, 130, 7), (xe + e * 4.5, 0, 540), "lumiere_vive", 0.5)
    box((150, 118, 34), (e * 640, 0, 222), "acier", 4)                                                            # tampon de l'attelage
    for s in (-1, 1): prisme([(e * 640, s * y, z) for y, z in ((250, 236), (196, 236), (232, 158), (196, 158))], [(e * 764, s * y, z) for y, z in ((222, 252), (186, 252), (204, 172), (178, 172))], "secondaire", 3)

# ================================================================= PIÈCES À PART
PIECES_ = {}; POSES = []
def piece(nom, parts): PIECES_[nom] = parts
def pose_(nom, os_, role, pos, x=(1, 0, 0), z=(0, 0, 1), k=0.0): POSES.append(dict(piece=nom, os=os_, role=role, pos=Vector(pos), x=Vector(x).normalized(), z=Vector(z).normalized(), k=k))

def arceau(g, x, larg, cell, off, ep=6):
    """Cerclage complet du profil : panneaux en relief qui se suivent sur toutes les bandes visibles."""
    for b in ("ch_c", "flanc", "ch_d", "epaule", "ch_e", "toit", "ch_f", "crete"): surf_sur(BOITE, b, x - larg / 2, x + larg / 2, cell, off=off, ep=ep, group=g, nt=1)
def epine(g):
    """Lit des lumières de remplissage, sur l'arête du toit (les barres sont des pièces à part)."""
    box((1040, 60, 6), (0, 0, 638), "acier", 0.5, group=g)
    for s in (-1, 1): box((1050, 9, 13), (0, s * 34, 640), "gris", 2.5, group=g)

# Pinces de la grue du jeu (SK_DockingPlatform_01, anim Load_01, conteneur tenu), dans le repère du conteneur : x -411 à -362, -205 à -156, 186 à 235,
# 391 à 440 ; bec y 194 à 206, z 602 à 629 ; semelle y 206 à 250, z 602 à 616. Un wagon peut arriver dans les deux sens : tout est symétrique.
DZC = -54                                                     # quai à fluide : bec z 548 à 575 (mesuré sur LiquidLoad_01), au lieu de 602 à 629
XP = (-401, -195.5, 195.5, 401); LP = 42                      # centres et demi-largeur des logements
ZP, SP_ = 547, 771                                            # fond du logement : z >= ZP et |y| + z >= SP_
def logements(g):
    """Creuse l'épaule du conteneur devant chaque pince (sinon elle passe à travers en se fermant) et pose les parois."""
    bpy.context.view_layer.update()
    for o in g:
        w = o.matrix_world.copy(); wi = w.inverted(); q = [w @ Vector(c) for c in o.bound_box]
        if max(v.z for v in q) < ZP or max(abs(v.y) + v.z for v in q) < SP_: continue
        bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(w)
        for x in XP:
            for s in (-1, 1):
                plans = [((x - LP, 0, 0), (1, 0, 0)), ((x + LP, 0, 0), (-1, 0, 0)), ((0, 0, ZP), (0, 0, 1)), ((0, 0, SP_), (0, s, 1))]
                dedans = lambda c: all((c - Vector(p)).dot(Vector(n)) > 0 for p, n in plans) and c.y * s > 0
                proche = lambda f: all(max((v.co - Vector(p)).dot(Vector(n)) for v in f.verts) > 1e-3 for p, n in plans) and max(v.co.y * s for v in f.verts) > 0
                for p, n in plans:
                    F_ = [f for f in bm.faces if proche(f)]
                    if F_: bmesh.ops.bisect_plane(bm, geom=F_ + list({e for f in F_ for e in f.edges}) + list({v for f in F_ for v in f.verts}), plane_co=p, plane_no=n, dist=1e-4)
                bmesh.ops.delete(bm, geom=[f for f in bm.faces if dedans(f.calc_center_median())], context="FACES")
        bm.transform(wi); bm.to_mesh(o.data); bm.free(); o.data.update()
    for x in XP:
        for s in (-1, 1):
            a, b = x - LP, x + LP
            quads = [[(a, 249, ZP), (b, 249, ZP), (b, 224, ZP), (a, 224, ZP)], [(a, 224, ZP), (b, 224, ZP), (b, 163, 608), (a, 163, 608)],
                     [(a, 249, ZP), (a, 224, ZP), (a, 163, 608), (a, 167, 612), (a, 226, 585)], [(b, 249, ZP), (b, 226, 585), (b, 167, 612), (b, 163, 608), (b, 224, ZP)]]
            for k, c in enumerate(quads):
                me = bpy.data.meshes.new("logement"); me.from_pydata([(p[0], s * p[1], p[2]) for p in c], [], [tuple(range(len(c)))]); me.update(); me.uv_layers.new(name="UVMap")
                n = me.polygons[0].normal; m = Vector((x, s * 260, 640)) - Vector(me.polygons[0].center)
                if n.dot(m) < 0: me.flip_normals()
                o = bpy.data.objects.new("logement", me); C.sc.collection.objects.link(o); C.finish(o, "acier" if k > 1 else "caoutchouc", 0, g)
            box((2 * LP - 16, 3, 5), (x, s * 247, ZP - 4), "lumiere_vive", 0.5, group=g)

# ----------------------------------------------------------------- conteneur (objets) : coque fermée, posée sur le berceau
g = []
T = lambda *a, **k: surf_sur(BOITE, *a, group=g, **k)
for b in ("dessous", "ch_b"): T(b, -XC, XC, "caoutchouc")
for b in ("bas", "ch_c", "ch_d"): T(b, -XC, XC, "acier")
T("flanc", -XC, XC, "secondaire"); T("epaule", -XC, XC, "primaire"); T("ch_e", -XC, XC, "primaire"); T("toit", -XC, XC, "primaire"); T("ch_f", -XC, XC, "primaire"); T("crete", -XC, XC, "secondaire", nt=2)
SP = BOITE; section(-XC, "secondaire", sens=-1, group=g); section(XC, "secondaire", sens=1, group=g)
me = bpy.data.meshes.new("fond"); me.from_pydata([(x, y, 272) for x in (-XC, XC) for y in (-150, 150)], [], [(0, 1, 3, 2)]); me.update(); me.uv_layers.new(name="UVMap")
if me.polygons[0].normal.z > 0: me.flip_normals()
o = bpy.data.objects.new("fond", me); C.sc.collection.objects.link(o); C.finish(o, "caoutchouc", 0, g); SP = TETES
T("ch_d", -XC, XC, "lumiere_vive", .24, .76, off=1.0)
AR = (-585, -351, -117, 117, 351, 585)
for i, x in enumerate(AR):
    arceau(g, x, 22 if abs(x) > 500 else 26, "acier", 0.4)
for i in range(5):                                            # grands panneaux de flanc : alternés, avec un éclair de lumière au centre
    a, b = AR[i] + 20, AR[i + 1] - 20
    if i == 2:
        T("flanc", a, -12, "primaire", .10, .90, ep=4, biais=(0, 34)); T("flanc", 22, b, "primaire", .10, .90, ep=4, biais=(34, 0)); T("flanc", -8, 14, "lumiere_vive", .12, .88, off=1.0, biais=(34, 34))
    else:
        T("flanc", a, b, "gris" if i in (0, 4) else "primaire", .10, .90, ep=4)
        for k in range(5): T("flanc", (a + b) / 2 - 62 + 26 * k, (a + b) / 2 - 48 + 26 * k, "acier", .60, .82, off=3.6, ep=1.4, biais=(10, 10))
    T("epaule", a, b, "primaire", .10, .90, ep=3)
    T("epaule", (a + b) / 2 - 46, (a + b) / 2 + 46, "acier", .30, .70, off=2.8, ep=1.6); T("epaule", (a + b) / 2 - 38, (a + b) / 2 + 38, "lumiere_vive", .44, .56, off=4.6)
    # trappes de chargement du toit : cadre, panneau, 2 charnières
    T("toit", a + 6, b - 6, "acier", .06, .94, off=.4, ep=2); T("toit", a + 16, b - 16, "secondaire", .14, .86, off=2.2, ep=2.4)
    T("toit", a + 40, b - 40, "acier", .46, .54, off=4.4, ep=1.6)
for s in (-1, 1):
    F = "+Y" if s > 0 else "-Y"; yf = point(0, 4, .5, 0)
    SP = BOITE
    decal((104, 27), (-234, s * (point(0, 4, .30)[0] + 5.2), 356), LOGO, F); decal((170, 20), (234, s * (point(0, 4, .22)[0] + 5.2), 344), HAZARD, F)
    for x in (-468, 468): decal_tri(30, (x, s * (point(0, 4, .3)[0] + 5.4), 356), "attention", F)
    g += C.body_parts[-4:]; del C.body_parts[-4:]
    SP = TETES
    for x in (-430, 0, 430): box((74, 14, 26), (x, s * 292, 290), "caoutchouc", 3, group=g); box((86, 10, 38), (x, s * 290, 290), "acier", 3, group=g)     # prises des griffes
    for x in (-XC + 40, XC - 40): tube((x, s * 303, 322), (x, s * 301, 452), 3, "chrome", verts=8, group=g); [box((7, 16, 7), (x, s * 296, z), "acier", 0.5, group=g) for z in (326, 448)]
epine(g)
for e in (-1, 1):                                             # bouts : portes à glissières, contacts face aux têtes
    for s in (-1, 1): box((7, 178, 250), (e * (XC + 1), s * 96, 420), "gris", 4, group=g); box((5, 8, 214), (e * (XC + 3), s * 12, 420), "acier", 1, group=g); cyl(19, 6, (e * (XC + 3), s * 150, 330), "acier", 1, rot=RX, verts=20, group=g); cyl(19, 6, (e * (XC + 3), s * 150, 510), "acier", 1, rot=RX, verts=20, group=g)
logements(g)
piece("Conteneur", g)
pose_("Conteneur", "conteneur", "Conteneur", (0, 0, 0))

# ----------------------------------------------------------------- citerne (fluide) : cuve cerclée sous des arceaux, tubes de niveau sur les flancs
g = []; ZC, RC = 452, 160
lathe([(-590, 40), (-586, 88), (-566, 126), (-536, 150), (-500, RC), (500, RC), (536, 150), (566, 126), (586, 88), (590, 40)], 48, "chrome", g, axe="X")
cyl(42, 12, (-590, 0, 0), "acier", 2, rot=RX, verts=28, group=g); cyl(42, 12, (590, 0, 0), "acier", 2, rot=RX, verts=28, group=g)
for x in (-468, -234, 0, 234, 468):
    lathe([(x - 17, RC - 4), (x - 17, RC + 9), (x + 17, RC + 9), (x + 17, RC - 4)], 48, "primaire", g, lisse=False, axe="X"); lathe([(x - 4, RC + 9.6), (x + 4, RC + 9.6)], 48, "lumiere_vive", g, axe="X")
for x in (-351, -117, 117, 351): lathe([(x - 60, RC + 0.2), (x - 60, RC + 3), (x + 60, RC + 3), (x + 60, RC + 0.2)], 48, "secondaire", g, lisse=False, axe="X")
bpy.context.view_layer.update()
for o in g: o.data.transform(Matrix.Translation((0, 0, ZC)) @ o.matrix_world); o.matrix_world = Matrix.Identity(4)
box((1180, 300, 22), (0, 0, 283), "acier", 3, group=g)                                                            # socle
for s in (-1, 1): box((1186, 44, 34), (0, s * 256, 289), "gris", 4, group=g); box((1150, 5, 9), (0, s * 279, 296), "lumiere_vive", 0.5, group=g)
for x in (-500, -234, 0, 234, 500):                           # berceaux de la cuve
    prisme([(x + d, y, 290) for d in (-16, 16) for y in (-210, 210)], [(x + d, y, 372) for d in (-14, 14) for y in (-150, 150)], "secondaire", 2, group=g)
SP = BOITE
for x in (-585, -285, 285, 585):                              # arceaux (pas sous les pinces de la grue) : la silhouette de la locomotive
    pr = [point(x, i, 0.0) for i in range(3, 11)] + [point(x, 10, 1.0)]
    for s in (-1, 1):
        for i in range(len(pr) - 1): poutre((x, s * pr[i][0], pr[i][1]), (x, s * pr[i + 1][0], pr[i + 1][1]), 20, "acier", 1.5, group=g)
        for q in pr[1:-1]: cyl(11.5, 21, (x, s * q[0], q[1]), "acier", 1, rot=RX, verts=14, group=g)
        poutre((x, s * pr[0][0], pr[0][1]), (x, s * 268, 292), 20, "acier", 1.5, group=g)
for s in (-1, 1):                                             # lisses entre les arceaux, ligne de lumière à la même hauteur que la locomotive
    y5, z5 = point(0, 5, .5); box((1172, 11, 22), (0, s * y5, z5), "primaire", 3, group=g); box((1160, 4, 9), (0, s * (y5 + 6), z5), "lumiere_vive", 0.5, group=g)
    box((1172, 34, 22), (0, s * 158, 588 + DZC), "gris", 3, group=g)                                              # poutre qui porte les crochets de levage
SP = TETES
box((1060, 92, 12), (0, 0, 629), "gris", 3, group=g)                                                              # passerelle du dôme, qui porte l'épine
for x in (-468, -234, 0, 234, 468): box((26, 70, 26), (x, 0, 618), "acier", 2, group=g)
epine(g)
for x in (-335, 335):                                         # trous d'homme et soupapes
    for s in (-1, 1): cyl(24, 34, (x, s * 62, 606), "primaire", 2.5, verts=24, group=g); cyl(27, 6, (x, s * 62, 625), "acier", 1, verts=24, group=g); tore(17, 2.6, (x, s * 62, 634), "chrome", segs=(24, 6), group=g)
for s in (-1, 1):                                             # tubes de niveau : verre, bagues ; le liquide est la pièce « Niveau »
    y = 214; z = 398
    for x in (-452, 0, 452): box((24, 46, 46), (x, s * (y - 14), z), "secondaire", 4, group=g)
    for x0, x1 in ((-440, -12), (12, 440)):
        for a in (0, 1, 2): w = a * 2 * math.pi / 3 + .5; tube((x0, s * y + 17 * math.cos(w), z + 17 * math.sin(w)), (x1, s * y + 17 * math.cos(w), z + 17 * math.sin(w)), 2.2, "chrome", verts=8, group=g)
        tube((x0, s * y, z), (x1, s * y, z), 7.5, "caoutchouc", verts=12, group=g)
        for k in range(1, 6): x = x0 + (x1 - x0) * k / 6; tore(18.5, 2, (x, s * y, z), "acier", rot=RX, segs=(20, 6), group=g)
    # vannes, conduites et volant de manœuvre
    tube((-560, s * 196, 336), (560, s * 196, 336), 12, "primaire", verts=16, group=g)
    for x in (-351, -117, 117, 351): cyl(19, 20, (x, s * 196, 336), "acier", 1.5, rot=RX, verts=18, group=g)
    cyl(9, 40, (60, s * 212, 336), "chrome", 0.5, rot=RY, verts=12, group=g); tore(20, 3.4, (60, s * 232, 336), "primaire", rot=RY, segs=(24, 8), group=g)
    for k in range(3): w = k * math.pi / 3; tube((60 - 19 * math.cos(w), s * 232, 336 - 19 * math.sin(w)), (60 + 19 * math.cos(w), s * 232, 336 + 19 * math.sin(w)), 1.8, "acier", verts=6, group=g)
    decal((104, 27), (-117, s * (math.sqrt((RC + 3) ** 2 - 30 ** 2) + 2), ZC + 30), LOGO, "+Y" if s > 0 else "-Y", group=g)
    for x in (-430, 0, 430): box((74, 14, 22), (x, s * 279, 288), "caoutchouc", 3, group=g)
piece("Citerne", g)
if CIT: POSES.pop()
pose_("Citerne", "conteneur", "Citerne", (0, 0, 0))

# --- crochets de levage : pied sur le toit, deux joues, dessus et lèvre qui retient le bec de la pince (pas resserrés avec le conteneur)
def crochets():
    g = []
    for x in XP:
        for s in (-1, 1):
            for e in (-1, 1):
                c = [(118, 575), (118, 640), (150, 652), (211, 650), (215, 631), (204, 618), (168, 602), (168, 575)]
                for q in ([0, 1, 2, 6, 7], [2, 3, 4, 5, 6]): prisme([(x + e * (LP + 3), s * c[i][0], c[i][1]) for i in q], [(x + e * (LP + 11), s * c[i][0], c[i][1]) for i in q], "acier", 0, group=g)
            prisme([(x - LP - 4, s * y, z) for y, z in ((120, 578), (120, 639), (150, 649), (184, 648), (184, 634), (166, 578))], [(x + LP + 4, s * y, z) for y, z in ((120, 578), (120, 639), (150, 649), (184, 648), (184, 634), (166, 578))], "gris", 0, group=g)
            box((2 * LP + 8, 62, 9), (x, s * 183, 645), "primaire", 1.5, group=g); box((2 * LP + 8, 7, 26), (x, s * 211.5, 633), "primaire", 1.5, group=g)
            box((2 * LP - 24, 3, 6), (x, s * 215.6, 636), "lumiere_vive", 0.5, group=g)
            for e in (-1, 1): cyl(6, 5, (x + e * (LP + 12), s * 140, 622), "chrome", 0.5, rot=RX, verts=12, group=g)
    return g
piece("Prises", crochets())
g = crochets(); bpy.context.view_layer.update()
for o in g: o.data.transform(Matrix.Translation((0, 0, DZC)) @ o.matrix_world); o.matrix_world = Matrix.Identity(4)
piece("PrisesCuve", g)
pose_(*(("PrisesCuve", "conteneur", "Prises", (0, 0, 0)) if CIT else ("Prises", "conteneur", "Prises", (0, 0, 0))), k=1.0 if CIT else 0.0)
pose_(*(("Prises", "conteneur", "Prises", (0, 0, 0)) if CIT else ("PrisesCuve", "conteneur", "Prises", (0, 0, 0))), k=0.0 if CIT else 1.0)

# --- liquide des tubes de niveau : 1 cm de long, étiré le long de X par le C++ (origine au bout du tube)
g = []; cyl(12.5, 1.0, (0.5, 0, 0), "lumiere_vive", 0, rot=RX, verts=16, group=g); piece("Niveau", g)
for s in (-1, 1):
    for x0 in (-440, 12): pose_("Niveau", "conteneur", "Niveau", (x0, s * 214, 398), k=428)

# --- griffes : pivot sur le longeron, s'ouvrent vers l'extérieur (autour de X local ; dehors = +Y local)
g = []
cyl(11, 84, (0, 0, 0), "chrome", 1, rot=RX, verts=18, group=g)
prisme([(x, y, z) for x in (-34, 34) for y, z in ((-9, -12), (12, -12), (12, 20), (-6, 20))], [(x, y, z) for x in (-26, 26) for y, z in ((8, 48), (17, 48), (15, 62), (4, 64))], "primaire", 2.5, group=g)
prisme([(x, y, z) for x in (-26, 26) for y, z in ((8, 48), (15, 62))], [(x, y, z) for x in (-20, 20) for y, z in ((-10, 40), (-8, 50))], "acier", 1.5, group=g)
box((40, 4, 9), (0, 14.5, 12), "lumiere_vive", 0.5, group=g, rot=(-.10, 0, 0))
for x in (-40, 40): cyl(15, 7, (x, 0, 0), "acier", 1.5, rot=RX, verts=20, group=g)
piece("Verrou", g)
for x in (-430, 0, 430):
    for s in (-1, 1):
        pose_("Verrou", "caisse", "Verrou", (x, s * 292, 240), x=(s, 0, 0), k=s)
        for d in (-52, 52): box((9, 30, 30), (x + d, s * 288, 240), "secondaire", 3)

# --- aérofreins des têtes : charnière du côté +X, sur l'épaule
xr = (XT0 + XT1) / 2; lon = XT1 - XT0 - 24
qe, qf = point(xr, 6, 0.04), point(xr, 6, .96); larg = float(np.linalg.norm(qf - qe)); pente = math.atan2(qf[1] - qe[1], qe[0] - qf[0])
g = []
box((lon, larg, 6), (-lon / 2, 0, 3.5), "primaire", 2.2, group=g)
prisme([(-16, y, 6) for y in (-larg / 2 + 10, larg / 2 - 10)] + [(-16, y, 9.5) for y in (-larg / 2 + 14, larg / 2 - 14)], [(-lon + 14, y, 6) for y in (-larg / 2 + 10, larg / 2 - 10)] + [(-lon + 14, y, 11) for y in (-larg / 2 + 14, larg / 2 - 14)], "secondaire", group=g)
box((8, larg - 26, 4), (-lon + 10, 0, 9), "lumiere_vive", 0.5, group=g); box((lon - 20, larg - 20, 3), (-lon / 2, 0, -.5), "acier", 0.5, group=g)
for s in (-1, 1): cyl(5, 22, (-3, s * (larg / 2 - 18), 1), "chrome", 0.5, rot=RY, verts=12, group=g)
piece("Volet", g)
for e in (-1, 1):
    xh = max(e * XT0, e * XT1) - 12
    for s in (-1, 1):
        # la tête s'affine vers son bout : le volet suit la surface, de la charnière (H) à l'autre bord (B)
        H, B = [Vector((x, s * q[0], q[1])) for x, q in ((xh, point(xh, 6, .5, 3.0)), (xh - lon, point(xh - lon, 6, .5, 3.0)))]
        lx = (H - B).normalized(); u0, u1 = point(e * xr, 6, .04), point(e * xr, 6, .96); lz = lx.cross(Vector((0, s * (u1[0] - u0[0]), u1[1] - u0[1])))
        pose_("Volet", "caisse", "Volet", H, x=lx, z=lz if lz.z > 0 else -lz, k=s)

# --- volants de stabilisation (axe Z local, dehors = +Z)
g = []
cyl(20, 26, (0, 0, 0), "secondaire", 4, verts=28, group=g); cyl(11, 4, (0, 0, 14.5), "lumiere_vive", 0.5, verts=18, group=g); tore(57, 5.5, (0, 0, 0), "chrome", segs=(40, 8), group=g)
for k in range(6):
    a = 2 * math.pi * k / 6; box((40, 13, 8), (37 * math.cos(a), 37 * math.sin(a), 0), "primaire" if k % 3 == 0 else "gris", 2, rot=(0, 0, a), group=g)
    cyl(7, 14, (57 * math.cos(a + .52), 57 * math.sin(a + .52), 0), "acier", 1, verts=14, group=g)
piece("Volant", g)
for s in (-1, 1): pose_("Volant", "caisse", "Volant", (0, s * YV, 176), z=(0, s, 0), k=s)

# --- lumières de remplissage de l'épine
g = []; box((66, 44, 5), (0, 0, 0), "lumiere_vive", 0.5, group=g); piece("Barre", g)
NB = 12
for k in range(NB): pose_("Barre", "conteneur", "Barre", (-473 + 86 * k, 0, 642.5), k=(k + 1) / NB)

exec(compile(_bogies, "loco_bogies", "exec"))                 # bogies, roues, attelages : ceux de la locomotive, à la même place

# ================================================================= assemblage, export : ceux de la locomotive
_fin = _fin.replace("for n, o in objs.items(): export([o]", "for n, o in objs.items():\n        if n in ('Bogie', 'Roue', 'Attelage'): continue      # maillages de la locomotive\n        export([o]")
_fin = _fin.replace('if r == "Volet": M = M @ Matrix.Rotation(ouvert * math.radians(58), 4, "Y")', 'if r == "Volet": M = M @ Matrix.Rotation(ouvert * math.radians(52), 4, "Y")\n    if r == "Verrou": M = M @ Matrix.Rotation(-ouvert * math.radians(62), 4, "X")\n    if r == "Niveau": M = M @ Matrix.Scale(p["k"] * .7, 4, (1, 0, 0))')
# le modèle d'une seule pièce (aperçu avant la pose, vue lointaine) porte le conteneur, pas la citerne ; la citerne se voit avec PF_CITERNE=1
_fin = _fin.replace("for p in POSES:\n    c = objs", "for p in POSES:\n    if p['role'] in ('Citerne', 'Niveau') and not CIT or p['role'] == 'Conteneur' and CIT or p['role'] == 'Prises' and (p['k'] > .5) != CIT: continue\n    c = objs")
_fin = _fin.replace('SM_LocomotiveMk2", "")', 'SM_WagonMk2", "")')
exec(compile(_fin, "loco_fin", "exec"))
