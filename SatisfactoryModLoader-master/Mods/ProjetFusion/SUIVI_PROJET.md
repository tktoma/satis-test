# Projet Fusion — Suivi du projet

> Journal de bord tenu par Claude pour garder le contexte d'une session à l'autre.
> À mettre à jour à chaque étape : ce qui est fait, ce qui marche, ce qui ne marche pas, ce qui reste.
> Dernière mise à jour : 2026-12-04 (après-midi).

## Contexte

- Mod Satisfactory 1.x, SML 3.12.1, UE 5.6.1-CSS, Alpakit.
- Dépôt : `tktoma/satis-test`, branche `projet-fusion`, mod dans `SatisfactoryModLoader-master/Mods/ProjetFusion`.
- Répartition : **Claude** écrit tout le C++ et pousse sur GitHub ; **tktoma** fait les Blueprints (bâtiments, widgets, assets) dans l'éditeur et teste en jeu.
- Guide de l'utilisateur : `README_PROJET_FUSION.md` (bâtiments à créer, icônes, commandes, tests).
- Doc de référence du jeu + SML écrite par tktoma (2026-12-07) : `Documentation/Satisfactory_Jeu_et_Moteur.md` (+ `index.html`) à la racine du dépôt. Utile : §D (tick, tapis, fluides, électricité), §G (hooks SML), §Q (buildables légères). Sa section H (le mod) contient quelques approximations (voir message du 2026-12-07).
- Installation en jeu : **uniquement** `Mods/ProjetFusion` via Alpakit Dev (le dossier `ProjetFusion-Windows` casse le chargement du contenu).

### Recompiler après un `git pull`
- **Cas 1** (C++ interne seulement) : Alpakit Dev suffit.
- **Cas 2** (nouvelle fonction/classe utilisée dans un Blueprint) : fermer l'éditeur, VS « Development Editor / Win64 » > Build FactoryGame, rouvrir, puis Alpakit Dev.

---

## État par système

Légende : ✅ testé en jeu et OK · 🟡 codé, pas encore testé (ou partiellement) · 🔴 bug connu · ⬜ pas commencé

### Base du mod
| Élément | État | Notes |
|---|---|---|
| Chargement du mod, module monde, sous-systèmes | ✅ | Log « Projet Fusion : données appliquées » |
| Items, recettes, jalons en C++ (4 jalons) | ✅ | Visibles dans le HUB |
| Plantage interface HUB (objets libérés par le GC) | ✅ corrigé | `PFKeepAlive` (AddToRoot) |
| Commandes `/pf_position` `/pf_ajouter` `/pf_difficulte` `/pf_chaleur` | ✅ | `/pf_chaleur` affiche aussi les tailles d'emplacements de shards |
| Icônes `T_<Nom>` / `T_Schematic_*` | ⬜ | Optionnel, absent pour l'instant (avertissements normaux dans le log) |

### Chaleur et overclock
| Élément | État | Notes |
|---|---|---|
| Machines qui chauffent selon la charge | ✅ | Testé : constructeur 250 % → ~112 °C avec 1 radiateur |
| Ralentissement au-dessus de 100 °C | ✅ | Testé (vitesse 59 % à 141 °C) |
| Arrêt de sécurité (150 °C) puis redémarrage (110 °C) | 🟡 | Le blocage permanent est corrigé (la chaleur suit la vitesse réelle). L'arrêt n'est presque plus atteignable : voir « Décisions en attente » |
| Arrêt de sécurité = machine vraiment arrêtée (animation, conso) | 🟡 | Hook CanProduce (fabricants, extracteurs, fracturation), pas encore vu en jeu |
| Radiateur (`Build_Radiateur`) | ✅ | Refroidit uniquement par câble thermique (validé 2026-12-04) |
| Interface du radiateur (touche E) | ✅ | Affiche refroidissement / machines refroidies / par machine |
| Amélioration « Thermodynamique avancée » : 6 shards = 400 % | ✅ | 3 cases × 2 shards : `/pf_chaleur` affiche `2, 2, 2, 1 — max 400 %` et la vitesse monte à 400 %. Limite : les cases du jeu affichent toujours « 1/1 » et ne montrent pas le 2ᵉ shard d'une case (on ne peut pas le retirer à la main) → remplacées par une zone shards du mod |
| Panneau d'overclock 400 % (remplace la barre du jeu) | ✅ | S'affiche, réglage jusqu'à 400 %, clics vers les shards réparés. Textes un peu décentrés : à reprendre à la fin |
| Zone shards du mod (6 icônes, boutons + / −) | ✅ | Fonctionne. Double-clic depuis l'inventaire (transfert rapide du jeu) remplit une case entière → ajoute 2 par 2 : bizarre mais pas bloquant. Glisser-déposer : ajouté via `NativeOnDrop` (commit suivant), **à tester** |

### Réseau thermique (remplace le rayon de 8 m)
| Élément | État | Notes |
|---|---|---|
| Rayon de refroidissement de 8 / 12 m | ⛔ supprimé | Décision tktoma : le refroidissement passe uniquement par câble |
| Ports thermiques automatiques (machines qui chauffent, radiateurs, refroidisseurs) | ✅ | Créés au-dessus de la machine, non répliqués, adressables par nom ; rebranchement après chargement via `LinkedActor0/1` |
| Câbles Mk1 / Mk2 / Mk3 (100 / 250 / 600 °C) | ✅ Mk1 testé, Mk2-3 créés | Sous-classes de `AFGBuildablePipeBase` (comme les hypertubes) ; surcharge à 100 % de charge → coupé jusqu'à 50 % |
| Calcul du réseau | ✅ (cas simple testé) | Composantes connexes, partage proportionnel, débit des câbles par arbre de parcours (une boucle ne double pas la capacité) |
| Inertie machines + câbles | 🟡 C++ | Tau = base / (1 + écart / échelle) : machines 8 s / 25 °C, câbles 3 s / 0,5 ; mise à jour toutes les 0,5 s |
| Ports après rechargement de la partie | ✅ | Bug 2026-12-04 14:09 : après rechargement, les câbles déjà posés marchent, mais un câble **neuf** vers la machine part d'un endroit inconnu (OK si on reconstruit la machine). Hypothèse : la sauvegarde recrée le port sans l'accrocher ni l'enregistrer, et `EnsureThermalPorts` le croyait bon. Corrigé (d5f3ff7d, 55cb2f12) : chaque port est réaccroché/replacé une fois après chargement ; log « port thermique de … remis en état après chargement (accroché=…, enregistré=…, position=…) ». À tester |
| Supports sol et mur | ✅ | Validés le 2026-12-04. Support plafond : pas d'équivalent dans le jeu, mis de côté |
| Jonction thermique (`Build_FusionneurThermique`) | ✅ | Testé 2026-12-04 13:31 : 1 machine + 2 radiateurs via la jonction → 2 refroidisseurs, 60 °C dispo et évacués. **Répartiteur supprimé** (décision tktoma) : la chaleur n'a pas de sens, fusionneur et répartiteur faisaient la même chose. Classe C++ gardée sous le nom « Fusionneur » pour ne pas casser le Blueprint, nom affiché « Jonction thermique ». Supprimer `Build_RepartiteurThermique` dans l'éditeur |
| `/pf_chaleur` | ✅ | Affiche aussi le bilan du réseau thermique |
| Blueprints : 3 câbles, 2 supports, 1 jonction | ✅ | Support plafond mis de côté |

✅ **Validé en jeu (2026-12-03 16:32)** : câble Mk1 posé avec l'hologramme de tuyau du jeu, branché sur les ports automatiques. `/pf_chaleur` : 1 machine, 1 refroidisseur, 1 câble ; chaleur 118 °C, évacué 30 °C ; constructeur 250 % → 112 °C, 88 %. Supports = ceux du jeu en attendant les nôtres.

✅ Affichage par spline meshes validé (2026-12-03 17:59) : le câble suit la courbe. Reste cosmétique : la surbrillance de démontage montre encore les anciens tronçons droits ; le mesh a un « pincement » aux bouts.

Port automatique déplacé **sur le côté droit (+Y), horizontal, à 1,5 m du sol** (avant : au sommet, sortie vers le haut → câble parti dans le mauvais sens, « Pipe is too long »).

Supports : copie de Build_PipelineSupport OK, mais impossible d'accrocher un câble à un support déjà posé → `APFThermalSupport` (point d'accroche = port thermique) + `UPFThermalConnection` n'accepte que des ports thermiques libres. ✅ Accroche aux supports OK (2026-12-03 19:10). Corrigé ensuite : plusieurs câbles sur un même support (faux répartiteur) → 2 bouts max par support ; bouts de câble au même endroit reliés dans le calcul ; repère visuel (cylindre) sur les ports automatiques. Branchement sur les machines encore difficile → à retester avec le repère.

2026-12-03 19:30 : le support avait **deux** points d'accroche (l'ancien générique, que le Blueprint copié référence encore, + le nôtre posé au sol) → corrigé au BeginPlay (commit 784efec4). Machines : « Pipe is too long » en venant d'un support ; le port (+Y) était peut-être bouché par le radiateur collé à la machine. ✅ Machines OK sur une machine posée après le changement (2026-12-03 19:35).

2026-12-03 20:00 : le support acceptait encore 3 câbles et plus (le jeu ne consulte pas `CanSnapTo` pour les supports) → contrôle dans l'hologramme du câble (hook après `AFGPipelineHologram::CheckValidPlacement`, disqualifiant « trop de connexions », commit eb0db35c), à retester. Support mural : SnapOnly0 du Blueprint remplacé par un PFThermalConnection (Snap Only, Location 200/0/0, Rotation 0/0/90) → ✅ fonctionne (2026-12-03 20:22). Un 2ᵉ câble ne peut pas repartir vers le mur : normal. Cosmétique : le refus affiche le texte du jeu « No empty Power Line connections! » (disqualifiant des câbles électriques), à remplacer par un message à nous plus tard.

### Bâtiments (Blueprints à créer par tktoma)
| Bâtiment | Classe parente | État |
|---|---|---|
| Radiateur | PFRadiator | ✅ |
| Refroidisseur | PFFluidCooler | ✅ Testé 2026-12-04 15:02 : recette eau, 40 °C, relié à une pompe à eau par 2 câbles + support ; eau chaude vers réservoir tampon. Catégories de recettes OK (f991fd3c) |
| TourRefroidissement | **PFCoolingTower** (nouvelle classe, ne chauffe pas) | ✅ Recette 10 eau chaude → 10 eau, sans perte (décision 2026-12-04 15:59)... Blueprint fait, branché et fonctionne (2026-12-04 15:41). Leçon : ports à mettre sous Root Component, pas sous le mesh mis à l'échelle ; Is Useable + Interact Widget Class indispensables |
| TurbineVapeur | PFSteamTurbine | ✅ fonctionne (2026-12-04 16:17). Équilibrage 2026-12-04 : 10 eau chaude → **5** eau (au lieu de 9), débloquée au jalon **Gaz** (au lieu de Thermodynamique) pour que la tour reste la solution de recyclage du début |
| ~~Congelateur~~ | — | ⛔ supprimé (2026-12-04 16:25) : glace et glace carbonique fabriquées dans la **raffinerie du jeu** (débloquée avant Thermodynamique, qui coûte plastique + caoutchouc) |
| CollecteurGaz | PFGasCollector | 🔴 Blueprint fait (2026-12-04 17:09), recettes visibles mais « Air ambiant » ne se fixe pas (No Recipe Selected). Hypothèse : recette sans ingrédient refusée par AssignInputAccessIndices → surcharge + traces (6837b8d7), à tester |
| Cheminee | PFGasVent | ⬜ |
| ~~ReservoirPetit / ReservoirGros~~ | — | ⛔ supprimés (2026-12-04 16:46) : doublons des réservoirs tampons du jeu (400 / 2 400 m³) |
| MachineTri | FGBuildableManufacturer | ⬜ |
| ~~Convertisseur~~ | — | ⛔ supprimé : liquéfaction/vaporisation azote et UF6 dans la **raffinerie** |
| ~~Laveur~~ | — | ⛔ supprimé : lavage du gaz toxique dans le **mélangeur** |
| Electrolyseur | FGBuildableManufacturer | ⬜ |
| ModuleForeuse | PFDrillModule | ⬜ |
| ChambreIrradiation | PFIrradiationChamber | ⬜ |
| CentraleFusion | PFFusionReactor | ⬜ |

### Autres systèmes (codés, non testés faute de bâtiments)
| Élément | État |
|---|---|
| Gaz, collecteur de gaz, sites (toxique, hélium) | 🟡 |
| Module de foreuse Mk3 (sous-produits, gaz, surplus de minerai) | 🟡 |
| Turbine à vapeur (30 MW) | 🟡 |
| Chambre d'irradiation (près d'un réacteur) | 🟡 |
| Centrale à fusion (allumage 60 s à 1 500 MW, 2 500 MW) | 🟡 |
| Sites sur la carte (lithium, gaz, hélium) | 🟡 — liste vide, en attente de coordonnées via `/pf_position` |

---

## En cours

- Réseau thermique fonctionnel de bout en bout (2026-12-04). Interface radiateur validée avec la jonction : 30 °C / 1 machine / 60 °C par machine. Refroidisseur ✅. En cours : `Build_TourRefroidissement` (parent PFCoolingTower : machine à recettes exclue de la chaleur), 1 tuyau entrée, 1 tuyau sortie, électricité. Test : boucle eau → refroidisseur → tour → refroidisseur. Note : les extracteurs (pompe à eau) chauffent aussi.

- ⚪ Non reproduit : après rechargement, E sur un ancien refroidisseur ouvrait « Select Recipe » alors qu'une recette tournait. Avec un refroidisseur reposé puis rechargé, pas de souci (2026-12-04 15:44) → probablement lié à l'ancienne sauvegarde (avant les catégories). À surveiller.

## Équilibrage décidé

- 2026-12-04 16:05 : radiateur **15 MW** (au lieu de 4) pour 30 °C ; refroidisseur à fluide **10 MW** (au lieu de 20). Imposés dans `BeginPlay` (valeur du Blueprint ignorée), réglages dans `PFBalance`. ✅ Vérifié en jeu 16:16. Progression : radiateur (pratique, gourmand) → boucle eau refroidisseur + tour 10→10 (20 MW / 40 °C) → turbine (jalon Gaz, 10 eau chaude → 5 eau, 30 MW) → glace / azote.

- 2026-12-04 16:46 : consommation électrique de **tous** les bâtiments du mod imposée par le code (`PFBalance::GetBuildingPowerMW`, appliquée au CDO du Blueprint au chargement) : radiateur 15, refroidisseur 10, tour 10, turbine 0, collecteur 15, tri 30, électrolyseur 40, module 10, chambre 50 MW.

- 🔴→🟡 2026-12-04 17:13 : la raffinerie (recette Glace) restait bloquée en fin de cycle, aucune glace produite. Cause confirmée par le log (« AddToIndex failed … not enough space at EMPTY index 0 ») : `mCachedStackSize` = 0. 1re correction dans le constructeur (a46b174f) insuffisante ou pas recompilée → remise à -1 + recalcul au démarrage de la partie dans `FPFContent::Apply`, trace « Taille de pile … » (f3b86a81). Log 17:29 : le recalcul du jeu renvoie **-1** pour tous nos objets → valeurs standard fixées directement (1/50/100/200/500/50 000) via `PFStackSizeValue` (f3b0d941). ✅ 17:41 : la raffinerie produit la glace. Mais **plantage** dès que la glace sort sur un tapis (`AFGConveyorItemSubsystem::Update`, index -1) → objets solides du mod empruntent le numéro d'affichage d'un objet du jeu (0236d3a3) ✅ plus de plantage (17:55). Mais la glace n'entrait pas dans le refroidisseur : log « Can't find a slot size! … InputInventory » → taille des cases d'entrée fixée toutes les 0,5 s pour les ingrédients solides du mod (`UpdateModInputSlots`, d2f8ed13). Log 18:31 : aucune case n'a eu besoin d'être fixée → pas la cause. Tests : un conteneur reçoit la glace par tapis, le refroidisseur non, glace à la main OK, Blueprint du port correct → c'est le **ramassage sur tapis des machines** qui ignore nos objets C++. Hook après `Factory_CollectInput` qui prend nous-mêmes les ingrédients solides du mod (65d18f75), à retester. Touche tous les objets **solides** du mod (minerais, glace, aimants, pastilles…).

## Revue de code du 2026-12-07 (avec la doc du jeu)

- Corrigé : `UpdateModInputSlots` retiré ; `CheckedPorts` élagué (fuite lente).
- Fait ensuite (commit suivant, à tester) :
  - **Multijoueur** : le serveur envoie l'état thermique (`ReplicatedHeat`, `ReplicatedCoolers`, `ReplicatedNetworks` sur `APFHeatSubsystem`) ; les clients ne simulent plus, ils reconstruisent l'affichage (`ApplyReplicatedHeat`) et orientent seulement les supports. `UPFHeatLibrary::GetCoolingCapacity` lit la valeur du serveur sur un client. À tester à deux joueurs.
  - **Puits AWESOME** : table de points en C++ (`FPFContent::GetSinkPointsTable`, ligne `FResourceSinkPointsData` trouvée par nom), donnée à SML via `mResourceSinkItemPointsTable` du module monde. Log attendu : « Puits AWESOME : 12 objet(s) du mod avec des points ».
  - **Performance** : supports et bouts libres cherchés par grille spatiale.
- Reste à surveiller : `CollectModSolids` (threads de production, `AddStackToIndex`) si plantage avec l'écran d'une machine ouvert.

## Décisions en attente (côté tktoma)

- Overclock 400 % réservé aux machines qui chauffent (refroidisseur, tour, turbine, radiateur restent à 250 % du jeu). Voulu ; tktoma verra en test s'il faut l'étendre (attention : refroidisseur à 400 % = 4× le refroidissement sans contrepartie).

- **Arrêt de sécurité presque inatteignable** : comme une machine ralentie chauffe moins, même 400 % sans radiateur se stabilise juste sous 150 °C. Garder (tolérant) ou faire chauffer plus en mode Réaliste ?
- Graduations du panneau overclock : textes répartis à parts égales, pas exactement sous 100/200/300 % → à placer précisément plus tard.

## Idées proposées, non demandées

- Curseur de puissance dans l'interface du radiateur (C++ multijoueur).
- Liste des machines refroidies dans l'interface du radiateur.
- Pull request `projet-fusion` → `master`.

---

## Historique (commits importants)

| Commit | Contenu |
|---|---|
| 77b63bd5 | Code C++ complet initial |
| fb4b6466 | Robustesse, threads (Factory_Tick en parallèle) |
| 4b3767b7 | Plantage interface HUB (GC) |
| 374ffba1 | `/pf_chaleur` amélioré |
| 51982962 | Fonctions Blueprint pour l'interface du radiateur |
| a60579fc | La chaleur suit la vitesse réelle (fin du blocage en arrêt de sécurité) |
| a2fca165 | Arrêt réel des machines en arrêt de sécurité (CanProduce) |
| ade8b685 | 2 shards par emplacement (remplace les shards doublés) |
| dc7a5a64 | Panneau d'overclock 400 % (widget C++, RCO, module d'instance) |
| 703b2b7f | Le panneau laisse passer les clics vers les cases de shards |
| 2bc39f1c | Chargement direct de WBH_Overclock, taille d'emplacement pour le shard, diagnostic |
| 0f0f936d | Le panneau ne bloque plus les clics sur les shards |
| 3ba168df | Supports : plus de branchement sur les points Snap Only (2 bouts max) |
| 64003af7 | Une seule « Jonction thermique », répartiteur supprimé |
| d5f3ff7d, 55cb2f12 | Port thermique remis en état après chargement de la partie |
| a1c044a4 | `/pf_chaleur` utilise `IsHeatedMachine`/`IsCoolerDevice` du sous-système (la tour n'y apparaissait plus comme machine qui chauffe) |
| f991fd3c | Catégories « Projet Fusion » (objets) et « Refroidissement » (recettes du refroidisseur) |

## Leçons techniques (à ne pas refaire)

- Les objets créés à l'exécution et rangés dans des CDO natifs doivent être `AddToRoot` (sinon plantage).
- `Factory_Tick` tourne sur plusieurs threads : pas de recherche dans le monde ni d'inventaire croisé dedans.
- L'interface d'overclock du jeu est figée à 3 cases et 250 % : on ne change pas le nombre de cases, on agrandit leur taille et on superpose notre propre panneau (hook de widget SML).
- Un hook sur `GetCurrentMaxPotential` ne suffit pas : le jeu ne passe pas par cette fonction partout.
- `GetSlotSize(index)` sans classe d'objet renvoie une taille par défaut : toujours passer la classe du shard.
- `AFGBuildablePipeBase` laisse `mConnection0/1` vides : chaque type de tuyau les crée dans son constructeur (voir `Source/FactoryGame/Private/Buildables/*.cpp`, les « stubs » du jeu sont une mine d'infos). Corrigé pour le câble (commit 6fd0fbe1).
- `AFGPipelineHologram` crée toujours un hologramme de support à chaque bout : ses recettes de support par défaut ne doivent **jamais** être vides (sinon plantage `AFGHologram::SetDisabled` dès qu'on sort le câble). Test du 2026-12-03 16:19.
- Les meshes et matériaux du jeu dans le projet de mod sont des **copies vides** (ex. `SM_Pipe` = cube de 12 triangles). Les tuyaux du jeu se courbent grâce à un matériau spécial : on ne peut pas le reproduire. Le câble se dessine donc lui-même avec des `USplineMeshComponent` (commit fa1d140c) ; mesh perso `SM_CableThermique` (cylindre r=15, 200 cm, axe X, pivot à un bout).
- Ne jamais renvoyer/créer un `TArray<FInstanceData>` dans le mod : le destructeur de `FInstanceData` n'est pas exporté par le jeu (erreur LNK2019). Corrigé au commit 49ab60c6.
- Pour s'accrocher à un support, l'hologramme de tuyau ne consulte pas `CanSnapTo` de nos ports : toute règle de placement doit être vérifiée dans l'hologramme (hook sur `CheckValidPlacement`).
- Le jeu ne retourne le point d'accroche d'un support que pour ses propres tuyaux : le sous-système oriente nos points « Snap Only » (registre dans `UPFThermalConnection`) à l'opposé du seul bout de câble posé (commits a6c8d03d, b7ec8c10).
- Hypothèse forte (2026-12-03 20:37) : `AFGBuildablePipeBase` ne place pas les connexions aux bouts du tracé (c'est fait par les sous-classes du jeu) → les deux connexions du câble restaient au départ : support compté plein avec 1 câble, suite de câble à l'envers. Corrigé par `PlaceConnectionsAtEnds()` (commit 6afbca5e), à confirmer en jeu.
- Le diagnostic `[Accroche]` (log du 2026-12-04 11:55) a montré que le jeu **branche** le 1ᵉʳ câble au point d'accroche du support (`CanConnectTo` = oui) ; le support, « déjà connecté », refusait ensuite le 2ᵉ câble. Correction : `CanConnectTo` refuse les points Snap Only, `CanSnapTo` ne compte que les bouts, anciens branchements libérés (commit suivant 668f853a). ✅ Validé en jeu (2026-12-04 13:04) : supports seuls, 2 bouts max, sol et mur. Traces `[Accroche]` retirées. Réseau à travers les supports ✅ (2026-12-04 13:08 : 1 machine, 1 refroidisseur, 6 câbles, évacué 30 °C). Interface du radiateur affichait « Refroidissement 0 / Par machine 0 » avec 1 machine refroidie → résolu : avec la jonction (13:31) l'interface affiche bien 30 °C / 1 / 60 °C.
- Le menu de recettes des machines range chaque recette dans la catégorie (`mCategory`) de son **produit** ; si le produit n'a pas de catégorie, la recette **n'apparaît pas**. Tous les objets du mod ont donc la catégorie `UPFItemCategory_ProjetFusion`, et les recettes peuvent la forcer via `mOverriddenCategory` (commit f991fd3c).
- Objets créés en C++ : fixer `mCachedStackSize` à la valeur standard (`PFStackSizeValue`), sinon elle reste à 0 et aucune case d'inventaire n'accepte l'objet. Ne pas compter sur le recalcul du jeu (`INDEX_NONE` → -1). Le .cpp « stub » du jeu n'est qu'une reconstruction : ne pas se fier à ses corps de fonctions (commit f3b0d941).
- Rendu des tapis : `AFGConveyorItemSubsystem` numérote seulement les objets du jeu (`mItemIndex`). Un objet C++ du mod reste à -1 → plantage dès qu'il passe sur un tapis. Solution : copier le `mItemIndex` d'un objet du jeu (`FPFContent::EnsureConveyorItemIndices`, appelé toutes les 0,5 s). Apparence empruntée en attendant de vrais meshes (commit 0236d3a3).
- Entrées des machines : le ramassage sur tapis des machines (`Factory_CollectInput`) ignore les objets C++ du mod, alors qu'un conteneur les prend. Solution : hook après `Factory_CollectInput` (`FPFManufacturerHook::CollectModSolids`) qui fait `Factory_GrabOutput` avec le type d'ingrédient et range l'objet dans la case de l'ingrédient (65d18f75). `UpdateModInputSlots` **retiré** le 2026-12-07 (inutile, et risquait de brider une case qui devient fluide après changement de recette).
