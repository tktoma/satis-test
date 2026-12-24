# Projet Fusion — ta partie

Tout le code C++ est fait. Il te reste à **compiler**, puis à créer dans l'éditeur ce que le code ne peut pas créer : les **Blueprints des bâtiments** (avec leur modèle 3D et leurs ports) et les **icônes**.

Le mod s'appelle `ProjetFusion`. Tous les chemins ci-dessous sont relatifs au dossier `Content` du mod, qui s'affiche dans l'éditeur sous `/ProjetFusion/`.

---

## 1. Compiler

1. Fais un clic droit sur `FactoryGame.uproject`, puis choisis **Generate Visual Studio project files**.
2. Ouvre le `.sln` et compile en **Development Editor / Win64**.
3. Ouvre l'éditeur. Si la compilation échoue, envoie-moi le log d'erreurs.

---

## 2. Les bâtiments à créer

(Machines du jeu réutilisées : **raffinerie** pour la glace, la glace carbonique, l'UF6 et l'azote liquide ; **mélangeur** pour le lavage du gaz toxique ; **réservoirs tampons** du jeu pour stocker les gaz. Pas de congélateur, convertisseur ni laveur du mod. Le seul réservoir du mod est le **réservoir de froid** du réseau thermique, voir 3 sexies.)

Pour chaque ligne : crée un **Blueprint Class** avec la **classe parente** indiquée, nomme-le **exactement** `Build_<Nom>`, et range-le dans `/ProjetFusion/Buildings/<Nom>/`.

Le code charge ces Blueprints par leur chemin. Un nom faux = bâtiment introuvable (un avertissement apparaît dans le log).

| Nom | Classe parente | Ports à ajouter |
|---|---|---|
| `Radiateur` | `PFRadiator` | 1 connexion électrique |
| `Refroidisseur` | `PFFluidCooler` | 1 tapis entrée, 1 tuyau entrée, 1 tuyau sortie, électricité |
| `TourRefroidissement` | `PFCoolingTower` | 1 tuyau entrée, 1 tuyau sortie, électricité |
| `TurbineVapeur` | `PFSteamTurbine` | 1 tuyau entrée, 1 tuyau sortie, électricité |
| `CollecteurGaz` | `PFGasCollector` | 1 tuyau sortie, électricité |
| `Cheminee` | `PFGasVent` | 1 ou plusieurs tuyaux entrée |
| `MachineTri` | `FGBuildableManufacturer` | 1 tuyau entrée, 3 tuyaux sortie, 1 tapis sortie, électricité |
| `Electrolyseur` | `FGBuildableManufacturer` | 1 tuyau entrée, 2 tuyaux sortie, électricité |
| `ModuleForeuse` | `PFDrillModule` | 1 tapis **sortie**, 1 tuyau **sortie**, électricité |
| `ChambreIrradiation` | `PFIrradiationChamber` | 1 tapis entrée, 1 tuyau sortie, électricité |
| `CentraleFusion` | `PFFusionReactor` | 1 tapis entrée (pastilles), 1 tuyau entrée (hélium), électricité |
| `Accumulateur` | `FGBuildableManufacturerVariablePower` | 2 tapis entrée, 1 tuyau entrée, 2 tapis sortie, électricité — voir 3 septies |
| `ReservoirFroid` | `PFColdReservoir` | **aucun** (pas d'électricité ; le port thermique est ajouté par le code), voir 3 sexies |

### Le plus simple pour démarrer

Ouvre le Blueprint d'une machine du jeu qui ressemble (par exemple `Build_OilRefinery` ou `Build_Blender`), et copie ses composants : le mesh, les `FGFactoryConnectionComponent` (tapis), les `FGPipeConnectionFactory` (tuyaux), le `FGPowerConnectionComponent`, la clearance et l'hologramme. Pour un premier test, **un simple cube** comme mesh suffit.

### Réglages dans chaque Blueprint

- **Display Name** et **Description** : le même texte que dans le menu de construction (le code les met sur le descripteur, mais certains écrans lisent ceux du Blueprint).
- **Power Consumption** : **rien à régler**, la consommation de chaque bâtiment est imposée par le code (`PFBalance::GetBuildingPowerMW`), la valeur du Blueprint est ignorée.
- **Can Change Potential** : coché sur les machines à recettes, sinon elles ne peuvent pas être overclockées.
- Pour les tuyaux : **Pipe Connection Type** = `Producer` pour une sortie, `Consumer` pour une entrée.
- Pour la **centrale à fusion** : règle **Supplemental To Power Ratio** (débit d'hélium). Prends la centrale nucléaire du jeu comme référence.

Tu n'as **rien** à créer pour les descripteurs, les recettes et les jalons : ils sont en C++.

Tant qu'un Blueprint de bâtiment n'existe pas, sa recette de construction n'est simplement pas débloquée. Tu peux donc créer les bâtiments un par un et tester au fur et à mesure.

---

## 3. Les icônes (optionnel au début)

Importe des textures 256×256 dans `/ProjetFusion/Icons/`, nommées `T_<Nom>`. Le code les branche tout seul. Sans icône, l'objet apparaît sans image, mais il fonctionne.

- **Objets** : `T_Lithium`, `T_TerresRares`, `T_Laitier`, `T_BoueRouge`, `T_Bore`, `T_Thorium`, `T_Glace`, `T_GlaceCarbonique`, `T_AimantPermanent`, `T_AimantSupra`, `T_PastilleFusion`, `T_UraniumEnrichi`, `T_EauLourde`, `T_AzoteLiquide`, `T_EauChaude`, `T_AirAmbiant`, `T_Oxygene`, `T_Argon`, `T_GazToxique`, `T_Deuterium`, `T_Tritium`, `T_Helium`, `T_GazHelium`, `T_CO2`, `T_Methane`, `T_UF6`, et depuis le 2026-12-10 : `T_CarbonateLithium`, `T_LingotLithium`, `T_OxydeTerresRares`, `T_LingotNeodyme`, `T_CarbureBore`, `T_CelluleThorium`, `T_Gypse`, `T_VerreNucleaire`, `T_SaumureLithium`, `T_SolutionTerresRares`, `T_AcideBorique`, `T_CarburantOxygene`, `T_BidonOxygene`, `T_BidonArgon`, `T_BidonMethane`, `T_BidonHelium`, `T_BidonDeuterium`, `T_BidonTritium`, `T_BidonAzoteLiquide`, `T_BidonEauLourde`, et depuis le 2026-12-11 : `T_MethaneBrut`, `T_DechetsIrradies`, `T_TigeCuivre`, `T_Graphite`, `T_NitrureBore`, `T_StabilisateurPlasma`, `T_LaineRoche` (sans texture, ces objets reprennent l'icône d'un objet du jeu proche)
- **Bâtiments** : `T_<Nom>` avec les 16 noms du tableau (par exemple `T_Radiateur`), et `T_TuyauMk3`.
- **Jalons** : `T_Schematic_Thermodynamique`, `T_Schematic_Chimie`, `T_Schematic_Gaz`, `T_Schematic_NucleaireAvance`, `T_Schematic_ThermoAvancee`, `T_Schematic_Fusion`. Sans elles, les jalons reprennent l'icône d'un jalon du jeu.

---

## 3 bis. Le panneau d'overclock 400 % (après « Thermodynamique avancée »)

**Tout est en C++ depuis le 2026-12-14** (`UPFOverclockWidget`) : plus aucun asset à faire.
Le module `UPFGameInstanceModule` crée lui-même le hook (log : « panneau d'overclock ajouté au jeu (C++) ») :
- inséré dans l'Overlay `mOverClockPanel` du `Widget_Overclock` du jeu, à l'index 3 (sous le CanvasPanel du jeu,
  donc les emplacements de shards du jeu restent devant et cliquables), marge 16 / 10 / 16 / 33 ;
- quand la machine chauffe et que l'amélioration est débloquée, la barre, le curseur, la colonne de gauche et les
  graduations du jeu sont cachés et remplacés par des copies exactes (styles recopiés depuis les widgets du jeu,
  même matériau de barre `MM_UI_OverclockingSlider`), graduées 0 / 100 / 200 / 300 / 400 % ;
- géométrie du jeu : 0→100 % sur 40 % de la barre, puis une tranche par emplacement de shards (2 shards chacun) ;
- ligne en plus sous la production visée : « Réel : X /min (Y %) » quand la chaleur ralentit la machine.

Les anciens assets `Content/UI/BPW_Overclock` et `Content/UI/WBH_Overclock` ne servent plus : ils peuvent être supprimés.

---|---|---|
   | `Content` | Canvas Panel — **obligatoire** | tout l'affichage, caché quand l'amélioration n'est pas débloquée |
   | `PercentInput` | Editable Text | saisie du pourcentage (Entrée pour valider) |
   | `Slider` | Slider | curseur 0 → 400 % |
   | `FillBar` | Progress Bar | remplie jusqu'à la vitesse réglée |
   | `LimitBar` | Progress Bar (derrière FillBar) | remplie jusqu'au maximum des shards posés |
   | `RateText` | Text | production visée, « 160 / min » |
   | `ShardText` | Text | « Shards : 3 / 6 » |
   | `AddShardButton` | Button | « + » : pose un shard depuis l'inventaire du joueur |
   | `RemoveShardButton` | Button | « − » : retire un shard et le rend au joueur |
   | `ShardIcon_0` … `ShardIcon_5` | Image | un shard chacun : plein = posé, pâle = libre |

   Une 3ᵉ zone `ZoneShards` (anchors 0.40,0 → 1,0.68) recouvre les cases du jeu, qui ne savent pas afficher 2 shards par case.

   Graduations : 5 textes fixes `0 %`, `100 %`, `200 %`, `300 %`, `400 %`, espacés régulièrement sous la barre.

2. **`WBH_Overclock`** : Data Asset de type **Widget Blueprint Hook Data** :
   - Widget Class : `Widget_Overclock` (panneau du jeu) ;
   - New Widget Class : `BPW_Overclock` ; New Widget Name : `PF_Overclock` ;
   - Parent Widget Name : le panneau racine de `Widget_Overclock` (liste déroulante) ;
   - Slot Configuration : **Canvas**, placé sur la partie gauche (vitesse + barre), Z Order élevé.

Le module `UPFGameInstanceModule` charge `WBH_Overclock` tout seul au lancement (log : « panneau d'overclock ajouté au jeu »).
Les cases de shards du jeu sont recouvertes par `ZoneShards` : on pose/retire les shards avec les boutons + et −.

---

## 3 ter. Le réseau thermique (câbles, supports, raccords)

Le refroidissement ne marche plus « dans un rayon » : il faut relier chaque machine à un radiateur ou un
refroidisseur avec des **câbles thermiques**. Le C++ fait tout le calcul (`PFThermal.h`, `PFThermalNetwork.cpp`).

**Ports** : les machines du jeu qui chauffent, les radiateurs et les refroidisseurs reçoivent **automatiquement**
un port thermique au-dessus d'eux. Pour placer le port ailleurs sur un bâtiment du mod (radiateur…), ajoute toi-même
un composant **PFThermalConnection** dans son Blueprint : le port automatique n'est alors pas créé.

| Bâtiment (`Build_<Nom>`) | Classe parente | Base conseillée (à copier) |
|---|---|---|
| `CableThermiqueMk1` / `Mk2` / `Mk3` | `PFThermalCableMk1` / `Mk2` / `Mk3` | `Build_Pipeline` : mesh plus fin, même hologramme (`FGPipelineHologram`) |
| `SupportCable` | même classe que `Build_PipelineSupport` | remplacer sa connexion par un **PFThermalConnection** (Snap Only) |
| `SupportCableMural` | même classe que `Build_PipelineSupportWall` | idem |
| `SupportCablePlafond` | à voir selon ce que propose le jeu | idem |
| `FusionneurThermique` (affiché « Jonction thermique ») | `PFThermalJunction` | 4 composants **PFThermalConnection**, hologramme `FGFactoryHologram`. Pas de répartiteur : la chaleur n'a pas de sens, un seul nœud suffit |

Dans l'hologramme du câble (copie de `Holo_Pipeline`), mets les recettes de support par défaut sur
`PFBuild_SupportCable` et `PFBuild_SupportCableMural`.

Débits : Mk1 100 °C, Mk2 250 °C, Mk3 600 °C. Déblocage : Mk1, supports et raccords avec Thermodynamique,
Mk2 avec Gaz, Mk3 avec Thermodynamique avancée.

---

## 3 quater. Le tuyau Mk3 (1 200 m³/min)

Pour sortir le surplus des extracteurs de pétrole poussés à 400 % (6 Power Shards) : un nœud pur donne alors
960 m³/min, plus que le tuyau Mk2 (600). Le Blueprint est un **enfant du tuyau Mk2 du jeu** : il garde son modèle,
son hologramme, ses supports et ses raccords. Le code impose le débit (`PFBalance::PipeMk3FlowPerMinute`), le nom et
la description ; le descripteur, la recette (2 tôles d'aluminium alclad + 1 plastique par mètre) et le déblocage
(« Thermodynamique avancée ») sont en C++.

1. Dans le Content Browser, ouvre `ProjetFusion Content` > `Buildings`.
2. Clic droit dans le vide > **New Folder**, nomme-le `TuyauMk3`, puis double-clique dessus.
3. Clic droit dans le vide > **Blueprint Class**. En bas de la fenêtre, déplie **All Classes**, tape
   `Build_PipelineMK2` et choisis **Build_PipelineMK2** (pas `_NoIndicator`), puis **Select**.
4. Nomme-le exactement `Build_TuyauMk3`, puis **Entrée**.
5. Ouvre-le, clique **Compile** puis **Save**. Rien d'autre à régler.

6. Dans **Class Defaults**, mets **Display Name** = `Tuyau Mk3` et une **Description** (le Blueprint hérite de
   « Pipeline Mk.2 » ; le code corrige le nom en jeu, mais l'éditeur et certains écrans lisent celui du Blueprint).

**Variante sans indicateur de débit** (2026-12-11) : mêmes étapes dans un dossier `TuyauMk3SansIndicateur`, Blueprint
`Build_TuyauMk3SansIndicateur`, enfant de **Build_PipelineMK2_NoIndicator**, Display Name `Tuyau Mk3 (sans indicateur)`.
Débloquée avec le Mk3, rangée à côté du Mk2 sans indicateur.

Pas de pompe Mk3 : les pompes, les vannes et les jonctions du jeu suivent le débit des tuyaux branchés.
Icône : `T_TuyauMk3` (optionnelle ; sans elle, celle du tuyau Mk2).

---

## 3 quinquies. Effet chaud / froid des câbles thermiques (matériau M_PFEffetCable)

Le code pose un matériau « par-dessus » (overlay) tous les meshes du câble, quelle que soit leur forme :
bleu quand du froid circule (plus fort avec la charge), orange près de la limite, rouge en surcharge.
Sans ce matériau, il n'y a simplement pas d'effet.

1. Content Browser : `ProjetFusion Content`, clic droit > **New Folder** > `Materials`, double-clic dessus.
2. Clic droit dans le vide > **Material**, nomme-le exactement `M_PFEffetCable`, double-clic pour l'ouvrir.
3. Clique sur le gros nœud du matériau (à droite). Dans **Details** : **Blend Mode** = `Additive`, **Shading Model** = `Unlit`.
4. Clic droit dans le graphe, tape `VectorParameter`, nomme-le `Couleur` (valeur par défaut : R 0,15 G 0,55 B 1).
5. Clic droit, `ScalarParameter`, nomme-le `Intensite` (sans accent ; valeur par défaut 0).
6. Clic droit, `Multiply`. Relie `Couleur` (sortie blanche du haut) à A, `Intensite` à B, et la sortie du Multiply à **Emissive Color**.
7. (Facultatif, plus joli) : entre le Multiply et Emissive Color, un second `Multiply` avec un `Constant` à 3 pour briller plus.
8. **Apply**, **Save**.

Pour un autre rendu sur un câble précis : dans son Blueprint, **Class Defaults** > **Effect Material**, choisis un autre
matériau qui a les mêmes paramètres `Couleur` et `Intensite`.

## 3 sexies. Le réservoir de froid (Build_ReservoirFroid)

Il se branche au réseau thermique comme un radiateur, mais sans électricité : il se charge avec le froid en trop et le rend pendant les pics (60 °C au plus, 5 minutes de réserve).

Le plus rapide : partir du radiateur.

1. Content Browser : `ProjetFusion Content` > `Buildings`. Clic droit dans le vide > **New Folder** > `ReservoirFroid`.
2. Ouvre `Buildings/Radiateur`. Clic droit sur `Build_Radiateur` > **Duplicate**. Nomme la copie exactement `Build_ReservoirFroid`.
3. Glisse `Build_ReservoirFroid` dans le dossier `ReservoirFroid` > **Move Here**.
4. Double-clic dessus. En haut : **File** > **Reparent Blueprint** > tape `PFColdReservoir` > clic dessus.
5. Dans **Components** (à gauche) : clic sur le composant électrique (`FGPowerConnection...`), puis touche **Suppr**. Puis **Class Defaults** > cherche `Interact Widget` > mets **None** (le réservoir n'a pas de curseur ; son état se lit avec `/pf_chaleur`).
6. Remplace le mesh par deux formes simples (bouton **+ Add** > `Static Mesh`, puis **Static Mesh** = `Cylinder` ou `Cube` dans Details) :

| Pièce | Mesh | Location (X, Y, Z) | Rotation (X, Y, Z) | Scale (X, Y, Z) |
|---|---|---|---|---|
| Socle | `Cube` | 0, 0, 25 | 0, 0, 0 | 4, 4, 0,5 |
| Cuve | `Cylinder` | 0, 0, 275 | 0, 0, 0 | 3,5, 3,5, 4,5 |

(Les formes de base font 1 m : la cuve fait 3,5 m de large et 4,5 m de haut, posée sur un socle de 4 × 4 m.)

7. La boîte de **Clearance** : **Box Extent** = 200, 200, 250 et **Location** = 0, 0, 250.
8. **Class Defaults** > **Display Name** = `Réservoir de froid`. **Compile**, **Save**.

Le port thermique apparaît tout seul sur le côté droit (+Y), comme sur les machines. Pour le placer ailleurs : ajoute toi-même un composant `PFThermalConnection` dans le Blueprint.

## 3 septies. L'accumulateur (Build_Accumulateur, palier « Hautes énergies »)

Machine à électricité variable, comme l'accélérateur de particules (jusqu'à 20 000 MW pendant un trou noir). Guide détaillé : doc « Projet Fusion — Blueprints à faire » (https://claude.ai/artifact/JeUZhwzNZuvNzsovvjh4Fi).

1. Content Browser : `ProjetFusion Content` > `Buildings` > **New Folder** `Accumulateur`.
2. Le plus simple : **Duplicate** `Build_Electrolyseur`, nomme la copie `Build_Accumulateur`, range-la dans `Accumulateur`, puis **File** > **Reparent Blueprint** > `FGBuildableManufacturerVariablePower` (elle garde l'hologramme, la clearance et le panneau de machine). Supprime ses meshes et ses 2 sorties tuyau ; garde l'entrée tuyau et la prise, à déplacer (tableau ci-dessous).
3. Ouvre-le. **Class Defaults** (bouton en haut) :
   - **Power Consumption Curve** = `HadronColliderPowerConsumptionCurve` ;
   - **Estimated Mininum Power Consumption** = 2000, **Estimated Maximum Power Consumption** = 20000 ;
   - **Power Consumption** = 0 (c'est la recette qui donne l'électricité) ;
   - **Is Useable** coché, **Interact Widget Class** = la même que dans `Build_HadronCollider` (ouvre-le pour regarder), **Can Change Potential** coché ;
   - **Display Name** = `Accumulateur`.
4. **Components** : sous le Root Component, ajoute (bouton **+ Add**) :

| Composant | Type | Location (X, Y, Z) | Rotation (X, Y, Z) | Scale / réglage |
|---|---|---|---|---|
| Socle | Static Mesh `Cube` | 0, 0, 50 | 0, 0, 0 | 10, 10, 1 |
| Sphère | Static Mesh `Sphere` | 0, 0, 500 | 0, 0, 0 | 7, 7, 7 |
| Entrée 1 | `FGFactoryConnectionComponent`, Direction **Input** | -500, -200, 100 | 0, 0, 180 | |
| Entrée 2 | `FGFactoryConnectionComponent`, Direction **Input** | -500, 200, 100 | 0, 0, 180 | |
| Plasma | `FGPipeConnectionFactory`, **Consumer** | -500, 0, 175 | 0, 0, 180 | |
| Sortie 1 | `FGFactoryConnectionComponent`, Direction **Output** | 500, -200, 100 | 0, 0, 0 | |
| Sortie 2 | `FGFactoryConnectionComponent`, Direction **Output** | 500, 200, 100 | 0, 0, 0 | |
| Sortie tuyau (palier 10, plasma quark-gluon) | `FGPipeConnectionFactory`, **Producer** | 500, 0, 175 | 0, 0, 0 | |
| Électricité | `FGPowerConnectionComponent` | 0, -500, 100 | 0, 0, 0 | |

   Face +Y : la prise électrique est à -Y pour laisser **+Y libre** (port thermique automatique, l'accumulateur chauffe comme une machine).
5. **Clearance** : Box Extent 500, 500, 600, Location 0, 0, 600. **Compile**, **Save**.

Recettes : charge de neutrons (barre de contrôle + poutres encastrées par tapis, plasma par tuyau → 1 tapis), trou noir (1 tapis → 2 tapis : le trou noir et la matière exotique rendue).

---

## 4. Les sites sur la carte

Les gisements de lithium, le gisement unique de terres rares et les sources d'hélium ne sont **pas encore placés** : je ne peux pas choisir des positions sans voir la carte.

**Pour tester tout de suite**, tape en jeu :

```
/pf_ajouter lithium pur
/pf_ajouter terresrares normal
/pf_ajouter helium
```

Le site est posé 4 m devant toi et mémorisé sur ton PC.

**Pour les positions définitives**, va à chaque endroit choisi et tape `/pf_position lithium pur`. La commande affiche une ligne à coller dans `Source/ProjetFusion/Private/World/PFSites.cpp`, puis recompile. Ces positions seront distribuées à tous les joueurs du mod.

---

## 5. Les commandes de test

**Depuis le 24/12** : les commandes de test ne marchent que pour l'hôte de la partie (ou un administrateur du serveur), et seulement si le
réglage de partie « Commandes de test » est coché (menu principal, création de partie, rubrique « Projet Fusion »). Il est coché par défaut
tant que `PFBalance::bPublicVersion` vaut `false` ; à passer à `true` avant de distribuer le mod. Les commandes d'information
(`/pf_aide`, `/pf_info`, `/pf_chaleur`, `/pf_reseau`, `/pf_zone`, `/pf_stats`, `/pf_son`, `/pf_codex`) restent ouvertes à tous.

La **difficulté de la chaleur** (Désactivée, Facile, Difficile, Extrême) se choisit au même endroit, avant de créer la partie. Elle est gardée
dans la sauvegarde. `/pf_difficulte` seul l'affiche ; avec un mode, il la change (commande de test).

| Commande | Effet |
|---|---|
| `/pf_chaleur` | Température, refroidissement et vitesse de la machine la plus proche ; remplissage du réservoir de froid le plus proche |
| `/pf_difficulte [off\|facile\|difficile\|extreme]` | Affiche la difficulté de la partie, ou la change (test) |
| `/pf_position [type] [pureté]` | Affiche ta position au format de `PFSites.cpp` |
| `/pf_ajouter <type> [pureté]` | Pose un site devant toi |
| `/pf_aide` | **Liste de toutes les commandes du mod** |
| `/pf_verifier` | **À lancer en premier** : Blueprints manquants, recettes sans machine, jalons débloqués, codex, Arche, chaleur (détail dans le log, lignes « [Vérification] ») |
| `/pf_jalon liste` / `tous` / `<nom>` | Liste ou débloque des jalons sans les payer : jalons et recherches M.A.M. du mod (`/pf_jalon fusion`), ou du jeu par numéro (`/pf_jalon 9-5`) |
| `/pf_kit liste` / `<bâtiment> [n]` | Donne les matériaux pour construire n bâtiments du mod (`/pf_kit Accumulateur 2`) |
| `/pf_donner <objet> [n]` | Donne un objet solide (`/pf_donner TrouNoirEncapsule 5`) |
| `/pf_remplir [cycles]` | Remplit l'entrée de la machine la plus proche (30 m) pour n cycles de sa recette, **fluides compris** ; centrale électrique : carburant, eau ou hélium à ras bord (et les aimants de la fusion), avec un autre carburant si on le nomme (`/pf_remplir CompactedCoal`) ; à côté d'un réservoir de froid : `/pf_remplir 50` le met à 50 % |
| `/pf_vider` | Vide la sortie de la machine ou de la foreuse la plus proche |
| `/pf_temperature <°C>` | Impose la température de la machine qui chauffe la plus proche : 125 → rendement 55 % ; 151 → arrêt d'urgence et alerte dans le chat |
| `/pf_aspirer [carte\|dehors]` | Simule l'aspiration par un trou noir (au hasard, sur la carte, ou hors de la carte = mort) |
| `/pf_vitesse <x>` | Accélère le temps (0,1 à 20). **Remets `/pf_vitesse 1`** après le test |
| `/pf_codex` | Messages du codex du mod, joués ou non |
| `/pf_info` | Tout sur la machine la plus proche : recette, progression, overclock, électricité, chaleur, contenu des entrées et sorties |
| `/pf_reseau` | Réseau thermique de la machine la plus proche : chaleur à évacuer, froid disponible, nombre de machines, refroidisseurs et câbles |
| `/pf_electricite [reset]` | Production, consommation, pic possible et disjoncteur du réseau électrique le plus proche ; `reset` réarme le disjoncteur (pics de l'accumulateur) |
| `/pf_overclock <pourcent>` | Overclock de la machine la plus proche ; les éclats nécessaires sont ajoutés tout seuls (6 éclats = 400 %) |
| `/pf_recette [nom]` | Sans nom : recettes débloquées de la machine la plus proche ; avec un morceau de nom : la choisit (`/pf_recette ammoniac`) |
| `/pf_soin` | Soin complet (gaz du marais, radiations) |
| `/pf_aller X Y [Z]` | Téléportation aux coordonnées du jeu en cm (Satisfactory Calculator) ; sans Z : au sol |
| `/pf_inventaire vider` | Vide ton inventaire (après les kits) |
| `/pf_points <objet>` | Points AWESOME d'un objet (0 = refusé par le puits) |
| `/pf_traces on\|off` | Traces détaillées du mod dans le log (à couper ensuite : le log grossit vite) |
| `/pf_stats` | Nombre de bâtiments du mod posés, par type |
| `/pf_phases [n]` | Phases de l'ascenseur (prototype de l'Arche) ; n = passer à une phase, **sauvegarde de test seulement** |

Astuce : les **paramètres de partie avancés** du jeu (pas de coût de construction, pas d'électricité, mode vol…) se combinent bien avec ces commandes pour tester vite. Teste les vraies contraintes (électricité, coûts) sur une autre sauvegarde.

---

Les neuf commandes d'information (`/pf_aide`, `/pf_info`, `/pf_chaleur`, `/pf_reseau`, `/pf_zone`, `/pf_stats`, `/pf_son`, `/pf_codex`, `/pf_difficulte`) répondent dans la langue du jeu : français, ou anglais pour toutes les autres langues. Les commandes de test répondent en français.

## 5 bis. Les recettes alternatives (24/12)

74 alternatives du mod sortent des **disques durs**, tirées au sort avec celles du jeu (`PFAlternates.cpp`). Une alternative n'entre dans le tirage que si ses jalons sont achetés. Quand elle demande une pièce qui ne sert qu'à elle (bobine à aimants, acide borique, cellule au thorium), le disque donne aussi la recette de cette pièce. Trois autres se gagnent au M.A.M. (cartouches, poudre, verre blindé). Une partie qui avait déjà des alternatives du mod les garde. Disques durs en plus de ceux de la carte : boutique AWESOME du jeu (100 coupons, après le jalon 8-5), butin des capsules orbitales (1 par capsule), mission « épaves en orbite » de la catapulte (5 par mission). Pour tout débloquer d'un coup : `/pf_jalon alternatives`.

## 6. Ce qu'il faut tester en priorité

1. **Le chargement** : dans `FactoryGame.log`, cherche `Projet Fusion : données appliquées` et d'éventuels `Objet du jeu introuvable` ou `Blueprint manquant`.
2. **Les jalons** : 4 nouveaux jalons dans le HUB (paliers 5, 7, 7 et 9).
3. **La chaleur** : overclocke un constructeur à 250 %, attends une minute, puis tape `/pf_chaleur`. Il doit ralentir, puis s'arrêter.
4. **Le refroidissement** : pose un radiateur à côté, puis relance `/pf_chaleur`.
5. **Le module de foreuse** : pose-le près d'une foreuse Mk3 sur du fer, et vérifie qu'il sort du laitier.
6. **Les Power Shards renforcés** : achète « Thermodynamique avancée », chaque emplacement doit afficher « x/2 » ; avec 6 shards l'overclock monte jusqu'à 400 %.
7. **Le gaz du marais** (2026-12-11) : sans masque à gaz, le joueur perd 2 PV toutes les 2 s dans le marais (pas en véhicule). Avec le masque : rien, mais son filtre s'use (4 min). Réglage : `PFBalance::SwampGasDamage` (0 = désactivé). Log : « [Marais] gaz du marais actif ».
8. **Nucléaire** : log « Barre d'uranium : 600000 MJ (x 0.80) » ; une barre dure 4 min au lieu de 5.
9. **Codex** (2026-12-11) : à l'achat de chaque jalon du mod, un message d'ADA (texte seul, sans voix) explique le système, puis il doit rester dans le codex du jeu. Log : « Codex : 13 entrée(s) du mod » puis « Codex : 13 message(s) du mod ajouté(s) à la partie » (7 jalons + 6 « premier bâtiment » : radiateur, réservoir de froid, collecteur, chambre d'irradiation, centrale à fusion, accumulateur ; un Blueprint manquant = « Codex : Blueprint Build_X introuvable »). Les jalons déjà achetés avant cette version ne rejouent pas leur message.
10. **M.A.M.** (2026-12-11) : après « Projet Fusion I : Thermodynamique », un arbre « Projet Fusion : thermique » apparaît dans le M.A.M. (Dissipation I à IV, Seuil thermique I à IV). Log : « [M.A.M.] arbre « thermique » : 8 nœud(s), 8 rempli(s) » et « [M.A.M.] chaleur -x %, seuil de charge +y % ». Les nœuds ne sont pas reliés par des traits (pas de « routes »).
    - **Câbles de machine à machine** (2026-12-23) : la recherche « Upgraded Power Connectors » du jeu (arbre du caterium) marche aussi sur les machines du mod. Avant : 1 câble électrique par machine ; après : 2, donc on les relie l'une à l'autre sans poteau. Rien à refaire sur les machines déjà posées. Test : `/pf_jalon mam caterium`, puis `/pf_verifier Radiateur` (« câbles électriques : 1 sur 2 »).
11. **Somersloop** : une machine amplifiée chauffe 1,5 fois plus (`/pf_chaleur`).
12. **Effet des câbles** : avec `M_PFEffetCable`, un câble qui transporte du froid brille en bleu. Log : « [Câble] effet visuel : matériau trouvé ».
13. **Alerte de surchauffe** (2026-12-11) : laisse une machine monter à 150 °C. Un message orange « Surchauffe : … en arrêt d'urgence (X … m, Y … m, Z … m) » arrive dans le chat, au plus un toutes les 30 s (les suivants sont regroupés).
14. **Réservoir de froid** : relie-le avec un radiateur et une seule machine peu chargée. `/pf_chaleur` à côté : « se charge de … °C ». Pousse la machine (overclock) : « rend … °C » et le remplissage baisse.
15. **Premier bâtiment** : en construisant ton premier radiateur (ou réservoir, collecteur, chambre, centrale), ADA joue un message qui reste dans le codex. Seulement pour une construction faite après cette version.
16. **Hydrogène et ammoniac** : « Électrolyse de l'eau » dans l'électrolyseur (jalon Gaz), « Synthèse de l'ammoniac » et l'acide nitrique Ostwald dans le mélangeur (jalon Nucléaire avancé). Les pièces de l'ascenseur : moteur modulaire + 10 tiges de cuivre, générateur de champ magnétique avec 4 aimants au lieu des 2 barres de contrôle, pâte nucléaire + 10 m³ d'azote liquide (log « Recette du jeu Recipe_SpaceElevatorPart_… »).
17. **Hautes énergies** (2026-12-11 soir ; alternatives éclat de puissance à la matière exotique et cristal de temps au plasma) : jalon « Projet Fusion IV : Hautes énergies » au palier 9, après « Fusion ». Le jalon 9-5 du jeu (« Efficacité maximale ») est verrouillé tant qu'il n'est pas acheté. Log : « Recette du jeu Recipe_FicsoniumFuelRod » (charges de neutrons au lieu des barres de contrôle). Chaîne : plasma (convertisseur : lingot de SAM + hydrogène) → charges de neutrons (accumulateur) ; matière exotique (accélérateur) → trou noir (accumulateur) → trou noir encapsulé (assembleuse) ; émetteur laser et batterie photonique (encodeur quantique) ; refroidisseur à la matière photonique (250 °C).
    - **Équipements sur batterie** (2026-12-24) : `Outils/pf_equipements.py` puis `Outils/pf_sons.py` dans l'éditeur, puis Alpakit. Test rapide : `/pf_donner HoverMk2`, `/pf_donner Bouclier`, `/pf_donner PistoletLaser`, `/pf_donner Battery 50`, `/pf_donner BatteriePhotonique 20`. Emplacement BATTERIE en bas à droite de la page d'équipement (inventaire). Hover du jeu : 100 MW hors réseau ; hover Mk2 : 200 MW, 59 / 112 km/h ; bouclier : 200 points, 100 MJ par point, recharge après 5 s sans coup ; pistolet : 50 dégâts/s à 150 m, 500 MJ/s. Réglages dans `PFBalance.h`. Recettes à l'atelier d'équipement, débloquées par l'arbre M.A.M. « Projet Fusion : hautes énergies » (après le jalon IV). Drones : batterie photonique acceptée (10 000 de vitesse de croisière, batterie du jeu 7 500).
    - **Wagon Mk2, nobélisques, double raccord thermique, marais, phase 6** (2026-12-24) : `Outils/pf_trains.py` (Blueprint `BP_WagonMk2`), `Outils/pf_equipements.py` (nobélisques, fuite de gaz, port double) et `Outils/pf_sons.py`, puis Alpakit. Test rapide : `/pf_donner NobeliskTrouNoir 10`, `/pf_donner NobeliskNeutrons 5` avec le détonateur du jeu ; recherche « Double raccord thermique » dans l'arbre thermique du M.A.M. ; `/pf_phases` pour les numéros des phases.
18. **Trou noir nu** : à moins de 5 m d'une machine ou d'un conteneur qui en contient un, ou en en portant un, le joueur est téléporté au hasard sur la carte, ou, une fois sur 7 environ (15 %), **hors de la carte** (chute sans fin : mort et inventaire perdu). Message violet dans le chat, puis 10 s de répit. S'il le portait, le trou noir disparaît. Log : « [Trou noir] ».
19. **Prototype « L'Arche » dans l'ascenseur spatial** (2026-12-11, sur une **sauvegarde de test** : ça peut abîmer la progression). Au démarrage, le log doit montrer « [Arche] … phase « L'Arche » insérée » puis la liste des phases (l'Arche juste avant la victoire, palier max 11). En jeu :
   - `/pf_phases` : liste des phases (numéro, nom, palier max, ACTUELLE / CIBLE) ;
   - `/pf_phases <numéro>` : passe à cette phase. Mets-toi sur la phase 5 (celle juste avant l'Arche), puis livre-la à l'ascenseur (`/pf_donner` pour les objets) ;
   - à vérifier : après la phase 5, le jeu doit passer à « Phase 6 : L'Arche » **sans** lancer la fin ; l'écran de l'ascenseur doit montrer les 4 pièces (`/pf_donner ArcheCoque 400`, `ArchePropulseur 100`, `ArcheMoteur 50`, `ArcheCoeur 50`) ; le visuel de l'ascenseur ne doit pas changer ; le HUB doit montrer le jalon « Test : palier 10 » ;
   - après la livraison de l'Arche : la fin normale du jeu.
   Envoie le log quoi qu'il arrive (lignes « [Arche] »).

## 7. Où se trouve quoi (24/12)

### Code (`Source/ProjetFusion`, mêmes dossiers dans `Public` et `Private`)

| Dossier | Contenu |
|---|---|
| `Core` | réglages (`PFBalance.h`), options de partie, textes anglais, démarrage du mod |
| `Content` | objets, recettes, jalons, alternatives, recherches, codex. `PFContent.cpp` appelle dans l'ordre `PFContentData` (liste des objets), `Recipes`, `Buildings`, `Milestones`, `Looks` (maillages et icônes) |
| `Machines` | bâtiments du mod, centrale à fusion, modules de foreuse, remplacement sur place |
| `MachineEffects` | pièces animées, voyants, sons des machines ; `PFAnimBudget` règle leur cadence selon la distance |
| `Thermal` | chaleur des machines, réseau thermique, câbles, ports, Power Shards |
| `Trains` | locomotive, wagon, gare et quais Mk2 |
| `Space` | piège, convoyeur magnétique, catapulte, antimatière, l'Arche |
| `World` | gisements, zones de gaz, fuites, trous noirs |
| `Equipment` | batterie du joueur, hover, bouclier, pistolet laser, nobélisques |
| `UI` | fenêtres et panneaux |
| `Commands` | commandes du chat |

### Scripts de l'éditeur (`Outils`)

**`pf_tout.py` fait tout** : il importe objets, gisements, machines, icônes, équipements, trains et sons, puis optimise. Rapport : `Saved/ProjetFusion_tout.txt`.
Les autres se lancent encore seuls. Après un import fait seul, relancer `pf_optimise.py`. Réglages communs : `pf_reglages.py`.
Objets en damier gris dans le jeu : `pf_materiau_objets.py` refait leur matériau commun en quelques secondes, puis Alpakit.

### Modèles (`Modeles3D/commun`)

Après un changement de modèle : `allege_fbx.py` (moins de triangles), `soude_normales.py` (moins de sommets), `collision_simple.py` (collision légère des 9 machines).

## Textes en anglais (24/12)

Le code est écrit en français. `Outils/textes_anglais.txt` contient la version anglaise de chaque phrase, et `python3 Outils/pf_textes.py`
écrit `Source/ProjetFusion/Private/Core/PFEnglish.inl`. Le jeu affiche l'anglais dans toutes les langues sauf le français. Les réponses des
commandes `/pf_…` restent en français. À relancer après chaque changement de texte.
