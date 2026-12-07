# Satisfactory — Fonctionnement complet du jeu et du moteur (document de référence pour IA)

> **Objectif** : document unique décrivant, depuis le code source, comment fonctionne le jeu *Satisfactory*
> (module `FactoryGame`, Unreal Engine 5.6 (CSS)), son moteur de mods **SML** (*Satisfactory Mod Loader*), et comment
> le mod **ProjetFusion** s'appuie sur ces deux couches. Toutes les classes citées existent dans ce dépôt :
> `Source/FactoryGame/Public` (~1037 en-têtes C++) pour le jeu, `Mods/SML/Source/SML/Public` pour le moteur de mods,
> `Mods/ProjetFusion` pour le mod utilisateur.

---

## Table des matières

- [A. Vue d'architecture générale](#a-vue-darchitecture-générale)
- [B. Cycle de vie d'une session et sauvegardes](#b-cycle-de-vie-dune-session-et-sauvegardes)
- [C. Joueur : personnage, inventaire, équipement](#c-joueur--personnage-inventaire-équipement)
- [D. Usine : construction, tick de production, convoyeurs, fluides, électricité](#d-usine--construction-tick-de-production-convoyeurs-fluides-électricité)
- [E. Monde et progression : ressources, créatures, drones, recherche](#e-monde-et-progression--ressources-créatures-drones-recherche)
- [F. Interface utilisateur, entrées, audio](#f-interface-utilisateur-entrées-audio)
- [G. Moteur de mods SML : chargement, hooks, registres, configuration](#g-moteur-de-mods-sml--chargement-hooks-registres-configuration)
- [H. Le mod ProjetFusion : cas concret d'utilisation du moteur](#h-le-mod-projetfusion--cas-concret-dutilisation-du-moteur)
- [I. Annexe — Tables de référence et guide pour créer un mod](#i-annexe--tables-de-référence-et-guide-pour-créer-un-mod)
- [J. Trains et véhicules à roues (rails, autopilote, wagons)](#j-trains-et-véhicules-à-roues-rails-autopilote-wagons)
- [K. Météo et environnement (biomes, eau, gaz, arbres)](#k-météo-et-environnement-biomes-eau-gaz-arbres)
- [L. Narratif et événements (messages, bark, calendrier, cadeaux)](#l-narratif-et-événements-messages-bark-calendrier-cadeaux)
- [M. Online : sessions, permissions, télémétrie, identité](#m-online--sessions-permissions-télémétrie-identité)
- [N. Réplication : graphe d'acteurs et propriétés conditionnelles](#n-réplication-graphe-dacteurs-et-propriétés-conditionnelles)
- [O. Économie et trading post (resource sink, coupons)](#o-économie-et-trading-post-resource-sink-coupons)
- [P. Monde vivant : temps de jeu, météo dynamique, radiation, scanner](#p-monde-vivant-temps-de-jeu-météo-dynamique-radiation-scanner)
- [Q. Architecture performance (significance, representation, buildables légères)](#q-architecture-performance-significance-representation-buildables-légères)
- [R. Spec format de sauvegarde et plans d'usine (blueprints)](#r-spec-format-de-sauvegarde-et-plans-usine-blueprints)
- [S. Parcours joueur : onboarding, fin de partie, social](#s-parcours-joueur-onboarding-fin-de-partie-social)

---

## A. Vue d'architecture générale

Le projet Unreal (`FactoryGame.uproject`) est composé de plusieurs cibles (`.Target.cs` : `FactoryClient`,
`FactoryServer`, `FactoryEditor`, `FactoryDedicatedClient/Server`). Le code du jeu vit dans le module C++
**`FactoryGame`** ; les mods vivent dans le dossier `Mods/` et sont chargés par le plugin **SML**.

```mermaid
flowchart TB
    subgraph UE["Unreal Engine 5.6 (CSS) (moteur de base)"]
        direction LR
        A1["World / Actors<br/>GameInstance / GameMode / GameState<br/>Subsystems / Components"]
        A2["Réseau : replication,<br/>RPC Server/Client,<br/>RemoteCallObjects"]
        A3["Assets : Blueprints,<br/>Data Assets, Widgets UMG"]
    end

    subgraph FG["Module FactoryGame (le jeu)"]
        direction TB
        B1["AFGGameMode / AFGGameState<br/>AFGGameInstance / AFGPlayerController"]
        B2["Joueur : AFGCharacterPlayer,<br/>UFGInventoryComponent, équipement, santé"]
        B3["Usine : AFGBuildable + 105 classes de bâtiments,<br/>convoyeurs, pipelines, circuits électriques, recettes"]
        B4["Monde : nœuds de ressources, créatures IA,<br/>drones, foliage, météo/atmosphère"]
        B5["Progression : UFGRecipeManager, recherche,<br/>schematics (MAM), unlocks, disponibilité du contenu"]
        B6["Sauvegarde : UFGSaveSystem / FGSaveSession<br/>(TOC + blobs par niveau)"]
        B7["UI/HUD, input, musique, notifications"]
    end

    subgraph SML["Plugin SML (moteur de mods)"]
        direction TB
        C1["UModLoadingLibrary : parse .uplugin → FModInfo,<br/>vérifie dépendances et versions"]
        C2["Modules de lifecycle : UGameInstanceModule,<br/>UWorldModule → Menu / GameWorld"]
        C3["Hooks : NativeHookManager (C++ trampolines),<br/>BlueprintHookManager (graphes K2)"]
        C4["Registres : contenu, tags, maps, RCO, settings"]
        C5["Configuration générée par code (UConfigManager)<br/>+ commandes chat + réseau de mod"]
    end

    subgraph MODS["Mods actifs (dossier Mods/)"]
        D1["ProjetFusion : gaz, chaleur,<br/>réseau thermique, centrale à fusion"]
        D2["Alpakit (build), GameFeatures, AccessTransformers…"]
    end

    UE --> FG
    SML -. "injecte du code dans le jeu" .-> FG
    MODS -- "héritent des bases SML" --> C2
```

### Rôles clés en une ligne chacun

| Classe / fichier | Rôle |
|---|---|
| `FGGameMode.h` → `AFGGameMode` | Orchestre la partie : création de l'état, login des joueurs, spawn, commandes d'admin (`exec`), intégration sauvegarde |
| `FGGameState.h` → `AFGGameState` | Données partagées/replicquées (joueurs, paramètres de session, progression globale) |
| `FGGameInstance.h` → `AFGGameInstance` | Survit aux changements de monde : possède le système de sauvegarde et la musique, queue d'erreurs, machine à états de recherche de session |
| `FGSaveSystem.h` / `FGSaveSession.h` | Lister/valider/sauver/charger les parties (dossiers, sessions, en-têtes `.sav`) |
| `Buildables/FGBuildable.h` → `AFGBuildable` | Classe racine de **tous** les bâtiments placés dans le monde |
| `FGPowerCircuit.h` / `FGCircuit.h` | Réseaux électriques (circuits) et leur simulation |
| `Unlocks/` + `AvailabilityDependencies/` | Déverrouillage du contenu (arborescence MAM + conditions du monde) |
| `Mods/SML/.../ModLoadingLibrary.h` | Cœur du chargement des mods (`FModInfo`) |

---

## B. Cycle de vie d'une session et sauvegardes

### B.1 Séquence de démarrage (menu → partie → joueurs dans le monde)

```mermaid
sequenceDiagram
    participant UI as Menu principal<br/>(monde "main menu")
    participant GI as AFGGameInstance
    participant GS as UFGSaveSystem
    participant GM as AFGGameMode
    participant ST as AFGGameState
    participant PC as AFGPlayerController /<br/>AFGCharacterPlayer

    UI->>GI: Rejoindre/créer session (EJoinSessionState)
    Note over GI,GS: Si chargement : UFGSaveSystem localise le .sav,<br/>lit FSaveHeader (nom de carte, options, mods installés)
    GS-->>UI: Validation OK / erreur mod (CheckModdedSaveCompatibility)
    UI->>GM: Transition vers la carte jouable<br/>(FGameModeLoadData : LoadName si chargement)
    GM->>ST: InitGameState() — crée AFGGameState (+ composants DS le cas échéant)
    Note over GM: InitGame(map, options) — vérifications,<br/>composants dédié serveur (PreLogin/PostLogin…)
    ST-->>GM: Si load : PreLoadGame sur tous les objets sauvegardés<br/>(ordre topologique via GatherDependencies)
    UI->>PC: Login de chaque joueur
    GM->>PC: RestartPlayer → ChoosePlayerStart_Implementation
    Note over PC: Priorité du point d'apparition (EFGSpawnPointPriority)<br/>PIE < Debug < RespawnPoint < TradingPost < StartingPoint < Fallback
    PC->>PC: Spawn AFGCharacterPlayer, hotbar, équipement
    GM-->>UI: Partie jouable ; autosave périodique activé
```

Points d'implementation à connaître :

- `AFGGameMode` implémente **`IFGSaveInterface`** (`Pre/PostSaveGame`, `Pre/PostLoadGame`, `ShouldSave`,
  `GatherDependencies`) — le mode de jeu participe lui-même au processus de sauvegarde.
- Commandes console : `TriggerWorldSave(nom)`, `RebootSession()` (restart du serveur), etc. (`UFUNCTION(exec)`).
- Le **serveur dédié** s'accroche via `UFGDedicatedServerGameModeComponentInterface` : `PreLogin` (validation),
  `PostLogin`, `NotifyPlayerLogout`, `ShouldSkipOnboarding`, `IsPaused`, `AllowCheats`, `OverrideGameSessionClass`.
- Les phases de jeu (intro, onboarding…) sont gérées par `FGGamePhaseManager` / `EFGGamePhase`.

### B.2 Format et flux des sauvegardes

Une partie est un fichier **`.sav`** dans le dossier des sauvegardes (`UFGSaveSystem::GetSaveDirectoryPath()`),
avec un backup `_BACK`. Le fichier commence par un en-tête puis contient, **par niveau streamé**, une table de
contenu (TOC) et les données :

| Champ du `FSaveHeader` | Contenu |
|---|---|
| `SaveVersion`, `BuildVersion` | Version du format + version binaire du jeu qui a écrit le fichier |
| `MapName`, `MapOptions` | Carte jouée et options de session (difficulté, seed…) |
| `SaveName`, `SessionID/SessionName` | Nom affiché et identifiant de **session** (les sauvegardes d'une même partie sont groupées) |
| `PlayDurationSeconds`, `SaveDateTime` | Statistiques du fichier |
| `ModMetadata` | Liste des mods actifs à la sauvegarde → vérification de compatibilité au chargement |

```mermaid
flowchart LR
    subgraph Fichier .sav
        H["FSaveHeader<br/>(versions, carte, session, mods)"]
        L1["Niveau principal :<br/>TOCBlob64 (table des acteurs + en-têtes)<br/>DataBlob64 (données sérialisées)"]
        L2["Niveaux streamés :<br/>même structure par niveau"]
        DA["DestroyedActors<br/>(références aux objets supprimés)"]
    end
    H --> L1 --> L2
    L1 -. "acteurs marqués détruits" .-> DA

    subgraph Chargement
        V["Vérifier BuildVersion + mods (ModMetadata)<br/>→ avertissement si mod manquant/surplus"]
        T["Créer les acteurs depuis le TOC<br/>(ArchiveObjectDataProxy / FGArchives64)"]
        P["PreLoadGame sur chaque IFGSaveInterface<br/>(ordre topologique des dépendances)"]
        D["Remplir les blobs : inventaires, bâtiments,<br/>circuits électriques, nœuds de ressources…"]
        Q["PostLoadGame + migrations si besoin<br/>(FWPSaveDataMigrationContext)"]
    end

    V --> T --> P --> D --> Q
```

- Chaque objet sauvegardable implémente **`IFGSaveInterface`** : `ShouldSave()`, `Pre/PostSaveGame(saveVersion, gameVersion)`,
  `Pre/PostLoadGame(...)`, `Serialize(FArchive&)`. L'ordre d'exécution est déduit de `GatherDependencies()`
  (dépendances topologiques entre objets).
- Les **plans d'usine** du joueur sont sauvegardés à part en fichiers `.sbp` / `.sbpcfg`
  (`BlueprintArchiveObjectDataProxy/TOCProxy`, dossier `blueprints/` de la session).
- L'autosave est cadencé par un intervalle (cvar) — `FGSaveSession::OnAutosaveIntervalUpdated`.

---

## C. Joueur : personnage, inventaire, équipement

### C.1 Structure du joueur

```mermaid
classDiagram
    class AFGCharacterBase {
        +UFGHealthComponent* Santé / dégâts (DamageTypes)
    }
    class AFGCharacterPlayer {
        +UFGInventoryComponent mMainInventory
        +Composant de déplacement FGCharacterMovementComponent
        +Équipement actif : FGEquipmentChild (acteurs enfants)
        +Raccourcis hotbar : FGHotbarShortcut
        +Interaction : UseState (regard → OnUse_Implementation)
    }
    class AFGPlayerController {
        +HUD, input mapping, console/cheats
        +RPC vers le personnage et les objets du monde
    }
    AFGPlayerController --> AFGCharacterPlayer : possède
    AFGCharacterBase <|-- AFGCharacterPlayer

    class FInventoryItem {
        +TSubclassOf~UFGItemDescriptor~ ItemClass
        +FFGDynamicStruct ItemState (état dynamique optionnel)
    }
    class FInventoryStack {
        +FInventoryItem Item
        +int32 NumItems
        +int32 CachedMaxStackSize
    }
    class UFGInventoryComponent {
        +TArray~FInventoryStack~ mItems  (répliqué)
        +AddItem / AddStack(allowPartial)
        +AddStackToIndex(_Unsafe)
        +FindEmptyIndex / GetFirstIndexWithItem
        +SortInventory() → Server_SortInventory RPC
        +Resize(newSize) — débloqué par les unlocks de rangs
    }
    AFGCharacterPlayer --> UFGInventoryComponent : inventaire principal
    FInventoryStack *-- FInventoryItem
```

### C.2 Comment un item entre dans l'inventaire (flux type)

1. Une source produit des `FInventoryStack` (piquage de ressource, drop de créature, sortie d'une machine…).
2. `UFGInventoryComponent::AddStack(stack)` : cherche une case compatible (`IsItemAllowed`, stack existant
   compatible), sinon la première case vide (`FindEmptyIndex`) ; le reste est retourné ou posé au sol (`FGItemPickup`).
3. Le tableau `mItems` est **répliqué en bloc** vers les clients via `GetLifetimeReplicatedProps` (une seule
   propriété répliquée = tout l'inventaire), avec replication conditionnelle par connexion
   (`IsPropertyRelevantForConnection`) pour ne pas envoyer à tous.
4. L'**état dynamique** d'un item (ex. niveau de charge, usure) vit dans `FFGDynamicStruct ItemState`, sérialisé
   avec le stack — c'est ainsi que les objets "intelligents" gardent leur état entre inventaires et sauvegardes. Mécanisme (`FGDynamicStruct.h`) : un conteneur `{ UScriptStruct, void* }` au **type dynamique par instance**, visible Blueprint (make/break natifs), comparable via `Identical()` — le même mécanisme porte les `TypeSpecificData` des buildables légères (§Q.3) et les données d'instances dans les plans d'usine (§R.3).

Les **descripteurs** (`Resources/FGItemDescriptor.h` et dérivés : `FGBuildDescriptor`, `FGEquipmentDescriptor`,
`UFGItemDescriptorBiomass/NuclearFuel/PowerShard…`) sont les "classes d'items" du jeu — tout item est une classe
de descripteur + un compteur (+ état optionnel). L'équipement (jetpack, foreuse, drone…) est un **acteur enfant**
(`FGEquipmentChild`) qui a son propre inventaire (`UFGInventoryComponentEquipment`).

---

## D. Usine : construction, tick de production, convoyeurs, fluides, électricité

### D.1 Hiérarchie des bâtiments (extraits)

```mermaid
flowchart TB
    B["AFGBuildable<br/>(FGBuildable.h)<br/>racine de tous les bâtiments"]

    subgraph Production["Machines de production"]
        F["AFGBuildableFactory<br/>(FGBuildableFactory.h)<br/>puissance + cycle de production<br/>overclock, pause, significance"]
        M["AFGBuildableManufacturer<br/>: AFGBuildableFactory<br/>+ IFGRecipeProducerInterface<br/>= machine à recettes (mélangeur,<br/>raffinerie, fonderie…)"]
    end

    subgraph Convoyage["Transport d'items"]
        CB["AFGBuildableConveyorBase"] --> Bt["AFGBuildableConveyorBelt<br/>(spline + items en vol)"]
        CB --> Lt["AFGBuildableConveyorLift"]
        PB["AFGBuildablePassthroughBase<br/>segments droits (murs, poutres…)"]
    end

    subgraph Fluides["Transport de fluides"]
        P["AFGBuildablePipeBase"] --> PJ["FGBuildablePipelineJunction"]
        P --> PP["FGBuildablePipelinePump"]
        P --> PR["FGBuildablePipeReservoir"]
        PH["FGBuildablePipeHyper (réseau haute pression)"]
    end

    subgraph Energie["Énergie"]
        G["AFGBuildableGenerator<br/>(générateurs, éolienne,<br/>nucléaire, géothermie)"]
        PS["AFGBuildablePowerStorage (batteries)"]
        PW["FGBuildablePowerPole / PowerTower"]
    end

    subgraph Divers["Autres"]
        S["AFGBuildableStorage (silo/tampon)"]
        X["AFGBuildableResourceExtractorBase<br/>(foreuses, extracteurs géants, fracking)"]
        MAM["AFGBuildableMAM (arbre de recherche)"]
    end

    B --> F --> M
    B --> CB
    B --> PB
    B --> P
    B --> PH
    B --> G
    B --> PS
    B --> PW
    B --> S
    B --> X
    B --> MAM
```

### D.2 Le "factory tick" : comment les machines sont mises à jour

Les bâtiments ne tickent pas individuellement en permanence ; ils s'enregistrent dans des **groupes de tick**
gérés par `UFGBuildableSubsystem` (ex. `FConveyorTickGroup`). Chaque groupe avance avec une cadence, et le
système de **significance** (`IFGSignificanceInterface`, `UpdateSignificanceTickRate`) réduit la cadence des
bâtiments loin du joueur ou inactifs — c'est l'optimisation clé qui permet des usines de plusieurs milliers de machines.

```mermaid
sequenceDiagram
    participant T as World Tick (frame)
    participant S as UFGBuildableSubsystem<br/>(groupes de tick)
    participant M as AFGBuildableFactory
    participant C as UFGPowerCircuit
    participant P as Pipeline / Convoyeur

    T->>S: tick des groupes (cadences configurables)
    S->>M: TickFactory(dt) → Factory_Tick(dt)
    Note over M: 1. A-t-on du courant ? (mHasPower via circuit)<br/>2. Entrées suffisantes ? (items + fluides)<br/>3. Progression += dt × vitesse<br/>(overclock, chaleur…) jusqu'à fin de cycle
    S->>C: TickCircuit(dt) — recalcule équilibre production/conso,<br/>fusibles, stats 1 Hz pour les graphiques UI
    Note over P: Les convoyeurs/pipelines avancent leurs flux<br/>au travers des connexions (pas à pas le long des splines/segments)
    M-->>S: À fin de cycle : consomme inputs, sort outputs,<br/>transfère vers sorties (convoyeur/pipeline/tampon voisins)
```

### D.3 Déplacement d'un item sur convoyeur

- Les items **en mouvement** ne sont pas des acteurs : `UFGConveyorItemSubSystem` maintient une liste de
  `FConveyorBeltItem` (item + position le long de la spline du tapis). Le tick déplace chaque item vers sa sortie ;
  à l'arrivée, il est transféré dans le buffer de l'acteur suivant (`Server_OnUse` permet aussi au joueur de poser
  un item directement sur le tapis : RPC avec offset et classe d'item).
- Rendu optimisé : les items en vol sont dessinés via des **bacs de meshes instanciées** par type d'item
  (`FGConveyorInstanceMeshBucket`) — pas d'acteurs par item.
- Les **convoyeur-chains** (`AFGConveyorChainActor` + `UFGConveyorChainSubsystem`) fusionnent les tapis alignés en
  un seul acteur logique : moins de ticks, moins de replication.

### D.4 Fluides (pipelines)

Chaque segment de tuyau est un buildable (`AFGBuildablePipeBase` et dérivés : jonctions, pompes, réservoirs,
réseau hyper). Les ports de connexion (`FGPipeConnectionFactory`) sont typés **Producer/Consumer** ; le flux est
calculé chaque tick entre segments connectés (débit limité par la section du tuyau, les pompes ajoutent de la
pression), et les machines s'abonnent via `IFGFluidIntegrantInterface` / `FGExternalFluidActorInterface`. Les
réservoirs servent de tampons ; le refroidissement/eau chaude du mod ProjetFusion réutilise exactement ce système.
- L'entité qui porte tout ça est **`AFGPipeNetwork`** (AInfo sauvegardée) : un réseau = un groupe de tuyaux connectés avec sa simulation fluide. Les jonctions (`PipeJunction`) peuvent **casser la pression en groupes**, les pompes simulent une aspiration, les débits sont en m³/s ; des visualisations debug intégrées affichent pression, ΔP, flux et ratio de remplissage.

### D.5 Réseau électrique — circuits, fusibles, stats

L'électricité n'est pas un fluide continu : elle est **topologique**. Chaque bâtiment avec une prise
(`UFGPowerConnectionComponent`) détecte ses voisins à `BeginPlay` ; les composants connectés forment un **circuit**
(`UFGCircuit`, base UObject sauvegardable et répliquée conditionnellement, tickée par `TickCircuit(dt)`).

```mermaid
flowchart TB
    subgraph Monde["Bâtiments"]
        G1["Générateurs<br/>(production)"]
        B1["Batteries<br/>(stockage)"]
        M1["Machines / lumières<br/>(consommation)"]
    end

    G1 -- "UFGPowerConnectionComponent" --> CIR
    B1 -- "id." --> CIR
    M1 -- "id." --> CIR

    subgraph CIR["UFGPowerCircuit (un par îlot connecté)"]
        CALC["TickCircuit(dt) :<br/>Σ capacité de production<br/>vs Σ consommation max"]
        HAS{"production ≥ conso ?"}
        FP["mHasPower = true<br/>→ machines en marche"]
        FN["mHasPower = false<br/>→ machines à l'arrêt (pas d'usure)"]
        FUSE["Surcharge prolongée →<br/>fusible déclenché (mIsFuseTriggered)<br/>ResetFuse() pour réarmer"]
        STATS["FPowerCircuitStats : buffer circulaire 1 Hz<br/>(Produced, Consumed, Capacité, Batterie…)<br/>répliqué → graphique du panneau UI"]
    end

    CALC --> HAS
    HAS -- oui --> FP
    HAS -- non --> FN
    FN --> FUSE
    CIR --> STATS
```

- Les machines lisent `HasPower()` (via leur `UFGPowerInfoComponent`) avant de produire ; l'événement
  `FOnHasPowerChanged` permet aux UI/anim d'y réagir.
- La consommation de production est **fonction de l'overclock** :
  `CalcOverclockPowerConsumption(puissance, clock, exponente)` — plus c'est rapide, plus ça consomme (exposant).
  L'**overclock alien** double la vitesse pour le même coût (shards aliens).

### D.6 Construction d'un bâtiment (hologramme → acteur)

1. Le joueur ouvre le menu de construction : chaque entrée est un **descripteur** (`FGBuildDescriptor`) qui pointe
   vers une recette de construction et sa classe hologramme.
2. `AFGBuildableHologram` (dossier `Hologram/`, ~80 classes spécialisées) suit la souris, valide le placement
   (clearance via `FGClearanceData`, snapping sur fondations/pipes/tuyaux, règles spécifiques par type), et affiche
   le coût.
3. À la confirmation : les items de construction sont retirés de l'inventaire du joueur (RPC serveur), puis l'acteur
   final est créé avec ses données de personnalisation (`FFactoryCustomizationData` : couleurs, motifs).
4. Mise à niveau MAM = **remplacement** : `Upgrade_Implementation(newActor)` crée le nouveau bâtiment (Mk2/Mk3) et
   supprime l'ancien ; démantèlement = refund via `GetDismantleRefund_Implementation`.

---

## E. Monde et progression : ressources, créatures, drones, recherche

### E.1 Ressources et minage

- Les gisements sont des acteurs suivis par `AFGResourceNodeManager` : nœuds de surface, geyser (`FGResourceDescriptorGeyser`),
  nœuds de **fracking** (cœur + satellites). La qualité/pureté détermine le taux d'extraction et les sous-produits.
- Les forêts/rochers coupables sont du **foliage** avec `FGFoliagePickup` ; la repousse est gérée par
  `UFGItemRegrowSubsystem`. Les foreuses (`AFGBuildableResourceExtractorBase`) convertissent ressource → items au
  taux défini, et les extracteurs géants débloqués plus tard accélèrent tout.

### E.2 Créatures et IA

```mermaid
flowchart LR
    subgraph Spawning["Apparition"]
        SP["AFGCreatureSpawner<br/>(zones + densité par famille FGCreatureFamily)"]
    end
    subgraph Creature["Acteur AFGCreature"]
        DESC["FGCreatureDescriptor<br/>(stats, loot : FGAttachedLootComponent)"]
        ACT["Machine à actions (FGAction / dossier Actions)<br/>+ composant de déplacement spécifique"]
        AI["AFGCreatureController<br/>perception UFGAIPerceptionComponent<br/>tests EnvQuery (nourriture, items)<br/>aires de navigation : Factory / HardNature / Water"]
    end
    SP --> Creature
    DESC --> ACT
    ACT --> AI
```

Les dégâts s'accumulent (`FGDamageTypeAccumulator`) ; à la mort le loot est généré selon `FGLootSettings` et
tombe en items au sol. Les créatures peuvent **consommer** des items du joueur (détection via query d'items).

### E.3 Drones

`AFGDroneVehicle` (pawn piloté) + stations (`AFGBuildableDroneStation`) : un item posé sur une station est
transporté vers la destination choisie — le transport vit dans `FGDroneTransport` et file via `UFGDroneSubsystem`
(file d'attente, coût en temps/énergie). Le drone peut porter un item pendant son vol (inventaire de l'équipement).

### E.4 Progression : recherche MAM + système de disponibilité

Deux couches complémentaires :

```mermaid
flowchart TB
    subgraph MAM["Arbre de recherche (AFGBuildableMAM)"]
        XP["Points de recherche gagnés<br/>(missions, créatures, calibration…)"]
        SC["Schematics (UFGResearchTree / UFGSchematic)<br/>temps de recherche par nœud"]
        RM["AFGResearchManager<br/>(subsystem sauvegardable)<br/>Server_InitiateResearch /<br/>Server_ClaimResearchResults<br/>(RemoteCallObject multijoueur)"]
        RW["Récompenses : UFGUnlock* — slots d'inventaire,<br/>blueprints de bâtiments, overclock max,<br/>production boost, recettes, zones de carte…"]
        HD["Disques durs (MAM avancé) :<br/>récompenses à ré-rouler / choisir<br/>(FHardDriveData + Server_Reroll…)"]
    end

    subgraph DISP["Disponibilité du contenu en monde"]
        DEP["Graph de dépendances : FGCircuit? NON →<br/>FGAvailabilityDependency et ~30 sous-classes<br/>(créatures tuées, items ramassés/sink,<br/>calendrier ouvert, onboarding atteint,<br/>phase de jeu, progression recherche,<br/>livraison tour spatiale…)<br/>→ décide ce qui est visible/jouable"]
    end

    XP --> SC --> RM
    RM -- "récompense obtenue" --> RW
    RM --> HD
    DEP -. "conditionne aussi les unlocks et le spawn" .-> MAM
```

- Chaque effet débloqué est une classe `UFGUnlock*` (dossier `Unlocks/`, 23 fichiers) appliquée au joueur.
- Le **système de disponibilité** (`AvailabilityDependencies/`) est le moteur qui "révèle progressivement" le monde :
  un contenu n'existe pour le joueur que si toutes ses dépendances sont remplies — c'est ce qui produit la sensation
  de découverte (nœuds cachés jusqu'à la bonne techno, etc.).

---

## F. Interface utilisateur, entrées, audio

- **HUD** : `FGHUDBase` → `AFGHUD` en jeu ; `FGMainMenuHUD` pour le menu ; les panneaux (inventaire, machine,
  overclock, carte) sont des **Widget Blueprints UMG** pilotés par des contrôleurs C++ du dossier `UI/`.
- **Input** : `UFGInputSettings` + mappings data-driven ; chaque action (construire, démanteler, utiliser…) est un
  point d'entrée standardisé vers les systèmes ci-dessus. Le système d'**interaction** (`UseState`) centralise
  "le joueur regarde une machine" → prévisualisation de l'action possible → `OnUse_Implementation`.
- **Audio** : plugin **Wwise** (SoundEngine, Motion, Niagara) — événements/RTPC déclenchés depuis le C++ et les
  animations (`FGAnimNotify_AkEvent*`), ambiance par volumes (`FGAmbientVolume`, splines sonores), musique via
  `UFGMusicManager`. Notifications in-game : sous-système de notifications + queue d'erreurs du GameInstance.

---

## G. Moteur de mods SML — chargement, hooks, registres, configuration

### G.1 Pipeline complet : du `.uplugin` au mod actif en jeu

```mermaid
flowchart TB
    subgraph Disque["Dossier Mods/<MonMod>/"]
        UP["<MonMod>.uplugin<br/>section 'Mods' : nom, description,<br/>dépendances + plages de versions,<br/>classes de modules à instancier"]
        CODE["Module C++ (Runtime)<br/>+ contenu UAsset (Blueprints, Data Assets)"]
    end

    subgraph Chargement["Démarrage du jeu"]
        P1["UE détecte les plugins activés<br/>(Plugins: SML requis par le mod)"]
        P2["UModLoadingLibrary (subsystem de SML)<br/>parce chaque .uplugin → FModInfo"]
        P3["Vérification du graphe de dépendances<br/>(versions : FVersionRange, bRequiredOnRemote)"]
    end

    subgraph Lifecycle["Phases de lifecycle (ELifecyclePhase)"]
        L1["Module C++ SML démarre<br/>(FSMLModule::StartupModule)"]
        L2["UGameInstanceModuleManager crée les<br/>UGameInstanceModule du mod<br/>(persistent entre mondes)"]
        L3["UWorldModuleManager : au chargement d'un monde,<br/>créé UMenuWorldModule (menu) ou UIGameWorldModule (partie)<br/>→ RegisterConstructionPhaseContent / RegisterDefaultContent"]
    end

    subgraph Runtime["En jeu"]
        R1["Le mod enregistre ses hooks<br/>(C++ et/ou Blueprints), commandes chat,<br/>RCO réseau, entrées de config, registres de contenu"]
        R2["K2_OnLifecycleEvent(Phase) appelé<br/>dans les modules du mod à chaque transition"]
    end

    UP --> P1 --> P2 --> P3
    CODE --> L1
    P3 --> L1 --> L2 --> L3
    L3 --> R1 --> R2
```

**`FModInfo`** (d'après `ModLoadingLibrary.h`) : `Name`, `FriendlyName`, `Description`, `CreatedBy`, `DocsURL`,
`SupportURL`, `bRequiredOnRemote` (le mod doit être installé côté serveur **et** clients),
`DependenciesVersions: TMap<FString, FVersionRange>`.

### G.2 Les hooks — comment un mod modifie le jeu

| Mécanisme | Classe SML | Principe | Usage typique |
|---|---|---|---|
| Hook C++ natif | `FNativeHookManager` (`Patching/NativeHookManager.h`) | Trampolines sur des fonctions natives pointées par *member function pointer* ; liste de handlers par adresse cible (plusieurs mods peuvent hooker la même fonction) | Modifier un comportement interne : ex. ProjetFusion hooke `Factory_TickProducing` pour ralentir les machines qui chauffent |
| Hook Blueprint | `BlueprintHookManager` + data asset `WidgetBlueprintHookData` / équivalents K2 | Ajoute des nœuds dans le graphe K2 existant à l'exécution (sans recompiler l'asset) | Remplacer/augmenter un widget du jeu : ex. `WBH_Overclock` branche `BPW_Overclock` sur le panneau d'overclock natif |
| Widgets | `WidgetBlueprintHookManager` | Variante spécialisée pour les widgets UMG | Panneaux de mod dans l'UI du jeu |

### G.3 Services SML réutilisés par tous les mods

- **Registres** (`Registry/`) : `ModContentRegistry` (contenu déclaré), `ContentTagRegistry`, `GameMapRegistry`
  (nouvelles cartes jouables), `RemoteCallObjectRegistry` (objets réseau de mod), `SessionSettingsRegistry`.
- **Configuration** (`Configuration/ConfigManager.h`) : `UConfigManager` (subsystem du GameInstance) — les classes
  de configuration sont **générées par code** depuis les propriétés C++ des mods (`CodeGeneration/`, `Properties/`,
  `RawFileFormat/`) ; les réglages sont persistés sur disque et l'UI de paramètres in-game est auto-construite.
- **Réseau** : chaque mod peut déclarer ses propres `RemoteCallObject` (pattern du jeu : objet répliqué + RPC) —
  indispensable pour synchroniser l'état d'un mod en multijoueur ; le serveur doit avoir les mods marqués
  `bRequiredOnRemote`.
- **Commandes chat** (`Command/`) : framework de commandes `/…` avec instances par joueur (ex. `/pf_chaleur`).
- **Modules par contexte** : un mod sépare clairement ce qui vit toute la session (`UGameInstanceModule`) et ce qui
  se recharge à chaque monde (`UWorldModule` → menu / partie) ; le contenu à charger "avant" la construction du
  monde passe par `RegisterConstructionPhaseContent`.

---

## H. Le mod ProjetFusion — cas concret d'utilisation du moteur

> Mod local du projet (dossier `Mods/ProjetFusion`, auteur tktoma, dépend SML ^3.12.1) : **gaz, chaleur,
> refroidissement et centrale à fusion**. Il illustre chaque couche documentée ci-dessus.

```mermaid
flowchart TB
    subgraph Core["Cœur du mod"]
        BAL["PFBalance.h<br/>Toutes les constantes d'équilibrage<br/>(températures, débits, consommation MW de chaque bâtiment)"]
        ITEMS["PFItems / PFRecipes / PFContent<br/>~25 objets C++ (hélium, deutérium, tritium, pastilles,<br/>glace, laitier…) + recettes ; machines du jeu réutilisées :<br/>raffinerie (glace, UF6, azote), mélangeur (lavage)"]
    end

    subgraph Chaleur["Système de chaleur"]
        HS["APFHeatSubsystem (acteur, mise à jour toutes les 0,5 s) :<br/>température par machine avec inertie,<br/>ralentissement au-delà de 100 °C,<br/>arrêt de sécurité à 150 °C, redémarrage à 110 °C"]
        HH["PFHeatHooks : hooks C++ sur Factory_TickProducing,<br/>CanProduce, Factory_CollectInput (objets du mod sur tapis)<br/>et l'hologramme de tuyau (2 câbles max par support)"]
        TN["PFThermalNetwork + ports PFThermalConnection :<br/>câbles thermiques Mk1/2/3 (100/250/600 °C),<br/>supports sol/mur, jonction thermique — réseau topologique<br/>comme les circuits électriques du jeu"]
    end

    subgraph Bats["Bâtiments du mod (Blueprints Build_*)"]
        R["Radiateur / Refroidisseur à fluide /<br/>Tour de refroidissement (10 eau chaude → 10 eau)"]
        ST["TurbineVapeur (jalon Gaz) : eau chaude → électricité,<br/>rend la moitié de l'eau"]
        GZ["CollecteurGaz / Cheminée (gaz)"]
        TRI["MachineTri + Electrolyseur<br/>(FGBuildableManufacturer du jeu, recettes du mod)"]
        DRILL["ModuleForeuse : sous-produits sur foreuses Mk3"]
        IRRA["ChambreIrradiation (près d'un réacteur)"]
        FUS["CentraleFusion : allumage 1500 MW × 60 s,<br/>consomme pastilles + hélium, gros générateur"]
    end

    subgraph Prog["Progression & monde"]
        SCH["4 jalons MAM aux paliers 5/7/7/9 :<br/>Thermodynamique → Gaz → ThermoAvancée → Fusion<br/>(UFGUnlock via le système natif)"]
        OC["Overclock jusqu'à 400 % (ThermoAvancée,<br/>machines qui chauffent) : 2 shards par case, 6 au total ;<br/>widget BPW_Overclock branché sur l'UI du jeu<br/>via data asset WBH_Overclock (hook SML)"]
        SITES["PFSitesSubsystem : gisements lithium / terres rares,<br/>sources de gaz toxique et d'hélium à positions fixes"]
    end

    CMD["Commandes chat /pf_* : /pf_chaleur, /pf_difficulte,<br/>/pf_position, /pf_ajouter (debug placement)"]

    BAL --> HS & TN & FUS
    ITEMS --> TRI & GZ & FUS
    HH --> HS --> TN
    SCH --> OC
    SITES --> CMD
```

**Correspondance mod → couches du jeu/moteur :**

| Fonctionnalité ProjetFusion | Mécanisme utilisé (ce document) |
|---|---|
| Bâtiments avec ports items/fluides/électricité | Hérite `AFGBuildable` / `AFGBuildableFactory` / `FGBuildableManufacturer` (§D), Blueprints `Build_*` chargés par chemin (§H du README du mod) |
| Turbine qui alimente le réseau | Composant électrique natif → rejoint un `UFGPowerCircuit` comme tout générateur du jeu (§D.5) |
| Câbles thermiques Mk1/2/3 | Réseau topologique **à l'image des circuits électriques** : ports de connexion, regroupement en réseau unique par îlot, tick centralisé (`PFThermalNetwork.cpp`) |
| Chaleur qui ralentit la production | Hook C++ SML sur `Factory_TickProducing` (§G.2) + sous-système du mod (`APFHeatSubsystem`) |
| Jalons de déblocage | Intégration dans le système natif de recherche/unlocks MAM (§E.4) |
| Panneau overclock 400 % dans l'UI du jeu | Hook de widget SML via data asset `WBH_Overclock` (§G.2) |
| Gisements sur la carte + commandes `/pf_*` | Acteurs de monde + framework de commandes chat SML (§G.3, §E.1) |

**Particularités des objets créés en C++ (sans asset Blueprint)** — retours d'expérience :

| Problème | Cause | Solution dans le mod |
|---|---|---|
| Recette invisible dans le menu des machines | Le menu range une recette dans la catégorie de son produit ; produit sans catégorie = recette masquée | Catégories C++ `UPFItemCategory_ProjetFusion` / `_Refroidissement` (`mCategory`, `mOverriddenCategory`) |
| Machine bloquée en fin de cycle (« not enough space at EMPTY index ») | `mCachedStackSize` resté à 0 (calculé avant le chargement des réglages) | Valeur standard fixée (`PFStackSizeValue`) |
| Plantage dès qu'un objet du mod passe sur un tapis (index -1) | `UFGConveyorItemSubsystem` ne numérote que les objets du jeu (`mItemIndex`) | L'objet emprunte le `mItemIndex` d'un objet du jeu (`EnsureConveyorItemIndices`) |
| Objet du mod jamais pris sur le tapis par une machine (un conteneur le prend) | Ramassage `Factory_CollectInput` des machines | Hook après `Factory_CollectInput` qui fait `Factory_GrabOutput` avec le type d'ingrédient |

---

## I. Annexe — Tables de référence et guide pour créer un mod

### I.1 Classes à connaître par cœur (fichier → rôle)

| Fichier (`Source/FactoryGame/Public/`) | Classe | Rôle |
|---|---|---|
| `FGGameMode.h` | `AFGGameMode` | Orchestration de partie, spawn, commandes exec |
| `FGGameState.h` | `AFGGameState` | État partagé répliqué (joueurs, session) |
| `FGGameInstance.h` | `AFGGameInstance` | Persistance inter-mondes : saves, musique, erreurs |
| `FGSaveSystem.h` / `FGSaveSession.h` | `UFGSaveSystem`, en-têtes `.sav` | Gestion fichiers/sessions de sauvegarde |
| `FGCharacterPlayer.h` | `AFGCharacterPlayer` | Le personnage joueur |
| `FGInventoryComponent.h` | `UFGInventoryComponent` | Inventaire (stacks répliqués, add/move/sort) |
| `Buildables/FGBuildable.h` | `AFGBuildable` | Racine des bâtiments : save, tick factory, personnalisation, hologramme |
| `Buildables/FGBuildableFactory.h` | `AFGBuildableFactory` | Base machines : puissance, overclock, pause, production |
| `FGPowerCircuit.h` / `FGCircuit.h` | `UFGPowerCircuit` / `UFGCircuit` | Circuits électriques + fusibles + stats 1 Hz |
| `FGConveyorItemSubSystem.h`, `Buildables/FGBuildableConveyorBelt.h` | — | Items en vol sur tapis, rendu instancié |
| `FGRecipe.h` / `FGRecipeManager.h` | `UFGRecipe(M)anager` | Registre global des recettes du jeu |
| `Resources/FGResourceNode*.h`, `FGBuildableResourceExtractorBase.h` | — | Gisements + foreuses |
| `Creature/FGCreature.h`, `AI/FGCreatureController.h` | — | Créatures + IA (perception, actions, queries) |
| `Unlocks/*.h`, `AvailabilityDependencies/*.h` | `UFGUnlock*`, dépendances de disponibilité | Débloquages et révélation progressive du monde |
| `Mods/SML/.../ModLoadingLibrary.h` | `UModLoadingLibrary`, `FModInfo` | Parsing `.uplugin`, dépendances, versionnage des mods |
| `Mods/SML/.../Module/*.h` | `UGameInstanceModule`, `UWorldModule`, `UIGameWorldModule` | Cycle de vie des modules de mod |
| `Mods/SML/.../Patching/*HookManager*.h` | Hooks C++ / Blueprint / Widget | Injection du code de mod dans le jeu |
| `Atmosphere/UFGBiome.h`, `FGAtmosphereVolume.h` | `UFGBiome`, `AFGAtmosphereVolume` | Biomes : atmosphère/brouillard par zone, courbes jour/nuit, blending par priorité (§K.1) |
| `Environment/FGRiver.h`, `FGWaterfall.h`, `FGFallingTree.h` | — | Rivières (spline + significance), cascades, arbres tombants (§K.2–K.4) |
| `FGGasPillar.h` / `FGGasPillarCloud.h` | `AFGGasPillar(Cloud)` | Colonnes de gaz destructibles : DoT + post-process + cloud Niagara répliquée (§K.3) |
| `Narrative/FGMessage.h`, `FGStorySubsystem.h` | `UFGMessage`, `AFGStorySubsystem` | Messages narratifs/bark auto-contenus (trigger = dépendance de disponibilité) (§L.1) |
| `FGEventSubsystem.h` / `FGBuildableCalendar.h` | `AFGEventSubsystem`, calendrier | Événements saisonniers, calendrier de récompenses, pluie de cadeaux (§L.2–L.3) |
| `Online/FGSessionSettings.h`, `FGPlatformPermissionSubsystem.h` | — | Réglages de session (profils/cross-play), permissions plateforme, télémétrie (§M) |
| `Replication/FGReplicationGraph.h`, `FGConditionalPropertyReplicator.h` | `UFGReplicationGraph`, réplication conditionnelle par propriété | Routage des acteurs répliqués + propriétés par connexion (§N) |
| `Buildables/FGBuildableResourceSink(Shop).h`, `FGResourceSinkSubsystem.h` | `AFGResourceSinkSubsystem` | Économie du trading post : points → coupons → schematics (§O) |
| `FGTimeSubsystem.h`, `FGWeatherPresetDataAsset.h` / `FGSkySphere.h` | `AFGTimeOfDaySubsystem`, météo du sky sphere | Temps serveur répliqué/sauvegardé + tir de météo par jour (§P.1–P.2) |
| `FGRadioactivitySubsystem.h`, `FGScannableSubsystem.h` | — | Radiation nucléaire + données scannées cuitées (§P.3–P.4) |
| `FGSignificanceManager.h`, `Representation/*.h`, `FGLightweightBuildableSubsystem.h` | — | Octree de significance client+serveur, representations, buildables sans acteur (§Q) |
| `FactoryGameCustomVersion.h`, `FGActorSaveHeaderTypes.h`, `FGBlueprintSubsystem.h` | — | Historique des brisures de format + entrées TOC des saves ; plans d'usine RCO (§R) |
| `FGProjectAssembly.h`, `FGOnboardingStep.h`, `FGChatManager.h` | — | Assemblage spatial / lancement, onboarding en data assets, chat + ADA (§S) |

### I.2 Recettes d'API les plus utiles pour un mod

- **Ajouter un item à l'inventaire** : `inventory->AddStack({ItemClass, count})` — gère stacking et débordement.
- **Créer un bâtiment custom** : hériter `AFGBuildableFactory` (si machine) ou `FGBuildableManufacturer` (recettes),
  ajouter les composants de connexion (`FGFactoryConnectionComponent` items, `FGPipeConnectionFactory` fluides avec
  type Producer/Consumer, `UFGPowerConnectionComponent` électricité), créer le descripteur + recette de construction.
- **Réagir à la production** : surcharger `Factory_Tick(dt)` / hooks SML sur les méthodes de tick — toujours vérifier
  l'autorité (`HasAuthority()`) et penser multijoueur (RCO + replication conditionnelle).
- **Nouvelles données persistées** : implémenter `IFGSaveInterface` (ou stocker dans un RCO/struct sauvegardable du mod) ;
  versionner via les numéros de version de sauvegarde.
- **UI in-game** : Widget Blueprint + hook SML (`WidgetBlueprintHookData`) pour s'insérer dans l'interface du jeu sans
  toucher aux assets originaux.

### I.3 Pièges classiques (issus des retours d'expérience ProjetFusion)

1. Un **nom de Blueprint** différent de celui attendu par le C++ = contenu introuvable silencieusement (avertissement log).
2. La consommation électrique réglée dans le Blueprint est **ignorée** : le mod impose celle de chaque bâtiment (`PFBalance::GetBuildingPowerMW`) — une seule source de vérité.
3. Les **graduations fixes** du panneau d'overclock natif (100→250 %) : au-delà, afficher sa propre barre (comme `BPW_Overclock`).
4. Tout état partagé multijoueur doit transiter par le **serveur** (RPC/RCO) — les infos de chaleur/réseau se mettent à jour avec un léger retard chez les clients, c'est normal.
5. Un mod qui change des règles visibles côté serveur doit être marqué `bRequiredOnRemote` dans son `.uplugin`.
6. Les **ports** (tapis, tuyaux, électricité) d'un Blueprint doivent être enfants directs de `Root Component`, pas d'un mesh mis à l'échelle : sinon leur position est multipliée par l'échelle.

---

## J. Trains et véhicules à roues (rails, autopilote, wagons)

> Complément d'analyse — système ferroviaire complet (`WheeledVehicles/`, `FGRailroadVehicle.h`,
> `Buildables/FGBuildableRailroad*.h`, `FFreightWagon.h`...). Un train n'est **jamais** un objet libre dans le
> monde : il est toujours ancré sur le réseau de rails.

### J.1 Le principe fondamental — la position sur rail

La primitive du système est **`FRailroadTrackPosition { track, offset, forward }`** (défini dans
`Buildables/FGBuildableRailroadTrack.h`) : un train se situe toujours *sur* un tronçon de rail (`AFGBuildableRailroadTrack`,
buildable spline) à un *offset* précis. La structure a une **sérialisation custom** (`TStructOpsTypeTraits` avec
`WithNetSerializer`) — elle est sauvegardée et répliquée natively.

```mermaid
flowchart TB
    subgraph Rail["Réseau de rails (buildables)"]
        T1["AFGBuildableRailroadTrack<br/>spline + longueur + position la plus proche<br/>(FindTrackPositionClosestToWorldLocation)"]
        SB["FGRailroadSignalBlock : les tronçons sont découpés en<br/>blocs de signal = zones d'occupation (un train par bloc)"]
        SIG["AFGBuildableRailroadSignal<br/>+ UFGBuildableRailroadSignalSparseData : état répliqué<br/>(sparse) uniquement vers les connexions intéressées"]
    end

    subgraph Veh["Véhicules = buildables (FGRailroadVehicle.h)"]
        RV["AFGRailroadVehicle : AFGBuildable<br/>→ démontable, disqualifieurs de démantèlement,<br/>couplages avant/arrière (ERailroadVehicleCoupler),<br/>IsDocked / IsDerailed + OnDerail(velocity) → physique libre"]
        LOCO["AFGLocomotive<br/>+ UFGLocomotiveMovementComponent :<br/>UFGRailroadVehicleMovementComponent<br/>(mouvement le long du réseau, pas de physique libre)"]
        WAGON["AFGFreightWagon<br/>inventaire de fret propre (mStorageInventory),<br/>événements OnItemAddedToFreint… / retirés,<br/>rendu cargo = StaticMesh"]
    end

    subgraph Nav["Navigation du réseau"]
        NET["UFGVehiclePathNetwork (UObject SAUVÉ)<br/>nœuds (Guid + splines) et segments avec<br/>LONGUEUR VIRTUELLE par type de véhicule<br/>(UFGVehiclePathPreset : taille du train, restrictions)"]
        SUB["UFGVehicleSubsystem (subsystem monde, sauvegardable)<br/>- A* : FindVehiclePath(depuis, vers, preset)<br/>- CanVehicleTraverseSegment(segment, preset)<br/>- octree de boîtes de déclenchement (docking…)<br/>- InvalidateVehiclePathsInVolume(boîte) quand des rails<br/>  sont démontés / modifiés<br/>- visualisation debug du graphe et des chemins"]
    end

    T1 --> SB --> SIG
    RV --> LOCO
    RV --> WAGON
    T1 -. "topologie (Guid des nœuds)" .-> NET
    NET --> SUB
```

Points clés à retenir :

- **Tout est buildable** : rails, signaux, stations (`AFGBuildableRailroadStation : AFGBuildableTrainPlatform`),
  aiguilles (`FGBuildableRailroadSwitchControl`) — placement via hologrammes dédiés, démantèlement avec refund.
- Le **changement de topologie** (rail posé/démantelé) notifie le sous-système
  (`NotifyNodeTopologyChanged`, `NotifyPathTraversabilityChanged`) → régénération du graphe de navigation ; les
  chemins existants dans un volume donné sont invalidés.
- Le **dé rail** est un état : `OnDerail(velocity)` bascule le train en simulation physique ; une hologramme dédiée
  (`FGRailroadVehicleRerailHologram`) permet de le remettre sur les rails.

### J.2 L'autopilote — la conduite simulée côté serveur

`UFGVehicleAutopilotComponent` (composant **sauvegardé + répliqué**) porte toute la logique de conduite
automatique, exécutée par le **serveur** avec tick parallélisé (`TickAutopilotComponent_Parallel`) :

```mermaid
sequenceDiagram
    participant P as Joueur (dans la locomotive)
    participant A as UFGVehicleAutopilotComponent<br/>(serveur, sauvegardé)
    participant V as UFGVehiclePathNetwork +<br/>UFGVehicleSubsystem
    participant T as Tronçons / blocs de signal
    participant W as Wagons accouplés

    P->>A: Choisir une destination (point cible ou station)<br/>(clic sur la carte / UI du train)
    A->>V: FindVehiclePath(nœud actuel, nœud cible, preset du train)
    V-->>A: Chemin de segments valides pour CE type de véhicule
    Note over A: Simulation bloc par bloc :<br/>références FVehicleAutopilotBlockReference<br/>(blocs occupés à surveiller), erreurs d'autopilote,<br/>arrêt progressif : déverrouillage freins → décélération<br/>→ ajustement vitesse pour s'arrêter pile
    A->>T: Vérifier l'occupation des blocs de signal<br/>sur le trajet (un train par bloc)
    T-->>A: Feux verts / rouges
    Note over A,W: Le train avance : chaque wagon suit via son<br/>couplage (SetTrackPosition le long du rail)<br/>— la longueur virtuelle du preset tient compte de l'ensemble
    A->>P: Arrivée → dock à la station (bIsCurrentlyDockingStation),<br/>état répliqué vers les clients (signaux sparse)
```

### J.3 Multijoueur et sauvegarde des trains

| Aspect | Mécanisme |
|---|---|
| Autorité | Le serveur simule tout (autopilote, occupation) ; les clients reçoivent positions/états répliqués |
| Sauvegarde | Trains = buildables → `IFGSaveInterface` classique + position `FRailroadTrackPosition` sérialisée custom + état d'autopilote sauvegardé |
| Signaux | Réplication **sparse** : chaque client ne reçoit que l'état des signaux proches (optimisation) |
| Destruction du réseau | Démanteler un rail sous un train → invalidation des chemins ; le train reste ancré (sa position pointe vers le tronçon sauvegardé) |

### J.4 Moteur de trafic : réservations, priorités, timetables

Le « un train par bloc » (§J.1) est exécuté par un vrai moteur de trafic :

- **`AFGTrainScheduler`** : les trains posent des **réservations de blocs** (`FFGRailroadBlockReservation`) — une réservation est prise quand le train approche d'un signal de chemin rouge ou entre dans la distance de freinage d'un signal de bloc ; les réservations sont ordonnées le long du trajet. En cas de conflit entre trains, un **tri topologique** établit l'ordre de priorité (résultat calculé par le scheduler) et `NeedApproval` signale qu'une validation explicite est requise.
- **`AFGRailroadTimeTable`** (AInfo **sauvegardée + répliquée**) : la route du train est une liste d'arrêts `FTimeTableStop { station, FTrainDockingRuleSet }` avec des **règles de docking par station** (`FGTrainDockingRules.h`) et la position courante dans le timetable — l'autopilote (§J.2) suit donc une séquence multi-arrêts avec règles d'amarrage locales, pas juste une destination unique.

---

## K. Météo et environnement (biomes, eau, gaz, arbres)

### K.1 Biomes : l'atmosphère est du contenu de niveau

```mermaid
flowchart TB
    subgraph Assets["Données"]
        BA["UFGBiome (UDataAsset, EditInlineNew)<br/>chaîne BaseBiome + flags Override* par attribut<br/>EWeatherStateMask : Clear/Cloudy/Rainy/Windy/Stormy/Foggy"]
    end
    subgraph Monde["Niveau"]
        V1["AFGAtmosphereVolume A (priorité haute)<br/>biome inline local"]
        V2["AFGAtmosphereVolume B (priorité basse)"]
    end
    UPD["UFGAtmosphereUpdater (singleton, tick éditeur + jeu)<br/>pondère les volumes effectifs par priorité × distance<br/>(FAtmosphereVolumeBlend : BlendRatio, Priority)"]
    OUT["ExponentialHeightFog / SkySphere / Atmosphere<br/>interpolés sur l'heure de la journée (courbes Runtime)"]

    BA --> V1 & V2
    V1 --> UPD
    V2 --> UPD
    UPD --> OUT
```

- **`UFGBiome`** (`Atmosphere/UFGBiome.h`) : data asset **héritable** — chaque attribut est précédé d'un flag `Override*` ; la valeur effective se calcule en remontant la chaîne `BaseBiome` (accesseurs générés par les macros de `FBiomeHelpers`, `BiomeHelpers.h`, avec pseudo-réflexion déclarative dans `BiomeAttributes.inl`). Les attributs sont des **courbes sur la journée** (`FRuntimeFloatCurve` / couleurs) : brouillard exponentiel par hauteur (hauteur, densité, inscattering directionnel/non directionnel, distance de cutoff...), paramètres du sky sphere et de l'atmosphère. Les anciennes *courbes cycliques* (`FCyclicRuntimeFloatCurve`) ont été converties en courbes classiques — migration versionnée dans `FactoryGameCustomVersion.h` (`CyclicCurveDeprecated`).
- **`AFGAtmosphereVolume`** : acteur posé dans la carte, avec son instance de biome inline (catégorie *Atmosphere & Weather*), une **priorité**, et un flag de migration par niveau ; en éditeur on peut "monter" les courbes locales vers le `BaseBiome` (`MoveCurvesToBaseBiome`).
- **`UFGAtmosphereUpdater`** : UObject singleton (pointeur statique, présent aussi dans l'éditeur) qui tick pour **interpoler le brouillard exponentiel du monde entre les volumes effectifs**, pondérés par priorité et distance ; il expose en debug le blend actif de chaque volume (`FAtmosphereVolumeBlend`).
- Conséquence : l'atmosphère de fond (brouillard/ciel) reste **déclarative par zone** et interpolée à la position du joueur. Il existe en revanche une couche de **météo dynamique**, tirée à chaque nouvelle journée sur le `AFGSkySphere` — détaillée au §P.2.

### K.2 Rivières et cascades

- **`AFGRiver`** (`Environment/FGRiver.h`) : acteur spline implémentant `IFGSignificanceInterface` (LOD selon la distance) — le plan d'eau est une surface animée : `GetRiverLocationHeightOffset(WorldLocation, IntensityOnSpline)` décale la hauteur avec une fonction du temps et de l'intensité sur la spline. Des outils CSS enregistrent les rivières à partir de données/splines/meshes (`BuildRiverFromData`, `UpdateRiverFromData`, `BuildRiverFromSplineMeshActor`), plus un acteur compagnon `AFGRiverSpline`.
- **`AFGWaterfall`** : simple acteur tické qui pilote son effet — pas de système physique dédié, tout le reste vit dans l'asset (Niagara).

### K.3 Colonnes de gaz (geysers)

```mermaid
flowchart LR
    subgraph Pillar["AFGGasPillar (abstract) : AFGDestructibleActor + significance"]
        MESH["Mesh destructible (fracture)"]
        OVL["Sphère d'overlap → active le damage-over-time<br/>(UFGDotComponent) tant qu'on est dedans"]
        PP["Volume post-process optionnel<br/>(IInterface_PostProcessVolume + settings partagés)"]
    end
    CLOUD["AFGGasPillarCloud : AFGStaticReplicatedActor, sauvegardé,<br/>significatif ; positions des piliers proches collectées à l'édition<br/>(rayon 8000) — mRemovedWorldLocations RÉPLIQUÉ (OnRep)"]
    P["AFGGasPillar"] --> MESH & OVL & PP
    P -- "OnDestructibleDestroyed →<br/>NotifyGasCloudOfRemoval" --> CLOUD
    CLOUD --> NI["UpdateNiagaraSystems() : crée/destroie le système<br/>Niagara longue portée par position restante ; événement BP<br/>OnAllLocationsRemoved quand plus aucun pilier"]
```

- Le pilier est **destructible** (fracture) : une fois brisé, sa position passe dans `mRemovedWorldLocations` de la cloud — propriété **répliquée avec OnRep** — et l'effet longue portée correspondant disparaît pour tout le monde ; les dégâts cessent aussi.
- La `UFGDotComponent` inflige des dégâts continus aux acteurs qui restent dans le gaz : c'est le danger naturel du jeu, géré comme n'importe quel acteur du monde (significance pour les effets visuels/sonores).

### K.4 Arbres tombants (foliage destructible)

- Les arbres coupables portent une `FGFoliageDestructionData` : classe d'arbre tombant (`mFallingTreeClass`), VFX et audio associés.
- À la coupe, **`AFGFallingTree::SpawnFallingTree(...)`** crée un acteur temporaire qui **découpe le mesh de l'arbre en deux dynamic meshes** (racine + tronc) au point `SliceLocation` ("CutPivot"), avec capsules de collision et VFX *leaf splash* ; le setup est asynchrone (`SetupAsync`) puis des événements Blueprint `PreSetup / SetupTree / PostSetup`. Le tronc tombe pendant que la racine reste en place — l'arbre continue à vivre (repousse, §E.1) tout en donnant son bois.

---

## L. Narratif et événements (messages, bark, calendrier, cadeaux)

### L.1 Messages narratifs + bark — un système auto-contenu

`UFGMessage` (`Narrative/FGMessage.h`) est une **UPrimaryDataAsset autonome** : le message porte lui-même son déclenchement et ses conditions — il n'y a pas de système externe qui pointe vers les messages (choix assumé dans les commentaires du code pour faciliter le tweaking et l'ajout par mods).

| Champ | Rôle |
|---|---|
| `mTitle`, `mMessage` + `UAkAudioEvent mAudioEvent` | Texte affiché / voix off Wwise |
| `TArray<FMessageSubtitle> mSubtitles` | Sous-titres synchronisés (générés puis ajustés via l'outil de sync narratif) |
| `mTrigger : UFGAvailabilityDependency` (**Instanced**) | **Un seul** déclencheur, vérifié en temps réel ; rempli → tentative de lecture. Non rétroactif — d'où un trigger par message seulement |
| `TArray<UFGAvailabilityDependency> mConditions` | Conditions multiples, vérifiées **rétroactivement** (peuvent être déjà remplies) — ne déclenchent jamais à elles seules |
| `EMessageSharing mMessageSharing` + distance | Partage multijoueur : Always / Never / ShareOnProximity (distance 0 → défaut des settings) |
| `mCanBeQueued`, `mCanInterrupt`, `mPriority`, `mPlayInterruptMessage` | File de lecture : en file ou non, interruption, priorité (plus haute = vide la queue et joue direct), message d'interruption éventuel |
| `mTriggerDelay`, `mBlockedByCooldown`, `mCanBeRepeated` | Délai après le trigger ; bloqué par le cooldown global ; rejouable ou non |
| `TArray<UFGUnlock> mUnlocks` | Récompenses appliquées à la lecture (notamment l'intensité SAM) |
| `mBarkMessageType : UFGBarkMessageType` | Si message "bark" (réplique ambiante courte) : type avec **son propre cooldown** + option d'ignorer le cooldown global bark |
| `mOnboardingStep`, `mPhasePresentation` | Intégration onboarding / diaporama de phase |

Règles du système :

- **Cooldowns** (`UFGNarrativeSettings`, settings configurables) : `mMessageCooldown = 600 s` (un message déclenché pendant la fenêtre est sauté sauf s'il ignore le cooldown) et `mGlobalBarkMessageCooldown = 600 s` (fenêtre globale au-dessus de tous les types de bark). L'état — messages lus avec horodatage, temps du cooldown, cooldowns par type de bark (`mPlayedMessages`, `mBarkMessageTypeCooldowns`) — est tenu **par joueur** dans l'UI de jeu (`FGGameUI`). Les messages marqués *important* restent accessibles depuis le codex même si manqués.
- **Orchestration** : `AFGStorySubsystem` écoute les événements du monde (changement de phase de jeu, fin de partie, calendrier...) et appelle `TryPlayMessages(messages, instigatingPlayerState)` ; la lecture est routée vers l'UI qui affiche un widget audio message (`UFGAudioMessage`, classe configurable dans les settings UI).
- **Suppressions ciblées** : changements de phase et déverrouillages de recherche peuvent passer `bSuppressNarrativeMessages` (flag `EResearchFlags::SuppressNarrativeMessages`) — ex. actions admin.
- **Debug/tools** : `log lognarrative veryverbose`, cheats exec `ClearMessageCooldowns()`, `ClearBarkMessageCooldown(Type)`, `NarrationPlayMessage(asset)` ; option locale *No narrative messages* (`FGLocalSettings`); import en masse des tables Excel (TSV) créant/met à jour les assets de message.

### L.2 Événements saisonniers + calendrier de récompenses

```mermaid
flowchart TB
    subgraph Event["AFGEventSubsystem (actor-subsystem, sauvegardé + répliqué)"]
        EV["EEvents : Christmas / Birthday (anniversaire) /<br/>CSSBirthday / FirstOfApril<br/>+ FFGEventData par événement (dates min-max ;<br/>FSimpleDate = jour/mois/offset d'année)"]
        POP["BeginPlay → PopulateCurrentEvents() : compare à la date du serveur<br/>→ mCurrentEvents RÉPLIQUÉ + OnBeginEvent(event)<br/>(native + BlueprintImplementable)"]
    end
    CAL["AFGBuildableCalendar (buildable près du trading post ;<br/>mCalendar répliqué sur le post avec OnRep_Calendar,<br/>visibilité minigame+calendrier gérée par le post)"]
    RW["UFGCalendarRewards (data asset)<br/>GetSlotUnlocks / GetSecondarySlotUnlocks / GetRandomUnlocks<br/>(unlocks Instanced, indexés par jour)"]
    DATA["FCalendarData sauvegardé PAR CALENDRIER :<br/>{ InventoryStacks ; OpenedSlotsInCalendar ;<br/>InventoryIndexToRandomRewardIndexMapping }<br/>+ FPlayerStateSetWrapper : quels joueurs ont ouvert"]

    EV --> POP
    CAL --> RW
    CAL --> DATA
```

- **Un slot par jour** : `CanOpenCalendarSlot(event, dayNumber)` — n'importe quel joueur du serveur peut ouvrir un slot, une seule fois ; la première ouverture émet `mOnCalendarOpenedByPlayer(player, calendar, firstTime)`, et la récompense (fixe ou **aléatoire**, tirage mémorisé dans le mapping sauvegardé) émet `mOnCalendarSlotUnlocked(slot, randomUnlock, unlock)` — les deux délégations `BlueprintAssignable` alimentent l'UI et le narratif.
- La progression est sauvegardée **par classe de calendrier** (`TMap<TSubclassOf<UFGCalendarRewards>, FCalendarData>`, depuis 2021 ; un map legacy 2020 subsiste) + les joueurs qui ont ouvert chaque calendrier — donc plusieurs calendriers successifs peuvent coexister dans une sauvegarde.
- Le contenu du jeu peut dépendre du calendrier via les dépendances de disponibilité `UFGCalendarOpenedDependency` / `UFGCalendarSlotUnlockedDependency` (§E.4).

### L.3 Pluie de cadeaux (gift rain)

Pendant un événement actif, le **serveur** active un spawner par événement (`mEventGiftSpawnerClasses`, map `mActiveGiftRainSpawners`) :

- `AFGGiftRainSpawner` fait tomber périodiquement des **`AFGFallingGiftBundle`** (acteurs sauvegardés + significatifs) d'une altitude de spawn configurable et ajustée dans le temps ; au sol, ils restent ramassables.
- Chaque bundle a tiré une récompense aléatoire pondérée : `FFGRandomGiftReward { items à donner ; unlocks ; SelectionChanceWeight }` (`SelectNewRandomReward()`, poids ≤ 0 = jamais sélectionné).
- Le ramassage passe par l'**interface d'interaction standard** du jeu (§F) : le bundle implémente `IFGUseableInterface` en entier (UpdateUseState, `OnUse_Implementation`, look-at description...) — exactement le même pipeline que pour utiliser une machine.

### L.4 Tests des événements

`UFGEventDeveloperSettings` (settings éditeur par projet/utilisateur) : `mDisableEvents`, et surtout **forcer un événement** (`ShouldOverwriteEvent()` / `GetCurrentOverwrittenEvent()`) — indispensable pour tester calendrier + pluie de cadeaux en dehors des dates réelles.

---

## M. Online : sessions, permissions, télémétrie, identité

### M.1 Réglages de session (côté hôte)

`UFGSessionSettings` (`Online/FGSessionSettings.h`, **GameInstanceSubsystem**, persistée dans *GameUserSettings*) gère les **définitions de session** et leurs **profils** :

- Modèles MVVM `UFGSessionSettingsModel` / `UFGSessionDefinitionOptionModel` : distinction nette entre définition **active** (celle qui héberge la session courante, fixée au chargement d'une carte), **courante** (dernier choix appliqué) et **en attente** ; `RequiresSessionRestart()` quand le changement ne s'applique qu'à la prochaine session. Application via `ApplySettingsModel(model)` depuis l'UI de réglages in-game (§F).
- Persistance : nom de définition par défaut, profil courant, dernier profil utilisé par définition (`mLastUsedProfilePerSessionDefinition`), et **autorisation cross-play mémorisée par définition**.
- Sessions locales (sans plateforme) : `MakeSessionCreationSettings(Host, SessionName, MapAssetName, CreateNewGameParameters)` construit les paramètres de création.

### M.2 Permissions plateforme (Xbox GDK / PS5)

`UFGPlatformPermissionSubsystem` (**subsystem par LocalPlayer**) — le jeu n'impose rien lui-même : il **demande** à la plateforme via l'interface online (`UOnlinePrivilegeObserver`, `IPrivileges`, adaptateur AuthOSS sur Xbox ; contexte créé par plateforme dans `UPermissionContext`). Le résultat est typé `EPrivilegeCheckResult { NoPrivilege, InvalidResult, HasPrivilege, Pending }` — la réponse peut être **en attente** (requête asynchrone).

| Question posée à la plateforme | Usage dans le jeu |
|---|---|
| Communication texte (globale ou **par utilisateur**, ex. dernier éditeur d'un UGC) | Filtrer/afficher noms et textes selon les réglages de communication du joueur distant |
| Cross-play | Offres et entrées de session cross-plateforme |
| Création / visualisation de contenu UGC | Factories partagées, plans publics |
| Voir le profil (en ligne ou hors ligne via `FCachedPlayerInfo`) | Affichage des profils et permissions par joueur |

Vérification premium asynchrone : `PollPremiumPrivilege(delegate)` ; délégué `OnPermissionUpdated` broadcastable une fois les permissions rafraîchies.

### M.3 Télémétrie

- **Consentement** : réglage persistant `UFGTelemetrySettingsSaveGame` (load-or-create, sauvegardé via le saver de settings alternatives) ; réponse du joueur via `OnTelemetryConsentAnswered(allow)`.
- **Session de télémétrie** : `UTelemetrySession` détenue par l'`AFGGameInstance`, identifiée par un GUID joueur (`GetTelemetryPlayerIdAsString`) — état matériel (`SubmitHardwareTelemetry`), télémétrie d'entrées démarrée/arrêtée par type de périphérique, états de gameplay ajoutés/retraités par le GameMode et le GameState.
- **Événements envoyés** : session démarrée/terminée, durée de jeu (timer périodique dans `AFGGameState`), joueur joint/quitté la partie (`FGGameMode`), recherche terminée (`SubmitResearchCompletedTelemetry`), déverrouillage de schematic / milestone (`FGSchematicManager`, avec flag `BlockTelemetry` par opération ; flags voisins : `Force`, `SuppressNarrativeMessages`), coupons de sink de ressources créés pour la première fois, ramassage d'items marqués `mSendTelemetryOnPickup`.

### M.4 Identité des clients et cache joueurs

- **`FClientIdentityInfo`** : identité d'un client dans une session = ID offline + compte(s) par service plateforme (+ noms de compte en fallback, non sérialisés, si l'authentification échoue — ex. pas d'internet). Fonctions statiques match/merge/subtraction ; sérialisation custom (saves + URL de session via la clé `URLKey`). Sert notamment à la **possession des pawns** : si le matching par account ID échoue, repli automatique sur les noms.
- **`FCachedPlayerInfo` / `FCachedPlayerPlatformInfo`** : cache sauvegardé des profils vus (nom, avatar, net IDs par plateforme + dernière plateforme vue) — permet d'afficher et de raisonner (permissions) sur des joueurs hors ligne dans une partie.

### M.5 Règles de jeu de session

`AFGGameRulesSubsystem` (actor-subsystem sauvegardé + **RCO** `UFGGameRulesRemoteCallObject`) : les modes de jeu à l'échelle de la session — `NoPower`, `NoUnlockCost`, `NoFuelCost`, recettes alternatives instantanées, déblocage total des schematics milestones / resource sink / recherche, désactivation des arachnides, forçage d'une phase de jeu. Chaque règle a son RPC Server (commandes admin) : c'est le point d'accès canonique pour modifier les règles d'une partie en cours.

---

## N. Réplication : graphe d'acteurs et propriétés conditionnelles

### N.1 `UFGReplicationGraph` — routage des acteurs par classe

Le jeu fournit son propre graphe de réplication (sous-classe du moteur, `UCLASS(Transient, config=Engine)`) : chaque acteur répliqué est **routé vers un nœud** selon la *class rep policy* de sa classe (table `TClassMap<EClassRepPolicy>`). Une classe non enregistrée est supposée `ConditionallyRelevant` "par défaut, ce qui suffit dans beaucoup de cas" ; les mods/classes custom s'ajoutent via **`UFGReplicationGraph::RegisterCustomClassRepPolicy(SoftClass, Policy)`** (map statique).

| Politique (`EClassRepPolicy`) | Nœud / comportement |
|---|---|
| `CRP_NotRouted` | Acteurs cas particuliers gérés par des nœuds dédiés (ex. PlayerStates) |
| `CRP_RelevantAllConnections` | Nœud *always relevant* — ou, pour les acteurs de **niveaux streamés**, une liste dédiée par niveau (`mAlwaysRelevantStreamingLevelActors`) |
| `CRP_ConditionalRelevant` | Nœud conditionnel : l'acteur répond lui-même à `IsNetRelevantFor()` ; c'est la politique supposée si aucune n'est enregistrée |
| `CRP_PlayerStateFrequencyLimiter` | Nœud PlayerState : tous les PlayerStates sont suivis mais **retournés au driver 1 par frame** (`TargetActorsPerFrame = 1`, en cycle) — sauf forçage explicite via délégation (`BindForceNetUpdateDelegate` / `ForceNetUpdateEvent`) |
| `CRP_Spatialize_Static` | Grille spatiale 2D : acteur immobile, pas de mise à jour par frame une fois initialisé |
| `CRP_Spatialize_Dynamic` | Grille spatiale 2D : acteurs qui bougent souvent, mis à jour une fois par frame |
| `CRP_Spatialize_Dormancy` | Grille spatiale avec dormance : statique tant que dormant, dynamique quand flushé (acteurs "qui bougent en étant non dormants") |
| `CRP_Spatialize_Prioritized_Dynamic` | Deuxième grille **prioritaire** (pawns/personnages) utilisant la position + l'orientation de chaque connexion pour prioriser les acteurs |

Réglages et mécanismes complémentaires :

- Grilles : taille de cellule 50 000 u (500 m ; était 100 000), biais spatial initial auto-réinitialisé si un acteur apparaît hors zone ; les acteurs dynamiques spatialisés sont répartis sur **4 buckets de fréquence** (`mDynamicActorFrequencyBuckets`) *avant* le `NetUpdateFrequency` individuel — réduction effective de la cadence de réplication.
- Le nœud always-relevant embarque un **nœud de dormance** : les acteurs peuvent passer en dormance tout en restant dans la liste, puis être flushés à la demande (`UFGReplicationGraphNode_AlwaysRelevantWithDormancy`).
- Le rebuild spatial peut être désactivé pendant le streaming de niveau (corrige un crash) ; les acteurs censés ne répliquer que vers leur connexion propriétaire mais spawnés sans connexion sont mis en attente (`mActorsWithoutNetConnection`).
- Debug : catégories `LogFactoryReplicationGraph` / `LogConveyorFrequencyNodes`, cvar `Net.RepGraph.CellCounts`, `GetGridCullDistance_Debug(actor)`.

### N.2 Dépendances de réplication entre acteurs

Le graphe maintient des dépendances du type "B est toujours envoyé aux connexions qui ont A" :

- **Trains** : l'acteur de réplication du train (`AFGTrainReplicationActor`) + les wagons du consist (§J) — ajout/retirés via `OnTrainReplicationActorAdded/Removed`.
- **Ascenseurs** : les plateaux/stops sont liés à leur ascenseur propriétaire à l'ajout/retrait.
- **Locomotive possédée** : dépendance entre la locomotive et le contrôleur joueur au possession / unpossess.
- **Équipement du joueur ↔ pawn** (`OnCharacterPlayerEquip/Unequip`), avec `mPersistentDependencyClasses` pour les équipements dont la dépendance doit survivre à l'inventaire ; proxy de ramassage de foliage spawné par joueur.
- **Changement de pawn contrôlé** (monte/déscente en véhicule) : re-câblage des dépendances du contrôleur.

### N.3 Réplication conditionnelle **par propriété et par connexion**

Deuxième couche, indépendante du graphe : `IFGConditionalReplicationInterface` + `FFGConditionalPropertyReplicator` (`Replication/`).

```mermaid
flowchart TB
    subgraph Classe["Côté classe (une fois sur le CDO)"]
        R["GetConditionalReplicatedProps(out)<br/>macros FG_DOREPCONDITIONAL(Class, Prop) et<br/>FG_DOREPCONDITIONAL_WITH_NOTIFY(Class, Prop, OnRepX)<br/>équivalent de DOREPLIFETIME ; la prop n'est PAS marquée Replicated,<br/>elle porte les métadonnées FGReplicated / FGReplicatedUsing"]
    end
    subgraph Serveur["Côté serveur (par acteur)"]
        S["UPROPERTY(Replicated)<br/>FFGConditionalPropertyReplicator unique<br/>(initialisé dans le constructeur)"]
        RELEV{"IsPropertyRelevantForConnection(connexion, prop) ?<br/>— demandé à l'acteur pour chaque connexion,<br/>uniquement quand le cache est invalidé"}
        MASK["Masque de propriétés pertinentes PAR CONNEXION<br/>(FFGConditionalPropertyReplicatorDeltaState)<br/>InvalidateRelevantPropertiesCache() force la recomputation ;<br/>MarkPropertyDirty(nom) force le renvoi"]
    end
    subgraph Delta["Sérialisation delta par connexion"]
        CH["Changelist par propriété : on n'envoie que ce qui a changé<br/>pour cette connexion ; types supportés : POD / NetSerializeItem /<br/>Struct / DeltaStruct (sérialiseur custom) / CustomSerializer /<br/>PlainOldDataArray / ComplexArray"]
    end
    R --> S
    RELEV --> MASK --> CH
```

- **Cas d'usage typique** (commentaire du code) : ne répliquer des données qu'aux connexions qui en ont besoin — ex. les détails d'une machine uniquement chez le joueur qui a l'UI ouverte — économie de bande passante et de coût avec beaucoup d'acteurs répliqués.
- **Exemples dans le jeu** (implémenteurs de `GetConditionalReplicatedProps`) : `FGCircuit` / `UFGPowerCircuit` (stats 1 Hz du circuit, §D.5), `AFGBuildableFactory` et ses dérivées (générateurs, manufacturers, stockage, extracteurs...), **`UFGInventoryComponent`** (§C — l'inventaire en bloc mais uniquement vers les connexions intéressées), caisses (`FGCrate`), pawns pilotables (`AFGDriveablePawn`, §J), drop pods (`FGDropPod`), moniteurs de convoyeur, spawn/sinks de cheat.
- Le replicator expose un délégué `OnInvalidateRelevantPropertiesCache()` pour **enchaîner les invalidations** entre objets dont la pertinence dépend l'un de l'autre.

### N.4 Acteurs statiques répliqués

`AFGStaticReplicatedActor` : base commune aux acteurs qui ne bougent plus après création (nuages de gaz, §K.3...) — permet une règle de graphe unique au lieu d'une règle par classe.

---

## O. Économie et trading post (resource sink, coupons)

Deux buildables (`AFGBuildableResourceSink` / `AFGBuildableResourceSinkShop`, tous deux des `AFGBuildableFactory` §D) autour d'un subsystem :

```mermaid
flowchart LR
    subgraph Monde["Bâtiments"]
        SINK["AFGBuildableResourceSink<br/>(AFGBuildableFactory)<br/>reçoit des items → points"]
        SHOP["AFGBuildableResourceSinkShop<br/>(AFGBuildableFactory)<br/>vends des schematics contre coupons"]
    end
    subgraph SUB["AFGResourceSinkSubsystem (actor-subsystem, sauvegardé + répliqué ;<br/>référence tenue par AFGGameState)"]
        Q["Files thread-safe MPSC alimentées pendant le factory tick<br/>(AddPoints_ThreadSafe : uniquement items jetables valant ≥ 1 point)"]
        LVL["Niveaux de points par track (table FResourceSinkRewardLevelsData :<br/>RequiredPoints + NumRepeats, puis delta d'overflow après le dernier niveau)<br/>→ CalculateLevel() imprime des coupons<br/>(item UFGResourceSinkCreditDescriptor)"]
        HIST["Historique de points par intervalle (SaveGame + Répliqué) pour l'UI ;<br/>télémétrie à la 1re création de coupon"]
    end
    SINK --> Q
    Q --> LVL
    LVL --> COUPON["Coupons dans l'inventaire du joueur"]
    SHOP --> BUY["PurchaseResourceSinkSchematics(inventory, schematics)<br/>coût = nb de coupons ; type de schematic EST_ResourceSink<br/>(achat par joueur ou session-wide)"]
    COUPON --> BUY
```

- **Points par item** : tables de données `FResourceSinkPointsData { ItemClass, Points }` (ou override sur le descripteur), avec **2 tracks distincts : Default / Exploration** ; les réglages (`UFGResourceSinkSettings`, DeveloperSettings) pointent les tables par track (+ variantes exploration), le max de points par item, la formule de calcul des points et le nombre de niveaux.
- **Récompenses à première fois** : jeter certains items pour la 1re fois peut donner un schematic / déclencher un message (`mSunkenItemsWithCustomReward`, `TriggerCustomReward`) ; les items non jetables sont tracés avec délégat d'échec.
- Admin/debug : cheat `GiveResourceSinkCoupons(n)`, règle de jeu `UnlockAllResourceSinkSchematics`.

---

## P. Monde vivant : temps de jeu, météo dynamique, radiation, scanner

### P.1 Temps de jeu — `AFGTimeOfDaySubsystem`

Le temps est **autorité serveur**, sauvegardé et répliqué :

- `mDaySeconds` (**SaveGame**) + `mReplicatedDaySeconds` (avec OnRep) ; les clients se resynchronisent périodiquement (`mSyncronizeTimeOfDayInterval`) et corrigent localement via un delta (`GetAdjustedDaySeconds`).
- Paramètres **répliqués** : durée du jour / de la nuit en minutes, heures de début de chacun, multiplicateur de vitesse (`SetTimeSpeedMultiplier`, friend de `UFGCheatManager`).
- Getters utiles : heure normalisée 0→1, heures du jour, `IsDay/IsNight`, pourcentages jour/nuit (les courbes des biomes §K.1 sont évaluées sur cette horloge).
- **Délégats `FNewDayDelegate(newDayNr)` et `FDayStateDelegate(isDayTime)`** : c'est ce qui pilote le tir de météo ci-dessous, les cycles liés aux journées (calendrier §L.2) et toute logique « à minuit ».
- Bonus : « jours depuis la dernière mort » répliqué + délégat ; hooks de prévisualisation éditeur intégrés.

### P.2 Météo dynamique — le sky sphere est le propriétaire

- `AFGSkySphere` porte un **preset météo** (`UFGWeatherPresetDataAsset`, sauvegardé pour reprendre au chargement) : liste d'entrées `FWeatherChance { nom, probabilité, classe AFGWeatherReaction, délai de démarrage en jours, durée (défaut 120–300 min), réactions interdites juste après }` + une entrée de repli.
- À chaque **nouvelle journée** (§P.1) : `RollNewWeatherState(réactionCourante, preset, numéroDeJour, outDurée)` tire l'état suivant selon les probabilités ; si aucun tir ne passe → fallback. `ForceSetWeather(classe)` permet de forcer (événements, debug).
- Une réaction est un **Info-acteur** (`AFGWeatherReaction`) avec machine à états **répliquée** `EWeatherInterpState { Undefined, Begin, Active, Ending }` : transitions pilotées par le serveur (`ServerBegin/FinishedEnter/EndWeatherState`) et événements Blueprint paramétrés par pourcentage de transition (intensité progressive) — ex. pluie Niagara via `UpdateRainEffects(systeme, intensité)` + acteur d'occlusion `FGRainOcclusionActor`.
- Le C++ fournit le tir probabiliste, la persistance, la réplication et les transitions graduées ; les effets concrets vivent dans les Blueprints des réactions.

### P.3 Radiation — le pilier nucléaire

`AFGRadioactivitySubsystem` (actor-subsystem tické côté serveur) :

- Chaque objet peut porter une **source** (`FRadioactiveSource`) avec des **émetteurs** `{ UID optionnel, ItemDecay par seconde et par item, ItemAmount, position locale }`. Ajout via `SetEmitter(owner, root, pos, itemClass ou decay brut, ...)` ; versions `_Threadsafe` (files MPSC) pour être appelé depuis le factory tick.
- L'intensité est calculée par `calculateIntensity(itemAmount, itemDecay, distance, falloff)` : seuil minimum (~0.0001), atténuation par distance (~0.08) et distance minimale à la source (évite l'auto-dommagement via l'inventaire). Les réglages vivent dans `FGRadiationSettings` ; le dommage passe par un **type de dégât dédié** vers les récepteurs (`IFGRadiationInterface`, acteurs radioactifs).
- Affichage debug intégré (`DisplayDebug`) — indispensable pour calibrer une usine nucléaire.

### P.4 Scanner — l'exploration en données cuitées

`AFGScannableSubsystem` + génération **à la cuisson** du niveau :

- `AFGWorldScannableDataGenerator` (conscient World Partition via les actor descs) pré-calcul : pickups d'items du monde, drop pods / crash sites (avec GUID), spawners de créatures — avec la **classe de créature** de chaque spawner (le scanner révèle ce qui vit là sans tuer).
- Le sous-système suit l'état au fil de la partie : GUIDs des pickups détruits et des crash sites pillés (**SaveGame**) ; les tours radar (`AFGBuildableRadarTower`) s'enregistrent pour afficher les pings.

### P.5 World events — événements déclenchables dans le monde

À distinguer des **événements saisonniers** (§L) : l'`AFGWorldEventSubsystem` (actor-subsystem) gère les acteurs d'événement posés dans le niveau (`AFGWorldEventActor` + comportements `FGWorldEventBehavior`) — liste **répliquée**. Un timer déclenche un **événement aléatoire** à intervalles aléatoires (`FFloatInterval mWorldEventInterval`, avec limite du nombre d'événements actifs) quand les événements automatiques sont autorisés ; délégats BlueprintAssignable *triggered / reset / finished* émis sur serveur **et** client, plus un cvar de debug. C'est le point d'accès standard pour brancher des phénomènes locaux dans un niveau (ou un mod).

---

## Q. Architecture performance (significance, representation, buildables légères)

### Q.1 Significance — l'octree qui règle tout

- **Côté client** : `UFGSignificanceManager` sous-classe de `USignificanceManagerAccelerated` du moteur ; octree (`TOctree2`, max 16 éléments/feuille, profondeur ≤ 20) des objets éligibles. Un objet devient *signifiant* dans le viewport d'un joueur → `Gained/LostSignificance_Implementation` pilotent VFX, sons, IA, cadence de tick (§D.2) et pertinence réseau (`FGNetSignificanceInterface`).
- **Côté serveur** : `UFGServerSideSignificanceSubsystem` (subsystem monde tickable) maintient sa propre octree + l'ensemble des objets significatifs, les positions par pawn, et un flag *dirty* qui force le recalcul complet quand de nouveaux objets apparaissent ; `ManuallyMarkObjectSignificant(obj)` pour forcer. Même logique de distance sans viewport — utile au serveur pour IA/comportements/pertinence.

### Q.2 Representation — les doublons légers côté client

`FGActorRepresentationManager` + 10 classes `*Representation` : personnage joueur, drone, marqueurs de carte, pings, tours radar, nœuds de ressources, trains, stations d'amarrage, indicateurs d'alerte, véhicules à roues. Loin du joueur, l'acteur complet est remplacé par une **représentation** (icône/marqueur) — le client ne simule plus que le minimum nécessaire.

### Q.3 Buildables légères — des bâtiments sans acteur

`FGLightweightBuildableSubsystem` (~900 lignes d'en-tête) : les bâtiments simples sont stockés comme **données**, pas comme acteurs :

- `FRuntimeBuildableInstanceData { Transform, CustomizationData, BuiltWithRecipe, BlueprintProxy (ObjectReferenceDisc pour la sauvegarde), TypeSpecificData (FFGDynamicStruct) }` — le tout **sauvegardé** ; rendu en meshes instanciées (max d'instances par composant configurable).
- Quand un joueur s'approche (`FInstanceConverterInstigator` + rayon d'influence), une instance réelle est **spawnée depuis un pool** (`FLightweightBuildablePool`, acteurs réutilisés garés à -100 000 u) pour l'interaction, puis rendue au pool.
- Réplication dédiée : `FGLightweightBuildableReplicationComponent` + items de réplication (transform, customization, données type-spécifique, auteur du bâtiment) — même philosophie que les bacs d'items en vol des convoyeurs (§D.3).

### Q.4 World Partition / content bundles

`FGWorldPartitionContentBundle(Subsystem)` + hash spatial runtime : le monde est streamé par **bundles de contenu** (actor descs, plutôt que du level streaming classique). C'est sur ce socle que reposent les sauvegardes « par niveau » (§B.2), la cuisson des données scannées (§P.4) et l'invalidation du rebuild spatial pendant le streaming (§N.1).

---

## R. Spec format de sauvegarde et plans d'usine (blueprints)

### R.1 Contenu binaire d'un `.sav` (complète §B.2)

Par niveau streamé, après l'en-tête : une **table de contenu** dont chaque entrée est un `FObjectBaseSaveHeader` / `FObjectSaveHeader { ClassName ; FObjectReferenceDisc Reference ; ObjectFlags }` (+ chemin de l'outer pour les objets non-acteurs). Le chargement recrée donc les objets par classe + référence, dans l'ordre topologique des dépendances (§B.2) ; les données transitent ensuite par les archives 64 bits (`FGArchives64`, `SaveCollectorArchive`), et les références entre acteurs se résolvent via les disques de référence (+ archive d'index dédiée). La liste des **acteurs détruits** complète le tableau : on sait ce qui a existé sans être re-créé.

### R.2 Versioning et migrations — l'historique est dans le code

`FFactoryGameCustomVersion` (enum piloté par GUID, `Before...=0 → LatestVersion`) documente **chaque brisure de format** depuis 2017 : pickup→stack, refactor du système d'unlocks et des catégories de schematics (2019), dépendances de recherche → `UFGAvailabilityDependency` (2020), déplacement BuildDescriptor→ItemDescriptor (2021-08), **support des sous-niveaux en sauvegarde** (`CachedSaveActors`, 2021-12 puis retrait 2022-12), renommages brouillard/biomes et fin des courbes cycliques (2023-01), positions ferroviaires toujours sérialisées (2023-07)… À côté : `SaveCustomVersion.h` (versions du format de save proprement dit), `FWPSaveDataMigrationContext` + `FGMigratedActorsList` + `FGMigrationSettings` (migrations d'acteurs World Partition au chargement), et `SaveErrors` pour la validation. Pour un mod qui lit/écrit des saves : c'est LA table de bord.

### R.3 Plans d'usine (« factory blueprints ») au runtime

- `UFGBlueprintSubsystem` + **RCO dédié** (`UFGBlueprintRemoteCallObject`) : les plans sont des fichiers (`.sbp` / `.sbpcfg`, §B.2) indexés par un manifeste `{ nom, hash }`. RPC complets : enregistrement des catégories/plans, `Server_RequestFileData(fichier)` → transfert de l'archive au client (`Client_RespondFileFailure` si introuvable), et sauvegarde depuis le buildable **designer** (`AFGBuildableBlueprintDesigner`) via `Server_SaveBlueprintInDesigner(...)`.
- Les instances légères (§Q.3) s'intègrent aux plans : le proxy de blueprint porte une référence d'objet sérialisable pour les instanciés.
- À ne pas confondre avec l'**interface presse-papiers** (`IFGFactoryClipboardInterface` + `UFGFactoryClipboardSettings`) : copier/coller des **réglages** (customization…) entre objets via le contrôleur du joueur — c'est un « clipboard de settings », pas les plans.

---

## S. Parcours joueur : onboarding, fin de partie, social

### S.1 Les premières minutes

- Crash site au spawn (`AFGCrashSiteBaseActor` / débris) + pod de départ ; `UFGDropPodSubsystem` gère les **pools de refund de démantèlement** par classe d'acteur de crash site — gardés en mémoire pour éviter tout hitch pendant le streaming des crash sites.
- Les drop pods du monde (`AFGDropPod`, §N.3) sont pillables et suivis au scanner (§P.4).

### S.2 Onboarding — étapes en data assets

`UFGOnboardingStep` (PrimaryDataAsset) : titre, objectifs (+ variantes manette), indices ; un **priorité** fixe l'ordre global (index assigné par `AFGTutorialIntroManager` à l'init), des portes d'entrée pour désactiver certaines entrées pendant l'étape, et un flag d'exclusion du processus. Le réglage local « No narrative messages » et les flags de suppression (§L.1) s'y raccordent ; `FGOnboardingSettings` paramètre le tout.

### S.3 Fin de partie — Project Assembly

`AFGProjectAssembly` (acteur sauvegardé, attaché à l'ascenseur spatial `AFGBuildableSpaceElevator`, référence sauvegardée) :

- Quand la **dernière phase de jeu** est atteinte (`OnGamePhaseChangedInternal`), l'assemblage se met en route vers sa cible (position répliquée + flag `mIsMovingToTarget` avec OnRep) à 6000 u/s jusqu'à ~2 350 000 u d'altitude.
- La séquence de lancement (`IsPlayingLaunchSequence`) pilote l'outro ; le phase manager émet `FOnGameCompleted(bSuppressNarrativeMessages)` et les valeurs de la séquence sont broadcastées (`FOnProjectAssemblyLaunchSequenceValuesUpdated`).

### S.4 Social — chat, ADA, emotes

- `AFGChatManager` (actor-subsystem) : messages `{ texte ; type Player / System / **Ada** / Custom ; émetteur + couleur ; horodatage serveur pour le tri }` — l'assistant IA « Ada » est un type de message à part entière. Le filtre de profanité a son fallback local (`FGFallbackProfanityFilter`).
- Les emotes sont des raccourcis comme les hotkeys (§C : `FGEmoteShortcut`) — pas de système séparé.

---

*Document généré le 2026-12-05, complété le 2026-12-06 (sections J→S) d'après une analyse statique du dépôt `SatisfactoryModLoader-master`
(Source/FactoryGame : ~1037 en-têtes ; Mods/SML ; Mods/ProjetFusion). Chemins relatifs à la racine du dépôt.*
