#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGFactoryHologram.h"
#include "FGConstructDisqualifier.h"
#include "PFDrillModuleHologram.generated.h"

class AFGBuildableResourceExtractor;
class APFDrillModule;

/**
 * Hologramme du module de foreuse : on vise une foreuse Mk3 et le module se colle à un emplacement fixe,
 * contre son flanc (côté et décalage dans PFBalance). Ailleurs, la construction est refusée.
 * À régler dans Build_ModuleForeuse : Class Defaults > Hologram Class = PFDrillModuleHologram.
 */
UCLASS()
class PROJETFUSION_API APFDrillModuleHologram : public AFGFactoryHologram
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Module d'un autre niveau visé (ou foreuse qui en porte un) : on le remplace sur place (23/12). */
	virtual bool TryUpgrade(const FHitResult& hitResult) override;
	virtual AActor* GetUpgradedActor() const override;
	virtual bool IsValidHitResult(const FHitResult& HitResult) const override;
	virtual bool TrySnapToActor(const FHitResult& HitResult) override;
	virtual void CheckValidPlacement() override;
	/** La foreuse sur laquelle le module est collé est ignorée au test de clearance (21/12 : « Encroaching another object's
	 *  clearance! » alors que le module est à la bonne place, contre le corps de la foreuse). Les autres bâtiments comptent. */
	virtual void GetIgnoredClearanceActors(TSet<AActor*>& IgnoredActors) const override;

	/** Vrai pour une foreuse Mk3 (la seule qui accepte le module Mk1, avec la foreuse laser). */
	static bool IsMinerMk3(const AActor* Actor);
	/** Vrai si le module de cet hologramme peut se fixer sur cet extracteur (selon son niveau, voir APFDrillModule::CanAttachTo). */
	bool CanAttach(const AActor* Actor) const;
	/** Position et orientation du module accroché à cette foreuse. */
	static FTransform GetAttachTransform(const AFGBuildableResourceExtractor* Miner);

protected:
	/** Foreuse visée (nulle si on ne vise pas une foreuse Mk3). */
	TWeakObjectPtr<AFGBuildableResourceExtractor> SnappedMiner;

	/** Module remplacé. CustomSerialization : envoyé au serveur avec la demande de construction. */
	UPROPERTY(Replicated, CustomSerialization)
	TObjectPtr<APFDrillModule> UpgradedModule;
};

/** Refus : il faut viser une foreuse Mk3. */
UCLASS()
class PROJETFUSION_API UPFCDRequiresMinerMk3 : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDRequiresMinerMk3() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDMinerMk3", "Visez une foreuse compatible : Mk3 ou laser (module Mk1), laser (Mk2, Mk3), extracteur laser (module d'extracteur)"); }
};

/** Refus : cette foreuse a déjà son module. */
UCLASS()
class PROJETFUSION_API UPFCDMinerHasModule : public UFGConstructDisqualifier
{
	GENERATED_BODY()
public:
	UPFCDMinerHasModule() { mDisqfualifyingText = NSLOCTEXT("ProjetFusion", "CDMinerHasModule", "Cette foreuse a déjà un module"); }
};
