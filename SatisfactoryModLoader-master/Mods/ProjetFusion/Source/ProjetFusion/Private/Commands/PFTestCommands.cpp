#include "Commands/PFTestCommands.h"
#include "Core/PFBalance.h"
#include "Core/PFText.h"
#include "Command/CommandSender.h"
#include "Content/PFContentBase.h"
#include "Content/PFCodex.h"
#include "Space/PFArche.h"
#include "Thermal/PFHeatSubsystem.h"
#include "World/PFSitesSubsystem.h"
#include "Machines/PFBuildables.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGItemDescriptor.h"
#include "FGBuildableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "FGInventoryComponent.h"
#include "FGRecipe.h"
#include "FGCustomizationRecipe.h"
#include "FGSchematic.h"
#include "FGSchematicManager.h"
#include "FGGamePhaseManager.h"
#include "FGStorySubsystem.h"
#include "Narrative/FGMessage.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectHash.h"
#include "UObject/Package.h"
#include "FGPowerInfoComponent.h"
#include "FGPowerCircuit.h"
#include "FGHealthComponent.h"
#include "FGResourceSinkSubsystem.h"
#include "Content/PFItems.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Components/StaticMeshComponent.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionComponent.h"
#include "FGPowerConnectionComponent.h"
#include "FGUnlockSubsystem.h"
#include "Buildables/FGBuildableManufacturerVariablePower.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Trains/PFTrains.h"
#include "FGLocomotive.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Machines/PFFusionReactor.h"
#include "Space/PFSpaceBuildables.h"
#include "Machines/PFDrillModuleHologram.h"
#include "Buildables/FGBuildableConveyorBase.h"
#include "Machines/PFDrillModule.h"
#include "Thermal/PFThermal.h"
#include "FGClearanceData.h"
#include "Engine/StaticMesh.h"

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

	/** Arbre M.A.M. d'une recherche : dossier de l'asset (Research/Quartz_RS/… → Quartz) ; recherches C++ du mod → ProjetFusion. */
	FString MamTreeOf(TSubclassOf<UFGSchematic> Schematic)
	{
		const FString Package = Schematic->GetOutermost()->GetName();
		if (Package.StartsWith(TEXT("/Script/"))) { return TEXT("ProjetFusion"); }
		FString Folder = FPaths::GetCleanFilename(FPackageName::GetLongPackagePath(Package));
		Folder.RemoveFromEnd(TEXT("_RS"));
		return Folder;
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

	/** Objet par son nom court (même règle que /pf_donner) : PFDesc_<Nom> du mod, sinon Desc_<Nom> du jeu. */
	TSubclassOf<UFGItemDescriptor> FindItem(const FString& Name)
	{
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass(), UPFEquipmentDescBase::StaticClass(), UPFNobeliskDescBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->GetName().Equals(TEXT("PFDesc_") + Name, ESearchCase::IgnoreCase)) { return Class; }
			}
		}
		for (const TCHAR* Root : { TEXT("/Game/FactoryGame/Resource/Parts/"), TEXT("/Game/FactoryGame/Resource/RawResources/") })
		{
			const FString Path = FString::Printf(TEXT("%s%s/Desc_%s.Desc_%s_C"), Root, *Name, *Name, *Name);
			if (UClass* Class = LoadClass<UFGItemDescriptor>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Class; }
		}
		return nullptr;
	}

	/** Contenu d'un inventaire sur une ligne. */
	FString InventoryText(const UFGInventoryComponent* Inventory)
	{
		if (!Inventory) { return TEXT("—"); }
		TArray<FInventoryStack> Stacks;
		Inventory->GetInventoryStacks(Stacks);
		TArray<FString> Parts;
		for (const FInventoryStack& Stack : Stacks)
		{
			const TSubclassOf<UFGItemDescriptor> Item = Stack.Item.GetItemClass();
			Parts.Add(AmountText(Item, Stack.NumItems) + TEXT(" ") + ItemName(Item));
		}
		return Parts.Num() > 0 ? FString::Join(Parts, TEXT(", ")) : FString(PF_TR(TEXT("vide"), TEXT("empty")));
	}

	struct FCommandHelp { const TCHAR* Name; const TCHAR* French; const TCHAR* English; };

	/** Toutes les commandes du mod, pour /pf_aide. */
	const TArray<FCommandHelp>& AllCommands()
	{
		static const TArray<FCommandHelp> List = {
			{ TEXT("/pf_aide"), TEXT("cette liste"), TEXT("this list") },
			{ TEXT("/pf_verifier [blueprints | <nom>]"), TEXT("contrôle du mod ; Blueprints : parent, connexions selon les recettes, prise, widget, clearance"), TEXT("checks the mod; Blueprints: parent, connections against recipes, power socket, widget, clearance") },
			{ TEXT("/pf_jalon liste | tous | <nom>"), TEXT("débloquer des jalons sans les payer du mod, ou du jeu par numéro (9-5) ou nom"), TEXT("unlock milestones for free: the mod's, or the game's by number (9-5) or name") },
			{ TEXT("/pf_jalon palier <n>"), TEXT("tous les jalons du HUB (jeu + mod) jusqu'au palier n"), TEXT("every HUB milestone (game + mod) up to tier n") },
			{ TEXT("/pf_jalon mam liste | tout | <arbre>"), TEXT("recherches M.A.M. du jeu et du mod (ex. /pf_jalon mam quartz)"), TEXT("M.A.M. research of the game and the mod (e.g. /pf_jalon mam quartz)") },
			{ TEXT("/pf_jalon alternatives"), TEXT("toutes les recettes alternatives (disques durs)"), TEXT("every alternate recipe (hard drives), game and mod") },
			{ TEXT("/pf_kit liste | <nom> [n]"), TEXT("ingrédients pour fabriquer n fois un bâtiment, équipement ou objet (mod ou jeu)"), TEXT("ingredients to make a building, equipment or item n times (mod or game)") },
			{ TEXT("/pf_donner <objet> [n]"), TEXT("donner un objet solide (mod ou jeu)"), TEXT("give a solid item (mod or game)") },
			{ TEXT("/pf_remplir [cycles|carburant]"), TEXT("remplir l'entrée de la machine la plus proche (fluides compris), la centrale électrique (carburant, eau, hélium, aimants) ou le réservoir de froid"), TEXT("fill the input of the nearest machine (fluids included), the power plant (fuel, water, helium, magnets) or the cold reservoir") },
			{ TEXT("/pf_vider"), TEXT("vider la sortie de la machine la plus proche"), TEXT("empty the output of the nearest machine") },
			{ TEXT("/pf_temperature <°C>"), TEXT("imposer la température de la machine qui chauffe la plus proche"), TEXT("set the temperature of the nearest machine producing heat") },
			{ TEXT("/pf_chaleur"), TEXT("chaleur, refroidissement, rendement et réservoir de froid à côté de toi"), TEXT("heat, cooling, efficiency and cold reservoir near you") },
			{ TEXT("/pf_difficulte [facile|difficile|extreme]"), TEXT("mode de chaleur de la partie"), TEXT("heat mode of this game (easy, hard, extreme also work)") },
			{ TEXT("/pf_aspirer [carte|dehors]"), TEXT("simuler l'aspiration par un trou noir"), TEXT("simulate being pulled in by a black hole") },
			{ TEXT("/pf_vitesse <x>"), TEXT("accélérer le temps (1 = normal ; tests de production)"), TEXT("speed up time (1 = normal; production tests)") },
			{ TEXT("/pf_codex"), TEXT("messages du codex du mod, joués ou non"), TEXT("the mod's codex messages, played or not") },
			{ TEXT("/pf_info"), TEXT("tout sur la machine la plus proche : recette, overclock, électricité, chaleur, inventaires"), TEXT("everything about the nearest machine: recipe, overclock, power, heat, inventories") },
			{ TEXT("/pf_reseau"), TEXT("réseau thermique de la machine la plus proche : chaleur, froid, câbles"), TEXT("thermal network of the nearest machine: heat, cooling, cables") },
			{ TEXT("/pf_electricite [reset]"), TEXT("réseau électrique du bâtiment le plus proche ; reset = réarmer le disjoncteur"), TEXT("power grid of the nearest building; reset = reset the fuse") },
			{ TEXT("/pf_overclock <pourcent>"), TEXT("overclock de la machine la plus proche, éclats ajoutés automatiquement"), TEXT("overclock the nearest machine, power shards added automatically") },
			{ TEXT("/pf_recette [nom]"), TEXT("recettes de la machine la plus proche, ou en choisir une"), TEXT("recipes of the nearest machine, or pick one") },
			{ TEXT("/pf_soin"), TEXT("soin complet (tests du gaz du marais, des radiations)"), TEXT("full heal (swamp gas and radiation tests)") },
			{ TEXT("/pf_aller X Y [Z]"), TEXT("téléportation aux coordonnées du jeu (cm, comme Satisfactory Calculator)"), TEXT("teleport to game coordinates (cm, as in Satisfactory Calculator)") },
			{ TEXT("/pf_inventaire vider"), TEXT("vide ton inventaire"), TEXT("empties your inventory") },
			{ TEXT("/pf_points <objet>"), TEXT("points AWESOME d'un objet"), TEXT("AWESOME points of an item") },
			{ TEXT("/pf_traces on|off"), TEXT("traces détaillées du mod dans le log"), TEXT("detailed mod traces in the log") },
			{ TEXT("/pf_stats"), TEXT("bâtiments du mod posés dans la partie"), TEXT("mod buildings placed in this game") },
			{ TEXT("/pf_phases [n]"), TEXT("phases de l'ascenseur ; n = passer à une phase (sauvegarde de test)"), TEXT("Space Elevator phases; n = jump to a phase (test save)") },
			{ TEXT("/pf_arche [montage|depart|faille]"), TEXT("Arche de la phase 6 : état, aperçu du montage, du départ ou de l'ouverture de la faille"), TEXT("Phase 6 Ark: status, preview of the assembly, the departure or the rift opening") },
			{ TEXT("/pf_tp [type] [n]"), TEXT("se téléporter vers un site (lithium, terres rares, hélium)"), TEXT("teleport to a site (lithium, rare earths, helium)") },
			{ TEXT("/pf_zone"), TEXT("région de la carte et brouillard à ta position"), TEXT("map region and fog at your position") },
			{ TEXT("/pf_position, /pf_viser"), TEXT("coordonnées (sites, Blueprints)"), TEXT("coordinates (sites, Blueprints)") },
			{ TEXT("/pf_port [annuler]"), TEXT("port thermique de ce type de machine au point visé"), TEXT("thermal port of this type of machine at the point you aim at") },
			{ TEXT("/pf_son [0-400]"), TEXT("volume des sons des machines du mod en % (100 = normal)"), TEXT("volume of the mod's machine sounds in % (100 = normal)") },
			{ TEXT("/pf_fluide [s|stop]"), TEXT("mesure le réseau de tuyaux visé (contenu, débordements, tuyaux Mk3)"), TEXT("measures the pipe network you aim at (content, overflows, Mk.3 pipes)") },
			{ TEXT("/pf_ajouter, /pf_retirer"), TEXT("poser ou retirer un site"), TEXT("place or remove a site") },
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

EExecutionStatus APFCommand_Aide::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	for (const FCommandHelp& Command : AllCommands())
	{
		Sender->SendChatMessage(PF_PRINTF(TEXT("%s : %s"), TEXT("%s: %s"), Command.Name, PF_TR(Command.French, Command.English)));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_jalon
APFCommand_Jalon::APFCommand_Jalon()
{
	CommandName = TEXT("pf_jalon");
	Usage = LOCTEXT("Usage_Jalon", "/pf_jalon liste | tous | palier <n> | mam liste|tout|<arbre> | alternatives | <nom> : débloque des jalons sans les payer (ex. /pf_jalon fusion, /pf_jalon 9-5, /pf_jalon palier 6, /pf_jalon mam quartz)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Jalon::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(this);
	if (!Player || !Schematics) { return EExecutionStatus::UNCOMPLETED; }
	const FString Wanted = FString::Join(Arguments, TEXT(" ")).ToLower();
	const FString First = Arguments[0].ToLower();
	const FString Rest = Arguments.Num() > 1 ? FString::Join(TArray<FString>(Arguments.GetData() + 1, Arguments.Num() - 1), TEXT(" ")).ToLower() : FString();
	const TArray<UClass*> Mod = ModClasses(UPFSchematicBase::StaticClass());

	TArray<TSubclassOf<UFGSchematic>> All;
	Schematics->GetAllSchematics(All);
	All.RemoveAll([](const TSubclassOf<UFGSchematic>& S) { return !S; });

	if (Wanted == TEXT("liste"))
	{
		int32 Alternates = 0, OwnedAlternates = 0;
		for (UClass* Class : Mod)
		{
			const TSubclassOf<UFGSchematic> Schematic(Class);
			if (UFGSchematic::GetType(Schematic) == ESchematicType::EST_Alternate)
			{
				++Alternates;
				if (Schematics->IsSchematicPurchased(Schematic)) { ++OwnedAlternates; }
				continue;
			}
			Sender->SendChatMessage(FString::Printf(TEXT("%s %s (%s)"), Schematics->IsSchematicPurchased(Schematic) ? TEXT("[x]") : TEXT("[ ]"),
				*UFGSchematic::GetSchematicDisplayName(Schematic).ToString(), *Class->GetName().Replace(TEXT("PFSchematic_"), TEXT("")).Replace(TEXT("PFResearch_"), TEXT("M.A.M. "))));
		}
		Sender->SendChatMessage(FString::Printf(TEXT("Alternatives du mod (disques durs) : %d / %d"), OwnedAlternates, Alternates));
		Sender->SendChatMessage(TEXT("Jeu : /pf_jalon palier <n>, /pf_jalon mam liste, /pf_jalon alternatives, /pf_jalon 9-5"));
		return EExecutionStatus::COMPLETED;
	}

	TArray<TSubclassOf<UFGSchematic>> ToGive;
	FString What;

	if (Wanted == TEXT("tous"))
	{
		for (UClass* Class : Mod) { ToGive.Add(Class); }
		What = TEXT("jalons, recherches et alternatives du mod");
	}
	// /pf_jalon palier <n> : tous les jalons du HUB (jeu + mod) jusqu'au palier n.
	else if (First == TEXT("palier"))
	{
		if (Rest.IsEmpty() || !Rest.IsNumeric())
		{
			Sender->SendChatMessage(TEXT("Usage : /pf_jalon palier <n> (0 à 9, ou 11 avec le mod)"));
			return EExecutionStatus::BAD_ARGUMENTS;
		}
		const int32 MaxTier = FCString::Atoi(*Rest);
		for (const TSubclassOf<UFGSchematic>& S : All)
		{
			const ESchematicType Type = UFGSchematic::GetType(S);
			if ((Type == ESchematicType::EST_Milestone || Type == ESchematicType::EST_Tutorial) && UFGSchematic::GetTechTier(S) <= MaxTier) { ToGive.Add(S); }
		}
		What = FString::Printf(TEXT("jalons du HUB jusqu'au palier %d"), MaxTier);
	}
	// /pf_jalon mam liste | tout | <arbre ou recherche>
	else if (First == TEXT("mam"))
	{
		TArray<TSubclassOf<UFGSchematic>> Research;
		for (const TSubclassOf<UFGSchematic>& S : All) { if (UFGSchematic::GetType(S) == ESchematicType::EST_MAM) { Research.Add(S); } }
		if (Rest.IsEmpty() || Rest == TEXT("liste"))
		{
			TMap<FString, TPair<int32, int32>> Trees; // arbre -> (faites, total)
			for (const TSubclassOf<UFGSchematic>& S : Research)
			{
				TPair<int32, int32>& Count = Trees.FindOrAdd(MamTreeOf(S));
				Count.Value++;
				if (Schematics->IsSchematicPurchased(S)) { Count.Key++; }
			}
			Trees.KeySort([](const FString& A, const FString& B) { return A < B; });
			for (const TPair<FString, TPair<int32, int32>>& Tree : Trees)
			{
				Sender->SendChatMessage(FString::Printf(TEXT("%s : %d / %d recherches faites"), *Tree.Key, Tree.Value.Key, Tree.Value.Value));
			}
			Sender->SendChatMessage(TEXT("/pf_jalon mam tout (sauf XMas), /pf_jalon mam <arbre> (ex. quartz), /pf_jalon mam <recherche>"));
			return EExecutionStatus::COMPLETED;
		}
		for (const TSubclassOf<UFGSchematic>& S : Research)
		{
			const FString Tree = MamTreeOf(S).ToLower();
			if (Rest == TEXT("tout") || Rest == TEXT("tous"))
			{
				if (Tree != TEXT("xmas")) { ToGive.Add(S); }
			}
			else if (Tree.Contains(Rest) || S->GetName().ToLower().Contains(Rest) || UFGSchematic::GetSchematicDisplayName(S).ToString().ToLower().Contains(Rest))
			{
				ToGive.Add(S);
			}
		}
		What = TEXT("recherches M.A.M. (") + Rest + TEXT(")");
	}
	// /pf_jalon alternatives : toutes les recettes alternatives (disques durs).
	else if (Wanted == TEXT("alternatives") || Wanted == TEXT("alt"))
	{
		for (const TSubclassOf<UFGSchematic>& S : All) { if (UFGSchematic::GetType(S) == ESchematicType::EST_Alternate) { ToGive.Add(S); } }
		What = TEXT("recettes alternatives");
	}
	else
	{
		// Un numéro (« 9-5 », « 1 ») ne cherche que les jalons du jeu par numéro : « 1 » débloquait tout ce qui contient un 1.
		bool bNumber = true;
		for (const TCHAR C : Wanted) { if (!FChar::IsDigit(C) && C != TEXT('-')) { bNumber = false; break; } }

		// 1. Jalons du mod : nom exact d'abord (nom court de classe ou nom affiché), sinon nom qui contient le texte.
		if (!bNumber)
		{
			TArray<TSubclassOf<UFGSchematic>> Exact, Partial;
			for (UClass* Class : Mod)
			{
				const FString Short = Class->GetName().ToLower().Replace(TEXT("pfschematic_"), TEXT("")).Replace(TEXT("pfresearch_"), TEXT(""));
				const FString Name = UFGSchematic::GetSchematicDisplayName(TSubclassOf<UFGSchematic>(Class)).ToString().ToLower();
				if (Short == Wanted || Name == Wanted) { Exact.Add(Class); }
				else if (Short.Contains(Wanted) || Name.Contains(Wanted)) { Partial.Add(Class); }
			}
			ToGive = Exact.Num() > 0 ? Exact : Partial;
			if (ToGive.Num() > 4)
			{
				Sender->SendChatMessage(FString::Printf(TEXT("%d jalons du mod pour « %s », sois plus précis :"), ToGive.Num(), *Wanted));
				for (const TSubclassOf<UFGSchematic>& S : ToGive)
				{
					Sender->SendChatMessage(FString::Printf(TEXT("  %s (%s)"), *UFGSchematic::GetSchematicDisplayName(S).ToString(), *S->GetName().Replace(TEXT("PFSchematic_"), TEXT("")).Replace(TEXT("PFResearch_"), TEXT(""))));
				}
				return EExecutionStatus::BAD_ARGUMENTS;
			}
		}
		// 2. Jalon du jeu par son numéro (ex. 9-5) ou son nom d'asset (Schematic_9-5).
		if (ToGive.Num() == 0)
		{
			const FString Asset = Wanted.StartsWith(TEXT("schematic_")) ? Arguments[0] : TEXT("Schematic_") + Arguments[0];
			for (const TSubclassOf<UFGSchematic>& S : All)
			{
				if (S->GetName().Equals(Asset + TEXT("_C"), ESearchCase::IgnoreCase)) { ToGive.Add(S); }
			}
		}
		// 3. N'importe quel jalon ou recherche du jeu par son nom affiché (en jeu) ou son nom d'asset.
		if (ToGive.Num() == 0 && !bNumber)
		{
			for (const TSubclassOf<UFGSchematic>& S : All)
			{
				if (UFGSchematic::GetSchematicDisplayName(S).ToString().ToLower().Contains(Wanted) || S->GetName().ToLower().Contains(Wanted)) { ToGive.Add(S); }
			}
			if (ToGive.Num() > 10)
			{
				Sender->SendChatMessage(FString::Printf(TEXT("%d résultats pour « %s », sois plus précis. Exemples :"), ToGive.Num(), *Wanted));
				for (int32 i = 0; i < 10; ++i)
				{
					Sender->SendChatMessage(FString::Printf(TEXT("  %s (%s)"), *UFGSchematic::GetSchematicDisplayName(ToGive[i]).ToString(), *ToGive[i]->GetName().LeftChop(2)));
				}
				return EExecutionStatus::BAD_ARGUMENTS;
			}
		}
	}

	ToGive.RemoveAll([Schematics](const TSubclassOf<UFGSchematic>& S) { return Schematics->IsSchematicPurchased(S); });
	if (ToGive.Num() == 0)
	{
		Sender->SendChatMessage(What.IsEmpty()
			? FString(TEXT("Aucun jalon trouvé (ou déjà débloqué). /pf_jalon liste, /pf_jalon palier <n>, /pf_jalon mam liste, /pf_jalon alternatives."))
			: FString::Printf(TEXT("Rien à débloquer : %s déjà tous débloqués (ou aucun trouvé)."), *What));
		return What.IsEmpty() ? EExecutionStatus::BAD_ARGUMENTS : EExecutionStatus::COMPLETED;
	}
	ToGive.Sort([](const TSubclassOf<UFGSchematic>& A, const TSubclassOf<UFGSchematic>& B)
	{
		const int32 TA = UFGSchematic::GetTechTier(A), TB = UFGSchematic::GetTechTier(B);
		return TA != TB ? TA < TB : A->GetName() < B->GetName();
	});
	Schematics->GiveAccessToSchematics(ToGive, Player, ESchematicUnlockFlags::Force);
	if (ToGive.Num() <= 10)
	{
		for (const TSubclassOf<UFGSchematic>& S : ToGive)
		{
			Sender->SendChatMessage(FString::Printf(TEXT("Débloqué : %s"), *UFGSchematic::GetSchematicDisplayName(S).ToString()));
		}
	}
	else
	{
		Sender->SendChatMessage(FString::Printf(TEXT("Débloqué : %d %s"), ToGive.Num(), What.IsEmpty() ? TEXT("jalons") : *What));
	}
	for (const TSubclassOf<UFGSchematic>& S : ToGive)
	{
		UE_LOG(LogProjetFusion, Display, TEXT("[Test] /pf_jalon : %s débloqué"), *GetNameSafe(S.Get()));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_kit
APFCommand_Kit::APFCommand_Kit()
{
	CommandName = TEXT("pf_kit");
	Usage = LOCTEXT("Usage_Kit", "/pf_kit liste | <bâtiment, équipement ou objet> [nombre] : ingrédients pour le fabriquer, mod ou jeu (ex. /pf_kit Accumulateur 2, /pf_kit constructeur 10, /pf_kit jetpack)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

namespace
{
	/** Où se fabrique une recette : bâtiment (pistolet de construction), atelier d'équipement, établi, machine. */
	FString KitWhere(TSubclassOf<UFGRecipe> Recipe)
	{
		bool bMachine = false, bBench = false;
		for (const TSubclassOf<UObject>& Producer : UFGRecipe::GetProducedIn(Recipe))
		{
			const FString Name = GetNameSafe(Producer.Get());
			if (Name.Contains(TEXT("BuildGun"))) { return TEXT("bâtiment"); }
			if (Name.Contains(TEXT("Workshop"))) { return TEXT("équipement"); }
			if (Name.Contains(TEXT("WorkBench"))) { bBench = true; }
			else { bMachine = true; }
		}
		return bMachine ? TEXT("machine") : bBench ? TEXT("établi") : TEXT("?");
	}

	/** Nom court d'une recette : nom affiché + son premier produit, et le nom d'asset. */
	FString KitLabel(TSubclassOf<UFGRecipe> Recipe)
	{
		FString Name = Recipe->GetName();
		Name.RemoveFromEnd(TEXT("_C"));
		return FString::Printf(TEXT("%s [%s] (%s)"), *UFGRecipe::GetRecipeName(Recipe).ToString(), *KitWhere(Recipe), *Name);
	}

	/** Toutes les recettes chargées (jeu + mod) qui ont des ingrédients, hors personnalisation. */
	TArray<TSubclassOf<UFGRecipe>> KitRecipes(const UObject* Context)
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(UFGRecipe::StaticClass(), Classes);
		TArray<TSubclassOf<UFGRecipe>> Recipes;
		for (UClass* Class : Classes)
		{
			if (!Class || Class->HasAnyClassFlags(CLASS_Abstract) || Class->IsChildOf(UFGCustomizationRecipe::StaticClass())) { continue; }
			const FString Name = Class->GetName();
			if (Name.StartsWith(TEXT("SKEL_")) || Name.StartsWith(TEXT("REINST_")) || Name.StartsWith(TEXT("Default__"))) { continue; }
			if (UFGRecipe::GetIngredients(Context, Class).Num() == 0) { continue; }
			Recipes.Add(Class);
		}
		Recipes.Sort([](const TSubclassOf<UFGRecipe>& A, const TSubclassOf<UFGRecipe>& B) { return A->GetName() < B->GetName(); });
		return Recipes;
	}
}

EExecutionStatus APFCommand_Kit::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
	if (!Inventory) { return EExecutionStatus::UNCOMPLETED; }

	// Le dernier argument est le nombre s'il est numérique ; le reste est le nom (plusieurs mots possibles).
	TArray<FString> Words = Arguments;
	int32 Count = 1;
	if (Words.Num() > 1 && Words.Last().IsNumeric())
	{
		Count = FMath::Clamp(FCString::Atoi(*Words.Last()), 1, 1000);
		Words.Pop();
	}
	const FString Wanted = FString::Join(Words, TEXT(" ")).ToLower();

	if (Wanted == TEXT("liste"))
	{
		TArray<UClass*> Builds = ModClasses(UPFRecipeBase::StaticClass());
		TArray<FString> Names;
		for (UClass* Class : Builds) { if (Class->GetName().StartsWith(TEXT("PFBuild_"))) { Names.Add(Class->GetName().RightChop(8)); } }
		Sender->SendChatMessage(TEXT("Bâtiments du mod : ") + FString::Join(Names, TEXT(", ")));
		Sender->SendChatMessage(TEXT("Jeu et mod : /pf_kit <nom en jeu> (ex. constructeur, jetpack, plaque de fer) ; plusieurs résultats → liste."));
		return EExecutionStatus::COMPLETED;
	}

	// Ordre de recherche : nom exact (recette, produit, asset), puis nom qui contient le texte.
	const TArray<TSubclassOf<UFGRecipe>> Recipes = KitRecipes(this);
	TArray<TSubclassOf<UFGRecipe>> Exact, Partial;
	for (const TSubclassOf<UFGRecipe>& Recipe : Recipes)
	{
		TArray<FString> Keys;
		Keys.Add(UFGRecipe::GetRecipeName(Recipe).ToString().ToLower());
		FString Asset = Recipe->GetName().ToLower();
		Asset.RemoveFromEnd(TEXT("_c"));
		Keys.Add(Asset);
		Keys.Add(Asset.Replace(TEXT("pfbuild_"), TEXT("")).Replace(TEXT("pfrecipe_"), TEXT("")).Replace(TEXT("recipe_"), TEXT("")));
		for (const FItemAmount& Product : UFGRecipe::GetProducts(Recipe)) { Keys.Add(ItemName(Product.ItemClass).ToLower()); }
		if (Keys.Contains(Wanted)) { Exact.Add(Recipe); continue; }
		for (const FString& Key : Keys) { if (Key.Contains(Wanted)) { Partial.Add(Recipe); break; } }
	}
	TArray<TSubclassOf<UFGRecipe>>& Matches = Exact.Num() > 0 ? Exact : Partial;
	// Plusieurs recettes exactes (ex. plaque de fer : constructeur et établi, ou alternatives) : la standard d'abord.
	if (Matches.Num() > 1)
	{
		TArray<TSubclassOf<UFGRecipe>> Standard = Matches.FilterByPredicate([](const TSubclassOf<UFGRecipe>& R) { return !R->GetName().Contains(TEXT("Alternate")); });
		if (Standard.Num() == 1) { Matches = Standard; }
	}
	if (Matches.Num() == 0)
	{
		Sender->SendChatMessage(FString::Printf(TEXT("Aucune recette pour « %s ». Essaie le nom affiché en jeu ou un morceau (ex. /pf_kit foreuse)."), *Wanted));
		return EExecutionStatus::BAD_ARGUMENTS;
	}
	if (Matches.Num() > 1)
	{
		Sender->SendChatMessage(FString::Printf(TEXT("%d recettes pour « %s », précise (nom exact ou nom d'asset) :"), Matches.Num(), *Wanted));
		for (int32 i = 0; i < FMath::Min(Matches.Num(), 12); ++i) { Sender->SendChatMessage(TEXT("  ") + KitLabel(Matches[i])); }
		if (Matches.Num() > 12) { Sender->SendChatMessage(FString::Printf(TEXT("  … et %d autres"), Matches.Num() - 12)); }
		return EExecutionStatus::BAD_ARGUMENTS;
	}

	const TSubclassOf<UFGRecipe> Recipe = Matches[0];
	Sender->SendChatMessage(FString::Printf(TEXT("Kit × %d : %s"), Count, *KitLabel(Recipe)));
	int32 Missing = 0;
	for (const FItemAmount& Cost : UFGRecipe::GetIngredients(this, Recipe))
	{
		const int32 Needed = Cost.Amount * Count;
		if (UFGItemDescriptor::GetForm(Cost.ItemClass) != EResourceForm::RF_SOLID)
		{
			Sender->SendChatMessage(FString::Printf(TEXT("%s %s : fluide, non donné (/pf_remplir sur la machine)"), *AmountText(Cost.ItemClass, Needed), *ItemName(Cost.ItemClass)));
			continue;
		}
		const int32 Added = Inventory->AddStack(FInventoryStack(Needed, Cost.ItemClass), true);
		Missing += Needed - Added;
		Sender->SendChatMessage(FString::Printf(TEXT("%d / %d %s"), Added, Needed, *ItemName(Cost.ItemClass)));
	}
	if (Missing > 0) { Sender->SendChatMessage(FString::Printf(TEXT("Inventaire plein : %d objet(s) non donné(s) (/pf_inventaire vider)"), Missing)); }
	UE_LOG(LogProjetFusion, Display, TEXT("[Test] /pf_kit : %s x%d"), *GetNameSafe(Recipe.Get()), Count);
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_remplir
APFCommand_Remplir::APFCommand_Remplir()
{
	CommandName = TEXT("pf_remplir");
	Usage = LOCTEXT("Usage_Remplir", "/pf_remplir [cycles] : remplit l'entrée de la machine la plus proche (5 cycles par défaut) ; centrale électrique : /pf_remplir [carburant] ; réservoir de froid : /pf_remplir [pourcent]");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

namespace
{
	/** Remplit une case à ras bord et l'annonce. Faux si la centrale refuse l'objet. */
	bool FillSlot(UCommandSender* Sender, UFGInventoryComponent* Inventory, int32 Index, TSubclassOf<UFGItemDescriptor> Item)
	{
		if (!Item || !Inventory->IsValidIndex(Index)) { return false; }
		FInventoryStack Current;
		const int32 Before = Inventory->GetStackFromIndex(Index, Current) ? Current.NumItems : 0;
		const int32 Room = Inventory->GetSlotSize(Index, Item) - Before;
		const int32 Added = Room > 0 ? Inventory->AddStackToIndex(Index, FInventoryStack(Room, Item), true) : 0;
		if (Room > 0 && Added <= 0) { return false; }
		Sender->SendChatMessage(Added > 0 ? FString::Printf(TEXT("+%s %s"), *AmountText(Item, Added), *ItemName(Item)) : FString::Printf(TEXT("%s : déjà plein"), *ItemName(Item)));
		return true;
	}

	/** Centrale à carburant, du jeu ou du mod (2026-12-25, demande de tktoma) : carburant, eau ou hélium, aimants de la fusion. */
	bool FillGenerator(UCommandSender* Sender, AFGBuildableGeneratorFuel* Generator, const FString& FuelName)
	{
		UFGInventoryComponent* Inventory = Generator->GetFuelInventory();
		if (!Inventory || Inventory->GetSizeLinear() <= 0) { Sender->SendChatMessage(TEXT("Cette centrale n'est pas encore prête, réessayez.")); return false; }
		const int32 FuelIndex = Generator->GetFuelInventoryIndex();
		FInventoryStack InSlot;
		const bool bHasFuel = Inventory->IsValidIndex(FuelIndex) && Inventory->GetStackFromIndex(FuelIndex, InSlot) && InSlot.HasItems();

		// Carburant demandé, sinon celui de la case, sinon le dernier brûlé, sinon le premier que la centrale accepte.
		TSubclassOf<UFGItemDescriptor> Fuel;
		if (!FuelName.IsEmpty() && !FuelName.IsNumeric())
		{
			TArray<FString> Names;
			for (const TSoftClassPtr<UFGItemDescriptor>& Accepted : Generator->GetDefaultFuelClasses())
			{
				FString Name = Accepted.GetAssetName();
				Name.RemoveFromEnd(TEXT("_C"));
				Name.RemoveFromStart(TEXT("PFDesc_"));
				Name.RemoveFromStart(TEXT("Desc_"));
				if (Name.Equals(FuelName, ESearchCase::IgnoreCase)) { Fuel = Accepted.LoadSynchronous(); break; }
				Names.Add(Name);
			}
			if (!Fuel)
			{
				Sender->SendChatMessage(FString::Printf(TEXT("Carburant inconnu ici : %s. Acceptés : %s"), *FuelName, *FString::Join(Names, TEXT(", "))));
				return false;
			}
		}
		else if (bHasFuel) { Fuel = InSlot.Item.GetItemClass(); }
		else { Fuel = Generator->GetCurrentFuelClass(); }
		if (!Fuel)
		{
			for (const TSoftClassPtr<UFGItemDescriptor>& Accepted : Generator->GetDefaultFuelClasses())
			{
				Fuel = Accepted.LoadSynchronous();
				if (Fuel) { break; }
			}
		}
		if (bHasFuel && InSlot.Item.GetItemClass() != Fuel) { Inventory->RemoveAllFromIndex(FuelIndex); }

		bool bOk = FillSlot(Sender, Inventory, FuelIndex, Fuel);
		if (!bOk) { Sender->SendChatMessage(FString::Printf(TEXT("%s : carburant refusé par la centrale (pas encore débloqué ?)"), *ItemName(Fuel))); }
		if (Generator->GetRequiresSupplementalResource() && !FillSlot(Sender, Inventory, Generator->GetSupplementalResourceInventoryIndex(), Generator->GetSupplementalResourceClass()))
		{
			Sender->SendChatMessage(FString::Printf(TEXT("%s : refusé par la centrale"), *ItemName(Generator->GetSupplementalResourceClass())));
			bOk = false;
		}
		if (APFFusionReactor* Fusion = Cast<APFFusionReactor>(Generator))
		{
			const int32 Magnets = Fusion->DebugFillMagnets();
			Sender->SendChatMessage(FString::Printf(TEXT("+%d aimant(s) supraconducteur(s), %d en réserve"), Magnets, Fusion->GetMagnetCount()));
		}
		return bOk;
	}
}

EExecutionStatus APFCommand_Remplir::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory* Factory)
	{
		return Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<AFGBuildableGeneratorFuel>() || Factory->IsA<APFColdReservoir>();
	});
	if (!Target) { Sender->SendChatMessage(TEXT("Aucune machine à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }

	if (APFColdReservoir* Reservoir = Cast<APFColdReservoir>(Target))
	{
		const float Percent = Arguments.IsValidIndex(0) ? FCString::Atof(*Arguments[0]) : 100.f;
		Reservoir->DebugSetFill(Percent / 100.f);
		Sender->SendChatMessage(FString::Printf(TEXT("Réservoir de froid rempli à %.0f %%"), Reservoir->GetFillRatio() * 100.f));
		return EExecutionStatus::COMPLETED;
	}
	if (AFGBuildableGeneratorFuel* Generator = Cast<AFGBuildableGeneratorFuel>(Target))
	{
		return FillGenerator(Sender, Generator, Arguments.IsValidIndex(0) ? Arguments[0] : FString()) ? EExecutionStatus::COMPLETED : EExecutionStatus::UNCOMPLETED;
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

EExecutionStatus APFCommand_Vider::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Temperature::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Aspirer::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Vitesse::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	const float Speed = FMath::Clamp(FCString::Atof(*Arguments[0].Replace(TEXT(","), TEXT("."))), 0.1f, 20.f);
	UGameplayStatics::SetGlobalTimeDilation(this, Speed);
	Sender->SendChatMessage(FString::Printf(TEXT("Vitesse du temps : x%.1f%s"), Speed, Speed != 1.f ? TEXT(" (remets /pf_vitesse 1 avant de jouer normalement)") : TEXT("")));
	UE_LOG(LogProjetFusion, Display, TEXT("[Test] /pf_vitesse %.1f"), Speed);
	return EExecutionStatus::COMPLETED;
}

namespace
{
	/** Résultat du contrôle d'un Blueprint de bâtiment du mod. */
	struct FPFBlueprintCheck
	{
		FString Name;
		bool bExists = false;
		bool bFromWorld = false;
		TArray<FString> Errors;
		TArray<FString> Warnings;
		TArray<FString> Info;
	};

	/** Classe C++ attendue comme parent de chaque Blueprint (voir SUIVI_PROJET, « Bâtiments »). */
	UClass* PFExpectedParent(const FString& Name)
	{
		if (Name == TEXT("Radiateur")) { return APFRadiator::StaticClass(); }
		if (Name == TEXT("ReservoirFroid")) { return APFColdReservoir::StaticClass(); }
		if (Name == TEXT("Refroidisseur")) { return APFFluidCooler::StaticClass(); }
		if (Name == TEXT("TourRefroidissement")) { return APFCoolingTower::StaticClass(); }
		if (Name == TEXT("TurbineVapeur")) { return APFSteamTurbine::StaticClass(); }
		if (Name == TEXT("CollecteurGaz")) { return APFGasCollector::StaticClass(); }
		if (Name == TEXT("Cheminee")) { return APFGasVent::StaticClass(); }
		if (Name == TEXT("ChambreIrradiation")) { return APFIrradiationChamber::StaticClass(); }
		if (Name == TEXT("ModuleForeuse")) { return APFDrillModule::StaticClass(); }
		if (Name == TEXT("ModuleForeuseMk2")) { return APFDrillModuleMk2::StaticClass(); }
		if (Name == TEXT("ModuleForeuseMk3")) { return APFDrillModuleMk3::StaticClass(); }
		if (Name == TEXT("ModuleExtracteurMk1")) { return APFExtractorModuleMk1::StaticClass(); }
		if (Name == TEXT("ModuleExtracteurMk2")) { return APFExtractorModuleMk2::StaticClass(); }
		if (Name == TEXT("ForeuseLaser") || Name == TEXT("ExtracteurLaser")) { return AFGBuildableResourceExtractor::StaticClass(); }
		if (Name == TEXT("PiegeMagnetique")) { return APFMagneticTrap::StaticClass(); }
		if (Name == TEXT("CatapulteOrbitale")) { return APFOrbitalCatapult::StaticClass(); }
		if (Name == TEXT("ConvoyeurMagnetique")) { return AFGBuildableConveyorBase::StaticClass(); }
		if (Name == TEXT("CentraleFusion")) { return APFFusionReactor::StaticClass(); }
		if (Name == TEXT("GareMk2")) { return AFGBuildableRailroadStation::StaticClass(); }
		if (Name == TEXT("QuaiFretMk2") || Name == TEXT("QuaiFluideMk2")) { return AFGBuildableTrainPlatformCargo::StaticClass(); }
		if (Name == TEXT("Accumulateur")) { return AFGBuildableManufacturerVariablePower::StaticClass(); }
		if (Name == TEXT("MachineTri") || Name == TEXT("Electrolyseur")) { return AFGBuildableManufacturer::StaticClass(); }
		if (Name == TEXT("CableThermiqueMk1")) { return APFThermalCableMk1::StaticClass(); }
		if (Name == TEXT("CableThermiqueMk2")) { return APFThermalCableMk2::StaticClass(); }
		if (Name == TEXT("CableThermiqueMk3")) { return APFThermalCableMk3::StaticClass(); }
		if (Name.StartsWith(TEXT("TuyauMk3"))) { return AFGBuildablePipeline::StaticClass(); }
		if (Name == TEXT("SupportCable")) { return APFThermalSupport::StaticClass(); }
		if (Name == TEXT("FusionneurThermique")) { return APFThermalJunction::StaticClass(); }
		if (Name.StartsWith(TEXT("SupportCable"))) { return AFGBuildable::StaticClass(); }
		return AFGBuildable::StaticClass();
	}

	/** Bâtiments qui doivent avoir une prise électrique (consommation imposée par le code, ou générateur). */
	bool PFNeedsPower(const FString& Name)
	{
		static const TArray<FString> Powered = { TEXT("Radiateur"), TEXT("Refroidisseur"), TEXT("TourRefroidissement"), TEXT("TurbineVapeur"),
			TEXT("CollecteurGaz"), TEXT("Cheminee"), TEXT("MachineTri"), TEXT("Electrolyseur"), TEXT("ChambreIrradiation"), TEXT("CentraleFusion"), TEXT("Accumulateur"),
			TEXT("ForeuseLaser"), TEXT("ExtracteurLaser"), TEXT("PiegeMagnetique"), TEXT("CatapulteOrbitale"),
			TEXT("GareMk2"), TEXT("QuaiFretMk2"), TEXT("QuaiFluideMk2") };
		return Powered.Contains(Name);
	}

	/** Composants du bâtiment : ceux d'un exemplaire posé dans la partie s'il y en a un, sinon les modèles du Blueprint. */
	TArray<UActorComponent*> PFBlueprintComponents(UWorld* World, UClass* Class, bool& bFromWorld, FTransform& ActorTransform)
	{
		TArray<UActorComponent*> Components;
		bFromWorld = false;
		ActorTransform = FTransform::Identity;
		if (World)
		{
			for (TActorIterator<AActor> It(World, Class); It; ++It)
			{
				if (It->GetClass() != Class) { continue; }
				It->GetComponents(Components);
				ActorTransform = It->GetActorTransform();
				bFromWorld = true;
				return Components;
			}
		}
		for (UClass* C = Class; C; C = C->GetSuperClass())
		{
			const UBlueprintGeneratedClass* BP = Cast<UBlueprintGeneratedClass>(C);
			if (!BP || !BP->SimpleConstructionScript) { continue; }
			for (USCS_Node* Node : BP->SimpleConstructionScript->GetAllNodes())
			{
				if (Node && Node->ComponentTemplate) { Components.Add(Node->ComponentTemplate); }
			}
		}
		if (AActor* CDO = Class->GetDefaultObject<AActor>())
		{
			TArray<UActorComponent*> Native;
			CDO->GetComponents(Native);
			for (UActorComponent* Component : Native) { Components.AddUnique(Component); }
		}
		return Components;
	}

	/** Position d'un composant dans le repère du bâtiment (cm). */
	FVector PFLocalLocation(const UActorComponent* Component, bool bFromWorld, const FTransform& ActorTransform)
	{
		const USceneComponent* Scene = Cast<USceneComponent>(Component);
		if (!Scene) { return FVector::ZeroVector; }
		return bFromWorld ? ActorTransform.InverseTransformPosition(Scene->GetComponentLocation()) : Scene->GetRelativeLocation();
	}

	FPFBlueprintCheck PFCheckBlueprint(const UObject* Context, UClass* DescClass)
	{
		FPFBlueprintCheck Check;
		Check.Name = DescClass->GetName().RightChop(8); // PFDescB_<Nom>
		UClass* Build = UFGBuildingDescriptor::GetBuildableClass(TSubclassOf<UFGBuildingDescriptor>(DescClass));
		if (!Build)
		{
			Check.Errors.Add(FString::Printf(TEXT("Blueprint manquant (Buildings/%s/Build_%s)"), *Check.Name, *Check.Name));
			return Check;
		}
		Check.bExists = true;

		// 1. Classe parente.
		UClass* Parent = PFExpectedParent(Check.Name);
		if (!Build->IsChildOf(Parent))
		{
			Check.Errors.Add(FString::Printf(TEXT("classe parente : %s, attendu %s (Class Settings > Parent Class)"), *GetNameSafe(Build->GetSuperClass()), *Parent->GetName()));
		}
		if (Check.Name.StartsWith(TEXT("TuyauMk3")))
		{
			const bool bNoIndicator = Check.Name.EndsWith(TEXT("SansIndicateur"));
			const FString Super = GetNameSafe(Build->GetSuperClass());
			const bool bGood = bNoIndicator ? Super.Contains(TEXT("NoIndicator")) : (Super.Contains(TEXT("PipelineMK2")) && !Super.Contains(TEXT("NoIndicator")));
			if (!bGood) { Check.Errors.Add(FString::Printf(TEXT("parent : %s, attendu Build_PipelineMK2%s"), *Super, bNoIndicator ? TEXT("_NoIndicator") : TEXT(""))); }
			return Check; // tuyaux : le reste vient du tuyau du jeu
		}
		if (Build->IsChildOf(APFThermalCable::StaticClass())) { return Check; }
		// Enfants d'un bâtiment du jeu (2026-12-12) : seul le parent compte, le reste vient du jeu.
		{
			const FString Super = GetNameSafe(Build->GetSuperClass());
			const TCHAR* Wanted = Check.Name == TEXT("ForeuseLaser") ? TEXT("Build_MinerMk3")
				: Check.Name == TEXT("ExtracteurLaser") ? TEXT("Build_OilPump")
				: Check.Name == TEXT("ConvoyeurMagnetique") ? TEXT("Build_ConveyorBeltMk1")
				: Check.Name == TEXT("GareMk2") ? TEXT("Build_TrainStation")
				: Check.Name == TEXT("QuaiFretMk2") ? TEXT("Build_TrainDockingStation_C")
				: Check.Name == TEXT("QuaiFluideMk2") ? TEXT("Build_TrainDockingStationLiquid") : nullptr;
			if (Wanted)
			{
				if (!Super.StartsWith(Wanted)) { Check.Errors.Add(FString::Printf(TEXT("parent : %s, attendu %s"), *Super, Wanted)); }
				// Quais Mk2 (23/12) : les 4 raccords en plus, faits par Outils/pf_trains.py.
				if (Check.Name.StartsWith(TEXT("Quai")))
				{
					bool bPlaced = false;
					FTransform Place;
					int32 Inputs = 0, Outputs = 0;
					for (const UActorComponent* Component : PFBlueprintComponents(Context->GetWorld(), Build, bPlaced, Place))
					{
						if (const UFGFactoryConnectionComponent* Belt = Cast<UFGFactoryConnectionComponent>(Component))
						{
							(Belt->GetDirection() == EFactoryConnectionDirection::FCD_INPUT ? Inputs : Outputs)++;
						}
						else if (const UFGPipeConnectionComponent* Pipe = Cast<UFGPipeConnectionComponent>(Component))
						{
							(Pipe->GetPipeConnectionType() == EPipeConnectionType::PCT_CONSUMER ? Inputs : Outputs)++;
						}
					}
					Check.Info.Add(FString::Printf(TEXT("%d entrée(s), %d sortie(s)"), Inputs, Outputs));
					if (Inputs != 4 || Outputs != 4) { Check.Errors.Add(FString::Printf(TEXT("%d entrée(s) et %d sortie(s), attendu 4 et 4 (lancer Outils/pf_trains.py dans l'éditeur)"), Inputs, Outputs)); }
				}
				return Check;
			}
		}
		// Modules : l'hologramme qui les colle à la foreuse.
		if (Build->IsChildOf(APFDrillModule::StaticClass()))
		{
			const FClassProperty* Holo = FindFProperty<FClassProperty>(Build, TEXT("mHologramClass"));
			const UClass* HoloClass = Holo ? Cast<UClass>(Holo->GetObjectPropertyValue_InContainer(Build->GetDefaultObject())) : nullptr;
			if (Holo && (!HoloClass || !HoloClass->IsChildOf(APFDrillModuleHologram::StaticClass())))
			{
				Check.Errors.Add(FString::Printf(TEXT("hologramme : %s, attendu PFDrillModuleHologram (Class Defaults > Hologram Class)"), *GetNameSafe(HoloClass)));
			}
		}

		// 2. Composants.
		bool bFromWorld = false;
		FTransform ActorTransform;
		const TArray<UActorComponent*> Components = PFBlueprintComponents(Context->GetWorld(), Build, bFromWorld, ActorTransform);
		Check.bFromWorld = bFromWorld;
		int32 BeltIn = 0, BeltOut = 0, BeltAny = 0, PipeIn = 0, PipeOut = 0, PipeAny = 0, Power = 0, Thermal = 0, Meshes = 0;
		const UActorComponent* PowerComponent = nullptr;
		for (const UActorComponent* Component : Components)
		{
			if (const UFGFactoryConnectionComponent* Belt = Cast<UFGFactoryConnectionComponent>(Component))
			{
				const EFactoryConnectionDirection Dir = Belt->GetDirection();
				(Dir == EFactoryConnectionDirection::FCD_INPUT ? BeltIn : Dir == EFactoryConnectionDirection::FCD_OUTPUT ? BeltOut : BeltAny)++;
			}
			else if (const UFGPipeConnectionComponent* Pipe = Cast<UFGPipeConnectionComponent>(Component))
			{
				const EPipeConnectionType Type = Pipe->GetPipeConnectionType();
				(Type == EPipeConnectionType::PCT_CONSUMER ? PipeIn : Type == EPipeConnectionType::PCT_PRODUCER ? PipeOut : PipeAny)++;
			}
			else if (Cast<UPFThermalConnection>(Component) || Component->IsA(UFGPipeConnectionComponentBase::StaticClass())) { ++Thermal; }
			if (Cast<UFGPowerConnectionComponent>(Component)) { ++Power; PowerComponent = Component; }
			if (const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component)) { if (Mesh->GetStaticMesh()) { ++Meshes; } }
		}
		Check.Info.Add(FString::Printf(TEXT("tapis %d entrée(s) / %d sortie(s), tuyaux %d consumer / %d producer, prise %d, port thermique %d, mesh %d (%s)"),
			BeltIn, BeltOut, PipeIn, PipeOut, Power, Thermal, Meshes, bFromWorld ? TEXT("bâtiment posé") : TEXT("Blueprint")));

		if (PipeAny > 0) { Check.Errors.Add(FString::Printf(TEXT("%d connexion(s) tuyau en « Any » : mettre Consumer ou Producer"), PipeAny)); }
		if (BeltAny > 0) { Check.Warnings.Add(FString::Printf(TEXT("%d connexion(s) tapis en « Any » : mettre Input ou Output"), BeltAny)); }
		if (PFNeedsPower(Check.Name) && Power == 0) { Check.Errors.Add(TEXT("pas de prise électrique (FGPowerConnectionComponent)")); }
		if (!PFNeedsPower(Check.Name) && Power > 0) { Check.Warnings.Add(TEXT("prise électrique inutile (ce bâtiment ne consomme rien)")); }
		// Câbles de machine à machine (recherche « Upgraded Power Connectors » du M.A.M.) : seulement sur un bâtiment posé.
		if (const UFGPowerConnectionComponent* Plug = bFromWorld ? Cast<UFGPowerConnectionComponent>(PowerComponent) : nullptr)
		{
			const AFGUnlockSubsystem* Unlocks = AFGUnlockSubsystem::Get(Context->GetWorld());
			const bool bChain = Unlocks && Unlocks->IsCircuitDaisyChainingUnlocked();
			const int32 MaxWires = Plug->GetMaxNumConnections();
			if (!Plug->IsHidden())
			{
				Check.Info.Add(FString::Printf(TEXT("câbles électriques : %d sur %d (recherche « Upgraded Power Connectors » %s)"),
					Plug->GetNumConnections(), MaxWires, bChain ? TEXT("faite") : TEXT("pas encore faite")));
				if (bChain && MaxWires < 2) { Check.Errors.Add(TEXT("un seul câble électrique possible alors que la recherche du M.A.M. est faite")); }
			}
		}
		// Mesh : composant Static Mesh, ou instances légères du jeu (supports, poteaux : Instance Data).
		const AFGBuildable* BuildCDO = Build->GetDefaultObject<AFGBuildable>();
		// Support au sol (poteau de tuyau du jeu) : ses meshes sont créés à la pose, selon la hauteur ; rien à lire dans le Blueprint.
		const bool bPole = Build->IsChildOf(APFThermalSupport::StaticClass());
		if (Meshes == 0 && !bPole && !(BuildCDO && BuildCDO->GetLightweightInstanceData())) { Check.Warnings.Add(TEXT("aucun mesh visible")); }
		if (Check.Name.StartsWith(TEXT("SupportCable")) || Check.Name == TEXT("FusionneurThermique"))
		{
			if (Thermal == 0) { Check.Errors.Add(TEXT("aucun point d'accroche pour les câbles (PFThermalConnection)")); }
		}

		// 3. Entrées / sorties demandées par les recettes de la machine.
		int32 NeedBeltIn = 0, NeedBeltOut = 0, NeedPipeIn = 0, NeedPipeOut = 0, RecipeCount = 0;
		for (const TSubclassOf<UFGRecipe>& Recipe : KitRecipes(Context))
		{
			if (!UFGRecipe::GetProducedIn(Recipe).ContainsByPredicate([Build](const TSubclassOf<UObject>& P) { return P.Get() == Build; })) { continue; }
			++RecipeCount;
			int32 SI = 0, SO = 0, FI = 0, FO = 0;
			for (const FItemAmount& A : UFGRecipe::GetIngredients(Context, Recipe)) { (UFGItemDescriptor::GetForm(A.ItemClass) == EResourceForm::RF_SOLID ? SI : FI)++; }
			for (const FItemAmount& A : UFGRecipe::GetProducts(Recipe)) { (UFGItemDescriptor::GetForm(A.ItemClass) == EResourceForm::RF_SOLID ? SO : FO)++; }
			NeedBeltIn = FMath::Max(NeedBeltIn, SI); NeedBeltOut = FMath::Max(NeedBeltOut, SO);
			NeedPipeIn = FMath::Max(NeedPipeIn, FI); NeedPipeOut = FMath::Max(NeedPipeOut, FO);
		}
		if (RecipeCount > 0)
		{
			auto Compare = [&Check](const TCHAR* What, int32 Have, int32 Need)
			{
				if (Have < Need) { Check.Errors.Add(FString::Printf(TEXT("%s : %d, les recettes en demandent jusqu'à %d"), What, Have, Need)); }
			};
			Compare(TEXT("entrées tapis"), BeltIn, NeedBeltIn);
			Compare(TEXT("sorties tapis"), BeltOut, NeedBeltOut);
			Compare(TEXT("entrées tuyau (Consumer)"), PipeIn, NeedPipeIn);
			Compare(TEXT("sorties tuyau (Producer)"), PipeOut, NeedPipeOut);
			Check.Info.Add(FString::Printf(TEXT("%d recette(s) : max %d/%d tapis, %d/%d tuyaux (entrées/sorties)"), RecipeCount, NeedBeltIn, NeedBeltOut, NeedPipeIn, NeedPipeOut));
		}

		// 4. Réglages du Blueprint (lus par réflexion : propriétés protégées du jeu).
		const AActor* CDO = Build->GetDefaultObject<AActor>();
		const bool bMachine = Build->IsChildOf(AFGBuildableManufacturer::StaticClass()) || Build->IsChildOf(APFFusionReactor::StaticClass());
		if (const FBoolProperty* Useable = FindFProperty<FBoolProperty>(Build, TEXT("mIsUseable")))
		{
			if (bMachine && !Useable->GetPropertyValue_InContainer(CDO)) { Check.Errors.Add(TEXT("Is Useable décoché : impossible d'ouvrir la machine")); }
		}
		if (const FSoftClassProperty* Widget = FindFProperty<FSoftClassProperty>(Build, TEXT("mInteractWidgetSoftClass")))
		{
			const FSoftObjectPtr& Value = Widget->GetPropertyValue_InContainer(CDO);
			const FString WidgetName = Value.ToSoftObjectPath().GetAssetName();
			if (bMachine && Value.IsNull()) { Check.Errors.Add(TEXT("Interact Widget Class vide")); }
			else if (Build->IsChildOf(AFGBuildableManufacturer::StaticClass()) && !WidgetName.Contains(TEXT("Manufacturing"))) { Check.Warnings.Add(FString::Printf(TEXT("widget %s, attendu Widget_Manufacturing"), *WidgetName)); }
			else if (Build->IsChildOf(APFFusionReactor::StaticClass()) && !WidgetName.Contains(TEXT("Generator"))) { Check.Warnings.Add(FString::Printf(TEXT("widget %s, attendu Widget_Generator"), *WidgetName)); }
			if (!Value.IsNull()) { Check.Info.Add(TEXT("widget ") + WidgetName); }
		}
		if (const AFGBuildableFactory* Factory = Cast<AFGBuildableFactory>(CDO))
		{
			if (Build->IsChildOf(AFGBuildableManufacturer::StaticClass()) && !Factory->GetCanChangePotential()) { Check.Warnings.Add(TEXT("Can Change Potential décoché : pas d'overclock")); }
		}
		if (const FObjectProperty* Curve = FindFProperty<FObjectProperty>(Build, TEXT("mPowerConsumptionCurve")))
		{
			if (!Curve->GetObjectPropertyValue_InContainer(CDO)) { Check.Errors.Add(TEXT("courbe d'électricité variable vide (Power Consumption Curve)")); }
		}
		// Clearance : boîte des meshes du bâtiment (posé, sinon modèles du Blueprint) comparée à la Clearance Data.
		{
			FBox MeshBox(ForceInit);
			if (bFromWorld)
			{
				for (TActorIterator<AActor> It(Context->GetWorld(), Build); It; ++It)
				{
					if (It->GetClass() == Build) { MeshBox = It->CalculateComponentsBoundingBoxInLocalSpace(true); break; }
				}
			}
			else
			{
				for (const UActorComponent* Component : Components)
				{
					const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
					if (!Mesh || !Mesh->GetStaticMesh()) { continue; }
					MeshBox += Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(Mesh->GetRelativeTransform());
				}
			}
			FBox ClearBox(ForceInit);
			int32 ClearCount = 0;
			if (const FArrayProperty* Clearance = FindFProperty<FArrayProperty>(Build, TEXT("mClearanceData")))
			{
				const TArray<FFGClearanceData>* Data = Clearance->ContainerPtrToValuePtr<TArray<FFGClearanceData>>(const_cast<AActor*>(CDO));
				for (const FFGClearanceData& Entry : *Data)
				{
					if (!Entry.IsValid()) { continue; }
					ClearBox += Entry.GetTransformedClearanceBox();
					++ClearCount;
				}
			}
			const bool bNoClearance = Check.Name.StartsWith(TEXT("SupportCable")) || Check.Name == TEXT("FusionneurThermique");
			auto BoxText = [](const FBox& B) { return FString::Printf(TEXT("Min (%.0f, %.0f, %.0f), Max (%.0f, %.0f, %.0f)"), B.Min.X, B.Min.Y, B.Min.Z, B.Max.X, B.Max.Y, B.Max.Z); };
			if (MeshBox.IsValid) { Check.Info.Add(TEXT("meshes : ") + BoxText(MeshBox)); }
			if (ClearCount > 0) { Check.Info.Add(FString::Printf(TEXT("clearance (%d boîte(s)) : %s"), ClearCount, *BoxText(ClearBox))); }
			if (!bNoClearance)
			{
				bool bClearanceIssue = ClearCount == 0;
				if (ClearCount == 0)
				{
					Check.Warnings.Add(TEXT("pas de clearance : on peut le poser à travers d'autres bâtiments (Clearance Data)"));
				}
				else if (MeshBox.IsValid)
				{
					// Écart par côté (cm) : positif = les meshes dépassent la clearance, négatif = clearance plus grande.
					const FVector Out(FMath::Max(ClearBox.Min.X - MeshBox.Min.X, MeshBox.Max.X - ClearBox.Max.X),
						FMath::Max(ClearBox.Min.Y - MeshBox.Min.Y, MeshBox.Max.Y - ClearBox.Max.Y),
						FMath::Max(ClearBox.Min.Z - MeshBox.Min.Z, MeshBox.Max.Z - ClearBox.Max.Z));
					if (Out.GetMax() > 50.f)
					{
						Check.Warnings.Add(FString::Printf(TEXT("les meshes dépassent la clearance de %.0f cm : traverse les bâtiments voisins"), Out.GetMax()));
						bClearanceIssue = true;
					}
					else if (ClearBox.GetSize().X > MeshBox.GetSize().X + 200.f || ClearBox.GetSize().Y > MeshBox.GetSize().Y + 200.f || ClearBox.GetSize().Z > MeshBox.GetSize().Z + 200.f)
					{
						Check.Warnings.Add(TEXT("clearance nettement plus grande que les meshes : bâtiment difficile à coller aux autres"));
						bClearanceIssue = true;
					}
				}
				if (MeshBox.IsValid && bClearanceIssue)
				{
					Check.Warnings.Last() += TEXT(" → mettre ") + BoxText(MeshBox);
				}
			}
		}
		// 5. Corrections connues.
		if (Check.Name == TEXT("TourRefroidissement") && PowerComponent)
		{
			const FVector At = PFLocalLocation(PowerComponent, bFromWorld, ActorTransform);
			if (!At.Equals(FVector(0.f, -800.f, 600.f), 50.f))
			{
				Check.Warnings.Add(FString::Printf(TEXT("prise en (%.0f, %.0f, %.0f), à déplacer en (0, -800, 600)"), At.X, At.Y, At.Z));
			}
		}
		return Check;
	}

	TArray<FPFBlueprintCheck> PFCheckAllBlueprints(const UObject* Context)
	{
		TArray<FPFBlueprintCheck> Checks;
		for (UClass* Class : ModClasses(UPFBuildingDescBase::StaticClass())) { Checks.Add(PFCheckBlueprint(Context, Class)); }
		// Locomotive Mk2 (23/12) : un véhicule, pas un bâtiment.
		{
			FPFBlueprintCheck Check;
			Check.Name = TEXT("LocomotiveMk2");
			const UClass* Locomotive = TSoftClassPtr<AFGLocomotive>(FSoftObjectPath(FPFTrains::LocomotiveClassPath)).LoadSynchronous();
			Check.bExists = Locomotive != nullptr;
			if (!Locomotive) { Check.Errors.Add(TEXT("Blueprint manquant (Buildings/LocomotiveMk2/BP_LocomotiveMk2) : lancer Outils/pf_trains.py dans l'éditeur")); }
			else if (!GetNameSafe(Locomotive->GetSuperClass()).StartsWith(TEXT("BP_Locomotive"))) { Check.Errors.Add(TEXT("parent attendu : BP_Locomotive")); }
			Checks.Add(Check);
		}
		// Wagon Mk2 (24/12)
		{
			FPFBlueprintCheck Check;
			Check.Name = TEXT("WagonMk2");
			const UClass* Wagon = TSoftClassPtr<AFGVehicle>(FSoftObjectPath(FPFTrains::WagonClassPath)).LoadSynchronous();
			Check.bExists = Wagon != nullptr;
			if (!Wagon) { Check.Errors.Add(TEXT("Blueprint manquant (Buildings/WagonMk2/BP_WagonMk2) : lancer Outils/pf_trains.py dans l'éditeur")); }
			else if (!GetNameSafe(Wagon->GetSuperClass()).StartsWith(TEXT("BP_FreightWagon"))) { Check.Errors.Add(TEXT("parent attendu : BP_FreightWagon")); }
			Checks.Add(Check);
		}
		return Checks;
	}
}

// ---------------------------------------------------------------- /pf_verifier
APFCommand_Verifier::APFCommand_Verifier()
{
	CommandName = TEXT("pf_verifier");
	Usage = LOCTEXT("Usage_Verifier", "/pf_verifier [blueprints | <bâtiment>] : contrôle du mod ; blueprints = contrôle de chaque Blueprint, <bâtiment> = détail d'un seul (ex. /pf_verifier accumulateur)");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Verifier::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	TArray<FString> Report;
	const TArray<FPFBlueprintCheck> Checks = PFCheckAllBlueprints(this);

	// Détail des Blueprints : /pf_verifier blueprints (tous) ou /pf_verifier <bâtiment>.
	if (Arguments.Num() > 0)
	{
		const FString Wanted = FString::Join(Arguments, TEXT(" ")).ToLower();
		const bool bAll = Wanted == TEXT("blueprints") || Wanted == TEXT("blueprint") || Wanted == TEXT("bp");
		int32 Shown = 0;
		for (const FPFBlueprintCheck& Check : Checks)
		{
			if (!bAll && !Check.Name.ToLower().Contains(Wanted)) { continue; }
			++Shown;
			const FString State = !Check.bExists ? TEXT("MANQUANT") : Check.Errors.Num() > 0 ? TEXT("ERREUR") : Check.Warnings.Num() > 0 ? TEXT("à revoir") : TEXT("OK");
			TArray<FString> Lines;
			Lines.Add(FString::Printf(TEXT("Build_%s : %s"), *Check.Name, *State));
			for (const FString& Line : Check.Errors) { Lines.Add(TEXT("  [erreur] ") + Line); }
			for (const FString& Line : Check.Warnings) { Lines.Add(TEXT("  [à revoir] ") + Line); }
			if (!bAll) { for (const FString& Line : Check.Info) { Lines.Add(TEXT("  ") + Line); } }
			for (const FString& Line : Lines)
			{
				Sender->SendChatMessage(Line);
				UE_LOG(LogProjetFusion, Display, TEXT("[Vérification] %s"), *Line);
			}
			if (bAll) { for (const FString& Line : Check.Info) { UE_LOG(LogProjetFusion, Display, TEXT("[Vérification]   %s"), *Line); } }
		}
		if (Shown == 0) { Sender->SendChatMessage(TEXT("Aucun bâtiment de ce nom. /pf_verifier blueprints pour tous, ou /pf_verifier <nom> (ex. accumulateur).")); }
		return Shown > 0 ? EExecutionStatus::COMPLETED : EExecutionStatus::BAD_ARGUMENTS;
	}

	// 1. Bâtiments : Blueprints manquants, puis erreurs et points à revoir dans ceux qui existent.
	TArray<FString> MissingBuildings, Problems;
	int32 Errors = 0, Warnings = 0;
	for (const FPFBlueprintCheck& Check : Checks)
	{
		if (!Check.bExists) { MissingBuildings.Add(TEXT("Build_") + Check.Name); continue; }
		Errors += Check.Errors.Num();
		Warnings += Check.Warnings.Num();
		for (const FString& Line : Check.Errors) { Problems.Add(FString::Printf(TEXT("  [erreur] %s : %s"), *Check.Name, *Line)); }
		for (const FString& Line : Check.Warnings) { Problems.Add(FString::Printf(TEXT("  [à revoir] %s : %s"), *Check.Name, *Line)); }
	}
	Report.Add(FString::Printf(TEXT("Bâtiments du mod : %d, Blueprint manquant : %d%s%s"), Checks.Num(), MissingBuildings.Num(),
		MissingBuildings.Num() > 0 ? TEXT(" → ") : TEXT(""), *FString::Join(MissingBuildings, TEXT(", "))));
	Report.Add(FString::Printf(TEXT("Blueprints : %d erreur(s), %d point(s) à revoir%s"), Errors, Warnings, Errors + Warnings > 0 ? TEXT(" (détail : /pf_verifier <nom>)") : TEXT("")));
	Report.Append(Problems);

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
		Report.Add(FString::Printf(TEXT("Jalons, recherches et alternatives du mod : %d, débloqués : %d"), Total, Bought));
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
			Heat->GetDifficulty() == EPFHeatDifficulty::Easy ? TEXT("facile") : Heat->GetDifficulty() == EPFHeatDifficulty::Off ? TEXT("désactivée") : Heat->GetDifficulty() == EPFHeatDifficulty::Extreme ? TEXT("extrême") : TEXT("difficile"), Heat->GetTrackedCount()));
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

EExecutionStatus APFCommand_Codex::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGStorySubsystem* Story = AFGStorySubsystem::Get(this);
	const TArray<UFGMessage*> Played = Story ? Story->GetAllPlayedMessages() : TArray<UFGMessage*>();
	for (UFGMessage* Message : PFCodex::AllMessages())
	{
		if (!Message) { continue; }
		Sender->SendChatMessage(FString::Printf(TEXT("%s %s"), Played.Contains(Message) ? PF_TR(TEXT("[joué]"), TEXT("[played]")) : TEXT("[ — ]"), *Message->GetName().Replace(TEXT("PFCodex_"), TEXT(""))));
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_info
APFCommand_Info::APFCommand_Info()
{
	CommandName = TEXT("pf_info");
	Usage = LOCTEXT("Usage_Info", "/pf_info : recette, overclock, électricité, chaleur et inventaires de la machine la plus proche");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Info::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory*) { return true; });
	if (!Target) { Sender->SendChatMessage(PF_TR(TEXT("Aucun bâtiment à moins de 30 m."), TEXT("No building within 30 m."))); return EExecutionStatus::UNCOMPLETED; }
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s (%s)"), *Target->GetName(), *Target->GetClass()->GetName()));
	if (const AFGBuildableManufacturer* Machine = Cast<AFGBuildableManufacturer>(Target))
	{
		const TSubclassOf<UFGRecipe> Recipe = Machine->GetCurrentRecipe();
		Lines.Add(PF_PRINTF(TEXT("Recette : %s, progression %.0f %%"), TEXT("Recipe: %s, progress %.0f%%"), Recipe ? *UFGRecipe::GetRecipeName(Recipe).ToString() : PF_TR(TEXT("aucune"), TEXT("none")), Machine->GetProductionProgress() * 100.f));
		Lines.Add(FString(PF_TR(TEXT("Entrée : "), TEXT("Input: "))) + InventoryText(Machine->GetInputInventory()));
		Lines.Add(FString(PF_TR(TEXT("Sortie : "), TEXT("Output: "))) + InventoryText(Machine->GetOutputInventory()));
	}
	else if (const AFGBuildableResourceExtractor* Extractor = Cast<AFGBuildableResourceExtractor>(Target))
	{
		Lines.Add(FString(PF_TR(TEXT("Sortie : "), TEXT("Output: "))) + InventoryText(Extractor->GetOutputInventory()));
	}
	Lines.Add(PF_PRINTF(TEXT("Overclock : %.0f %% (demandé %.0f %%, max %.0f %%), productivité %.0f %%, en production : %s"), TEXT("Overclock: %.0f%% (requested %.0f%%, max %.0f%%), productivity %.0f%%, producing: %s"),
		Target->GetCurrentPotential() * 100.f, Target->GetPendingPotential() * 100.f, Target->GetCurrentMaxPotential() * 100.f,
		Target->GetProductivity() * 100.f, Target->IsProducing() ? PF_TR(TEXT("oui"), TEXT("yes")) : PF_TR(TEXT("non"), TEXT("no"))));
	if (const UFGPowerInfoComponent* Power = Target->GetPowerInfo())
	{
		Lines.Add(PF_PRINTF(TEXT("Électricité : %.1f MW (cible %.1f MW), courant : %s"), TEXT("Power: %.1f MW (target %.1f MW), powered: %s"), Power->GetActualConsumption(), Power->GetTargetConsumption(), Power->HasPower() ? PF_TR(TEXT("oui"), TEXT("yes")) : PF_TR(TEXT("NON"), TEXT("NO"))));
	}
	if (APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn); Heat && APFHeatSubsystem::IsThermalLoad(Target))
	{
		const FPFMachineHeat State = Heat->GetHeat(Target);
		Lines.Add(PF_PRINTF(TEXT("Chaleur : %.0f °C (vers %.0f °C), refroidissement %.0f °C, rendement %.0f %%%s"), TEXT("Heat: %.0f °C (heading to %.0f °C), cooling %.0f °C, efficiency %.0f%%%s"),
			State.Temperature, State.TargetTemperature, State.Cooling, State.SpeedMultiplier * 100.f, State.bShutdown ? PF_TR(TEXT(", ARRÊT D'URGENCE"), TEXT(", EMERGENCY SHUTDOWN")) : TEXT("")));
	}
	for (const FString& Line : Lines)
	{
		Sender->SendChatMessage(Line);
		UE_LOG(LogProjetFusion, Display, TEXT("[Info] %s"), *Line);
	}
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_reseau
APFCommand_Reseau::APFCommand_Reseau()
{
	CommandName = TEXT("pf_reseau");
	Usage = LOCTEXT("Usage_Reseau", "/pf_reseau : réseau thermique de la machine (ou du refroidisseur) le plus proche");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Reseau::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	if (!Pawn) { return EExecutionStatus::UNCOMPLETED; }
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::IsThermalLoad(Factory) || APFHeatSubsystem::IsCoolerDevice(Factory) || Factory->IsA<APFColdReservoir>();
	});
	const FPFThermalNetwork* Network = (Heat && Target) ? Heat->GetNetworkOf(Target) : nullptr;
	if (!Network) { Sender->SendChatMessage(PF_TR(TEXT("Pas de réseau thermique à moins de 30 m (machine non reliée ?)."), TEXT("No thermal network within 30 m (machine not connected?)."))); return EExecutionStatus::UNCOMPLETED; }
	Sender->SendChatMessage(PF_PRINTF(TEXT("Réseau de %s : chaleur à évacuer %.0f °C, froid disponible %.0f °C, transmis %.0f °C"), TEXT("Network of %s: heat to remove %.0f °C, cooling available %.0f °C, transferred %.0f °C"),
		*Target->GetName(), Network->Demand, Network->Supply, Network->Flow));
	Sender->SendChatMessage(PF_PRINTF(TEXT("%d machine(s), %d refroidisseur(s), %d câble(s) ; %s"), TEXT("%d machine(s), %d cooler(s), %d cable(s); %s"), Network->Machines.Num(), Network->Coolers.Num(), Network->CableCount,
		Network->Supply + 0.5f >= Network->Demand ? PF_TR(TEXT("assez de froid"), TEXT("enough cooling")) : PF_TR(TEXT("PAS ASSEZ de froid"), TEXT("NOT ENOUGH cooling"))));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_electricite
APFCommand_Electricite::APFCommand_Electricite()
{
	CommandName = TEXT("pf_electricite");
	Usage = LOCTEXT("Usage_Electricite", "/pf_electricite [reset] : production, consommation et disjoncteur du réseau du bâtiment le plus proche");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Electricite::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableFactory* Target = NearestFactory(SenderPawn(Sender), [](const AFGBuildableFactory* Factory)
	{
		return Factory->GetPowerInfo() && Factory->GetPowerInfo()->GetPowerCircuit();
	});
	UFGPowerCircuit* Circuit = Target ? Target->GetPowerInfo()->GetPowerCircuit() : nullptr;
	if (!Circuit) { Sender->SendChatMessage(TEXT("Aucun bâtiment branché à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	if (Arguments.IsValidIndex(0) && Arguments[0].Equals(TEXT("reset"), ESearchCase::IgnoreCase))
	{
		Circuit->ResetFuse(Sender->GetPlayer());
		Sender->SendChatMessage(TEXT("Disjoncteur réarmé."));
	}
	FPowerCircuitStats Stats;
	Circuit->GetStats(Stats);
	Sender->SendChatMessage(FString::Printf(TEXT("Réseau de %s : production %.0f / %.0f MW, consommation %.0f MW (pic possible %.0f MW), disjoncteur : %s"),
		*Target->GetName(), Stats.PowerProduced, Stats.PowerProductionCapacity, Stats.PowerConsumed, Stats.MaximumPowerConsumption,
		Circuit->IsFuseTriggered() ? TEXT("SAUTÉ (/pf_electricite reset)") : TEXT("ok")));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_overclock
APFCommand_Overclock::APFCommand_Overclock()
{
	CommandName = TEXT("pf_overclock");
	Usage = LOCTEXT("Usage_Overclock", "/pf_overclock <pourcent> : overclock de la machine la plus proche ; les éclats nécessaires sont ajoutés");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Overclock::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableFactory* Target = NearestFactory(SenderPawn(Sender), [](const AFGBuildableFactory* Factory) { return Factory->GetCanChangePotential(); });
	if (!Target) { Sender->SendChatMessage(TEXT("Aucune machine overclockable à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	const float Wanted = FMath::Clamp(FCString::Atof(*Arguments[0]), 1.f, 400.f) / 100.f;
	// 1 éclat = +50 % (6 éclats = 400 % avec « Thermodynamique avancée »).
	if (UFGInventoryComponent* Shards = Target->GetPotentialInventory(); Shards && Wanted > 1.f)
	{
		static const TSubclassOf<UFGItemDescriptor> Shard = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const int32 Needed = FMath::CeilToInt((Wanted - 1.f) / 0.5f) - Shards->GetNumItems(Shard);
		if (Shard && Needed > 0) { Shards->AddStack(FInventoryStack(Needed, Shard), true); }
	}
	Target->SetPendingPotential(Wanted);
	Sender->SendChatMessage(FString::Printf(TEXT("%s : overclock demandé %.0f %% (max permis %.0f %%)"), *Target->GetName(), Target->GetPendingPotential() * 100.f, Target->GetCurrentMaxPotential() * 100.f));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_recette
APFCommand_Recette::APFCommand_Recette()
{
	CommandName = TEXT("pf_recette");
	Usage = LOCTEXT("Usage_Recette", "/pf_recette [nom] : sans nom, liste les recettes de la machine la plus proche ; avec un morceau de nom, la choisit");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Recette::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableManufacturer* Machine = Cast<AFGBuildableManufacturer>(NearestFactory(SenderPawn(Sender), [](const AFGBuildableFactory* Factory) { return Factory->IsA<AFGBuildableManufacturer>(); }));
	if (!Machine) { Sender->SendChatMessage(TEXT("Aucune machine à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	TArray<TSubclassOf<UFGRecipe>> Recipes;
	Machine->GetAvailableRecipes(Recipes);
	const FString Wanted = FString::Join(Arguments, TEXT(" ")).ToLower();
	for (const TSubclassOf<UFGRecipe>& Recipe : Recipes)
	{
		const FString Name = UFGRecipe::GetRecipeName(Recipe).ToString();
		if (Wanted.IsEmpty()) { Sender->SendChatMessage(Name); continue; }
		if (Name.ToLower().Contains(Wanted) || GetNameSafe(Recipe.Get()).ToLower().Contains(Wanted))
		{
			Machine->SetRecipe(Recipe);
			Sender->SendChatMessage(FString::Printf(TEXT("%s : recette « %s »"), *Machine->GetName(), *Name));
			return EExecutionStatus::COMPLETED;
		}
	}
	if (!Wanted.IsEmpty()) { Sender->SendChatMessage(TEXT("Aucune recette débloquée de cette machine ne correspond.")); }
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_soin
APFCommand_Soin::APFCommand_Soin()
{
	CommandName = TEXT("pf_soin");
	Usage = LOCTEXT("Usage_Soin", "/pf_soin : soin complet");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Soin::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	UFGHealthComponent* Health = Player ? Player->GetHealthComponent() : nullptr;
	if (!Health) { return EExecutionStatus::UNCOMPLETED; }
	Health->ResetHealth();
	Sender->SendChatMessage(FString::Printf(TEXT("Santé : %.0f / %.0f"), Health->GetCurrentHealth(), Health->GetMaxHealth()));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_aller
APFCommand_Aller::APFCommand_Aller()
{
	CommandName = TEXT("pf_aller");
	Usage = LOCTEXT("Usage_Aller", "/pf_aller X Y [Z] : téléportation aux coordonnées du jeu en cm (Satisfactory Calculator) ; sans Z, au sol");
	MinNumberOfArguments = 2;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Aller::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	APFSitesSubsystem* Sites = Pawn ? APFSitesSubsystem::Get(Pawn) : nullptr;
	if (!Sites) { return EExecutionStatus::UNCOMPLETED; }
	const FVector Location(FCString::Atof(*Arguments[0]), FCString::Atof(*Arguments[1]), Arguments.IsValidIndex(2) ? FCString::Atof(*Arguments[2]) : 0.f);
	if (Arguments.IsValidIndex(2))
	{
		Pawn->TeleportTo(Location, Pawn->GetActorRotation());
	}
	else
	{
		FPFSite Site;
		Site.Location = FVector(Location.X, Location.Y, PFSiteAutoZ);   // sans ça, Z = 0 était pris pour une vraie hauteur (sous la carte)
		Sites->TeleportToSite(Pawn, Site); // descente au sol, même attente que /pf_tp
	}
	Sender->SendChatMessage(FString::Printf(TEXT("Téléportation vers (%.0f, %.0f, %s)"), Location.X, Location.Y, Arguments.IsValidIndex(2) ? *FString::Printf(TEXT("%.0f"), Location.Z) : TEXT("sol")));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_inventaire
APFCommand_Inventaire::APFCommand_Inventaire()
{
	CommandName = TEXT("pf_inventaire");
	Usage = LOCTEXT("Usage_Inventaire", "/pf_inventaire vider : vide ton inventaire (pas l'équipement)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Inventaire::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(SenderPawn(Sender));
	UFGInventoryComponent* Inventory = Player ? Player->GetInventory() : nullptr;
	if (!Inventory) { return EExecutionStatus::UNCOMPLETED; }
	if (!Arguments[0].Equals(TEXT("vider"), ESearchCase::IgnoreCase)) { return EExecutionStatus::BAD_ARGUMENTS; }
	Inventory->Empty();
	Sender->SendChatMessage(TEXT("Inventaire vidé."));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_points
APFCommand_Points::APFCommand_Points()
{
	CommandName = TEXT("pf_points");
	Usage = LOCTEXT("Usage_Points", "/pf_points <objet> : points AWESOME (ex. /pf_points VerreNucleaire, /pf_points IronPlate)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Points::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	const TSubclassOf<UFGItemDescriptor> Item = FindItem(Arguments[0]);
	AFGResourceSinkSubsystem* Sink = AFGResourceSinkSubsystem::Get(this);
	if (!Item || !Sink) { Sender->SendChatMessage(TEXT("Objet inconnu.")); return EExecutionStatus::BAD_ARGUMENTS; }
	const int32 Points = Sink->GetResourceSinkPointsForItem(Item);
	Sender->SendChatMessage(FString::Printf(TEXT("%s : %d point(s)%s"), *ItemName(Item), Points, Points <= 0 ? TEXT(" (refusé par le puits AWESOME)") : TEXT("")));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_traces
APFCommand_Traces::APFCommand_Traces()
{
	CommandName = TEXT("pf_traces");
	Usage = LOCTEXT("Usage_Traces", "/pf_traces on|off : traces détaillées du mod dans FactoryGame.log (tapis, chaleur…)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Traces::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	const bool bOn = Arguments[0].Equals(TEXT("on"), ESearchCase::IgnoreCase);
	LogProjetFusion.SetVerbosity(bOn ? ELogVerbosity::Verbose : ELogVerbosity::Log);
	Sender->SendChatMessage(bOn ? TEXT("Traces détaillées activées (le log grossit vite : /pf_traces off ensuite).") : TEXT("Traces détaillées désactivées."));
	return EExecutionStatus::COMPLETED;
}

// ---------------------------------------------------------------- /pf_stats
APFCommand_Stats::APFCommand_Stats()
{
	CommandName = TEXT("pf_stats");
	Usage = LOCTEXT("Usage_Stats", "/pf_stats : nombre de bâtiments du mod posés, par type");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = false;
}

EExecutionStatus APFCommand_Stats::PFRun(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(this);
	if (!Buildables) { return EExecutionStatus::UNCOMPLETED; }
	TArray<AFGBuildable*> All;
	Buildables->GetTypedBuildable<AFGBuildable>(All);
	// Nom affiché dans la langue du jeu, par nom de Blueprint (Build_<Nom>).
	TMap<FString, FString> Names;
	for (UClass* Class : ModClasses(UPFBuildingDescBase::StaticClass()))
	{
		Names.Add(Class->GetDefaultObject<UPFBuildingDescBase>()->AssetName, UFGItemDescriptor::GetItemName(TSubclassOf<UFGItemDescriptor>(Class)).ToString());
	}
	TMap<FString, int32> Counts;
	for (const AFGBuildable* Buildable : All)
	{
		if (Buildable && Buildable->GetClass()->GetPathName().StartsWith(TEXT("/ProjetFusion/")))
		{
			Counts.FindOrAdd(Buildable->GetClass()->GetName().Replace(TEXT("Build_"), TEXT("")).Replace(TEXT("_C"), TEXT("")))++;
		}
	}
	Counts.KeySort([](const FString& A, const FString& B) { return A < B; });
	if (Counts.Num() == 0) { Sender->SendChatMessage(PF_TR(TEXT("Aucun bâtiment du mod posé."), TEXT("No mod building placed."))); }
	for (const TPair<FString, int32>& Pair : Counts) { Sender->SendChatMessage(PF_PRINTF(TEXT("%s : %d"), TEXT("%s: %d"), Names.Contains(Pair.Key) ? *Names[Pair.Key] : *Pair.Key, Pair.Value)); }
	return EExecutionStatus::COMPLETED;
}

#undef LOCTEXT_NAMESPACE
