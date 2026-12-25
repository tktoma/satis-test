# -*- coding: utf-8 -*-
"""
Projet Fusion — OPTIMISATION du contenu importé (2026-12-24, demande de tktoma).

Lancé par pf_tout.py, ou seul : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_optimise.py
À relancer après chaque import. Relançable sans risque : ne touche que ce qui n'est pas déjà réglé.

  1. Icônes en BC7 (4 fois moins de mémoire).            4. Collision des neuf grosses machines et du réservoir.
  2. Textures trop grandes pour leur usage.              5. Sons : compression, sons courts rangés avec leur fiche.
  3. Niveaux de détail : objets, machines, câbles.       6. Matériau du convoyeur magnétique, fichiers qui ne servent plus.
Rapport : Saved/ProjetFusion_optimise.txt
"""
import glob
import importlib
import os
import sys
import unreal

PROJET = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
MOD = os.path.join(PROJET, "Mods", "ProjetFusion")
if os.path.join(MOD, "Outils") not in sys.path:
    sys.path.insert(0, os.path.join(MOD, "Outils"))
import pf_reglages
importlib.reload(pf_reglages)

eal = unreal.EditorAssetLibrary
lignes, erreurs = [], 0


def dit(etat, texte):
    global erreurs
    erreurs += etat == "ERREUR"
    lignes.append("%-7s %s" % (etat, texte))


def assets(dossier, genre):
    """Tous les assets d'un genre sous /ProjetFusion/<dossier>."""
    for chemin in eal.list_assets("/ProjetFusion/" + dossier, True, False):
        a = unreal.load_asset(chemin)
        if isinstance(a, genre):
            yield a


def passe(titre, dossiers, genre, action):
    """Applique une action à chaque asset ; elle renvoie vrai si elle a changé quelque chose (l'asset est alors enregistré)."""
    vus = changes = echecs = 0
    liste = [a for d in dossiers for a in assets(d, genre)]
    with unreal.ScopedSlowTask(max(1, len(liste)), titre) as barre:
        barre.make_dialog(True)
        for a in liste:
            barre.enter_progress_frame(1, a.get_name())
            vus += 1
            try:
                if action(a):
                    if eal.save_loaded_asset(a, False):
                        changes += 1
                    else:
                        dit("ERREUR", "%s : %s pas enregistré" % (titre, a.get_name()))
            except Exception as e:
                echecs += 1
                if echecs <= 3:                                               # même cause pour tous : inutile de la répéter
                    dit("ERREUR", "%s : %s : %s" % (titre, a.get_name(), e))
    dit("ERREUR" if echecs else "OK", "%s : %d vus, %d modifiés%s" % (titre, vus, changes, ", %d en échec" % echecs if echecs else ""))


# ---------------------------------------------------------------- 1. icônes
def icone(t):
    if t.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_BC7:
        return False
    pf_reglages.icone(t)
    return True


passe("Icônes en BC7", ["Icons"], unreal.Texture2D, icone)
# ---------------------------------------------------------------- 2. textures
passe("Textures", ["Items", "Equipment", "World"], unreal.Texture2D, pf_reglages.taille)


# ---------------------------------------------------------------- 3. niveaux de détail
def objet(m):
    return m.get_num_triangles(0) >= 400 and pf_reglages.niveaux(m, pf_reglages.OBJETS)


def machine(m):
    return m.get_num_triangles(0) >= 8000 and m.get_name() != "SM_LocomotiveMk2_Caisse" and pf_reglages.niveaux(m, pf_reglages.MACHINES)


passe("Niveaux de détail des objets", ["Items", "Equipment", "World"], unreal.StaticMesh, objet)
passe("Niveaux de détail des machines", ["Buildings"], unreal.StaticMesh, machine)

cables = [m for m in assets("", unreal.StaticMesh) if m.get_name().startswith("SM_CableThermiqueMk")]
if len(cables) != 3:
    dit("ERREUR", "câbles thermiques : %d modèles au lieu de 3" % len(cables))
for m in cables:
    try:
        change = pf_reglages.cable(m)
        if change and not eal.save_loaded_asset(m, False):
            raise RuntimeError("pas enregistré")
        n = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_lod_count(m)
        dit("OK", "%s : %d niveaux de détail%s" % (m.get_name(), n, "" if change else " (déjà réglé)"))
    except Exception as e:
        dit("ERREUR", "%s : %s" % (m.get_name(), e))


# ---------------------------------------------------------------- 4. collisions
def collision(chemin):
    nom = os.path.splitext(os.path.basename(chemin))[0]                       # SM_<Machine>_Collision
    corps = nom[:-len("_Collision")]
    dossier = "/ProjetFusion/Buildings/%s/mesh" % corps[3:]
    mesh = unreal.load_asset(dossier + "/" + corps) if eal.does_asset_exist(dossier + "/" + corps) else None
    if not isinstance(mesh, unreal.StaticMesh):
        dit("ERREUR", "collision : modèle introuvable : " + dossier + "/" + corps)
        return
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False)):
        sm.set_editor_property(k, v)
    t = unreal.AssetImportTask()
    for k, v in (("filename", chemin), ("destination_path", dossier), ("destination_name", nom), ("replace_existing", True), ("automated", True), ("save", False), ("options", ui)):
        t.set_editor_property(k, v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    simple = unreal.load_asset(dossier + "/" + nom) if eal.does_asset_exist(dossier + "/" + nom) else None
    if not isinstance(simple, unreal.StaticMesh):
        dit("ERREUR", "collision : %s pas importé" % nom)
        return
    a, b = mesh.get_bounding_box(), simple.get_bounding_box()
    ecart = max(abs(getattr(a.min, c) - getattr(b.min, c)) for c in "xy")
    if ecart > 60.0:                                                          # mauvaise échelle ou mauvais sens : on ne casse rien
        dit("ERREUR", "collision : %s ne coïncide pas avec le modèle (%.0f cm d'écart), non utilisée" % (nom, ecart))
        return
    eal.save_loaded_asset(simple, False)
    mesh.set_editor_property("complex_collision_mesh", simple)
    corps_physique = mesh.get_editor_property("body_setup")
    corps_physique.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    eal.save_loaded_asset(mesh, False)
    dit("OK", "collision de %s : %d triangles au lieu de %d" % (corps[3:], simple.get_num_triangles(0), mesh.get_num_triangles(0)))


fichiers = sorted(glob.glob(os.path.join(MOD, "Modeles3D", "Machines", "*", "collision", "SM_*_Collision.fbx")))
if len(fichiers) != 10:
    dit("ERREUR", "collisions : %d fichiers au lieu de 10" % len(fichiers))
for f in fichiers:
    try:
        collision(f)
    except Exception as e:
        dit("ERREUR", "collision : %s : %s" % (os.path.basename(f), e))

# ---------------------------------------------------------------- 5. sons
passe("Sons", ["Sounds"], unreal.SoundWave, pf_reglages.son)

# ---------------------------------------------------------------- 6. matériau du convoyeur magnétique (posé en série par le jeu)
mat = unreal.load_asset("/ProjetFusion/Materials/M_PFEffetCable")
if not isinstance(mat, unreal.Material):
    dit("ERREUR", "M_PFEffetCable introuvable")
elif not mat.get_editor_property("used_with_instanced_static_meshes"):
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    unreal.MaterialEditingLibrary.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    dit("OK", "M_PFEffetCable : utilisable sur le convoyeur magnétique")
else:
    dit("OK", "M_PFEffetCable : déjà réglé")

# ---------------------------------------------------------------- fichiers qui ne servent plus (vérifié : ni le code, ni un autre asset)
INUTILES = ["/ProjetFusion/UI/BPW_Cheminee", "/ProjetFusion/Items/Textures/T_StabilisateurChamp_BC2",
            "/ProjetFusion/Buildings/ForeuseLaser/mesh/SM_ForeuseLaser_Helice2", "/ProjetFusion/Buildings/ExtracteurLaser/mesh/SM_ExtracteurLaser_Helice2"]
INUTILES += ["/ProjetFusion/Items/Materiaux/MI_%s_1" % n for n in ("CarbonateLithium", "CarbureBore", "CelluleThorium", "LaineRoche", "LingotNeodyme",
             "NitrureBore", "OxydeTerresRares", "PoussiereEtoile", "VerreNucleaire")]
for chemin in INUTILES:
    if not eal.does_asset_exist(chemin):
        continue
    par = [str(r) for r in eal.find_package_referencers_for_asset(chemin, True)]
    if par:
        dit("NOTE", "%s gardé : utilisé par %s" % (chemin, ", ".join(par)))
    elif eal.delete_asset(chemin):
        dit("OK", "supprimé : " + chemin)
    else:
        dit("NOTE", "pas pu supprimer : " + chemin)


# ---------------------------------------------------------------- port thermique : logo lumineux (25/12)
try:
    import pf_logo_port
    importlib.reload(pf_logo_port)
    dit("OK", "logo des ports thermiques : déjà posé" if pf_logo_port.a_son_logo() else pf_logo_port.logo_port())
except Exception as e:
    dit("ERREUR", "logo des ports thermiques : %s" % e)

# ---------------------------------------------------------------- 7. matériaux refusés par Unreal (25/12 : objets en damier gris dans le jeu)
def accepte(m):
    return unreal.MaterialEditingLibrary.get_statistics(m).get_editor_property("num_pixel_shader_instructions") > 0


commun = unreal.load_asset("/ProjetFusion/Items/M_PFObjetJeu") if eal.does_asset_exist("/ProjetFusion/Items/M_PFObjetJeu") else None
if isinstance(commun, unreal.Material) and not accepte(commun):      # le matériau de tous les objets : réparé tout de suite
    with open(os.path.join(MOD, "Outils", "pf_materiau_objets.py"), encoding="utf-8-sig") as f:
        exec(compile(f.read(), "pf_materiau_objets.py", "exec"), {"__name__": "pf_materiau_objets"})
    dit("OK" if accepte(commun) else "NOTE", "M_PFObjetJeu était refusé par Unreal : refait")

bons = 0
for m in assets("", unreal.Material):
    if m.get_editor_property("material_domain") != unreal.MaterialDomain.MD_SURFACE:
        continue
    if accepte(m):
        bons += 1
    else:
        dit("ERREUR", "matériau refusé par Unreal, damier gris dans le jeu : " + m.get_path_name())
dit("OK", "Matériaux acceptés par Unreal : %d" % bons)

lignes.append("")
lignes.append("TOUT EST BON" if not erreurs else "%d erreur(s)" % erreurs)
with open(os.path.join(PROJET, "Saved", "ProjetFusion_optimise.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion optimise] " + l)
