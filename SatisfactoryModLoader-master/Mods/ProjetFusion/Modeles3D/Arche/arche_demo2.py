"""Démo v2 de la phase 6 (L'Arche) par-dessus la phase 5 — 2026-12-21.
Garde le vaisseau du jeu (Project Assembly, SK_PA) avec SA PROPRE animation de lancement (PA_Launch01, 111 s,
jouée en accéléré) et lui ajoute par-dessus des structures dans le style de l'ascenseur spatial :
colonne orbitale (tronçons de la tour de l'ascenseur), 3 anneaux gyroscopiques, 6 pylônes en treillis avec
propulseurs, flèche à distorsion, puis ouverture du trou de ver du jeu (coques d'effets SM_PA_*) et départ.
python3 arche_demo2.py -- <dossier des images> [image_debut image_fin]   (Cycles CPU, 640 x 360, 24 i/s)
Données : /home/claude/jeu/arche (maillages statiques du jeu), /home/claude/jeu/pa/pa (PFExtract « squelette »).
Unités : mètres.
"""
import sys, os, math, bpy, bmesh
from mathutils import Vector, Matrix
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(ICI), "commun")); sys.path.insert(0, ICI)
import pf_commun as C
import pa_jeu

ARGS = sys.argv[sys.argv.index("--") + 1:]
OUT = ARGS[0]; os.makedirs(OUT, exist_ok=True)
NB = 1104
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
PA = pa_jeu.PA("/home/claude/jeu/pa/pa", parent=ARCHE, echelle=PA_ECH, materiaux=lambda o, n: C.MAT)
PA.racine.location = (0, 0, -125 * PA_ECH)     # anneau extérieur centré sur l'Arche
T_PA0, T_PA1 = 40, 600                         # images où l'animation du jeu commence / finit (x 4,8)
def t_pa(f): return max(0.0, min(1.0, (f - T_PA0) / (T_PA1 - T_PA0))) * (PA.nf - 1) / PA.ips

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
for f, v in ((1, 1.0), (700, 1.0), (790, 0.45), (900, 0.35), (1000, 0.8)):
    bg.inputs["Strength"].default_value = v; bg.inputs["Strength"].keyframe_insert("default_value", frame=f)
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(55), 0, math.radians(30))); SOLEIL = bpy.context.object; SOLEIL.data.energy = 4.0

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
# la colonne se détache au départ : le tronçon du haut se rétracte
haut = TRONCONS[-1]
haut.keyframe_insert("scale", frame=800)
haut.scale = (2.4, 2.4, ech_z * 0.25); haut.keyframe_insert("scale", frame=830)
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
for k, (R, H, ep, tilt) in enumerate(((165, 22, 14, (0, 0, 0)), (215, 18, 12, (math.radians(62), 0, 0)), (265, 16, 11, (0, math.radians(62), math.radians(20))))):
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
        if i % 4 == 0: eclair(Vector(((R + ep / 2) * math.cos(am), (R + ep / 2) * math.sin(am), 0)), f + 6, 25, parent=spin)
    ANNEAUX.append((piv, spin))
# rotation : lente, puis montée en régime jusqu'au départ (sens alternés)
for k, (piv, spin) in enumerate(ANNEAUX):
    s = 1 if k % 2 == 0 else -1
    for f, deg in ((480, 0), (600, 25), (700, 140), (780, 520), (860, 1900), (880, 2400)):
        spin.rotation_euler = (0, 0, math.radians(s * deg * (1 + 0.3 * k))); spin.keyframe_insert("rotation_euler", frame=f)
for k, mb in enumerate(BANDEAUX):
    cles = [(1, 0), (560, 0), (575, 6)]
    for j in range(6):
        f = 590 + j * 22 + k * 6; cles += [(f, 2), (f + 4, 22), (f + 10, 3)]
    cles += [(760, 10), (860, 18), (885, 0)]
    anim_lum(mb, cles)

# ------------------------------------------------------------------ 3. six pylônes en treillis + propulseurs
PANACHES = []
M_PANACHE, S_PANACHE = voile("panache", (0.45, 0.08, 1.0))
anim_voile(S_PANACHE, [(1, 0), (650, 0), (670, 1.5), (780, 2.5), (860, 4), (885, 0)])
for i in range(6):
    a = i * math.pi / 3 + math.pi / 6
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
    p.scale = (1.2, 1.2, 1.0); p.keyframe_insert("scale", frame=780)
    p.scale = (1.5, 1.5, 2.2); p.keyframe_insert("scale", frame=860)
    PANACHES.append(p)
    apparait(pr, 492 + i * 8, duree=12); eclair((x, y, -18), 500 + i * 8, 40)
anim_lum(L_VIOLET, [(1, 0), (648, 0), (665, 5), (760, 8), (860, 14), (885, 0)])
anim_lum(L_ORANGE, [(1, 0), (560, 0), (600, 5), (860, 12), (885, 0)])

# ------------------------------------------------------------------ 4. flèche à distorsion (au-dessus de Project Assembly)
fl = vide("fleche", loc=(0, 0, 70))
obj_mesh("fleche_treillis", treillis(480, 26, 24), [ORANGE, GRIS], parent=fl)
for j, (z, R) in enumerate(((140, 58), (250, 48), (350, 38), (440, 28))):
    piv = vide("fl_piv%d" % j, parent=fl, loc=(0, 0, z), rot=(math.radians(12 * (-1) ** j), 0, 0))
    r = prim("torus", GRIS, parent=piv, major_radius=R, minor_radius=4, major_segments=64, minor_segments=12)
    rl = prim("torus", L_FLECHE, parent=piv, major_radius=R - 4, minor_radius=1.2, major_segments=64, minor_segments=8)
    for f, deg in ((540, 0), (700, 200 * (1 + j)), (880, 1800 * (1 + j))):
        piv.rotation_euler = (math.radians(12 * (-1) ** j), 0, math.radians(deg * (-1) ** j)); piv.keyframe_insert("rotation_euler", frame=f)
pointe = prim("uv_sphere", L_FLECHE, parent=fl, segments=32, ring_count=16, radius=16, location=(0, 0, 500))
fl.scale = (1, 1, 0.001); fl.keyframe_insert("scale", frame=520)
fl.scale = (1, 1, 1); fl.keyframe_insert("scale", frame=560)
montre_branche(fl, 520)
anim_lum(L_FLECHE, [(1, 0), (560, 0), (580, 6), (720, 9), (800, 14), (860, 22), (885, 0)])

# ------------------------------------------------------------------ 5. effets du jeu : trou de ver, éclairs, onde de choc
TROU_Z = PA_H + 1050
m_trou, s_trou = voile("trou_ver", (0.3, 0.08, 0.95))
trou = charge("SM_PA_WormholeShell", echelle=0.01, mat=m_trou)
trou.parent = None; trou.location = (0, 0, TROU_Z); trou.rotation_euler = (0, math.radians(-90), 0)
for f, s in ((700, 0.001), (760, 3.2), (800, 4.4), (880, 5.2), (960, 4.4), (1000, 0.001)):
    trou.scale = (s * 100, s * 100, s * 100); trou.keyframe_insert("scale", frame=f)
anim_voile(s_trou, [(700, 0), (740, 2.5), (860, 4), (880, 6), (990, 2), (1000, 0)])
trou.hide_render = True; trou.keyframe_insert("hide_render", frame=699); trou.keyframe_insert("hide_render", frame=1001)
trou.hide_render = False; trou.keyframe_insert("hide_render", frame=700)
NOIR = pbr("noir", (0, 0, 0), rug=1)
sing = prim("uv_sphere", NOIR, parent=trou, segments=32, ring_count=16, radius=0.45, location=(0.25, 0, 0))
m_dist, s_dist = voile("trou_dist", (0.05, 0.45, 1.0))
dist = charge("SM_PA_WormholeDistortShell", echelle=0.01, mat=m_dist)
dist.location = (0, 0, TROU_Z); dist.rotation_euler = (0, math.radians(-90), 0)
for f, s in ((720, 0.001), (780, 3.8), (880, 6), (1000, 0.001)):
    dist.scale = (s * 100, s * 100, s * 100); dist.keyframe_insert("scale", frame=f)
anim_voile(s_dist, [(720, 0), (780, 1.2), (880, 2.5), (1000, 0)])
# éclairs entre la flèche et le trou de ver (clignotent)
m_ecl, s_ecl = voile("eclairs", (0.6, 0.85, 1.0))
anim_voile(s_ecl, [(1, 0), (720, 0), (722, 8)])
ECL = []
for j in range(3):
    e = charge("SM_PA_LightningShell", echelle=0.01, mat=m_ecl)
    e.location = (0, 0, PA_H + 560); e.rotation_euler = (0, 0, math.radians(120 * j))
    e.scale = (0.8, 0.8, (TROU_Z - PA_H - 560) / 127.0)
    for f in range(720, 872, 2):
        e.hide_render = ((f // 2 + j * 3) % 5) in (0, 1); e.keyframe_insert("hide_render", frame=f)
    e.hide_render = True; e.keyframe_insert("hide_render", frame=719); e.keyframe_insert("hide_render", frame=872)
    ECL.append(e)
# onde de choc au départ (coque du jeu, posée à plat)
m_onde, s_onde = voile("onde", (0.6, 0.8, 1.0))
onde = charge("SM_PA_ShockwaveShell", echelle=0.01, mat=m_onde)
onde.location = (0, 0, PA_H + 300); onde.rotation_euler = (0, math.radians(90), 0)
for f, s in ((868, 0.01), (870, 1), (900, 4), (925, 6)):
    onde.scale = (s, s * 100, s * 100); onde.keyframe_insert("scale", frame=f)
anim_voile(s_onde, [(868, 0), (870, 2.5), (895, 1), (925, 0)])
onde.hide_render = True; onde.keyframe_insert("hide_render", frame=867); onde.keyframe_insert("hide_render", frame=926)
onde.hide_render = False; onde.keyframe_insert("hide_render", frame=868)
# éclair de passage
M_ECL_DEP, S_ECL_DEP = voile("eclair_depart", (0.8, 0.85, 1.0))
anim_voile(S_ECL_DEP, [(866, 0), (869, 8), (884, 4), (896, 0)])
ec = prim("uv_sphere", M_ECL_DEP, parent=None, segments=32, ring_count=16, radius=1, location=(0, 0, TROU_Z - 100))
for fr, s, hid in ((868, 0.01, True), (869, 40, False), (874, 220, False), (884, 90, False), (895, 0.01, False), (896, 0.01, True)):
    ec.scale = (s, s, s); ec.keyframe_insert("scale", frame=fr); ec.hide_render = hid; ec.keyframe_insert("hide_render", frame=fr)

# ------------------------------------------------------------------ 6. départ
ARCHE.keyframe_insert("location", frame=1)
ARCHE.location = (0, 0, PA_H); ARCHE.keyframe_insert("location", frame=815)
ARCHE.location = (0, 0, PA_H + 180); ARCHE.keyframe_insert("location", frame=850)
ARCHE.location = (0, 0, TROU_Z - 50); ARCHE.keyframe_insert("location", frame=868)
ARCHE.location = (0, 0, TROU_Z + 3000); ARCHE.keyframe_insert("location", frame=872)
# l'Arche passe dans le trou de ver : elle disparaît (échelle nulle) à l'image 871
ARCHE.keyframe_insert("scale", frame=869)
ARCHE.scale = (0.001, 0.001, 0.001); ARCHE.keyframe_insert("scale", frame=871)
# le câble de l'ascenseur se détache
fil.hide_render = False; fil.keyframe_insert("hide_render", frame=1); fil.keyframe_insert("hide_render", frame=812)
fil.hide_render = True; fil.keyframe_insert("hide_render", frame=813)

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
cle(300, (-420, -260, PA_H + 60), (0, 0, PA_H - 40), 26)
cle(360, (700, -800, 800), (0, 0, 1250), 22)
cle(400, (650, -760, 900), (0, 0, 1350), 22)
cle(430, (800, -950, PA_H - 380), (0, 0, PA_H - 120), 24)
cle(520, (650, -520, PA_H + 220), (0, 0, PA_H + 60), 24)
cle(620, (-420, -700, PA_H + 330), (0, 0, PA_H + 150), 22)
cle(700, (-700, -620, PA_H - 120), (0, 0, PA_H + 330), 20)
cle(800, (-850, -780, PA_H - 260), (0, 0, PA_H + 560), 18)
cle(880, (-850, -780, PA_H - 260), (0, 0, PA_H + 820), 18)
cle(1000, (-850, -780, PA_H - 260), (0, 0, PA_H + 950), 18)
cle(NB, (-820, -760, PA_H - 250), (0, 0, PA_H + 950), 18)

# ------------------------------------------------------------------ rendu
SC.render.engine = "CYCLES"; SC.cycles.device = "CPU"
SC.cycles.samples = int(os.environ.get("PF_ECH", "10")); SC.cycles.use_denoising = True
SC.cycles.max_bounces = 3; SC.cycles.diffuse_bounces = 2; SC.cycles.glossy_bounces = 2; SC.cycles.transmission_bounces = 2
SC.cycles.transparent_max_bounces = 8
SC.render.resolution_x, SC.render.resolution_y = RES; SC.render.fps = 24
SC.view_settings.view_transform = "AgX"; SC.view_settings.look = "AgX - Medium High Contrast"
SC.render.image_settings.file_format = "PNG"
SC.render.use_persistent_data = True
if os.environ.get("PF_FILS"): SC.render.threads_mode = "FIXED"; SC.render.threads = int(os.environ["PF_FILS"])
SEULES = [int(x) for x in os.environ.get("PF_IMAGES", "").split(",") if x]
for f in (SEULES or range(F0, F1 + 1)):
    SC.frame_set(f)
    PA.pose(t_pa(f))
    SC.render.filepath = os.path.join(OUT, "f%04d.png" % f)
    if os.path.exists(SC.render.filepath) and not SEULES: continue
    bpy.ops.render.render(write_still=True)
    print("IMAGE", f, flush=True)
