#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PFHeliumVent.generated.h"

/**
 * Source de gaz riche en hélium, posée sur la carte par le mod.
 * Un collecteur de gaz à moins de 30 m peut y capter du gaz riche en hélium.
 * Apparence par défaut : un cylindre. Tu peux créer un Blueprint enfant
 * /ProjetFusion/World/BP_HeliumVent avec un vrai modèle et des particules : il sera utilisé à la place.
 */
UCLASS(Blueprintable)
class PROJETFUSION_API APFHeliumVent : public AActor
{
	GENERATED_BODY()
public:
	APFHeliumVent();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projet Fusion")
	TObjectPtr<class UStaticMeshComponent> Mesh;
};
