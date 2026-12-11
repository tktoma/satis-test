#include "Commands/PFTestCommands.h"
#include "PFBalance.h"
#include "Command/CommandSender.h"
#include "Content/PFContentBase.h"
#include "Content/PFCodex.h"
#include "Content/PFArche.h"
#include "Heat/PFHeatSubsystem.h"
#include "World/PFSitesSubsystem.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "FGBuildableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "FGInventoryComponent.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "FGSchematicManager.h"
#include "FGGamePhaseManager.h"
#include "FGStorySubsystem.h"
#include "Narrative/FGMessage.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectHash.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	APawn* SenderPawn(UCommandSender* Sender)
	{
		AFGPlayerController* Controller = Sender ? Sender->GetPlayer() : nullptr;
		return Controller ? Controller->GetPawn() : nullptr;
	}

	/** Classes concrètes dérivées d'une classe du mod (jalons, recettes, bâtiments). */
	TArray<UClass*> ModClasses(UClass* Base)
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(Base, Classes);
		Classes.RemoveAll([](const UClass* Class) { return !Class || Class->HasAnyClassFlags(CLASS_Abstract); });
		Classes.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });
		return Classes;
	}

	/** Bâtiment le plus proche (30 m) qui vérifie le filtre. */
	template <typename TFilter>
	AFGBuildableFactory* NearestFactory(APawn* Pawn, TFilter Filter, float Range = 3000.f)
	{
		if (!Pawn) { return nullptr; }
		AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(Pawn);
		if (!Buildables) { return nullptr; }
		TArray<AFGBuildableFactory*> Factories;
		Buildables->GetTypedBuildable<AFGBuildableFactory>(Factories);
		AFGBuildableFactory* Best = nullptr;
		float BestSq = FMath::Square(Range);
		for (AFGBuildableFactory* Factory : Factories)
		{
			if (!IsValid(Factory) || !Filter(Factory)) { continue; }
			const float DistSq = FVector::DistSquared(Factory->GetActorLocation(), Pawn->GetActorLocation());
			if (DistSq < BestSq) { BestSq = DistSq; Best = Factory; }
		}
		return Best;
	}

	FString ItemName(TSubclassOf<UFGItemDescriptor> Item)
	{
		return Item ? UFGItemDescriptor::GetItemName(Item).ToString() : TEXT("?");
	}

	/** Quantité lisible : les fluides sont stockés en litres (1 m³ = 1 000). */
	FString AmountText(TSubclassOf<UFGItemDescriptor> Item, int32 Amount)
	{
		const bool bFluid = Item && UFGItemDescriptor::GetForm(Item) != EResourceForm::RF_SOLID;
		return bFluid ? FString::Printf(TEXT("%.1f m³"), Amount / 1000.f) : FString::Printf(TEXT("%d"), Amount);
	}

	/** Toutes les commandes du mod, pour /pf_aide. */
	const TArray<TPair<const TCHAR*, const TCHAR*>>& AllCommands()
	{
		static const TArray<TPair<const TCHAR*, const TCHAR*>> List = {
			{ TEXT("/pf_aide"), TEXT("cette liste") },
			{ TEXT("/pf_verifier"), TEXT("contrôle du mod : Blueprints manquants, recettes sans machine, jalons, codex, Arche") },
			{ TEXT("/pf_jalon liste | tous | <nom>"), TEXT("débloquer des jalons sans les payer (mod, M.A.M., ou jeu : 9-5…)") },
			{ TEXT("/pf_kit liste | <bâtiment> [n]"), TEXT("matériaux pour construire n bâtiments du mod") },
			{ TEXT("/pf_donner <objet> [n]"), TEXT("donner un objet solide (mod ou jeu)") },
			{ TEXT("/pf_remplir [cycles]"), TEXT("remplir l'entrée de la machine la plus proche (fluides compris) ou le réservoir de froid") },
			{ TEXT("/pf_vider"), TEXT("vider la sortie de la machine la plus proche") },
			{ TEXT("/pf_temperature <°C>"), TEXT("imposer la température de la machine qui chauffe la plus proche") },
			{ TEXT("/pf_chaleur"), TEXT("chaleur, refroidissement, rendement et réservoir de froid à côté de toi") },
			{ TEXT("/pf_difficulte [facile|difficile]"), TEXT("mode de chaleur") },
			{ TEXT("/pf_aspirer [carte|dehors]"), TEXT("simuler l'aspiration par un trou noir") },
			{ TEXT("/pf_vitesse <x>"), TEXT("accélérer le temps (1 = normal ; tests de production)") },
			{ TEXT("/pf_codex"), TEXT("messages du codex du mod, joués ou non") },
			{ TEXT("/pf_phases [n]"), TEXT("phases de l'ascenseur ; n = passer à une phase (sauvegarde de test)") },
			{ TEXT("/pf_tp [type] [n]"), TEXT("se téléporter vers un site (lithium, terres rares, hélium)") },
			{ TEXT("/pf_zone"), TEXT("région de la carte et brouillard à ta position") },
			{ TEXT("/pf_position, /pf_viser"), TEXT("coordonnées (sites, Blueprints)") },
			{ TEXT("/pf_ajouter, /pf_retirer"), TEXT("poser ou retirer un site") },
		};
		return List;
	}
}

// ---------------------------------------------------------------- /pf_aide
APFCommand_Aide::APFCommand_Aide()
{
	CommandName = TEXT("pf_aide");
	Usage = LOCTEXT("Usage_Aide", "/pf_aide : toutes les commandes du mod");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Aide::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	for (const TPair<const TCHAR*, const TCHAR*>& Command : AllCommands())
	{
		Sender->SendChatMessage(FString::Printf(TEXT("%s : %s"), Command.Key, Command.Value));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_jalon
APFCommand_Jalon::APFCommand_Jalon()
{
	CommandName = TEXT("pf_jalon");
	Usage = LOCTEXT("Usage_Jalon", "/pf_jalon liste | tous | <nom> : débloque des jalons sans les payer (ex. /pf_jalon fusion, /pf_jalon 9-5)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Jalon::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(this);
	if (!Player || !Schematics) { return EExecutionStatus::UNCOMPLETED; }
	const FString Wanted = FString::Join(Arguments, TEXT(" ")).ToLower();
	const TArray<UClass*> Mod = ModClasses(UPFSchematicBase::StaticClass());

	if (Wanted == TEXT("liste"))
	{
		for (UClass* Class : Mod)
		{
			const TSubclassOf<UFGSchematic> Schematic(Class);
			Sender->SendChatMessage(FString::Printf(TEXT("%s %s (%s)"), Schematics->IsSchematicPurchased(Schematic) ? TEXT("[x]") : TEXT("[ ]"),
				*UFGSchematic::GetSchematicDisplayName(Schematic).ToString(), *Class->GetName().Replace(TEXT("PFSchematic_"), TEXT("")).Replace(TEXT("PFResearch_"), TEXT("M.A.M. "))));
		}
		return EExecutionStatus::COMPLETED;
	}

	TArray<TSubclassOf<UFGSchematic>> ToGive;
	if (Wanted == TEXT("tous"))
	{
		for (UClass* Class : Mod) { ToGive.Add(Class); }
	}
	else
	{
		for (UClass* Class : Mod)
		{
			const FString Name = UFGSchematic::GetSchematicDisplayName(TSubclassOf<UFGSchematic>(Class)).ToString().ToLower();
			if (Class->GetName().ToLower().Contains(Wanted) || Name.Contains(Wanted)) { ToGive.Add(Class); }
		}
		// Jalon du jeu par son numéro (ex. 9-5) ou son nom d'asset (Schematic_9-5).
		if (ToGive.Num() == 0)
		{
			const FString Asset = Wanted.StartsWith(TEXT("schematic_")) ? Arguments[0] : TEXT("Schematic_") + Arguments[0];
			const FString Path = FString::Printf(TEXT("/Game/FactoryGame/Schematics/Progression/%s.%s_C"), *Asset, *Asset);
			if (UClass* Game = LoadClass<UFGSchematic>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { ToGive.Add(Game); }
		}
	}
	if (ToGive.Num() == 0)
	{
		Sender->SendChatMessage(TEXT("Aucun jalon trouvé. /pf_jalon liste pour les jalons du mod, ou un numéro du jeu (ex. 9-5)."));
		return EExecutionStatus::BAD_ARGUMENTS;
	}
	for (const TSubclassOf<UFGSchematic>& Schematic : ToGive)
	{
		Schematics->GiveAccessToSchematic(Schematic, Player, ESchematicUnlockFlags::Force);
		Sender->SendChatMessage(FString::Printf(TEXT("Débloqué : %s"), *UFGSchematic::GetSchematicDisplayName(Schematic).ToString()));
		UE_LOG(LogProjetFusion, Display, TEXT("[Test] /pf_jalon : %s débloqué"), *GetNameSafe(Schematic.Get()));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_kit
APFCommand_Kit::APFCommand_Kit()
{
	CommandName = TEXT("pf_kit");
	Usage = LOCTEXT("Usage_Kit", "/pf_kit liste | <bâtiment> [nombre] : matériaux pour construire un bâtiment du mod (ex. /pf_kit Accumulateur 2)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Kit::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
	if (!Inventory) { return EExecutionStatus::UNCOMPLETED; }

	TArray<UClass*> Builds = ModClasses(UPFRecipeBase::StaticClass());
	Builds.RemoveAll([](const UClass* Class) { return !Class->GetName().StartsWith(TEXT("PFBuild_")); });

	if (Arguments[0].Equals(TEXT("liste"), ESearchCase::IgnoreCase))
	{
		TArray<FString> Names;
		for (UClass* Class : Builds) { Names.Add(Class->GetName().RightChop(8)); }
		Sender->SendChatMessage(TEXT("Bâtiments : ") + FString::Join(Names, TEXT(", ")));
		return EExecutionStatus::COMPLETED;
	}
	UClass* Found = nullptr;
	for (UClass* Class : Builds)
	{
		if (Class->GetName().RightChop(8).Equals(Arguments[0], ESearchCase::IgnoreCase)) { Found = Class; break; }
	}
	if (!Found)
	{
		Sender->SendChatMessage(TEXT("Bâtiment inconnu. /pf_kit liste pour les noms."));
		return EExecutionStatus::BAD_ARGUMENTS;
	}
	const int32 Count = Arguments.IsValidIndex(1) ? FMath::Max(1, FCString::Atoi(*Arguments[1])) : 1;
	int32 Missing = 0;
	for (const FItemAmount& Cost : UFGRecipe::GetIngredients(this, TSubclassOf<UFGRecipe>(Found)))
	{
		const int32 Wanted = Cost.Amount * Count;
		const int32 Added = Inventory->AddStack(FInventoryStack(Wanted, Cost.ItemClass), true);
		Missing += Wanted - Added;
		Sender->SendChatMessage(FString::Printf(TEXT("%d / %d %s"), Added, Wanted, *ItemName(Cost.ItemClass)));
	}
	if (Missing > 0) { Sender->SendChatMessage(FString::Printf(TEXT("Inventaire plein : %d objet(s) non donné(s)"), Missing)); }
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_remplir
APFCommand_Remplir::APFCommand_Remplir()
{
	CommandName = TEXT("pf_remplir");
	Usage = LOCTEXT("Usage_Remplir", "/pf_remplir [cycles] : remplit l'entrée de la machine la plus proche (5 cycles par défaut) ; à côté d'un réservoir de froid : /pf_remplir [pourcent]");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Remplir::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory* Factory)
	{
		return Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<APFColdReservoir>();
	});
	if (!Target) { Sender->SendChatMessage(TEXT("Aucune machine à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }

	if (APFColdReservoir* Reservoir = Cast<APFColdReservoir>(Target))
	{
		const float Percent = Arguments.IsValidIndex(0) ? FCString::Atof(*Arguments[0]) : 100.f;
		Reservoir->DebugSetFill(Percent / 100.f);
		Sender->SendChatMessage(FString::Printf(TEXT("Réservoir de froid rempli à %.0f %%"), Reservoir->GetFillRatio() * 100.f));
		return EExecutionStatus::COMPLETED;
	}
	AFGBuildableManufacturer* Machine = CastChecked<AFGBuildableManufacturer>(Target);
	const TSubclassOf<UFGRecipe> Recipe = Machine->GetCurrentRecipe();
	UFGInventoryComponent* Input = Machine->GetInputInventory();
	if (!Recipe || !Input) { Sender->SendChatMessage(FString::Printf(TEXT("%s : choisis d'abord une recette."), *Machine->GetName())); return EExecutionStatus::UNCOMPLETED; }
	const int32 Cycles = Arguments.IsValidIndex(0) ? FMath::Max(1, FCString::Atoi(*Arguments[0])) : 5;
	for (const FItemAmount& Ingredient : UFGRecipe::GetIngredients(this, Recipe))
	{
		const int32 Added = Input->AddStack(FInventoryStack(Ingredient.Amount * Cycles, Ingredient.ItemClass), true);
		Sender->SendChatMessage(FString::Printf(TEXT("+%s %s"), *AmountText(Ingredient.ItemClass, Added), *ItemName(Ingredient.ItemClass)));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_vider
APFCommand_Vider::APFCommand_Vider()
{
	CommandName = TEXT("pf_vider");
	Usage = LOCTEXT("Usage_Vider", "/pf_vider : vide la sortie de la machine (ou foreuse) la plus proche");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Vider::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableFactory* Target = NearestFactory(SenderPawn(Sender), [](const AFGBuildableFactory* Factory)
	{
		return Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<AFGBuildableResourceExtractor>();
	});
	UFGInventoryComponent* Output = nullptr;
	if (AFGBuildableManufacturer* Machine = Cast<AFGBuildableManufacturer>(Target)) { Output = Machine->GetOutputInventory(); }
	else if (AFGBuildableResourceExtractor* Extractor = Cast<AFGBuildableResourceExtractor>(Target)) { Output = Extractor->GetOutputInventory(); }
	if (!Output) { Sender->SendChatMessage(TEXT("Aucune machine à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	Output->Empty();
	Sender->SendChatMessage(FString::Printf(TEXT("%s : sortie vidée"), *Target->GetName()));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_temperature
APFCommand_Temperature::APFCommand_Temperature()
{
	CommandName = TEXT("pf_temperature");
	Usage = LOCTEXT("Usage_Temperature", "/pf_temperature <°C> : impose la température de la machine qui chauffe la plus proche (ex. 125 : rendement 55 % ; 151 : arrêt d'urgence et alerte)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Temperature::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	if (!Pawn) { return EExecutionStatus::UNCOMPLETED; }
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory* Factory) { return APFHeatSubsystem::IsThermalLoad(Factory); });
	if (!Heat || !Target) { Sender->SendChatMessage(TEXT("Aucune machine qui chauffe à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	if (!Arguments[0].IsNumeric()) { return EExecutionStatus::BAD_ARGUMENTS; }
	const float Temperature = FCString::Atof(*Arguments[0]);
	Heat->DebugSetTemperature(Target, Temperature);
	Sender->SendChatMessage(FString::Printf(TEXT("%s : %.0f °C (elle évolue ensuite normalement ; /pf_chaleur pour suivre)"), *Target->GetName(), Temperature));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_aspirer
APFCommand_Aspirer::APFCommand_Aspirer()
{
	CommandName = TEXT("pf_aspirer");
	Usage = LOCTEXT("Usage_Aspirer", "/pf_aspirer [carte|dehors] : simule un trou noir (au hasard : 15 % hors de la carte ; « dehors » = mort assurée)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Aspirer::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	APFSitesSubsystem* Sites = Player ? APFSitesSubsystem::Get(Player) : nullptr;
	if (!Sites) { return EExecutionStatus::UNCOMPLETED; }
	int32 Force = -1;
	if (Arguments.IsValidIndex(0))
	{
		if (Arguments[0].Equals(TEXT("carte"), ESearchCase::IgnoreCase)) { Force = 0; }
		else if (Arguments[0].Equals(TEXT("dehors"), ESearchCase::IgnoreCase)) { Force = 1; }
		else { return EExecutionStatus::BAD_ARGUMENTS; }
	}
	Sites->BlackHoleTeleport(Player, false, Force);
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_vitesse
APFCommand_Vitesse::APFCommand_Vitesse()
{
	CommandName = TEXT("pf_vitesse");
	Usage = LOCTEXT("Usage_Vitesse", "/pf_vitesse <x> : vitesse du temps de 0,1 à 20 (1 = normal). Pour tester la production plus vite.");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Vitesse::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	const float Speed = FMath::Clamp(FCString::Atof(*Arguments[0].Replace(TEXT(","), TEXT("."))), 0.1f, 20.f);
	UGameplayStatics::SetGlobalTimeDilation(this, Speed);
	Sender->SendChatMessage(FString::Printf(TEXT("Vitesse du temps : x%.1f%s"), Speed, Speed != 1.f ? TEXT(" (remets /pf_vitesse 1 avant de jouer normalement)") : TEXT("")));
	UE_LOG(LogProjetFusion, Display, TEXT("[Test] /pf_vitesse %.1f"), Speed);
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_verifier
APFCommand_Verifier::APFCommand_Verifier()
{
	CommandName = TEXT("pf_verifier");
	Usage = LOCTEXT("Usage_Verifier", "/pf_verifier : contrôle du mod (résumé dans le chat, détail dans le log)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Verifier::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	TArray<FString> Report;

	// 1. Bâtiments : un descripteur sans Blueprint = Blueprint à créer (le jalon ne le débloquera pas).
	TArray<FString> MissingBuildings;
	int32 Buildings = 0;
	for (UClass* Class : ModClasses(UPFBuildingDescBase::StaticClass()))
	{
		++Buildings;
		if (!UFGBuildingDescriptor::GetBuildableClass(TSubclassOf<UFGBuildingDescriptor>(Class))) { MissingBuildings.Add(Class->GetName().Replace(TEXT("PFDescB_"), TEXT("Build_"))); }
	}
	Report.Add(FString::Printf(TEXT("Bâtiments du mod : %d, Blueprint manquant : %d%s%s"), Buildings, MissingBuildings.Num(),
		MissingBuildings.Num() > 0 ? TEXT(" → ") : TEXT(""), *FString::Join(MissingBuildings, TEXT(", "))));

	// 2. Recettes du mod qui n'ont aucune machine (Blueprint de machine manquant).
	TArray<FString> Orphans;
	int32 Recipes = 0;
	for (UClass* Class : ModClasses(UPFRecipeBase::StaticClass()))
	{
		if (Class->GetName().StartsWith(TEXT("PFBuild_"))) { continue; }
		++Recipes;
		const TArray<TSubclassOf<UObject>> ProducedIn = UFGRecipe::GetProducedIn(TSubclassOf<UFGRecipe>(Class));
		if (!ProducedIn.ContainsByPredicate([](const TSubclassOf<UObject>& Machine) { return Machine.Get() != nullptr; }))
		{
			Orphans.Add(Class->GetName().Replace(TEXT("PFRecipe_"), TEXT("")));
		}
	}
	Report.Add(FString::Printf(TEXT("Recettes du mod : %d, sans machine : %d%s%s"), Recipes, Orphans.Num(),
		Orphans.Num() > 0 ? TEXT(" → ") : TEXT(""), *FString::Join(Orphans, TEXT(", "))));

	// 3. Jalons et recherches du mod achetés.
	if (AFGSchematicManager* Schematics = AFGSchematicManager::Get(this))
	{
		int32 Total = 0, Bought = 0;
		for (UClass* Class : ModClasses(UPFSchematicBase::StaticClass()))
		{
			++Total;
			if (Schematics->IsSchematicPurchased(TSubclassOf<UFGSchematic>(Class))) { ++Bought; }
		}
		Report.Add(FString::Printf(TEXT("Jalons et recherches du mod : %d, débloqués : %d"), Total, Bought));
	}

	// 4. Codex.
	int32 Played = 0;
	if (AFGStorySubsystem* Story = AFGStorySubsystem::Get(this))
	{
		const TArray<UFGMessage*> All = Story->GetAllPlayedMessages();
		for (UFGMessage* Message : PFCodex::AllMessages()) { if (All.Contains(Message)) { ++Played; } }
	}
	Report.Add(FString::Printf(TEXT("Codex : %d message(s) du mod, %d déjà joué(s)"), PFCodex::AllMessages().Num(), Played));

	// 5. Arche dans l'ascenseur.
	if (AFGGamePhaseManager* Phases = AFGGamePhaseManager::Get(this))
	{
		const bool bArche = PFArche::Describe(Phases).ContainsByPredicate([](const FString& Line) { return Line.Contains(TEXT("L'Arche")); });
		Report.Add(FString::Printf(TEXT("Phase « L'Arche » dans l'ascenseur : %s (/pf_phases)"), bArche ? TEXT("oui") : TEXT("NON")));
	}

	// 6. Chaleur.
	if (APFHeatSubsystem* Heat = APFHeatSubsystem::Get(this))
	{
		Report.Add(FString::Printf(TEXT("Chaleur : mode %s, %d machine(s) suivie(s)"),
			Heat->GetDifficulty() == EPFHeatDifficulty::Easy ? TEXT("facile") : Heat->GetDifficulty() == EPFHeatDifficulty::Off ? TEXT("désactivée") : TEXT("difficile"), Heat->GetTrackedCount()));
	}

	for (const FString& Line : Report)
	{
		Sender->SendChatMessage(Line);
		UE_LOG(LogProjetFusion, Display, TEXT("[Vérification] %s"), *Line);
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_codex
APFCommand_Codex::APFCommand_Codex()
{
	CommandName = TEXT("pf_codex");
	Usage = LOCTEXT("Usage_Codex", "/pf_codex : messages du codex du mod, joués ou non");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Codex::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGStorySubsystem* Story = AFGStorySubsystem::Get(this);
	const TArray<UFGMessage*> Played = Story ? Story->GetAllPlayedMessages() : TArray<UFGMessage*>();
	for (UFGMessage* Message : PFCodex::AllMessages())
	{
		if (!Message) { continue; }
		Sender->SendChatMessage(FString::Printf(TEXT("%s %s"), Played.Contains(Message) ? TEXT("[joué]") : TEXT("[ — ]"), *Message->GetName().Replace(TEXT("PFCodex_"), TEXT(""))));
	}
	return EExecutionStatus::COMPLETED;
}

#undef LOCTEXT_NAMESPACE
