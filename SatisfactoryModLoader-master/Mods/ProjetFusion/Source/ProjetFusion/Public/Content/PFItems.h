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

UCLASS(Abstract)
class PROJETFUSION_API UPFItemBase : public UFGItemDescriptor
{
	GENERATED_BODY()
public:
	/** Nom de la texture d'icône, sans préfixe ni chemin. */
	FString IconName;

	void PFSetup(const FText& Name, const FText& Desc, EResourceForm Form, EStackSize Stack, const FColor& Color = FColor::White);
	void PFSetEnergy(float EnergyMJ) { mEnergyValue = EnergyMJ; }
	void PFSetRadioactive(float Decay) { mRadioactiveDecay = Decay; }
	void PFSetCategory(TSubclassOf<UFGCategory> Category) { mCategory = Category; }
	/** Vide la taille de pile en cache (recalculée depuis mStackSize au prochain GetStackSize). */
	void PFResetStackSizeCache() { mCachedStackSize = INDEX_NONE; }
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
	void PFSetCategory(TSubclassOf<UFGCategory> Category) { mCategory = Category; }
	/** Vide la taille de pile en cache (recalculée depuis mStackSize au prochain GetStackSize). */
	void PFResetStackSizeCache() { mCachedStackSize = INDEX_NONE; }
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
