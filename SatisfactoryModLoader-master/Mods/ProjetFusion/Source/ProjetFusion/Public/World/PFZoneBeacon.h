#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FGScannableDetails.h"
#include "Content/PFItems.h"
#include "PFZoneBeacon.generated.h"

/**
 * Balises de zones pour le scanner d'objets du jeu (plan de contenu, point 1, 2026-12-10).
 * Acteurs invisibles posés par le mod au début de chaque partie (pas sauvegardés) :
 *  - un par groupe de piliers de gaz toxique ;
 *  - une grille (tous les 400 m) dans la région du marais (hélium).
 * Le scanner d'objets les trouve grâce aux deux « objets » UPFDesc_ZoneToxique / UPFDesc_ZoneHelium.
 */
UCLASS(Abstract, NotPlaceable)
class PROJETFUSION_API APFZoneBeacon : public AActor
{
	GENERATED_BODY()
public:
	APFZoneBeacon();
};

UCLASS(NotPlaceable)
class PROJETFUSION_API APFZoneBeacon_Toxique : public APFZoneBeacon
{
	GENERATED_BODY()
};

UCLASS(NotPlaceable)
class PROJETFUSION_API APFZoneBeacon_Helium : public APFZoneBeacon
{
	GENERATED_BODY()
};

/** Recherche de la balise la plus proche pour le scanner d'objets (les balises du mod ne sont pas dans les listes du jeu). */
UCLASS()
class PROJETFUSION_API UPFScanZoneDetails : public UFGScannableDetails
{
	GENERATED_BODY()
public:
	virtual FScannableActorDetails FindClosestRelevantActor(UWorld* World, const FVector& ScanLocation, const float MaxRangeSquare, TSubclassOf<AActor> ActorClassToScanFor) const override;
};

/** « Objets » du scanner d'objets : ne se fabriquent pas, servent seulement à choisir quoi chercher. */
UCLASS(Abstract)
class PROJETFUSION_API UPFZoneDescBase : public UPFItemBase
{
	GENERATED_BODY()
protected:
	void PFSetScanner(TSubclassOf<AActor> BeaconClass, const FColor& LightColor);
};

UCLASS()
class PROJETFUSION_API UPFDesc_ZoneToxique : public UPFZoneDescBase
{
	GENERATED_BODY()
public:
	UPFDesc_ZoneToxique();
};

UCLASS()
class PROJETFUSION_API UPFDesc_ZoneHelium : public UPFZoneDescBase
{
	GENERATED_BODY()
public:
	UPFDesc_ZoneHelium();
};
