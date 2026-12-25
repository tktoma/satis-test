# -*- coding: utf-8 -*-
"""
Projet Fusion — PHASE 6 « L'Arche » : matériaux + import des modèles (2026-12-22).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_arche.py
1. Importe la texture de panneaux T_PFArche_Panneaux (R = ton du panneau, G = rugosité, B = petites fenêtres).
2. Crée dans /ProjetFusion/Arche :
     M_PFArche        opaque : Couleur, Metal, Rugosite, Lumiere (tout s'allume), Fenetres (petites lumières)
     M_PFArcheMontage pièces en construction, plaque par plaque (bras, propulseurs, colonne) : Plaques, Avance, Axe, Debut, Longueur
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

plaques = importe(os.path.join(source, "T_PFArche_Plaques.png"), "T_PFArche_Plaques")
if isinstance(plaques, unreal.Texture2D):
    plaques.set_editor_property("srgb", False)
    plaques.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(plaques, False)
    lignes.append("OK     T_PFArche_Plaques")
else:
    plaques = None
    lignes.append("ÉCHEC  T_PFArche_Plaques")

# ---------------------------------------------------------------- 2. matériaux
def surface(mat):
    """Couleur, panneaux et lumières communs à M_PFArche et M_PFArcheMontage ; rend le nœud de lumière, à brancher."""
    pan = noeud(mat, "TextureSampleParameter2D", -1000, 0, parameter_name="Panneaux", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    if tex:
        pan.set_editor_property("texture", tex)
    coul = noeud(mat, "VectorParameter", -1000, -250, parameter_name="Couleur", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
    base = fois(mat, -600, -200, coul, "", pan, "R")
    sort(base, "", "MP_BASE_COLOR")
    sort(scal(mat, "Metal", -600, 0, 0.3), "", "MP_METALLIC")
    sort(fois(mat, -400, 100, pan, "G", scal(mat, "Rugosite", -700, 120, 0.8), ""), "", "MP_ROUGHNESS")
    # Vague : 0 = lumière égale, 1 = elle court le long de la pièce (bobines des antennes, de la base vers la pointe ; UV.y = hauteur)
    vag = noeud(mat, "Custom", -1000, 700)
    vag.set_editor_property("code", "float x = frac(UV.y * 0.2 - T * 0.9); return lerp(1.0, 0.25 + 1.9 * pow(1 - x, 3.0), saturate(V));")
    vag.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    ent = []
    for n in ("UV", "T", "V"):
        c = unreal.CustomInput()
        c.set_editor_property("input_name", n)
        ent.append(c)
    vag.set_editor_property("inputs", ent)
    lie(noeud(mat, "TextureCoordinate", -1300, 650), "", vag, "UV")
    lie(noeud(mat, "Time", -1300, 750), "", vag, "T")
    lie(scal(mat, "Vague", -1300, 850, 0.0), "", vag, "V")
    lum = fois(mat, -500, 250, fois(mat, -600, 250, coul, "", scal(mat, "Lumiere", -800, 300, 0.0), ""), "", vag, "")
    teinte = noeud(mat, "Constant3Vector", -1000, 400, constant=unreal.LinearColor(1.0, 0.75, 0.45, 1))
    fen = fois(mat, -800, 450, teinte, "", pan, "B")
    fen2 = fois(mat, -600, 450, fen, "", scal(mat, "Fenetres", -800, 600, 0.0), "")
    som = noeud(mat, "Add", -300, 300)
    lie(lum, "", som, "A")
    lie(fen2, "", som, "B")
    return som


mat = materiau("M_PFArche", used_with_instanced_static_meshes=True)
sort(surface(mat), "", "MP_EMISSIVE_COLOR")
mel.recompile_material(mat)
eal.save_loaded_asset(mat, False)

# Chantier (25/12) : les pièces apparaissent plaque par plaque, comme Project Assembly aux phases 1 à 5 (matériau du jeu MM_BuildEffect_PA :
# chaque plaque du masque se pose quand l'avancement dépasse son gris, avec un liseré lumineux). Ici les plaques avancent aussi le long de la
# pièce (Axe, Debut, Longueur, dans le repère du maillage). En jeu, le code remplace T_PFArche_Plaques par le masque du jeu.
mo = materiau("M_PFArcheMontage", blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True)
lumiere = surface(mo)
plq = noeud(mo, "TextureSampleParameter2D", -1000, 1000, parameter_name="Plaques", sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
if plaques:
    plq.set_editor_property("texture", plaques)
lie(fois(mo, -1200, 1000, noeud(mo, "TextureCoordinate", -1400, 1000), "", scal(mo, "Echelle", -1400, 1100, 0.17), ""), "", plq, "")
sources = unreal.MaterialPositionTransformSource
monde = [n for n in dir(sources) if n.upper().endswith("SOURCE_WORLD")]
local = [n for n in dir(sources) if n.upper().endswith("SOURCE_LOCAL")]
pos = noeud(mo, "TransformPosition", -1200, 1250)
if monde and local:
    pos.set_editor_property("transform_source_type", getattr(sources, monde[0]))
    pos.set_editor_property("transform_type", getattr(sources, local[0]))
else:
    lignes.append("ÉCHEC  M_PFArcheMontage : repères de TransformPosition introuvables")
lie(noeud(mo, "WorldPosition", -1400, 1250), "", pos, "")
axe = noeud(mo, "VectorParameter", -1400, 1400, parameter_name="Axe", default_value=unreal.LinearColor(1, 0, 0, 0))
axe3 = noeud(mo, "ComponentMask", -1200, 1400, r=True, g=True, b=True, a=False)
lie(axe, "", axe3, "")
pl = noeud(mo, "Custom", -800, 1150)
# x : la plaque est posée ; y : liseré, vif quand elle vient de se poser
pl.set_editor_property("code", """
float d = saturate((dot(P, A) - D) / max(L, 0.001));
float seuil = 0.62 * d + 0.36 * M;
float r = V * 1.06 - 0.02 - seuil;
return float2(step(0.0, r), pow(saturate(1 - r * 18), 3));
""")
pl.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
ent = []
for n in ("M", "P", "A", "D", "L", "V"):
    c = unreal.CustomInput()
    c.set_editor_property("input_name", n)
    ent.append(c)
pl.set_editor_property("inputs", ent)
lie(plq, "R", pl, "M")
lie(pos, "", pl, "P")
lie(axe3, "", pl, "A")
lie(scal(mo, "Debut", -1200, 1500, 0.0), "", pl, "D")
lie(scal(mo, "Longueur", -1200, 1600, 100.0), "", pl, "L")
lie(scal(mo, "Avance", -1200, 1700, 0.5), "", pl, "V")
pose = noeud(mo, "ComponentMask", -550, 1100, r=True, g=False, b=False, a=False)
vif = noeud(mo, "ComponentMask", -550, 1200, r=False, g=True, b=False, a=False)
lie(pl, "", pose, "")
lie(pl, "", vif, "")
sort(pose, "", "MP_OPACITY_MASK")
soudure = fois(mo, -350, 1200, noeud(mo, "Constant3Vector", -550, 1300, constant=unreal.LinearColor(10.0, 3.0, 0.3, 1)), "", vif, "")
tot = noeud(mo, "Add", -150, 1000)
lie(lumiere, "", tot, "A")
lie(soudure, "", tot, "B")
sort(tot, "", "MP_EMISSIVE_COLOR")
mel.recompile_material(mo)
eal.save_loaded_asset(mo, False)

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

def effrite(tour, travers, nom, grain=((36, 3), (110, 7), (300, 15))):
    """HLSL : bruit en morceaux de 0 à 1, sans couture sur un tour (tour de 0 à 1). Sert à ronger l'onde, la faille et son bord (Usure)."""
    return """
float NOM = 0;
{
    float poids = 0.55;
    float2 cases[3] = { GRAIN };
    for (int e = 0; e < 3; e++)
    {
        float2 g = float2(frac(TOUR) * cases[e].x, (TRAVERS) * cases[e].y + T * 0.12);
        float2 i = floor(g);
        float2 f = g - i;
        f = f * f * (3 - 2 * f);
        float j = fmod(i.x + 1, cases[e].x);
        float h00 = frac(abs(sin(i.x * 12.9898 + i.y * 78.233)) * 43758.5453);
        float h10 = frac(abs(sin(j * 12.9898 + i.y * 78.233)) * 43758.5453);
        float h01 = frac(abs(sin(i.x * 12.9898 + (i.y + 1) * 78.233)) * 43758.5453);
        float h11 = frac(abs(sin(j * 12.9898 + (i.y + 1) * 78.233)) * 43758.5453);
        NOM += poids * lerp(lerp(h00, h10, f.x), lerp(h01, h11, f.x), f.y);
        poids *= 0.6;
    }
    NOM = saturate((NOM / 1.078 - 0.2) / 0.6);
}
""".replace("NOM", nom).replace("TOUR", tour).replace("TRAVERS", travers).replace("GRAIN", ", ".join("float2(%d, %d)" % g for g in grain))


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
c += float3(0.45, 0.75, 1.0) * bord * bord * 0.7;
// un autre ciel : trois couches d'étoiles qui dérivent, visibles entre les bras du tourbillon
for (int k = 0; k < 3; k++)
{
    float2 g = p * (9 + 8 * k) + float2(T * (0.10 + 0.07 * k), 3.7 * k);
    float2 i = floor(g);
    float2 h = frac(sin(float2(dot(i, float2(127.1, 311.7)), dot(i, float2(269.5, 183.3)))) * 43758.5453);
    float d = length(frac(g) - 0.2 - 0.6 * h);
    float e = step(0.55, h.x) * pow(saturate(1 - d * 6), 4) * (0.6 + 0.4 * sin(T * 5 + 40 * h.y));
    c += lerp(float3(1, 0.85, 0.65), float3(0.7, 0.85, 1), h.y) * e * 3.5 * (1 - 0.7 * bras) * smoothstep(0.02, 0.2, r);
}
c += float3(0.02, 0.005, 0.06);
// 25/12 : à la fermeture, elle s'effrite du bord vers le centre (Usure)
""" + effrite("a / 6.2831853", "r", "usee") + """
// 25/12 : à l'ouverture, un front déchiré part du centre (Ouvert de 0 à 1), avec un liseré lumineux
float front = Ouvert * 1.5 - r - 0.22 * usee - 0.02;
float ouvre = smoothstep(0, 0.08, front);
c += float3(0.45, 0.75, 1.0) * exp(-pow(front * 9, 2)) * saturate((1 - Ouvert) * 4) * 1.4;
usee = 0.68 * usee + 0.32 * (1 - r);
float seuil = Usure * 1.12 - 0.06;
float reste = smoothstep(-0.05, 0.05, usee - seuil);
c += float3(0.45, 0.75, 1.0) * exp(-pow((usee - seuil) * 16, 2)) * saturate(Usure * 6) * 0.8;
return float4(c, reste * ouvre * (1 - smoothstep(0.80, 1.06, r + 0.05 * sin(5 * a + T) + 0.03 * sin(13 * a - 2 * T))));
""")
code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
entrees = []
for n in ("UV", "T", "Usure", "Ouvert"):
    c = unreal.CustomInput()
    c.set_editor_property("input_name", n)
    entrees.append(c)
code.set_editor_property("inputs", entrees)
lie(uv, "", code, "UV")
lie(tv, "", code, "T")
lie(scal(fa, "Usure", -1000, 300, 0.0), "", code, "Usure")
lie(scal(fa, "Ouvert", -1000, 400, 1.0), "", code, "Ouvert")
rgb = noeud(fa, "ComponentMask", -450, -50, r=True, g=True, b=True, a=False)
alp = noeud(fa, "ComponentMask", -450, 100, r=False, g=False, b=False, a=True)
lie(code, "", rgb, "")
lie(code, "", alp, "")
sort(fois(fa, -200, -50, rgb, "", scal(fa, "Intensite", -450, -180, 1.0), ""), "", "MP_EMISSIVE_COLOR")
sort(alp, "", "MP_OPACITY")
mel.recompile_material(fa)
eal.save_loaded_asset(fa, False)


def lumineux(nom, code_hlsl, params, vitesse=1.0):
    """Matériau additif sans éclairage dont toute l'image vient d'un bout de HLSL (UV, T = temps, C = couleur, + paramètres)."""
    m = materiau(nom, blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True,
                 use_translucency_vertex_fog=False)
    n = noeud(m, "Custom", -500, 0)
    n.set_editor_property("code", code_hlsl)
    n.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    liste = []
    for e in ["UV", "T", "C", "F"] + list(params):
        c = unreal.CustomInput()
        c.set_editor_property("input_name", e)
        liste.append(c)
    n.set_editor_property("inputs", liste)
    lie(noeud(m, "TextureCoordinate", -900, -200), "", n, "UV")
    lie(fois(m, -750, -80, noeud(m, "Time", -900, -100), "", scal(m, "Vitesse", -900, 0, vitesse), ""), "", n, "T")
    lie(noeud(m, "VectorParameter", -900, 80, parameter_name="Couleur", default_value=unreal.LinearColor(1, 1, 1, 1)), "", n, "C")
    # F : 1 face à la caméra, 0 sur le bord de la silhouette
    d = noeud(m, "DotProduct", -900, 300)
    lie(noeud(m, "PixelNormalWS", -1100, 280), "", d, "A")
    lie(noeud(m, "CameraVectorWS", -1100, 360), "", d, "B")
    a = noeud(m, "Abs", -780, 300)
    lie(d, "", a, "")
    lie(a, "", n, "F")
    for k, (e, v) in enumerate(params.items()):
        lie(scal(m, e, -900, 420 + 90 * k, v), "", n, e)
    sort(fois(m, -200, 0, n, "", scal(m, "Intensite", -500, 250, 1.0), ""), "", "MP_EMISSIVE_COLOR")
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)
    return m


# Panache : cœur blanc, disques de Mach serrés près de la tuyère, filaments qui descendent, bout déchiré. UV.x de 0 à 1 = gaine, de 1 à 2 = cœur.
pa = lumineux("M_PFArchePanache", """
float v = saturate(UV.y);
float coeur = step(1.0, UV.x);
float a = frac(UV.x) * 6.2831853;
float bord = pow(saturate(F), lerp(2.8, 2.0, coeur));
float n1 = sin(3 * a + 2.0 * sin(v * 9 - T * 11) + v * 5);
float n2 = sin(7 * a - v * 14 + T * 17 + 1.5 * sin(4 * a + T * 5));
float fil = 0.62 + 0.24 * n1 + 0.14 * n2;
float x = v * (13 - 5 * v) + 0.45 * (1 - saturate(F)) - T * 0.15 * sin(T * 0.6);
float mach = pow(0.5 + 0.5 * cos(6.2831853 * x), 7) * exp(-3.2 * v);
float bout = 1 - smoothstep(0.35 + 0.22 * fil, 0.98, v);
float jet = exp(-2.2 * v) * 1.2 + 0.22;
float3 vif = lerp(C, float3(0.85, 1, 0.88), lerp(0.05, 0.72, coeur) * exp(-2.5 * v));
return vif * bord * fil * bout * (jet + mach * lerp(0.7, 3.6, coeur)) * lerp(0.75, 1.3, coeur);
""", {}, 1.0)
# Étoile : cœur, halo rond qui s'éteint avant le bord du carré, 4 grandes branches et 4 petites, légère aberration colorée
et = lumineux("M_PFArcheEtoile", """
float2 p = UV * 2 - 1;
float r = length(p);
float a = atan2(p.y, p.x);
float bord = pow(saturate(1 - r), 1.5);
float c0 = exp(-60 * r * r) * 3.0 + exp(-9 * r * r) * 0.55;
float2 q = float2(p.x + p.y, p.x - p.y) * 0.7071;
float b1 = exp(-90 * abs(p.y) * (0.3 + abs(p.x))) * exp(-2.6 * abs(p.x)) + exp(-90 * abs(p.x) * (0.3 + abs(p.y))) * exp(-3.4 * abs(p.y));
float b2 = exp(-140 * abs(q.y) * (0.3 + abs(q.x))) * exp(-6 * abs(q.x)) + exp(-140 * abs(q.x) * (0.3 + abs(q.y))) * exp(-6 * abs(q.y));
float raie = 0.85 + 0.15 * sin(23 * a + 3 * sin(5 * a + T * 2));
float anneau = exp(-196 * (r - 0.52) * (r - 0.52)) * 0.10;
float3 col = lerp(C, float3(1, 1, 1), saturate(exp(-14 * r * r) + b1 * 0.5));
return (col * (c0 * raie + (b1 + 0.5 * b2) * Branches) + float3(0.5, 0.7, 1) * anneau * Branches) * bord;
""", {"Branches": 1.0}, 1.0)
# Bord de la faille : lueur dégradée des deux côtés, plus de contour blanc uni ; UV.y = 0,5 sur le bord
ha = lumineux("M_PFArcheHalo", """
float a = UV.x * 6.2831853;
float v = UV.y;
float d = v < 0.5 ? (0.5 - v) * 2 : (v - 0.5) * 2;
float flam = 0.55 + 0.25 * sin(9 * a + T * 2.0 + 2 * sin(4 * a - T)) + 0.20 * sin(23 * a - T * 3.1);
float l = exp(-d * (v < 0.5 ? 4.5 : lerp(7.0, 3.2, flam))) * (1 - d) ;
float vif = exp(-d * 26) * (0.35 + 0.65 * flam);
""" + effrite("UV.x", "v", "n") + """
float seuil = Usure * 1.12 - 0.06;
float reste = smoothstep(-0.05, 0.05, n - seuil);
float braise = exp(-pow((n - seuil) * 14, 2)) * saturate(Usure * 6) * (1 - Usure);
return (C * l * (0.45 + 0.55 * flam) + float3(0.85, 0.95, 1) * vif * 0.8) * reste + C * braise * (l + vif);
""", {"Usure": 0.0}, 0.7)
# Onde de choc (22/12, deuxième revue) : front doux, traîne qui s'efface vers l'intérieur, stries.
# Unreal retourne UV.y à l'import du FBX : v = 1 - UV.y vaut 0 au bord intérieur → 1 au bord extérieur ; tout est à zéro sur les deux bords.
# L'image derrière est poussée dans le sens de la marche (réfraction en décalage 2D ; sans ce réglage l'onde reste visible, sans déformer).
# 25/12 (tktoma : « fait ce désagréger petit à petit ») : Usure de 0 à 1, un grain fin ronge l'anneau, qui s'élargit et part en poussière.
on = lumineux("M_PFArcheOnde", """
float a = UV.x * 6.2831853;
float v = saturate(1 - UV.y);
""" + effrite("UV.x", "v", "n", ((90, 4), (260, 10), (620, 22))) + """float reste = smoothstep(-0.3, 0.3, n - (Usure * 1.6 - 0.3));
float ecart = (v - 0.78) * (v > 0.78 ? 17 - 5 * Usure : 11 - 6 * Usure);
float front = exp(-ecart * ecart);
float stries = 0.6 + 0.4 * sin(61 * a + 7 * sin(5 * a + T * 1.7)) * sin(23 * a - T * 2.3);
float traine = v * v * 0.22 * stries;
float poussiere = pow(n, 6) * front * saturate(Usure * 3) * 0.35;
float bords = smoothstep(0, 0.35, v) * (1 - smoothstep(0.86, 0.97, v));
float3 vif = lerp(C, float3(0.92, 0.97, 1), front * front * 0.45 * (1 - Usure));
return ((vif * front + C * traine) * reste + C * poussiere) * bords;
""", {"Usure": 0.0}, 1.0)
try:
    modes = [n for n in dir(unreal.RefractionMode) if "2D" in n.upper()]
    on.set_editor_property("refraction_method", getattr(unreal.RefractionMode, modes[0]))
    df = noeud(on, "Custom", -500, 600)
    df.set_editor_property("code", """
float v = saturate(1 - UV.y);
float2 g = -float2(ddx(UV.y), ddy(UV.y));
g /= max(length(g), 1e-6);
float p = exp(-pow((v - 0.80) * 13, 2)) - 0.6 * exp(-pow((v - 0.60) * 11, 2));
return g * p * Force * smoothstep(0, 0.35, v) * (1 - smoothstep(0.86, 0.97, v));
""")
    df.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    liste = []
    for e in ("UV", "Force"):
        c = unreal.CustomInput()
        c.set_editor_property("input_name", e)
        liste.append(c)
    df.set_editor_property("inputs", liste)
    lie(noeud(on, "TextureCoordinate", -900, 600), "", df, "UV")
    lie(scal(on, "Deforme", -900, 700, 0.06), "", df, "Force")
    sort(df, "", "MP_REFRACTION")
    mel.recompile_material(on)
    eal.save_loaded_asset(on, False)
    lignes.append("OK     déformation de l'image par l'onde (%s)" % modes[0])
except Exception as e:
    lignes.append("INFO   onde sans déformation de l'image : %s" % e)
lignes.append("OK     M_PFArche, M_PFArcheMontage, M_PFArcheFx, M_PFArcheFaille, M_PFArchePanache, M_PFArcheEtoile, M_PFArcheHalo, M_PFArcheOnde")

# emplacement : (parent, couleur, paramètres)
EMPLACEMENTS = {
    "ivoire": (mat, (0.50, 0.48, 0.44), dict(Metal=0.15, Rugosite=0.8)),
    "ardoise": (mat, (0.20, 0.24, 0.36), dict(Metal=0.3, Rugosite=0.75)),
    "laiton": (mat, (0.80, 0.50, 0.16), dict(Metal=1.0, Rugosite=0.55)),
    "bleui": (mat, (0.16, 0.12, 0.36), dict(Metal=1.0, Rugosite=0.45)),
    "fenetre": (mat, (1.0, 0.72, 0.40), dict(Lumiere=2.5)),
    "balise": (mat, (1.0, 0.03, 0.01), dict(Lumiere=6.0)),
    "panache": (pa, (0.10, 1.0, 0.28), dict(Intensite=2.0)),
    "etoile": (et, (0.55, 0.80, 1.0), dict(Intensite=1.0)),
    "halo": (ha, (0.25, 0.50, 1.0), dict(Intensite=1.0)),
    "onde": (on, (0.30, 0.62, 1.0), dict(Intensite=1.0)),
    "orange": (mat, (0.90, 0.22, 0.04), dict(Metal=0.15, Rugosite=0.75, Fenetres=1.0)),
    "gris": (mat, (0.10, 0.12, 0.22), dict(Metal=0.3, Rugosite=0.75, Fenetres=1.0)),
    "acier": (mat, (0.42, 0.44, 0.47), dict(Metal=0.9, Rugosite=0.6)),
    "sombre": (mat, (0.035, 0.035, 0.045), dict(Metal=0.6, Rugosite=0.8, Fenetres=0.6)),
    "cuivre": (mat, (0.78, 0.32, 0.13), dict(Metal=1.0, Rugosite=0.5)),
    "bandeau": (mat, (1.0, 0.45, 0.12), dict(Lumiere=4.0)),
    "antenne": (mat, (0.25, 0.65, 1.0), dict(Lumiere=2.0, Vague=0.6)),
    "tuyere": (mat, (0.10, 1.0, 0.30), dict(Lumiere=2.0)),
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
ANCIENS = ["SM_Arche_Seg0", "SM_Arche_Seg1", "SM_Arche_Seg2"]          # remplacés le 22/12 par trois variantes chacun (A, B, C)
for nom in ANCIENS:
    if eal.does_asset_exist(DEST + "/" + nom):
        eal.delete_asset(DEST + "/" + nom)
        lignes.append("ancien modèle retiré : " + nom)
fichiers = [f for f in sorted(glob.glob(os.path.join(source, "SM_Arche_*.fbx"))) if os.path.splitext(os.path.basename(f))[0] not in ANCIENS]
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
