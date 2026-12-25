#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "Resources/FGItemDescriptor.h"
#include "PFRemoteCallObject.generated.h"

class AFGBuildableFactory;
class AFGBuildableTrainPlatformCargo;

/**
 * Appels client → serveur du mod (multijoueur).
 * Enregistré par UPFGameInstanceModule.
 */
UCLASS()
class PROJETFUSION_API UPFRemoteCallObject : public UFGRemoteCallObject
{
	GENERATED_BODY()
public:
	/** Règle la vitesse d'une machine (Potential : 1 = 100 %). Borné côté serveur. */
	UFUNCTION(Server, Reliable)
	void Server_SetPotential(AFGBuildableFactory* Factory, float Potential);

	/** Pose un shard de l'inventaire du joueur dans la machine. */
	UFUNCTION(Server, Reliable)
	void Server_AddShard(AFGBuildableFactory* Factory);

	/** Retire un shard de la machine et le rend au joueur. */
	UFUNCTION(Server, Reliable)
	void Server_RemoveShard(AFGBuildableFactory* Factory);

	/** Quai de fret Mk2 : ressource d'une sortie (vide = ordre de l'inventaire). */
	UFUNCTION(Server, Reliable)
	void Server_SetPortFilter(AFGBuildableTrainPlatformCargo* Platform, int32 Port, TSubclassOf<UFGItemDescriptor> Item);

	/** Wagon ou quai à fluide Mk2 : vide une cuve (jamais si le contenu est radioactif). */
	UFUNCTION(Server, Reliable)
	void Server_FlushTank(AActor* Holder, int32 Tank);

	/** Blade Runners Mk2 : sac à dos avant le double saut, ou l'inverse. */
	UFUNCTION(Server, Reliable)
	void Server_SetPackFirst(bool bPackFirst);

	/** Véhicule : vitesse engagée et touche du turbo. */
	UFUNCTION(Server, Reliable)
	void Server_SetVehicleDrive(uint8 Gear, bool bTurbo);

	/** Inventaire du joueur propriétaire de cet objet (serveur). */
	class UFGInventoryComponent* GetPlayerInventory() const;

	/** Applique un réglage de vitesse avec les bornes de la machine. Doit être appelé sur le serveur. */
	static void ApplyPotential(AFGBuildableFactory* Factory, float Potential);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** SML exige au moins une propriété répliquée sur un objet d'appels distants. */
	UPROPERTY(Replicated)
	bool bDummy = false;
};
