"""Jonction thermique du Projet Fusion (Build_FusionneurThermique, 2026-12-14, méthode du jeu).
Les 4 ports du Blueprint ne bougent pas (parties déjà posées) : (±200, 0, 300) et (0, ±200, 300), tournés vers l'extérieur.
Origine au sol, au centre. Un pilier porte un collecteur cylindrique ; 4 bras partent vers les ports et finissent
par le même collier que les supports (ouverture r 13,5, centré sur le port) : le C++ y glisse le manchon à la
taille du câble branché (UpdateSupportSleeve, comme sur les supports).
Fichier : SM_JonctionThermique (avec des boîtes de collision UCX_).
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; ensuite : python3 ../commun/allege_fbx.py <fichier.fbx>
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
import bpy, bmesh
from mathutils import Vector

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/jonction/out")
H, PX = 300.0, 200.0                       # hauteur des ports, distance au centre
R_OUV, R_EXT, L_COL = 13.5, 18.5, 16.0     # collier identique à celui des supports
R_BRAS, R_COLL = 16.0, 46.0                # bras, collecteur
RX = (0, math.pi / 2, 0)
RY = (math.pi / 2, 0, 0)
NOM = "SM_JonctionThermique"
P = []

# ---- pied
# 22/12 (tktoma : « rendre le poteau moins massif, prends pour exemple les autres jonctions du jeu ») : mât tubulaire en deux
# tronçons sur une petite semelle à goussets, comme les supports de tuyaux du jeu (avant : pilier carré de 60 cm)
box((92, 92, 8), (0, 0, 4), "acier", 1.5, group=P)                             # semelle
for sx in (-1, 1):
    for sy in (-1, 1):
        cyl(3, 5, (sx * 37, sy * 37, 9), "chrome", 0, verts=8, group=P)       # chevilles
cyl(17, 122, (0, 0, 69), "acier", 1.0, verts=20, group=P)                      # tronçon bas z 8..130
cyl(12.5, 130, (0, 0, 190), "gris", 0.8, verts=20, group=P)                    # tronçon haut (coulisse)
cyl(20.5, 14, (0, 0, 130), "primaire", 1.0, verts=20, group=P)                 # collier de serrage
box((9, 12, 14), (23, 0, 130), "acier", 0.8, group=P); cyl(2.4, 26, (24, 0, 130), "chrome", 0, rot=RY, verts=8, group=P)
cyl(19, 5, (0, 0, 40), "primaire", 0.5, verts=20, group=P)
for k in range(4):                                                             # goussets
    a = math.pi / 2 * k + math.pi / 4; g_ = bpy.data.meshes.new("gousset"); d_ = Vector((math.cos(a), math.sin(a), 0)); n_ = Vector((-d_.y, d_.x, 0)) * 2.5
    v_ = [d_ * r_ + Vector((0, 0, z_)) + n_ * s_ for s_ in (-1, 1) for r_, z_ in ((14, 8), (46, 8), (14, 62))]
    g_.from_pydata([tuple(q) for q in v_], [], [(0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0)]); g_.uv_layers.new(name="UVMap"); g_.update()
    bm_ = bmesh.new(); bm_.from_mesh(g_); bmesh.ops.recalc_face_normals(bm_, faces=bm_.faces); bm_.to_mesh(g_); bm_.free()
    o_ = bpy.data.objects.new("gousset", g_); C.sc.collection.objects.link(o_); C.finish(o_, "acier", 0, P)
for z in (86, 96): decal_t = cyl(17.4, 4, (0, 0, z), "caoutchouc" if z == 86 else "primaire", 0, verts=20, group=P)

# ---- collecteur (axe vertical, centré sur la hauteur des ports)
cyl(R_COLL, 110, (0, 0, H), "gris", 2.0, verts=32, group=P)                    # z 245..355
for z in (258, 342):
    cyl(R_COLL + 2.5, 9, (0, 0, z), "primaire", 1.0, verts=32, group=P)        # bandes peintes
cyl(36, 10, (0, 0, H + 60), "acier", 1.5, verts=32, group=P)                   # couvercle
cyl(30, 3, (0, 0, H + 66), "lumiere", 0, verts=32, group=P)                  # voyant
cyl(10, 14, (0, 0, H + 72), "chrome", 1.0, verts=16, group=P)                  # purge
for k in range(8):                                                             # boulons du couvercle
    a = 2 * math.pi * k / 8
    cyl(2.2, 4, (40 * math.cos(a), 40 * math.sin(a), H + 56), "chrome", 0, verts=6, group=P)

# ---- bras et colliers
def collier(cx, cy, cz, axe, group):
    """Même collier que les supports : anneau peint + 2 bords chromés + 2 pattes boulonnées."""
    parts = []
    anneau(0, L_COL, R_OUV, R_EXT, 24, "primaire", parts, axe=axe)
    for s in (-1, 1):
        anneau(s * (L_COL / 2 + 0.8), 1.6, R_OUV + 0.4, R_EXT + 0.6, 24, "chrome", parts, axe=axe)
    for o in parts:
        o.location = (cx, cy, cz)
    for s in (-1, 1):   # pattes de serrage à l'horizontale
        if axe == "X":
            box((10, 9, 4), (cx, cy + s * (R_EXT + 3), cz), "acier", 0.8, group=parts)
            for d in (-2.5, 2.5):
                cyl(1.8, 7, (cx + d, cy + s * (R_EXT + 3), cz), "chrome", 0, verts=8, group=parts)
        else:
            box((9, 10, 4), (cx + s * (R_EXT + 3), cy, cz), "acier", 0.8, group=parts)
            for d in (-2.5, 2.5):
                cyl(1.8, 7, (cx + s * (R_EXT + 3), cy + d, cz), "chrome", 0, verts=8, group=parts)
    group.extend(parts)

debut_bras, fin_bras = R_COLL - 4, PX - L_COL / 2 - 0.5          # 42 .. 191,5
for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
    axe = "X" if dx else "Y"
    rot = RX if dx else RY
    def at(d, z=H):
        return (dx * d, dy * d, z)
    L = fin_bras - debut_bras
    cyl(R_BRAS, L, at(debut_bras + L / 2), "acier", 1.0, rot=rot, verts=24, group=P)    # bras
    cyl(R_BRAS + 6, 6, at(R_COLL + 3), "chrome", 0.8, rot=rot, verts=24, group=P)        # bride sur le collecteur
    for k in range(6):                                                                    # boulons de la bride
        a = 2 * math.pi * k / 6 + math.pi / 6
        u, v = (R_BRAS + 3.5) * math.cos(a), (R_BRAS + 3.5) * math.sin(a)
        p = (dx * (R_COLL + 6.5) + (0 if dx else u), dy * (R_COLL + 6.5) + (u if dx else 0), H + v)
        cyl(1.6, 2.5, p, "chrome", 0, rot=rot, verts=6, group=P)
    cyl(R_BRAS + 1, 3, at(85), "lumiere", 0, rot=rot, verts=24, group=P)               # liseré lumineux
    cyl(R_BRAS + 2, 12, at(125), "primaire", 1.0, rot=rot, verts=24, group=P)            # bande peinte
    cyl(R_BRAS + 1.5, 4, at(fin_bras - 2), "gris", 0, rot=rot, verts=24, group=P)      # embout sous le collier
    collier(*at(PX), axe, P)
    # jambe de force : du pilier (z 205) au-dessous du bras (d 150)
    A = Vector((dx * 11, dy * 11, 188)); B = Vector((dx * 150, dy * 150, H - R_BRAS - 2))
    L2 = (B - A).length; ang = math.atan2(B.z - A.z, 139)
    mid = (A + B) / 2
    if dx:
        box((L2, 8, 8), tuple(mid), "acier", 0.8, rot=(0, -ang * dx, 0), group=P)
    else:
        box((8, L2, 8), tuple(mid), "acier", 0.8, rot=(ang * dy, 0, 0), group=P)
    box((16, 16, 5), (dx * 150, dy * 150, H - R_BRAS - 1.5), "gris", 0.6, group=P)   # étrier sous le bras
    box((4, 16, 16) if dx else (16, 4, 16), (dx * 13, dy * 13, 190), "gris", 0.6, group=P)   # platine sur le mât

noms_du_jeu()
import pf_allege
for _ in range(4):                                       # 22/12 : pièces confondues avancées de 5 mm (scintillement)
    if not pf_allege.anti_scintille(P)[0]: break
o = join(P, NOM)
bilan(o)

# Collision simple : pied + collecteur + 2 barres en croix
cols = []
for i, (size, center) in enumerate((((40, 40, 252), (0, 0, 126)), ((92, 92, 10), (0, 0, 5)), ((96, 96, 130), (0, 0, H + 5)),
                                     ((2 * PX + 16, 40, 40), (0, 0, H)), ((40, 2 * PX + 16, 40), (0, 0, H)))):
    c = collision_boite(NOM, size, center); c.name = "UCX_%s_%02d" % (NOM, i); cols.append(c)
export([o] + cols, os.path.join(OUT, NOM + ".fbx"))

# Rendu : la jonction avec un câble Mk3 sur +X, un Mk1 sur -Y (manchons à la bonne taille), un Mk2 sur +Y
for c in cols: c.hide_render = True
sleeves = {1: 7.0, 2: 9.5, 3: 11.5}
for (dx, dy), mk, cell in (((1, 0), 3, "gris"), ((0, -1), 1, "caoutchouc"), ((0, 1), 2, "caoutchouc")):
    r = sleeves[mk]; r_in = r + (1.0 if mk == 3 else 0.3)
    rot = RX if dx else RY
    ax = "X" if dx else "Y"
    parts = []
    anneau(0, 20, r_in, R_OUV - 0.1, 20, "caoutchouc", parts, axe=ax)
    for s in (-1, 1):
        anneau(s * 9.5, 1.6, r_in, R_OUV + 1.2, 20, "caoutchouc", parts, axe=ax)
    for p_ in parts: p_.location = (dx * PX, dy * PX, H)
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=220, location=(dx * (PX + 110), dy * (PX + 110), H), rotation=rot, vertices=24)
    cab = bpy.context.object; cab.data.materials.append(C.MAT); uv_into_cell(cab, cell)
rendus(OUT, [("jonction_vue", (520, -470, 420)), ("jonction_pres", (260, -150, 340))], target=(30, 0, 230), res=(1000, 750))
print("FINI")
