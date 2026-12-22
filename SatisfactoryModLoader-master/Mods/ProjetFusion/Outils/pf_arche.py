# -*- coding: utf-8 -*-
"""
Projet Fusion — PHASE 6 « L'Arche » : matériaux + import des modèles (2026-12-22).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_arche.py
1. Importe la texture de panneaux T_PFArche_Panneaux (R = ton du panneau, G = rugosité, B = petites fenêtres).
2. Crée dans /ProjetFusion/Arche :
     M_PFArche        opaque : Couleur, Metal, Rugosite, Lumiere (tout s'allume), Fenetres (petites lumières)
     M_PFArcheFx      lumière additive (rayons, panaches, éclairs, onde) : Couleur, Intensite, Doux
     M_PFArcheFaille  tourbillon violet et bleu : Intensite, Vitesse
   et une instance par emplacement dans /ProjetFusion/Arche/Materiaux (MI_PFArche_<emplacement>).
3. Importe chaque Modeles3D/Arche/jeu/SM_Arche_*.fbx dans /ProjetFusion/Arche et branche ses matériaux.
Le C++ (APFArcheRig) charge tout par chemin : rien à placer dans un Blueprint.
Rapport : Saved/ProjetFusion_arche.txt
"""
import glob
import os
import unreal

DEST = "/ProjetFusion/Arche"
DEST_MI = DEST + "/Materiaux"
projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Arche", "jeu")
outils = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
lignes = ["Dossier source : " + source]


def importe(chemin, nom, options=None):
    t = unreal.AssetImportTask()
    for k, v in (("filename", chemin), ("destination_path", DEST), ("destination_name", nom), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    if options is not None:
        t.set_editor_property("options", options)
    outils.import_asset_tasks([t])
    chemins = list(t.get_editor_property("imported_object_paths") or [])
    return unreal.load_asset(chemins[0]) if chemins else None


def materiau(nom, **props):
    chemin = DEST + "/" + nom
    m = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if m is None:
        m = outils.create_asset(nom, DEST, unreal.Material, unreal.MaterialFactoryNew())
    else:
        mel.delete_all_material_expressions(m)
    for k, v in props.items():
        try:
            m.set_editor_property(k, v)
        except Exception as e:
            lignes.append("  réglage %s.%s ignoré : %s" % (nom, k, e))
    return m


def noeud(m, classe, x, y, **props):
    e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + classe), x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def lie(a, sa, b, sb):
    if not mel.connect_material_expressions(a, sa, b, sb):
        lignes.append("ÉCHEC  lien %s.%s -> %s.%s" % (a.get_class().get_name(), sa, b.get_class().get_name(), sb))


def sort(e, s, prop):
    if not mel.connect_material_property(e, s, getattr(unreal.MaterialProperty, prop)):
        lignes.append("ÉCHEC  sortie " + prop)


def scal(m, nom, x, y, v):
    return noeud(m, "ScalarParameter", x, y, parameter_name=nom, default_value=v)


def fois(m, x, y, a, sa, b, sb):
    e = noeud(m, "Multiply", x, y)
    lie(a, sa, e, "A")
    lie(b, sb, e, "B")
    return e


# ---------------------------------------------------------------- 1. texture
tex = importe(os.path.join(source, "T_PFArche_Panneaux.png"), "T_PFArche_Panneaux")
if isinstance(tex, unreal.Texture2D):
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(tex, False)
    lignes.append("OK     T_PFArche_Panneaux")
else:
    lignes.append("ÉCHEC  T_PFArche_Panneaux")

# ---------------------------------------------------------------- 2. matériaux
mat = materiau("M_PFArche", used_with_instanced_static_meshes=True)
pan = noeud(mat, "TextureSampleParameter2D", -1000, 0, parameter_name="Panneaux", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
if tex:
    pan.set_editor_property("texture", tex)
coul = noeud(mat, "VectorParameter", -1000, -250, parameter_name="Couleur", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
base = fois(mat, -600, -200, coul, "", pan, "R")
sort(base, "", "MP_BASE_COLOR")
sort(scal(mat, "Metal", -600, 0, 0.3), "", "MP_METALLIC")
sort(fois(mat, -400, 100, pan, "G", scal(mat, "Rugosite", -700, 120, 0.8), ""), "", "MP_ROUGHNESS")
lum = fois(mat, -600, 250, coul, "", scal(mat, "Lumiere", -800, 300, 0.0), "")
teinte = noeud(mat, "Constant3Vector", -1000, 400, constant=unreal.LinearColor(1.0, 0.75, 0.45, 1))
fen = fois(mat, -800, 450, teinte, "", pan, "B")
fen2 = fois(mat, -600, 450, fen, "", scal(mat, "Fenetres", -800, 600, 0.0), "")
som = noeud(mat, "Add", -300, 300)
lie(lum, "", som, "A")
lie(fen2, "", som, "B")
sort(som, "", "MP_EMISSIVE_COLOR")
mel.recompile_material(mat)
eal.save_loaded_asset(mat, False)

fx = materiau("M_PFArcheFx", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True,
              use_translucency_vertex_fog=False, used_with_instanced_static_meshes=True)
coul = noeud(fx, "VectorParameter", -900, -200, parameter_name="Couleur", default_value=unreal.LinearColor(0.3, 0.7, 1, 1))
inten = scal(fx, "Intensite", -900, 0, 1.0)
nor = noeud(fx, "PixelNormalWS", -1100, 200)
cam = noeud(fx, "CameraVectorWS", -1100, 300)
dot = noeud(fx, "DotProduct", -900, 250)
lie(nor, "", dot, "A")
lie(cam, "", dot, "B")
ab = noeud(fx, "Abs", -750, 250)
lie(dot, "", ab, "")
puis = noeud(fx, "Power", -600, 250)            # bords doux : 0 = plein, 2 = halo
lie(ab, "", puis, "Base")
lie(scal(fx, "Doux", -800, 350, 1.5), "", puis, "Exp")
ci = fois(fx, -600, -100, coul, "", inten, "")
sort(fois(fx, -300, 0, ci, "", puis, ""), "", "MP_EMISSIVE_COLOR")
mel.recompile_material(fx)
eal.save_loaded_asset(fx, False)

fa = materiau("M_PFArcheFaille", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True,
              use_translucency_vertex_fog=False)
uv = noeud(fa, "TextureCoordinate", -1000, 0)
tps = noeud(fa, "Time", -1200, 150)
tv = fois(fa, -1000, 150, tps, "", scal(fa, "Vitesse", -1200, 250, 0.6), "")
code = noeud(fa, "Custom", -700, 0)
code.set_editor_property("code", """
float2 p = UV * 2 - 1;
float r = length(p);
float a = atan2(p.y, p.x);
float s = a + 2.2 * log(r + 0.06) + T * 0.5;
float n = 0.5 + 0.5 * sin(3 * s + 1.6 * sin(2 * a + 6 * r - T));
float m = 0.5 + 0.5 * sin(7 * s - 9 * r + 2.5 * sin(3 * a + 0.6 * T));
float q = 0.5 + 0.5 * sin(16 * s + 5 * sin(5 * a - 7 * r + 0.8 * T));
float bras = pow(n, 2.2) * 0.75 + pow(m, 5) * 0.55;
float coeur = smoothstep(0.04, 0.4, r);
float bord = smoothstep(0.72, 1.0, r);
float3 c = lerp(float3(0.30, 0.03, 0.85), float3(0.05, 0.30, 1.0), m) * bras * coeur;
c += float3(0.75, 0.55, 1.0) * pow(q, 9) * bras * coeur * 0.8;
c += float3(0.45, 0.75, 1.0) * bord * bord * 1.6;
c += float3(0.02, 0.005, 0.06);
return float4(c, 1 - smoothstep(1.0, 1.16, r));
""")
code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
entrees = []
for n in ("UV", "T"):
    c = unreal.CustomInput()
    c.set_editor_property("input_name", n)
    entrees.append(c)
code.set_editor_property("inputs", entrees)
lie(uv, "", code, "UV")
lie(tv, "", code, "T")
rgb = noeud(fa, "ComponentMask", -450, -50, r=True, g=True, b=True, a=False)
alp = noeud(fa, "ComponentMask", -450, 100, r=False, g=False, b=False, a=True)
lie(code, "", rgb, "")
lie(code, "", alp, "")
sort(fois(fa, -200, -50, rgb, "", scal(fa, "Intensite", -450, -180, 1.0), ""), "", "MP_EMISSIVE_COLOR")
sort(alp, "", "MP_OPACITY")
mel.recompile_material(fa)
eal.save_loaded_asset(fa, False)
lignes.append("OK     M_PFArche, M_PFArcheFx, M_PFArcheFaille")

# emplacement : (parent, couleur, paramètres)
EMPLACEMENTS = {
    "orange": (mat, (0.90, 0.22, 0.04), dict(Metal=0.15, Rugosite=0.75, Fenetres=1.0)),
    "gris": (mat, (0.10, 0.12, 0.22), dict(Metal=0.3, Rugosite=0.75, Fenetres=1.0)),
    "acier": (mat, (0.42, 0.44, 0.47), dict(Metal=0.9, Rugosite=0.6)),
    "sombre": (mat, (0.035, 0.035, 0.045), dict(Metal=0.6, Rugosite=0.8, Fenetres=0.6)),
    "cuivre": (mat, (0.78, 0.32, 0.13), dict(Metal=1.0, Rugosite=0.5)),
    "bandeau": (mat, (1.0, 0.45, 0.12), dict(Lumiere=4.0)),
    "antenne": (mat, (0.25, 0.65, 1.0), dict(Lumiere=2.0)),
    "tuyere": (mat, (0.45, 0.08, 1.0), dict(Lumiere=2.0)),
    "feu": (mat, (1.0, 0.32, 0.05), dict(Lumiere=4.0)),
    "rayon": (fx, (0.30, 0.70, 1.0), dict(Intensite=1.0, Doux=1.5)),
    "faille": (fa, None, dict(Intensite=1.0)),
}
instances = {}
for nom, (parent, c, params) in EMPLACEMENTS.items():
    mi_nom = "MI_PFArche_" + nom
    chemin = DEST_MI + "/" + mi_nom
    mi = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if mi is None:
        mi = outils.create_asset(mi_nom, DEST_MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    mel.clear_all_material_instance_parameters(mi)
    if c:
        mel.set_material_instance_vector_parameter_value(mi, "Couleur", unreal.LinearColor(c[0], c[1], c[2], 1))
    for k, v in params.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, False)
    instances[nom] = mi
lignes.append("%d instance(s) de matériau" % len(instances))

# ---------------------------------------------------------------- 3. maillages
fichiers = sorted(glob.glob(os.path.join(source, "SM_Arche_*.fbx")))
ok = 0
for chemin in fichiers:
    nom = os.path.splitext(os.path.basename(chemin))[0]
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False),
                 ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False),
                 ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        sm.set_editor_property(k, v)
    mesh = importe(chemin, nom, ui)
    if not isinstance(mesh, unreal.StaticMesh):
        lignes.append("ÉCHEC  " + nom)
        continue
    poses = []
    for k, s in enumerate(mesh.get_editor_property("static_materials")):
        sn = str(s.get_editor_property("imported_material_slot_name") or s.get_editor_property("material_slot_name"))
        mi = instances.get(sn)
        if mi:
            mesh.set_material(k, mi)
        poses.append(sn if mi else sn + " (INCONNU)")
    eal.save_loaded_asset(mesh, False)
    ok += 1
    b = mesh.get_bounding_box()
    d = b.max - b.min
    lignes.append("OK     %s  taille %.1f x %.1f x %.1f  (%s)" % (nom, d.x, d.y, d.z, ", ".join(poses)))
lignes.append("%d / %d maillage(s) importé(s) dans %s" % (ok, len(fichiers), DEST))

rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_arche.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
