"""Démo v3 de la phase 6 (L'Arche) — 2026-12-22, retours de tktoma sur la v2 :
antennes laser sur les 6 propulseurs, plus de flèche centrale, départ du vaisseau avec le VRAI mouvement du jeu
(PA_Launch01_EndCheckIt : sortie de l'anneau, montée, tir des missiles, accélération ; étirement « Ship Stretch » et
« Ship Scale Multiplier » repris de Sequence_PA_Launch), et ce sont les lasers qui ouvrent la faille où il entre.
La structure de l'Arche (colonne, anneaux, pylônes, propulseurs) reste à quai et sert de canon.
python3 arche_demo3.py -- <dossier des images> [image_debut image_fin]   (Cycles CPU, 640 x 360, 24 i/s)
Données : /home/claude/jeu/arche, /home/claude/jeu/pa/pa3 (PFExtract « squelette », 3 animations, pas de 2). Mètres.
"""
import sys, os, math, bpy, bmesh
from mathutils import Vector, Matrix
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(ICI), "commun")); sys.path.insert(0, ICI)
import pf_commun as C
import pa_jeu

ARGS = sys.argv[sys.argv.index("--") + 1:]
OUT = ARGS[0]; os.makedirs(OUT, exist_ok=True)
NB = 1350
F0, F1 = (int(ARGS[1]), int(ARGS[2])) if len(ARGS) >= 3 else (1, NB)
RES = (int(os.environ.get("PF_LARG", "640")), int(os.environ.get("PF_HAUT", "360")))
C.debut("/tmp/demo_vide")
SC = C.sc
for o in list(SC.objects): o.hide_render = True; o.hide_viewport = True
SC.unit_settings.scale_length = 1.0

# couleurs du jeu sur la planche du kit
noeud = next(n for n in C.MAT.node_tree.nodes if n.type == "TEX_IMAGE")
im = noeud.image; px = list(im.pixels); w, h = im.size
remplace = {(255, 139, 0): (250, 149, 73), (137, 133, 255): (95, 102, 140)}
for k in range(0, len(px), 4):
    rgb = (round(px[k] * 255), round(px[k + 1] * 255), round(px[k + 2] * 255))
    for a, b in remplace.items():
        if max(abs(rgb[j] - a[j]) for j in range(3)) <= 12:
            px[k], px[k + 1], px[k + 2] = b[0] / 255, b[1] / 255, b[2] / 255; break
neuf = bpy.data.images.new("Factory_Base_Jeu", w, h); neuf.pixels = px; noeud.image = neuf

# ------------------------------------------------------------------ matériaux
def pbr(nom, rgb, met=0.0, rug=0.5, lum=0.0, lum_rgb=None):
    m = bpy.data.materials.new(nom); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*rgb, 1); p.inputs["Metallic"].default_value = met; p.inputs["Roughness"].default_value = rug
    p.inputs["Emission Color"].default_value = (*(lum_rgb or rgb), 1); p.inputs["Emission Strength"].default_value = lum
    return m
def s2l(c): return tuple(((x / 255.0) ** 2.2) for x in c)
ORANGE = pbr("orange", s2l((250, 149, 73)), met=0.3, rug=0.45)
GRIS = pbr("gris", s2l((95, 102, 140)), met=0.4, rug=0.5)
ACIER = pbr("acier", (0.35, 0.37, 0.4), met=1, rug=0.35)
SOMBRE = pbr("sombre", (0.05, 0.05, 0.07), met=1, rug=0.3)
def lum(nom, rgb, f=8.0): return pbr(nom, rgb, lum=f)
L_VIOLET = lum("l_violet", (0.6, 0.15, 1.0), 0.0)
FLASH_DEPART = lum("flash_depart", (0.85, 0.9, 1.0), 12)
L_ORANGE = lum("l_orange", (1.0, 0.45, 0.1), 0.0)
L_FLECHE = lum("l_fleche", (0.45, 0.75, 1.0), 0.0)
L_CAPS = lum("l_capsule", (1.0, 0.55, 0.15), 15)
FLASH = lum("flash", (1, 1, 1), 60)

def anim_lum(m, cles):
    p = m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"]
    for f, v in cles:
        p.default_value = v; p.keyframe_insert("default_value", frame=f)

def voile(nom, rgb):
    """Effet translucide lumineux (coques d'effets du jeu) : émission + transparence, force animable."""
    m = bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree
    for n in list(nt.nodes): nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial"); mix = nt.nodes.new("ShaderNodeMixShader")
    tr = nt.nodes.new("ShaderNodeBsdfTransparent"); em = nt.nodes.new("ShaderNodeEmission")
    lw = nt.nodes.new("ShaderNodeLayerWeight"); lw.inputs["Blend"].default_value = 0.35
    em.inputs["Color"].default_value = (*rgb, 1); em.inputs["Strength"].default_value = 0.0
    nt.links.new(lw.outputs["Facing"], mix.inputs[0]); nt.links.new(tr.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs[0])
    return m, em.inputs["Strength"]
def anim_voile(entree, cles):
    for f, v in cles:
        entree.default_value = v; entree.keyframe_insert("default_value", frame=f)

# ------------------------------------------------------------------ maillages statiques du jeu
D = "/home/claude/jeu/arche/"
def charge(nom, echelle=0.01, mat=None):
    avant = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=D + nom + ".obj", forward_axis="Y", up_axis="Z")
    o = [q for q in bpy.data.objects if q not in avant and q.type == "MESH"][0]
    me = o.data
    garde = [(me.corner_normals[li].vector.x, -me.corner_normals[li].vector.y, me.corner_normals[li].vector.z) for li in range(len(me.loops))]
    for v in me.vertices: v.co = Vector((v.co.x * echelle, -v.co.y * echelle, v.co.z * echelle))
    me.normals_split_custom_set(garde)
    lumi = lum("feux_" + nom, (1.0, 0.5, 0.2), 6)
    for i, m in enumerate(me.materials):
        n = (m.name if m else "").lower()
        me.materials[i] = mat if mat else (lumi if "light" in n else (C.DECAL if "decal" in n else C.MAT))
    return o

base = charge("SpaceElevator_Elevator_LOD0_static")
tour = charge("SpaceElevator_Midpart_LOD0_static")
fil = charge("SpaceElevator_UpperLine_LOD0_static")
PA_H = 2000.0
PA_ECH = 0.6                                  # SK_PA (cm) x 60

ARCHE = bpy.data.objects.new("Arche", None); SC.collection.objects.link(ARCHE); ARCHE.location = (0, 0, PA_H)
PA = pa_jeu.PA("/home/claude/jeu/pa/pa3", parent=ARCHE, echelle=PA_ECH, materiaux=lambda o, n: C.MAT)
PA.racine.location = (0, 0, -125 * PA_ECH)     # anneau extérieur centré sur l'Arche
# image de la vidéo -> temps de l'animation du jeu (s, les 3 animations bout à bout ; temps de la séquence = t + 15)
CLES_T = ((1, 0), (40, 0), (600, 111.7), (700, 111.7), (900, 147.7), (1000, 176.5), (1110, 204.5), (1148, 208.2), (1184, 209.5), (1200, 211.5), (1350, 211.6))
def t_pa(f):
    for (f0, t0), (f1, t1) in zip(CLES_T, CLES_T[1:]):
        if f <= f1: return t0 + (t1 - t0) * (f - f0) / (f1 - f0)
    return CLES_T[-1][1]
def courbe(cles, t):
    if t <= cles[0][0]: return cles[0][1]
    for (a, x), (b, y) in zip(cles, cles[1:]):
        if t <= b: return x + (y - x) * (t - a) / (b - a)
    return cles[-1][1]
ETIRE = ((219.5, 1.0), (221.5, 1.0), (223.5, 1.6), (224.1, 6.1), (224.13, 11.6))     # Sequence_PA_Launch : Ship Stretch
ECHELLE = ((223.5, 1.0), (225.5, 0.0))                                               # Ship Scale Multiplier
def ue(p): return Vector((p[0] * PA_ECH, -p[1] * PA_ECH, p[2] * PA_ECH - 125 * PA_ECH + PA_H))   # os du jeu -> monde
FAILLE = ue((-367, 1664, 828))                 # os EffectWormhole06 : l'endroit exact du trou de ver du jeu
AXE = (ue((-1145, 3955, 2163)) - ue((-25, 525, 166))).normalized()                    # direction du départ
DESC = set()                                   # pièces du vaisseau (descendants de l'os Ship)
for i, o_ in enumerate(PA.os):
    p_ = i
    while p_ >= 0 and PA.os[p_]["nom"] != "Ship": p_ = PA.os[p_]["parent"]
    if p_ >= 0: DESC.add(i)
CENTRES = {i: sum((Vector(c) for c in ob.bound_box), Vector()) / 8 for i, ob in PA.pieces.items()}
TRAINEES = []                                  # flamme de chaque missile
for i, o_ in enumerate(PA.os):
    if "Missile" in o_["nom"]:
        e = bpy.data.objects.new("trainee%d" % i, None); TRAINEES.append((i, e))
def pose_vaisseau(f):
    u = max(0.0, min(1.0, (f - 1168) / 14.0))                     # aspiration : la queue étirée rentre dans la faille
    t = t_pa(min(f, 1168)); ts = t + 15; PA.pose(t)
    et, ec_ = courbe(ETIRE, ts), courbe(ECHELLE, ts)
    inv = PA.racine.matrix_basis.inverted(); axe = (inv.to_3x3() @ AXE).normalized()
    p = PA.comp(PA.index["Ship"], t).translation
    Q = axe.to_track_quat("Z", "Y").to_matrix().to_4x4()
    M = Matrix.Translation(p) @ Q @ Matrix.Diagonal((max(ec_, 1e-3), max(ec_, 1e-3), max(et * ec_, 1e-3), 1)) @ Q.inverted() @ Matrix.Translation(-p)
    base_ = Matrix.Translation((0, 0, PA_H)) @ PA.racine.matrix_basis
    for i, e in TRAINEES:
        a_ = base_ @ PA.comp(i, max(0, t - 0.35)); b_ = base_ @ PA.comp(i, t); v = a_.translation - b_.translation
        FL = FLAMMES[i]; vol = ts > 163 and ts < 191 and v.length > 1.5
        FL.hide_render = not vol
        if vol:
            FL.location = b_.translation; FL.rotation_euler = v.to_track_quat("Z", "Y").to_euler(); FL.scale = (1, 1, min(60, 6 + v.length * 2))
    for i, ob in PA.pieces.items():
        mis = "Missile" in PA.os[i]["nom"]
        if i in DESC and not mis and (et > 1 or ec_ < 1): ob.matrix_basis = M @ ob.matrix_basis
        if i in DESC and not mis and u > 0:
            k1 = max((1 - u) ** 2, 1e-3); k2 = max(1 - u, 0.05); G = AXE.to_track_quat("Z", "Y").to_matrix().to_4x4()
            ob.matrix_basis = base_.inverted() @ Matrix.Translation(FAILLE) @ G @ Matrix.Diagonal((k2, k2, k1, 1)) @ G.inverted() @ Matrix.Translation(-FAILLE) @ base_ @ ob.matrix_basis
        cache = False
        if mis and ts > 191.0: cache = True                       # les missiles ont explosé sur la faille
        elif i in DESC and u >= 1: cache = True
        ob.hide_render = cache

# sol, ciel, soleil
bpy.ops.mesh.primitive_plane_add(size=600000, location=(0, 0, -0.5))
sol = bpy.context.object; sol.data.materials.append(pbr("sol", (0.09, 0.12, 0.06), rug=0.95))
wd = bpy.data.worlds.new("Ciel"); SC.world = wd; wd.use_nodes = True
nt = wd.node_tree; bg = nt.nodes["Background"]
tc = nt.nodes.new("ShaderNodeTexCoord"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); ramp = nt.nodes.new("ShaderNodeValToRGB")
nt.links.new(tc.outputs["Generated"], sep.inputs[0]); nt.links.new(sep.outputs["Z"], ramp.inputs["Fac"])
ramp.color_ramp.elements[0].position = 0.5; ramp.color_ramp.elements[0].color = (0.75, 0.82, 0.92, 1)
ramp.color_ramp.elements[1].position = 1.0; ramp.color_ramp.elements[1].color = (0.12, 0.28, 0.65, 1)
nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
bg.inputs["Strength"].default_value = 1.0
for f, v in ((1, 1.0), (680, 1.0), (900, 0.35), (960, 0.1), (1190, 0.08), (1290, 0.5)):
    bg.inputs["Strength"].default_value = v; bg.inputs["Strength"].keyframe_insert("default_value", frame=f)
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(55), 0, math.radians(30))); SOLEIL = bpy.context.object; SOLEIL.data.energy = 4.0
for f, v in ((1, 4.0), (700, 4.0), (960, 1.3), (1190, 1.2), (1290, 3.0)):
    SOLEIL.data.energy = v; SOLEIL.data.keyframe_insert("energy", frame=f)

# ------------------------------------------------------------------ outils
def obj_mesh(nom, bm, mats, parent=ARCHE):
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(nom, me); SC.collection.objects.link(o); o.parent = parent
    for x in (mats if isinstance(mats, list) else [mats]): me.materials.append(x)
    return o

def prim(kind, m, parent=ARCHE, smooth=True, **kw):
    getattr(bpy.ops.mesh, "primitive_%s_add" % kind)(**kw)
    o = bpy.context.object; o.data.materials.append(m); o.parent = parent
    if smooth:
        for p in o.data.polygons: p.use_smooth = True
    return o

def vide(nom, parent=ARCHE, loc=(0, 0, 0), rot=(0, 0, 0)):
    o = bpy.data.objects.new(nom, None); SC.collection.objects.link(o); o.parent = parent
    o.location = loc; o.rotation_euler = rot
    return o

def eclair(pos, f, taille=20, parent=ARCHE):
    e = prim("ico_sphere", FLASH, parent=parent, subdivisions=2, radius=1, location=pos)
    for fr, s, hid in ((f - 1, 0.01, True), (f, taille * 0.3, False), (f + 3, taille, False), (f + 8, 0.01, False), (f + 9, 0.01, True)):
        e.scale = (s, s, s); e.keyframe_insert("scale", frame=fr); e.hide_render = hid; e.keyframe_insert("hide_render", frame=fr)

def apparait(o, f, duree=12):
    s = o.scale.copy()
    o.scale = s * 0.001; o.keyframe_insert("scale", frame=f)
    o.scale = s * 1.06; o.keyframe_insert("scale", frame=f + duree * 0.75)
    o.scale = s; o.keyframe_insert("scale", frame=f + duree)
    o.hide_render = True; o.keyframe_insert("hide_render", frame=f - 1)
    o.hide_render = False; o.keyframe_insert("hide_render", frame=f)

def montre_branche(o, f):
    """o et tout ce qui en dépend restent cachés jusqu'à l'image f (hide_render ne se transmet pas aux enfants)."""
    pile = [o]
    while pile:
        x = pile.pop(); pile.extend(x.children)
        x.hide_render = True; x.keyframe_insert("hide_render", frame=f - 1)
        x.hide_render = False; x.keyframe_insert("hide_render", frame=f)

def barre(bm, p0, p1, t, mi=0):
    p0 = Vector(p0); p1 = Vector(p1); d = p1 - p0; L = d.length
    r = bmesh.ops.create_cube(bm, size=1.0)
    M = Matrix.Translation((p0 + p1) / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4() @ Matrix.Diagonal((t, t, L, 1))
    bmesh.ops.transform(bm, matrix=M, verts=r["verts"])
    for f in {f for v in r["verts"] for f in v.link_faces}: f.material_index = mi

def treillis(L, l, pas, t=None):
    """Poutre en treillis de l'ascenseur, le long de +Z : 4 membrures (orange), cadres et diagonales (gris)."""
    t = t or l * 0.09; bm = bmesh.new(); c = [(-l / 2, -l / 2), (l / 2, -l / 2), (l / 2, l / 2), (-l / 2, l / 2)]
    for x, y in c: barre(bm, (x, y, 0), (x, y, L), t * 1.4, 0)
    n = max(1, int(round(L / pas)))
    for k in range(n + 1):
        z = L * k / n
        for i in range(4):
            a, b = c[i], c[(i + 1) % 4]
            barre(bm, (a[0], a[1], z), (b[0], b[1], z), t, 1)
            if k < n:
                z2 = L * (k + 1) / n
                if (k + i) % 2: barre(bm, (a[0], a[1], z), (b[0], b[1], z2), t * 0.7, 1)
                else: barre(bm, (b[0], b[1], z), (a[0], a[1], z2), t * 0.7, 1)
    return bm

def arc(a0, a1, z0, z1, r, ep, n=6):
    bm = bmesh.new(); vi, vo = [], []
    for i in range(n + 1):
        a = a0 + (a1 - a0) * i / n
        for (lst, rr) in ((vi, r), (vo, r + ep)):
            lst.append((bm.verts.new((rr * math.cos(a), rr * math.sin(a), z0)), bm.verts.new((rr * math.cos(a), rr * math.sin(a), z1))))
    for i in range(n):
        bm.faces.new((vo[i][0], vo[i + 1][0], vo[i + 1][1], vo[i][1])); bm.faces.new((vi[i][1], vi[i + 1][1], vi[i + 1][0], vi[i][0]))
        bm.faces.new((vi[i][0], vi[i + 1][0], vo[i + 1][0], vo[i][0])); bm.faces.new((vi[i][1], vo[i][1], vo[i + 1][1], vi[i + 1][1]))
    for j in (0, n): bm.faces.new((vi[j][0], vo[j][0], vo[j][1], vi[j][1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm

# ------------------------------------------------------------------ 1. colonne orbitale (tronçons de la tour de l'ascenseur)
HAUT_TOUR = 618.4; BAS_ARCHE = PA_H - 75
n_tr = 3; ech_z = (BAS_ARCHE - HAUT_TOUR) / n_tr / (618.4 - 3.6)
TRONCONS = []
for i in range(n_tr):
    o = tour.copy(); SC.collection.objects.link(o)
    z0 = HAUT_TOUR + i * (BAS_ARCHE - HAUT_TOUR) / n_tr
    o.location = (0, 0, z0 - 3.6 * ech_z); o.rotation_euler = (0, 0, math.radians(30 * (i + 1)))
    f = 300 + i * 40
    o.scale = (2.4, 2.4, 0.001); o.keyframe_insert("scale", frame=f)
    o.scale = (2.4, 2.4, ech_z); o.keyframe_insert("scale", frame=f + 38)
    o.hide_render = True; o.keyframe_insert("hide_render", frame=f - 1)
    o.hide_render = False; o.keyframe_insert("hide_render", frame=f)
    eclair((0, 0, z0), f, 60, parent=None)
    TRONCONS.append(o)
# capsules qui montent (comme les livraisons de l'ascenseur)
for i in range(18):
    c = prim("uv_sphere", L_CAPS, parent=None, segments=16, ring_count=8, radius=9, location=(0, 0, 620))
    f0 = 60 + i * 22
    c.location = (12 * math.cos(i * 2.1), 12 * math.sin(i * 2.1), 560); c.keyframe_insert("location", frame=f0)
    c.location = (12 * math.cos(i * 2.1), 12 * math.sin(i * 2.1), PA_H - 120); c.keyframe_insert("location", frame=f0 + 55)
    c.hide_render = True; c.keyframe_insert("hide_render", frame=f0 - 1); c.keyframe_insert("hide_render", frame=f0 + 56)
    c.hide_render = False; c.keyframe_insert("hide_render", frame=f0)

# ------------------------------------------------------------------ 2. trois anneaux gyroscopiques (style des anneaux de l'ascenseur)
ANNEAUX = []; BANDEAUX = []
for k, (R, H, ep, tilt) in enumerate(((165, 22, 14, (0, 0, 0)), (215, 18, 12, (math.radians(62), 0, math.radians(-30))), (265, 16, 11, (0, math.radians(62), math.radians(60))))):
    piv = vide("pivot%d" % k, rot=tilt)
    spin = vide("rot%d" % k, parent=piv)
    mb = lum("bandeau%d" % k, (1.0, 0.55, 0.2) if k != 1 else (0.35, 0.7, 1.0), 0.0); BANDEAUX.append(mb)
    nseg = 24
    for i in range(nseg):
        a0 = 2 * math.pi * i / nseg + 0.01; a1 = 2 * math.pi * (i + 1) / nseg - 0.01
        o = obj_mesh("ann%d_%d" % (k, i), arc(a0, a1, -H / 2, H / 2, R, ep), ORANGE if i % 2 == 0 else GRIS, parent=spin)
        am = (a0 + a1) / 2
        bd = prim("cube", mb, parent=o, size=1); bd.scale = (1.2, 2 * math.pi * R / nseg * 0.8, H * 0.25)
        bd.location = ((R + ep + 0.4) * math.cos(am), (R + ep + 0.4) * math.sin(am), 0); bd.rotation_euler = (0, 0, am)
        if i % 3 == 0:
            cl = prim("cube", ACIER, parent=o, size=1, smooth=False); cl.scale = (ep * 1.6, 6, H * 1.3)
            cl.location = ((R + ep / 2) * math.cos(a0), (R + ep / 2) * math.sin(a0), 0); cl.rotation_euler = (0, 0, a0)
        f = 420 + k * 18 + i * 2
        apparait(o, f, duree=8)
        ec_a = (math.degrees(am) - 270 + 180) % 360 - 180
        if k == 0 and abs(ec_a) < 45:         # anneau du quai : porte de sortie du vaisseau, segments qui coulissent
            sens = 1 if ec_a > 0 else -1
            o.keyframe_insert("rotation_euler", frame=665); o.keyframe_insert("scale", frame=665)
            o.rotation_euler = (0, 0, sens * math.radians(45)); o.scale = (0.915, 0.915, 0.9)
            o.keyframe_insert("rotation_euler", frame=700); o.keyframe_insert("scale", frame=675)
            o.keyframe_insert("scale", frame=700)
        if i % 4 == 0: eclair(Vector(((R + ep / 2) * math.cos(am), (R + ep / 2) * math.sin(am), 0)), f + 6, 25, parent=spin)
    ANNEAUX.append((piv, spin))
# rotation : lente, puis montée en régime jusqu'au départ (sens alternés)
for k, (piv, spin) in enumerate(ANNEAUX):
    s = 1 if k % 2 == 0 else -1
    if k == 0: continue                       # l'anneau du quai porte les pylônes et la porte : fixe
    for f, deg in ((480, 0), (600, 25), (900, 360), (960, 700), (1120, 2900), (1200, 3500), (1350, 3700)):
        spin.rotation_euler = (0, 0, math.radians(s * deg * (1 + 0.3 * k))); spin.keyframe_insert("rotation_euler", frame=f)
# avant le tir, les deux grands anneaux s'alignent face à la faille (bouche de canon)
for k, (piv, spin) in enumerate(ANNEAUX[1:]):
    q0 = piv.rotation_euler.to_quaternion(); piv.rotation_mode = "QUATERNION"
    n0 = q0 @ Vector((0, 0, 1)); cible_n = AXE if n0.dot(AXE) > 0 else -AXE
    piv.rotation_quaternion = q0; piv.keyframe_insert("rotation_quaternion", frame=850)
    piv.rotation_quaternion = n0.rotation_difference(cible_n) @ q0; piv.keyframe_insert("rotation_quaternion", frame=935)
for k, mb in enumerate(BANDEAUX):
    cles = [(1, 0), (560, 0), (575, 6)]
    for j in range(6):
        f = 590 + j * 22 + k * 6; cles += [(f, 2), (f + 4, 22), (f + 10, 3)]
    cles += [(780, 5), (930, 12), (960, 20), (1115, 24), (1130, 4), (NB, 3)]
    anim_lum(mb, cles)

# ------------------------------------------------------------------ 3. six pylônes en treillis + propulseurs
PANACHES = []
M_PANACHE, S_PANACHE = voile("panache", (0.45, 0.08, 1.0))
anim_voile(S_PANACHE, [(1, 0), (640, 0), (670, 1.2), (930, 1.2), (955, 3), (1115, 3.5), (1140, 0.6), (NB, 0.5)])
for i in range(6):
    a = i * math.pi / 3      # le passage du vaisseau (-Y) reste libre
    py = vide("pylone%d" % i, loc=(118 * math.cos(a), 118 * math.sin(a), -18), rot=(0, math.radians(90), a))
    tr = obj_mesh("treillis%d" % i, treillis(150, 14, 14), [ORANGE, GRIS], parent=py)
    f = 470 + i * 8
    py.scale = (1, 1, 0.001); py.keyframe_insert("scale", frame=f)
    py.scale = (1, 1, 1); py.keyframe_insert("scale", frame=f + 20)
    montre_branche(py, f)
    # propulseur au bout (vertical, tuyère vers le bas)
    x, y = 278 * math.cos(a), 278 * math.sin(a)
    pr = vide("prop%d" % i, loc=(x, y, -18))
    corps = prim("cylinder", GRIS, parent=pr, radius=16, depth=60, vertices=32, location=(0, 0, 10))
    for z in (-12, 10, 32):
        prim("torus", ORANGE, parent=pr, major_radius=16.5, minor_radius=2.4, major_segments=32, minor_segments=8, location=(0, 0, z))
    prim("cone", SOMBRE, parent=pr, radius1=22, radius2=12, depth=26, vertices=32, location=(0, 0, -33))
    prim("cone", L_VIOLET, parent=pr, radius1=19, radius2=8, depth=20, vertices=32, location=(0, 0, -38))
    prim("cylinder", L_ORANGE, parent=pr, radius=17, depth=3, vertices=32, location=(0, 0, 21))
    p = prim("cone", M_PANACHE, parent=pr, radius1=4, radius2=20, depth=160, vertices=24, location=(0, 0, -125))
    p.scale = (1, 1, 0.001); p.keyframe_insert("scale", frame=1); p.keyframe_insert("scale", frame=650)
    p.scale = (0.9, 0.9, 0.45); p.keyframe_insert("scale", frame=672)
    p.scale = (1.2, 1.2, 1.0); p.keyframe_insert("scale", frame=960)
    p.scale = (1.3, 1.3, 1.5); p.keyframe_insert("scale", frame=1110)
    p.scale = (0.8, 0.8, 0.4); p.keyframe_insert("scale", frame=1140)
    PANACHES.append(p)
    apparait(pr, 492 + i * 8, duree=12); eclair((x, y, -18), 500 + i * 8, 40)
anim_lum(L_VIOLET, [(1, 0), (638, 0), (665, 5), (940, 6), (960, 12), (1115, 12), (1140, 3)])
anim_lum(L_ORANGE, [(1, 0), (560, 0), (600, 5), (960, 12), (1115, 12), (1140, 3)])

# ------------------------------------------------------------------ 4. antennes laser sur les propulseurs
CUIVRE = pbr("cuivre", (0.75, 0.32, 0.13), met=1, rug=0.3)
L_ANT = lum("l_antenne", (0.35, 0.75, 1.0), 0.0)
anim_lum(L_ANT, [(1, 0), (610, 0), (640, 4), (900, 6), (940, 25), (1115, 30), (1135, 3), (NB, 2)])
L_COEUR = lum("laser_coeur", (0.75, 0.92, 1.0), 14)
M_HALO, S_HALO = voile("laser_halo", (0.12, 0.45, 1.0))
anim_voile(S_HALO, [(944, 0), (950, 3)] + [(952 + 4 * j, 1.6 + 1.4 * (j % 2)) for j in range(40)] + [(1116, 6), (1124, 0)])
TIR0, TIR1 = 946, 1120                       # allumage / coupure des lasers
LONG = 92
def tube_entre(p0, p1, r, m, parent=None, n=16):
    d = Vector(p1) - Vector(p0)
    c = prim("cylinder", m, parent=parent, radius=r, depth=1, vertices=n, location=(0, 0, 0))
    c.data.transform(Matrix.Translation((0, 0, 0.5)))        # origine à la base : l'échelle Z fait pousser le tube
    c.location = p0; c.rotation_euler = d.to_track_quat("Z", "Y").to_euler(); c.scale = (1, 1, d.length)
    return c, d.length
for i in range(6):
    a = i * math.pi / 3
    pied = Vector((278 * math.cos(a), 278 * math.sin(a), 24))
    f = 545 + i * 9
    so = vide("ant_socle%d" % i, loc=pied)
    prim("cylinder", SOMBRE, parent=so, radius=13, depth=8, vertices=32, location=(0, 0, 3))
    prim("torus", ORANGE, parent=so, major_radius=13, minor_radius=2, major_segments=32, minor_segments=8, location=(0, 0, 6))
    vise = (FAILLE - Vector((0, 0, PA_H)) - pied - Vector((0, 0, 26))).normalized()
    cap = math.atan2(vise.y, vise.x)
    fo = vide("ant_fourche%d" % i, parent=so, loc=(0, 0, 6))
    for sg in (-1, 1):
        o = prim("cube", ORANGE, parent=fo, size=1, smooth=False, location=(0, sg * 9, 10)); o.scale = (9, 3, 24)
        prim("cylinder", ACIER, parent=fo, radius=4.5, depth=5, vertices=20, location=(0, sg * 9.5, 20), rotation=(math.pi / 2, 0, 0))
    for fr, ang in ((f + 14, 0), (640, 0), (690, cap)):
        fo.rotation_euler = (0, 0, ang); fo.keyframe_insert("rotation_euler", frame=fr)
    te = vide("ant_tete%d" % i, parent=fo, loc=(0, 0, 20))      # tête orientable : +Z = axe du tir
    prim("cylinder", GRIS, parent=te, radius=6.5, depth=26, vertices=28, location=(0, 0, 0))
    prim("cone", ACIER, parent=te, radius1=4.5, radius2=1.6, depth=66, vertices=20, location=(0, 0, 45))
    for j, z in enumerate((18, 28, 38, 48, 58)):
        prim("torus", CUIVRE, parent=te, major_radius=8.5 - j * 1.1, minor_radius=1.3, major_segments=32, minor_segments=8, location=(0, 0, z))
        prim("torus", L_ANT, parent=te, major_radius=7.6 - j * 1.1, minor_radius=0.7, major_segments=32, minor_segments=6, location=(0, 0, z + 5))
    for j in range(4):                         # fourche d'émission autour de la pointe
        b_ = j * math.pi / 2 + math.pi / 4
        p0 = Vector((9 * math.cos(b_), 9 * math.sin(b_), 12)); p1 = Vector((11 * math.cos(b_), 11 * math.sin(b_), 62)); p2 = Vector((3.4 * math.cos(b_), 3.4 * math.sin(b_), 86))
        tube_entre(p0, p1, 1.1, ORANGE, te, 10); tube_entre(p1, p2, 0.8, ACIER, te, 10)
        prim("uv_sphere", L_ANT, parent=te, segments=12, ring_count=8, radius=1.5, location=p2)
    prim("uv_sphere", L_ANT, parent=te, segments=20, ring_count=12, radius=3.2, location=(0, 0, 80))
    for j in range(3):                         # petites antennes fouets sur le corps du propulseur
        b_ = a + (j - 1) * 0.8
        fouet, _ = tube_entre(pied + Vector((15 * math.cos(b_), 15 * math.sin(b_), -4)), pied + Vector((22 * math.cos(b_), 22 * math.sin(b_), 26 + 6 * j)), 0.6, ACIER, ARCHE, 8)
        montre_branche(fouet, f)
    incl = math.acos(vise.z)
    for fr, ang in ((f + 14, 0), (640, 0), (690, incl)):
        te.rotation_euler = (0, ang, 0); te.keyframe_insert("rotation_euler", frame=fr)
    so.scale = (1, 1, 0.001); so.keyframe_insert("scale", frame=f)
    so.scale = (1, 1, 1); so.keyframe_insert("scale", frame=f + 14)
    montre_branche(so, f); eclair(pied, f + 3, 30)
    # rayon : de la pointe à la faille
    bout = Vector((0, 0, PA_H)) + pied + Vector((0, 0, 26)) + vise * 84
    for r, m in ((0.9, L_COEUR), (4.0, M_HALO)):
        c, L = tube_entre(bout, FAILLE, r, m)
        for fr, z in ((TIR0 + i * 3, 0.001), (TIR0 + i * 3 + 12, L), (TIR1 - 8, L)):
            c.scale = (1, 1, z); c.keyframe_insert("scale", frame=fr)
        c.scale = (0.01, 0.01, L); c.keyframe_insert("scale", frame=TIR1)
        for fr, h_ in ((TIR0 + i * 3 - 1, True), (TIR0 + i * 3, False), (TIR1, True)):
            c.hide_render = h_; c.keyframe_insert("hide_render", frame=fr)
    eclair(bout, TIR0 + i * 3, 11, parent=None)

# ------------------------------------------------------------------ 5. la faille : déchirure ouverte par les lasers, face au vaisseau
import random
FLAMMES = {}
L_MIS = lum("missile", (1.0, 0.5, 0.15), 14)
for i, _ in TRAINEES:
    c = prim("cone", L_MIS, parent=None, radius1=1.6, radius2=0.1, depth=1, vertices=10, location=(0, 0, 0)); c.data.transform(Matrix.Translation((0, 0, 0.5))); FLAMMES[i] = c
FA = vide("faille", parent=None, loc=FAILLE); FA.rotation_mode = "QUATERNION"; FA.rotation_quaternion = AXE.to_track_quat("Z", "Y")
RF = 190.0
def mat_faille():
    """Tourbillon : cœur noir, bras violets et bleus, bord blanc ; W = temps (bras qui tournent)."""
    m = bpy.data.materials.new("faille"); m.use_nodes = True; nt = m.node_tree; N = nt.nodes; L = nt.links
    for n in list(N): N.remove(n)
    out = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); L.new(em.outputs[0], out.inputs[0])
    tc = N.new("ShaderNodeTexCoord"); sp = N.new("ShaderNodeSeparateXYZ"); L.new(tc.outputs["Object"], sp.inputs[0])
    def math_(op, a, b=None):
        n = N.new("ShaderNodeMath"); n.operation = op
        for k, x in enumerate((a, b)):
            if x is None: continue
            if isinstance(x, (int, float)): n.inputs[k].default_value = x
            else: L.new(x, n.inputs[k])
        return n.outputs[0]
    ang = math_("ARCTAN2", sp.outputs["Y"], sp.outputs["X"])
    ray = math_("DIVIDE", math_("SQRT", math_("ADD", math_("MULTIPLY", sp.outputs["X"], sp.outputs["X"]), math_("MULTIPLY", sp.outputs["Y"], sp.outputs["Y"]))), RF)
    temps = N.new("ShaderNodeValue"); temps.outputs[0].default_value = 0; temps.outputs[0].keyframe_insert("default_value", frame=990)
    temps.outputs[0].default_value = 14; temps.outputs[0].keyframe_insert("default_value", frame=1240)
    nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 0.022; nz.inputs["Detail"].default_value = 5; L.new(tc.outputs["Object"], nz.inputs["Vector"])
    ph = math_("ADD", math_("ADD", math_("MULTIPLY", ang, 3), math_("MULTIPLY", math_("LOGARITHM", math_("ADD", ray, 0.05), 2.718), 5)), math_("ADD", temps.outputs[0], math_("MULTIPLY", nz.outputs["Fac"], 7)))
    bras = math_("MULTIPLY", math_("ADD", math_("SINE", ph), 1), 0.5)
    rp = N.new("ShaderNodeValToRGB"); L.new(ray, rp.inputs["Fac"]); e = rp.color_ramp.elements
    e[0].position = 0.12; e[0].color = (0, 0, 0, 1); e[1].position = 1.0; e[1].color = (0.75, 0.92, 1, 1)
    for pos, c in ((0.24, (0.12, 0.0, 0.35, 1)), (0.5, (0.35, 0.04, 0.95, 1)), (0.78, (0.06, 0.4, 1.0, 1)), (0.93, (0.4, 0.8, 1.0, 1))):
        x = e.new(pos); x.color = c
    mx = N.new("ShaderNodeMix"); mx.data_type = "RGBA"; mx.blend_type = "MULTIPLY"; mx.inputs["Factor"].default_value = 1
    mr = N.new("ShaderNodeMapRange"); mr.inputs["To Min"].default_value = 0.12; mr.inputs["To Max"].default_value = 1.3; L.new(bras, mr.inputs["Value"])
    L.new(rp.outputs["Color"], mx.inputs["A"]); L.new(mr.outputs["Result"], mx.inputs["B"]); L.new(mx.outputs["Result"], em.inputs["Color"])
    em.inputs["Strength"].default_value = 2.2
    return m
rnd = random.Random(12)
def bord(j, n):                                # contour déchiqueté
    return 1 + 0.10 * math.sin(j * 5 * 2 * math.pi / n + 1) + 0.06 * math.sin(j * 11 * 2 * math.pi / n) + (0.16 if j % 7 == 0 else 0)
bm = bmesh.new(); n = 112; cercles = []
for k, r in enumerate((0.0, 0.1, 0.2, 0.32, 0.46, 0.62, 0.8, 1.0)):
    z = 0.55 * RF * (1 - r) ** 1.7              # creux vers l'arrière (entonnoir), bord au premier plan
    if k == 0: cercles.append([bm.verts.new((0, 0, z))]); continue
    cercles.append([bm.verts.new((RF * r * (1 + (bord(j, n) - 1) * r ** 3) * math.cos(j * 2 * math.pi / n), RF * r * (1 + (bord(j, n) - 1) * r ** 3) * math.sin(j * 2 * math.pi / n), z)) for j in range(n)])
for A, B in zip(cercles, cercles[1:]):
    for j in range(n):
        if len(A) == 1: bm.faces.new((A[0], B[j], B[(j + 1) % n]))
        else: bm.faces.new((A[j], B[j], B[(j + 1) % n], A[(j + 1) % n]))
disque = obj_mesh("faille_disque", bm, mat_faille(), parent=FA)
L_BORD = lum("faille_bord", (0.6, 0.88, 1.0), 9)
def ligne(pts, r, m, parent):
    cu = bpy.data.curves.new("l", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = r; cu.bevel_resolution = 1
    sp = cu.splines.new("POLY"); sp.points.add(len(pts) - 1)
    for q, p in zip(sp.points, pts): q.co = (*p, 1)
    o = bpy.data.objects.new("l", cu); cu.materials.append(m); SC.collection.objects.link(o); o.parent = parent; return o
pts = [(RF * bord(j, n) * math.cos(j * 2 * math.pi / n), RF * bord(j, n) * math.sin(j * 2 * math.pi / n), 0) for j in range(n)]
ligne(pts + pts[:1], 2.6, L_BORD, FA)
for k in range(16):                            # fissures de l'espace qui partent du bord
    a = k * 2 * math.pi / 16 + rnd.uniform(-0.15, 0.15); r = RF * 0.98; pp = [(r * math.cos(a), r * math.sin(a), 0)]
    for j in range(rnd.randint(3, 6)):
        r += rnd.uniform(14, 30); a += rnd.uniform(-0.11, 0.11); pp.append((r * math.cos(a), r * math.sin(a), rnd.uniform(-8, 8)))
    ligne(pp, 1.3, L_BORD, FA)
ECL = []
for k in range(10):                            # éclairs qui courent autour (clignotent)
    a = rnd.uniform(0, 6.28); r = RF * rnd.uniform(1.0, 1.2); pp = []
    for j in range(11): pp.append((r * math.cos(a) + rnd.uniform(-9, 9), r * math.sin(a) + rnd.uniform(-9, 9), rnd.uniform(-30, 5))); a += 0.13; r *= rnd.uniform(0.97, 1.05)
    e = ligne(pp, 1.1, L_BORD, FA); ECL.append(e)
    for f in range(1000, 1226, 2):
        e.hide_render = ((f // 2 * 7 + k * 5) % 11) > 3; e.keyframe_insert("hide_render", frame=f)
    e.hide_render = True; e.keyframe_insert("hide_render", frame=999); e.keyframe_insert("hide_render", frame=1226)
# ouverture : point -> fente -> faille ronde ; fermeture : fente -> point
for f, x, y in ((992, 0.002, 0.01), (1012, 0.03, 0.9), (1030, 0.06, 1.15), (1062, 0.85, 1.02), (1085, 1.0, 1.0), (1178, 1.05, 1.05), (1192, 1.25, 1.25), (1212, 0.8, 1.1), (1226, 0.05, 1.0), (1234, 0.002, 0.01)):
    FA.scale = (x, y, max(x, 0.05)); FA.keyframe_insert("scale", frame=f)
for o in FA.children:
    if o in ECL: continue
    for f, h_ in ((991, True), (992, False), (1235, True)): o.hide_render = h_; o.keyframe_insert("hide_render", frame=f)
# boule d'énergie au point de convergence, avant la déchirure
M_BOULE, S_BOULE = voile("boule", (0.35, 0.7, 1.0)); anim_voile(S_BOULE, [(955, 0), (965, 4), (1005, 9), (1025, 0)])
bo = prim("uv_sphere", M_BOULE, parent=None, segments=32, ring_count=16, radius=1, location=FAILLE)
bc = prim("uv_sphere", L_COEUR, parent=None, segments=24, ring_count=12, radius=1, location=FAILLE)
for q, k in ((bo, 1.0), (bc, 0.35)):
    for f, r in ((956, 0.01), (975, 18), (996, 34), (1006, 60), (1022, 0.01)): q.scale = (r * k,) * 3; q.keyframe_insert("scale", frame=f)
    for f, h_ in ((955, True), (956, False), (1022, True)): q.hide_render = h_; q.keyframe_insert("hide_render", frame=f)
for k in range(6): eclair(FAILLE + Vector((rnd.uniform(-40, 40), rnd.uniform(-40, 40), rnd.uniform(-40, 40))), 990 + k * 3, 45, parent=None)   # impacts des missiles
# passage du vaisseau : éclair + onde de choc du jeu dans le plan de la faille
pa_ = prim("uv_sphere", L_COEUR, parent=None, segments=32, ring_count=16, radius=1, location=FAILLE - AXE * 6)
for f, r in ((1172, 0.1), (1180, 26), (1186, 58), (1200, 0.1)): pa_.scale = (r,) * 3; pa_.keyframe_insert("scale", frame=f)
for f, h_ in ((1171, True), (1172, False), (1200, True)): pa_.hide_render = h_; pa_.keyframe_insert("hide_render", frame=f)
M_ONDE, S_ONDE = voile("onde", (0.35, 0.7, 1.0)); anim_voile(S_ONDE, [(1226, 0), (1230, 4), (1245, 1), (1262, 0)])
on = prim("torus", M_ONDE, parent=None, major_radius=1, minor_radius=0.05, major_segments=96, minor_segments=12, location=FAILLE); on.rotation_mode = "QUATERNION"; on.rotation_quaternion = AXE.to_track_quat("Z", "Y")
for f, r in ((1228, 5), (1275, 900)): on.scale = (r,) * 3; on.keyframe_insert("scale", frame=f)
for f, h_ in ((1227, True), (1228, False), (1275, True)): on.hide_render = h_; on.keyframe_insert("hide_render", frame=f)

# ------------------------------------------------------------------ caméra
cible = bpy.data.objects.new("Cible", None); SC.collection.objects.link(cible)
bpy.ops.object.camera_add(); cam = bpy.context.object; SC.camera = cam
cam.data.lens = 24; cam.data.clip_start = 1; cam.data.clip_end = 400000
trk = cam.constraints.new("TRACK_TO"); trk.target = cible; trk.track_axis = "TRACK_NEGATIVE_Z"; trk.up_axis = "UP_Y"
def cle(f, pos, vise, lens=None):
    cam.location = pos; cam.keyframe_insert("location", frame=f)
    cible.location = vise; cible.keyframe_insert("location", frame=f)
    if lens: cam.data.lens = lens; cam.data.keyframe_insert("lens", frame=f)
cle(1, (420, -1250, 40), (0, 0, 500), 24)
cle(80, (420, -1250, 40), (0, 0, 1700), 24)
cle(150, (230, -330, PA_H + 110), (0, 0, PA_H - 10), 28)
cle(230, (-150, -380, PA_H + 160), (0, 0, PA_H - 10), 28)
cle(285, (-370, -300, PA_H + 80), (0, 0, PA_H - 30), 26)
cle(325, (900, -1500, 1500), (0, 0, 1350), 22)        # la colonne monte : ascenseur et vaisseau dans le cadre
cle(405, (820, -1420, 1650), (0, 0, 1500), 22)
cle(450, (620, -760, PA_H + 180), (0, 0, PA_H), 24)
cle(530, (520, -620, PA_H + 300), (0, 0, PA_H - 10), 24)
cle(590, (470, -190, PA_H + 130), (250, 0, PA_H + 40), 24)     # antennes qui se déploient
cle(690, (440, 200, PA_H + 110), (190, -60, PA_H + 50), 24)    # puis visent
cle(735, (150, -700, PA_H + 200), (0, -90, PA_H - 10), 22)     # de face : la porte s'ouvre, le vaisseau sort
cle(830, (90, -640, PA_H + 130), (-5, -220, PA_H - 5), 24)
cle(900, (230, -560, PA_H + 110), (-15, -330, PA_H + 40), 24)
cle(945, (120, 470, PA_H + 330), (-90, -500, PA_H + 170), 22)  # derrière le canon : tir des 6 lasers
cle(1000, (100, 430, PA_H + 310), (-110, -600, PA_H + 230), 22)
cle(1050, (560, -120, PA_H + 230), (-110, -620, PA_H + 230), 20)
cle(1100, (85, -70, PA_H + 100), (-125, -640, PA_H + 190), 19) # derrière le vaisseau, face à la faille
cle(1200, (60, -120, PA_H + 110), (-150, -760, PA_H + 280), 19)
cle(1240, (110, -90, PA_H + 140), (-140, -700, PA_H + 260), 19)
cle(NB, (520, -640, PA_H + 260), (0, 0, PA_H + 10), 22)

# ------------------------------------------------------------------ rendu
if os.environ.get("PF_INFO"):
    for f in range(1140, 1200, 2):
        pose_vaisseau(f); v = [i for i in DESC if i in PA.pieces and "Missile" not in PA.os[i]["nom"]]
        print("INFO", f, round(t_pa(f) + 15, 2), sum(PA.pieces[i].hide_render for i in v), len(v))
SC.render.engine = "CYCLES"; SC.cycles.device = "CPU"
SC.cycles.samples = int(os.environ.get("PF_ECH", "10")); SC.cycles.use_denoising = True
SC.cycles.denoising_quality = 'FAST'; SC.cycles.denoising_prefilter = 'NONE'
SC.cycles.use_light_tree = False; SC.cycles.caustics_reflective = False; SC.cycles.caustics_refractive = False
SC.cycles.use_adaptive_sampling = True; SC.cycles.adaptive_threshold = 0.05; SC.cycles.adaptive_min_samples = 4
SC.render.use_motion_blur = False; SC.render.image_settings.compression = 5
SC.cycles.max_bounces = 3; SC.cycles.diffuse_bounces = 2; SC.cycles.glossy_bounces = 2; SC.cycles.transmission_bounces = 2
SC.cycles.transparent_max_bounces = 8
SC.render.resolution_x, SC.render.resolution_y = RES; SC.render.fps = 24
SC.view_settings.view_transform = "AgX"; SC.view_settings.look = "AgX - Medium High Contrast"
SC.render.image_settings.file_format = "PNG"
SC.render.use_persistent_data = True
if os.environ.get("PF_FILS"): SC.render.threads_mode = "FIXED"; SC.render.threads = int(os.environ["PF_FILS"])
SEULES = [int(x) for x in os.environ.get("PF_IMAGES", "").split(",") if x]
for f in (SEULES or range(F0, F1 + 1)):
    import time; T0=time.time(); SC.frame_set(f); T1=time.time()
    pose_vaisseau(f); T2=time.time()
    SC.render.filepath = os.path.join(OUT, "f%04d.png" % f)
    if os.path.exists(SC.render.filepath) and not SEULES: continue
    bpy.ops.render.render(write_still=True)
    print("IMAGE", f, "set %.2f pose %.2f rendu %.2f" % (T1-T0, T2-T1, time.time()-T2), flush=True)
