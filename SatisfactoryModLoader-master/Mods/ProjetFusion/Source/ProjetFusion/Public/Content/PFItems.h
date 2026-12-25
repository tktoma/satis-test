#pragma once

#include "CoreMinimal.h"
#include "Resources/FGItemDescriptor.h"
#include "Resources/FGResourceDescriptor.h"
#include "FGCategory.h"
#include "PFItems.generated.h"

/**
 * Objets, liquides et gaz du mod.
 * Le nom de l'icône attendue est donné par IconName : /ProjetFusion/Icons/T_<IconName>
 * (voir README_PROJET_FUSION.md, partie « Icônes »).
 */

/** Valeurs standard de Satisfactory pour chaque taille de pile (fluides : 50 m³ = 50 000). */
inline int32 PFStackSizeValue(EStackSize Size)
{
	switch (Size)
	{
	case EStackSize::SS_ONE: return 1;
	case EStackSize::SS_SMALL: return 50;
	case EStackSize::SS_MEDIUM: return 100;
	case EStackSize::SS_BIG: return 200;
	case EStackSize::SS_HUGE: return 500;
	case EStackSize::SS_FLUID: return 50000;
	default: return 100;
	}
}

UCLASS(Abstract)
class PROJETFUSION_API UPFItemBase : public UFGItemDescriptor
{
	GENERATED_BODY()
public:
	/** Nom de la texture d'icône, sans préfixe ni chemin. */
	FString IconName;

	void PFSetup(const FText& Name, const FText& Desc, EResourceForm Form, EStackSize Stack, const FColor& Color = FColor::White, uint8 Glow = 0);
	void PFSetEnergy(float EnergyMJ) { mEnergyValue = EnergyMJ; }
	/** Énergie d'un objet quelconque, du jeu compris (champ protégé de la classe du jeu). */
	static float& PFEnergyOf(UFGItemDescriptor* Item) { return Item->*(&UPFItemBase::mEnergyValue); }
	void PFSetRadioactive(float Decay) { mRadioactiveDecay = Decay; }
	void PFSetCategory(TSubclassOf<UFGCategory> Category) { mCategory = Category; }
	/** Fixe la taille de pile en cache d'après mStackSize (le jeu la laissait à 0 / -1 pour nos objets C++). */
	void PFResetStackSizeCache() { mCachedStackSize = PFStackSizeValue(mStackSize); }
	/** Maillage de l'objet sur les tapis et au sol (/ProjetFusion/Items/SM_<IconName>). */
	void PFSetConveyorMesh(class UStaticMesh* Mesh);
};

UCLASS(Abstract)
class PROJETFUSION_API UPFResourceBase : public UFGResourceDescriptor
{
	GENERATED_BODY()
public:
	FString IconName;
	void PFSetup(const FText& Name, const FText& Desc, const FLinearColor& PingColor);
	/** Copie l'apparence du gisement (mesh, matériau, décal) depuis une ressource du jeu. */
	void PFCopyDepositLookFrom(const UFGResourceDescriptor* Source);
	/** Icône du scanner, de la boussole et de la carte (le jeu y met l'icône de l'objet). */
	void PFSetCompassTexture(UTexture2D* Icon) { mCompassTexture = Icon; }
	void PFSetCategory(TSubclassOf<UFGCategory> Category) { mCategory = Category; }
	/** Fixe la taille de pile en cache d'après mStackSize (le jeu la laissait à 0 / -1 pour nos objets C++). */
	void PFResetStackSizeCache() { mCachedStackSize = PFStackSizeValue(mStackSize); }
	void PFSetConveyorMesh(class UStaticMesh* Mesh);
};

// ------------------------------------------------------------------ Minerais
UCLASS()
class PROJETFUSION_API UPFDesc_Lithium : public UPFResourceBase
{
	GENERATED_BODY()
public:
	UPFDesc_Lithium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_TerresRares : public UPFResourceBase
{
	GENERATED_BODY()
public:
	UPFDesc_TerresRares();
};

// ------------------------------------------------------------------- Solides
UCLASS()
class PROJETFUSION_API UPFDesc_Laitier : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Laitier();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BoueRouge : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BoueRouge();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Bore : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Bore();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Thorium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Thorium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Glace : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Glace();
};
UCLASS()
class PROJETFUSION_API UPFDesc_GlaceCarbonique : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_GlaceCarbonique();
};
UCLASS()
class PROJETFUSION_API UPFDesc_AimantPermanent : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AimantPermanent();
};
UCLASS()
class PROJETFUSION_API UPFDesc_AimantSupra : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AimantSupra();
};
UCLASS()
class PROJETFUSION_API UPFDesc_PastilleFusion : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PastilleFusion();
};
UCLASS()
class PROJETFUSION_API UPFDesc_UraniumEnrichi : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_UraniumEnrichi();
};

// ------------------------------------------------------------------ Liquides
UCLASS()
class PROJETFUSION_API UPFDesc_EauLourde : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_EauLourde();
};
UCLASS()
class PROJETFUSION_API UPFDesc_AzoteLiquide : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AzoteLiquide();
};
UCLASS()
class PROJETFUSION_API UPFDesc_EauChaude : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_EauChaude();
};

// ----------------------------------------------------------------------- Gaz
UCLASS()
class PROJETFUSION_API UPFDesc_AirAmbiant : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AirAmbiant();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Oxygene : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Oxygene();
};
// 2026-12-11 soir : pièces de l'Arche (prototype de la 6e phase de l'ascenseur)
UCLASS()
class PROJETFUSION_API UPFDesc_ArcheCoque : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ArcheCoque();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ArchePropulseur : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ArchePropulseur();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ArcheMoteur : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ArcheMoteur();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ArcheCoeur : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ArcheCoeur();
};
// 2026-12-11 soir : palier « Hautes énergies »
UCLASS()
class PROJETFUSION_API UPFDesc_MatiereExotique : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_MatiereExotique();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ChargeNeutrons : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ChargeNeutrons();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CapsuleTrouNoir : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CapsuleTrouNoir();
};
UCLASS()
class PROJETFUSION_API UPFDesc_TrouNoir : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_TrouNoir();
};
UCLASS()
class PROJETFUSION_API UPFDesc_TrouNoirEncapsule : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_TrouNoirEncapsule();
};
UCLASS()
class PROJETFUSION_API UPFDesc_EmetteurLaser : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_EmetteurLaser();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BatteriePhotonique : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BatteriePhotonique();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Plasma : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Plasma();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Hydrogene : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Hydrogene();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Ammoniac : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Ammoniac();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Argon : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Argon();
};
UCLASS()
class PROJETFUSION_API UPFDesc_GazToxique : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_GazToxique();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Deuterium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Deuterium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Tritium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Tritium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Helium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Helium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_GazHelium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_GazHelium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CO2 : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CO2();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Methane : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Methane();
};
UCLASS()
class PROJETFUSION_API UPFDesc_UF6 : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_UF6();
};

// ------------------------------------- Produits transformés (2026-12-10, plan de contenu)
UCLASS()
class PROJETFUSION_API UPFDesc_CarbonateLithium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CarbonateLithium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_LingotLithium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_LingotLithium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_OxydeTerresRares : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_OxydeTerresRares();
};
UCLASS()
class PROJETFUSION_API UPFDesc_LingotNeodyme : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_LingotNeodyme();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CarbureBore : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CarbureBore();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CelluleThorium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CelluleThorium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Gypse : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Gypse();
};
UCLASS()
class PROJETFUSION_API UPFDesc_VerreNucleaire : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_VerreNucleaire();
};

// ------------------------------------------- Liquides transformés (2026-12-10)
UCLASS()
class PROJETFUSION_API UPFDesc_SaumureLithium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_SaumureLithium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_SolutionTerresRares : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_SolutionTerresRares();
};
UCLASS()
class PROJETFUSION_API UPFDesc_AcideBorique : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AcideBorique();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CarburantOxygene : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CarburantOxygene();
};

// ------------------------------ Pièces réutilisées et bidon (2026-12-24)
UCLASS()
class PROJETFUSION_API UPFDesc_BidonCarburantOxygene : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonCarburantOxygene();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ElectrodeGraphite : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ElectrodeGraphite();
};
UCLASS()
class PROJETFUSION_API UPFDesc_PlaqueComposite : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PlaqueComposite();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BobineAimants : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BobineAimants();
};

// ------------------------------ Équilibrage du 2026-12-11 (validé par tktoma à 00:25)
/** Méthane du marais et du grisou : à épurer avant de le brûler. */
UCLASS()
class PROJETFUSION_API UPFDesc_MethaneBrut : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_MethaneBrut();
};
/** Résidu de la chambre d'irradiation : donne moitié moins de plutonium. */
UCLASS()
class PROJETFUSION_API UPFDesc_DechetsIrradies : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_DechetsIrradies();
};
/** Câbles thermiques. */
UCLASS()
class PROJETFUSION_API UPFDesc_TigeCuivre : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_TigeCuivre();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Graphite : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Graphite();
};
UCLASS()
class PROJETFUSION_API UPFDesc_NitrureBore : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_NitrureBore();
};
/** Isolant tiré du laitier (2026-12-11). */
UCLASS()
class PROJETFUSION_API UPFDesc_LaineRoche : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_LaineRoche();
};
/** Pièce de la centrale à fusion (2026-12-11). */
UCLASS()
class PROJETFUSION_API UPFDesc_StabilisateurPlasma : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_StabilisateurPlasma();
};

// --------------------------------- Fluides conditionnés (conditionneur du jeu, 2026-12-10)
UCLASS()
class PROJETFUSION_API UPFDesc_BidonOxygene : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonOxygene();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonArgon : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonArgon();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonMethane : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonMethane();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonHelium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonHelium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonDeuterium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonDeuterium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonTritium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonTritium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonAzoteLiquide : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonAzoteLiquide();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BidonEauLourde : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BidonEauLourde();
};

// 2026-12-12 : paliers 10 et 11 (matière dégénérée, magnétisme extrême, matériaux spatiaux, Arche)
UCLASS()
class PROJETFUSION_API UPFDesc_PlasmaQG : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PlasmaQG();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BlocCompresse : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BlocCompresse();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Neutronium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Neutronium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_PlaqueNeutronium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PlaqueNeutronium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Monopole : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Monopole();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BobineMonopolaire : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BobineMonopolaire();
};
UCLASS()
class PROJETFUSION_API UPFDesc_MatiereEtrange : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_MatiereEtrange();
};
UCLASS()
class PROJETFUSION_API UPFDesc_BlindageEtrange : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_BlindageEtrange();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ProcesseurQuarks : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ProcesseurQuarks();
};
UCLASS()
class PROJETFUSION_API UPFDesc_StabilisateurChamp : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_StabilisateurChamp();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Iridium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Iridium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_PoussiereEtoile : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PoussiereEtoile();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Helium3 : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Helium3();
};
UCLASS()
class PROJETFUSION_API UPFDesc_AlliageIrNeutronium : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_AlliageIrNeutronium();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CristalStellaire : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CristalStellaire();
};
UCLASS()
class PROJETFUSION_API UPFDesc_PastilleDHe3 : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_PastilleDHe3();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Antimatiere : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Antimatiere();
};
UCLASS()
class PROJETFUSION_API UPFDesc_ChargePropulsion : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_ChargePropulsion();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CapsuleOrbitale : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CapsuleOrbitale();
};
UCLASS()
class PROJETFUSION_API UPFDesc_SondeExtraction : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_SondeExtraction();
};
UCLASS()
class PROJETFUSION_API UPFDesc_Balise : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_Balise();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CapsuleRessources : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CapsuleRessources();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CapsuleDisque : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CapsuleDisque();
};
UCLASS()
class PROJETFUSION_API UPFDesc_CapsuleCassee : public UPFItemBase
{
	GENERATED_BODY()
public:
	UPFDesc_CapsuleCassee();
};
