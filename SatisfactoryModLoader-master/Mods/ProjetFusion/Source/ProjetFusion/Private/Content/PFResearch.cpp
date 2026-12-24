#include "Content/PFResearch.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "FGResearchTreeNode.h"
#include "UObject/UnrealType.h"
#include "FGSchematicManager.h"
#include "Resources/FGItemDescriptor.h"
#include "PFBalance.h"
#include "Engine/Texture2D.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace
{
	template <typename T> T* CDO() { return GetMutableDefault<T>(); }

	TSubclassOf<UFGItemDescriptor> GameItem(const TCHAR* Path)
	{
		UClass* Class = LoadClass<UFGItemDescriptor>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Class);
		if (!Class) { UE_LOG(LogProjetFusion, Error, TEXT("[M.A.M.] Objet du jeu introuvable : %s"), Path); }
		return Class;
	}
	FItemAmount Amt(TSubclassOf<UFGItemDescriptor> Item, int32 N) { return FItemAmount(Item, N); }

	/** Met un nombre dans un champ numérique (int ou réel) d'une structure Blueprint, par début de nom (X_2_<GUID>…). */
	void SetNumber(const UStruct* Struct, void* Data, const TCHAR* Prefix, double Value)
	{
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			if (!It->GetName().StartsWith(Prefix)) { continue; }
			if (FNumericProperty* Num = CastField<FNumericProperty>(*It))
			{
				void* Ptr = Num->ContainerPtrToValuePtr<void>(Data);
				if (Num->IsFloatingPoint()) { Num->SetFloatingPointPropertyValue(Ptr, Value); }
				else { Num->SetIntPropertyValue(Ptr, (int64)Value); }
			}
		}
	}

	/** Coordonnées d'un nœud : structure du jeu (X, Y), ou FVector2D. */
	void SetCoords(FStructProperty* Prop, void* Ptr, const FVector2D& At)
	{
		if (Prop->Struct == TBaseStructure<FVector2D>::Get()) { *static_cast<FVector2D*>(Ptr) = At; return; }
		SetNumber(Prop->Struct, Ptr, TEXT("X"), At.X);
		SetNumber(Prop->Struct, Ptr, TEXT("Y"), At.Y);
	}

	/** Remplit la structure de données d'un nœud (MAMTree_NodeData_Struct) : recherche, coordonnées, parents. */
	bool FillNode(UObject* Node, TSubclassOf<UFGSchematic> Schematic, const FVector2D& At, const TArray<FVector2D>& Parents)
	{
		FStructProperty* DataProp = FindFProperty<FStructProperty>(Node->GetClass(), TEXT("mNodeDataStruct"));
		if (!DataProp) { return false; }
		void* Data = DataProp->ContainerPtrToValuePtr<void>(Node);
		bool bSchematic = false;
		for (TFieldIterator<FProperty> It(DataProp->Struct); It; ++It)
		{
			const FString Name = It->GetName();
			if (Name.StartsWith(TEXT("Schematic")))
			{
				if (FClassProperty* ClassProp = CastField<FClassProperty>(*It))
				{
					ClassProp->SetObjectPropertyValue(ClassProp->ContainerPtrToValuePtr<void>(Data), Schematic.Get());
					bSchematic = true;
				}
			}
			else if (Name.StartsWith(TEXT("Coordinates")))
			{
				if (FStructProperty* Coords = CastField<FStructProperty>(*It)) { SetCoords(Coords, Coords->ContainerPtrToValuePtr<void>(Data), At); }
			}
			else if (Name.StartsWith(TEXT("Parents")))
			{
				FArrayProperty* Array = CastField<FArrayProperty>(*It);
				FStructProperty* Inner = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
				if (!Inner) { continue; }
				FScriptArrayHelper Helper(Array, Array->ContainerPtrToValuePtr<void>(Data));
				for (const FVector2D& Parent : Parents)
				{
					const int32 Index = Helper.AddValue();
					SetCoords(Inner, Helper.GetRawPtr(Index), Parent);
				}
			}
		}
		return bSchematic;
	}
}

void UPFResearchTree::PFBuild()
{
	UPFResearchTree* Tree = CDO<UPFResearchTree>();
	if (Tree->mNodes.Num() > 0) { return; }

	// ---------------------------------------------------------------- Recherches
	const auto TigeCu = TSubclassOf<UFGItemDescriptor>(UPFDesc_TigeCuivre::StaticClass());
	const auto Graphite = TSubclassOf<UFGItemDescriptor>(UPFDesc_Graphite::StaticClass());
	const auto NitrureBore = TSubclassOf<UFGItemDescriptor>(UPFDesc_NitrureBore::StaticClass());
	const auto Glace = TSubclassOf<UFGItemDescriptor>(UPFDesc_Glace::StaticClass());
	const auto LaineRoche = TSubclassOf<UFGItemDescriptor>(UPFDesc_LaineRoche::StaticClass());
	const auto CarbureBore = TSubclassOf<UFGItemDescriptor>(UPFDesc_CarbureBore::StaticClass());
	const auto Rotor = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Rotor/Desc_Rotor.Desc_Rotor_C"));
	const auto HeatSink = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/AluminumPlateReinforced/Desc_AluminumPlateReinforced.Desc_AluminumPlateReinforced_C"));
	const auto Computer = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Computer/Desc_Computer.Desc_Computer_C"));
	const auto CoolingSystem = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/CoolingSystem/Desc_CoolingSystem.Desc_CoolingSystem_C"));
	const auto ComputerSuper = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/ComputerSuper/Desc_ComputerSuper.Desc_ComputerSuper_C"));
	const auto Wire = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Wire/Desc_Wire.Desc_Wire_C"));
	UTexture2D* Icon = HeatSink ? UFGItemDescriptor::GetBigIcon(HeatSink) : nullptr;

	const FText DissD = LOCTEXT("MAM_Diss_D", "Toutes les machines produisent 5 % de chaleur en moins (cumulable : jusqu'à -20 % avec les quatre niveaux).");
	const FText SeuilD = LOCTEXT("MAM_Seuil_D", "La charge ne chauffe qu'au-delà de 5 % de plus (cumulable : +20 % avec les quatre niveaux). La surchauffe arrive d'autant plus tard.");
	CDO<UPFResearch_Dissipation1>()->PFSetResearch(LOCTEXT("MAM_Diss1", "Dissipation I"), DissD, { Amt(TigeCu, 200), Amt(Wire, 200) }, 120.f, Icon);
	CDO<UPFResearch_Dissipation2>()->PFSetResearch(LOCTEXT("MAM_Diss2", "Dissipation II"), DissD, { Amt(LaineRoche, 100), Amt(Rotor, 100) }, 180.f, Icon);
	CDO<UPFResearch_Dissipation3>()->PFSetResearch(LOCTEXT("MAM_Diss3", "Dissipation III"), DissD, { Amt(Graphite, 200), Amt(HeatSink, 100) }, 240.f, Icon);
	CDO<UPFResearch_Dissipation4>()->PFSetResearch(LOCTEXT("MAM_Diss4", "Dissipation IV"), DissD, { Amt(NitrureBore, 100), Amt(CoolingSystem, 50) }, 300.f, Icon);
	CDO<UPFResearch_Seuil1>()->PFSetResearch(LOCTEXT("MAM_Seuil1", "Seuil thermique I"), SeuilD, { Amt(Glace, 200), Amt(Rotor, 50) }, 120.f, Icon);
	CDO<UPFResearch_Seuil2>()->PFSetResearch(LOCTEXT("MAM_Seuil2", "Seuil thermique II"), SeuilD, { Amt(LaineRoche, 200), Amt(Computer, 20) }, 180.f, Icon);
	CDO<UPFResearch_Seuil3>()->PFSetResearch(LOCTEXT("MAM_Seuil3", "Seuil thermique III"), SeuilD, { Amt(CarbureBore, 100), Amt(Computer, 50) }, 240.f, Icon);
	CDO<UPFResearch_Seuil4>()->PFSetResearch(LOCTEXT("MAM_Seuil4", "Seuil thermique IV"), SeuilD, { Amt(NitrureBore, 100), Amt(ComputerSuper, 10) }, 300.f, Icon);
	// Deux câbles par machine (24/12).
	UTexture2D* CableIcon = LoadObject<UTexture2D>(nullptr, TEXT("/ProjetFusion/Icons/T_DoubleRaccord.T_DoubleRaccord"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	CDO<UPFResearch_DoubleRaccord>()->PFSetResearch(LOCTEXT("MAM_Double", "Double raccord thermique"),
		LOCTEXT("MAM_Double_D", "Chaque machine, refroidisseur et réservoir de froid reçoit un deuxième port thermique : deux câbles par machine, et des machines en chaîne sans raccord. La chaleur de toute la chaîne passe dans les câbles : attention à leur limite."),
		{ Amt(TigeCu, 200), Amt(LaineRoche, 100), Amt(Computer, 15) }, 240.f, CableIcon ? CableIcon : Icon);
	CDO<UPFResearch_DoubleRaccord>()->PFSetDependencies({ UPFResearch_Dissipation1::StaticClass(), UPFResearch_Seuil1::StaticClass() });
	CDO<UPFResearch_Dissipation2>()->PFSetDependencies({ UPFResearch_Dissipation1::StaticClass() });
	CDO<UPFResearch_Dissipation3>()->PFSetDependencies({ UPFResearch_Dissipation2::StaticClass() });
	CDO<UPFResearch_Dissipation4>()->PFSetDependencies({ UPFResearch_Dissipation3::StaticClass() });
	CDO<UPFResearch_Seuil2>()->PFSetDependencies({ UPFResearch_Seuil1::StaticClass() });
	CDO<UPFResearch_Seuil3>()->PFSetDependencies({ UPFResearch_Seuil2::StaticClass() });
	CDO<UPFResearch_Seuil4>()->PFSetDependencies({ UPFResearch_Seuil3::StaticClass() });

	// ---------------------------------------------------------------- Arbre
	Tree->mDisplayName = LOCTEXT("MAM_Tree", "Projet Fusion : thermique");
	Tree->mPreUnlockDisplayName = Tree->mDisplayName;
	Tree->mPreUnlockDescription = LOCTEXT("MAM_Tree_Pre", "Débloqué par le jalon « Projet Fusion I : Thermodynamique ».");
	Tree->mPostUnlockDescription = LOCTEXT("MAM_Tree_D", "Recherches sur la chaleur des machines : en produire moins, chauffer plus tard, et brancher deux câbles thermiques par machine.");
	if (Icon) { Tree->mResearchTreeIcon.SetResourceObject(Icon); }
	UPFSchematicPurchasedDependency* Unlock = NewObject<UPFSchematicPurchasedDependency>(Tree);
	PFKeepAlive(Unlock);
	Unlock->PFSetSchematics({ UPFSchematic_Thermodynamique::StaticClass() });
	Tree->mUnlockDependencies = { Unlock };

	UClass* NodeClass = LoadClass<UFGResearchTreeNode>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PFKeepAlive(NodeClass);
	if (!NodeClass) { UE_LOG(LogProjetFusion, Error, TEXT("[M.A.M.] BPD_ResearchTreeNode introuvable : arbre vide")); return; }

	struct FNodeDef { TSubclassOf<UFGSchematic> Schematic; FVector2D At; TArray<FVector2D> Parents; };
	const TArray<FNodeDef> Defs = {
		{ UPFResearch_Dissipation1::StaticClass(), FVector2D(2, 0), {} },
		{ UPFResearch_Dissipation2::StaticClass(), FVector2D(2, 2), { FVector2D(2, 0) } },
		{ UPFResearch_Dissipation3::StaticClass(), FVector2D(2, 4), { FVector2D(2, 2) } },
		{ UPFResearch_Dissipation4::StaticClass(), FVector2D(2, 6), { FVector2D(2, 4) } },
		{ UPFResearch_Seuil1::StaticClass(), FVector2D(6, 0), {} },
		{ UPFResearch_Seuil2::StaticClass(), FVector2D(6, 2), { FVector2D(6, 0) } },
		{ UPFResearch_Seuil3::StaticClass(), FVector2D(6, 4), { FVector2D(6, 2) } },
		{ UPFResearch_Seuil4::StaticClass(), FVector2D(6, 6), { FVector2D(6, 4) } },
		{ UPFResearch_DoubleRaccord::StaticClass(), FVector2D(4, 2), { FVector2D(2, 0), FVector2D(6, 0) } },
	};
	int32 Filled = 0;
	for (const FNodeDef& Def : Defs)
	{
		UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(Tree, NodeClass);
		PFKeepAlive(Node); // objets rangés dans un CDO natif : à protéger du ramasse-miettes
		if (FillNode(Node, Def.Schematic, Def.At, Def.Parents)) { ++Filled; }
		Tree->mNodes.Add(Node);
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[M.A.M.] arbre « thermique » : %d nœud(s), %d rempli(s)"), Tree->mNodes.Num(), Filled);
}

void UPFResearchTree_Energies::PFBuild()
{
	UPFResearchTree_Energies* Tree = CDO<UPFResearchTree_Energies>();
	if (Tree->mNodes.Num() > 0) { return; }
	const auto Magnet = TSubclassOf<UFGItemDescriptor>(UPFDesc_AimantSupra::StaticClass());
	const auto Emitter = TSubclassOf<UFGItemDescriptor>(UPFDesc_EmetteurLaser::StaticClass());
	const auto Photonic = TSubclassOf<UFGItemDescriptor>(UPFDesc_BatteriePhotonique::StaticClass());
	const auto Battery = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Battery/Desc_Battery.Desc_Battery_C"));
	const auto TurboMotor = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/MotorLightweight/Desc_MotorLightweight.Desc_MotorLightweight_C"));
	const auto SuperComputer = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/ComputerSuper/Desc_ComputerSuper.Desc_ComputerSuper_C"));

	auto Fill = [](UPFSchematicBase* Research, TSubclassOf<UFGItemDescriptor> Item, TSubclassOf<UFGRecipe> Recipe, const TArray<FItemAmount>& Cost, float Seconds)
	{
		const UFGItemDescriptor* Descriptor = Item.GetDefaultObject();
		Research->PFSetResearchRecipes(UFGItemDescriptor::GetItemName(Item), UFGItemDescriptor::GetItemDescription(Item), Cost, Seconds, Descriptor ? UFGItemDescriptor::GetBigIcon(Item) : nullptr, { Recipe });
	};
	Fill(CDO<UPFResearch_HoverMk2>(), UPFDesc_HoverMk2::StaticClass(), UPFRecipe_HoverMk2::StaticClass(), { Amt(Magnet, 20), Amt(TurboMotor, 20) }, 300.f);
	Fill(CDO<UPFResearch_Bouclier>(), UPFDesc_Bouclier::StaticClass(), UPFRecipe_Bouclier::StaticClass(), { Amt(Magnet, 20), Amt(Battery, 100), Amt(SuperComputer, 5) }, 300.f);
	const auto Capsule = TSubclassOf<UFGItemDescriptor>(UPFDesc_TrouNoirEncapsule::StaticClass());
	const auto Exotic = TSubclassOf<UFGItemDescriptor>(UPFDesc_MatiereExotique::StaticClass());
	const auto Neutrons = TSubclassOf<UFGItemDescriptor>(UPFDesc_ChargeNeutrons::StaticClass());
	const auto Nobelisk = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/NobeliskExplosive/Desc_NobeliskExplosive.Desc_NobeliskExplosive_C"));
	const auto Nuke = GameItem(TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/Desc_NobeliskNuke.Desc_NobeliskNuke_C"));
	Fill(CDO<UPFResearch_NobeliskTrouNoir>(), UPFDesc_NobeliskTrouNoir::StaticClass(), UPFRecipe_NobeliskTrouNoir::StaticClass(), { Amt(Capsule, 1), Amt(Exotic, 20), Amt(Nobelisk, 50) }, 300.f);
	Fill(CDO<UPFResearch_NobeliskNeutrons>(), UPFDesc_NobeliskNeutrons::StaticClass(), UPFRecipe_NobeliskNeutrons::StaticClass(), { Amt(Neutrons, 10), Amt(Nuke, 5) }, 300.f);
	CDO<UPFResearch_NobeliskNeutrons>()->PFSetDependencies({ UPFResearch_NobeliskTrouNoir::StaticClass() });
	Fill(CDO<UPFResearch_PistoletLaser>(), UPFDesc_PistoletLaser::StaticClass(), UPFRecipe_PistoletLaser::StaticClass(), { Amt(Emitter, 3), Amt(Photonic, 10) }, 300.f);

	Tree->mDisplayName = LOCTEXT("MAM_Energies", "Projet Fusion : hautes énergies");
	Tree->mPreUnlockDisplayName = Tree->mDisplayName;
	Tree->mPreUnlockDescription = LOCTEXT("MAM_Energies_Pre", "Débloqué par le jalon « Projet Fusion IV : Hautes énergies ».");
	Tree->mPostUnlockDescription = LOCTEXT("MAM_Energies_D", "Équipements du pionnier : hover pack Mk2, bouclier électrique et pistolet laser sur batterie, nobélisques à trou noir et à neutrons.");
	if (UTexture2D* Icon = UFGItemDescriptor::GetBigIcon(Photonic)) { PFKeepAlive(Icon); Tree->mResearchTreeIcon.SetResourceObject(Icon); }
	UPFSchematicPurchasedDependency* Unlock = NewObject<UPFSchematicPurchasedDependency>(Tree);
	PFKeepAlive(Unlock);
	Unlock->PFSetSchematics({ UPFSchematic_HautesEnergies::StaticClass() });
	Tree->mUnlockDependencies = { Unlock };

	UClass* NodeClass = LoadClass<UFGResearchTreeNode>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PFKeepAlive(NodeClass);
	if (!NodeClass) { return; }   // déjà signalé par l'arbre thermique
	int32 Filled = 0;
	struct FPlace { TSubclassOf<UFGSchematic> Schematic; FVector2D At; TArray<FVector2D> Parents; };
	const TArray<FPlace> Places = {
		{ UPFResearch_HoverMk2::StaticClass(), FVector2D(2, 0), {} }, { UPFResearch_Bouclier::StaticClass(), FVector2D(4, 0), {} }, { UPFResearch_PistoletLaser::StaticClass(), FVector2D(6, 0), {} },
		{ UPFResearch_NobeliskTrouNoir::StaticClass(), FVector2D(8, 0), {} }, { UPFResearch_NobeliskNeutrons::StaticClass(), FVector2D(8, 2), { FVector2D(8, 0) } } };
	for (const FPlace& Place : Places)
	{
		UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(Tree, NodeClass);
		PFKeepAlive(Node);
		if (FillNode(Node, Place.Schematic, Place.At, Place.Parents)) { ++Filled; }
		Tree->mNodes.Add(Node);
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[M.A.M.] arbre « hautes énergies » : %d nœud(s), %d rempli(s)"), Tree->mNodes.Num(), Filled);
}

TArray<TSubclassOf<UFGSchematic>> PFResearch::AllSchematics()
{
	return { UPFResearch_Dissipation1::StaticClass(), UPFResearch_Dissipation2::StaticClass(), UPFResearch_Dissipation3::StaticClass(), UPFResearch_Dissipation4::StaticClass(),
		UPFResearch_Seuil1::StaticClass(), UPFResearch_Seuil2::StaticClass(), UPFResearch_Seuil3::StaticClass(), UPFResearch_Seuil4::StaticClass(),
		UPFResearch_DoubleRaccord::StaticClass(),
		UPFResearch_HoverMk2::StaticClass(), UPFResearch_Bouclier::StaticClass(), UPFResearch_PistoletLaser::StaticClass(),
		UPFResearch_NobeliskTrouNoir::StaticClass(), UPFResearch_NobeliskNeutrons::StaticClass() };
}

void PFResearch::GetHeatModifiers(UWorld* World, float& OutReduction, float& OutThreshold)
{
	OutReduction = 0.f;
	OutThreshold = 0.f;
	AFGSchematicManager* Schematics = World ? AFGSchematicManager::Get(World) : nullptr;
	if (!Schematics) { return; }
	const TSubclassOf<UFGSchematic> Diss[] = { UPFResearch_Dissipation1::StaticClass(), UPFResearch_Dissipation2::StaticClass(), UPFResearch_Dissipation3::StaticClass(), UPFResearch_Dissipation4::StaticClass() };
	const TSubclassOf<UFGSchematic> Seuil[] = { UPFResearch_Seuil1::StaticClass(), UPFResearch_Seuil2::StaticClass(), UPFResearch_Seuil3::StaticClass(), UPFResearch_Seuil4::StaticClass() };
	for (const TSubclassOf<UFGSchematic>& S : Diss) { if (Schematics->IsSchematicPurchased(S)) { OutReduction += PFBalance::ResearchHeatReductionStep; } }
	for (const TSubclassOf<UFGSchematic>& S : Seuil) { if (Schematics->IsSchematicPurchased(S)) { OutThreshold += PFBalance::ResearchLoadThresholdStep; } }
}

bool PFResearch::HasDoubleCable(UWorld* World)
{
	AFGSchematicManager* Schematics = World ? AFGSchematicManager::Get(World) : nullptr;
	return Schematics && Schematics->IsSchematicPurchased(UPFResearch_DoubleRaccord::StaticClass());
}

#undef LOCTEXT_NAMESPACE
