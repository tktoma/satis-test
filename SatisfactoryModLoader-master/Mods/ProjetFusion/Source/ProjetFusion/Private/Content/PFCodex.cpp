#include "Content/PFCodex.h"
#include "Content/PFContentBase.h"
#include "Content/PFContent.h"
#include "Buildables/FGBuildable.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "Narrative/FGMessage.h"
#include "UI/Message/FGAudioMessage.h"
#include "UI/Message/FGMessageSender.h"
#include "FGStorySubsystem.h"
#include "FGPlayerController.h"
#include "Containers/Ticker.h"
#include "UObject/UObjectIterator.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	TArray<UFGMessage*>& Messages()
	{
		static TArray<UFGMessage*> List;
		return List;
	}

	/** Remarques jouées par le mod lui-même : pas dans le codex, peuvent revenir. */
	TArray<UFGMessage*>& Jokes()
	{
		static TArray<UFGMessage*> List;
		return List;
	}

	UFGMessage* NewMessage(const TCHAR* Name, const FText& Title, const FText& Text, bool bCodex = true)
	{
		// Nom et propriétaire fixes : la sauvegarde retrouve le message par son chemin (messages déjà joués).
		UObject* Outer = GetMutableDefault<UPFSchematic_Thermodynamique>();
		UFGMessage* Message = NewObject<UFGMessage>(Outer, FName(Name));
		PFKeepAlive(Message);
		Message->mTitle = Title;
		Message->mMessage = Text;
		Message->mMessageSharing = EMessageSharing::EMS_AlwaysShare;
		Message->mCanBeQueued = true;
		Message->mPriority = 1.f;
		Message->mTriggerDelay = 2.f;
		static UClass* Ada = LoadClass<UObject>(nullptr, TEXT("/Game/FactoryGame/Interface/UI/Message/Sender/Sender_ADA.Sender_ADA_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Ada);
		// Fenêtre d'ADA (2026-12-12 : rectangle noir vide qui disparaît aussitôt). Sans voix, la durée d'un sous-titre
		// vient de l'écart avec le sous-titre suivant ; le dernier dure la longueur de l'audio, soit 0. Donc :
		// une ligne courte par sous-titre (le texte entier ne tient pas dans la fenêtre), des horodatages espacés
		// selon la longueur de la ligne, et un dernier sous-titre vide qui ferme la fenêtre.
		// Le texte complet reste dans mMessage (codex).
		TArray<FString> Lines;
		Text.ToString().ParseIntoArrayLines(Lines, true);
		float At = 0.f;
		for (const FString& Raw : Lines)
		{
			const FString Line = Raw.TrimStartAndEnd();
			if (Line.IsEmpty()) { continue; }
			Message->mSubtitles.Add(FMessageSubtitle(FText::FromString(Line), TSubclassOf<UFGMessageSender>(Ada), At, nullptr));
			At += FMath::Clamp(2.f + Line.Len() / 14.f, PFBalance::CodexMinLineSeconds, PFBalance::CodexMaxLineSeconds);
		}
		Message->mSubtitles.Add(FMessageSubtitle(FText::GetEmpty(), TSubclassOf<UFGMessageSender>(Ada), At, nullptr));
		(bCodex ? Messages() : Jokes()).Add(Message);
		return Message;
	}

	/** Message joué à l'achat d'un jalon. */
	void AddMessage(const TCHAR* Name, TSubclassOf<UFGSchematic> Schematic, const FText& Title, const FText& Text)
	{
		UFGMessage* Message = NewMessage(Name, Title, Text);
		UPFSchematicPurchasedDependency* Trigger = NewObject<UPFSchematicPurchasedDependency>(Message);
		Trigger->PFSetSchematics({ Schematic });
		Message->mTrigger = Trigger;
	}

	/** Message joué à la livraison d'une phase de l'ascenseur (24/12), avec le même déclencheur que ceux du jeu. */
	void AddPhaseMessage(const TCHAR* Name, EGamePhase Phase, float Delay, const FText& Title, const FText& Text)
	{
		UFGMessage* Message = NewMessage(Name, Title, Text);
		UPFGamePhaseDependency* Trigger = NewObject<UPFGamePhaseDependency>(Message);
		Trigger->PFSetPhase(Phase);
		Message->mTrigger = Trigger;
		Message->mTriggerDelay = Delay;
	}

	/** Message joué à la construction du premier exemplaire d'un bâtiment du mod (2026-12-11). */
	void AddBuiltMessage(const TCHAR* Name, const TCHAR* AssetName, const FText& Title, const FText& Text)
	{
		UClass* Building = TSoftClassPtr<AFGBuildable>(FSoftObjectPath(FPFContent::BuildPath(AssetName))).LoadSynchronous();
		if (!Building)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Codex : Blueprint Build_%s introuvable, message %s ignoré"), AssetName, Name);
			return;
		}
		PFKeepAlive(Building);
		UFGMessage* Message = NewMessage(Name, Title, Text);
		UPFActorsBuiltDependency* Trigger = NewObject<UPFActorsBuiltDependency>(Message);
		Trigger->PFSetActor(Building);
		Message->mTrigger = Trigger;
	}
}

namespace
{
	/**
	 * Fenêtre d'ADA (17/12, tktoma : « le message s'affiche mais ne disparaît pas tout seul à la fin du défilement ») :
	 * sans voix, la fenêtre du jeu attend la fin d'un son qui n'existe pas. On la ferme nous-mêmes (FinishPlayback du jeu,
	 * comme à la fin d'un message parlé) quand son dernier sous-titre est passé, plus une marge. Temps du jeu : rien ne
	 * se ferme pendant une pause.
	 */
	bool TickMessageWindows(float)
	{
		static TMap<TWeakObjectPtr<UFGAudioMessage>, double> Opened;
		static TSet<TWeakObjectPtr<UFGAudioMessage>> Closed;
		for (auto It = Opened.CreateIterator(); It; ++It) { if (!It->Key.IsValid()) { It.RemoveCurrent(); } }
		for (auto It = Closed.CreateIterator(); It; ++It) { if (!It->IsValid()) { It.RemoveCurrent(); } }
		for (TObjectIterator<UFGAudioMessage> It; It; ++It)
		{
			UFGAudioMessage* Window = *It;
			if (!IsValid(Window) || Window->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || Closed.Contains(Window)) { continue; }
			UFGMessage* Message = Window->GetMessage();
			const UWorld* World = Window->GetWorld();
			if (!Message || !World || !World->IsGameWorld() || !(Messages().Contains(Message) || Jokes().Contains(Message)) || Message->mSubtitles.IsEmpty()) { continue; }
			const double Now = World->GetTimeSeconds();
			const double* Start = Opened.Find(Window);
			if (!Start) { Opened.Add(Window, Now); continue; }
			if (Now - *Start < Message->mSubtitles.Last().TimeStamp + PFBalance::CodexCloseMargin) { continue; }
			Closed.Add(Window);
			Opened.Remove(Window);
			UE_LOG(LogProjetFusion, Display, TEXT("Codex : fenêtre d'ADA « %s » fermée à la fin de ses sous-titres"), *Message->mTitle.ToString());
			Window->FinishPlayback();
		}
		return true;
	}
}

void PFCodex::CreateMessages()
{
	if (Messages().Num() > 0) { return; }
	static FTSTicker::FDelegateHandle WindowTicker;
	if (!WindowTicker.IsValid()) { WindowTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&TickMessageWindows), 0.5f); }

	// Message de la chaleur : au premier jalon de refroidissement (palier 3 depuis le 2026-12-12). Même nom : déjà joué = pas rejoué.
	AddMessage(TEXT("PFCodex_Chaleur"), UPFSchematic_Refroidissement::StaticClass(),
		LOCTEXT("Codex_Chaleur", "Projet Fusion : la chaleur"),
		LOCTEXT("Codex_Chaleur_T", "Pionnier, vos machines chauffent désormais quand vous les poussez.\n\n"
			"• Mode facile : seul l'overclock chauffe. Mode difficile : toute la charge chauffe, même à 100 %. Mode extrême : 50 % plus chaud encore.\n"
			"• Au-delà de 100 °C, le rendement baisse (de 100 % à 10 %) : la machine consomme tout, mais produit moins.\n"
			"• À 150 °C, arrêt d'urgence ; redémarrage à 110 °C.\n"
			"• Les centrales (charbon, carburant, nucléaire) et les pressuriseurs chauffent aussi. L'eau des centrales à charbon et nucléaires en retire déjà la moitié.\n"
			"• Reliez les machines à un radiateur (électricité) avec des câbles thermiques Mk1 (100 °C par câble), faits de tiges de cuivre.\n"
			"• Plus tard : refroidisseurs à l'eau et à la glace (Thermodynamique), câbles Mk2 (250 °C) et Mk3 (600 °C).\n"
			"Commande : /pf_chaleur près d'une machine."));

	AddMessage(TEXT("PFCodex_Thermo"), UPFSchematic_Thermodynamique::StaticClass(),
		LOCTEXT("Codex_Thermo", "Projet Fusion : refroidissement par fluide"),
		LOCTEXT("Codex_Thermo_T", "Le radiateur ne suffit plus ? Passez aux fluides.\n\n"
			"• Refroidisseur : eau (40 °C) ou glace par tapis (70 °C), multiplié par son overclock. L'eau ressort chaude.\n"
			"• Tour de refroidissement : remet l'eau chaude à température, sans perte. La glace se fait à la raffinerie.\n"
			"• Le M.A.M. ouvre l'arbre « Projet Fusion : thermique » : Dissipation (moins de chaleur) et Seuil thermique (chauffe plus tard)."));

	AddMessage(TEXT("PFCodex_Chimie"), UPFSchematic_Chimie::StaticClass(),
		LOCTEXT("Codex_Chimie", "Projet Fusion : minerais rares"),
		LOCTEXT("Codex_Chimie_T", "Le lithium (3 gisements) et les terres rares (un seul gisement, pur) apparaissent au scanner de ressources.\n\n"
			"• Lithium → saumure (acide sulfurique) → carbonate (CO2) → lingots. Le carbonate entre dans les batteries.\n"
			"• Terres rares → solution → oxyde → néodyme → aimants permanents (unités de radiocontrôle, accélérateur de particules).\n"
			"• Sous-produits : bore (lithium) et thorium (terres rares).\n"
			"Ce jalon est requis pour « Développement du système de contrôle »."));

	AddMessage(TEXT("PFCodex_Gaz"), UPFSchematic_Gaz::StaticClass(),
		LOCTEXT("Codex_Gaz", "Projet Fusion : les gaz"),
		LOCTEXT("Codex_Gaz_T", "Le collecteur de gaz aspire l'air ; près des piliers toxiques ou dans le marais, il capte aussi ces gaz.\n\n"
			"• Machine de tri : air → oxygène + argon ; gaz du marais → hélium + méthane brut ; eau → eau lourde.\n"
			"• Le méthane brut ne brûle pas : épurez-le à la raffinerie (calcaire) avant le générateur à carburant.\n"
			"• Le gaz toxique demande une recherche au M.A.M. (arbre « Projet Fusion : matériaux ») : sans elle, le collecteur ne prend que l'air.\n"
			"Attention : le gaz du marais est toxique. Portez un masque à gaz, avec des filtres de rechange, ou restez dans un véhicule. Le sol y crache aussi des jets de gaz : quand il gronde, éloignez-vous."));

	AddMessage(TEXT("PFCodex_ThermoAvancee"), UPFSchematic_ThermoAvancee::StaticClass(),
		LOCTEXT("Codex_ThermoAv", "Projet Fusion : 400 %"),
		LOCTEXT("Codex_ThermoAv_T", "Chaque emplacement d'overclock accepte maintenant 2 Power Shards : jusqu'à 6 shards et 400 %.\n\n"
			"• La chaleur grimpe très vite au-delà de 250 % : prévoyez des câbles Mk3 et beaucoup de refroidissement.\n"
			"• Tuyau Mk3 : 1 200 m³/min, pour les extracteurs de pétrole poussés à 400 %. Pompes et vannes suivent le tuyau."));

	AddMessage(TEXT("PFCodex_Nucleaire"), UPFSchematic_NucleaireAvance::StaticClass(),
		LOCTEXT("Codex_Nucl", "Projet Fusion : nucléaire avancé"),
		LOCTEXT("Codex_Nucl_T", "Les cellules d'uranium demandent désormais de l'uranium enrichi : minerai + acide → UF6 → centrifugation.\n\n"
			"• La barre d'uranium dure 4 minutes au lieu de 5 : le nucléaire reste fort, mais la fusion fera mieux.\n"
			"• Les déchets d'uranium se vitrifient (silice) en blocs de verre, acceptés par le puits AWESOME.\n"
			"• Thorium et bore : cellules au thorium, carbure de bore pour les barres de contrôle et la centrale nucléaire.\n"
			"Ce jalon est requis pour « Énergie nucléaire »."));

	AddMessage(TEXT("PFCodex_TransportRapide"), UPFSchematic_TransportRapide::StaticClass(),
		LOCTEXT("Codex_Transport", "Projet Fusion : transport rapide"),
		LOCTEXT("Codex_Transport_T", "FICSIT a retiré la limite de vitesse. Restez loin des voies.\n\n"
			"• Locomotive Mk2 : 240 km/h au lieu de 120, deux fois plus de traction, de 60 à 250 MW. Vos wagons actuels conviennent.\n"
			"• Wagon Mk2 : 64 emplacements, ou 4 cuves de 1 200 m³. Deux fois le wagon ordinaire, mais plus lourd : 170 t plein.\n"
			"• Train mixte : la plus rapide des locomotives tournées dans le sens de la marche donne la vitesse. Une Mk2 à chaque bout : 240 km/h à l'aller et au retour.\n"
			"• Quais Mk2 (fret et fluide) : 4 entrées et 4 sorties au lieu de 2.\n"
			"• Quai à fluide Mk2 : quatre cuves, une par entrée et par sortie, donc jusqu'à 4 fluides différents. Une cuve sans tuyau est partagée entre les tuyaux branchés.\n"
			"• Quai de fret Mk2 : dans sa fenêtre, choisissez la ressource de chaque sortie. Sans choix, elle suit l'ordre de l'inventaire.\n"
			"• Gare Mk2 : tous ses quais, anciens ou Mk2, chargent et déchargent les trains deux fois plus vite.\n"
			"• Un train rapide freine de loin : espacez vos signaux."));

	AddMessage(TEXT("PFCodex_Fusion"), UPFSchematic_Fusion::StaticClass(),
		LOCTEXT("Codex_Fusion", "Projet Fusion : la fusion"),
		LOCTEXT("Codex_Fusion_T", "La centrale à fusion produit 7 500 MW.\n\n"
			"• Allumage : 60 s à 1 500 MW, puis une pastille D-T toutes les 2 minutes et 20 m³/min d'hélium pour ses aimants.\n"
			"• Tritium : chambre d'irradiation (lingots de lithium + déchets d'uranium, qui ressortent irradiés : moitié moins de plutonium) "
			"ou déchets de plutonium (moins de lithium).\n"
			"• Deutérium : eau lourde → électrolyse. Variante deutérium-deutérium : sans tritium, mais plus de deutérium et de bore.\n"
			"• Plus tard, l'hélium-3 des sondes donne la pastille D-³He : deux fois plus d'énergie, et des aimants usés deux fois moins vite.\n"
			"• Les aimants supraconducteurs s'usent, plus vite en surchauffe. Construction : 10 stabilisateurs de plasma."));

	AddMessage(TEXT("PFCodex_HautesEnergies"), UPFSchematic_HautesEnergies::StaticClass(),
		LOCTEXT("Codex_HE", "Projet Fusion : hautes énergies"),
		LOCTEXT("Codex_HE_T", "L'accumulateur concentre l'énergie de vos centrales à fusion.\n\n"
			"• Matière exotique : SAM + cristaux de matière noire, dans l'accélérateur de particules.\n"
			"• Plasma : hydrogène + lingot de SAM, dans le convertisseur. Charges de neutrons : plasma, barre de contrôle et poutres encastrées, dans l'accumulateur (2 000 MW).\n"
			"• Trou noir : 4 matières exotiques dans l'accumulateur, de 5 000 à 20 000 MW pendant 2 minutes ; une matière exotique ressort.\n"
			"• DANGER : un trou noir nu aspire quiconque s'en approche à moins de 5 m. Encapsulez-le tout de suite (assembleuse).\n"
			"• Arbre « hautes énergies » du M.A.M. : équipements sur batterie, nobélisques à trou noir et à neutrons.\n"
			"• Émetteurs laser et batteries photoniques : encodeur quantique, avec la matière photonique du convertisseur.\n"
			"• Les barres de ficsonium demandent maintenant des charges de neutrons."));

	// ---------------------------------------------- Paliers 10 et 11 (2026-12-12)
	AddMessage(TEXT("PFCodex_Laser"), UPFSchematic_ExtractionLaser1::StaticClass(),
		LOCTEXT("Codex_Laser", "Projet Fusion : extraction laser"),
		LOCTEXT("Codex_Laser_T", "La foreuse laser ne prend pas de Power Shard : elle sort 1 200 objets par minute et par sortie, quel que soit le gisement.\n\n"
			"• Les modules ajoutent des sorties : Mk1 +1, Mk2 +2, Mk3 +3, jusqu'à 4 800 /min. Même principe pour l'extracteur de pétrole laser (1 200 m³/min par tuyau).\n"
			"• L'électricité et la chaleur montent très vite quand le gisement est pauvre : gardez les gisements impurs pour la fin.\n"
			"• Gisement impur à 4 800 /min : environ 725 °C de froid. Un câble thermique Mk3 porte 600 °C : il en faut deux par machine (recherche « Double raccord thermique » du M.A.M.).\n"
			"• La foreuse laser refuse l'uranium."));

	AddMessage(TEXT("PFCodex_Antimatiere"), UPFSchematic_Antimatiere::StaticClass(),
		LOCTEXT("Codex_Anti", "Projet Fusion : antimatière"),
		LOCTEXT("Codex_Anti_T", "L'antimatière détruit toute matière qu'elle touche. Une seule erreur et il ne reste personne.\n\n"
			"• L'accumulateur n'en fabrique que si un piège magnétique est posé contre lui. Elle ne sort que par le piège, jamais par les tapis de l'accumulateur.\n"
			"• Après le piège, elle ne voyage que sur un convoyeur magnétique, jusqu'à une machine ou un autre piège.\n"
			"• Un tapis normal, un répartiteur, un conteneur, votre inventaire : explosion, tous les pionniers meurent.\n"
			"• Le piège consomme 500 MW en permanence. S'il perd son courant avec de l'antimatière dedans : explosion.\n"
			"• Les bâtiments ne sont pas détruits, l'antimatière disparaît."));

	AddMessage(TEXT("PFCodex_Catapulte"), UPFSchematic_Catapulte::StaticClass(),
		LOCTEXT("Codex_Cata", "Projet Fusion : catapulte orbitale"),
		LOCTEXT("Codex_Cata_T", "La catapulte orbitale envoie des capsules en orbite basse. Elles ne reviennent pas où on les attend.\n\n"
			"• Une capsule orbitale : 1 balise, 2 sondes d'extraction et 2 charges de propulsion.\n"
			"• Il faut 10 minutes pour charger le tir. Elle reste ensuite 10 minutes en orbite, puis retombe n'importe où sur la carte, à 100 m du tir au moins.\n"
			"• Son point de chute est marqué sur la carte et la boussole dès le tir. Une fois sur place, suivez sa balise lumineuse.\n"
			"• Dedans : des Somersloops, des sphères de Mercer et la capsule cassée.\n"
			"• Une capsule cassée se recycle (machine de tri, assembleuse) ou se broie."));

	AddMessage(TEXT("PFCodex_Prospection"), UPFSchematic_Prospection::StaticClass(),
		LOCTEXT("Codex_Prosp", "Projet Fusion : prospection spatiale"),
		LOCTEXT("Codex_Prosp_T", "Certaines capsules reviennent à la catapulte. En mauvais état, mais pleines.\n\n"
			"• Capsule de ressources (1 sonde, 1 charge de propulsion) : iridium (200), poussière d'étoile (100) ou hélium-3 (300 m³), selon la mission choisie.\n"
			"• Capsule de récupération (la même, avec 5 batteries photoniques) : 5 disques durs pris sur les épaves en orbite.\n"
			"• Une mission dure 10 minutes. La capsule revient sous parachute et ressort cassée, à recycler ou à broyer.\n"
			"• Ces ressources ouvrent les matériaux spatiaux, puis l'Arche."));

	AddMessage(TEXT("PFCodex_Degeneree"), UPFSchematic_MatiereDegeneree::StaticClass(),
		LOCTEXT("Codex_Degen", "Projet Fusion : matière dégénérée"),
		LOCTEXT("Codex_Degen_T", "Au-delà des atomes : la matière dont l'Arche sera faite.\n\n"
			"• Plasma quark-gluon : 20 plasma + 1 charge de neutrons dans l'accumulateur (10 000 MW).\n"
			"• Blocs compressés : 100 minerais (fer, cuivre, calcaire ou charbon) dans un constructeur.\n"
			"• Neutronium : 25 blocs, 1 cellule de singularité et 10 plasma quark-gluon, dans l'accumulateur (8 000 MW).\n"
			"• Plaques de neutronium : assembleuse, avec des poutres encastrées."));

	AddMessage(TEXT("PFCodex_Magnetisme"), UPFSchematic_Magnetisme::StaticClass(),
		LOCTEXT("Codex_Magn", "Projet Fusion : magnétisme extrême"),
		LOCTEXT("Codex_Magn_T", "Le neutronium ouvre la voie à des champs que rien ne devrait pouvoir tenir.\n\n"
			"• Monopôle et matière étrange : accélérateur de particules, avec du neutronium et du plasma quark-gluon.\n"
			"• Bobines monopolaires et stabilisateurs de champ : façonneuse.\n"
			"• Processeur à quarks : encodeur quantique, avec de la matière photonique."));

	AddMessage(TEXT("PFCodex_Arche"), UPFSchematic_Arche::StaticClass(),
		LOCTEXT("Codex_Arche", "Projet Fusion : l'Arche"),
		LOCTEXT("Codex_Arche_T", "Les plans de l'Arche sont prêts. Il reste à la construire.\n\n"
			"• Sections de coque, propulseurs à antimatière, moteurs à distorsion, cœurs d'IA chroniques.\n"
			"• Livrez-les par l'ascenseur spatial : 250 coques, 100 propulseurs, 50 moteurs, 50 cœurs.\n"
			"• Les propulseurs demandent des charges de propulsion : l'antimatière arrive avec le piège magnétique."));

	// ---------------------------------------------- Phases 5 et 6 (2026-12-24). Le message du jeu de fin de phase 5 croit que le lancement suit.
	AddPhaseMessage(TEXT("PFCodex_Phase5"), EGP_Victory, 6.f,
		LOCTEXT("Codex_Phase5", "Projet Fusion : le lancement attendra"),
		LOCTEXT("Codex_Phase5_T", "Rectification. Le lancement est reporté : Project Assembly n'ira pas assez loin.\n\n"
			"• FICSIT ajoute une phase 6 : l'Arche. Les paliers 10 et 11 sont ouverts au HUB.\n"
			"• Antimatière, matière dégénérée, magnétisme extrême : tout ce qui était interdit devient votre travail.\n"
			"• L'ascenseur spatial attend 250 coques, 100 propulseurs, 50 moteurs et 50 cœurs d'IA."));
	AddPhaseMessage(TEXT("PFCodex_Phase6"), EGP_NA, 4.f,
		LOCTEXT("Codex_Phase6", "Projet Fusion : l'Arche est complète"),
		LOCTEXT("Codex_Phase6_T", "Phase 6 terminée. L'Arche est complète, et je suis presque impressionnée.\n\n"
			"• Retournez à l'ascenseur spatial quand le montage est fini : le lancement s'y déclenche.\n"
			"• Gardez votre réseau électrique stable, et ne touchez plus à rien."));

	// ---------------------------------------------- Premier bâtiment construit (2026-12-11)
	AddBuiltMessage(TEXT("PFCodex_PremierRadiateur"), TEXT("Radiateur"),
		LOCTEXT("Codex_Radiateur", "Projet Fusion : premier radiateur"),
		LOCTEXT("Codex_Radiateur_T", "Un radiateur retire 30 °C, partagés entre toutes les machines de son réseau thermique.\n\n"
			"• Reliez-le aux machines avec des câbles thermiques : un câble trop chargé coupe le réseau.\n"
			"• Le curseur règle sa puissance : moins de froid, moins d'électricité.\n"
			"• Plus tard : refroidisseur à fluide (eau, glace, azote liquide) et réservoir de froid pour les pics. Leur thermostat ne dépense que le froid utile.\n"
			"Commande : /pf_chaleur près d'une machine pour voir son réseau."));

	AddBuiltMessage(TEXT("PFCodex_PremierReservoir"), TEXT("ReservoirFroid"),
		LOCTEXT("Codex_Reservoir", "Projet Fusion : réservoir de froid"),
		LOCTEXT("Codex_Reservoir_T", "Le réservoir de froid se charge quand vos refroidisseurs donnent plus que ce que les machines demandent.\n\n"
			"• Il rend ce froid pendant les pics, jusqu'à 60 °C, pendant 5 minutes au plus.\n"
			"• Il ne remplace pas les refroidisseurs : il lisse seulement les variations.\n"
			"• Sans électricité. /pf_chaleur à côté indique son remplissage."));

	AddBuiltMessage(TEXT("PFCodex_PremierCollecteur"), TEXT("CollecteurGaz"),
		LOCTEXT("Codex_Collecteur", "Projet Fusion : premier collecteur"),
		LOCTEXT("Codex_Collecteur_T", "Le collecteur aspire l'air partout. Il capte le gaz toxique près des piliers de gaz (recherche du M.A.M. nécessaire), et le gaz riche en hélium près des évents d'hélium.\n\n"
			"• L'air passe par la machine de tri : oxygène et argon.\n"
			"• L'électrolyseur décompose l'eau en hydrogène et oxygène, ou l'eau lourde en deutérium."));

	AddBuiltMessage(TEXT("PFCodex_PremiereChambre"), TEXT("ChambreIrradiation"),
		LOCTEXT("Codex_Chambre", "Projet Fusion : chambre d'irradiation"),
		LOCTEXT("Codex_Chambre_T", "La chambre d'irradiation transforme le lithium en tritium, au contact des déchets nucléaires.\n\n"
			"• Les déchets d'uranium ressortent irradiés : ils donnent moitié moins de plutonium.\n"
			"• Avec des déchets de plutonium, il faut moins de lithium.\n"
			"• Les déchets irradiés ne vont pas au puits AWESOME : vitrifiez-les ou recyclez-les en plutonium."));

	AddBuiltMessage(TEXT("PFCodex_PremiereCentrale"), TEXT("CentraleFusion"),
		LOCTEXT("Codex_Centrale", "Projet Fusion : avant l'allumage"),
		LOCTEXT("Codex_Centrale_T", "Avant d'allumer la centrale à fusion, vérifiez trois choses.\n\n"
			"• Électricité : l'allumage demande 1 500 MW pendant 60 s.\n"
			"• Refroidissement : branchez-la à un réseau thermique assez puissant avant l'allumage.\n"
			"• Hélium : 20 m³/min pour les aimants, sinon le plasma s'éteint.\n"
			"Ensuite : une pastille D-T toutes les 2 minutes, et 7 500 MW."));

	AddBuiltMessage(TEXT("PFCodex_PremierAccumulateur"), TEXT("Accumulateur"),
		LOCTEXT("Codex_Accu", "Projet Fusion : accumulateur"),
		LOCTEXT("Codex_Accu_T", "L'accumulateur peut tirer jusqu'à 20 000 MW pendant la formation d'un trou noir.\n\n"
			"• Vérifiez que votre réseau tient le pic : sinon, tout le réseau disjoncte.\n"
			"• Sortez le trou noir par tapis directement vers une assembleuse avec des capsules : ne restez pas à moins de 5 m de lui."));

	// Antimatière sans piège (25/12, tktoma : « un petit message d'ADA humoristique »).
	const FText JokeTitle = LOCTEXT("Joke_Trap", "Antimatière sans piège");
	for (UFGMessage* Joke : {
		NewMessage(TEXT("PFJoke_Piege1"), JokeTitle, LOCTEXT("Joke_Trap1",
			"Vous demandez de l'antimatière sans rien pour la contenir.\n"
			"FICSIT salue votre audace. Votre assurance, beaucoup moins.\n"
			"Production bloquée : posez un piège magnétique contre l'accumulateur."), false),
		NewMessage(TEXT("PFJoke_Piege2"), JokeTitle, LOCTEXT("Joke_Trap2",
			"L'antimatière détruit tout ce qu'elle touche. Un seau ne suffira pas.\n"
			"Nous avons vérifié. Le seau nous manque.\n"
			"Il faut un piège magnétique contre l'accumulateur."), false),
		NewMessage(TEXT("PFJoke_Piege3"), JokeTitle, LOCTEXT("Joke_Trap3",
			"Demande de production d'antimatière sans piège magnétique : refusée.\n"
			"Motif : FICSIT tient beaucoup à cet accumulateur. Et un peu à vous.\n"
			"Posez le piège, puis réessayez."), false) })
	{
		Joke->mCanBeRepeated = true;
	}

	UE_LOG(LogProjetFusion, Display, TEXT("Codex : %d entrée(s) du mod"), Messages().Num());
}

void PFCodex::PlayTrapJoke(UWorld* World, int32 Index)
{
	if (!World || Jokes().Num() == 0) { return; }
	UFGMessage* Message = Jokes()[Index % Jokes().Num()];
	// Même chemin que les messages du jeu : chaque joueur les reçoit par son objet d'appel à distance.
	const TArray<UFGMessage*> List = { Message };
	int32 Sent = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		AFGPlayerController* Player = Cast<AFGPlayerController>(It->Get());
		UFGStorySubsystemRemoteCallObject* Remote = Player ? Player->GetRemoteCallObjectOfClass<UFGStorySubsystemRemoteCallObject>() : nullptr;
		if (Remote) { Remote->Client_ForwardMessagesToGameUI(List); ++Sent; }
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Antimatière] accumulateur sans piège : remarque d'ADA n° %d envoyée à %d joueur(s)"), Index % Jokes().Num() + 1, Sent);
}

bool PFCodex::Register(UWorld* World)
{
	AFGStorySubsystem* Story = World ? AFGStorySubsystem::Get(World) : nullptr;
	if (!Story || Messages().Num() == 0) { return false; }
	// Liste privée du sous-système : accès par réflexion.
	static FArrayProperty* Prop = FindFProperty<FArrayProperty>(AFGStorySubsystem::StaticClass(), TEXT("mAllMessages"));
	if (!Prop) { return false; }
	TArray<TObjectPtr<UFGMessage>>* All = Prop->ContainerPtrToValuePtr<TArray<TObjectPtr<UFGMessage>>>(Story);
	if (All->Num() == 0) { return false; } // messages du jeu pas encore chargés : on réessaiera
	int32 Added = 0;
	for (UFGMessage* Message : Messages())
	{
		if (!All->Contains(Message)) { All->Add(Message); ++Added; }
	}
	if (Added > 0) { UE_LOG(LogProjetFusion, Display, TEXT("Codex : %d message(s) du mod ajouté(s) à la partie"), Added); }
	return true;
}

const TArray<UFGMessage*>& PFCodex::AllMessages()
{
	return Messages();
}

#undef LOCTEXT_NAMESPACE
