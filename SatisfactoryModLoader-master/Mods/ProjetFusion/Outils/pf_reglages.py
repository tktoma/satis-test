# -*- coding: utf-8 -*-
"""
Projet Fusion — réglages communs des modèles, textures et sons (2026-12-24, demande de tktoma : optimiser polygones, sons et taille des fichiers).

Ce fichier ne se lance pas : les scripts d'import et pf_optimise.py s'en servent, pour qu'un nouvel import garde les mêmes réglages.
"""
import unreal

# ---------------------------------------------------------------- textures
# Un seul format pour toutes les icônes : BC7, 4 fois moins de mémoire que RGBA sans différence visible (le jeu utilise DXT5, moins bon).
ICONE = (("compression_settings", unreal.TextureCompressionSettings.TC_BC7), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
         ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI), ("srgb", True))

# Textures d'objets dont la moitié de la taille donne la même image (écart mesuré : 36 dB et plus pour couleur et relief, 34 pour les réflexions).
MOITIE = {
    "T_AimantSupra_N", "T_AlliageIrNeutronium_MRE", "T_Antimatiere_MRE", "T_ArcheCoeur_MRE", "T_ArcheCoque_MRE", "T_BatteriePhotonique_MRE",
    "T_BidonArgon_BC", "T_BidonArgon_MRE", "T_BidonAzoteLiquide_MRE", "T_BidonCarburantOxygene_MRE", "T_BidonDeuterium_BC", "T_BidonDeuterium_MRE",
    "T_BidonEauLourde_MRE", "T_BidonHelium_MRE", "T_BidonMethane_BC", "T_BidonMethane_MRE", "T_BidonOxygene_BC", "T_BidonOxygene_MRE",
    "T_BidonTritium_MRE", "T_BlindageEtrange_MRE", "T_BlindageEtrange_N", "T_BlocCompresse_MRE", "T_Bore_MRE", "T_BoueRouge_MRE", "T_BoueRouge_N",
    "T_CapsuleOrbitale_N", "T_CapsuleTrouNoir_MRE", "T_CarbonateLithium_MRE", "T_CarbureBore_MRE", "T_CarbureBore_N", "T_ChargeNeutrons_MRE",
    "T_ChargeNeutrons_N", "T_CristalStellaire_MRE", "T_ElectrodeGraphite_N", "T_GlaceCarbonique_MRE", "T_GlaceCarbonique_N", "T_Glace_MRE",
    "T_Glace_N", "T_Graphite_MRE", "T_Graphite_N", "T_Gypse_MRE", "T_Iridium_MRE", "T_Laitier_MRE", "T_LingotLithium_MRE", "T_LingotLithium_N",
    "T_LingotNeodyme_MRE", "T_LingotNeodyme_N", "T_Lithium_MRE", "T_Lithium_N", "T_MatiereEtrange_N", "T_MatiereExotique_MRE", "T_NitrureBore_MRE",
    "T_OxydeTerresRares_MRE", "T_PlaqueComposite_MRE", "T_PlaqueComposite_N", "T_PlaqueNeutronium_MRE", "T_PoussiereEtoile_MRE",
    "T_ProcesseurQuarks_MRE", "T_SondeExtraction_MRE", "T_StabilisateurChamp_MRE", "T_TerresRares_MRE", "T_TerresRares_N", "T_Thorium_MRE",
    "T_TigeCuivre_BC", "T_TigeCuivre_MRE", "T_TrouNoirEncapsule_MRE", "T_TrouNoir_BC", "T_TrouNoir_MRE", "T_UraniumEnrichi_BC",
    "T_UraniumEnrichi_MRE", "T_VerreNucleaire_MRE",
}
# Équipements et décors : dessinés en 2048, jamais vus d'assez près pour ça. Le pistolet laser, tenu devant la caméra, garde sa taille.
MOITIE |= {"T_%s_%s" % (n, s) for n in ("FuiteGaz", "HoverMk2", "Bouclier", "NobeliskTrouNoir", "NobeliskNeutrons") for s in ("BC", "MRE", "N")}
MOITIE |= {"T_GisementLithium_MRE", "T_GisementTerresRares_MRE"}


def icone(texture):
    for cle, valeur in ICONE:
        if texture.get_editor_property(cle) != valeur:
            texture.set_editor_property(cle, valeur)


def taille(texture):
    """Limite la taille d'une texture de la liste MOITIE. L'image d'origine reste entière dans le projet : c'est réversible."""
    nom = texture.get_name()
    if nom not in MOITIE:
        return False
    limite = 1024 if nom.startswith(("T_Gisement", "T_FuiteGaz", "T_HoverMk2", "T_Bouclier", "T_Nobelisk")) else 512
    if texture.get_editor_property("max_texture_size") != limite:
        texture.set_editor_property("max_texture_size", limite)
        return True
    return False


# ---------------------------------------------------------------- niveaux de détail (part des triangles, part de l'écran)
MACHINES = ((1.0, 1.0), (0.5, 0.15), (0.2, 0.05), (0.07, 0.015))
OBJETS = ((1.0, 1.0), (0.5, 0.08), (0.2, 0.025))
# Câbles thermiques, par tronçon de 2 m : changement à environ 60, 140 et 300 m. Plus d'ombre à partir du 3e niveau (140 m).
CABLES = ((1.0, 1.0), (0.5, 0.03), (0.2, 0.0127), (0.08, 0.006))
CABLES_OMBRE = 2     # nombre de niveaux qui gardent leur ombre
# Courbés le long d'un tracé, effets, structure de l'Arche, pièces tenues devant la caméra : jamais simplifiés.
SANS_NIVEAUX = ("SM_CableThermique", "SM_ConvoyeurMagnetique", "SM_TuyauMk3", "SM_PF_", "SM_Arche_", "SM_PistoletLaser_", "SM_NobeliskTrouNoir_", "SM_NobeliskNeutrons_")


def niveaux(mesh, reglages, meme_courbe=False):
    """Pose les niveaux de détail s'ils manquent. Renvoie leur nombre, 0 si rien n'a changé."""
    editeur = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if (mesh.get_name().startswith(SANS_NIVEAUX) and not meme_courbe) or editeur.get_lod_count(mesh) >= len(reglages):
        return 0
    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    liste = []
    for part, ecran in reglages:
        r = unreal.StaticMeshReductionSettings()
        r.set_editor_property("percent_triangles", part)
        r.set_editor_property("screen_size", ecran)
        liste.append(r)
    options.set_editor_property("reduction_settings", liste)
    return editeur.set_lods_with_notification(mesh, options, False)


def cable(mesh):
    """Câble thermique : niveaux de détail, et pas d'ombre de loin (25/12). Renvoie vrai si quelque chose a changé."""
    if not niveaux(mesh, CABLES, True):
        return False
    editeur = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if editeur.get_lod_count(mesh) != len(CABLES):
        raise RuntimeError("%d niveaux de détail au lieu de %d" % (editeur.get_lod_count(mesh), len(CABLES)))
    for niveau in range(CABLES_OMBRE, len(CABLES)):
        for section in range(mesh.get_num_sections(niveau)):
            editeur.enable_section_cast_shadow(mesh, False, niveau, section)
    return True


# ---------------------------------------------------------------- sons
# Compression Bink : 40, la valeur normale d'Unreal (environ 265 kb/s en stéréo). Essayée à 20 le 24/12 pour gagner 40 Mo ; tktoma a
# demandé de revenir à la bonne qualité le 25/12. Ne plus baisser.
QUALITE_SON = 40
SON_COURT = 2.0      # secondes : en dessous, le son est rangé avec sa fiche (un fichier de moins à ouvrir, aucun retard au départ)


def son(onde):
    change = False
    if onde.get_editor_property("compression_quality") != QUALITE_SON:
        onde.set_editor_property("compression_quality", QUALITE_SON)
        change = True
    if onde.get_editor_property("duration") < SON_COURT:
        court = unreal.SoundWaveLoadingBehavior.FORCE_INLINE
        if onde.get_editor_property("loading_behavior") != court:
            onde.set_editor_property("loading_behavior", court)
            change = True
    return change
