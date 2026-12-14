# PFExtract — lecture des fichiers du jeu (lecture seule)

Outil en ligne de commande (Linux x64, autonome) basé sur CUE4Parse (la bibliothèque de FModel).
Il lit `FactoryGame-Windows.utoc/.ucas` du jeu installé, avec `CommunityResources/FactoryGame.usmap`
et la bibliothèque Oodle du moteur (`liboo2corelinux64.so.9`). Jeu actuel : `--version GAME_UE5_3` (défaut).

    PFExtract --paks <Paks> --usmap <FactoryGame.usmap> --oodle <liboo2corelinux64.so.9> lister <filtre>
    PFExtract ... json <chemin.uasset> [sortie.json]          # toutes les exports (Blueprints, matériaux)
    PFExtract ... [--uv] maillages <filtre> <dossier> [max]   # maillages LOD0 en OBJ (+ tous les UV en CSV)
    PFExtract ... texture <chemin.uasset> <sortie.raw>        # 1re mip brute (DXT1/DXT5, tableaux compris)

Compilation : `dotnet publish -c Release` dans `src/` (CUE4Parse cloné à côté, .NET 10).
Les fichiers extraits servent à étudier le style du jeu ; ils ne doivent pas être publiés.

## Ce qu'on a appris (2026-12-14)
- Machines du jeu : 10 000 à 70 000 triangles, un seul matériau principal `MI_Factory_Base_01` (maître `MM_Factory_Array`).
- UV0 dans une grille 3 x 3 (ligne du haut d'abord) : peinture principale | composite | caoutchouc foncé ;
  peinture secondaire | métal gris | plastique ; chrome | acier foncé | lumières. Voir `Factory_Base_UVSheet.png`
  (github.com/DavidHGillen/Satisfactory_ModelingTools).
- Détails par décalques flottants : `DecalColor_Masked` (planche `ColorAtlas_Alb` : bandes de danger, panneaux,
  grilles, logos) et `Decal_Normal` (`PanelAtlas_Nor`).
