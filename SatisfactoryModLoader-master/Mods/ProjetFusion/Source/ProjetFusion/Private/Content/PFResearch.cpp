#include "Content/PFResearch.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "FGResearchTreeNode.h"
#include "UObject/UnrealType.h"
#include "FGSchematicManager.h"
#include "Resources/FGItemDescriptor.h"
#include "Core/PFBalance.h"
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

	/** Un nœud : recherche, case (x de 0 à 6 : au-delà, la case est hors de la fenêtre ; y vers le bas), cases des parents. */
	struct FPFTreeNode { TSubclassOf<UFGSchematic> Schematic; FIntPoint At; TArray<FIntPoint> Parents; };

	/** Trait entre deux cases, comme dans les arbres du jeu : un pas de côté, puis en diagonale, puis tout droit vers le bas. Sans la case de départ. */
	TArray<FVector2D> Road(const FIntPoint& From, const FIntPoint& To)
	{
		TArray<FVector2D> Points;
		FIntPoint Now = From;
		bool bFirst = true;
		for (int32 Guard = 0; Now != To && Guard < 32; ++Guard)
		{
			const int32 Side = FMath::Sign(To.X - Now.X);
			Now.X += Side;
			if (Now.Y < To.Y && !(bFirst && Side != 0)) { ++Now.Y; }
			bFirst = false;
			Points.Add(FVector2D(Now.X, Now.Y));
		}
		return Points;
	}

	/** Ajoute des cases à un tableau de structures de coordonnées. */
	void AddCoords(FArrayProperty* Array, void* Ptr, const TArray<FVector2D>& Places)
	{
		FStructProperty* Inner = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
		if (!Inner) { return; }
		FScriptArrayHelper Helper(Array, Ptr);
		for (const FVector2D& Place : Places) { SetCoords(Inner, Helper.GetRawPtr(Helper.AddValue()), Place); }
	}

	/** Remplit la structure de données d'un nœud (MAMTree_NodeData_Struct) : recherche, case, parents, enfants avec leur trait. */
	bool FillNode(UObject* Node, const FPFTreeNode& Def, const TArray<FPFTreeNode>& All)
	{
		FStructProperty* DataProp = FindFProperty<FStructProperty>(Node->GetClass(), TEXT("mNodeDataStruct"));
		if (!DataProp) { return false; }
		void* Data = DataProp->ContainerPtrToValuePtr<void>(Node);
		bool bSchematic = false;
		for (TFieldIterator<FProperty> It(DataProp->Struct); It; ++It)
		{
			const FString Name = It->GetName();
			void* Value = It->ContainerPtrToValuePtr<void>(Data);
			if (Name.StartsWith(TEXT("Schematic")))
			{
				if (FClassProperty* ClassProp = CastField<FClassProperty>(*It))
				{
					ClassProp->SetObjectPropertyValue(Value, Def.Schematic.Get());
					bSchematic = true;
				}
			}
			else if (Name.StartsWith(TEXT("Coordinates")))
			{
				if (FStructProperty* Coords = CastField<FStructProperty>(*It)) { SetCoords(Coords, Value, FVector2D(Def.At.X, Def.At.Y)); }
			}
			else if (Name.StartsWith(TEXT("Parents")))
			{
				TArray<FVector2D> Places;
				for (const FIntPoint& Parent : Def.Parents) { Places.Add(FVector2D(Parent.X, Parent.Y)); }
				AddCoords(CastField<FArrayProperty>(*It), Value, Places);
			}
			else if (Name.StartsWith(TEXT("ChildrenAndRoads")))
			{
				// Table : case de l'enfant -> points du trait. C'est elle qui dessine les liens.
				FMapProperty* Map = CastField<FMapProperty>(*It);
				FStructProperty* Key = Map ? CastField<FStructProperty>(Map->KeyProp) : nullptr;
				FStructProperty* RoadProp = Map ? CastField<FStructProperty>(Map->ValueProp) : nullptr;
				if (!Key || !RoadProp) { continue; }
				FScriptMapHelper Helper(Map, Value);
				for (const FPFTreeNode& Child : All)
				{
					if (!Child.Parents.Contains(Def.At)) { continue; }
					const int32 Index = Helper.AddDefaultValue_Invalid_NeedsRehash();
					SetCoords(Key, Helper.GetKeyPtr(Index), FVector2D(Child.At.X, Child.At.Y));
					for (TFieldIterator<FArrayProperty> Points(RoadProp->Struct); Points; ++Points)
					{
						if (Points->GetName().StartsWith(TEXT("Points"))) { AddCoords(*Points, Points->ContainerPtrToValuePtr<void>(Helper.GetValuePtr(Index)), Road(Def.At, Child.At)); }
					}
				}
				Helper.Rehash();
			}
		}
		return bSchematic;
	}

	/** Crée les nœuds d'un arbre (classe BPD_ResearchTreeNode du jeu). */
	void AddNodes(UFGResearchTree* Tree, TArray<TObjectPtr<UFGResearchTreeNode>>& OutNodes, const TCHAR* Label, const TArray<FPFTreeNode>& Defs)
	{
		UClass* NodeClass = LoadClass<UFGResearchTreeNode>(nullptr, TEXT("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode.BPD_ResearchTreeNode_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(NodeClass);
		if (!NodeClass) { UE_LOG(LogProjetFusion, Error, TEXT("[M.A.M.] BPD_ResearchTreeNode introuvable : arbre vide")); return; }
		int32 Filled = 0;
		for (const FPFTreeNode& Def : Defs)
		{
			UFGResearchTreeNode* Node = NewObject<UFGResearchTreeNode>(Tree, NodeClass);
			PFKeepAlive(Node);      // objets rangés dans un CDO natif : à protéger du ramasse-miettes
			if (FillNode(Node, Def, Defs)) { ++Filled; }
			OutNodes.Add(Node);
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[M.A.M.] arbre « %s » : %d nœud(s), %d rempli(s)"), Label, Defs.Num(), Filled);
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
	CDO<UPFResearch_Seuil1>()->PFSetDependencies({ UPFResearch_Dissipation1::StaticClass() });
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

	// En losange sous une seule racine, avec les traits du jeu (tktoma, 25/12).
	AddNodes(Tree, Tree->mNodes, TEXT("thermique"), {
		{ UPFResearch_Dissipation1::StaticClass(), FIntPoint(3, 0), {} },
		{ UPFResearch_Dissipation2::StaticClass(), FIntPoint(1, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_Dissipation3::StaticClass(), FIntPoint(1, 4), { FIntPoint(1, 2) } },
		{ UPFResearch_Dissipation4::StaticClass(), FIntPoint(1, 6), { FIntPoint(1, 4) } },
		{ UPFResearch_Seuil1::StaticClass(), FIntPoint(5, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_Seuil2::StaticClass(), FIntPoint(5, 4), { FIntPoint(5, 2) } },
		{ UPFResearch_Seuil3::StaticClass(), FIntPoint(5, 6), { FIntPoint(5, 4) } },
		{ UPFResearch_Seuil4::StaticClass(), FIntPoint(5, 8), { FIntPoint(5, 6) } },
		{ UPFResearch_DoubleRaccord::StaticClass(), FIntPoint(3, 4), { FIntPoint(3, 0), FIntPoint(5, 2) } } });
}

void UPFResearchTree_Materiaux::PFBuild()
{
	UPFResearchTree_Materiaux* Tree = CDO<UPFResearchTree_Materiaux>();
	if (Tree->mNodes.Num() > 0) { return; }
	const auto Toxic = TSubclassOf<UFGItemDescriptor>(UPFDesc_GazToxique::StaticClass());
	const auto Carbide = TSubclassOf<UFGItemDescriptor>(UPFDesc_CarbureBore::StaticClass());
	const auto Glass = TSubclassOf<UFGItemDescriptor>(UPFDesc_VerreNucleaire::StaticClass());
	const auto Filter = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Filter/Desc_Filter.Desc_Filter_C"));
	const auto Battery = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Battery/Desc_Battery.Desc_Battery_C"));
	const auto Sulfur = GameItem(TEXT("/Game/FactoryGame/Resource/RawResources/Sulfur/Desc_Sulfur.Desc_Sulfur_C"));
	const auto Cartridge = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/CartridgeStandard/Desc_CartridgeStandard.Desc_CartridgeStandard_C"));
	const auto Powder = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/GunPowder/Desc_GunpowderMK2.Desc_GunpowderMK2_C"));
	const auto GasTank = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/GasTank/Desc_GasTank.Desc_GasTank_C"));
	const auto SteelBeam = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/SteelPlate/Desc_SteelPlate.Desc_SteelPlate_C"));
	const auto IconOf = [](TSubclassOf<UFGItemDescriptor> Item) -> UTexture2D* { return Item ? UFGItemDescriptor::GetBigIcon(Item) : nullptr; };

	// Les coûts tiennent l'ordre : la batterie (7-5) vient avec le mélangeur du laveur, la bouteille de gaz (8-2) avec l'ammoniac, le verre (8-1) avec les déchets.
	CDO<UPFResearch_GazToxique>()->PFSetResearchRecipes(LOCTEXT("MAM_Toxique", "Gaz toxique"),
		LOCTEXT("MAM_Toxique_D", "Le scanner d'objets montre les piliers de gaz toxique, et un collecteur posé à moins de 30 m capte ce gaz. Lavé au mélangeur, il donne de l'acide sulfurique et du gypse."),
		{ Amt(Filter, 20), Amt(Battery, 20), Amt(Sulfur, 100) }, 180.f, IconOf(Toxic), { UPFRecipe_GazToxique::StaticClass(), UPFRecipe_Laveur::StaticClass() });
	CDO<UPFResearch_Munitions>()->PFSetResearchRecipes(LOCTEXT("MAM_Munitions", "Cartouches perforantes"),
		LOCTEXT("MAM_Munitions_D", "Un noyau en carbure de bore : trois fois plus de cartouches de fusil avec la même poudre, et plus de cuivre."),
		{ Amt(Carbide, 50), Amt(Cartridge, 100) }, 180.f, IconOf(Cartridge), { UPFRecipe_AltCartoucheBore::StaticClass() });
	CDO<UPFResearch_Poudre>()->PFSetResearchRecipes(LOCTEXT("MAM_Poudre", "Poudre à l'ammoniac"),
		LOCTEXT("MAM_Poudre_D", "L'ammoniac remplace le résidu de pétrole dans la poudre sans fumée, et en donne deux fois plus."),
		{ Amt(Powder, 100), Amt(GasTank, 20) }, 240.f, IconOf(Powder), { UPFRecipe_AltPoudreAmmoniac::StaticClass() });
	CDO<UPFResearch_VerreBlinde>()->PFSetResearchRecipes(LOCTEXT("MAM_Verre", "Verre blindé"),
		LOCTEXT("MAM_Verre_D", "Les blocs de verre nucléaire remplacent le béton des poutres encastrées : un débouché utile pour vos déchets."),
		{ Amt(Glass, 50), Amt(SteelBeam, 200) }, 240.f, IconOf(Glass), { UPFRecipe_AltPoutreVerre::StaticClass() });
	CDO<UPFResearch_GazToxique>()->PFSetDependencies({ UPFSchematic_Gaz::StaticClass(), UPFResearch_Munitions::StaticClass() });
	CDO<UPFResearch_VerreBlinde>()->PFSetDependencies({ UPFResearch_Munitions::StaticClass() });
	CDO<UPFResearch_Poudre>()->PFSetDependencies({ UPFResearch_Munitions::StaticClass() });

	Tree->mDisplayName = LOCTEXT("MAM_Materiaux", "Projet Fusion : matériaux");
	Tree->mPreUnlockDisplayName = Tree->mDisplayName;
	Tree->mPreUnlockDescription = LOCTEXT("MAM_Materiaux_Pre", "Débloqué par le jalon « Projet Fusion II : Gaz ».");
	Tree->mPostUnlockDescription = LOCTEXT("MAM_Materiaux_D", "Gaz toxique, munitions au carbure de bore, poudre à l'ammoniac et verre blindé.");
	if (UTexture2D* Icon = IconOf(Toxic)) { PFKeepAlive(Icon); Tree->mResearchTreeIcon.SetResourceObject(Icon); }
	UPFSchematicPurchasedDependency* Unlock = NewObject<UPFSchematicPurchasedDependency>(Tree);
	PFKeepAlive(Unlock);
	Unlock->PFSetSchematics({ UPFSchematic_Gaz::StaticClass() });
	Tree->mUnlockDependencies = { Unlock };

	AddNodes(Tree, Tree->mNodes, TEXT("matériaux"), {
		{ UPFResearch_Munitions::StaticClass(), FIntPoint(3, 0), {} },
		{ UPFResearch_GazToxique::StaticClass(), FIntPoint(1, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_Poudre::StaticClass(), FIntPoint(3, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_VerreBlinde::StaticClass(), FIntPoint(5, 2), { FIntPoint(3, 0) } } });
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
	Fill(CDO<UPFResearch_LamesMk2>(), UPFDesc_LamesMk2::StaticClass(), UPFRecipe_LamesMk2::StaticClass(), { Amt(Magnet, 10), Amt(TurboMotor, 10) }, 180.f);
	Fill(CDO<UPFResearch_Bouclier>(), UPFDesc_Bouclier::StaticClass(), UPFRecipe_Bouclier::StaticClass(), { Amt(Magnet, 20), Amt(Battery, 100), Amt(SuperComputer, 5) }, 300.f);
	const auto Capsule = TSubclassOf<UFGItemDescriptor>(UPFDesc_TrouNoirEncapsule::StaticClass());
	const auto Exotic = TSubclassOf<UFGItemDescriptor>(UPFDesc_MatiereExotique::StaticClass());
	const auto Neutrons = TSubclassOf<UFGItemDescriptor>(UPFDesc_ChargeNeutrons::StaticClass());
	const auto Nobelisk = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/NobeliskExplosive/Desc_NobeliskExplosive.Desc_NobeliskExplosive_C"));
	const auto Nuke = GameItem(TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/Desc_NobeliskNuke.Desc_NobeliskNuke_C"));
	Fill(CDO<UPFResearch_NobeliskTrouNoir>(), UPFDesc_NobeliskTrouNoir::StaticClass(), UPFRecipe_NobeliskTrouNoir::StaticClass(), { Amt(Capsule, 1), Amt(Exotic, 20), Amt(Nobelisk, 50) }, 300.f);
	Fill(CDO<UPFResearch_NobeliskNeutrons>(), UPFDesc_NobeliskNeutrons::StaticClass(), UPFRecipe_NobeliskNeutrons::StaticClass(), { Amt(Neutrons, 10), Amt(Nuke, 5) }, 300.f);
	CDO<UPFResearch_LamesMk2>()->PFSetDependencies({ UPFResearch_Bouclier::StaticClass() });
	CDO<UPFResearch_HoverMk2>()->PFSetDependencies({ UPFResearch_LamesMk2::StaticClass() });
	CDO<UPFResearch_PistoletLaser>()->PFSetDependencies({ UPFResearch_Bouclier::StaticClass() });
	CDO<UPFResearch_NobeliskTrouNoir>()->PFSetDependencies({ UPFResearch_Bouclier::StaticClass() });
	CDO<UPFResearch_NobeliskNeutrons>()->PFSetDependencies({ UPFResearch_NobeliskTrouNoir::StaticClass() });
	Fill(CDO<UPFResearch_PistoletLaser>(), UPFDesc_PistoletLaser::StaticClass(), UPFRecipe_PistoletLaser::StaticClass(), { Amt(Emitter, 3), Amt(Photonic, 10) }, 300.f);

	Tree->mDisplayName = LOCTEXT("MAM_Energies", "Projet Fusion : hautes énergies");
	Tree->mPreUnlockDisplayName = Tree->mDisplayName;
	Tree->mPreUnlockDescription = LOCTEXT("MAM_Energies_Pre", "Débloqué par le jalon « Projet Fusion IV : Hautes énergies ».");
	Tree->mPostUnlockDescription = LOCTEXT("MAM_Energies_D", "Équipements du pionnier : hover pack Mk2, Blade Runners Mk2, bouclier électrique et pistolet laser sur batterie, nobélisques à trou noir et à neutrons.");
	if (UTexture2D* Icon = UFGItemDescriptor::GetBigIcon(Photonic)) { PFKeepAlive(Icon); Tree->mResearchTreeIcon.SetResourceObject(Icon); }
	UPFSchematicPurchasedDependency* Unlock = NewObject<UPFSchematicPurchasedDependency>(Tree);
	PFKeepAlive(Unlock);
	Unlock->PFSetSchematics({ UPFSchematic_HautesEnergies::StaticClass() });
	Tree->mUnlockDependencies = { Unlock };

	// Les nobélisques étaient en x = 8, sous l'inventaire : introuvables (tktoma, 25/12).
	AddNodes(Tree, Tree->mNodes, TEXT("hautes énergies"), {
		{ UPFResearch_Bouclier::StaticClass(), FIntPoint(3, 0), {} },
		{ UPFResearch_LamesMk2::StaticClass(), FIntPoint(1, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_HoverMk2::StaticClass(), FIntPoint(1, 4), { FIntPoint(1, 2) } },
		{ UPFResearch_NobeliskTrouNoir::StaticClass(), FIntPoint(3, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_NobeliskNeutrons::StaticClass(), FIntPoint(3, 4), { FIntPoint(3, 2) } },
		{ UPFResearch_PistoletLaser::StaticClass(), FIntPoint(5, 2), { FIntPoint(3, 0) } } });
}

void UPFResearchTree_Vehicules::PFBuild()
{
	UPFResearchTree_Vehicules* Tree = CDO<UPFResearchTree_Vehicules>();
	if (Tree->mNodes.Num() > 0) { return; }
	const auto Motor = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Motor/Desc_Motor.Desc_Motor_C"));
	const auto Rubber = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Rubber/Desc_Rubber.Desc_Rubber_C"));
	const auto Frame = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/ModularFrameHeavy/Desc_ModularFrameHeavy.Desc_ModularFrameHeavy_C"));
	const auto Computer = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Computer/Desc_Computer.Desc_Computer_C"));
	const auto TurboMotor = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/MotorLightweight/Desc_MotorLightweight.Desc_MotorLightweight_C"));
	const auto Battery = GameItem(TEXT("/Game/FactoryGame/Resource/Parts/Battery/Desc_Battery.Desc_Battery_C"));
	const auto Magnet = TSubclassOf<UFGItemDescriptor>(UPFDesc_AimantSupra::StaticClass());
	const auto IconOf = [](const TCHAR* Path) { return LoadObject<UTexture2D>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet); };

	const FText Text = LOCTEXT("MAM_Vitesse_D", "Une vitesse de plus pour tous les véhicules à roues : +25 % de leur vitesse max (cumulable : jusqu'à +100 % avec les quatre). En conduisant, Maj gauche monte une vitesse et Ctrl gauche en descend une. Aller plus vite use plus vite la batterie ou le carburant. Avec une batterie photonique entamée, tenir le clic droit lance le turbo : 3 secondes, puis 3 secondes de recharge.");
	CDO<UPFResearch_Vitesse1>()->PFSetResearch(LOCTEXT("MAM_Vitesse1", "Véhicules : vitesse I"), Text, { Amt(Motor, 50), Amt(Rubber, 200) }, 120.f, IconOf(TEXT("/ProjetFusion/Icons/T_Vitesse1.T_Vitesse1")));
	CDO<UPFResearch_Vitesse2>()->PFSetResearch(LOCTEXT("MAM_Vitesse2", "Véhicules : vitesse II"), Text, { Amt(Frame, 25), Amt(Computer, 25) }, 180.f, IconOf(TEXT("/ProjetFusion/Icons/T_Vitesse2.T_Vitesse2")));
	CDO<UPFResearch_Vitesse3>()->PFSetResearch(LOCTEXT("MAM_Vitesse3", "Véhicules : vitesse III"), Text, { Amt(TurboMotor, 20), Amt(Battery, 100) }, 240.f, IconOf(TEXT("/ProjetFusion/Icons/T_Vitesse3.T_Vitesse3")));
	CDO<UPFResearch_Vitesse4>()->PFSetResearch(LOCTEXT("MAM_Vitesse4", "Véhicules : vitesse IV"), Text, { Amt(TurboMotor, 40), Amt(Magnet, 20) }, 300.f, IconOf(TEXT("/ProjetFusion/Icons/T_Vitesse4.T_Vitesse4")));
	CDO<UPFResearch_Vitesse2>()->PFSetDependencies({ UPFResearch_Vitesse1::StaticClass() });
	CDO<UPFResearch_Vitesse3>()->PFSetDependencies({ UPFResearch_Vitesse2::StaticClass() });
	CDO<UPFResearch_Vitesse4>()->PFSetDependencies({ UPFResearch_Vitesse3::StaticClass() });

	Tree->mDisplayName = LOCTEXT("MAM_Vehicules", "Projet Fusion : véhicules");
	Tree->mPreUnlockDisplayName = Tree->mDisplayName;
	Tree->mPreUnlockDescription = LOCTEXT("MAM_Vehicules_Pre", "Débloqué par le jalon « Projet Fusion I : Thermodynamique ».");
	Tree->mPostUnlockDescription = LOCTEXT("MAM_Vehicules_D", "Quatre vitesses de plus pour le tracteur, le camion, l'explorateur et le chariot d'usine.");
	if (UTexture2D* Icon = IconOf(TEXT("/ProjetFusion/Icons/T_TurboVehicule.T_TurboVehicule"))) { PFKeepAlive(Icon); Tree->mResearchTreeIcon.SetResourceObject(Icon); }
	UPFSchematicPurchasedDependency* Unlock = NewObject<UPFSchematicPurchasedDependency>(Tree);
	PFKeepAlive(Unlock);
	Unlock->PFSetSchematics({ UPFSchematic_Thermodynamique::StaticClass() });
	Tree->mUnlockDependencies = { Unlock };

	AddNodes(Tree, Tree->mNodes, TEXT("véhicules"), {
		{ UPFResearch_Vitesse1::StaticClass(), FIntPoint(3, 0), {} },
		{ UPFResearch_Vitesse2::StaticClass(), FIntPoint(3, 2), { FIntPoint(3, 0) } },
		{ UPFResearch_Vitesse3::StaticClass(), FIntPoint(3, 4), { FIntPoint(3, 2) } },
		{ UPFResearch_Vitesse4::StaticClass(), FIntPoint(3, 6), { FIntPoint(3, 4) } } });
}

TArray<TSubclassOf<UFGSchematic>> PFResearch::AllSchematics()
{
	return { UPFResearch_Dissipation1::StaticClass(), UPFResearch_Dissipation2::StaticClass(), UPFResearch_Dissipation3::StaticClass(), UPFResearch_Dissipation4::StaticClass(),
		UPFResearch_Seuil1::StaticClass(), UPFResearch_Seuil2::StaticClass(), UPFResearch_Seuil3::StaticClass(), UPFResearch_Seuil4::StaticClass(),
		UPFResearch_DoubleRaccord::StaticClass(),
		UPFResearch_GazToxique::StaticClass(), UPFResearch_Munitions::StaticClass(), UPFResearch_Poudre::StaticClass(), UPFResearch_VerreBlinde::StaticClass(),
		UPFResearch_HoverMk2::StaticClass(), UPFResearch_LamesMk2::StaticClass(), UPFResearch_Bouclier::StaticClass(), UPFResearch_PistoletLaser::StaticClass(),
		UPFResearch_NobeliskTrouNoir::StaticClass(), UPFResearch_NobeliskNeutrons::StaticClass(),
		UPFResearch_Vitesse1::StaticClass(), UPFResearch_Vitesse2::StaticClass(), UPFResearch_Vitesse3::StaticClass(), UPFResearch_Vitesse4::StaticClass() };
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

int32 PFResearch::GetVehicleGears(UWorld* World)
{
	AFGSchematicManager* Schematics = World ? AFGSchematicManager::Get(World) : nullptr;
	const TSubclassOf<UFGSchematic> Steps[] = { UPFResearch_Vitesse1::StaticClass(), UPFResearch_Vitesse2::StaticClass(), UPFResearch_Vitesse3::StaticClass(), UPFResearch_Vitesse4::StaticClass() };
	int32 Count = 0;
	for (const TSubclassOf<UFGSchematic>& Step : Steps) { if (Schematics && Schematics->IsSchematicPurchased(Step)) { ++Count; } }
	return Count;
}

bool PFResearch::HasToxicGas(UWorld* World)
{
	AFGSchematicManager* Schematics = World ? AFGSchematicManager::Get(World) : nullptr;
	return Schematics && Schematics->IsSchematicPurchased(UPFResearch_GazToxique::StaticClass());
}

#undef LOCTEXT_NAMESPACE
