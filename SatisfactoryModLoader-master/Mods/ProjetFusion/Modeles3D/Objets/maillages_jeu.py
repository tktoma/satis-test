"""Maillages des objets solides du mod dans le style du jeu (2026-12-21, 2e version).
Chaque objet reprend le maillage de tapis d'un objet du jeu proche (même correspondance que les icônes,
icones_jeu.py) et une texture de couleur recoloriée à partir de celle du jeu.
Les cartes de relief (Normal) et de réflexion (R = métal, G = rugosité) ne sont pas copiées : le matériau
du mod les prend directement dans le jeu (chemins /Game/... notés dans objets_jeu.json).

Lancement (module bpy) :
  python3 maillages_jeu.py -- <extraction PFExtract (dossier objets/)> <icônes du jeu (png)> <icônes du mod> [Nom ...]
L'extraction vient de Outils/PFExtract/extrait_bases.py (maillages OBJ avec UV, textures en png, bases.json).
Écrit dans ce dossier :
  SM_<Nom>.fbx            maillage (cm, Z en haut, origine du jeu) ; un emplacement de matériau par section
  T_<Nom>_BC.png          couleur recoloriée (512 px, sRGB) pour chaque emplacement texturé (T_<Nom>_BC2.png pour le 2e)
  objets_jeu.json         pour Outils/pf_objets.py : par objet, ses emplacements (texture du mod, cartes du jeu,
                          couleur unie, métal, rugosité, lumière)
  apercu_objets.png       planche de contrôle (rendu de chaque maillage à côté de son icône)
"""
import bpy, bmesh, math, os, sys, json
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from mathutils import Vector

ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, ICI)
import icones_jeu as IJ

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
EXT, ICO_JEU, ICO_MOD = ARGS[0], ARGS[1], ARGS[2]
SEULS = set(ARGS[3:])
TMP = "/tmp/pf_maillages"; os.makedirs(TMP, exist_ok=True)
BASES = json.load(open(os.path.join(EXT, "bases.json")))
IJ.SRC = ICO_JEU

FLUIDES = {n for n, (b, o) in IJ.ICONES.items() if b in ("LiquidBiofuel", "NitrogenGas")}
# maillage pris ailleurs que la base de l'icône (l'icône du trou noir part du cristal quantique,
# qui a le même maillage que la matière noire)
MAILLAGE = {"TrouNoir": "DarkMatter"}

# emplacements sans texture dans le jeu (matériaux spéciaux) : couleur unie
# (couleur sRGB, métal, rugosité, lumière) ; None = couleur tirée de l'icône
UNI = {
    ("MatiereExotique", 1): ((255, 70, 200), 0.0, 0.2, 3.0),
    ("TrouNoir", 1): ((4, 2, 8), 0.0, 0.05, 0.0),
    ("Neutronium", 1): ((60, 110, 255), 0.6, 0.25, 0.6),
    ("Neutronium", 2): ((60, 110, 255), 0.6, 0.25, 0.6),
    ("MatiereEtrange", 0): ((60, 170, 50), 0.1, 0.25, 0.25),
    ("Monopole", 0): ((235, 130, 110), 0.5, 0.3, 0.35),
    ("AlliageIrNeutronium", 0): ((120, 80, 200), 1.0, 0.3, 0.0),
    ("CarbureBore", 0): ((40, 42, 48), 0.9, 0.35, 0.0),
    ("CarbureBore", 1): ((40, 42, 48), 0.9, 0.35, 0.0),
    ("Graphite", 0): ((18, 19, 22), 0.2, 0.6, 0.0),
    ("PlaqueNeutronium", 0): ((40, 60, 140), 1.0, 0.25, 0.0),
    ("ProcesseurQuarks", 0): ((60, 150, 60), 0.6, 0.4, 0.3),
    ("ArcheCoeur", 0): ((150, 165, 170), 0.85, 0.35, 0.0),
}
# recoloriage forcé : "ops" (mêmes opérations que l'icône, masques de zone retirés) ou "transfert"
# (couleurs de l'icône du mod rangées par luminance)
# ou une rampe (sombre, moyen, clair) appliquée à toute la texture
MODE = {"TigeCuivre": ((80, 36, 18), (205, 112, 62), (252, 196, 156))}

def png(nom):
    p = os.path.join(EXT, "tex", nom + ".png")
    return p if os.path.exists(p) else None

def tex_role(chemin):
    n = chemin.rsplit("/", 1)[1].split(".")[0]; b = n.lower()
    if "aomask" in b or "defaultpacked" in b: return None, n
    if b.endswith(("_bc", "_alb", "_albedo")) or "albedo" in b or b.endswith("_bc") or "base_color" in b: return "bc", n
    if b.endswith(("_n", "_normal", "_normals")): return "n", n          # (les « NormalPack » _NP des minerais : non)
    if "refl" in b or "relf" in b or b.endswith("_mreo") or "param" in b: return "r", n
    return None, n

def charge_rgba(p, taille=None):
    im = Image.open(p).convert("RGBA")
    if taille: im = im.resize((taille, taille), Image.LANCZOS)
    return np.asarray(im).astype(float) / 255.0

# ------------------------------------------------------------------ recoloriage de la couleur
def lut_icone(ico):
    """Couleurs de l'icône du mod rangées par luminance (64 paliers)."""
    a = ico[ico[..., 3] > 0.9][:, :3]
    L = a @ np.array([0.299, 0.587, 0.114]); o = np.argsort(L); a = a[o]
    q = np.array_split(a, 64)
    return np.array([x.mean(0) for x in q])

def transfert(A, ico):
    lut = lut_icone(ico)
    L = A[..., :3] @ np.array([0.299, 0.587, 0.114])
    rang = np.argsort(np.argsort(L.ravel())).reshape(L.shape) / max(L.size - 1, 1)
    idx = rang * 63
    i0 = np.floor(idx).astype(int); i1 = np.minimum(i0 + 1, 63); f = (idx - i0)[..., None]
    out = A.copy(); out[..., :3] = lut[i0] * (1 - f) + lut[i1] * f
    return out

SPATIAL = ("rect", "poly", "sans_orange")
def ops_sur_texture(A, ops):
    a = A.copy(); ref = A.copy()
    for o in ops:
        kind = o[0]
        if kind in ("lueur", "trounoir"): continue
        spec = o[-1] if isinstance(o[-1], dict) else None
        if spec: spec = {k: v for k, v in spec.items() if k not in SPATIAL} or None
        m = IJ.masque(ref, spec)
        if kind == "grad": IJ.op_grad(a, o[1], m)
        elif kind == "teinte": IJ.op_teinte(a, o[1], m)
        elif kind == "ton": IJ.op_ton(a, o[1], m, o[2], o[3])
    return a

def saturation(img, masque):
    H, S, V = IJ.hsv(img)
    w = masque * (V > 0.15)
    return float((S * w).sum() / max(w.sum(), 1))

def couleur_icone(ico):
    a = ico[ico[..., 3] > 0.9][:, :3]
    H, S, V = IJ.hsv(a[None])
    s = S[0] > 0.25
    return tuple(int(x * 255) for x in (np.median(a[s], 0) if s.sum() > 200 else np.median(a, 0)))

# ------------------------------------------------------------------ scène
bpy.ops.wm.read_factory_settings(use_empty=True)
SC = bpy.context.scene
SC.unit_settings.system = "METRIC"; SC.unit_settings.scale_length = 0.01
SC.render.engine = "CYCLES"; SC.cycles.device = "CPU"; SC.cycles.samples = 24
SC.cycles.use_denoising = True
SC.render.resolution_x = SC.render.resolution_y = 192
SC.render.film_transparent = True
SC.view_settings.view_transform = "Standard"
w = bpy.data.worlds.new("w"); SC.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (0.32, 0.34, 0.38, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.9
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(10), math.radians(-40)))
bpy.context.object.data.energy = 3.2; bpy.context.object.data.angle = math.radians(8)
bpy.ops.object.camera_add(); CAM = bpy.context.object; SC.camera = CAM
CAM.data.type = "ORTHO"

def mat_apercu(nom, bc, n, r, uni):
    m = bpy.data.materials.new(nom); m.use_nodes = True
    nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    if bc:
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(bc); nt.links.new(t.outputs[0], p.inputs["Base Color"])
    if uni:
        col, met, rug, lum = uni
        c = [(x / 255.0) ** 2.2 for x in col] + [1]
        if not bc: p.inputs["Base Color"].default_value = c
        p.inputs["Metallic"].default_value = met; p.inputs["Roughness"].default_value = rug
        if lum > 0:
            p.inputs["Emission Color"].default_value = c; p.inputs["Emission Strength"].default_value = lum
    if r and not uni:
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(r); t.image.colorspace_settings.name = "Non-Color"
        s = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(t.outputs[0], s.inputs[0])
        nt.links.new(s.outputs[0], p.inputs["Metallic"]); nt.links.new(s.outputs[1], p.inputs["Roughness"])
    elif not uni:
        p.inputs["Metallic"].default_value = 0.0; p.inputs["Roughness"].default_value = 0.7
    if n:
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(n); t.image.colorspace_settings.name = "Non-Color"
        nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(t.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], p.inputs["Normal"])
    return m

def normale_png(nom):
    """BC5 : seuls R et G sont stockés ; B reconstruit (aperçu seulement, la carte n'est pas livrée)."""
    p = png(nom)
    if not p: return None
    out = os.path.join(TMP, nom + "_n.png")
    if not os.path.exists(out):
        a = np.asarray(Image.open(p).convert("RGB")).astype(float) / 255.0
        x = a[..., 0] * 2 - 1; y = a[..., 1] * 2 - 1
        if a[..., 2].mean() < 0.05: a[..., 2] = (np.sqrt(np.clip(1 - x * x - y * y, 0, 1)) + 1) / 2
        Image.fromarray((a * 255).astype(np.uint8)).resize((512, 512), Image.LANCZOS).save(out)
    return out

def charge_obj(nom):
    """OBJ en repère Unreal (main gauche) -> Blender : miroir en Y (qui remet aussi les faces à l'endroit),
    normales du jeu gardées."""
    avant = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=os.path.join(EXT, "mesh", nom + ".obj"), forward_axis="Y", up_axis="Z")
    o = [q for q in bpy.data.objects if q not in avant and q.type == "MESH"][0]
    me = o.data
    garde = {}
    for p in me.polygons:
        for li in p.loop_indices:
            n = me.corner_normals[li].vector
            garde[(p.index, me.loops[li].vertex_index)] = (n.x, -n.y, n.z)
    for v in me.vertices: v.co.y = -v.co.y
    nouv = [garde.get((p.index, me.loops[li].vertex_index), (0, 0, 1)) for p in me.polygons for li in p.loop_indices]
    me.normals_split_custom_set(nouv)
    me.update()
    return o

def fichier_maillage(base):
    mp = BASES[base]["mesh"]
    return mp.rsplit("/", 1)[1].rsplit(".", 1)[0]

def slots_jeu(base):
    """(nom d'emplacement, matériau du jeu) dans l'ordre du maillage."""
    js = json.load(open(os.path.join(EXT, "js", fichier_maillage(base) + ".json")))
    def fa(o, k, acc):
        if isinstance(o, dict):
            for kk, v in o.items():
                if kk == k: acc.append(v)
                fa(v, k, acc)
        elif isinstance(o, list):
            for v in o: fa(v, k, acc)
        return acc
    sm = fa(js, "StaticMaterials", [])[0]
    return [(s.get("MaterialSlotName"), (s.get("MaterialInterface") or {}).get("ObjectPath")) for s in sm]

def rendu(o, nom):
    pts = [o.matrix_world @ Vector(c) for c in o.bound_box]
    mn = Vector([min(p[i] for p in pts) for i in range(3)]); mx = Vector([max(p[i] for p in pts) for i in range(3)])
    ctr = (mn + mx) / 2; r = (mx - mn).length / 2
    d = Vector((1.0, -1.25, 0.9)).normalized()
    CAM.location = ctr + d * r * 4
    CAM.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    CAM.data.ortho_scale = r * 2.05
    SC.render.filepath = os.path.join(TMP, "r_%s.png" % nom)
    bpy.ops.render.render(write_still=True)
    return SC.render.filepath

def export_fbx(o, nom):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(ICI, "SM_%s.fbx" % nom), use_selection=True, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE",
                             add_leaf_bones=False, bake_anim=False)

# ------------------------------------------------------------------ objets
RES = {}
jpath = os.path.join(ICI, "objets_jeu.json")
if os.path.exists(jpath): RES = json.load(open(jpath))
_ex = json.load(open(jpath, encoding="utf-8")) if os.path.exists(jpath) else {}
DESSINES = {k for k, v in _ex.items() if v.get("base") == "design" or v.get("retouche")}       # faits par design_objets.py / retouches_jeu.py
solides = [n for n in IJ.ICONES if n not in FLUIDES and n not in DESSINES and (not SEULS or n in SEULS)]
for nom in solides:
    base_ico, ops = IJ.ICONES[nom]
    base = MAILLAGE.get(nom, base_ico)
    if base not in BASES: print("PAS DE BASE", nom, base); continue
    ico_mod = charge_rgba(os.path.join(ICO_MOD, "T_%s.png" % nom), 256)
    ico_base = charge_rgba(os.path.join(ICO_JEU, base_ico + ".png"), 256)
    o = charge_obj(fichier_maillage(base))
    slots = slots_jeu(base)
    mats = BASES[base]["mats"]
    noms_sections = [m.name for m in o.data.materials]
    info = {"base": base, "maillage_jeu": BASES[base]["mesh"], "emplacements": []}
    for i, (slot, mi) in enumerate(slots):
        tex = {}
        for k, chemin in (mats[i]["tex"] if i < len(mats) else {}).items():
            role, tn = tex_role(chemin)
            if role and role not in tex: tex[role] = (tn, chemin)
        bc = png(tex["bc"][0]) if "bc" in tex else None
        uni = UNI.get((nom, i))
        e = {"nom": slot or "Slot%d" % i, "materiau_jeu": mi,
             "normal_jeu": tex["n"][1] if "n" in tex else None, "refl_jeu": tex["r"][1] if "r" in tex else None}
        if bc and not uni:
            A = charge_rgba(bc, 512)
            mode = MODE.get(nom)
            if not mode:
                sa = saturation(A, np.ones(A.shape[:2])); si = saturation(ico_base, (ico_base[..., 3] > 0.9).astype(float))
                mode = "ops" if (si > 0.12 and sa > 0.5 * si) or (si <= 0.12 and sa <= 0.12) else "transfert"
            if isinstance(mode, tuple):
                B = ops_sur_texture(A, [("grad", IJ.rampe(*mode), None)]); mode = "rampe"
            else:
                B = ops_sur_texture(A, ops) if mode == "ops" else transfert(A, ico_mod)
            B[..., 3] = 1
            fn = "T_%s_BC%s.png" % (nom, "" if i == 0 else str(i + 1))
            Image.fromarray((np.clip(B, 0, 1) * 255).astype(np.uint8)).convert("RGB").save(os.path.join(ICI, fn))
            e.update({"texture": fn[:-4], "mode": mode})
            bcp = os.path.join(ICI, fn)
        else:
            if not uni: uni = (couleur_icone(ico_mod), 0.5, 0.4, 0.0)
            e.update({"couleur": list(uni[0]), "metal": uni[1], "rugosite": uni[2], "lumiere": uni[3]})
            bcp = None
        info["emplacements"].append(e)
        # aperçu
        m = mat_apercu("A_%s_%d" % (nom, i), bcp, normale_png(tex["n"][0]) if "n" in tex else None,
                       png(tex["r"][0]) if "r" in tex else None, uni)
        # section du maillage qui porte ce nom d'emplacement
        for j, sn in enumerate(noms_sections):
            if sn == slot or (len(slots) == 1): o.data.materials[j] = m
    # matériaux nommés comme les emplacements (pf_objets.py les remplace dans Unreal)
    for j in range(len(o.data.materials)):
        sn = noms_sections[j]
        idx = next((k for k, (s, _) in enumerate(slots) if s == sn), 0 if len(slots) == 1 else j)
        o.data.materials[j].name = "PF_%s_%d" % (nom, idx)
    xs = [v.co for v in o.data.vertices]
    info["taille_cm"] = [round(max(v[k] for v in xs) - min(v[k] for v in xs), 1) for k in range(3)]
    info["triangles"] = sum(len(p.vertices) - 2 for p in o.data.polygons)
    rendu(o, nom)
    export_fbx(o, nom)
    RES[nom] = info
    print("OBJET", nom, base, [e.get("mode", "uni") for e in info["emplacements"]], info["taille_cm"], info["triangles"])
    bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.materials):
        if m.users == 0: bpy.data.materials.remove(m)
    for im in list(bpy.data.images):
        if im.users == 0: bpy.data.images.remove(im)

json.dump(RES, open(jpath, "w"), indent=1, ensure_ascii=False)

# ------------------------------------------------------------------ planche
noms = sorted(RES); S = 150; cols = 7
rows = (len(noms) + cols - 1) // cols
sh = Image.new("RGB", (cols * S * 2, rows * (S + 14)), (70, 74, 80)); d = ImageDraw.Draw(sh)
for i, n in enumerate(noms):
    x = (i % cols) * S * 2; y = (i // cols) * (S + 14)
    r = os.path.join(TMP, "r_%s.png" % n)
    if os.path.exists(r):
        im = Image.open(r).convert("RGBA").resize((S, S), Image.LANCZOS); sh.paste(im, (x, y), im)
    im = Image.open(os.path.join(ICO_MOD, "T_%s.png" % n)).convert("RGBA").resize((S, S), Image.LANCZOS); sh.paste(im, (x + S, y), im)
    d.text((x + 3, y + S), n, fill=(255, 255, 255))
sh.save(os.path.join(ICI, "apercu_objets.png"))
print("objets :", len(RES))
