"""Modules de foreuse et d'extracteur du Projet Fusion — v3 (2026-12-22, revue : « boîte orange avec trois formes dessus » → refaits).
6 × 6 m (Mk3 de foreuse 9 × 6 m). Le côté -Y Blender touche la foreuse, les sorties sont à l'opposé.
  Mk1 foreuse : goulotte qui vient de la foreuse → tamis vibrant à découvert → bloc de sortie ; ballon de gaz.
  Mk2 foreuse : deux étages de tamis et une tête laser qui balaie le minerai sous un portique.
  Mk3 foreuse : grande colonne laser au centre (cage, bobines, optique tournante), un tamis de chaque côté.
  Extracteurs : vraie pompe à pistons (volant d'inertie, bielles, clapets, vase d'expansion raccordé) ; Mk2 = deux pompes en opposition.
Raccords, encombrement et hauteur inchangés. Lancement : python3 modules.py -- <sortie> <Nom>
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = sys.argv[sys.argv.index("--") + 2]
OUT = debut(sys.argv[sys.argv.index("--") + 1])
P = C.body_parts
SPEC = {
    "ModuleForeuse": dict(dx=250, dy=250, mk=1, foreuse=True, corr={
        "FGFactoryConnection": {"pos": [300, 0, 100], "yaw": 0}, "FGPipeConnectionFactory": {"pos": [0, -300, 175], "yaw": -90}}),
    "ModuleForeuseMk2": dict(dx=250, dy=250, mk=2, foreuse=True, corr={
        "FGFactoryConnection1": {"pos": [150, -300, 100], "yaw": -90}, "FGFactoryConnection": {"pos": [-150, -300, 100], "yaw": -90},
        "FGPipeConnectionFactory": {"pos": [300, 0, 175], "yaw": 0}}),
    "ModuleForeuseMk3": dict(dx=400, dy=250, mk=3, foreuse=True, corr={
        "FGFactoryConnection1": {"pos": [-250, -300, 100], "yaw": -90}, "FGFactoryConnection": {"pos": [0, -300, 100], "yaw": -90},
        "FGFactoryConnection2": {"pos": [250, -300, 100], "yaw": -90}, "FGPipeConnectionFactory": {"pos": [450, 0, 175], "yaw": 0}}),
    "ModuleExtracteurMk1": dict(dx=250, dy=250, mk=1, foreuse=False, corr={
        "FGPipeConnectionFactory": {"pos": [0, -300, 175], "yaw": -90}}),
    "ModuleExtracteurMk2": dict(dx=250, dy=250, mk=2, foreuse=False, corr={
        "FGPipeConnectionFactory1": {"pos": [150, -300, 175], "yaw": -90}, "FGPipeConnectionFactory": {"pos": [-150, -300, 175], "yaw": -90}}),
}[NOM]
DX, DY, MK = SPEC["dx"], SPEC["dy"], SPEC["mk"]

pieds(DX + 25, DY + 25, pas=130)
Z0 = dalle(DX + 35, DY + 35)
raccords(NOM, SPEC["corr"])
H1 = 300.0                                             # hauteur du bloc de sortie
F = Z0                                                 # dessus de la dalle
SORTIES = [r for r in SPEC["corr"].values()]


def pente(x0, x1, ya, za, yb, zb, ep, cell, bev=1.0, group=None):
    """Plaque inclinée (dessus d'une goulotte, lit de tamis) entre (ya, za) et (yb, zb)."""
    L = math.hypot(yb - ya, zb - za)
    return box((x1 - x0, L, ep), ((x0 + x1) / 2, (ya + yb) / 2, (za + zb) / 2), cell, bev, rot=(math.atan2(zb - za, yb - ya), 0, 0), group=group)


def profil(x0, x1, pts, cell, group=None):
    """Prisme : profil (y, z) extrudé de x0 à x1."""
    o = plaque([(y, z) for y, z in pts], 0, x1 - x0, cell, group=[])
    o.data.transform(Matrix.Translation((x0, 0, 0)) @ Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))); C.uv_into_cell(o, cell)
    (P if group is None else group).append(o); return o


def bloc_sortie(y0=60.0):
    """Carter de sortie au dos plat (raccords), dessus biseauté, nervures, trappe, voyants : bleu ardoise, l'orange en accent."""
    profil(-DX, DX, [(DY, F), (DY, H1 - 60), (DY - 60, H1), (y0 + 30, H1), (y0, H1 - 40), (y0, F)], "secondaire")
    for x in [-DX + 12 + k * (2 * DX - 24) / (3 * (2 if MK < 3 else 3)) for k in range(3 * (2 if MK < 3 else 3) + 1)]:
        if any(abs(r["pos"][0] - x) < 105 and r["yaw"] == -90 for r in SORTIES): continue
        box((12, 8, H1 - 80 - F), (x, DY + 2, (H1 - 80 + F) / 2), "acier", 1)
    box((2 * DX + 6, 16, 18), (0, DY - 6, H1 - 62), "primaire", 1.5); box((2 * DX + 8, DY - y0 + 8, 16), (0, (DY + y0) / 2, F + 8), "acier", 1.5)
    for s in (-1, 1):                              # flancs : grille et armoire
        ouv = any(r["yaw"] == (0 if s > 0 else 180) for r in SORTIES)
        if not ouv: grille((s * (DX + 1), (DY + y0) / 2, 165), DY - y0 - 50, 130, "+X" if s > 0 else "-X", n=6, cell="acier")
    # dessus : deux trappes boulonnées, gaine de câbles, évent
    for x in (-DX * .5, DX * .5):
        box((110, 84, 7), (x, (DY + y0) / 2 - 8, H1 + 3), "gris", 1.5); box((70, 6, 8), (x, (DY + y0) / 2 - 8, H1 + 9), "acier", 1)
        for a in (-46, 46):
            for b in (-33, 33): cyl(4, 5, (x + a, (DY + y0) / 2 - 8 + b, H1 + 8), "chrome", 0, verts=6)
    tuyauterie([(-DX + 30, y0 + 44, H1 + 9), (DX - 30, y0 + 44, H1 + 9)], 6, "caoutchouc", verts=8)
    cyl(15, 26, (0, (DY + y0) / 2, H1 + 12), "acier", 1, verts=14); cyl(22, 7, (0, (DY + y0) / 2, H1 + 28), "gris", 1, verts=14)
    for x in (-DX + 40, DX - 40):                  # face des sorties : voyants et poignée là où il n'y a pas de raccord
        if not any(abs(r_["pos"][0] - x) < 125 and r_["yaw"] == -90 for r_ in SORTIES):
            box((52, 5, 70), (x, DY + 2, 150), "gris", 1); [box((10, 4, 7), (x - 16 + q * 16, DY + 6, 172), "lumiere", 0) for q in range(3)]; box((34, 4, 22), (x, DY + 5, 140), "caoutchouc", 0)
    if any(r["yaw"] == 0 for r in SORTIES):        # sortie sur le flanc +X : panneau jusqu'à la foreuse
        box((40, 2 * DY - 130, H1 - 60 - F), (DX - 20, -20, (H1 - 60 + F) / 2), "gris", 2); box((44, 2 * DY - 126, 14), (DX - 20, -20, H1 - 64), "primaire", 1.5)


def chassis():
    """Longerons, poteaux et contreventements : on voit à travers, comme la foreuse du jeu."""
    for s in (-1, 1):
        box((26, 2 * DY - 20, 26), (s * (DX - 13), 0, F + 13), "acier", 2)
        for y, h in ((-DY + 16, 420), (40, 420)): box((26, 26, h - F), (s * (DX - 13), y, (h + F) / 2), "acier", 2); box((32, 32, 20), (s * (DX - 13), y, 250), "primaire", 1.5)
        box((22, 2 * DY - 190, 24), (s * (DX - 13), -92, 420), "primaire", 2)
        if not (s > 0 and any(r["yaw"] == 0 for r in SORTIES)): poutre((s * (DX - 13), -DY + 24, F + 30), (s * (DX - 13), 34, 405), 10, "acier", 0)
    for y in (-DY + 16, 40): box((2 * DX - 40, 22, 24), (0, y, 420), "primaire", 2)
    box((2 * DX - 60, 2 * DY - 80, 6), (0, -20, F + 3), "caoutchouc", 0)


def tamis(x0, x1, nom, ya=-150, za=330, yb=70, zb=215, freq=3.2, phase=0.0):
    """Tamis vibrant : cadre orange, toile, minerai dessus, sur quatre ressorts ; tremble de quelques centimètres (animé)."""
    import random
    rnd = random.Random(len(nom) + int(x0)); g = []; cx, cy, cz = (x0 + x1) / 2, (ya + yb) / 2, (za + zb) / 2; a = math.atan2(zb - za, yb - ya); L = math.hypot(yb - ya, zb - za); W = x1 - x0
    R = lambda p: tuple(Matrix.Rotation(a, 3, "X") @ Vector(p)); q = (a, 0, 0)
    box((W, L, 5), R((0, 0, 0)), "caoutchouc", 0, rot=q, group=g)
    for k in range(int(L // 22)): box((W - 10, 4, 4), R((0, -L / 2 + 14 + k * 22, 4)), "chrome", 0, rot=q, group=g)
    for s in (-1, 1): box((9, L + 12, 34), R((s * W / 2, 0, 8)), "primaire", 1.5, rot=q, group=g)
    box((W, 9, 26), R((0, -L / 2, 6)), "primaire", 1, rot=q, group=g)
    for k in range(int(W * L / 1500)):             # minerai : gros en haut, trié et fin en bas
        t = rnd.random(); e = 23 - 12 * t + rnd.uniform(-4, 4); p = R(((rnd.random() - .5) * (W - 40), -L / 2 + 16 + t * (L - 30), 8 + e * .35))
        box((e, e * rnd.uniform(.7, 1), e * rnd.uniform(.6, .9)), p, rnd.choice(("composite", "composite", "gris", "acier")), 0, rot=tuple(rnd.uniform(0, 3) for _ in range(3)), group=g)
    cyl(17, W * .5, R((0, -L / 2 + 30, -26)), "secondaire", 1, rot=(0, math.pi / 2, 0), verts=14, group=g)      # moteur à balourd
    va_et_vient(nom, g, (cx, cy, cz), (0, -math.sin(a) * .6 + .5, 1), 5.0, freq, phase)
    for s in (-1, 1):                              # ressorts et supports fixes
        for y, z in ((ya + 26, za - 40), (yb - 26, zb - 28)):
            for j in range(4): tore(9, 2.4, (cx + s * (W / 2 - 2), y, z - 4 - j * 6), "chrome", segs=(12, 5))
            box((22, 22, z - 23 - F), (cx + s * (W / 2 - 2), y, (z - 23 + F) / 2), "acier", 1)


def goulotte(x0, x1, zh=460):
    """Conduit qui sort de la foreuse (-Y Blender) et verse sur le tamis."""
    profil(x0, x1, [(-DY - 8, zh), (-DY - 8, zh - 90), (-160, zh - 118), (-125, zh - 90), (-150, zh - 20), (-190, zh)], "gris")
    for y, d in ((-DY - 2, 0), (-196, 6)): box((x1 - x0 + 16, 14, 108 - d), ((x0 + x1) / 2, y, zh - 46 - d / 2), "primaire", 1.5)
    box((x1 - x0 - 30, 6, 40), ((x0 + x1) / 2, -126, zh - 74), "caoutchouc", 0, rot=(-.35, 0, 0))              # bavette
    for s in (-1, 1): box((14, 14, zh - 120 - F), ((x0 + x1) / 2 + s * ((x1 - x0) / 2 + 2), -DY + 40, (zh - 120 + F) / 2), "acier", 1)


def ballon_gaz(x, y, h=230, r=44):
    """Ballon de gaz debout, relié au bloc de sortie."""
    cyl(r + 6, 16, (x, y, F + 8), "acier", 1, verts=20); cyl(r, h, (x, y, F + 14 + h / 2), "gris", 2, verts=20)
    lathe([(F + 14 + h, r), (F + 34 + h, r * .7), (F + 44 + h, r * .25), (F + 46 + h, .1)], 20, "gris", axe="Z").location = (x, y, 0)
    for z in (F + 60, F + h - 30): cyl(r + 3, 9, (x, y, z), "primaire", 0, verts=20)
    cyl(8, 20, (x, y, F + h + 54), "chrome", 0, verts=10)
    manometre((x, y - r - 3, F + h * .55), "-Y")


def manometre(p, f, r=13):
    u, n, *_ = ({"+X": (0, Vector((1, 0, 0))), "-X": (0, Vector((-1, 0, 0))), "+Y": (0, Vector((0, 1, 0))), "-Y": (0, Vector((0, -1, 0)))})[f]
    rot = (0, math.pi / 2, 0) if f[1] == "X" else (math.pi / 2, 0, 0); q = Vector(p)
    cyl(r, 8, tuple(q), "acier", 0, rot=rot, verts=16); cyl(r - 2.5, 1.5, tuple(q + n * 4.6), "lumiere", 0, rot=rot, verts=16)
    box((2, 2, r), tuple(q + n * 5.8 + Vector((0, 0, r * .3))), "caoutchouc", 0)


chassis(); bloc_sortie()
if SPEC["foreuse"] and MK == 1:
    goulotte(-190, 40); tamis(-200, 50, "Tamis"); ballon_gaz(140, -40, 210, 46)
    tuyauterie([(140, 0, 190), (140, 90, 190)], 11, "chrome"); box((60, 60, 50), (-75, 30, H1 - 80), "gris", 1)
    box((90, 70, 110), (150, -190, F + 61), "secondaire", 2); box((60, 3, 36), (150, -226.5, F + 86), "lumiere", 0); box((96, 76, 8), (150, -190, F + 118), "acier", 1)
    cable([(150, -160, F + 120), (120, -150, F + 170), (60, -150, 300), (-20, -150, 306)], 5)
if SPEC["foreuse"] and MK == 2:
    goulotte(-180, 180, 480)
    tamis(-190, 190, "Tamis", za=355, zb=285, yb=60, freq=4.0); tamis(-170, 170, "TamisBas", ya=-140, za=262, yb=66, zb=170, freq=4.0, phase=.5)
    # portique et tête laser qui balaie
    for s in (-1, 1): box((20, 20, 124), (s * 215, -40, 480), "acier", 1.5)
    box((460, 26, 24), (0, -40, 540), "primaire", 2); box((440, 8, 10), (0, -56, 540), "chrome", 0)
    g = []; box((64, 56, 50), (0, 0, 0), "secondaire", 2, group=g); box((72, 34, 14), (0, 0, 30), "acier", 1, group=g); cyl(15, 26, (0, 0, -34), "acier", 1, verts=16, group=g); cyl(11, 6, (0, 0, -48), "lumiere_vive", 0, verts=16, group=g)
    cyl(2.6, 116, (0, 0, -108), "lumiere_vive", 0, verts=8, group=g); [box((68, 3, 36), (0, 30 + k * 7, 0), "chrome", 0, group=g) for k in range(3)]
    va_et_vient("TeteLaser", g, (-130, -40, 498), (1, 0, 0), 260.0, 0.22)
    box((70, 60, 90), (205, -200, F + 51), "secondaire", 2); box((44, 3, 26), (205, -231.5, F + 70), "lumiere", 0)
if SPEC["foreuse"] and MK == 3:
    for s, n in ((-1, "Tamis"), (1, "TamisD")): goulotte(s * 255 - 105, s * 255 + 105, 460); tamis(s * 255 - 110, s * 255 + 110, n, freq=4.4, phase=0 if s < 0 else .5)
    # colonne laser centrale
    x, y = 0, -70
    lathe([(F, 120), (F + 40, 120), (F + 70, 84), (F + 96, 84)], 32, "acier", axe="Z", lisse=False).location = (x, y, 0); cyl(84, 4, (x, y, F + 96), "caoutchouc", 0, verts=32)
    cyl(26, 270, (x, y, F + 230), "lumiere_vive", 0, verts=20)
    for k in range(6): a = math.pi / 3 * k + .3; tube((x + 80 * math.cos(a), y + 80 * math.sin(a), F + 90), (x + 80 * math.cos(a), y + 80 * math.sin(a), F + 372), 7, "acier")
    for z in (F + 130, F + 190, F + 250, F + 310): tore(66, 11, (x, y, z), "primaire", segs=(32, 8))
    g = []
    for z in (-45, 15, 75):
        anneau_z(0, 0, z, 10, 34, 50, 24, "chrome", group=g); [box((16, 9, 14), (46 * math.cos(a), 46 * math.sin(a), z), "lumiere", 0, rot=(0, 0, a), group=g) for a in [math.pi / 2 * j + z for j in range(4)]]
    for j in range(2): a = math.pi * j; box((7, 9, 140), (46 * math.cos(a), 46 * math.sin(a), 15), "gris", 0, rot=(0, 0, a), group=g)
    rotor(g, (x, y, F + 220), "Z", vitesse=0.8)
    lathe([(F + 366, 92), (F + 400, 92), (F + 440, 60), (F + 480, 60), (F + 492, 30), (F + 492, .1)], 32, "secondaire", axe="Z", lisse=False).location = (x, y, 0); cyl(94, 12, (x, y, F + 372), "acier", 1, verts=32)
    for k in range(8): a = math.pi / 4 * k; box((40, 4, 60), (x + 78 * math.cos(a), y + 78 * math.sin(a), F + 420), "chrome", 0, rot=(0, 0, a))
    for s in (-1, 1): cable([(x + s * 58, y + 10, F + 460), (x + s * 120, y + 60, F + 420), (x + s * 135, y + 110, 340), (x + s * 120, 100, H1 - 4)], 8); box((60, 40, 24), (s * 120, 110, H1 + 8), "acier", 1)
if not SPEC["foreuse"]:
    # pompe à pistons : bâti, vilebrequin et volant tournant, pistons animés, clapets, collecteur, vase d'expansion
    XV = 0 if MK == 2 else 60                      # volant
    pompes = [(-150, 0.0), (150, 0.5)] if MK == 2 else [(-80, 0.0)]
    for i, (x, ph) in enumerate(pompes):
        box((190, 200, 70), (x, -100, F + 41), "acier", 2); box((170, 180, 90), (x, -100, F + 118), "secondaire", 4); box((176, 60, 12), (x, -100, F + 168), "primaire", 1.5)
        for k, dy in enumerate((-55, 55)):
            cyl(30, 110, (x, -100 + dy, F + 215), "gris", 2, verts=18); cyl(35, 12, (x, -100 + dy, F + 268), "acier", 1, verts=18)
            for j in range(6): b = math.pi / 3 * j; cyl(3, 6, (x + 29 * math.cos(b), -100 + dy + 29 * math.sin(b), F + 276), "chrome", 0, verts=6)
            piston((x, -100 + dy, F + 262), course=46, freq=0.8, phase=(ph + k * .5) % 1, r=11)
        for s in (-1, 1): box((16, 16, 230), (x + s * 62, -100, F + 285), "acier", 1.5)      # guides de la traverse
        box((150, 20, 20), (x, -100, F + 404), "primaire", 1.5)
        for k in range(3): grille((x - 55 + k * 55, -191, F + 118), 44, 60, "-Y", n=4, cell="acier")
        # collecteur vers la sortie, vannes
        tuyauterie([(x, -10, F + 110), (x, 30, F + 110), (x, 70, F + 110)], 24, "gris"); cyl(32, 10, (x, 6, F + 110), "acier", 1, rot=(math.pi / 2, 0, 0), verts=18)
    # moteur + volant (axe X)
    g = []; tore(88, 12, (0, 0, 0), "primaire", segs=(36, 8), group=g); cyl(20, 34, (0, 0, 0), "chrome", 1, verts=16, group=g)
    for k in range(5): a = 2 * math.pi * k / 5; poutre((14 * math.cos(a), 14 * math.sin(a), 0), (82 * math.cos(a), 82 * math.sin(a), 0), 12, "acier", 0, group=g)
    XR = 0 if MK == 2 else 62; rotor(g, (XR, -100, F + 112), "X", vitesse=0.8)
    if MK == 1:
        cyl(46, 130, (165, -100, F + 112), "gris", 2, rot=(0, math.pi / 2, 0), verts=22); [cyl(50, 6, (120 + k * 22, -100, F + 112), "acier", 0, rot=(0, math.pi / 2, 0), verts=22) for k in range(5)]
        cyl(12, 60, (85, -100, F + 112), "chrome", 0, rot=(0, math.pi / 2, 0), verts=12); box((120, 90, 60), (165, -100, F + 36), "acier", 2); box((44, 40, 24), (165, -100, F + 166), "secondaire", 1)
        XE = 160
    else:
        cyl(12, 130, (0, -100, F + 112), "chrome", 0, rot=(0, math.pi / 2, 0), verts=12); XE = 0
    # vase d'expansion : capsule bridée, raccordée au collecteur
    ye = 0 if MK == 1 else 20; r = 40 if MK == 1 else 34
    cyl(16, 60, (XE, ye, F + 150), "gris", 1, verts=14); cyl(26, 10, (XE, ye, F + 178), "acier", 1, verts=16)
    lathe([(F + 182, 20), (F + 196, r), (F + 330, r), (F + 352, r * .6), (F + 360, .1)], 24, "secondaire", axe="Z").location = (XE, ye, 0)
    for z in (F + 215, F + 310): cyl(r + 3, 8, (XE, ye, z), "primaire", 0, verts=24)
    manometre((XE, ye - r - 4, F + 262), "-Y", 15); tuyauterie([(XE, ye, F + 126), (XE, 70, F + 126)], 16, "gris"); box((40, 40, 124), (XE, ye, F + 62), "acier", 1)

lumiere((-DX - 1, -DY + 60, 380), 180)
decal((150, 22), (0, -DY + 4.4, 420), LOGO, "-Y"); decal((min(220, 2 * DX - 80), 18), (0, DY + 2.6, H1 - 62), HAZARD, "+Y")
voyant("-X", DY - 60, H1 - 130, DX)
H = H1 + 260
CLEAR = [[-DX - 50, -DY - 50, 0], [DX + 50, DY + 50, H]]
fiche_bp(OUT, NOM, "Cube", [], SPEC["corr"], CLEAR)
finir("SM_" + NOM, P, [((2 * DX, DY - 50, H1 - Z0), (0, (DY + 60) / 2, (H1 + Z0) / 2)), ((2 * DX + 60, 2 * DY + 60, Z0), (0, 0, Z0 / 2)),
                       ((2 * DX, 310, 400), (0, -95, Z0 + 200))],
      OUT, [("vue_avant", (1050, 1150, 800)), ("vue_arriere", (-1050, -1150, 800))], cible=(0, 0, 240))
print("FINI")
