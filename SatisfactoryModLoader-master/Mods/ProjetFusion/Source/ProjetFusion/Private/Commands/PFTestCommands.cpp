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
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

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
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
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
		return Parts.Num() > 0 ? FString::Join(Parts, TEXT(", ")) : TEXT("vide");
	}

	/** Toutes les commandes du mod, pour /pf_aide. */
	const TArray<TPair<const TCHAR*, const TCHAR*>>& AllCommands()
	{
		static const TArray<TPair<const TCHAR*, const TCHAR*>> List = {
			{ TEXT("/pf_aide"), TEXT("cette liste") },
			{ TEXT("/pf_verifier"), TEXT("contrôle du mod : Blueprints manquants, recettes sans machine, jalons, codex, Arche") },
			{ TEXT("/pf_jalon liste | tous | <nom>"), TEXT("débloquer des jalons sans les payer du mod, ou du jeu par numéro (9-5) ou nom") },
			{ TEXT("/pf_jalon palier <n>"), TEXT("tous les jalons du HUB (jeu + mod) jusqu'au palier n") },
			{ TEXT("/pf_jalon mam liste | tout | <arbre>"), TEXT("recherches M.A.M. du jeu et du mod (ex. /pf_jalon mam quartz)") },
			{ TEXT("/pf_jalon alternatives"), TEXT("toutes les recettes alternatives (disques durs)") },
			{ TEXT("/pf_kit liste | <nom> [n]"), TEXT("ingrédients pour fabriquer n fois un bâtiment, équipement ou objet (mod ou jeu)") },
			{ TEXT("/pf_donner <objet> [n]"), TEXT("donner un objet solide (mod ou jeu)") },
			{ TEXT("/pf_remplir [cycles]"), TEXT("remplir l'entrée de la machine la plus proche (fluides compris) ou le réservoir de froid") },
			{ TEXT("/pf_vider"), TEXT("vider la sortie de la machine la plus proche") },
			{ TEXT("/pf_temperature <°C>"), TEXT("imposer la température de la machine qui chauffe la plus proche") },
			{ TEXT("/pf_chaleur"), TEXT("chaleur, refroidissement, rendement et réservoir de froid à côté de toi") },
			{ TEXT("/pf_difficulte [facile|difficile]"), TEXT("mode de chaleur") },
			{ TEXT("/pf_aspirer [carte|dehors]"), TEXT("simuler l'aspiration par un trou noir") },
			{ TEXT("/pf_vitesse <x>"), TEXT("accélérer le temps (1 = normal ; tests de production)") },
			{ TEXT("/pf_codex"), TEXT("messages du codex du mod, joués ou non") },
			{ TEXT("/pf_info"), TEXT("tout sur la machine la plus proche : recette, overclock, électricité, chaleur, inventaires") },
			{ TEXT("/pf_reseau"), TEXT("réseau thermique de la machine la plus proche : chaleur, froid, câbles") },
			{ TEXT("/pf_electricite [reset]"), TEXT("réseau électrique du bâtiment le plus proche ; reset = réarmer le disjoncteur") },
			{ TEXT("/pf_overclock <pourcent>"), TEXT("overclock de la machine la plus proche, éclats ajoutés automatiquement") },
			{ TEXT("/pf_recette [nom]"), TEXT("recettes de la machine la plus proche, ou en choisir une") },
			{ TEXT("/pf_soin"), TEXT("soin complet (tests du gaz du marais, des radiations)") },
			{ TEXT("/pf_aller X Y [Z]"), TEXT("téléportation aux coordonnées du jeu (cm, comme Satisfactory Calculator)") },
			{ TEXT("/pf_inventaire vider"), TEXT("vide ton inventaire") },
			{ TEXT("/pf_points <objet>"), TEXT("points AWESOME d'un objet") },
			{ TEXT("/pf_traces on|off"), TEXT("traces détaillées du mod dans le log") },
			{ TEXT("/pf_stats"), TEXT("bâtiments du mod posés dans la partie") },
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
	Usage = LOCTEXT("Usage_Jalon", "/pf_jalon liste | tous | palier <n> | mam liste|tout|<arbre> | alternatives | <nom> : débloque des jalons sans les payer (ex. /pf_jalon fusion, /pf_jalon 9-5, /pf_jalon palier 6, /pf_jalon mam quartz)");
	MinNumberOfArguments = 1;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Jalon::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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
		for (UClass* Class : Mod)
		{
			const TSubclassOf<UFGSchematic> Schematic(Class);
			Sender->SendChatMessage(FString::Printf(TEXT("%s %s (%s)"), Schematics->IsSchematicPurchased(Schematic) ? TEXT("[x]") : TEXT("[ ]"),
				*UFGSchematic::GetSchematicDisplayName(Schematic).ToString(), *Class->GetName().Replace(TEXT("PFSchematic_"), TEXT("")).Replace(TEXT("PFResearch_"), TEXT("M.A.M. "))));
		}
		Sender->SendChatMessage(TEXT("Jeu : /pf_jalon palier <n>, /pf_jalon mam liste, /pf_jalon alternatives, /pf_jalon 9-5"));
		return EExecutionStatus::COMPLETED;
	}

	TArray<TSubclassOf<UFGSchematic>> ToGive;
	FString What;

	if (Wanted == TEXT("tous"))
	{
		for (UClass* Class : Mod) { ToGive.Add(Class); }
		What = TEXT("jalons et recherches du mod");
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
		// 1. Jalons du mod (nom de classe ou nom affiché).
		for (UClass* Class : Mod)
		{
			const FString Name = UFGSchematic::GetSchematicDisplayName(TSubclassOf<UFGSchematic>(Class)).ToString().ToLower();
			if (Class->GetName().ToLower().Contains(Wanted) || Name.Contains(Wanted)) { ToGive.Add(Class); }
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
		if (ToGive.Num() == 0)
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

EExecutionStatus APFCommand_Kit::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

// ---------------------------------------------------------------- /pf_info
APFCommand_Info::APFCommand_Info()
{
	CommandName = TEXT("pf_info");
	Usage = LOCTEXT("Usage_Info", "/pf_info : recette, overclock, électricité, chaleur et inventaires de la machine la plus proche");
	MinNumberOfArguments = 0;
	bOnlyUsableByPlayer = true;
}

EExecutionStatus APFCommand_Info::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory*) { return true; });
	if (!Target) { Sender->SendChatMessage(TEXT("Aucun bâtiment à moins de 30 m.")); return EExecutionStatus::UNCOMPLETED; }
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s (%s)"), *Target->GetName(), *Target->GetClass()->GetName()));
	if (const AFGBuildableManufacturer* Machine = Cast<AFGBuildableManufacturer>(Target))
	{
		const TSubclassOf<UFGRecipe> Recipe = Machine->GetCurrentRecipe();
		Lines.Add(FString::Printf(TEXT("Recette : %s, progression %.0f %%"), Recipe ? *UFGRecipe::GetRecipeName(Recipe).ToString() : TEXT("aucune"), Machine->GetProductionProgress() * 100.f));
		Lines.Add(TEXT("Entrée : ") + InventoryText(Machine->GetInputInventory()));
		Lines.Add(TEXT("Sortie : ") + InventoryText(Machine->GetOutputInventory()));
	}
	else if (const AFGBuildableResourceExtractor* Extractor = Cast<AFGBuildableResourceExtractor>(Target))
	{
		Lines.Add(TEXT("Sortie : ") + InventoryText(Extractor->GetOutputInventory()));
	}
	Lines.Add(FString::Printf(TEXT("Overclock : %.0f %% (demandé %.0f %%, max %.0f %%), productivité %.0f %%, en production : %s"),
		Target->GetCurrentPotential() * 100.f, Target->GetPendingPotential() * 100.f, Target->GetCurrentMaxPotential() * 100.f,
		Target->GetProductivity() * 100.f, Target->IsProducing() ? TEXT("oui") : TEXT("non")));
	if (const UFGPowerInfoComponent* Power = Target->GetPowerInfo())
	{
		Lines.Add(FString::Printf(TEXT("Électricité : %.1f MW (cible %.1f MW), courant : %s"), Power->GetActualConsumption(), Power->GetTargetConsumption(), Power->HasPower() ? TEXT("oui") : TEXT("NON")));
	}
	if (APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn); Heat && APFHeatSubsystem::IsThermalLoad(Target))
	{
		const FPFMachineHeat State = Heat->GetHeat(Target);
		Lines.Add(FString::Printf(TEXT("Chaleur : %.0f °C (vers %.0f °C), refroidissement %.0f °C, rendement %.0f %%%s"),
			State.Temperature, State.TargetTemperature, State.Cooling, State.SpeedMultiplier * 100.f, State.bShutdown ? TEXT(", ARRÊT D'URGENCE") : TEXT("")));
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

EExecutionStatus APFCommand_Reseau::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	APawn* Pawn = SenderPawn(Sender);
	if (!Pawn) { return EExecutionStatus::UNCOMPLETED; }
	APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Pawn);
	AFGBuildableFactory* Target = NearestFactory(Pawn, [](const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::IsThermalLoad(Factory) || APFHeatSubsystem::IsCoolerDevice(Factory) || Factory->IsA<APFColdReservoir>();
	});
	const FPFThermalNetwork* Network = (Heat && Target) ? Heat->GetNetworkOf(Target) : nullptr;
	if (!Network) { Sender->SendChatMessage(TEXT("Pas de réseau thermique à moins de 30 m (machine non reliée ?).")); return EExecutionStatus::UNCOMPLETED; }
	Sender->SendChatMessage(FString::Printf(TEXT("Réseau de %s : chaleur à évacuer %.0f °C, froid disponible %.0f °C, transmis %.0f °C"),
		*Target->GetName(), Network->Demand, Network->Supply, Network->Flow));
	Sender->SendChatMessage(FString::Printf(TEXT("%d machine(s), %d refroidisseur(s), %d câble(s) ; %s"), Network->Machines.Num(), Network->Coolers.Num(), Network->CableCount,
		Network->Supply + 0.5f >= Network->Demand ? TEXT("assez de froid") : TEXT("PAS ASSEZ de froid")));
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

EExecutionStatus APFCommand_Electricite::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Overclock::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Recette::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Soin::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Aller::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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
		Site.Location = Location;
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

EExecutionStatus APFCommand_Inventaire::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Points::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Traces::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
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

EExecutionStatus APFCommand_Stats::ExecuteCommand_Implementation(UCommandSender* Sender, const TArray<FString>& Arguments, const FString& Label)
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(this);
	if (!Buildables) { return EExecutionStatus::UNCOMPLETED; }
	TArray<AFGBuildable*> All;
	Buildables->GetTypedBuildable<AFGBuildable>(All);
	TMap<FString, int32> Counts;
	for (const AFGBuildable* Buildable : All)
	{
		if (Buildable && Buildable->GetClass()->GetPathName().StartsWith(TEXT("/ProjetFusion/")))
		{
			Counts.FindOrAdd(Buildable->GetClass()->GetName().Replace(TEXT("Build_"), TEXT("")).Replace(TEXT("_C"), TEXT("")))++;
		}
	}
	Counts.KeySort([](const FString& A, const FString& B) { return A < B; });
	if (Counts.Num() == 0) { Sender->SendChatMessage(TEXT("Aucun bâtiment du mod posé.")); }
	for (const TPair<FString, int32>& Pair : Counts) { Sender->SendChatMessage(FString::Printf(TEXT("%s : %d"), *Pair.Key, Pair.Value)); }
	return EExecutionStatus::COMPLETED;
}

#undef LOCTEXT_NAMESPACE
