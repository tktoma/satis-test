#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PFLaserTrail.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;

/**
 * Traînée du pistolet laser : la matière brûlée suit le rayon sans trou, rouge vif puis sombre, et s'efface au bout d'une demi-minute.
 * Un ruban de décalques posés bout à bout sur la surface (matériau M_PFBrulureLaser). Seulement visuel : chaque ordinateur a la sienne.
 */
UCLASS(NotPlaceable, Transient)
class PROJETFUSION_API APFLaserTrail : public AActor
{
	GENERATED_BODY()
public:
	APFLaserTrail();
	virtual void Tick(float DeltaSeconds) override;

	/** Le rayon touche la surface ici : à appeler à chaque image. */
	void Follow(const FVector& Point, const FVector& Normal, float DeltaSeconds);
	/** Le rayon a quitté la surface : la traînée suivante sera séparée. */
	void Lift();
	/** Plus de pistolet : l'acteur disparaît quand tout a refroidi. */
	void Finish();

private:
	struct FPiece
	{
		float Age = 0.f;
		bool bUsed = false;
	};

	int32 Lay(const FVector& From, const FVector& To, const FVector& Normal, float HalfWidth, bool bRound);
	void Remove(int32 Index);

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Origin;
	UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Decals;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
	TArray<FPiece> Pieces;
	int32 Next = 0;
	/** Flaque sous le rayon quand il ne bouge pas : reste chaude et s'élargit. */
	int32 Pool = INDEX_NONE;
	FVector LastPoint = FVector::ZeroVector;
	FVector LastNormal = FVector::UpVector;
	float Dwell = 0.f;
	/** Longueur déjà brûlée : le grain de la brûlure continue d'un morceau à l'autre. */
	float Travelled = 0.f;
	bool bDown = false;
	bool bFinished = false;
};
