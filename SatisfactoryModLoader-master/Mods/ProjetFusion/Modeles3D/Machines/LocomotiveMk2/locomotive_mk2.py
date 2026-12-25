"""Locomotive Mk2 du Projet Fusion, 2e version (2026-12-23, tktoma : « je voudrais un vrai redesign en gardant la DA du jeu avec un aspect plus
affiné et futuriste »). Machine entièrement neuve : rien du modèle de la locomotive du jeu n'est repris, seuls ses OS le sont (le squelette du jeu
reste, invisible, et ses animations de démarrage, marche, freinage et arrêt font bouger nos pièces). Repère du maillage SK_Locomotive, +X = avant.

  Caisse     coque profilée en une seule courbe, du nez (x 797) à la queue ; verrière noire ; ligne de lumière ; 2 grandes turbines de toit ;
             3 baies de moteurs par flanc ; tubes accélérateurs à bobines entre les bogies ; portes, marches, trappes.
  Volet_G/D  6 aérofreins du toit, charnière à l'avant (os brakeflap_*)           Moteur / Turbine  6 blocs qui sortent au démarrage (engineblock_*)
  Aileron    2 ailerons du nez + 2 dérives arrière, sortis à grande vitesse       Barre             lumières de charge de l'épine dorsale
  Bogie, Roue, Attelage   sur les os du jeu (wheelbase_*, roues, connector_*)     SM_LocomotiveMk2  tout assemblé (aperçu de pose et vue lointaine)
Sorties : SM_LocomotiveMk2_<Piece>.fbx (origine = axe de la pièce) et pieces.json (place, os, rôle), lu par genere_loco.py → PFLocoMk2Table.inl."""
import sys, os, json, math
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_trains3d import prisme
import pf_allege
import numpy as np
from scipy.interpolate import PchipInterpolator
NOM = "LocomotiveMk2"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
RX, RY = (0, math.pi / 2, 0), (math.pi / 2, 0, 0)

# ---------------------------------------------------------------- profil de la coque : 7 points par demi-section, lissés le long de X
XS = [-797, -735, -600, -150, 280, 470, 610, 710, 768, 797]
YZ = dict(A=([110, 145, 150, 150, 150, 145, 125, 88, 48, 18], [262, 240, 236, 236, 236, 238, 250, 270, 292, 306]),
          B=([196, 240, 250, 250, 248, 234, 198, 138, 78, 34], [262, 240, 236, 236, 236, 238, 250, 270, 292, 306]),
          C=([246, 292, 300, 300, 296, 278, 236, 168, 98, 46], [300, 284, 280, 280, 280, 282, 291, 304, 316, 323]),
          D=([238, 285, 294, 294, 288, 268, 224, 158, 91, 43], [462, 470, 472, 472, 466, 446, 412, 376, 352, 341]),
          E=([184, 216, 222, 222, 214, 190, 150, 100, 58, 28], [548, 572, 578, 578, 570, 540, 480, 416, 375, 354]),
          F=([92, 110, 114, 114, 108, 94, 72, 48, 30, 14], [594, 622, 630, 630, 621, 586, 517, 441, 389, 361]),
          G=([0] * 10, [600, 629, 637, 637, 628, 593, 523, 446, 392, 363]))
SP = {k: (PchipInterpolator(XS, v[0]), PchipInterpolator(XS, v[1])) for k, v in YZ.items()}
BANDES = dict(dessous=0, ch_b=1, bas=2, ch_c=3, flanc=4, ch_d=5, epaule=6, ch_e=7, toit=8, ch_f=9, crete=10)


def profil(x):
    """12 points (y, z) de la demi-section en x, arêtes chanfreinées."""
    p = [np.array([float(SP[k][0](x)), float(SP[k][1](x))]) for k in "ABCDEFG"]; r = [p[0]]
    for i in range(1, 6):
        for q in (p[i - 1], p[i + 1]):
            d = q - p[i]; l = np.linalg.norm(d); r.append(p[i] + d / l * min(9.0, 0.22 * l))
    return r + [p[6]]


def point(x, b, t, off=0.0):
    p = profil(x); a, c = p[b], p[b + 1]; d = c - a; l = np.linalg.norm(d); n = np.array([d[1], -d[0]]) / max(l, 1e-6)
    if b == 0: n = np.array([0.0, -1.0])
    q = a + d * t + n * off; return q


GRILLE = sorted(set([-797 + 45 * i for i in range(36)] + [-797, -652, -262, -196, -92, -68, 102, 126, 296, 340, 372, 700, 797]))


def decoupe(xa, xb, coque):
    """Points en X communs à toute la coque : deux bandes voisines ont les mêmes sommets sur leur arête commune, donc pas de fente entre elles."""
    m = 0 if coque else 4
    return [xa] + [x for x in GRILLE if xa + m < x < xb - m] + [xb]


def surf(bande, xa, xb, cell, t0=0.0, t1=1.0, off=0.0, ep=0.0, cotes=(-1, 1), pas=45, group=None, matiere=None, biais=(0, 0), nt=1, bout=None):
    """Morceau de coque entre xa et xb sur une bande du profil. ep > 0 : panneau en relief à bords inclinés. biais : décalage en X du bord haut.
    bout : (t0, t1) à l'extrémité xb, pour une bande qui s'élargit régulièrement."""
    b = BANDES[bande]; faits = []; n = max(1, int(math.ceil((xb - xa) / pas))); us = [i / n for i in range(n + 1)]
    if biais == (0, 0): us = [(x - xa) / (xb - xa) for x in decoupe(xa, xb, off == 0 and ep == 0)]; n = len(us) - 1
    ta, tb = (t0, t1), bout or (t0, t1)
    for s in cotes:
        bm = bmesh.new(); G = []
        for i in range(n + 1):
            u = us[i]; L = []; t0, t1 = ta[0] + (tb[0] - ta[0]) * u, ta[1] + (tb[1] - ta[1]) * u
            for k in range(nt + 1):
                w = k / nt; x = xa + (xb - xa) * u + (biais[0] * (1 - u) + biais[1] * u) * w
                q = point(x, b, t0 + (t1 - t0) * w, off + ep); L.append(bm.verts.new((x, s * q[0], q[1])))
            G.append(L)
        for i in range(n):
            for k in range(nt):
                q = (G[i][k], G[i + 1][k], G[i + 1][k + 1], G[i][k + 1]); bm.faces.new(q if s < 0 else q[::-1])
        if ep > 0:                                           # flancs du relief : descendent en s'évasant jusque dans la coque
            bord = [G[i][0] for i in range(n + 1)] + [G[n][k] for k in range(1, nt + 1)] + [G[i][nt] for i in range(n - 1, -1, -1)] + [G[0][k] for k in range(nt - 1, 0, -1)]
            c = sum((v.co for v in bord), Vector()) / len(bord); pied = []
            for v in bord:
                x = v.co.x; q0 = point(min(max(x, -797), 797), b, .5, 0); nrm = (Vector((0, s * point(x, b, .5, 1)[0], point(x, b, .5, 1)[1])) - Vector((0, s * q0[0], q0[1])))
                d = v.co - c; d -= nrm * d.dot(nrm); e = Vector((math.copysign(min(ep, 3), d.x) if v in (G[0] + G[n]) else 0, 0, 0))
                if v in [g[0] for g in G] or v in [g[nt] for g in G]:
                    w = Vector((0, d.y, d.z)); e += w.normalized() * min(ep, 3) if w.length > 1 else Vector()
                pied.append(bm.verts.new(v.co - nrm * (ep + 1.5) + e))
            m = len(bord)
            for i in range(m):
                j = (i + 1) % m; bm.faces.new((bord[i], bord[j], pied[j], pied[i]) if s > 0 else (bord[j], bord[i], pied[i], pied[j]))
        if ep > 0: bmesh.ops.recalc_face_normals(bm, faces=bm.faces)                                                  # dessus et flancs du relief dans le même sens
        bm.normal_update()
        me = bpy.data.meshes.new("surf"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
        o = bpy.data.objects.new("surf", me); C.sc.collection.objects.link(o)
        dehors = Vector((0, s, 0)) if bande in ("bas", "ch_c", "flanc", "ch_d", "epaule", "ch_e") else (Vector((0, 0, -1)) if bande in ("dessous", "ch_b") else Vector((0, 0, 1)))
        f0 = me.polygons[0]
        if f0.normal.dot(dehors) < 0: me.flip_normals()
        C.finish(o, cell, 0, P if group is None else group)
        if ep == 0:
            for q in me.polygons: q.use_smooth = True
        if matiere: o.data.materials.clear(); o.data.materials.append(matiere)
        faits.append(o)
    return faits


def tour(xa, xb, cell, bandes, off=0.0, **k):
    for b in bandes: surf(b, xa, xb, cell, off=off, **k)


def section(x, cell, off=0.0, sens=1, group=None, bas=0):
    """Fermeture plane de la coque en x."""
    pr = [point(x, min(i, 10), 0.0 if i < 11 else 1.0, off) for i in range(bas, 12)]
    pts = [(x, q[0], q[1]) for q in pr] + [(x, -q[0], q[1]) for q in reversed(pr[:-1])]
    me = bpy.data.meshes.new("section"); me.from_pydata(pts, [], [tuple(range(len(pts)))]); me.update(); me.uv_layers.new(name="UVMap")
    if me.polygons[0].normal.x * sens < 0: me.flip_normals()
    o = bpy.data.objects.new("section", me); C.sc.collection.objects.link(o); return C.finish(o, cell, 0, P if group is None else group)


VITRE = bpy.data.materials.new("MI_TrainGlass"); VITRE.use_nodes = True
_b = VITRE.node_tree.nodes["Principled BSDF"]; _b.inputs["Base Color"].default_value = (0.012, 0.02, 0.028, 1); _b.inputs["Roughness"].default_value = 0.06; _b.inputs["Metallic"].default_value = 0.3
TOUT = ("bas", "ch_c", "flanc", "ch_d", "epaule", "ch_e", "toit", "ch_f", "crete")
BAIE = (-652, -196)                                           # baies des moteurs, sur le flanc
VOLETS = [(-262, -92), (-68, 102), (126, 296)]                # aérofreins (os du jeu en x -177, 17, 211)
ROTORS = [(-392, 84), (-594, 84)]                             # turbines du toit
CAB = 372                                                     # arrière de la verrière

# ================================================================= CAISSE
# --- coque de base : bas gris, flancs sombres, dos couleur principale
tour(-797, 797, "caoutchouc", ("dessous", "ch_b"))
nx = decoupe(-797, 797, True); pv = [profil(x)[0] for x in nx]                                                       # ventre : ferme la coque entre ses 2 moitiés
me = bpy.data.meshes.new("ventre"); me.from_pydata([(x, s * q[0], q[1]) for x, q in zip(nx, pv) for s in (-1, 1)], [], [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(len(nx) - 1)]); me.update(); me.uv_layers.new(name="UVMap")
if me.polygons[0].normal.z > 0: me.flip_normals()
o = bpy.data.objects.new("ventre", me); C.sc.collection.objects.link(o); C.finish(o, "caoutchouc", 0, P)
tour(-797, 797, "gris", ("bas", "ch_c"))
surf("flanc", -797, BAIE[0], "secondaire"); surf("flanc", BAIE[1], 797, "secondaire")
surf("flanc", *BAIE, "secondaire", 0, .05); surf("flanc", *BAIE, "secondaire", .95, 1)
tour(-797, 797, "acier", ("ch_d",))
tour(-797, 340, "primaire", ("epaule",)); surf("ch_e", -797, 300, "primaire"); surf("ch_e", 300, 340, "primaire", biais=(0, 32))   # suit le montant incliné du coin
surf("epaule", 340, 797, "primaire", 0, .34)                  # la couleur descend sous la verrière jusqu'à la pointe du nez
surf("epaule", 700, 797, "primaire", .34, 1); tour(700, 797, "primaire", ("ch_e", "toit", "ch_f", "crete"))
surf("toit", -797, VOLETS[0][0], "primaire")
for i, (a, b) in enumerate(VOLETS):
    c = VOLETS[i + 1][0] if i < 2 else CAB
    surf("toit", b, c, "primaire")
tour(-797, CAB, "primaire", ("ch_f",)); surf("crete", -797, CAB, "secondaire", nt=2)
section(-797, "secondaire", sens=-1); section(797, "primaire", sens=1)

# --- verrière : une seule vitre noire, du toit au nez, sur un cockpit sombre ; montants fins
surf("epaule", 340, 700, "gris", .34, 1, matiere=VITRE); tour(CAB, 700, "gris", ("toit", "ch_f", "crete"), matiere=VITRE)
surf("ch_e", 340, 700, "gris", matiere=VITRE, biais=(32, 0))
surf("epaule", 340, 700, "caoutchouc", .30, 1, off=-7); tour(340, 700, "caoutchouc", ("ch_e", "toit", "ch_f", "crete"), off=-7)
surf("toit", CAB - 16, CAB + 6, "acier", off=1.2, ep=2); surf("crete", CAB - 16, CAB + 6, "acier", off=1.2, ep=2)   # arceau arrière
surf("epaule", 336, 352, "acier", .34, 1, off=0.5, ep=2); surf("ch_e", 336, 352, "acier", off=0.9, ep=2, biais=(20, 26)); surf("epaule", 340, 706, "acier", .30, .36, off=.6, ep=1.6)   # cadre
surf("ch_f", CAB, 704, "acier", .15, .85, off=.8, ep=1.4)                                                           # 2 montants du pare-brise
for b_, t_ in (("crete", 0), ("ch_f", 0), ("toit", 0), ("ch_e", 0), ("epaule", .30)): surf(b_, 696, 705, "acier", t_, 1, off=1.6)
surf("epaule", 470, 486, "acier", .36, 1, off=.6, ep=1.4)
for s in (-1, 1): surf("crete", 440, 690, "lumiere_vive", .92, 1, off=-5.5, cotes=(s,))                             # ligne d'instruments sous la vitre

# --- ligne de lumière : tout le long de l'arête, du nez à la queue, et regard au bout du nez
surf("ch_d", -770, 797, "lumiere_vive", .24, .76, off=1.0)
surf("flanc", 733, 797, "lumiere_vive", .30, .54, off=1.2, biais=(-10, 0), pas=16, bout=(.20, .62))
box((9, 58, 13), (799, 0, 333), "lumiere_vive", 0.5); box((7, 72, 25), (797, 0, 333), "acier", 0.5)
surf("ch_c", -770, 640, "acier", .1, .9, off=1.2)

# --- panneaux de flanc en relief (entre la porte et le nez, autour des baies), bas de caisse
PORTE = (176, 292)
surf("flanc", -776, BAIE[0] - 16, "gris", .12, .88, ep=3.5); surf("flanc", BAIE[1] + 16, -30, "primaire", .12, .88, ep=3.5, biais=(0, 40))
surf("flanc", 24, PORTE[0] - 14, "gris", .12, .88, ep=3.5, biais=(40, 0))
surf("flanc", -14, 8, "lumiere_vive", .14, .86, off=1.0, biais=(40, 40))                                              # éclair de lumière entre les 2 panneaux
surf("flanc", PORTE[1] + 16, 640, "gris", .12, .88, ep=3.5, biais=(0, -60)); surf("flanc", 664, 724, "primaire", .14, .86, ep=3, biais=(-60, -30))
for a, b in ((-776, -690), (-660, -420), (-400, -190), (-160, 60), (80, 330), (352, 560)): surf("bas", a, b, "secondaire", .14, .86, ep=3)
for a, b in ((-770, -560), (-540, -290), (-270, -20), (0, 300)): surf("epaule", a, b, "primaire", .1, .9, ep=2.5)
for a, b in ((-556, -544), (-286, -274), (-16, -4)): surf("epaule", a, b, "acier", .06, .94, off=.6)
for k in range(6): surf("epaule", -250 + 22 * k, -238 + 22 * k, "acier", .25, .75, off=2.6, ep=1.2, biais=(14, 14))   # ouïes
for k in range(5): surf("epaule", -745 + 26 * k, -731 + 26 * k, "acier", .22, .78, off=2.6, ep=1.2, biais=(14, 14))

# --- baies des moteurs : fond, cadre, guides
for s in (-1, 1):
    x0, x1 = BAIE; xm = (x0 + x1) / 2
    box((x1 - x0, 8, 200), (xm, s * 196, 380), "caoutchouc", 0.5)
    box((x1 - x0, 104, 8), (xm, s * 246, 292), "acier", 0.5); box((x1 - x0, 100, 8), (xm, s * 244, 468), "acier", 0.5)
    for x in (x0, x1): box((10, 104, 186), (x, s * 244, 380), "acier", 0.5)
    for x in (-350.5, -498): box((12, 84, 182), (x, s * 252, 380), "gris", 0.5)
    for x in (-277, -424, -572):
        for z in (330, 430): tube((x, s * 196, z), (x, s * 262, z), 9, "chrome", verts=12)
        box((90, 5, 10), (x, s * 201.5, 455), "lumiere_vive", 0.5)
surf("flanc", BAIE[0] - 8, BAIE[1] + 8, "primaire", .965, 1, off=.5, ep=3); surf("flanc", BAIE[0] - 8, BAIE[1] + 8, "primaire", 0, .035, off=.5, ep=3)

# --- logements des aérofreins : fond, radiateur lumineux, vérins
for a, b in VOLETS:
    surf("toit", a, b, "caoutchouc", off=-15); surf("toit", a + 8, b - 8, "lumiere_vive", .40, .47, off=-13); surf("toit", a + 8, b - 8, "lumiere_vive", .56, .63, off=-13)
    for k in range(7): surf("toit", a + 14 + 21 * k, a + 22 + 21 * k, "gris", .08, .92, off=-14, ep=7)
    for s in (-1, 1):
        for t in (0, 1):                       # parois le long des 2 grands côtés
            nx = decoupe(a, b, False); L = [[point(x, 8, t, 0) for x in nx], [point(x, 8, t, -15) for x in nx]]; m = len(nx)
            me = bpy.data.meshes.new("paroi"); me.from_pydata([(x, s * q[0], q[1]) for l in L for x, q in zip(nx, l)], [], [(i, i + 1, m + i + 1, m + i) for i in range(m - 1)]); me.update(); me.uv_layers.new()
            c = point((a + b) / 2, 8, .5, -7)
            f0 = me.polygons[0]
            if f0.normal.y * (s * c[0] - f0.center.y) + f0.normal.z * (c[1] - f0.center.z) < 0: me.flip_normals()
            o = bpy.data.objects.new("paroi", me); C.sc.collection.objects.link(o); C.finish(o, "acier", 0, P)
        for x, d in ((a, 1), (b, -1)):
            q = [point(x, 8, t, o) for t, o in ((0, 0), (1, 0), (1, -15), (0, -15))]
            me = bpy.data.meshes.new("joue"); me.from_pydata([(x, s * w[0], w[1]) for w in q], [], [(0, 1, 2, 3)]); me.update(); me.uv_layers.new()
            if me.polygons[0].normal.x * d < 0: me.flip_normals()
            o = bpy.data.objects.new("joue", me); C.sc.collection.objects.link(o); C.finish(o, "acier", 0, P)
surf("ch_e", VOLETS[0][0] - 6, VOLETS[2][1] + 6, "acier", .1, .9, off=.8); surf("ch_f", VOLETS[0][0] - 6, VOLETS[2][1] + 6, "acier", .1, .9, off=.8)

# --- épine dorsale : lit des lumières de charge (les barres sont des pièces à part)
ZT = 637.0
box((632, 60, 6), (16, 0, ZT + 1), "acier", 0.5); 
for s in (-1, 1): box((640, 9, 13), (16, s * 34, ZT + 3), "gris", 2.5); surf("crete", -290, 350, "secondaire", .10, .60, ep=3, cotes=(s,))
prisme([(336, s * 36, z) for s in (-1, 1) for z in (620, ZT + 9)], [(CAB + 2, s * 20, z) for s in (-1, 1) for z in (618, 634)], "gris")

# --- turbines du toit : puits, couronne, grille
for x, r in ROTORS:
    g = []
    cyl(r + 6, 30, (0, 0, ZT - 10), "caoutchouc", 0.5, verts=40, group=g)
    lathe([(ZT + 14, r + 1), (ZT + 4, r + 1)], 40, "acier", g, interieur=True, axe="Z")
    lathe([(ZT - 16, r + 24), (ZT + 5, r + 21), (ZT + 14, r + 11), (ZT + 14, r + 1)], 40, "primaire", g, lisse=False, axe="Z")
    lathe([(ZT + 14.6, r + 8), (ZT + 14.6, r + 4)], 40, "lumiere_vive", g, axe="Z")
    bpy.context.view_layer.update()
    for o in g: o.data.transform(o.matrix_world); o.matrix_world = Matrix.Translation((x, 0, 0)); P.append(o)
for x, r in ROTORS:
    for k in range(3):
        a = k * math.pi / 3 + .3; poutre((x - r * math.cos(a), -r * math.sin(a), ZT + 10), (x + r * math.cos(a), r * math.sin(a), ZT + 10), 5, "acier", 0.5)
prisme([(-690, s * 70, z) for s in (-1, 1) for z in (600, ZT + 8)], [(-782, s * 40, z) for s in (-1, 1) for z in (590, 606)], "gris")
for k in range(4): box((9, 96 - 6 * k, 5), (-708 - 17 * k, 0, ZT + 6 - 5.5 * k), "acier", 0.5, rot=(0, -.42, 0))

# --- sous la caisse : poutre, tubes accélérateurs à bobines entre les bogies, batteries
box((1180, 240, 24), (-10, 0, 230), "acier", 3)
prisme([(x, y, 238) for x in (-120, 120) for y in (-205, 205)], [(x, y, 136) for x in (-104, 104) for y in (-140, 140)], "gris")
for s in (-1, 1):
    tube((-116, s * 222, 184), (116, s * 222, 184), 25, "chrome", verts=24)
    for k in range(5):
        x = -88 + 44 * k; cyl(43, 22, (x, s * 222, 184), "primaire" if k % 2 == 0 else "secondaire", 3, rot=RX, verts=24)
        if k < 4: cyl(33, 8, (x + 22, s * 222, 184), "lumiere_vive", 0.5, rot=RX, verts=24)
    for x in (-116, 116): cyl(38, 14, (x, s * 222, 184), "acier", 3, rot=RX, verts=24); box((22, 60, 60), (x, s * 200, 216), "acier", 3)
decal((170, 24), (0, -141, 160), HAZARD, "-Y"); decal((170, 24), (0, 141, 160), HAZARD, "+Y")

# --- portes, marches, main courante
for s in (-1, 1):
    a, b = PORTE; xm = (a + b) / 2
    surf("flanc", a - 8, b + 8, "acier", .03, .97, off=.6, cotes=(s,)); surf("flanc", a, b, "secondaire", .06, .94, ep=4, cotes=(s,))
    surf("flanc", a + 24, b - 24, "gris", .52, .86, off=4.4, cotes=(s,), matiere=VITRE); surf("flanc", a + 18, b - 18, "acier", .48, .90, off=4.2, cotes=(s,))
    surf("flanc", a + 6, b - 6, "lumiere_vive", .93, .97, off=4.4, cotes=(s,))
    q = point(xm, 4, .34, 7); box((8, 6, 34), (b - 14, s * q[0], q[1]), "chrome", 0.5)
    for x in (a - 16, b + 16): tube((x, s * 308, 318), (x, s * 306, 452), 2.6, "chrome", verts=8); [box((6, 14, 6), (x, s * 302, z), "acier", 0.5) for z in (322, 448)]
    box((b - a - 8, 44, 6), (xm, s * 298, 268), "gris", 2.2); box((b - a - 8, 3, 9), (xm, s * 320, 268), "primaire", 0.5)
    y = point(-735, 4, .5, 4.4)
    for k in range(5): surf("flanc", -760 + 17 * k, -751 + 17 * k, "acier", .24, .76, off=3.6, ep=1.2, cotes=(s,), biais=(12, 12))
    decal((180, 21), (-112, s * (point(-112, 4, .3)[0] + 4.0), 322), HAZARD, "+Y" if s > 0 else "-Y")
    decal((96, 25), (90, s * (point(90, 4, .5)[0] + 4.2), 398), LOGO, "+Y" if s > 0 else "-Y")
    decal_tri(26, (420, s * (point(420, 4, .5)[0] + 6.5), 352), "attention", "+Y" if s > 0 else "-Y")
# --- étrave : carénage en V sous le nez, de part et d'autre de l'attelage, fermé en dessous (rien entre z 205 et 270 devant x 676) ; bavettes de queue
def lame(pts0, pts1, cell, cotes=(-1, 1)):
    for s in cotes: prisme([(x, s * y, z) for x, y, z in pts0], [(x, s * y, z) for x, y, z in pts1], cell, 2.5)
E1, E2, E4 = Vector((652, 204, 268)), Vector((664, 180, 126)), Vector((768, 108, 298)); NE = (E2 - E1).cross(E4 - E1).normalized(); NE *= math.copysign(1, NE.y)
def etr(x, z, d=0.0): y = E1.y - (NE.x * (x - E1.x) + NE.z * (z - E1.z)) / NE.y; return (x + NE.x * d, y + NE.y * d, z + NE.z * d)   # point du flanc de l'étrave (plan)
y3 = etr(736, 134)[1]
lame([tuple(E1), (652, 186, 268), tuple(E2), (664, 164, 126)], [tuple(E4), (768, 90, 298), (736, y3, 134), (736, y3 - 16, 134)], "secondaire")
lame([tuple(E4), (768, 62, 298), (736, y3, 134), (736, 62, 134)], [(796, 56, 304), (796, 48, 304), (762, 60, 146), (762, 44, 146)], "secondaire")
def plaque(contour, cell, ep):                                # plaque à plat sur le flanc de l'étrave, bords inclinés
    cx, cz = sum(p[0] for p in contour) / len(contour), sum(p[1] for p in contour) / len(contour)
    lame([etr(x, z, -2) for x, z in contour], [etr(x + math.copysign(2, cx - x), z + math.copysign(2, cz - z), ep) for x, z in contour], cell)
plaque([(676, 158), (672, 214), (741, 224), (733, 164)], "primaire", 4); plaque([(668, 236), (669.5, 246), (754, 268), (752, 258)], "lumiere_vive", 3.5)
# cloison noire derrière l'attelage : on ne voit plus au travers du train
prisme([(652, s * y, z) for s in (-1, 1) for y, z in ((184, 262), (168, 122))], [(660, s * y, z) for s in (-1, 1) for y, z in ((184, 262), (168, 122))], "caoutchouc")
prisme([(676, s * 180, z) for s in (-1, 1) for z in (118, 150)] + [(676, s * 150, 188) for s in (-1, 1)], [(738, s * 100, z) for s in (-1, 1) for z in (126, 150)] + [(746, s * 80, 188) for s in (-1, 1)], "gris", 2.5)
prisme([(738, s * 96, z) for s in (-1, 1) for z in (128, 188)], [(764, s * 56, 140) for s in (-1, 1)] + [(776, s * 52, 192) for s in (-1, 1)], "acier", 2.5); box((5, 84, 7), (770.5, 0, 166), "lumiere_vive", 0.5, rot=(0, .23, 0))
for s in (-1, 1):
    prisme([(-668, s * y, z) for y, z in ((244, 246), (200, 246), (226, 150), (196, 150))], [(-788, s * y, z) for y, z in ((214, 262), (180, 262), (196, 168), (170, 168))], "secondaire", 3)
    poutre((-676, s * 236, 200), (-782, s * 206, 214), 7, "lumiere_vive", 0.5)
box((150, 118, 34), (622, 0, 244), "acier", 4); box((150, 118, 34), (-650, 0, 244), "acier", 4)

# --- queue : anneau d'amortissement magnétique autour du passage, feux, échelle
for s in (-1, 1):
    box((6, 26, 96), (-800, s * 196, 400), "lumiere_vive", 0.5); box((5, 38, 108), (-798, s * 196, 400), "acier", 0.5)
box((8, 210, 210), (-799, 0, 400), "acier", 6); 
for a in range(4):
    w = math.pi / 4 + a * math.pi / 2; box((16, 40, 40), (-801, 118 * math.cos(w) * 1.05, 400 + 118 * math.sin(w) * 1.05), "primaire", 4, rot=(w, 0, 0))
tore(84, 11, (-803, 0, 400), "chrome", rot=RX, segs=(32, 8)); tore(66, 5, (-804, 0, 400), "lumiere_vive", rot=RX, segs=(32, 6)); cyl(58, 8, (-801, 0, 400), "caoutchouc", 0.5, rot=RX, verts=28)
box((8, 150, 16), (-799, 0, 540), "acier", 2); box((4, 130, 7), (-803.5, 0, 540), "lumiere_vive", 0.5)

# ================================================================= PIÈCES À PART
PIECES_ = {}                                                  # nom : parts (construites autour de l'origine)
POSES = []                                                    # dict(piece, os, role, pos Blender, z Blender (axe Z local), x Blender (axe X local), k)


def piece(nom, parts): PIECES_[nom] = parts


def pose_(nom, os_, role, pos, x=(1, 0, 0), z=(0, 0, 1), k=0.0): POSES.append(dict(piece=nom, os=os_, role=role, pos=Vector(pos), x=Vector(x).normalized(), z=Vector(z).normalized(), k=k))


# --- aérofreins : charnière à l'avant (X local = -avant..), dessous strié et lumineux, visible du conducteur quand ils s'ouvrent
xr = (VOLETS[1][0] + VOLETS[1][1]) / 2; lon = VOLETS[0][1] - VOLETS[0][0]
qe, qf = point(xr, 8, 0.0), point(xr, 8, 1.0); larg = float(np.linalg.norm(qf - qe)); pente = math.atan2(qf[1] - qe[1], qe[0] - qf[0])
g = []                                                        # repère : origine au milieu de la charnière, X vers l'avant, Y le long de la charnière, Z dehors
box((lon - 6, larg - 5, 6), (-lon / 2, 0, -2.6), "primaire", 2.2, group=g)
prisme([(-20, y, z) for y in (-larg / 2 + 12, larg / 2 - 12) for z in (0, 2.4)], [(-lon + 16, y, z) for y in (-larg / 2 + 12, larg / 2 - 12) for z in (0, 4.5)], "secondaire", group=g)
box((8, larg - 26, 4), (-lon + 12, 0, 2.5), "lumiere_vive", 0.5, group=g)
box((lon - 26, larg - 24, 3), (-lon / 2, 0, -6.8), "acier", 0.5, group=g)
for k in range(5): box((9, larg - 34, 4), (-34 - 26 * k, 0, -9.5), "gris", 0.5, group=g)
for s in (-1, 1): box((lon - 40, 6, 3), (-lon / 2, s * (larg / 2 - 18), -9.4), "lumiere_vive", 0.5, group=g); cyl(5, 26, (-3, s * (larg / 2 - 20), -5), "chrome", 0.5, rot=RY, verts=12, group=g)
tube((-56, 0, -8), (-lon + 40, 0, -11), 5, "chrome", verts=10, group=g)
piece("Volet", g)
NOMV = ["03", "02", "01"]                                     # os brakeflap_<l|r>_<n> du plus en arrière au plus en avant (vérifié par genere_loco.py)
for i, (a, b) in enumerate(VOLETS):
    for s in (-1, 1):
        q = point(b, 8, .5, 0); pose_("Volet", "volet", "Volet", (b - 3, s * q[0], q[1]), z=(0, s * math.sin(pente), math.cos(pente)), k=s)

# --- moteurs : bloc carré à couronne lumineuse (dehors = +Y local) et turbine
g = []
box((126, 14, 150), (0, -8, 0), "secondaire", 5, group=g); box((104, 40, 128), (0, -34, 0), "acier", 4, group=g)
for s in (-1, 1): box((126, 8, 20), (0, 1, s * 66), "primaire", 3, group=g); box((16, 8, 112), (s * 55, 1, 0), "gris", 3, group=g)
lathe([(-6, 57), (6, 55), (10, 49), (10, 46)], 36, "chrome", g, axe="Y"); lathe([(-10, 46), (10, 46)], 36, "acier", g, interieur=True, axe="Y"); cyl(47, 3, (0, -1.0, 0), "caoutchouc", 0.5, rot=RY, verts=32, group=g)
lathe([(10.6, 51.5), (10.6, 47.5)], 36, "lumiere_vive", g, axe="Y")
for o in g:                                                   # lathe oriente ses faces planes vers -axe quand le rayon descend : on les veut dehors
    pass
for a in (-1, 1):
    for b in (-1, 1): cyl(6, 8, (a * 53, 3, b * 53), "chrome", 0.5, rot=RY, verts=12, group=g)
for k in range(4): box((70, 5, 3.5), (0, 5.5, -72 + 4 + 0 * k - 0), "lumiere_vive", 0.5, group=g) if k == 0 else None
piece("Moteur", g)
g = []                                                        # turbine : axe Z local
cyl(15, 12, (0, 0, 2), "chrome", 3, verts=20, group=g); cyl(8, 3, (0, 0, 9), "lumiere_vive", 0.5, verts=14, group=g); tore(44, 2, (0, 0, 0), "chrome", segs=(32, 6), group=g)
for k in range(9):
    a = 2 * math.pi * k / 9; box((32, 15, 2.4), (28 * math.cos(a), 28 * math.sin(a), 0), "gris" if k % 3 else "primaire", 0.4, rot=(.55, 0, a), group=g)
piece("Turbine", g)
for x in (-277, -424, -572):
    for s in (-1, 1):
        y = 292; pose_("Moteur", "moteur", "Moteur", (x, s * y, 380), x=(s, 0, 0), k=s); pose_("Turbine", "moteur", "Turbine", (x, s * (y + 4), 380), z=(0, s, 0), k=s)

# --- grande turbine du toit
r = ROTORS[0][1]; g = []
cyl(24, 16, (0, 0, 0), "secondaire", 4, verts=28, group=g); cyl(13, 4, (0, 0, 9), "lumiere_vive", 0.5, verts=20, group=g); tore(r - 5, 3, (0, 0, 0), "chrome", segs=(40, 6), group=g)
for k in range(11):
    a = 2 * math.pi * k / 11; box((r - 26, 26, 2.6), ((r + 14) / 2 * math.cos(a), (r + 14) / 2 * math.sin(a), 0), "chrome", 0.4, rot=(.6, 0, a), group=g)
piece("TurbineToit", g)
for i, (x, r) in enumerate(ROTORS): pose_("TurbineToit", "caisse", "TurbineToit", (x, 0, ZT), k=1 - 2 * i)

# --- ailerons : nez (sortent sur le côté) et dérives arrière (sortent vers le haut). Z local = sens de sortie, X = avant
g = []
prisme([(-52, y, -30) for y in (-3.5, 3.5)] + [(48, y, -30) for y in (-1.5, 1.5)], [(-58, y, 44) for y in (-2.2, 2.2)] + [(-8, y, 44) for y in (-1, 1)], "primaire", group=g)
prisme([(-58, y, 44) for y in (-2.6, 2.6)] + [(-6, y, 44) for y in (-1.6, 1.6)], [(-60, y, 51) for y in (-2.2, 2.2)] + [(-14, y, 51) for y in (-1.2, 1.2)], "acier", group=g)
box((5, 5, 58), (-57, 0, 10), "lumiere_vive", 0.5, rot=(0, .06, 0), group=g)
piece("Aileron", g)
for s in (-1, 1):
    q = point(596, 6, .12); pose_("Aileron", "caisse", "Aileron", (596, s * (q[0] - 52), q[1] - 22), z=(0, s * .92, .39), k=58); 
    surf("epaule", 536, 652, "acier", .02, .14, off=.8, ep=1.8, cotes=(s,))
    q = point(-690, 8, .5); pose_("Aileron", "caisse", "Aileron", (-690, s * q[0], q[1] - 50), z=(0, s * .30, .954), k=56)
    surf("toit", -752, -634, "acier", .38, .62, off=.6, ep=1.8, cotes=(s,))

# --- barres de charge de l'épine dorsale
g = []; box((40, 44, 5), (0, 0, 0), "lumiere_vive", 0.5, group=g); piece("Barre", g)
NB = 12
for k in range(NB): pose_("Barre", "caisse", "Barre", (-270 + 51.5 * k, 0, ZT + 5.5), k=k / (NB - 1))

# --- bogie magnétique (origine : axe du bogie au sol des rails, x = 389)
# 25/12 (tktoma : « animation saccadée + clip de texture sur les roues, les retravailler ») : le haut des roues, inclinées de 30°, entrait dans le
# flanc et dans les bras. Flanc découpé en passages de roue, bras de suspension à l'extérieur, garde-roue. Contrôle : PF_ROUES=1 (aucun contact).
from shapely.geometry import Polygon
c30, s30 = math.cos(math.radians(30)), math.sin(math.radians(30))
DXR, YR, ZR, RR = 164.5, 205.0, 97.0, 74.0                    # place des roues du jeu (os), rayon
def rep(x0, s, x, u, h): return Vector((x0 + x, s * (YR + s30 * u + c30 * h), ZR + c30 * u - s30 * h))   # repère d'une roue : x le long du train, u vers le haut dans son plan, h vers l'extérieur
def solide(A_, B_, cel, g, nom="solide"):                     # deux contours semblables reliés (concaves permis)
    bm = bmesh.new(); a = [bm.verts.new(v) for v in A_]; b = [bm.verts.new(v) for v in B_]; n = len(a); bm.faces.new(a); bm.faces.new(b)
    for i in range(n): bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new(nom, me); C.sc.collection.objects.link(o); C.finish(o, cel, 0, g); return o
g = []
box((120, 330, 46), (0, 0, 186), "acier", 5, group=g); cyl(62, 36, (0, 0, 222), "gris", 4, verts=32, group=g); cyl(50, 14, (0, 0, 240), "chrome", 1, verts=32, group=g); cyl(66, 7, (0, 0, 214), "lumiere_vive", 0.5, verts=32, group=g)
arche = [(DXR + 84 * math.cos(math.radians(w)), 88 + 84 * math.sin(math.radians(w))) for w in range(30, 151, 10)]           # passage de roue
demi = [(240, 224), (260, 212), (264, 176), (252, 138)] + arche + [(78, 110)]
flanc = Polygon(demi + [(-x, z) for x, z in reversed(demi)])
def contour_(d): q = flanc.buffer(-d, join_style=2, mitre_limit=2).simplify(.4); return list(q.exterior.coords)[:-1]
for s in (-1, 1):
    for d0, d1, y0, y1, cel in ((0, 1.2, 252, 266, "secondaire"), (6, 9, 266.2, 274, "gris")):
        a_ = contour_(d0); b_ = [Vector((x, 0, z)) for x, z in contour_(d1)]
        # même nombre de points des deux côtés : on ramène le deuxième contour sur le premier, point par point
        ext = Polygon(contour_(d1)).exterior; from shapely.geometry import Point
        b_ = [ext.interpolate(ext.project(Point(p))) for p in a_]
        solide([(x, s * y0, z) for x, z in a_], [(q.x, s * y1, q.y) for q in b_], cel, g, "carter")
    box((300, 4, 9), (0, s * 276, 203), "lumiere_vive", 0.5, group=g); box((330, 5, 15), (0, s * 275, 203), "acier", 0.5, group=g)
    for e in (-1, 1):
        x0 = e * DXR
        # bras de suspension : du pivot, sous le milieu du flanc, au moyeu ; il longe la roue par l'extérieur (h = 25 à 35, la roue s'arrête à 20)
        P0, P1 = (-e * 98, 30), (0, 0)
        d = Vector((P1[0] - P0[0], P1[1] - P0[1])); d.normalize(); q = Vector((-d.y, d.x))
        def bout(P, l, h): return rep(x0, s, P[0] + q.x * l, P[1] + q.y * l, h)
        A_ = [bout(P0, 15, 25), bout(P1, 11, 25), bout(P1, -11, 25), bout(P0, -15, 25)]; B_ = [bout(P0, 11, 35), bout(P1, 8, 35), bout(P1, -8, 35), bout(P0, -11, 35)]
        solide(A_, B_, "gris", g, "bras")
        rot_n = (math.radians(-120 if s > 0 else 120), 0, 0)  # axe Z du cylindre le long de l'axe de la roue
        for r_, h0, h1, cel in ((19, 24, 37, "primaire"), (11, 37, 41, "chrome")): cyl(r_, h1 - h0, tuple(rep(x0, s, 0, 0, (h0 + h1) / 2)), cel, 1.2, rot=rot_n, verts=24, group=g)
        xp = x0 - e * 98
        cyl(19, 34, (xp, s * 251, 111), "acier", 1.5, rot=RY, verts=24, group=g)                       # pivot du bras, tenu par le flanc
        cyl(15, 8, (xp, s * 276, 128), "primaire", 1.5, rot=RY, verts=24, group=g); cyl(8, 12, (xp, s * 276, 128), "chrome", 0.8, rot=RY, verts=16, group=g)
        # garde-roue : coque fine autour du haut de la roue, tenue par une patte sous le flanc
        n_ = 12; an = [math.radians(38 + 104 * k / n_) for k in range(n_ + 1)]
        coupe = ((79, -15), (79, 13), (82, 13), (82, -15))
        bm = bmesh.new(); rg = [[bm.verts.new(rep(x0, s, r * math.cos(a), r * math.sin(a), h)) for r, h in coupe] for a in an]
        for k in range(n_):
            for m_ in range(4): bm.faces.new((rg[k][m_], rg[k][(m_ + 1) % 4], rg[k + 1][(m_ + 1) % 4], rg[k + 1][m_]))
        bm.faces.new(rg[0]); bm.faces.new(rg[-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new("garde"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap"); o = bpy.data.objects.new("garde", me); C.sc.collection.objects.link(o); C.finish(o, "secondaire", 0, g)
        box((34, 26, 24), (x0, s * 239, 186), "acier", 2, group=g)
        tube((x0 * .62, s * 236, 196), (x0 * .30, s * 200, 118), 9, "chrome", verts=12, group=g)
    box((40, 70, 40), (0, s * 226, 186), "acier", 3, group=g)
    # patin de sustentation : longue semelle lumineuse au-dessus du rail, tenue par 2 vérins
    box((166, 46, 30), (0, s * 186, 62), "gris", 4, group=g); box((150, 34, 6), (0, s * 186, 45), "lumiere_vive", 0.5, group=g); box((112, 30, 18), (0, s * 186, 84), "primaire", 4, group=g)
    for x in (-42, 42): tube((x, s * 186, 88), (x, s * 178, 170), 8, "chrome", verts=12, group=g); cyl(13, 40, (x, s * 179, 150), "acier", 0.5, verts=14, group=g)
    decal((96, 13), (0, s * 274.8, 182), HAZARD, "+Y" if s > 0 else "-Y", group=g)
piece("Bogie", g)
pose_("Bogie", "wheelbase_front", "Os", (389, 0, 0)); pose_("Bogie", "wheelbase_back", "Os", (-389, 0, 0))

# --- roue (axe Z local, dehors = +Z) : disque plein tourné d'un seul tenant (aucune pièce qui se chevauche), 5 pales en virgule, anneau lumineux
# continu. Peu de détails qui tournent : à 240 km/h, 6 rayons identiques donnaient une roue qui saute (90° par image). La vitesse visible est
# plafonnée par UPFWheelSpin (PFTrainWheels.h).
def tourne(profil, cel, g, n=40):                             # surface de révolution, normale à gauche du sens (h, r) du profil
    bm = bmesh.new()
    def cercle(h, r): return [bm.verts.new((r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), h)) for k in range(n)] if r > 0 else [bm.verts.new((0, 0, h))]
    for p_, q_ in zip(profil, profil[1:]):                     # sommets à part pour chaque bande : lisse autour, arête nette entre deux bandes
        a, b = cercle(*p_), cercle(*q_)
        for k in range(n):
            k2 = (k + 1) % n
            if len(b) == 1: bm.faces.new((a[k], a[k2], b[0]))
            elif len(a) == 1: bm.faces.new((a[0], b[k2], b[k]))
            else: bm.faces.new((a[k], a[k2], b[k2], b[k]))
    for f_ in bm.faces: f_.smooth = True
    me = bpy.data.meshes.new("tourne"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap"); o = bpy.data.objects.new("tourne", me); C.sc.collection.objects.link(o)
    C.finish(o, cel, 0, g); return o
g = []
tourne([(-16, 63), (-16, 70), (-13, 74), (-5, 74)], "chrome", g); tourne([(-5, 74), (-4, 72.5), (4, 72.5), (5, 74)], "caoutchouc", g); tourne([(5, 74), (13, 74), (16, 70), (16, 64)], "chrome", g)
tourne([(16, 64), (11, 60)], "lumiere_vive", g); tourne([(11, 60), (8, 57), (10, 24)], "acier", g); tourne([(10, 24), (17, 22), (19, 19), (19, 0)], "primaire", g)
tourne([(-19, 0), (-19, 16), (-16, 20), (-9, 22)], "gris", g); tourne([(-9, 22), (-9, 36)], "acier", g); tourne([(-9, 36), (-13, 36), (-13, 55), (-9, 55)], "chrome", g); tourne([(-9, 55), (-9, 60)], "acier", g); tourne([(-9, 60), (-16, 63)], "secondaire", g)
for k in range(5):
    a0 = k * 2 * math.pi / 5; bas_, haut_ = [], []
    bord = [(r, w) for r, w in ((25, -17), (33, -8), (42, 4), (50, 15), (57.5, 25))]                                  # bord d'attaque, puis retour par le bord de fuite
    fuite = [(57.5, 46), (50, 40), (42, 33), (33, 27), (25, 23)]
    for r, w in bord + fuite: w_ = a0 + math.radians(w); bas_.append((r * math.cos(w_), r * math.sin(w_), 7.0))
    for (r, w) in [(r + (1.5 if r < 30 else -2 if r > 55 else 0), w + 2.6 * 40 / r) for r, w in bord] + [(r + (1.5 if r < 30 else -2 if r > 55 else 0), w - 2.6 * 40 / r) for r, w in fuite]:
        w_ = a0 + math.radians(w); haut_.append((r * math.cos(w_), r * math.sin(w_), 15.5))
    solide(bas_, haut_, "secondaire", g, "pale")
piece("Roue", g)
for b_, x0 in (("av", 389), ("ar", -389)):
    for dx in (-DXR, DXR):
        for s in (-1, 1): pose_("Roue", "wheelbase_front" if b_ == "av" else "wheelbase_back", "Roue", (x0 + dx, s * YR, ZR), z=(0, s * c30, -s30))

# --- attelage magnétique (origine x = 681, sort vers +X)
g = []
box((96, 44, 34), (48, 0, 238), "acier", 3, group=g); box((60, 56, 22), (40, 0, 238), "secondaire", 3, group=g); cyl(24, 12, (102, 0, 238), "primaire", 2.5, rot=RX, verts=24, group=g)
cyl(28, 16, (116, 0, 238), "chrome", 2, rot=RX, verts=28, group=g); lathe([(124, 24), (132, 22), (132, 12)], 28, "acier", g, axe="X"); lathe([(132, 12), (124, 10)], 28, "acier", g, interieur=True, axe="X"); cyl(11, 6, (124, 0, 238), "lumiere_vive", 0.5, rot=RX, verts=18, group=g)
for o in g[-3:-1]: o.data.transform(Matrix.Translation((0, 0, 238)))
for s in (-1, 1): tube((4, s * 26, 226), (92, s * 26, 226), 5, "caoutchouc", verts=10, group=g)
piece("Attelage", g)
pose_("Attelage", "connector_front", "Os", (681, 0, 0)); pose_("Attelage", "connector_back", "Os", (-681, 0, 0), x=(-1, 0, 0))

# ================================================================= assemblage, export
bpy.context.view_layer.update()
def matrice(p, ouvert=0.0):
    z = p["z"]; x = (p["x"] - z * p["x"].dot(z)).normalized(); y = z.cross(x); M = Matrix((x, y, z)).transposed().to_4x4(); M.translation = p["pos"]
    r = p["role"]
    if r == "Volet": M = M @ Matrix.Rotation(ouvert * math.radians(58), 4, "Y")
    if r in ("Moteur", "Turbine"): M.translation += Vector((0, p["k"] * 13 * ouvert, 0))
    if r == "Aileron": M.translation += z * p["k"] * ouvert
    return M


noms_du_jeu()
for grp in [P] + list(PIECES_.values()):
    for _ in range(4):
        if not pf_allege.anti_scintille([o for o in grp if o.type == "MESH"])[0]: break
corps = join(P, "SM_" + NOM); corps.data.transform(corps.matrix_world); corps.matrix_world = Matrix.Identity(4)
objs = {}
for n, g in PIECES_.items():
    o = join(g, "SM_%s_%s" % (NOM, n)); o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4); objs[n] = o
# pas de pf_allege.retire_cachees ici : il enlevait le fond d'une baie de moteurs (trou visible en jeu)
OUV = float(os.environ.get("PF_OUVERT", 0)); copies = []
for p in POSES:
    c = objs[p["piece"]].copy(); C.sc.collection.objects.link(c); c.matrix_world = matrice(p, OUV if p["role"] != "Os" else 0); copies.append(c)
bpy.context.view_layer.update()
print("TRIANGLES", {n: sum(len(q.vertices) - 2 for q in o.data.polygons) for n, o in [("Caisse", corps)] + list(objs.items())})
if not os.environ.get("PF_SANS_EXPORT"):
    os.makedirs(OUT, exist_ok=True)
    export([corps], os.path.join(OUT, "SM_%s_Caisse.fbx" % NOM))
    for n, o in objs.items(): export([o], os.path.join(OUT, o.name + ".fbx"))
    ts = []
    for o in [corps] + copies:
        d = o.copy(); d.data = o.data.copy(); C.sc.collection.objects.link(d); ts.append(d)
    bpy.context.view_layer.update()
    for d in ts: d.data.transform(d.matrix_world); d.matrix_world = Matrix.Identity(4)
    corps.name = "corps"; corps.data.name = "corps"; tt = join(ts, "SM_" + NOM); bilan(tt); export([tt], os.path.join(OUT, tt.name + ".fbx")); bpy.data.objects.remove(tt, do_unlink=True)
    ue = lambda v: [round(v[0], 3), round(-v[1], 3), round(v[2], 3)]
    json.dump([dict(piece=p["piece"], os=p["os"], role=p["role"], pos=ue(p["pos"]), x=ue(p["x"]), z=ue(p["z"]), k=p["k"]) for p in POSES], open(os.path.join(OUT, "pieces.json"), "w"), indent=0)
for o in objs.values(): o.hide_render = True
bilan(corps)
if os.environ.get("PF_ROUES"):                               # contrôle : chaque roue tourne d'un demi-secteur, aucun contact avec son bogie
    from mathutils.bvhtree import BVHTree
    def arbre(o, mat): return BVHTree.FromPolygons([mat @ v.co for v in o.data.vertices], [tuple(q.vertices) for q in o.data.polygons])
    bog = arbre(objs["Bogie"], Matrix.Translation((389, 0, 0))); pire = 1e9
    for p in POSES:
        if p["piece"] != "Roue" or p["pos"].x < 0: continue
        nb = 0
        for k in range(12):
            m = matrice(p) @ Matrix.Rotation(math.radians(6 * k), 4, "Z"); nb += len(bog.overlap(arbre(objs["Roue"], m)))
            for v in objs["Roue"].data.vertices: pire = min(pire, bog.find_nearest(m @ v.co)[3])
        print("ROUE", tuple(round(c, 1) for c in p["pos"]), "contacts :", nb)
    print("ROUE jeu minimal : %.1f cm" % pire)
if os.environ.get("PF_ENVERS"):                               # contrôle : rayons tirés de partout ; une face vue de dos est invisible en jeu, donc un trou
    from mathutils.bvhtree import BVHTree
    import random
    V, F, NO = [], [], []
    for o in [corps] + copies:
        n0 = len(V); V += [o.matrix_world @ v.co for v in o.data.vertices]; F += [tuple(n0 + i for i in q.vertices) for q in o.data.polygons]; NO += [o.name.replace("SM_LocomotiveMk2", "") + " " + str(tuple(round(c, 1) for c in (o.matrix_world.to_3x3() @ q.normal))) for q in o.data.polygons]
    T = BVHTree.FromPolygons(V, F); random.seed(1); vus = {}; tot = 0
    for _ in range(400000):
        a = random.uniform(0, 2 * math.pi); h = random.uniform(-.35, .97); q = math.sqrt(max(0, 1 - h * h)); d0 = Vector((q * math.cos(a), q * math.sin(a), h))
        c = Vector((random.uniform(-800, 800), random.uniform(-280, 280), random.uniform(20, 640))); w = c + d0 * 2500
        l, nn, i, _d = T.ray_cast(w, -d0)
        if l is None: continue
        tot += 1
        if nn.dot(-d0) > 0.02: k = (NO[i], round(l.x / 60) * 60, round(l.y / 60) * 60, round(l.z / 60) * 60); vus[k] = vus.get(k, 0) + 1
    print("ENVERS", sum(vus.values()), "sur", tot)
    for k, v in sorted(vus.items(), key=lambda e: -e[1])[:40]: print("  ", k, v)
if os.environ.get("PF_JEU"):                                  # rendu comme en jeu : les faces vues de dos disparaissent (2 : elles sont en magenta)
    for m in bpy.data.materials:
        if not m.use_nodes: continue
        nt_ = m.node_tree; so = next((n for n in nt_.nodes if n.type == "OUTPUT_MATERIAL"), None)
        if not so or not so.inputs[0].links: continue
        src = so.inputs[0].links[0].from_socket; g_ = nt_.nodes.new("ShaderNodeNewGeometry"); t_ = nt_.nodes.new("ShaderNodeEmission" if os.environ["PF_JEU"] == "2" else "ShaderNodeBsdfTransparent")
        if os.environ["PF_JEU"] == "2": t_.inputs[0].default_value = (1, 0, 1, 1); t_.inputs[1].default_value = 4
        x_ = nt_.nodes.new("ShaderNodeMixShader")
        nt_.links.new(g_.outputs["Backfacing"], x_.inputs[0]); nt_.links.new(src, x_.inputs[1]); nt_.links.new(t_.outputs[0], x_.inputs[2]); nt_.links.new(x_.outputs[0], so.inputs[0])
if not os.environ.get("PF_SANS_RENDU") and not os.environ.get("PF_ICONE"):
    if os.environ.get("PF_RAIL"):
        for s in (-1, 1): box((4000, 60, 46), (0, s * 130, 23), "acier", 3, group=[])
        box((4000, 200, 30), (0, 0, 15), "gris", 3, group=[])
    V_ = [("avant", (1500, -1250, 720)), ("arriere", (-1700, -1150, 900)), ("cote", (0, -2150, 420)), ("conducteur", (-1450, 0, 1250)), ("nez", (1250, -380, 480)), ("face", (1040, 0, 330)), ("dessous", (1300, -260, 90)), ("moteurs", (-760, -900, 480)), ("bogie", (640, -820, 160)), ("dessus", (200, -500, 1700))]
    if os.environ.get("PF_VUES"): V_ = [v for v in V_ if v[0] in os.environ["PF_VUES"].split(",")]
    C.rendus(OUT, V_, target=(0, 0, 330), res=(1200, 750))
