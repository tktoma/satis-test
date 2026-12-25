# -*- coding: utf-8 -*-
"""
Projet Fusion — ÉQUIPEMENTS (2026-12-24) : hover pack Mk2, Blade Runners Mk2, bouclier électrique, pistolet laser, nobélisques à trou noir et à neutrons ;
propulseurs des véhicules (TurboVehicule) ; et deux modèles qui n'ont pas d'autre script : fuite de gaz du marais, collecteur du deuxième port thermique.

Lancer dans l'éditeur, APRÈS le Build de Visual Studio et après pf_objets.py (déjà fait) :
Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_equipements.py
  1. textures et modèles de Modeles3D/Equipements -> /ProjetFusion/Equipment/Textures et /Mesh, icônes -> /ProjetFusion/Icons ;
  2. matériaux : une instance de M_PFObjetJeu par équipement, et les effets M_PFBouclier (dôme), M_PFRayonLaser, M_PFJetHover,
     M_PFHorizon, M_PFDisqueAccretion, M_PFOndeNeutron, M_PFBrumeNeutron, M_PFJetGaz, et la traînée du laser M_PFBrulureLaser (décalque) ;
  3. Blueprints Equip_HoverPackMk2 et Equip_JumpingStiltsMk2, enfants du hover pack et des Blade Runners du jeu (réglés par le C++).
Relançable sans risque. Les fichiers du jeu ne sont jamais modifiés. Rapport : Saved/ProjetFusion_equipements.txt
"""
import glob
import os
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
outils = unreal.AssetToolsHelpers.get_asset_tools()
MODELES = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Mods", "ProjetFusion", "Modeles3D")
SOURCE = os.path.join(MODELES, "Equipements")
DEST = "/ProjetFusion/Equipment"
MAT, TEX, MESH = DEST + "/Materials", DEST + "/Textures", DEST + "/Mesh"
NOMS = ("HoverMk2", "LamesMk2", "TurboVehicule", "Bouclier", "PistoletLaser", "NobeliskTrouNoir", "NobeliskNeutrons", "FuiteGaz")
ICONES = NOMS[:-1] + ("DoubleRaccord", "DoubleSaut", "Vitesse1", "Vitesse2", "Vitesse3", "Vitesse4")      # la fuite de gaz n'est pas un objet ; DoubleRaccord : recherche du M.A.M. thermique ; DoubleSaut : chevrons de l'écran
ENFANTS = (("Equip_HoverPackMk2", "/Game/FactoryGame/Equipment/HoverPack/Equip_HoverPack"),
           ("Equip_JumpingStiltsMk2", "/Game/FactoryGame/Equipment/JumpingStilts/Equip_JumpingStilts"))
lignes = []
erreurs = 0


def dit(etat, texte):
    global erreurs
    if etat == "ERREUR":
        erreurs += 1
    lignes.append("%-8s%s" % (etat, texte))


def importe(chemin, dest, nom, options=None):
    if not os.path.exists(chemin):
        dit("ERREUR", "fichier absent : " + chemin)
        return None
    t = unreal.AssetImportTask()
    for k, v in (("filename", chemin), ("destination_path", dest), ("destination_name", nom), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    if options is not None:
        t.set_editor_property("options", options)
    outils.import_asset_tasks([t])
    p = dest + "/" + nom
    return unreal.load_asset(p) if eal.does_asset_exist(p) else None


# ---------------------------------------------------------------- 1. textures et icônes
textures = {}
for chemin in sorted(glob.glob(os.path.join(SOURCE, "T_*.png"))):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    x = importe(chemin, TEX, nom)
    if not isinstance(x, unreal.Texture2D):
        dit("ERREUR", "texture pas importée : " + nom)
        continue
    couleur = nom.endswith("_BC")
    x.set_editor_property("srgb", couleur)
    relief = nom.endswith("_N")
    x.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7 if nom == "T_PistoletLaser_BC" else unreal.TextureCompressionSettings.TC_DEFAULT if couleur else unreal.TextureCompressionSettings.TC_NORMALMAP if relief else unreal.TextureCompressionSettings.TC_MASKS)
    x.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if relief else unreal.TextureGroup.TEXTUREGROUP_WORLD)
    eal.save_loaded_asset(x, False)
    textures[nom] = x
    dit("OK", nom)
for nom in ICONES:
    x = importe(os.path.join(MODELES, "Icones", "T_%s.png" % nom), "/ProjetFusion/Icons", "T_" + nom)
    if not isinstance(x, unreal.Texture2D):
        dit("ERREUR", "icône pas importée : T_" + nom)
        continue
    for k, v in (("compression_settings", unreal.TextureCompressionSettings.TC_BC7), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                 ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI), ("srgb", True)):
        x.set_editor_property(k, v)
    eal.save_loaded_asset(x, False)
    dit("OK", "icône T_" + nom)

# ---------------------------------------------------------------- 2. matériaux
instances = {}
parent = unreal.load_asset("/ProjetFusion/Items/M_PFObjetJeu") if eal.does_asset_exist("/ProjetFusion/Items/M_PFObjetJeu") else None
if not parent:
    dit("ERREUR", "M_PFObjetJeu absent : lancer d'abord Outils/pf_objets.py, puis relancer ce script")
else:
    for nom in NOMS:
        chemin = MAT + "/MI_" + nom
        mi = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
        if mi is None:
            mi = outils.create_asset("MI_" + nom, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        mel.clear_all_material_instance_parameters(mi)
        for p, t in (("Couleur", "T_%s_BC" % nom), ("Reflexion", "T_%s_MRE" % nom), ("Relief", "T_%s_N" % nom)):
            if textures.get(t):
                mel.set_material_instance_texture_parameter_value(mi, p, textures[t])
        mel.set_material_instance_scalar_parameter_value(mi, "AvecReflexion", 1.0)
        mel.set_material_instance_scalar_parameter_value(mi, "Lumiere", 4.0)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)
        instances[nom] = mi
        dit("OK", "MI_" + nom)


def noeud(m, classe, x, y, **props):
    e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + classe), x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def lie(a, sa, b, sb):
    if not mel.connect_material_expressions(a, sa, b, sb):
        dit("ERREUR", "lien de matériau %s.%s -> %s.%s" % (a.get_class().get_name(), sa, b.get_class().get_name(), sb))


def effet(nom, code, scalaires, vecteurs, opaque=False):
    """Matériau additif sans éclairage, visible des deux côtés, dont l'image vient d'un bout de HLSL :
    UV, T (temps), F (1 face à la caméra, 0 sur le bord), N (normale du modèle), + paramètres. opaque : cache ce qui est derrière."""
    chemin = MAT + "/" + nom
    m = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if m is None:
        m = outils.create_asset(nom, MAT, unreal.Material, unreal.MaterialFactoryNew())
    else:
        mel.delete_all_material_expressions(m)
    for k, v in (("blend_mode", unreal.BlendMode.BLEND_OPAQUE if opaque else unreal.BlendMode.BLEND_ADDITIVE), ("shading_model", unreal.MaterialShadingModel.MSM_UNLIT), ("two_sided", True), ("use_translucency_vertex_fog", False)):
        try:
            m.set_editor_property(k, v)
        except Exception as e:
            dit("NOTE", "%s.%s ignoré : %s" % (nom, k, e))
    n = noeud(m, "Custom", -400, 0)
    # l'import FBX d'Unreal retourne V : on le remet comme dans les modèles (0 au départ de l'effet)
    n.set_editor_property("code", "UV.y = 1.0 - UV.y;\n" + code.strip() + "\n")
    n.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    entrees = []
    for e in ["UV", "T", "F", "N"] + [k for k, _ in vecteurs] + [k for k, _ in scalaires]:
        c = unreal.CustomInput()
        c.set_editor_property("input_name", e)
        entrees.append(c)
    n.set_editor_property("inputs", entrees)
    lie(noeud(m, "TextureCoordinate", -900, -300), "", n, "UV")
    lie(noeud(m, "Time", -900, -200), "", n, "T")
    d = noeud(m, "DotProduct", -900, -80)
    lie(noeud(m, "PixelNormalWS", -1100, -110), "", d, "A")
    lie(noeud(m, "CameraVectorWS", -1100, -30), "", d, "B")
    a = noeud(m, "Abs", -760, -80)
    lie(d, "", a, "")
    lie(a, "", n, "F")
    lie(noeud(m, "VertexNormalWS", -900, 40), "", n, "N")
    y = 140
    for k, v in vecteurs:
        lie(noeud(m, "VectorParameter", -900, y, parameter_name=k, default_value=unreal.LinearColor(*v)), "", n, k)
        y += 180
    for k, v in scalaires:
        lie(noeud(m, "ScalarParameter", -900, y, parameter_name=k, default_value=v), "", n, k)
        y += 80
    s = noeud(m, "Multiply", -150, 0)
    lie(n, "", s, "A")
    lie(noeud(m, "ScalarParameter", -400, 200, parameter_name="Intensite", default_value=1.0), "", s, "B")
    if not mel.connect_material_property(s, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        dit("ERREUR", nom + " : sortie lumineuse pas reliée")
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)
    dit("OK", nom)
    return m


# Dôme : cellules (UV.x = 0 au centre, 1 au bord ; UV.y = numéro au hasard). L'onde part du point d'impact (Direction) et fait le tour.
dome = effet("M_PFBouclier", """
float3 dir = normalize(N + float3(0, 0, 1e-4));
float angle = acos(clamp(dot(dir, normalize(Direction.xyz + float3(0, 0, 1e-4))), -1, 1)) / 3.14159265;
float front = Age * 1.2;
float ecart = (angle - front) * 8.0;
float onde = exp(-ecart * ecart) * Onde;
float tache = exp(-angle * angle * 26.0) * saturate(1.0 - Age * 2.2) * Onde;
float bord = smoothstep(0.78, 0.97, UV.x);
float cell = 0.5 + 0.5 * sin(UV.y * 97.0 + T * (3.0 + UV.y * 7.0));
float rive = pow(1.0 - saturate(F), 2.0);
float v = bord * (onde * 1.7 + tache * 2.6 + Fond * (0.35 + 1.2 * rive + 0.8 * cell * cell));
v += onde * 0.28 * cell + tache * 0.9 + rive * (Fond * 0.5 + onde * 0.6);
return (Couleur.rgb + tache * 0.6) * v * lerp(1.0, saturate(1.25 - Age), saturate(Onde * 4.0));
""", (("Age", 0.3), ("Onde", 1.0), ("Fond", 0.1)), (("Couleur", (0.18, 0.6, 1.0, 1.0)), ("Direction", (0.0, 0.0, 1.0, 0.0))))
# Rayon : cœur blanc, gaine rouge, frémissement qui court vers la cible. UV.y = 0 au canon, 1 à l'impact ; Longueur en mètres.
rayon = effet("M_PFRayonLaser", """
float x = UV.y * max(Longueur, 0.1);
float court = 0.72 + 0.28 * sin(x * 9.0 - T * 95.0) * sin(x * 2.3 - T * 31.0);
float coeur = pow(saturate(F), 6.0);
float gaine = pow(saturate(F), 1.4);
return (Couleur.rgb * gaine * 9.0 + float3(1.0, 0.75, 0.6) * coeur * 26.0) * court;
""", (("Longueur", 10.0),), (("Couleur", (1.0, 0.08, 0.02, 1.0)),))
# Jet d'une turbine : bleu clair au bord de l'anneau, qui se déchire vers le bas. UV.y = 0 en haut, 1 à la pointe.
jet = effet("M_PFJetHover", """
float v = saturate(UV.y);
float a = UV.x * 6.2831853;
float n = 0.5 + 0.5 * sin(a * 3.0 + T * 9.0 + sin(v * 14.0 - T * 26.0) * 1.7);
float m = 0.5 + 0.5 * sin(v * 34.0 - T * 60.0 + a * 2.0);
float fin = pow(1.0 - v, 1.6) * smoothstep(0.0, 0.04, v);
float bord = pow(saturate(F), 0.8);
return lerp(Couleur.rgb, float3(0.75, 0.95, 1.0), pow(1.0 - v, 5.0)) * fin * bord * (0.35 + 0.65 * n) * (0.7 + 0.3 * m) * 2.2;
""", (), (("Couleur", (0.05, 0.42, 1.0, 1.0)),))
# Horizon du trou noir : noir absolu, liseré de lumière déviée sur le bord. Opaque : on ne voit rien au travers.
horizon = effet("M_PFHorizon", """
float bord = pow(1.0 - saturate(F), 3.5);
float n = 0.75 + 0.25 * sin(UV.x * 50.265 + T * 7.0) * sin(UV.y * 31.0 - T * 4.0);
return Couleur.rgb * bord * n * 14.0 + float3(1.0, 0.85, 0.6) * pow(bord, 4.0) * 20.0;
""", (), (("Couleur", (1.0, 0.36, 0.06, 1.0)),), True)
# Disque d'accrétion : UV.x = 0 au bord intérieur, 1 dehors ; UV.y = tour. Bandes de gaz en spirale, plus vives et plus rapides près du trou.
accretion = effet("M_PFDisqueAccretion", """
float r = saturate(UV.x);
float a = UV.y * 6.2831853;
float tour = T * Vitesse * lerp(6.0, 1.6, r);
float n = 0.5 + 0.5 * sin(a * 3.0 + r * 13.0 + tour * 3.0);
n *= 0.6 + 0.4 * sin(a * 7.0 - r * 29.0 + tour * 7.0);
float bandes = 0.55 + 0.45 * sin(r * 41.0 + sin(a * 2.0 + tour * 2.0) * 1.8);
float v = pow(1.0 - r, 1.5) * smoothstep(0.0, 0.05, r) * (0.35 + 0.9 * n) * bandes;
float3 c = lerp(float3(1.0, 0.92, 0.75), Couleur.rgb, saturate(r * 2.6));
return lerp(c, Couleur.rgb * float3(0.55, 0.22, 0.35), saturate(r * 1.7 - 0.6)) * v * 11.0;
""", (("Vitesse", 1.0),), (("Couleur", (1.0, 0.36, 0.05, 1.0)),))
# Onde : coquille mince, plus vive sur le bord de la sphère, parcourue d'anneaux.
onde = effet("M_PFOndeNeutron", """
float bord = pow(1.0 - saturate(F), 2.4);
float n = 0.65 + 0.35 * sin(UV.y * 90.0 - T * 22.0) * sin(UV.x * 62.8318 + T * 3.0);
return (Couleur.rgb * (bord * 3.2 + 0.10) + float3(1.0, 1.0, 1.0) * pow(bord, 5.0) * 2.0) * n;
""", (), (("Couleur", (0.12, 0.5, 1.0, 1.0)),))
# Brume radioactive : nappe basse et lente, bleu Tcherenkov.
brume = effet("M_PFBrumeNeutron", """
float a = UV.x * 6.2831853;
float n = 0.5 + 0.5 * sin(a * 5.0 + T * 0.35 + sin(UV.y * 21.0 + T * 0.5) * 1.6);
n *= 0.55 + 0.45 * sin(a * 11.0 - T * 0.6 + UV.y * 37.0);
return Couleur.rgb * pow(1.0 - saturate(F), 1.3) * (0.25 + 0.75 * n) * 0.5;
""", (), (("Couleur", (0.05, 0.35, 0.9, 1.0)),))
# Jet de gaz : filets jaune-vert qui montent et se déchirent. UV.x autour, UV.y de bas (0) en haut (1).
jetgaz = effet("M_PFJetGaz", """
float v = saturate(UV.y);
float a = UV.x * 6.2831853;
float n = 0.5 + 0.5 * sin(a * 4.0 + T * 5.0 + sin(v * 11.0 - T * 19.0) * 1.9);
float m = 0.5 + 0.5 * sin(v * 27.0 - T * 38.0 + a * 3.0 + sin(a * 2.0 + T * 3.0));
float fin = pow(1.0 - v, 1.35) * smoothstep(0.0, 0.03, v);
return lerp(float3(0.95, 1.0, 0.55), Couleur.rgb, saturate(v * 3.5)) * fin * pow(saturate(F), 1.2) * (0.25 + 0.75 * n) * (0.5 + 0.5 * m) * 0.9;
""", (), (("Couleur", (0.42, 0.62, 0.10, 1.0)),))


def brulure(nom):
    """Décalque d'un morceau de la traînée du laser (PFLaserTrail.cpp). Demi, Largeur, Marge et Depart en cm ; Age en secondes.
    Deux morceaux voisins se recouvrent de Marge de chaque côté du joint : leurs poids s'y additionnent à 1, aucun joint ne se voit."""
    chemin = MAT + "/" + nom
    m = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else None
    if m is None:
        m = outils.create_asset(nom, MAT, unreal.Material, unreal.MaterialFactoryNew())
    else:
        mel.delete_all_material_expressions(m)
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    n = noeud(m, "Custom", -500, 0)
    n.set_editor_property("code", BRULURE.strip() + "\n")
    n.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    scalaires = (("Demi", 9.0), ("Largeur", 9.0), ("Marge", 4.0), ("Rond", 1.0), ("Depart", 0.0), ("Age", 0.0), ("Fondu", 1.0))
    entrees = []
    for e in ["UV", "T"] + [k for k, _ in scalaires]:
        c = unreal.CustomInput()
        c.set_editor_property("input_name", e)
        entrees.append(c)
    n.set_editor_property("inputs", entrees)
    lie(noeud(m, "TextureCoordinate", -900, -200), "", n, "UV")
    lie(noeud(m, "Time", -900, -100), "", n, "T")
    for i, (k, v) in enumerate(scalaires):
        lie(noeud(m, "ScalarParameter", -900, i * 80, parameter_name=k, default_value=v), "", n, k)
    lueur = noeud(m, "ComponentMask", -200, 0, r=True, g=True, b=True, a=False)
    cache = noeud(m, "ComponentMask", -200, 150, r=False, g=False, b=False, a=True)
    lie(n, "", lueur, "")
    lie(n, "", cache, "")
    noir = noeud(m, "Constant3Vector", -200, -200, constant=unreal.LinearColor(0.012, 0.010, 0.009, 1.0))
    mat_ = noeud(m, "Constant", -200, 300, r=0.8)
    for x, p in ((noir, "MP_BASE_COLOR"), (lueur, "MP_EMISSIVE_COLOR"), (cache, "MP_OPACITY"), (mat_, "MP_ROUGHNESS")):
        if not mel.connect_material_property(x, "", getattr(unreal.MaterialProperty, p)):
            dit("ERREUR", "%s : %s pas relié" % (nom, p))
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)
    dit("OK", nom)


BRULURE = """
float t = (UV.x - 0.5) * 2.0 * Demi;
float s = (UV.y - 0.5) * 2.0 * Largeur;
float L = Demi - Marge;
float poids = saturate((t + L + Marge) / (2.0 * Marge)) * saturate((L + Marge - t) / (2.0 * Marge));
poids = lerp(poids, 1.0, Rond);
float r = lerp(abs(s), length(float2(t, s)), Rond) / Largeur;
float x = t + Depart;
float grain = sin(x * 0.83 + s * 1.9) * sin(x * 0.31 - s * 0.7 + 1.3) + 0.6 * sin(x * 2.1 + s * 3.7) * sin(s * 2.9 - x * 1.7);
float bord = r + 0.09 * grain;
float noir = (1.0 - smoothstep(0.42, 0.95, bord)) * (0.86 + 0.08 * grain);
float chaleur = exp(-r * r * (7.0 + Age * 9.0)) * exp(-Age * 0.6);
chaleur *= 1.0 - 0.16 * saturate(Age) * (0.5 + 0.5 * grain);
chaleur *= 0.94 + 0.06 * sin(T * 17.0 + x * 0.9);
float3 lueur = float3(1.0, 0.16, 0.02) * pow(chaleur, 1.6) * 11.0 + float3(1.0, 0.62, 0.25) * pow(chaleur, 4.5) * 16.0;
float cache = max(noir * Fondu, saturate(chaleur * 1.6));
cache = 1.0 - pow(max(1.0 - cache, 0.001), poids);
return float4(lueur * poids / max(cache, 0.05), cache);
"""
brulure("M_PFBrulureLaser")
SPECIAUX = {"SM_PF_Sphere": onde, "SM_PF_Disque": accretion, "SM_PF_Geyser": jetgaz, "SM_PF_Dome": dome, "SM_PF_Rayon": rayon, "SM_PF_Jet": jet}

# ---------------------------------------------------------------- 3. modèles
for chemin in sorted(glob.glob(os.path.join(SOURCE, "SM_*.fbx"))):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    au_sol = nom[3:] in ICONES                    # l'ensemble monté : objet lâché, il lui faut une collision
    for k, v in (("combine_meshes", True), ("auto_generate_collision", au_sol), ("generate_lightmap_u_vs", False), ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        sm.set_editor_property(k, v)
    mesh = importe(chemin, MESH, nom, ui)
    if not isinstance(mesh, unreal.StaticMesh):
        dit("ERREUR", "modèle pas importé : " + nom)
        continue
    m = SPECIAUX.get(nom) or next((i for n, i in instances.items() if nom.startswith("SM_" + n)), None)
    if m:
        for k in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(k, m)
    else:
        dit("ERREUR", nom + " : pas de matériau")
    eal.save_loaded_asset(mesh, False)
    d = mesh.get_bounding_box().max - mesh.get_bounding_box().min
    dit("OK", "%s  %.0f x %.0f x %.0f, %d triangles" % (nom, d.x, d.y, d.z, mesh.get_num_triangles(0)))

# Collecteur du 2e port thermique : matériau du jeu, comme le port lui-même (pf_machines.py)
ui = unreal.FbxImportUI()
for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
    ui.set_editor_property(k, v)
sm = ui.get_editor_property("static_mesh_import_data")
for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False), ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
    sm.set_editor_property(k, v)
double = importe(os.path.join(MODELES, "PortThermique", "SM_PortThermiqueDouble.fbx"), "/ProjetFusion/Buildings/PortThermique", "SM_PortThermiqueDouble", ui)
usine = unreal.load_asset("/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01")
if not isinstance(double, unreal.StaticMesh) or not usine:
    dit("ERREUR", "SM_PortThermiqueDouble : " + ("modèle pas importé" if usine else "MI_Factory_Base_01 introuvable"))
else:
    for k in range(len(double.get_editor_property("static_materials"))):
        double.set_material(k, usine)
    eal.save_loaded_asset(double, False)
    dit("OK", "SM_PortThermiqueDouble")

# ---------------------------------------------------------------- 4. Blueprints enfants de ceux du jeu
for asset, JEU in ENFANTS:
    classe = unreal.load_class(None, "%s.%s_C" % (JEU, JEU.rsplit("/", 1)[1]))
    if not classe:
        dit("ERREUR", "Blueprint du jeu introuvable : " + JEU)
    else:
        chemin = DEST + "/" + asset
        if eal.does_asset_exist(chemin):
            bp = unreal.load_asset(chemin)
            dit("OK", asset + " existe déjà")
        else:
            f = unreal.BlueprintFactory()
            f.set_editor_property("parent_class", classe)
            bp = outils.create_asset(asset, DEST, unreal.Blueprint, f)
            dit("NOUVEAU" if bp else "ERREUR", asset + (", enfant de " + JEU.rsplit("/", 1)[1] if bp else " pas créé. À la main : clic droit sur le Blueprint du jeu > Create Child Blueprint Class, nom %s, rangé dans ProjetFusion Content/Equipment" % asset))
        if bp:
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            g = unreal.load_class(None, "%s.%s_C" % (chemin, asset))
            if not g or not isinstance(unreal.get_default_object(g), type(unreal.get_default_object(classe))):
                dit("ERREUR", asset + " n'est pas un enfant de " + JEU.rsplit("/", 1)[1])
            if not eal.save_loaded_asset(bp, False):
                dit("ERREUR", asset + " pas enregistré")

lignes.append("")
lignes.append("TOUT EST BON" if not erreurs else "%d erreur(s)" % erreurs)
rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_equipements.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion équipements] " + l)
