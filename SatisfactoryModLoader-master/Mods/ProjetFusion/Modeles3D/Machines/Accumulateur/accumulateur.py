"""Accumulateur du Projet Fusion — v2 (2026-12-15), 16 × 16 m, 15 m : sphère de confinement suspendue dans un cardan
à trois anneaux entre quatre pylônes à isolateurs, couronne de huit tours de condensateurs à ailettes, tiges de
décharge à globes lumineux, batteries de refroidissement, passerelle annulaire. Raccords déplacés ; port +Y Unreal.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Accumulateur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 750
RAC = {"FGFactoryConnection": {"pos": [-800, -300, 100], "yaw": 180}, "FGFactoryConnection1": {"pos": [-800, 300, 100], "yaw": 180},
       "FGFactoryConnection2": {"pos": [800, -300, 100], "yaw": 0}, "FGFactoryConnection3": {"pos": [800, 300, 100], "yaw": 0},
       "FGPipeConnectionFactory": {"pos": [-800, 0, 175], "yaw": 180}, "FGPipeConnectionFactory1": {"pos": [800, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -800, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=150)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
B = 360.0
# 22/12 (tktoma : « essaye d'enlever le bloc uni ») : étage technique ouvert, même encombrement
socle_ouvert(D, D, Z0, B, RAC, PORT, retrait=110, pas=280, graine=2)
box((2 * D + 10, 2 * D + 10, 14), (0, 0, B + 7), "acier", 3)
# sphère de confinement + cardan à trois anneaux
ZS, RS = B + 620, 300.0
lathe([(B, 380), (B + 80, 300), (B + 90, 200)], 48, "gris", axe="Z", lisse=False)
# 16/12 14:26 (tktoma) : CARDAN ANIMÉ. Anneau 2 (tourne autour de d2, tenu par l'anneau 3 fixe) → anneau 1 (accroché à
# l'anneau 2, tourne autour de Z) → sphère (accrochée à l'anneau 1, tourne autour de X). Maillages à part (gyro), vitesse selon
# la courbe de puissance de l'accélérateur au fil du cycle ; à l'arrêt ils finissent leur tour et s'arrêtent au repos.
d2 = Vector((-math.sin(math.pi / 4), math.cos(math.pi / 4), 0))                    # axe horizontal de l'anneau 2
g = []
tore(RS + 140, 24, (0, 0, ZS), "primaire", rot=(0, math.pi / 2, math.pi / 4), segs=(56, 8), group=g)
for s_ in (-1, 1):
    poutre((0, 0, ZS + s_ * (RS + 80)), (0, 0, ZS + s_ * (RS + 150)), 26, "chrome", group=g)  # anneau 1 ↔ anneau 2 (axe Z)
gyro("Anneau2", g, (0, 0, ZS), tuple(d2), 0.20)
g = []
tore(RS + 90, 24, (0, 0, ZS), "primaire", rot=(math.pi / 2, 0, 0), segs=(56, 8), group=g)
for s_ in (-1, 1):
    poutre((s_ * (RS - 10), 0, ZS), (s_ * (RS + 90), 0, ZS), 26, "chrome", group=g)          # sphère ↔ anneau 1 (axe X)
gyro("Anneau1", g, (0, 0, ZS), (0, 0, 1), 0.35, parent="Anneau2")
g = []
sphere(RS, (0, 0, ZS), "secondaire", segs=(48, 24), group=g)
tore(RS + 8, 16, (0, 0, ZS), "chrome", segs=(56, 8), group=g)
for k in range(8):
    a = 2 * math.pi * k / 8
    # 22/12 : capteurs de champ (bride boulonnée, verre sombre, petit voyant) à la place des hublots jaunes « jouet »
    el = math.radians(22); d_ = Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el))); q_ = (0, math.radians(68), a); s_c = Vector((0, 0, ZS))
    cyl(44, 16, tuple(s_c + d_ * (RS + 2)), "acier", 1.5, rot=q_, verts=18, group=g); cyl(30, 16, tuple(s_c + d_ * (RS + 8)), "chrome", 1, rot=q_, verts=18, group=g); cyl(22, 16, tuple(s_c + d_ * (RS + 10)), "caoutchouc", 0, rot=q_, verts=16, group=g)
    t_ = Vector((-math.sin(a), math.cos(a), 0)); u_ = d_.cross(t_)
    for j in range(6): b_ = math.pi / 3 * j; cyl(3.5, 5, tuple(s_c + d_ * (RS + 12) + (t_ * math.cos(b_) + u_ * math.sin(b_)) * 37), "chrome", 0, rot=q_, verts=6, group=g)
    box((8, 8, 16), tuple(s_c + d_ * (RS + 13) + u_ * -30), "lumiere", 0, rot=q_, group=g)
for k in range(12):                                                                # tôles rivetées : joints de la sphère
    a = 2 * math.pi * k / 12 + .13
    for z_ in (-1, 1):
        for e0, e1 in ((16, 40), (40, 64)):
            p0, p1 = [Vector((math.cos(a) * math.cos(math.radians(e)), math.sin(a) * math.cos(math.radians(e)), z_ * math.sin(math.radians(e)))) * (RS + 1) + Vector((0, 0, ZS)) for e in (e0, e1)]
            poutre(p0, p1, 5, "acier", 0, group=g)
gyro("Sphere", g, (0, 0, ZS), (1, 0, 0), 0.6, parent="Anneau1")
# anneau 3 fixe, tenu par les bras des pylônes, et ses pivots vers l'anneau 2 (axe d2)
tore(RS + 190, 26, (0, 0, ZS), "primaire", segs=(56, 8))
for s_ in (-1, 1):
    a_ = d2 * s_ * (RS + 130); b_ = d2 * s_ * (RS + 200)
    poutre((a_.x, a_.y, ZS), (b_.x, b_.y, ZS), 26, "chrome")                        # anneau 2 ↔ anneau 3
# quatre pylônes à isolateurs, bras vers l'anneau extérieur
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * 560, sy * 560
        box((90, 90, ZS + 260 - B), (x, y, (ZS + 260 + B) / 2), "gris", 4)
        box((110, 110, 30), (x, y, ZS + 270), "acier", 2)
        isolateur((x, y, ZS + 285), 7, 26)
        tg = Vector((-sy, sx, 0)).normalized()                                     # côté du pylône (perpendiculaire au rayon)
        for s_ in (-1, 1):                                                         # 2 arcs le long de l'isolateur, branché
            arc((x, y, ZS + 285 + 116), (x + s_ * 50 * tg.x, y + s_ * 50 * tg.y, ZS + 287), alim=True)
        a = math.atan2(y, x)
        poutre((x, y, ZS), ((RS + 200) * math.cos(a), (RS + 200) * math.sin(a), ZS), 50, "acier", 2)
        lumiere((x - sx * 48, y, B + 300), 0 if sx > 0 else 180)
        # 22/12 : câbles haute tension (pylône → bras → socle), colliers, embase boulonnée
        ux, uy = -math.cos(a), -math.sin(a)
        for s_ in (-1, 1):
            o_ = tg * s_ * 30
            cable([(x + ux * 56 + o_.x, y + uy * 56 + o_.y, B + 14), (x + ux * 58 + o_.x, y + uy * 58 + o_.y, B + 260), (x + ux * 70 + o_.x * .8, y + uy * 70 + o_.y * .8, ZS - 60), (x + ux * 130 + o_.x * .6, y + uy * 130 + o_.y * .6, ZS - 34), ((RS + 215) * math.cos(a) + o_.x * .5, (RS + 215) * math.sin(a) + o_.y * .5, ZS - 18)], 9)
        for z_ in (B + 120, B + 420): box((112, 112, 14), (x, y, z_), "primaire", 1.5)
        box((150, 150, 18), (x, y, B + 22), "acier", 2)
        for bx in (-58, 58):
            for by in (-58, 58): cyl(8, 14, (x + bx, y + by, B + 36), "chrome", 0, verts=6)
# chemins de câbles et marquage au sol du pont
for s_ in (-1, 1):
    box((24, 900, 12), (s_ * 690, 0, B + 20), "gris", 1); [tube((s_ * (684 + 5 * j), -450, B + 29), (s_ * (684 + 5 * j), 450, B + 29), 3.4, "caoutchouc", 6, 0) for j in (0, 1, 2)]
habille_boite((190, 120, 230), (610, -400, B + 129), "+X", graine=3); habille_boite((190, 120, 230), (-610, 400, B + 129), "-X", graine=4)
# couronne de condensateurs (8 tours à ailettes) et tiges de décharge
for k in range(8):
    a = 2 * math.pi * k / 8 + math.pi / 8
    x, y = 640 * math.cos(a), 640 * math.sin(a)
    if abs(x) > 600 and abs(y) < 200: continue
    cyl(55, 280, (x * 0.82, y * 0.82, B + 150), "gris", 2, verts=20)
    for z in range(int(B + 40), int(B + 280), 30):
        cyl(66, 6, (x * 0.82, y * 0.82, z), "acier", 0, verts=20)
    isolateur((x * 0.82, y * 0.82, B + 290), 4, 18)
    # tige de décharge télescopique (16/12) : charnière sur l'isolateur ; posée sur la sphère à l'arrêt, rentrée puis
    # redressée à la verticale quand la machine produit (hors de portée des anneaux qui tournent)
    sphere(14, (x * 0.82, y * 0.82, B + 360), "acier", segs=(12, 6))
    bras((x * 0.82, y * 0.82, B + 360), (x * 0.5, y * 0.5, B + 565))
    tg = Vector((-math.sin(a), math.cos(a), 0))
    arc((x * 0.82, y * 0.82, B + 352), (x * 0.82 + 52 * tg.x, y * 0.82 + 52 * tg.y, B + 292), alim=True)   # arc vers le rebord
# passerelle annulaire autour de la sphère
# (16/12) 1,50 m de large (avant 1,00 m) ; l'échelle arrive contre le bord extérieur (avant : elle traversait le plancher)
R_IN, R_OUT = RS + 230, RS + 380
anneau_z(0, 0, B + 400, 8, R_IN, R_OUT, 48, "acier")
rambarde([((R_OUT - 5) * math.cos(2 * math.pi * k / 24), (R_OUT - 5) * math.sin(2 * math.pi * k / 24), B + 404) for k in range(25)], pas=200)
for k in range(8):
    a = math.pi / 4 * k + math.pi / 8
    box((30, 30, 400), ((R_IN + R_OUT) / 2 * math.cos(a), (R_IN + R_OUT) / 2 * math.sin(a), B + 200), "acier", 1)
echelle(0, -R_OUT - 4, B + 14, B + 400, 90)
# batteries de refroidissement (côté prise, Blender +Y)
box((500, 160, 260), (0, 620, B + 130), "secondaire", 4)
for k in range(10):
    box((6, 166, 220), (-225 + k * 50, 620, B + 130), "chrome", 0.3)
helice((0, 620, B + 270), 70, 7, "gris", vitesse=2)
embase_port(*PORT)
decal((190, 28), (D + 0.8, 150, B - 17), LOGO, "+X")
voyant("+X", -(D - 50), B - 64, D)

CLEAR = [[-800, -800, 0], [800, 800, 1500]]
fiche_bp(OUT, NOM, "Cube", ["Sphere"], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, B - Z0 + 14), (0, 0, (B + Z0 + 14) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((2 * RS + 450, 2 * RS + 450, 2 * RS + 450), (0, 0, ZS)), ((1240, 1240, ZS + 300 - B), (0, 0, (ZS + 300 + B) / 2))],
      OUT, [("vue_avant", (2700, -2400, 2200)), ("vue_arriere", (-2500, 2600, 2100))], cible=(0, 0, 750), port=PORT)
print("FINI")
