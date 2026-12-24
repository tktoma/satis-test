# -*- coding: utf-8 -*-
"""
Projet Fusion — IMPORT des maillages des objets du mod, style du jeu (revu le 2026-12-22).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_objets.py
Les maillages reprennent ceux des objets du jeu (Modeles3D/Objets/maillages_jeu.py) ; seule la couleur est
recoloriée et livrée (T_<Nom>_BC.png). Le relief (Normal) et la réflexion (R = métal, G = rugosité) sont pris
directement dans le jeu : le matériau du mod pointe vers les textures /Game/FactoryGame/... (dans l'éditeur ce
sont les textures « bouche-trou » du projet de mod ; en jeu, les vraies).

1. Crée (ou refait) le matériau parent /ProjetFusion/Items/M_PFObjetJeu :
     Base Color = Couleur × Teinte ; Normal = Relief ;
     Metallic / Roughness = Reflexion.R / .G si AvecReflexion = 1, sinon Metal / Rugosite ;
     Emissive = Base Color × Lumiere (× Reflexion.B si AvecReflexion = 1 : masque de lumière des objets dessinés).
   Objets dessinés par Claude (design_objets.py) : couleur T_<Nom>_BC et carte T_<Nom>_MRE du mod (R métal,
   G rugosité, B lumière), pas de texture du jeu.
2. Importe chaque Modeles3D/Objets/T_<Nom>_BC*.png dans /ProjetFusion/Items/Textures.
3. Lit Modeles3D/Objets/objets_jeu.json et crée une instance /ProjetFusion/Items/Materiaux/MI_<Nom>_<n> par
   emplacement de matériau (texture du mod ou couleur unie + cartes du jeu).
4. Importe chaque SM_<Nom>.fbx dans /ProjetFusion/Items/SM_<Nom> (remplace l'existant) et branche ses instances.
5. Supprime l'ancienne palette (M_PFObjets, T_PFPalette, T_PFPaletteParams) si elle existe encore.
Le C++ charge tout seul /ProjetFusion/Items/SM_<IconName> (log « [Objets] N objet(s) du mod avec leur propre
maillage »). Les icônes sont dans Modeles3D/Icones : relancer aussi pf_icones.py.
Rapport : Saved/ProjetFusion_objets.txt
"""
import glob
import json
import os
import unreal

DEST = "/ProjetFusion/Items"
DEST_TEX = DEST + "/Textures"
DEST_MI = DEST + "/Materiaux"
projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Objets")
outils = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
lignes = ["Dossier source : " + source]


def importe(chemin, dest, nom, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", chemin)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("destination_name", nom)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    if options is not None:
        t.set_editor_property("options", options)
    outils.import_asset_tasks([t])
    chemins = list(t.get_editor_property("imported_object_paths") or [])
    return unreal.load_asset(chemins[0]) if chemins else None


def chemin_jeu(p):
    """/Game/.../TX_X.0 -> /Game/.../TX_X.TX_X"""
    if not p:
        return None
    p = p.rsplit(".", 1)[0]
    return p + "." + p.rsplit("/", 1)[1]


def texture_jeu(p):
    c = chemin_jeu(p)
    if not c or not eal.does_asset_exist(c.rsplit(".", 1)[0]):
        return None
    t = unreal.load_asset(c)
    return t if isinstance(t, unreal.Texture) else None


def lin(c):
    return ((c / 255.0) ** 2.2) if c > 10 else c / 255.0 / 12.92


# ---------------------------------------------------------------- 1. matériau parent
chemin_mat = DEST + "/M_PFObjetJeu"
mat = unreal.load_asset(chemin_mat) if eal.does_asset_exist(chemin_mat) else None
if mat is None:
    mat = outils.create_asset("M_PFObjetJeu", DEST, unreal.Material, unreal.MaterialFactoryNew())
else:
    mel.delete_all_material_expressions(mat)


def param_tex(nom, x, y, sampler, defaut):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    e.set_editor_property("parameter_name", nom)
    e.set_editor_property("sampler_type", sampler)
    t = unreal.load_asset(defaut)
    if t:
        e.set_editor_property("texture", t)
    return e


def param_s(nom, x, y, v):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", nom)
    e.set_editor_property("default_value", v)
    return e


def masque_neutre():
    """Image noire du mod au format « masque ». Celle du moteur (EngineResources/Black) est au format « couleur » : Unreal refusait alors le
    matériau et tous les objets du mod sortaient en damier gris (tktoma, 25/12)."""
    chemin = DEST_TEX + "/T_PFMasqueNeutre"
    t = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if not isinstance(t, unreal.Texture2D):
        t = importe(os.path.join(source, "T_PFMasqueNeutre.png"), DEST_TEX, "T_PFMasqueNeutre")
    t.set_editor_property("srgb", False)
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(t, False)
    return chemin + ".T_PFMasqueNeutre"


couleur = param_tex("Couleur", -900, -300, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                    "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")
relief = param_tex("Relief", -900, 0, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                   "/Engine/EngineMaterials/DefaultNormal.DefaultNormal")
refl = param_tex("Reflexion", -900, 300, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, masque_neutre())
teinte = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -500)
teinte.set_editor_property("parameter_name", "Teinte")
teinte.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
avec = param_s("AvecReflexion", -600, 600, 0.0)
metal = param_s("Metal", -600, 450, 0.0)
rugo = param_s("Rugosite", -600, 520, 0.6)
lum = param_s("Lumiere", -600, -100, 0.0)

base = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -500, -350)
mel.connect_material_expressions(couleur, "RGB", base, "A")
mel.connect_material_expressions(teinte, "", base, "B")
mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(relief, "RGB", unreal.MaterialProperty.MP_NORMAL)
for canal, s, prop in (("R", metal, unreal.MaterialProperty.MP_METALLIC), ("G", rugo, unreal.MaterialProperty.MP_ROUGHNESS)):
    l = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, 400 if canal == "R" else 520)
    mel.connect_material_expressions(s, "", l, "A")
    mel.connect_material_expressions(refl, canal, l, "B")
    mel.connect_material_expressions(avec, "", l, "Alpha")
    mel.connect_material_property(l, "", prop)
# lumière : masquée par Reflexion.B quand la carte de réflexion est du mod (objets dessinés, B = lumière)
masque = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -450, -50)
masque.set_editor_property("const_a", 1.0)
mel.connect_material_expressions(refl, "B", masque, "B")
mel.connect_material_expressions(avec, "", masque, "Alpha")
lm = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, -120)
mel.connect_material_expressions(lum, "", lm, "A")
mel.connect_material_expressions(masque, "", lm, "B")
em0 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, -150)
mel.connect_material_expressions(base, "", em0, "A")
mel.connect_material_expressions(lm, "", em0, "B")
# lumière qui bat (batteries, matières instables) : × (1 + Pulsation × sin(temps))
puls = param_s("Pulsation", -700, -650, 0.0)
temps = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -900, -720)
onde = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -760, -720)
onde.set_editor_property("period", 2.4)
mel.connect_material_expressions(temps, "", onde, "")
ondep = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -560, -700)
mel.connect_material_expressions(onde, "", ondep, "A")
mel.connect_material_expressions(puls, "", ondep, "B")
unplus = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -420, -700)
unplus.set_editor_property("const_b", 1.0)
mel.connect_material_expressions(ondep, "", unplus, "A")
em = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, -200)
mel.connect_material_expressions(em0, "", em, "A")
mel.connect_material_expressions(unplus, "", em, "B")
mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
# Les tapis dessinent les objets en instances : sans cette case, le jeu compilé les affiche avec le matériau gris par défaut (23/12).
for u in ("used_with_instanced_static_meshes", "used_with_nanite"):
    try:
        mat.set_editor_property(u, True)
    except Exception as ex:
        lignes.append("ATTENTION  M_PFObjetJeu : %s impossible (%s)" % (u, ex))
mel.recompile_material(mat)
eal.save_loaded_asset(mat, False)
if mel.get_statistics(mat).get_editor_property("num_pixel_shader_instructions") > 0:
    lignes.append("OK     M_PFObjetJeu")
else:
    lignes.append("ERREUR M_PFObjetJeu : refusé par Unreal, tous les objets du mod seraient en damier gris")


# ---------------------------------------------------------------- 1 bis. matériaux spéciaux
def materiau_special(nom, melange, deux_faces):
    chemin = DEST + "/" + nom
    m = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if m is None:
        m = outils.create_asset(nom, DEST, unreal.Material, unreal.MaterialFactoryNew())
    else:
        mel.delete_all_material_expressions(m)
    m.set_editor_property("blend_mode", melange)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", deux_faces)
    for u in ("used_with_instanced_static_meshes", "used_with_nanite"):
        try:
            m.set_editor_property(u, True)
        except Exception:
            pass
    return m


def code_hlsl(m, texte, entrees):
    """Nœud Custom float4 ; entrees = [(nom, expression)]. Renvoie (rgb, alpha)."""
    n = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -600, 0)
    n.set_editor_property("code", texte)
    n.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    liste = []
    for nom, _ in entrees:
        c = unreal.CustomInput()
        c.set_editor_property("input_name", nom)
        liste.append(c)
    n.set_editor_property("inputs", liste)
    for nom, e in entrees:
        mel.connect_material_expressions(e, "", n, nom)
    sorties = []
    for y, canaux in ((-50, (True, True, True, False)), (100, (False, False, False, True))):
        k = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, -300, y)
        for c, v in zip("rgba", canaux):
            k.set_editor_property(c, v)
        mel.connect_material_expressions(n, "", k, "")
        sorties.append(k)
    return sorties


def pose(m, classe, x, y):
    return mel.create_material_expression(m, classe, x, y)


# Trou noir : le maillage n'est qu'une sphère. Le rayon de la vue entre dans la sphère et avance pas à pas, dévié par la
# gravité (géodésiques de Schwarzschild) ; il traverse le disque d'accrétion ou tombe dans l'horizon. Unités : rayon de la sphère = 1.
# N = normale du maillage (= position sur la sphère), V = direction vers la caméra : aucun calcul de position du monde.
tn = materiau_special("M_PFTrouNoir", unreal.BlendMode.BLEND_MASKED, False)
try:
    tn.set_editor_property("dither_opacity_mask", True)
except Exception:
    pass
rgb, alpha = code_hlsl(tn, """
float3 p = normalize(N);
float3 d = -normalize(V);
float3 ax = normalize(float3(0.17, 0.06, 1.0));
float3 e1 = normalize(cross(ax, float3(0, 1, 0)));
float3 e2 = cross(ax, e1);
const float rs = 0.13;
float3 h = cross(p, d);
float h2 = dot(h, h);
float3 col = float3(0, 0, 0);
float al = 0;
float s0 = dot(p, ax);
for (int i = 0; i < 56; i++)
{
    float rr = length(p);
    if (rr < rs * 1.05) { al = 1; break; }
    if (rr > 1.02 && i > 3) break;
    float dt = clamp(rr * 0.13, 0.013, 0.08);
    d -= p * (1.5 * rs * h2 / pow(max(rr, 0.001), 5.0) * dt);
    float3 q = p + d * dt;
    float s1 = dot(q, ax);
    if (s0 * s1 < 0)
    {
        float3 c = lerp(p, q, s0 / (s0 - s1));
        float rc = length(c);
        if (rc > 0.32 && rc < 0.93)
        {
            float k = saturate((rc - 0.32) / 0.61);
            float an = atan2(dot(c, e2), dot(c, e1));
            float w = an + T * 0.9 / pow(rc, 1.5);
            float st = 0.62 + 0.38 * sin(rc * 70 + 2.2 * sin(w * 2) + 1.3 * sin(w * 5 + rc * 12)) * sin(rc * 31 + 1.7 * sin(w * 3 + 1));
            float3 teinte = float3(1.0 - 0.1 * k, 0.86 * pow(1 - k, 1.25) + 0.07, 0.62 * pow(1 - k, 2.6) + 0.015);
            float lum = (2.6 * pow(1 - k, 1.5) + 0.16) * st * (1 + 0.55 * sin(an));
            float a = saturate((1 - k) * 5) * saturate(k * 14) * (0.55 + 0.45 * st) * 0.95;
            col += (1 - al) * a * lum * teinte;
            al += (1 - al) * a;
        }
    }
    p = q;
    s0 = s1;
}
return float4(col, al);
""", [("N", pose(tn, unreal.MaterialExpressionVertexNormalWS, -900, -60)),
      ("V", pose(tn, unreal.MaterialExpressionCameraVectorWS, -900, 40)),
      ("T", pose(tn, unreal.MaterialExpressionTime, -900, 140))])
force = pose(tn, unreal.MaterialExpressionScalarParameter, -300, -200)
force.set_editor_property("parameter_name", "Lumiere")
force.set_editor_property("default_value", 6.0)
mul = pose(tn, unreal.MaterialExpressionMultiply, -120, -100)
mel.connect_material_expressions(rgb, "", mul, "A")
mel.connect_material_expressions(force, "", mul, "B")
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(tn)
eal.save_loaded_asset(tn, False)
lignes.append("OK     M_PFTrouNoir")

# Fumée froide (glace carbonique, azote liquide, aimant supra) : volutes qui montent et se dissipent sur des cartes croisées
fu = materiau_special("M_PFFumee", unreal.BlendMode.BLEND_TRANSLUCENT, True)
rgb, alpha = code_hlsl(fu, """
float2 u = float2(UV.x * 2 - 1, 1 - UV.y);
float n = 0;
float amp = 0.5;
float2 q = float2(u.x * 1.6, u.y * 2.1 - T * 0.16);
for (int i = 0; i < 4; i++)
{
    float2 c = floor(q);
    float2 f = frac(q);
    f = f * f * (3 - 2 * f);
    float a = frac(sin(dot(c, float2(12.9898, 78.233))) * 43758.5453);
    float b = frac(sin(dot(c + float2(1, 0), float2(12.9898, 78.233))) * 43758.5453);
    float e = frac(sin(dot(c + float2(0, 1), float2(12.9898, 78.233))) * 43758.5453);
    float g = frac(sin(dot(c + float2(1, 1), float2(12.9898, 78.233))) * 43758.5453);
    n += amp * lerp(lerp(a, b, f.x), lerp(e, g, f.x), f.y);
    amp *= 0.5;
    q = q * 2.03 + float2(3.7, T * 0.05);
}
float forme = saturate(1 - u.x * u.x * (1 + u.y)) * saturate(u.y * 8) * pow(saturate(1 - u.y), 1.4);
return float4(1, 1, 1, saturate((n - 0.36) * 2.4) * forme * 0.45);
""", [("UV", pose(fu, unreal.MaterialExpressionTextureCoordinate, -900, 0)),
      ("T", pose(fu, unreal.MaterialExpressionTime, -900, 120))])
teintef = pose(fu, unreal.MaterialExpressionVectorParameter, -300, -200)
teintef.set_editor_property("parameter_name", "Teinte")
teintef.set_editor_property("default_value", unreal.LinearColor(0.55, 0.65, 0.75, 1))
mul = pose(fu, unreal.MaterialExpressionMultiply, -120, -100)
mel.connect_material_expressions(rgb, "", mul, "A")
mel.connect_material_expressions(teintef, "", mul, "B")
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(fu)
eal.save_loaded_asset(fu, False)
lignes.append("OK     M_PFFumee")
SPECIAUX = {"trou_noir": tn, "fumee": fu}

# ---------------------------------------------------------------- 2. textures du mod
textures = {}
for chemin in sorted(glob.glob(os.path.join(source, "T_*_BC*.png"))):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    tex = importe(chemin, DEST_TEX, nom)
    if not isinstance(tex, unreal.Texture2D):
        lignes.append("ÉCHEC  " + nom)
        continue
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    eal.save_loaded_asset(tex, False)
    textures[nom] = tex
lignes.append("%d texture(s) de couleur importée(s) dans %s" % (len(textures), DEST_TEX))
# cartes de relief des objets dessinés (T_<Nom>_N.png, normales DirectX)
for chemin in sorted(glob.glob(os.path.join(source, "T_*_N.png"))):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    tex = importe(chemin, DEST_TEX, nom)
    if not isinstance(tex, unreal.Texture2D):
        lignes.append("ÉCHEC  " + nom)
        continue
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
    eal.save_loaded_asset(tex, False)
    textures[nom] = tex
    lignes.append("OK     " + nom)
# cartes métal / rugosité / lumière des objets dessinés (T_<Nom>_MRE.png, linéaires)
for chemin in sorted(glob.glob(os.path.join(source, "T_*_MRE.png"))):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    tex = importe(chemin, DEST_TEX, nom)
    if not isinstance(tex, unreal.Texture2D):
        lignes.append("ÉCHEC  " + nom)
        continue
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    eal.save_loaded_asset(tex, False)
    textures[nom] = tex
    lignes.append("OK     " + nom)

# ---------------------------------------------------------------- 3. instances
donnees = json.load(open(os.path.join(source, "objets_jeu.json"), encoding="utf-8"))
manque_jeu = set()
instances = {}
for nom, info in sorted(donnees.items()):
    for i, e in enumerate(info["emplacements"]):
        if e.get("mode") == "special":          # trou noir, fumée : matériau du mod posé tel quel
            instances[(nom, i)] = SPECIAUX[e["materiau"]]
            continue
        mi_nom = "MI_%s_%d" % (nom, i)
        chemin_mi = DEST_MI + "/" + mi_nom
        mi = unreal.load_asset(chemin_mi) if eal.does_asset_exist(chemin_mi) else None
        if mi is None:
            mi = outils.create_asset(mi_nom, DEST_MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, mat)
        mel.clear_all_material_instance_parameters(mi)
        if e.get("texture"):
            t = textures.get(e["texture"])
            if t:
                mel.set_material_instance_texture_parameter_value(mi, "Couleur", t)
        else:
            c = e.get("couleur", [200, 200, 200])
            mel.set_material_instance_vector_parameter_value(mi, "Teinte", unreal.LinearColor(lin(c[0]), lin(c[1]), lin(c[2]), 1))
            mel.set_material_instance_scalar_parameter_value(mi, "Metal", float(e.get("metal", 0.5)))
            mel.set_material_instance_scalar_parameter_value(mi, "Rugosite", float(e.get("rugosite", 0.4)))
            mel.set_material_instance_scalar_parameter_value(mi, "Lumiere", float(e.get("lumiere", 0.0)))
        n = textures.get(e["normal_mod"]) if e.get("normal_mod") else texture_jeu(e.get("normal_jeu"))
        if n:
            mel.set_material_instance_texture_parameter_value(mi, "Relief", n)
        elif e.get("normal_jeu"):
            manque_jeu.add(chemin_jeu(e["normal_jeu"]))
        r = texture_jeu(e.get("refl_jeu"))
        if e.get("refl_mod") and textures.get(e["refl_mod"]):
            mel.set_material_instance_texture_parameter_value(mi, "Reflexion", textures[e["refl_mod"]])
            mel.set_material_instance_scalar_parameter_value(mi, "AvecReflexion", 1.0)
            mel.set_material_instance_scalar_parameter_value(mi, "Lumiere", float(e.get("lumiere", 0.0)))
            mel.set_material_instance_scalar_parameter_value(mi, "Pulsation", float(e.get("pulsation", 0.0)))
        elif r and e.get("texture"):
            mel.set_material_instance_texture_parameter_value(mi, "Reflexion", r)
            mel.set_material_instance_scalar_parameter_value(mi, "AvecReflexion", 1.0)
        elif e.get("texture"):
            if e.get("refl_jeu"):
                manque_jeu.add(chemin_jeu(e["refl_jeu"]))
            mel.set_material_instance_scalar_parameter_value(mi, "Rugosite", 0.75)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)
        instances[(nom, i)] = mi
lignes.append("%d instance(s) de matériau dans %s" % (len(instances), DEST_MI))
for p in sorted(manque_jeu):
    lignes.append("  texture du jeu absente du projet (relief / réflexion par défaut) : " + p)

# ---------------------------------------------------------------- 4. maillages
ok = 0
for nom in sorted(donnees):
    chemin = os.path.join(source, "SM_%s.fbx" % nom)
    if not os.path.exists(chemin):
        lignes.append("ABSENT " + chemin)
        continue
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    sm.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh = importe(chemin, DEST, "SM_" + nom, ui)
    if not isinstance(mesh, unreal.StaticMesh):
        lignes.append("ÉCHEC  SM_" + nom)
        continue
    poses = []
    for k, s in enumerate(mesh.get_editor_property("static_materials")):
        sn = str(s.get_editor_property("imported_material_slot_name") or s.get_editor_property("material_slot_name"))
        try:
            idx = int(sn.rsplit("_", 1)[1])          # PF_<Nom>_<n>
        except (IndexError, ValueError):
            idx = 0 if k == 0 else k
        mi = instances.get((nom, idx)) or instances.get((nom, 0))
        if mi:
            mesh.set_material(k, mi)
            poses.append("%s=%s" % (sn, mi.get_name()))
    eal.save_loaded_asset(mesh, False)
    ok += 1
    lignes.append("OK     SM_%s  (%s)" % (nom, ", ".join(poses)))
lignes.append("%d / %d maillage(s) importé(s) dans %s" % (ok, len(donnees), DEST))

# ---------------------------------------------------------------- 5. ancienne palette
for p in (DEST + "/M_PFObjets", DEST + "/T_PFPalette", DEST + "/T_PFPaletteParams"):
    if eal.does_asset_exist(p):
        lignes.append(("supprimé  " if eal.delete_asset(p) else "à supprimer à la main  ") + p)

rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_objets.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
