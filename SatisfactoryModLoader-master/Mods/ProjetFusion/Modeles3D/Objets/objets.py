"""Objets du Projet Fusion (2026-12-21) : maillages des objets solides (tapis, objets au sol) et icônes de tous les objets.
Lancement : python3 objets.py -- <dossier des icônes> [Nom ...]   (module bpy ; sans nom : tout)
Écrit :
  - Objets/SM_<Nom>.fbx           maillage de l'objet sur les tapis (origine au centre du dessous, ~45 cm, un seul
                                  emplacement de matériau « MI_PFObjets », UV = case de la palette)
  - Objets/T_PFPalette.png        couleurs de la palette (sRGB), 16 x 16 cases de 16 px
  - Objets/T_PFPaletteParams.png  R = métal, G = rugosité, B = lumière / 10 (linéaire)
  - <icônes>/T_<Nom>.png          icône 512 x 512, fond transparent (même éclairage que les icônes des bâtiments)
  - Objets/apercu_objets.png      planche de contrôle
Dans Unreal : Outils/pf_objets.py (matériau M_PFObjets + import des maillages dans /ProjetFusion/Items) ;
le C++ prend /ProjetFusion/Items/SM_<Nom> tout seul (sinon il garde l'apparence d'un objet du jeu).
Unités : cm (échelle de scène 0,01), Z vers le haut.
"""
import bpy, bmesh, math, os, sys, random
from mathutils import Vector, Matrix, Euler, noise

ICI = os.path.dirname(os.path.abspath(__file__))
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT_ICONES = ARGS[0] if ARGS else os.path.join(os.path.dirname(ICI), "Icones")
SEULS = set(ARGS[1:])
SANS_RENDU = os.environ.get("PF_SANS_RENDU") == "1"
os.makedirs(OUT_ICONES, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
SC = bpy.context.scene
SC.unit_settings.system = "METRIC"; SC.unit_settings.scale_length = 0.01

# ================================================================== palette
def s2l(c):
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

# nom : (couleur sRGB, métal, rugosité, lumière)
PAL = {
    "acier": ((150, 155, 160), 1.0, 0.35, 0), "chrome": ((215, 220, 225), 1.0, 0.12, 0),
    "fer_sombre": ((70, 72, 78), 1.0, 0.45, 0), "cuivre": ((200, 120, 70), 1.0, 0.28, 0),
    "or": ((235, 185, 80), 1.0, 0.25, 0), "alu": ((200, 205, 210), 1.0, 0.3, 0),
    "orange": ((250, 149, 73), 0.0, 0.45, 0), "gris_ficsit": ((95, 102, 140), 0.0, 0.5, 0),
    "plastique_blanc": ((230, 230, 225), 0.0, 0.4, 0), "caoutchouc": ((28, 28, 30), 0.0, 0.8, 0),
    "noir_mat": ((18, 18, 20), 0.0, 0.7, 0), "beton": ((160, 158, 150), 0.0, 0.92, 0),
    "jaune_danger": ((240, 190, 30), 0.0, 0.5, 0), "rouge_peint": ((190, 40, 35), 0.0, 0.45, 0),
    "bleu_peint": ((40, 90, 190), 0.0, 0.45, 0), "pcb": ((25, 60, 45), 0.0, 0.55, 0),
    # minerais et matières
    "lithium_roche": ((222, 200, 210), 0.0, 0.7, 0), "lithium_cristal": ((240, 225, 235), 0.0, 0.15, 0),
    "terres_roche": ((95, 70, 90), 0.0, 0.85, 0), "terres_eclat": ((175, 110, 190), 1.0, 0.25, 0),
    "laitier": ((62, 58, 55), 0.0, 0.95, 0), "boue_rouge": ((150, 52, 30), 0.0, 0.35, 0),
    "bore": ((48, 42, 38), 0.6, 0.3, 0), "thorium": ((130, 135, 125), 0.9, 0.4, 0),
    "glace": ((195, 228, 250), 0.0, 0.04, 0), "glace_carbo": ((236, 240, 245), 0.0, 0.45, 0),
    "lithium_metal": ((205, 205, 200), 1.0, 0.5, 0), "neodyme": ((80, 85, 100), 1.0, 0.3, 0),
    "iridium": ((185, 190, 202), 1.0, 0.22, 0), "alliage_ir": ((85, 70, 110), 1.0, 0.22, 0),
    "poudre_blanche": ((242, 242, 236), 0.0, 0.95, 0), "poudre_violette": ((170, 110, 190), 0.0, 0.95, 0),
    "poussiere_etoile": ((35, 40, 85), 0.0, 0.6, 0), "gypse": ((232, 226, 212), 0.0, 0.85, 0),
    "graphite": ((50, 50, 56), 0.4, 0.35, 0), "carbure_bore": ((32, 32, 36), 0.2, 0.3, 0),
    "nitrure_bore": ((246, 246, 240), 0.0, 0.5, 0), "laine_roche": ((205, 180, 130), 0.0, 1.0, 0),
    "verre_nucleaire": ((60, 140, 100), 0.0, 0.05, 0.3), "uranium_oxyde": ((40, 42, 38), 0.3, 0.6, 0),
    "neutronium": ((22, 22, 34), 1.0, 0.18, 0), "matiere_etrange": ((40, 150, 140), 0.6, 0.15, 0.6),
    "neutronium_veine": ((90, 170, 255), 0.0, 0.3, 4.0), "beton_sombre": ((110, 108, 102), 0.0, 0.9, 0),
    "trou_noir": ((0, 0, 0), 0.0, 1.0, 0),
    # lumières
    "lum_vert": ((90, 255, 120), 0.0, 0.3, 5.0), "lum_cyan": ((80, 230, 255), 0.0, 0.3, 5.0),
    "lum_bleu": ((70, 140, 255), 0.0, 0.3, 5.0), "lum_violet": ((190, 80, 255), 0.0, 0.3, 5.0),
    "lum_rose": ((255, 90, 200), 0.0, 0.3, 5.0), "lum_orange": ((255, 140, 40), 0.0, 0.3, 6.0),
    "lum_jaune": ((255, 225, 110), 0.0, 0.3, 5.0), "lum_blanc": ((240, 245, 255), 0.0, 0.3, 6.0),
    "lum_rouge": ((255, 50, 40), 0.0, 0.3, 5.0), "lum_turquoise": ((60, 255, 210), 0.0, 0.3, 4.0),
    "exotique": ((120, 30, 110), 0.3, 0.12, 1.5), "lum_etoile": ((255, 240, 200), 0.0, 0.2, 8.0),
    # gaz des bouteilles (couleurs des fluides)
    "g_oxygene": ((120, 190, 255), 0.0, 0.4, 0), "g_argon": ((190, 120, 255), 0.0, 0.4, 0),
    "g_methane": ((140, 200, 230), 0.0, 0.4, 0), "g_helium": ((255, 225, 120), 0.0, 0.4, 0),
    "g_deuterium": ((255, 150, 200), 0.0, 0.4, 0), "g_tritium": ((120, 230, 150), 0.0, 0.4, 0),
    "l_azote": ((200, 230, 255), 0.0, 0.4, 0), "l_eau_lourde": ((70, 110, 200), 0.0, 0.4, 0),
}
NOMS_PAL = list(PAL)
assert len(NOMS_PAL) <= 256

def cell_uv(nom):
    i = NOMS_PAL.index(nom)
    return ((i % 16 + 0.5) / 16, 1 - (i // 16 + 0.5) / 16)

def ecrit_palette():
    from PIL import Image
    a = Image.new("RGBA", (256, 256), (128, 128, 128, 255)); b = Image.new("RGBA", (256, 256), (0, 200, 0, 255))
    for i, n in enumerate(NOMS_PAL):
        (r, g, bb), met, rug, lum = PAL[n]
        x0, y0 = (i % 16) * 16, (i // 16) * 16
        for x in range(x0, x0 + 16):
            for y in range(y0, y0 + 16):
                a.putpixel((x, y), (r, g, bb, 255))
                b.putpixel((x, y), (round(met * 255), round(rug * 255), round(min(lum / 10, 1) * 255), 255))
    a.save(os.path.join(ICI, "T_PFPalette.png")); b.save(os.path.join(ICI, "T_PFPaletteParams.png"))

MATS = {}
def mat(nom):
    if nom in MATS: return MATS[nom]
    (r, g, b), met, rug, lum = PAL[nom]
    m = bpy.data.materials.new("PF_" + nom); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    col = (s2l(r), s2l(g), s2l(b), 1)
    p.inputs["Base Color"].default_value = col
    p.inputs["Metallic"].default_value = met; p.inputs["Roughness"].default_value = rug
    if lum > 0:
        p.inputs["Emission Color"].default_value = col; p.inputs["Emission Strength"].default_value = lum
    if nom in ("glace", "verre_nucleaire", "lithium_cristal"):     # icône : un peu de transparence
        p.inputs["Transmission Weight"].default_value = 0.6
    MATS[nom] = m
    return m

# ================================================================== primitives (cm, Z vers le haut)
PARTS = []
def _fin(o, m, lisse, group):
    o.data.materials.clear(); o.data.materials.append(mat(m))
    for p in o.data.polygons: p.use_smooth = lisse
    (PARTS if group is None else group).append(o)
    return o

def box(sx, sy, sz, loc, m, rot=(0, 0, 0), biseau=0.0, group=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = (sx, sy, sz)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if biseau > 0:
        md = o.modifiers.new("b", "BEVEL"); md.width = biseau; md.segments = 2; md.limit_method = "ANGLE"
        bpy.ops.object.modifier_apply(modifier=md.name)
    return _fin(o, m, False, group)

def cyl(r, h, loc, m, rot=(0, 0, 0), verts=24, biseau=0.0, r2=None, group=None, lisse=True):
    if r2 is None:
        bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=h, vertices=verts, location=loc, rotation=rot)
    else:
        bpy.ops.mesh.primitive_cone_add(radius1=r, radius2=r2, depth=h, vertices=verts, location=loc, rotation=rot)
    o = bpy.context.object
    if biseau > 0:
        md = o.modifiers.new("b", "BEVEL"); md.width = biseau; md.segments = 2; md.limit_method = "ANGLE"
        bpy.ops.object.modifier_apply(modifier=md.name)
    o = _fin(o, m, lisse, group)
    if lisse: _bords_vifs(o)
    return o

def sphere(r, loc, m, seg=24, scale=(1, 1, 1), group=None):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=seg, ring_count=seg // 2, location=loc)
    o = bpy.context.object; o.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return _fin(o, m, True, group)

def tore(R, r, loc, m, rot=(0, 0, 0), seg=32, mseg=12, group=None):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=seg, minor_segments=mseg, location=loc, rotation=rot)
    return _fin(bpy.context.object, m, True, group)

def lathe(profil, m, loc=(0, 0, 0), cotes=32, rot=(0, 0, 0), lisse=True, group=None):
    """Révolution autour de Z : profil = [(z, r)], du bas vers le haut ; r = 0 ferme le bout."""
    me = bpy.data.meshes.new("lathe"); bm = bmesh.new()
    anneaux = []
    for z, r in profil:
        if r < 1e-4: anneaux.append([bm.verts.new((0, 0, z))])
        else: anneaux.append([bm.verts.new((r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes), z)) for k in range(cotes)])
    for a, b in zip(anneaux, anneaux[1:]):
        for k in range(cotes):
            if len(a) == 1 and len(b) == 1: continue
            if len(a) == 1: bm.faces.new((a[0], b[k], b[(k + 1) % cotes]))
            elif len(b) == 1: bm.faces.new((a[k], a[(k + 1) % cotes], b[0]))
            else: bm.faces.new((a[k], a[(k + 1) % cotes], b[(k + 1) % cotes], b[k]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("lathe", me); SC.collection.objects.link(o)
    o.location = loc; o.rotation_euler = rot
    o = _fin(o, m, lisse, group)
    if lisse: _bords_vifs(o)
    return o

def _bords_vifs(o, angle=50):
    """Arêtes à plus de `angle` degrés : vives (lissage par groupes à l'export FBX)."""
    bm = bmesh.new(); bm.from_mesh(o.data)
    for e in bm.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(angle): e.smooth = False
    bm.to_mesh(o.data); bm.free()

def roche(taille, loc, m, graine=0, details=3, relief=0.28, freq=1.6, plat=True, rot_z=0.0, group=None, lisse=False):
    """Caillou à facettes (comme les minerais du jeu) : icosphère déformée, dessous aplati."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=details, radius=1, location=(0, 0, 0))
    o = bpy.context.object
    off = Vector((graine * 7.13, graine * 3.71, graine * 5.19))
    for v in o.data.vertices:
        d = noise.noise(v.co * freq + off) * 0.6 + noise.noise(v.co * freq * 2.7 + off) * 0.3
        v.co = v.co * (1 + relief * d)
        v.co.x *= taille[0] / 2; v.co.y *= taille[1] / 2; v.co.z *= taille[2] / 2
    if plat:
        zmin = -taille[2] * 0.32
        for v in o.data.vertices:
            if v.co.z < zmin: v.co.z = zmin
        for v in o.data.vertices: v.co.z -= zmin
    o.location = loc; o.rotation_euler = (0, 0, rot_z)
    return _fin(o, m, lisse, group)

def tas(R, h, loc, m, graine=0, bosses=0.12, group=None):
    """Tas de poudre : dôme bosselé posé à plat."""
    anneaux, cotes = 10, 36
    me = bpy.data.meshes.new("tas"); bm = bmesh.new()
    off = Vector((graine * 3.1, graine * 1.7, 0))
    rings = []
    for i in range(anneaux + 1):
        t = i / anneaux; r = R * (1 - t)
        z = h * (1 - (1 - t) ** 1.7)
        ring = []
        for k in range(cotes if i < anneaux else 1):
            a = 2 * math.pi * k / cotes
            p = Vector((r * math.cos(a), r * math.sin(a), 0))
            d = noise.noise(p * (2.2 / R) + off)
            rr = 1 + bosses * d * (0.4 + t)
            ring.append(bm.verts.new((p.x * rr, p.y * rr, max(0, z + h * bosses * d * (1 - t) * 0.8))))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for k in range(cotes):
            if len(b) == 1: bm.faces.new((a[k], a[(k + 1) % cotes], b[0]))
            else: bm.faces.new((a[k], a[(k + 1) % cotes], b[(k + 1) % cotes], b[k]))
    bm.faces.new(list(reversed(rings[0])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("tas", me); SC.collection.objects.link(o); o.location = loc
    return _fin(o, m, True, group)

def cristal(longueur, r, base, direction, m, cotes=6, pointe=0.3, group=None):
    """Prisme à pointe, posé sur `base`, orienté selon `direction`."""
    corps = longueur * (1 - pointe)
    prof = [(0, r * 0.85), (corps, r), (longueur, 0)]
    o = lathe([(0, 0)] + prof, m, cotes=cotes, lisse=False, group=group)
    d = Vector(direction).normalized()
    o.rotation_euler = d.to_track_quat("Z", "Y").to_euler(); o.location = base
    return o

def lingot(L, l, h, loc, m, rot_z=0.0, group=None):
    """Lingot trapézoïdal (dessus plus petit)."""
    me = bpy.data.meshes.new("lingot"); bm = bmesh.new()
    t = 0.78
    pts = [(-L / 2, -l / 2, 0), (L / 2, -l / 2, 0), (L / 2, l / 2, 0), (-L / 2, l / 2, 0),
           (-L * t / 2, -l * t / 2, h), (L * t / 2, -l * t / 2, h), (L * t / 2, l * t / 2, h), (-L * t / 2, l * t / 2, h)]
    v = [bm.verts.new(p) for p in pts]
    for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
        bm.faces.new([v[i] for i in f])
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("lingot", me); SC.collection.objects.link(o)
    o.location = loc; o.rotation_euler = (0, 0, rot_z)
    bpy.context.view_layer.objects.active = o
    md = o.modifiers.new("b", "BEVEL"); md.width = 1.2; md.segments = 2
    with bpy.context.temp_override(object=o, active_object=o):
        bpy.ops.object.modifier_apply(modifier=md.name)
    return _fin(o, m, False, group)

def prisme_hex(r, h, loc, m, rot=(0, 0, 0), group=None):
    return cyl(r, h, loc, m, rot=rot, verts=6, biseau=0.6, lisse=False, group=group)

def bouteille(r, h, corps, bande, loc=(0, 0, 0), group=None):
    """Bouteille de gaz : fût, épaule bombée, robinet, bande de couleur."""
    z0 = loc[2]
    lathe([(0, 0), (0, r * 0.92), (1.5, r), (h * 0.72, r), (h * 0.85, r * 0.75), (h * 0.9, r * 0.38), (h * 0.9, 0)], corps,
          loc=(loc[0], loc[1], z0), group=group)
    cyl(r * 1.01, h * 0.08, (loc[0], loc[1], z0 + h * 0.55), bande, group=group)
    cyl(r * 0.3, h * 0.07, (loc[0], loc[1], z0 + h * 0.93), "acier", group=group)
    cyl(r * 0.12, r * 0.9, (loc[0] + r * 0.3, loc[1], z0 + h * 0.95), "chrome", rot=(0, math.pi / 2, 0), group=group)
    tore(r * 0.32, r * 0.06, (loc[0], loc[1], z0 + h * 1.0), "rouge_peint", group=group)

# ------------------------------------------------------------------ outils de composition
def boulons(cx, cy, z, R, n, m="chrome", r=1.1, group=None):
    for k in range(n):
        a = 2 * math.pi * k / n
        cyl(r, 1.0, (cx + R * math.cos(a), cy + R * math.sin(a), z), m, verts=8, group=group)

def capsule_corps(R, L, loc, m_corps, axe="X", group=None):
    """Capsule horizontale (cylindre + demi-sphères), axe X."""
    rot = (0, math.pi / 2, 0) if axe == "X" else (0, 0, 0)
    prof = []
    n = 8
    for i in range(n + 1):
        a = math.pi / 2 * (1 - i / n)
        prof.append((-L / 2 - R * math.sin(a), R * math.cos(a)))
    for i in range(n + 1):
        a = math.pi / 2 * i / n
        prof.append((L / 2 + R * math.sin(a), R * math.cos(a)))
    return lathe(prof, m_corps, loc=loc, rot=rot, group=group)

# ================================================================== les objets solides
OBJ = {}
def objet(nom):
    def deco(f):
        OBJ[nom] = f; return f
    return deco

R = random.Random
@objet("Lithium")
def _():
    roche((44, 38, 30), (0, 0, 0), "lithium_roche", graine=1)
    for d, b in (((0.3, -0.2, 1), (4, -3, 18)), ((-0.5, 0.4, 0.8), (-6, 5, 15)), ((0.6, 0.6, 0.6), (8, 7, 12))):
        cristal(14, 3.2, b, d, "lithium_cristal")

@objet("TerresRares")
def _():
    roche((46, 40, 30), (0, 0, 0), "terres_roche", graine=2)
    rnd = R(2)
    for _ in range(7):
        a = rnd.uniform(0, 6.28); r = rnd.uniform(4, 16)
        roche((7, 6, 6), (r * math.cos(a), r * math.sin(a), rnd.uniform(14, 22)), "terres_eclat", graine=rnd.randint(1, 99), details=1, plat=False)

@objet("Laitier")
def _():
    rnd = R(3)
    for i, (x, y, s) in enumerate(((0, 0, 30), (-14, 9, 18), (13, -8, 20), (6, 13, 14))):
        roche((s, s * 0.9, s * 0.7), (x, y, 0), "laitier", graine=10 + i, relief=0.45, freq=2.4)

@objet("BoueRouge")
def _():
    tas(23, 16, (0, 0, 0), "boue_rouge", graine=4, bosses=0.2)

@objet("Bore")
def _():
    roche((40, 34, 28), (0, 0, 0), "bore", graine=5, details=1, relief=0.35)
    roche((18, 15, 14), (15, 10, 0), "bore", graine=6, details=1, relief=0.3)

@objet("Thorium")
def _():
    roche((42, 38, 30), (0, 0, 0), "thorium", graine=7, details=2, relief=0.22)
    rnd = R(7)
    for _ in range(6):
        a = rnd.uniform(0, 6.28); r = rnd.uniform(5, 15)
        sphere(1.6, (r * math.cos(a), r * math.sin(a), rnd.uniform(16, 24)), "lum_vert", seg=8)

@objet("Glace")
def _():
    box(20, 20, 18, (-6, -4, 9), "glace", biseau=2.5, rot=(0, 0, 0.2))
    box(18, 18, 16, (12, 6, 8), "glace", biseau=2.5, rot=(0, 0, -0.35))
    box(16, 16, 14, (2, 3, 24), "glace", biseau=2.5, rot=(0.15, 0.1, 0.6))

@objet("GlaceCarbonique")
def _():
    for i, (x, y, z, a) in enumerate(((-9, -6, 6, 0.1), (9, -5, 6, -0.2), (0, 9, 6, 0.4), (0, 0, 18, 0.9))):
        box(22, 10, 12, (x, y, z), "glace_carbo", biseau=1.5, rot=(0, 0, a))
    for i, (x, y, z, r) in enumerate(((10, 8, 22, 5), (-11, 5, 18, 4), (3, -9, 22, 3.5))):
        sphere(r, (x, y, z), "plastique_blanc", seg=12, scale=(1, 1, 0.7))

@objet("AimantPermanent")
def _():
    # aimant en U au néodyme : branches nickelées, pôles rouge / bleu
    tore(13, 5.5, (0, 0, 22), "chrome", rot=(math.pi / 2, 0, 0), seg=40)
    cutter = box(40, 20, 22, (0, 0, 11), "chrome")
    o = PARTS[-2]
    bo = o.modifiers.new("c", "BOOLEAN"); bo.object = cutter; bo.operation = "DIFFERENCE"
    with bpy.context.temp_override(object=o, active_object=o):
        bpy.ops.object.modifier_apply(modifier=bo.name)
    PARTS.remove(cutter); bpy.data.objects.remove(cutter, do_unlink=True)
    for x, m in ((-13, "rouge_peint"), (13, "bleu_peint")):
        cyl(5.5, 14, (x, 0, 15), "chrome", verts=24)
        cyl(5.6, 6, (x, 0, 5), m, verts=24)
        cyl(5.65, 1.0, (x, 0, 2.4), "fer_sombre", verts=24)
    box(9, 6, 3, (0, 0, 32), "acier", biseau=0.6)

@objet("AimantSupra")
def _():
    lathe([(0, 12), (0, 22), (4, 23), (12, 23), (16, 22), (16, 12), (12, 11), (4, 11), (0, 12)], "chrome", cotes=48, lisse=True)
    tore(17, 3.2, (0, 0, 8), "cuivre", seg=48)
    cyl(23.3, 2.0, (0, 0, 8), "lum_bleu", verts=48)
    for k in range(4):
        a = k * math.pi / 2
        box(6, 5, 18, (25 * math.cos(a), 25 * math.sin(a), 9), "gris_ficsit", rot=(0, 0, a), biseau=0.8)
    cyl(2.2, 10, (0, 25, 21), "acier", rot=(0, 0, 0))

def pastille(coque, joint):
    lathe([(0, 13), (3, 15), (6, 15), (6, 9), (3, 9)], "acier", cotes=32)
    sphere(11, (0, 0, 14), coque, seg=32)
    tore(11.1, 0.9, (0, 0, 14), joint, seg=40, mseg=8)
    tore(11.1, 0.9, (0, 0, 14), joint, rot=(math.pi / 2, 0, 0), seg=40, mseg=8)

@objet("PastilleFusion")
def _(): pastille("bore", "lum_rose")
@objet("PastilleDHe3")
def _(): pastille("plastique_blanc", "lum_turquoise")

@objet("UraniumEnrichi")
def _():
    box(36, 32, 4, (0, 0, 2), "acier", biseau=0.8)
    for i in range(3):
        for j in range(3):
            x, y = (i - 1) * 10.5 + (j % 2) * 2, (j - 1) * 9.5
            cyl(4.2, 10, (x, y, 9), "uranium_oxyde", verts=16)
            cyl(3.6, 0.5, (x, y, 14.2), "lum_vert", verts=16)

@objet("ArcheCoque")
def _():
    # section de coque : panneau cintré (60°) en alliage, nervures orange, rivets
    R0, ep, h = 60, 6, 34
    prof = []
    me = bpy.data.meshes.new("coque"); bm = bmesh.new()
    n = 16; a0 = math.radians(60)
    inner, outer = [], []
    for i in range(n + 1):
        a = -a0 / 2 + a0 * i / n
        for (lst, rr) in ((inner, R0), (outer, R0 + ep)):
            lst.append((bm.verts.new((rr * math.sin(a), rr * math.cos(a) - R0, 0)), bm.verts.new((rr * math.sin(a), rr * math.cos(a) - R0, h))))
    for i in range(n):
        for lst, s in ((inner, -1), (outer, 1)):
            q = [lst[i][0], lst[i + 1][0], lst[i + 1][1], lst[i][1]]
            bm.faces.new(q if s > 0 else list(reversed(q)))
        bm.faces.new((inner[i][0], inner[i + 1][0], outer[i + 1][0], outer[i][0]))
        bm.faces.new((inner[i][1], outer[i][1], outer[i + 1][1], inner[i + 1][1]))
    for j in (0, n):
        bm.faces.new((inner[j][0], outer[j][0], outer[j][1], inner[j][1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("coque", me); SC.collection.objects.link(o); _fin(o, "alliage_ir", False, None)
    o.location = (0, 6, 0)
    for z in (3, h - 3):
        for i in range(n + 1):
            pass
    for a in (-24, 0, 24):
        ar = math.radians(a)
        box(4, 4, h + 2, ((R0 + ep + 1.5) * math.sin(ar), (R0 + ep + 1.5) * math.cos(ar) - R0 + 6, h / 2), "orange", rot=(0, 0, -ar), biseau=0.6)
    for z in (6, h - 6):
        for a in range(-26, 27, 8):
            ar = math.radians(a)
            sphere(1.1, ((R0 + ep + 0.3) * math.sin(ar), (R0 + ep + 0.3) * math.cos(ar) - R0 + 6, z), "chrome", seg=8)
    box(14, 2, 6, (0, ep + 6 + 0.5, h / 2), "lum_cyan", biseau=0.3)

@objet("ArchePropulseur")
def _():
    lathe([(0, 18), (4, 17), (14, 9), (20, 8), (20, 0)], "fer_sombre", cotes=40)                 # tuyère (vers le bas)
    lathe([(1, 0), (1, 15), (13, 7.5), (19.5, 7)], "lum_violet", cotes=40)                       # intérieur lumineux
    cyl(12, 18, (0, 0, 29), "alliage_ir", verts=32)
    for z in (22, 29, 36):
        tore(12.4, 1.4, (0, 0, z), "cuivre", seg=40)
    cyl(9, 8, (0, 0, 42), "acier", verts=32, r2=6)
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        box(3, 9, 20, (13.5 * math.cos(a), 13.5 * math.sin(a), 30), "orange", rot=(0, 0, a), biseau=0.5)

@objet("ArcheMoteur")
def _():
    lathe([(0, 22), (4, 24), (6, 24), (6, 19), (4, 18), (0, 19)], "acier", cotes=40)              # socle
    tore(20, 3.0, (0, 0, 26), "neodyme", rot=(math.pi / 2, 0, 0), seg=48)
    tore(20, 3.0, (0, 0, 26), "neodyme", rot=(math.pi / 2, 0, math.pi / 2), seg=48)
    sphere(7, (0, 0, 26), "trou_noir", seg=32)
    tore(11, 1.2, (0, 0, 26), "lum_orange", rot=(0.4, 0.2, 0), seg=40, mseg=8)
    tore(14, 0.6, (0, 0, 26), "lum_jaune", rot=(0.4, 0.2, 0), seg=40, mseg=6)
    for k in range(4):
        a = k * math.pi / 2
        box(5, 5, 9, (20 * math.cos(a), 20 * math.sin(a), 6 + 4.5), "orange", rot=(0, 0, a), biseau=0.5)

@objet("ArcheCoeur")
def _():
    s = 32; t = 3
    for x in (-1, 1):
        for y in (-1, 1):
            box(t, t, s, (x * s / 2, y * s / 2, s / 2), "fer_sombre", biseau=0.4)
    for z in (t / 2, s - t / 2):
        for x in (-1, 1):
            box(t, s, t, (x * s / 2, 0, z), "orange", biseau=0.4)
            box(s, t, t, (0, x * s / 2, z), "orange", biseau=0.4)
    sphere(9, (0, 0, s / 2), "lum_blanc", seg=32)
    for r, a in ((12, 0.3), (13.5, 1.3)):
        tore(r, 0.7, (0, 0, s / 2), "lum_cyan", rot=(a, 0.5, 0), seg=40, mseg=6)
    for x in (-1, 1):
        box(1.2, 18, 18, (x * (s / 2 - 2), 0, s / 2), "pcb", biseau=0.2)
        box(1.4, 8, 8, (x * (s / 2 - 2.2), 0, s / 2), "noir_mat")

@objet("MatiereExotique")
def _():
    roche((34, 28, 14), (0, 0, 0), "noir_mat", graine=12, details=2, relief=0.2)
    rnd = R(12)
    for k in range(6):
        a = k * 1.1 + rnd.uniform(-0.2, 0.2)
        d = (math.cos(a) * 0.5, math.sin(a) * 0.5, 1)
        cristal(rnd.uniform(16, 26), rnd.uniform(3, 5), (math.cos(a) * 5, math.sin(a) * 5, 8), d, "exotique")
    cristal(30, 5.5, (0, 0, 8), (0, 0, 1), "exotique")

@objet("ChargeNeutrons")
def _():
    cyl(12, 34, (0, 0, 17), "acier", verts=32, biseau=0.8)
    for z in (2, 32):
        cyl(13, 4, (0, 0, z), "fer_sombre", verts=32, biseau=0.6)
    cyl(12.15, 8, (0, 0, 12), "jaune_danger", verts=32)
    box(3, 1.5, 16, (0, -12, 20), "lum_bleu")
    cyl(4, 4, (0, 0, 35), "chrome", verts=16)

def capsule_tn(fenetre):
    for x in (-1, 1):
        lathe([(0, 0), (0, 13), (8, 12), (12, 8), (14, 0)], "chrome", loc=(x * 4, 0, 14), rot=(0, x * math.pi / 2, 0), cotes=32)
    for x in (-10, 10):
        tore(13.3, 1.6, (x, 0, 14), "cuivre", rot=(0, math.pi / 2, 0), seg=40)
    for x in (-1, 1):
        tore(13.3, 0.8, (x * 4.5, 0, 14), "lum_bleu", rot=(0, math.pi / 2, 0), seg=40, mseg=6)
    if fenetre:
        sphere(5.5, (0, 0, 14), "trou_noir", seg=24)
        tore(8, 1.0, (0, 0, 14), "lum_orange", rot=(0.5, 0.3, 0), seg=40, mseg=8)
    else:
        cyl(9, 8, (0, 0, 14), "fer_sombre", rot=(0, math.pi / 2, 0), verts=32)
    for y in (-1, 1):
        box(36, 3, 3, (0, y * 12, 1.5), "gris_ficsit", biseau=0.4)
        for x in (-14, 14):
            box(3, 3, 10, (x, y * 10, 4), "gris_ficsit", biseau=0.4)

@objet("CapsuleTrouNoir")
def _(): capsule_tn(False)
@objet("TrouNoirEncapsule")
def _(): capsule_tn(True)

@objet("TrouNoir")
def _():
    sphere(10, (0, 0, 22), "trou_noir", seg=40)
    d = tore(18.5, 5.5, (0, 0, 22), "lum_orange", rot=(0.35, 0.15, 0), seg=64, mseg=12)          # disque d'accrétion
    d.scale = (1, 1, 0.12)
    tore(12, 1.6, (0, 0, 22), "lum_jaune", rot=(0.35, 0.15, 0), seg=48, mseg=8)
    tore(26, 0.5, (0, 0, 22), "lum_violet", rot=(1.2, 0.4, 0), seg=48, mseg=6)

@objet("EmetteurLaser")
def _():
    cyl(11, 6, (0, 0, 3), "fer_sombre", verts=32, biseau=0.6)
    for k in range(8):
        a = k * math.pi / 4
        box(1.5, 7, 12, (9 * math.cos(a), 9 * math.sin(a), 12), "alu", rot=(0, 0, a))
    cyl(7, 14, (0, 0, 13), "chrome", verts=24)
    cristal(22, 4.5, (0, 0, 18), (0, 0, 1), "glace", cotes=8, pointe=0.35)
    tore(5.5, 1.0, (0, 0, 20), "lum_cyan", seg=24, mseg=6)

@objet("BatteriePhotonique")
def _():
    box(34, 22, 24, (0, 0, 12), "orange", biseau=1.5)
    box(28, 1.5, 14, (0, -11, 13), "lum_jaune", biseau=0.4)
    for x in (-1, 1):
        box(3, 23, 26, (x * 13, 0, 13), "gris_ficsit", biseau=0.6)
    for x, m in ((-8, "rouge_peint"), (8, "noir_mat")):
        cyl(3, 4, (x, 4, 26), "chrome", verts=16)
        cyl(3.2, 1.5, (x, 4, 24.5), m, verts=16)

@objet("CarbonateLithium")
def _(): tas(22, 15, (0, 0, 0), "poudre_blanche", graine=13)
@objet("OxydeTerresRares")
def _(): tas(22, 15, (0, 0, 0), "poudre_violette", graine=14)

@objet("LingotLithium")
def _(): lingot(40, 18, 11, (0, 0, 0), "lithium_metal")
@objet("LingotNeodyme")
def _(): lingot(40, 18, 11, (0, 0, 0), "neodyme")
@objet("AlliageIrNeutronium")
def _():
    lingot(42, 20, 12, (0, 0, 0), "alliage_ir")
    box(30, 1.2, 1.2, (0, -7.9, 10), "lum_bleu")

@objet("CarbureBore")
def _():
    for i, (x, y, z) in enumerate(((-9, -5, 4), (9, -5, 4), (0, 9, 4), (0, 0, 12))):
        prisme_hex(10, 8, (x, y, z), "carbure_bore", rot=(0, 0, i * 0.3))

@objet("CelluleThorium")
def _():
    box(34, 34, 26, (0, 0, 13), "beton", biseau=1.2)
    for x in (-8, 8):
        for y in (-8, 8):
            cyl(4.5, 4, (x, y, 27), "thorium", verts=16)
            cyl(3.2, 0.6, (x, y, 29.2), "lum_jaune", verts=16)
    box(34.4, 34.4, 4, (0, 0, 6), "jaune_danger")

@objet("Gypse")
def _():
    tas(21, 9, (0, 0, 0), "gypse", graine=15, bosses=0.18)
    rnd = R(15)
    for k in range(5):
        a = k * 1.25 + rnd.uniform(-0.2, 0.2)
        box(4, 9, 15, (math.cos(a) * 6, math.sin(a) * 6, 10), "gypse", rot=(rnd.uniform(-0.5, 0.5), rnd.uniform(-0.5, 0.5), a), biseau=0.5)

@objet("VerreNucleaire")
def _():
    box(36, 26, 20, (0, 0, 10), "verre_nucleaire", biseau=2.0)
    rnd = R(16)
    for _ in range(5):
        roche((5, 4, 4), (rnd.uniform(-12, 12), rnd.uniform(-8, 8), rnd.uniform(5, 15)), "noir_mat", graine=rnd.randint(1, 50), details=1, plat=False)
    box(36.5, 4, 2, (0, 0, 21), "acier")

@objet("DechetsIrradies")
def _():
    lathe([(0, 0), (0, 15), (1, 16), (6, 16), (7, 15.4), (8, 16), (25, 16), (26, 15.4), (27, 16), (32, 16), (33, 15), (33, 0)], "jaune_danger", cotes=36)
    cyl(16.1, 4, (0, 0, 16.5), "noir_mat", verts=36)
    cyl(10, 0.8, (0, 0, 33.2), "lum_vert", verts=24)
    cyl(3, 2, (8, 5, 33.5), "acier", verts=12)

@objet("TigeCuivre")
def _():
    for i, y in enumerate((-6, 6)):
        cyl(4.5, 48, (0, y, 4.5), "cuivre", rot=(0, math.pi / 2, 0), verts=20, biseau=0.6)
    cyl(4.5, 48, (0, 0, 12.3), "cuivre", rot=(0, math.pi / 2, 0), verts=20, biseau=0.6)

@objet("Graphite")
def _():
    for i in range(6):
        box(30 - i, 22 - i * 0.6, 2.6, (i * 0.8, -i * 0.5, 1.3 + i * 2.7), "graphite", rot=(0, 0, i * 0.08), biseau=0.4)

@objet("LaineRoche")
def _():
    cyl(13, 36, (0, 0, 13), "laine_roche", rot=(math.pi / 2, 0, 0), verts=32)
    for y in (-9, 9):
        cyl(13.3, 3, (0, y, 13), "gris_ficsit", rot=(math.pi / 2, 0, 0), verts=32)

@objet("StabilisateurPlasma")
def _():
    tore(17, 5, (0, 0, 9), "nitrure_bore", seg=48, mseg=16)
    for k in range(6):
        a = k * math.pi / 3
        box(8, 12, 12, (17 * math.cos(a), 17 * math.sin(a), 9), "cuivre", rot=(0, 0, a), biseau=0.8)
    tore(11.5, 1.0, (0, 0, 9), "lum_bleu", seg=48, mseg=8)

@objet("NitrureBore")
def _():
    tas(20, 10, (0, 0, 0), "nitrure_bore", graine=17)
    rnd = R(17)
    for _ in range(5):
        a = rnd.uniform(0, 6.28); r = rnd.uniform(4, 14)
        prisme_hex(4.5, 1.4, (r * math.cos(a), r * math.sin(a), 10 - r * 0.5), "nitrure_bore", rot=(rnd.uniform(-0.4, 0.4), rnd.uniform(-0.4, 0.4), rnd.uniform(0, 1)))

for nom, corps in (("BidonOxygene", "g_oxygene"), ("BidonArgon", "g_argon"), ("BidonMethane", "g_methane"),
                   ("BidonHelium", "g_helium"), ("BidonDeuterium", "g_deuterium"), ("BidonTritium", "g_tritium")):
    def f(corps=corps, nom=nom):
        bouteille(12, 44, corps, "plastique_blanc")
        if nom == "BidonTritium":
            cyl(12.1, 2, (0, 0, 18), "jaune_danger")
    OBJ[nom] = f

def bidon_liquide(corps, isole):
    box(30, 18, 30, (0, 0, 15), corps, biseau=2.0)
    if isole:
        for z in (6, 24):
            box(30.6, 18.6, 3, (0, 0, z), "chrome", biseau=0.4)
        box(14, 0.8, 8, (0, -9.2, 15), "lum_bleu")
    box(20, 4, 3, (0, 0, 33), "noir_mat", biseau=0.6)
    for x in (-8, 8):
        box(3, 4, 4, (x, 0, 31), "noir_mat", biseau=0.4)
    cyl(3.5, 4, (10, 4, 31.5), "plastique_blanc", verts=16)

@objet("BidonAzoteLiquide")
def _(): bidon_liquide("l_azote", True)
@objet("BidonEauLourde")
def _(): bidon_liquide("l_eau_lourde", False)

@objet("BlocCompresse")
def _():
    box(32, 32, 28, (0, 0, 14), "beton_sombre", biseau=2.0)
    rnd = R(30)
    for _ in range(9):      # minerais écrasés visibles dans la masse
        f = rnd.choice((0, 1, 2)); sg = rnd.choice((-1, 1)); u, v = rnd.uniform(-11, 11), rnd.uniform(5, 23)
        loc = [(sg * 15.6, u, v), (u, sg * 15.6, v), (u, rnd.uniform(-11, 11), 27.6)][f]
        roche((7, 6, 4), loc, rnd.choice(("bore", "laitier", "terres_roche", "thorium")), graine=rnd.randint(1, 99), details=1, plat=False)
    for y in (-8, 8):
        box(33, 2.5, 1.2, (0, y, 28.4), "acier")
        box(1.2, 2.5, 29, (16.4, y, 14), "acier"); box(1.2, 2.5, 29, (-16.4, y, 14), "acier")

@objet("Neutronium")
def _():
    box(24, 24, 24, (0, 0, 12), "neutronium", biseau=2.5)
    for z in (6, 18):
        box(24.4, 24.4, 0.6, (0, 0, z), "neutronium_veine")
    for x in (-6, 6):
        box(0.6, 24.4, 24.4, (x, 0, 12), "neutronium_veine")

@objet("PlaqueNeutronium")
def _():
    box(42, 30, 6, (0, 0, 3), "beton", biseau=0.8)
    box(40, 28, 4, (0, 0, 8), "neutronium", biseau=0.8)
    box(40.6, 1, 1, (0, -14, 9.5), "neutronium_veine"); box(40.6, 1, 1, (0, 14, 9.5), "neutronium_veine")
    for x in (-17, 17):
        for y in (-11, 11):
            cyl(1.4, 1.2, (x, y, 10.4), "chrome", verts=8)

@objet("Monopole")
def _():
    cyl(9, 4, (0, 0, 2), "fer_sombre", verts=32, biseau=0.6)
    for a in (0, math.pi / 3, 2 * math.pi / 3):
        tore(12, 1.1, (0, 0, 16), "chrome", rot=(math.pi / 2, 0, a), seg=48, mseg=8)
    sphere(6.5, (0, 0, 16), "lum_rouge", seg=32)
    cyl(1.5, 5, (0, 0, 5), "chrome", verts=12)

@objet("BobineMonopolaire")
def _():
    cyl(5, 40, (0, 0, 11), "fer_sombre", rot=(0, math.pi / 2, 0), verts=24)
    for i in range(9):
        tore(8.5, 2.2, (-14 + i * 3.5, 0, 11), "cuivre", rot=(0, math.pi / 2, 0), seg=32, mseg=10)
    for x in (-20, 20):
        cyl(10.5, 2.5, (x, 0, 11), "gris_ficsit", rot=(0, math.pi / 2, 0), verts=32)
        sphere(3.2, (x * 1.08, 0, 11), "lum_rouge", seg=16)
    box(40, 14, 2, (0, 0, 1), "acier", biseau=0.4)

@objet("MatiereEtrange")
def _():
    rnd = R(31)
    pts = [(0, 0, 0, 16), (11, 4, 0, 11), (-10, 6, 0, 10), (2, -11, 0, 10), (-3, 2, 12, 11)]
    for i, (x, y, z, s) in enumerate(pts):
        box(s, s, s, (x, y, z + s / 2), "matiere_etrange", rot=(rnd.uniform(-0.3, 0.3), rnd.uniform(-0.3, 0.3), rnd.uniform(0, 1.5)), biseau=0.4)

@objet("BlindageEtrange")
def _():
    box(44, 32, 7, (0, 0, 3.5), "neutronium", biseau=1.0)
    box(40, 28, 4, (0, 0, 9), "neutronium", biseau=1.0)
    for y in (-6, 6):
        box(40.6, 1.2, 1.2, (0, y, 11), "matiere_etrange")
    for x in (-19, 19):
        for y in (-13, 13):
            cyl(1.6, 1.4, (x, y, 11.6), "chrome", verts=8)

@objet("ProcesseurQuarks")
def _():
    box(38, 38, 2.4, (0, 0, 1.2), "pcb", biseau=0.3)
    box(20, 20, 3, (0, 0, 3.9), "noir_mat", biseau=0.5)
    box(12, 12, 1, (0, 0, 5.9), "matiere_etrange")
    for k in range(4):
        for i in range(8):
            t = -14 + i * 4
            x, y = ((t, 17), (t, -17), (17, t), (-17, t))[k]
            box(2, 2, 0.8, (x, y, 2.8), "or")
    for x, y in ((-14, -14), (14, 14), (14, -14), (-14, 14)):
        cyl(1.4, 1, (x, y, 2.9), "chrome", verts=8)

@objet("StabilisateurChamp")
def _():
    capsule_corps(8, 16, (0, 0, 13), "chrome")
    for x in (-1, 1):
        for i in range(4):
            tore(9.2, 1.6, (x * (6 + i * 3.2), 0, 13), "cuivre", rot=(0, math.pi / 2, 0), seg=32, mseg=8)
    tore(13, 2.4, (0, 0, 13), "nitrure_bore", rot=(0, math.pi / 2, 0), seg=40)
    tore(13, 0.9, (0, 0, 13), "lum_bleu", rot=(0, math.pi / 2, 0), seg=40, mseg=6)
    sphere(4.5, (0, 0, 13), "trou_noir", seg=20)
    for y in (-1, 1):
        box(40, 3, 3, (0, y * 10, 1.5), "gris_ficsit", biseau=0.4)
        for x in (-12, 12):
            box(3, 3, 8, (x, y * 9, 4), "gris_ficsit", biseau=0.4)

@objet("Iridium")
def _():
    for i, (x, y, s) in enumerate(((0, 0, 24), (-13, 8, 14), (12, -7, 15), (7, 12, 11))):
        roche((s, s * 0.85, s * 0.7), (x, y, 0), "iridium", graine=40 + i, details=2, relief=0.3)

@objet("PoussiereEtoile")
def _():
    tas(22, 13, (0, 0, 0), "poussiere_etoile", graine=18)
    rnd = R(18)
    for _ in range(14):
        a = rnd.uniform(0, 6.28); r = rnd.uniform(0, 18)
        z = 13 * (1 - (r / 22) ** 1.7) if r < 22 else 0
        sphere(0.9, (r * math.cos(a), r * math.sin(a), z + 0.3), "lum_etoile", seg=8)

@objet("CristalStellaire")
def _():
    roche((24, 20, 8), (0, 0, 0), "fer_sombre", graine=50, details=2, relief=0.15)
    cristal(30, 5, (0, 0, 4), (0, 0, 1), "lum_etoile", cotes=6, pointe=0.35)
    for k in range(5):
        a = k * 2 * math.pi / 5
        cristal(17, 3.2, (math.cos(a) * 4, math.sin(a) * 4, 4), (math.cos(a) * 0.7, math.sin(a) * 0.7, 1), "lithium_cristal", cotes=6)

@objet("Antimatiere")
def _():
    cyl(13, 4, (0, 0, 2), "fer_sombre", verts=32, biseau=0.6)
    cyl(13, 3, (0, 0, 30), "fer_sombre", verts=32, biseau=0.6)
    for k in range(3):
        a = k * 2 * math.pi / 3
        cyl(1.4, 26, (11 * math.cos(a), 11 * math.sin(a), 16), "chrome", verts=10)
    for z in (7, 25):
        tore(9.5, 1.5, (0, 0, z), "cuivre", seg=32)
    sphere(4.5, (0, 0, 16), "lum_blanc", seg=24)
    tore(6.5, 0.4, (0, 0, 16), "lum_cyan", rot=(0.6, 0, 0), seg=32, mseg=6)

@objet("ChargePropulsion")
def _():
    for z, h in ((2.5, 5), (14.5, 5)):
        box(34, 26, h, (0, 0, z), "neutronium", biseau=0.8)
    box(28, 20, 7, (0, 0, 8.5), "lum_cyan", biseau=0.3)
    for x in (-15, 15):
        for y in (-11, 11):
            cyl(1.8, 19, (x, y, 9), "chrome", verts=10)
    box(10, 2, 1, (0, -13.4, 15), "jaune_danger")

@objet("CapsuleOrbitale")
def _():
    lathe([(0, 0), (0, 20), (2, 21), (4, 20), (24, 11), (27, 9), (27, 0)], "orange", cotes=40)
    lathe([(-0.01, 0), (-0.01, 20.5), (1.5, 21.3), (3, 20.6)], "noir_mat", cotes=40)
    tore(21.2, 0.8, (0, 0, 2.5), "acier", seg=40, mseg=6)
    cyl(9.5, 3, (0, 0, 28), "gris_ficsit", verts=32)
    o = box(6, 1, 5, (0, -15.6, 13), "lum_cyan", rot=(math.radians(-24), 0, 0))
    for k in range(3):
        a = k * 2 * math.pi / 3
        box(2.5, 2.5, 18, (17 * math.cos(a), 17 * math.sin(a), 11), "gris_ficsit", rot=(0, 0, a))

@objet("SondeExtraction")
def _():
    cyl(10, 16, (0, 0, 16), "orange", verts=8, biseau=0.8)
    cyl(10.3, 2, (0, 0, 22), "gris_ficsit", verts=8)
    lathe([(0, 0), (0, 2), (6, 11), (6.5, 11.5), (6.5, 0)], "plastique_blanc", loc=(0, 0, 24), cotes=32)
    cyl(0.8, 8, (0, 0, 28), "acier", verts=8)
    sphere(1.4, (0, 0, 32), "lum_rouge", seg=10)
    cyl(5, 6, (0, 0, 5), "acier", verts=16, r2=2)
    cristal(6, 2, (0, 0, 2), (0, 0, -1), "chrome", cotes=8, pointe=0.8)
    for k in range(3):
        a = k * 2 * math.pi / 3 + 0.5
        o = cyl(1.2, 18, (13 * math.cos(a), 13 * math.sin(a), 9), "acier", verts=8)
        o.rotation_euler = (Vector((math.cos(a), math.sin(a), -1.4)).to_track_quat("Z", "Y")).to_euler()
        cyl(3, 1.2, (19 * math.cos(a), 19 * math.sin(a), 0.6), "caoutchouc", verts=12)

# ================================================================== fluides (icône seulement)
FLUIDES = {
    # liquides : goutte ; gaz : nuage
    "EauLourde": ("L", (70, 110, 200), 0), "AzoteLiquide": ("L", (200, 230, 255), 0), "EauChaude": ("L", (230, 120, 60), 0),
    "SaumureLithium": ("L", (200, 220, 235), 0), "SolutionTerresRares": ("L", (170, 110, 190), 0),
    "AcideBorique": ("L", (230, 235, 210), 0), "CarburantOxygene": ("L", (240, 170, 80), 0),
    "AirAmbiant": ("G", (220, 230, 240), 0), "Oxygene": ("G", (120, 190, 255), 0), "Plasma": ("G", (255, 90, 220), 3),
    "Hydrogene": ("G", (235, 240, 255), 0), "Ammoniac": ("G", (170, 220, 200), 0), "Argon": ("G", (190, 120, 255), 0),
    "GazToxique": ("G", (150, 200, 60), 0), "Deuterium": ("G", (255, 150, 200), 0), "Tritium": ("G", (120, 255, 150), 0.8),
    "Helium": ("G", (255, 240, 150), 0), "GazHelium": ("G", (240, 220, 160), 0), "CO2": ("G", (170, 170, 170), 0),
    "Methane": ("G", (140, 200, 230), 0), "UF6": ("G", (200, 255, 120), 0.5), "MethaneBrut": ("G", (110, 140, 120), 0),
    "PlasmaQG": ("G", (255, 190, 70), 3), "Helium3": ("G", (200, 255, 230), 0.4),
}

def mat_fluide(nom, rgb, lum, gaz):
    m = bpy.data.materials.new("FL_" + nom); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    col = tuple(s2l(c) for c in rgb) + (1,)
    p.inputs["Base Color"].default_value = col
    p.inputs["Roughness"].default_value = 0.35 if gaz else 0.05
    p.inputs["Coat Weight"].default_value = 0.0 if gaz else 1.0
    if not gaz: p.inputs["Transmission Weight"].default_value = 0.35
    if gaz: p.inputs["Subsurface Weight"].default_value = 0.3
    if lum:
        p.inputs["Emission Color"].default_value = col; p.inputs["Emission Strength"].default_value = lum
    return m

def fait_fluide(nom):
    genre, rgb, lum = FLUIDES[nom]
    m = mat_fluide(nom, rgb, lum, genre == "G")
    objs = []
    if genre == "L":
        prof = []
        for i in range(17):                  # bas de la goutte : sphère de 16 cm jusqu'à 40°
            th = math.radians(-90 + 130 * i / 16)
            prof.append((16 + 16 * math.sin(th), 16 * math.cos(th)))
        z0, r0 = prof[-1]
        for i in range(1, 11):               # pointe
            t = i / 10
            prof.append((z0 + (46 - z0) * t, r0 * (1 - t) ** 1.25))
        prof[0] = (0, 0)
        o = lathe(prof, "acier", cotes=48, group=objs); o.data.materials[0] = m
        o2 = sphere(4, (-6, -9, 22), "plastique_blanc", seg=16, scale=(0.6, 0.6, 1), group=objs)
        o2.data.materials[0] = mat_fluide(nom + "_reflet", (255, 255, 255), 2.0, False)
    else:
        rnd = R(sum(map(ord, nom)))
        for (x, y, z, r) in ((0, 0, 18, 15), (-13, 3, 13, 10), (13, -2, 12, 10.5), (4, 9, 27, 10), (-6, -8, 26, 9), (9, -9, 24, 8)):
            o = sphere(r * rnd.uniform(0.92, 1.08), (x, y, z), "acier", seg=32, group=objs); o.data.materials[0] = m
    return objs

# ================================================================== export et rendu
def joint(objs, nom):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    o = bpy.context.object; o.name = nom; o.data.name = nom
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    # origine : centre du dessous (posé sur le tapis)
    xs = [v.co.x for v in o.data.vertices]; ys = [v.co.y for v in o.data.vertices]; zs = [v.co.z for v in o.data.vertices]
    o.data.transform(Matrix.Translation((-(min(xs) + max(xs)) / 2, -(min(ys) + max(ys)) / 2, -min(zs))))
    return o

def export_fbx(o, nom):
    """Copie : UV de chaque face = centre de la case de son matériau, un seul emplacement « MI_PFObjets »."""
    c = o.copy(); c.data = o.data.copy(); SC.collection.objects.link(c)
    me = c.data
    noms = [m.name[3:] for m in me.materials]
    while me.uv_layers: me.uv_layers.remove(me.uv_layers[0])
    me.uv_layers.new(name="UVMap")
    bm = bmesh.new(); bm.from_mesh(me)
    uv = bm.loops.layers.uv.active
    for f in bm.faces:
        u, v = cell_uv(noms[f.material_index])
        for l in f.loops: l[uv].uv = (u, v)
        f.material_index = 0
    bm.to_mesh(me); bm.free()
    me.materials.clear()
    pm = bpy.data.materials.get("MI_PFObjets") or bpy.data.materials.new("MI_PFObjets")
    me.materials.append(pm)
    bpy.ops.object.select_all(action="DESELECT"); c.select_set(True); bpy.context.view_layer.objects.active = c
    bpy.ops.export_scene.fbx(filepath=os.path.join(ICI, "SM_%s.fbx" % nom), use_selection=True, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE",
                             add_leaf_bones=False, bake_anim=False)
    bpy.data.objects.remove(c, do_unlink=True)

BILAN = {}
def bilan(o, nom):
    pts = [o.matrix_world @ v.co for v in o.data.vertices]
    mn = [min(p[i] for p in pts) for i in range(3)]; mx = [max(p[i] for p in pts) for i in range(3)]
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    BILAN[nom] = (tris, [round(mx[i] - mn[i]) for i in range(3)], round(mn[2], 1))
    print("BILAN", nom, "triangles", tris, "taille", BILAN[nom][1], "zmin", BILAN[nom][2])

# éclairage et caméra : comme les icônes des bâtiments (icones.py)
from bpy_extras.object_utils import world_to_camera_view
SC.render.engine = "CYCLES"; SC.cycles.device = "CPU"; SC.cycles.samples = 48; SC.cycles.use_denoising = True
SC.render.film_transparent = True
SC.render.resolution_x = SC.render.resolution_y = 512
if os.environ.get("PF_APERCU") == "1":      # planche rapide
    SC.render.resolution_x = SC.render.resolution_y = 200; SC.cycles.samples = 12
SC.render.image_settings.file_format = "PNG"; SC.render.image_settings.color_mode = "RGBA"
SC.view_settings.view_transform = "Standard"; SC.view_settings.look = "Medium High Contrast"
w = bpy.data.worlds.new("Ciel"); SC.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.8, 0.84, 0.9, 1)
w.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(40), math.radians(-20), math.radians(-35)))
bpy.context.object.data.energy = 3.5; bpy.context.object.data.angle = math.radians(10)
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(110), 0, math.radians(150)))
bpy.context.object.data.energy = 1.2
bpy.ops.object.camera_add(); CAM = bpy.context.object; SC.camera = CAM
CAM.data.lens = 85; CAM.data.sensor_width = 36; CAM.data.clip_start = 0.5; CAM.data.clip_end = 1e5

def rendu(objs, nom, direction=(1.0, -0.95, 0.75), remplissage=0.9):
    d = Vector(direction).normalized()
    rot = (-d).to_track_quat("-Z", "Y"); CAM.rotation_euler = rot.to_euler()
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ v.co for o in objs for v in o.data.vertices]
    centre = sum(pts, Vector()) / len(pts); dist = max((p - centre).length for p in pts) * 8
    M3 = rot.to_matrix(); droite = M3 @ Vector((1, 0, 0)); haut = M3 @ Vector((0, 1, 0)); dec = Vector()
    for _ in range(8):
        CAM.location = centre + dec + d * dist; bpy.context.view_layer.update()
        ndc = [world_to_camera_view(SC, CAM, p) for p in pts]
        x0 = min(p.x for p in ndc); x1 = max(p.x for p in ndc); y0 = min(p.y for p in ndc); y1 = max(p.y for p in ndc)
        larg = dist * CAM.data.sensor_width / CAM.data.lens
        dec += droite * ((x0 + x1) / 2 - 0.5) * larg + haut * ((y0 + y1) / 2 - 0.5) * larg
        dist *= max(x1 - x0, y1 - y0) / remplissage
    CAM.location = centre + dec + d * dist; bpy.context.view_layer.update()
    SC.render.filepath = os.path.join(OUT_ICONES, "T_%s.png" % nom)
    bpy.ops.render.render(write_still=True)
    print("ICONE", nom)

ecrit_palette()
FAITS = []
for nom, f in OBJ.items():
    if SEULS and nom not in SEULS: continue
    PARTS.clear(); f()
    o = joint(list(PARTS), "SM_" + nom)
    bilan(o, nom); export_fbx(o, nom)
    if not SANS_RENDU: rendu([o], nom)
    o.hide_render = True; FAITS.append(nom)
for nom in FLUIDES:
    if SEULS and nom not in SEULS: continue
    PARTS.clear(); objs = fait_fluide(nom)
    if not SANS_RENDU: rendu(objs, nom, remplissage=0.86)
    for o in objs: o.hide_render = True
    FAITS.append(nom)
print("FAITS", len(FAITS))
