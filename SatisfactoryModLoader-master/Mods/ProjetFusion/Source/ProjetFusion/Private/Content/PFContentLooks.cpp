#include "PFContentData.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FGConveyorChainSubsystem.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UObjectHash.h"

/** Objets du mod qui ont leur propre maillage (/ProjetFusion/Items/SM_<IconName>), et ceux d'entre eux que le rendu
 *  des tapis du jeu n'a pas pris (ils empruntent alors le numéro d'affichage d'un objet du jeu). */
static TSet<UClass*> GPFOwnMeshItems;
static TSet<UClass*> GPFOwnMeshBorrowed;

/** Ajoute les objets solides du mod à la liste des objets qui peuvent passer sur un tapis. */
static void AddModConveyorItems(TArray<TSubclassOf<UFGItemDescriptor>>& Items)
{
	TArray<UClass*> Mine;
	for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(Base, Classes);
		for (UClass* Class : Classes)
		{
			if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
			if (Class->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID) { Mine.AddUnique(Class); }
		}
	}
	// Ordre fixe d'une partie à l'autre (la place dans la liste sert aussi de numéro d'objet en multijoueur).
	Mine.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });
	int32 Added = 0;
	for (UClass* Class : Mine)
	{
		const int32 Before = Items.Num();
		Items.AddUnique(TSubclassOf<UFGItemDescriptor>(Class));
		if (Items.Num() > Before) { ++Added; }
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Objets] liste des tapis du jeu : %d objet(s) du mod ajouté(s), %d en tout"), Added, Items.Num());
}

void FPFContent::InstallHooks()
{
	// Le jeu dresse cette liste avec le registre des assets, donc seulement les objets en Blueprint : les nôtres, écrits en C++,
	// n'y étaient jamais (tktoma, 2026-12-23 : nos objets avaient l'apparence d'un objet du jeu sur les tapis). Elle sert à l'affichage
	// (AFGConveyorItemSubsystem::InitializeConveyorItems) et aux numéros d'objets envoyés aux autres joueurs (BuildItemDescriptorRepArray).
	SUBSCRIBE_METHOD_AFTER(AFGConveyorChainSubsystem::GatherAllItemDescriptorsThatCanAppearOnConveyorBelts,
		[](UWorld* /*World*/, TArray<TSubclassOf<UFGItemDescriptor>>& OutItems) { AddModConveyorItems(OutItems); });
}

void FPFContent::EnsureConveyorItemIndices()
{
	int32 OwnShown = 0, OwnBorrowed = 0;
	for (const TPair<UClass*, UClass*>& Look : ConveyorLooks)
	{
		UFGItemDescriptor* Mine = Look.Key ? Look.Key->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		const UFGItemDescriptor* Ref = Look.Value ? Look.Value->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		if (!Mine || !Ref || Ref->mItemIndex == INDEX_NONE) { continue; }   // rendu des tapis pas encore prêt
		if (GPFOwnMeshItems.Contains(Look.Key))
		{
			// Notre maillage : si le jeu lui a donné un numéro d'affichage, on le garde ; sinon, apparence de l'objet du jeu.
			if (Mine->mItemIndex == INDEX_NONE)
			{
				Mine->mItemIndex = Ref->mItemIndex;
				GPFOwnMeshBorrowed.Add(Look.Key);
			}
			else if (Mine->mItemIndex != Ref->mItemIndex)
			{
				GPFOwnMeshBorrowed.Remove(Look.Key);   // le jeu lui a donné son numéro entre-temps
			}
			if (GPFOwnMeshBorrowed.Contains(Look.Key)) { ++OwnBorrowed; } else { ++OwnShown; }
			continue;
		}
		if (Mine->mItemIndex != Ref->mItemIndex)
		{
			Mine->mItemIndex = Ref->mItemIndex;
		}
	}
	static int32 LastShown = -1, LastBorrowed = -1;
	if (GPFOwnMeshItems.Num() > 0 && (OwnShown != LastShown || OwnBorrowed != LastBorrowed))
	{
		LastShown = OwnShown; LastBorrowed = OwnBorrowed;
		UE_LOG(LogProjetFusion, Display, TEXT("[Objets] Tapis : %d objet(s) du mod avec leur maillage, %d avec l'apparence d'un objet du jeu (le rendu des tapis ne les a pas pris)"),
			OwnShown, OwnBorrowed);
	}
}

void PFData::ApplyLooks()
{
	using namespace PFPaths;

	// ============================================================== Catégories
	// Le menu de recettes des machines range chaque recette dans la catégorie de son produit ;
	// une recette dont le produit n'a pas de catégorie n'y apparaît pas du tout.
	{
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
				if (UPFItemBase* Item = Cast<UPFItemBase>(Class->GetDefaultObject())) { Item->PFSetCategory(UPFItemCategory_ProjetFusion::StaticClass()); Item->PFResetStackSizeCache(); }
				else if (UPFResourceBase* Res = Cast<UPFResourceBase>(Class->GetDefaultObject())) { Res->PFSetCategory(UPFItemCategory_ProjetFusion::StaticClass()); Res->PFResetStackSizeCache(); }

				// Taille de pile : le cache est calculé à la création du CDO, avant que les réglages du jeu
				// soient chargés → 0, et aucune case n'accepte l'objet (raffinerie bloquée sur la glace).
				// PFResetStackSizeCache (juste au-dessus) fixe la valeur standard (200 pour SS_BIG, etc.) :
				// le recalcul par le jeu échoue pour nos objets (renvoyait -1).
				const int32 StackSize = UFGItemDescriptor::GetStackSize(Class);
				UE_LOG(LogProjetFusion, Log, TEXT("Taille de pile %s : %d"), *Class->GetName(), StackSize);
			}
		}
		TArray<UClass*> RecipeClasses;
		GetDerivedClasses(UPFRecipeBase::StaticClass(), RecipeClasses);
		for (UClass* Class : RecipeClasses)
		{
			UPFRecipeBase* Recipe = Class->HasAnyClassFlags(CLASS_Abstract) ? nullptr : Cast<UPFRecipeBase>(Class->GetDefaultObject());
			if (Recipe && Recipe->CoolingCapacity > 0.f)
			{
				Recipe->PFSetCategory(UPFItemCategory_Refroidissement::StaticClass());
				Recipe->PFSetMenuPriority(Recipe->CoolingCapacity); // du plus faible au plus fort
			}
			else if (Recipe && !UFGRecipe::GetCategory(Class))
			{
				// Aucun produit (tir de la capsule orbitale) ou objet du jeu sans catégorie (disque dur) : sans ceci, le menu des machines
				// saute la recette (tktoma, 25/12 : « elles sont où les deux capsules spéciales »).
				Recipe->PFSetCategory(UPFItemCategory_ProjetFusion::StaticClass());
				UE_LOG(LogProjetFusion, Display, TEXT("Menu des machines : %s rangée dans Projet Fusion (produit sans catégorie)"), *Class->GetName());
			}
		}
	}

	// ===================================================== Maillages des objets du mod (2026-12-21)
	// Modeles3D/Objets/SM_<IconName>.fbx importés dans /ProjetFusion/Items par Outils/pf_objets.py : tapis et objets au sol.
	{
		int32 Found = 0;
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
				UFGItemDescriptor* Cdo = Class->GetDefaultObject<UFGItemDescriptor>();
				if (!Cdo || Cdo->Form() != EResourceForm::RF_SOLID) { continue; }
				UPFItemBase* Item = Cast<UPFItemBase>(Cdo);
				UPFResourceBase* Res = Cast<UPFResourceBase>(Cdo);
				const FString Icon = Item ? Item->IconName : (Res ? Res->IconName : FString());
				if (Icon.IsEmpty()) { continue; }
				const FString Path = FString::Printf(TEXT("/ProjetFusion/Items/SM_%s.SM_%s"), *Icon, *Icon);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh) { continue; }
				PFKeepAlive(Mesh);
				if (Item) { Item->PFSetConveyorMesh(Mesh); } else { Res->PFSetConveyorMesh(Mesh); }
				GPFOwnMeshItems.Add(Class);
				++Found;
			}
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Objets] %d objet(s) du mod avec leur propre maillage (/ProjetFusion/Items)"), Found);
	}

	// ===================================================== Apparence sur les tapis
	// Les objets solides du mod empruntent le numéro d'affichage d'un objet du jeu (voir EnsureConveyorItemIndices).
	{
		const TPair<UClass*, FString> Looks[] = {
			{ UPFDesc_Glace::StaticClass(), PFPaths::Part(TEXT("QuartzCrystal")) },
			{ UPFDesc_GlaceCarbonique::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_Laitier::StaticClass(), PFPaths::RawRes(TEXT("Stone"), TEXT("Desc_Stone")) },
			{ UPFDesc_BoueRouge::StaticClass(), PFPaths::RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")) },
			{ UPFDesc_Bore::StaticClass(), PFPaths::RawRes(TEXT("Sulfur"), TEXT("Desc_Sulfur")) },
			{ UPFDesc_Thorium::StaticClass(), PFPaths::RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")) },
			{ UPFDesc_UraniumEnrichi::StaticClass(), PFPaths::RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")) },
			{ UPFDesc_AimantPermanent::StaticClass(), PFPaths::Part(TEXT("Rotor")) },
			{ UPFDesc_AimantSupra::StaticClass(), PFPaths::Part(TEXT("Rotor")) },
			{ UPFDesc_PastilleFusion::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_Lithium::StaticClass(), PFPaths::RawRes(TEXT("RawQuartz"), TEXT("Desc_RawQuartz")) },
			{ UPFDesc_TerresRares::StaticClass(), PFPaths::RawRes(TEXT("OreGold"), TEXT("Desc_OreGold")) },
			// 2026-12-10
			{ UPFDesc_CarbonateLithium::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_LingotLithium::StaticClass(), PFPaths::Part(TEXT("AluminumIngot")) },
			{ UPFDesc_OxydeTerresRares::StaticClass(), PFPaths::Part(TEXT("CopperDust")) },
			{ UPFDesc_LingotNeodyme::StaticClass(), PFPaths::Part(TEXT("CopperIngot")) },
			{ UPFDesc_CarbureBore::StaticClass(), PFPaths::Part(TEXT("CompactedCoal")) },
			{ UPFDesc_CelluleThorium::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_Gypse::StaticClass(), PFPaths::Part(TEXT("Cement")) },
			{ UPFDesc_VerreNucleaire::StaticClass(), PFPaths::Part(TEXT("QuartzCrystal")) },
			// 2026-12-11
			{ UPFDesc_DechetsIrradies::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_TigeCuivre::StaticClass(), PFPaths::Part(TEXT("IronRod")) },
			{ UPFDesc_Graphite::StaticClass(), PFPaths::Part(TEXT("PetroleumCoke")) },
			{ UPFDesc_NitrureBore::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_StabilisateurPlasma::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_LaineRoche::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("GenericBiomass"), TEXT("Desc_Fabric")) },
			// 2026-12-11 soir
			{ UPFDesc_MatiereExotique::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_ArcheCoque::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_CapsuleOrbitale::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_SondeExtraction::StaticClass(), PFPaths::Part(TEXT("CrystalOscillator")) },
			{ UPFDesc_Balise::StaticClass(), PFPaths::Part(TEXT("ModularFrameLightweight")) },
			{ UPFDesc_CapsuleRessources::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_CapsuleDisque::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_CapsuleCassee::StaticClass(), PFPaths::Part(TEXT("ModularFrameHeavy")) },
			{ UPFDesc_ArchePropulseur::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_ArcheMoteur::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_ArcheCoeur::StaticClass(), PFPaths::Part(TEXT("TemporalProcessor")) },
			{ UPFDesc_ChargeNeutrons::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_CapsuleTrouNoir::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_TrouNoir::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_TrouNoirEncapsule::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_EmetteurLaser::StaticClass(), PFPaths::Part(TEXT("QuantumOscillator")) },
			{ UPFDesc_BatteriePhotonique::StaticClass(), PFPaths::Part(TEXT("Battery")) },
			// 2026-12-12 : paliers 10 et 11
			{ UPFDesc_BlocCompresse::StaticClass(), PFPaths::Part(TEXT("Cement")) },
			{ UPFDesc_Neutronium::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_PlaqueNeutronium::StaticClass(), PFPaths::Part(TEXT("SteelPlate")) },
			{ UPFDesc_Monopole::StaticClass(), PFPaths::Part(TEXT("QuantumOscillator")) },
			{ UPFDesc_BobineMonopolaire::StaticClass(), PFPaths::Part(TEXT("Stator")) },
			{ UPFDesc_MatiereEtrange::StaticClass(), PFPaths::Part(TEXT("TimeCrystal")) },
			{ UPFDesc_BlindageEtrange::StaticClass(), PFPaths::Part(TEXT("SteelPlateReinforced")) },
			{ UPFDesc_ProcesseurQuarks::StaticClass(), PFPaths::Part(TEXT("TemporalProcessor")) },
			{ UPFDesc_StabilisateurChamp::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_Iridium::StaticClass(), PFPaths::RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")) },
			{ UPFDesc_PoussiereEtoile::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_AlliageIrNeutronium::StaticClass(), PFPaths::Part(TEXT("AluminumIngot")) },
			{ UPFDesc_CristalStellaire::StaticClass(), PFPaths::Part(TEXT("Diamond")) },
			{ UPFDesc_PastilleDHe3::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_Antimatiere::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_ChargePropulsion::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_BidonOxygene::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonArgon::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonMethane::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonHelium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonDeuterium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonTritium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonAzoteLiquide::StaticClass(), PFPaths::RawRes(TEXT("Water"), TEXT("Desc_PackagedWater")) },
			{ UPFDesc_BidonEauLourde::StaticClass(), PFPaths::RawRes(TEXT("Water"), TEXT("Desc_PackagedWater")) },
			// 2026-12-24
			{ UPFDesc_BidonCarburantOxygene::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("Fuel"), TEXT("Desc_Fuel")) },
			{ UPFDesc_ElectrodeGraphite::StaticClass(), PFPaths::Part(TEXT("IronRod")) },
			{ UPFDesc_PlaqueComposite::StaticClass(), PFPaths::Part(TEXT("AluminumPlate")) },
			{ UPFDesc_BobineAimants::StaticClass(), PFPaths::Part(TEXT("Stator")) },
		};
		UClass* Fallback = TSoftClassPtr<UFGItemDescriptor>(FSoftObjectPath(PFPaths::RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")))).LoadSynchronous();
		PFKeepAlive(Fallback);
		for (const TPair<UClass*, FString>& Look : Looks)
		{
			UClass* Ref = TSoftClassPtr<UFGItemDescriptor>(FSoftObjectPath(Look.Value)).LoadSynchronous();
			if (!Ref)
			{
				UE_LOG(LogProjetFusion, Warning, TEXT("Apparence tapis introuvable : %s (repli sur le minerai de fer)"), *Look.Value);
				Ref = Fallback;
			}
			PFKeepAlive(Ref);
			FPFContent::ConveyorLooks.Add(Look.Key, Ref);
		}
		// Tout autre objet solide du mod oublié ci-dessus : minerai de fer.
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract) || FPFContent::ConveyorLooks.Contains(Class)) { continue; }
				if (Class->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID && Fallback)
				{
					FPFContent::ConveyorLooks.Add(Class, Fallback);
				}
			}
		}
		FPFContent::EnsureConveyorItemIndices();
	}

	// ============================================================== Icônes
	// Sans texture T_<IconName> dans le mod, on reprend l'icône d'un objet du jeu proche (en attendant les vraies icônes).
	TMap<UClass*, UClass*> IconFallbacks = FPFContent::ConveyorLooks;
	{
		const TPair<UClass*, TSubclassOf<UFGItemDescriptor>> FluidIcons[] = {
			{ UPFDesc_SaumureLithium::StaticClass(), Water },
			{ UPFDesc_SolutionTerresRares::StaticClass(), AluminaSolution },
			{ UPFDesc_AcideBorique::StaticClass(), SulfuricAcid },
			{ UPFDesc_CarburantOxygene::StaticClass(), TurboFuel },
			{ UPFDesc_MethaneBrut::StaticClass(), Nitrogen },
			{ UPFDesc_Hydrogene::StaticClass(), Nitrogen },
			{ UPFDesc_Plasma::StaticClass(), QuantumEnergy },
			{ UPFDesc_Ammoniac::StaticClass(), NitricAcid },
			{ UPFDesc_PlasmaQG::StaticClass(), QuantumEnergy },
			{ UPFDesc_Helium3::StaticClass(), Nitrogen },
		};
		for (const TPair<UClass*, TSubclassOf<UFGItemDescriptor>>& Pair : FluidIcons)
		{
			if (Pair.Value) { IconFallbacks.Add(Pair.Key, Pair.Value.Get()); }
		}
	}
	TArray<UClass*> ItemClasses;
	GetDerivedClasses(UPFItemBase::StaticClass(), ItemClasses);
	for (UClass* Class : ItemClasses)
	{
		if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
		UTexture2D* SmallIcon = LoadIcon(Class->GetDefaultObject<UPFItemBase>()->IconName);
		UTexture2D* BigIcon = SmallIcon;
		if (!SmallIcon)
		{
			UClass* const* Fallback = IconFallbacks.Find(Class);
			if (!Fallback || !*Fallback) { continue; }
			SmallIcon = UFGItemDescriptor::GetSmallIcon(*Fallback);
			BigIcon = UFGItemDescriptor::GetBigIcon(*Fallback);
			PFKeepAlive(SmallIcon);
			PFKeepAlive(BigIcon);
			UE_LOG(LogProjetFusion, Display, TEXT("Icône T_%s absente : icône de %s en attendant"), *Class->GetDefaultObject<UPFItemBase>()->IconName, *(*Fallback)->GetName());
		}
		if (SmallIcon) { UFGItemDescriptor::SetSmallIcon(Class, SmallIcon); }
		if (BigIcon) { UFGItemDescriptor::SetBigIcon(Class, BigIcon); }
	}

	// ------------------------------------- Ressources : icône et apparence du gisement
	const UFGResourceDescriptor* IronLook = OreIron ? Cast<UFGResourceDescriptor>(OreIron->GetDefaultObject()) : nullptr;
	const UFGResourceDescriptor* BauxiteLook = OreBauxite ? Cast<UFGResourceDescriptor>(OreBauxite->GetDefaultObject()) : nullptr;
	CDO<UPFDesc_Lithium>()->PFCopyDepositLookFrom(IronLook);
	CDO<UPFDesc_TerresRares>()->PFCopyDepositLookFrom(BauxiteLook);
	for (UPFResourceBase* Res : TArray<UPFResourceBase*>{ CDO<UPFDesc_Lithium>(), CDO<UPFDesc_TerresRares>() })
	{
		if (UTexture2D* Icon = LoadIcon(Res->IconName))
		{
			UFGItemDescriptor::SetSmallIcon(Res->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Res->GetClass(), Icon);
			Res->PFSetCompassTexture(Icon);      // scanner, boussole et carte : montraient le fer et la bauxite, copiés avec le reste
		}
	}
}
