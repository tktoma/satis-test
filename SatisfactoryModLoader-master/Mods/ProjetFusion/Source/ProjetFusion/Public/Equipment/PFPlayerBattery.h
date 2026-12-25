#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "GameFramework/Actor.h"
#include "Resources/FGItemDescriptor.h"
#include "Subsystem/ModSubsystem.h"
#include "PFPlayerBattery.generated.h"

class AFGCharacterPlayer;
class AFGPlayerState;
class AFGWheeledVehicle;
class UFGInventoryComponent;
class UFGPowerConnectionComponent;
class UPFBatteryHud;
class UPFVehicleHud;

/**
 * Emplacement de batterie d'un joueur (2026-12-24, tktoma : « rajouter un slot joueur dédié aux batteries pour choisir la batterie à utiliser »).
 * Un acteur par joueur, sauvegardé et répliqué : l'emplacement (batteries du jeu ou batteries photoniques) et la charge de la batterie
 * entamée, partagée par le hover, le bouclier et le pistolet laser. Quand elle est vide, la suivante est prise dans l'emplacement.
 * Il porte aussi le choix de priorité du double saut (Blade Runners Mk2, PFDoubleJump.cpp) et le « relais » : une borne électrique cachée qui suit le joueur, sur laquelle le hover se branche hors du réseau.
 */
UCLASS(NotPlaceable)
class PROJETFUSION_API APFPlayerBattery : public AActor, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	APFPlayerBattery();

	/** Batterie de ce personnage (nullptr tant que le serveur ne l'a pas créée). */
	static APFPlayerBattery* Find(const AFGCharacterPlayer* Character);
	/** Batterie du jeu ou batterie photonique. */
	static bool IsBattery(TSubclassOf<UFGItemDescriptor> Item);

	/** Serveur : consomme jusqu'à MJ mégajoules (en ouvrant les batteries suivantes) et rend ce qui a été fourni. */
	float Drain(float MJ);
	bool HasEnergy() const;
	/** Énergie de la batterie entamée et de celles de l'emplacement (MJ). */
	float GetTotalMJ() const;
	float GetChargeMJ() const { return ChargeMJ; }
	float GetCapacityMJ() const { return CapacityMJ; }
	/** Puissance tirée en ce moment (MW), moyenne sur une seconde. */
	float GetUsageMW() const { return UsageMW; }
	TSubclassOf<UFGItemDescriptor> GetOpened() const { return Opened; }
	/** Batterie suivante dans l'emplacement et nombre restant. */
	TSubclassOf<UFGItemDescriptor> GetNext(int32& OutCount) const;

	UFGInventoryComponent* GetSlot() const { return BatterySlot; }
	UFGPowerConnectionComponent* GetRelay() const { return Relay; }
	void SetRelayPowered(bool bPowered);

	AFGCharacterPlayer* GetCharacter() const { return Character; }
	AFGPlayerState* GetPlayer() const { return Player; }
	void SetOwnerPlayer(AFGCharacterPlayer* NewCharacter);
	void Forget();

	/** Blade Runners Mk2 : en l'air, la touche de saut lance le sac à dos (vrai) ou le deuxième saut (faux) en premier. */
	bool IsPackFirst() const { return bPackFirst; }
	/** Serveur. */
	void SetPackFirst(bool bNew) { bPackFirst = bNew; ForceNetUpdate(); }

	// Véhicule conduit : vitesses et turbo (Private/Vehicles/PFVehicleDrive.cpp).
	AFGWheeledVehicle* GetDriven() const;
	/** Vitesse engagée, de 0 à 4. */
	int32 GetGear() const { return Gear; }
	bool IsTurboOn() const { return bTurboOn; }
	/** Jauge du turbo, de 0 à 1. */
	float GetTurboCharge() const { return TurboCharge; }
	/** Serveur : demande d'un joueur invité. */
	void SetVehicleDrive(int32 NewGear, bool bTurbo);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& out_dependentObjects) override {}
	virtual bool ShouldSave_Implementation() const override { return true; }
	virtual bool NeedTransform_Implementation() override { return false; }

private:
	bool FilterItem(TSubclassOf<UObject> Item, int32 Index) const;
	bool OpenNext();
	void UpdateDoubleJump();
	void ResetPistolIntro();
	void PlayAirJump() const;
	UFUNCTION() void OnRep_AirJumps();
	void UpdateVehicle(float DeltaSeconds);
	void ReadVehicleKeys();
	void ReleaseVehicle();

	UPROPERTY(VisibleAnywhere, SaveGame)
	TObjectPtr<UFGInventoryComponent> BatterySlot;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UFGPowerConnectionComponent> Relay;

	UPROPERTY(SaveGame, Replicated) TObjectPtr<AFGCharacterPlayer> Character;
	UPROPERTY(SaveGame, Replicated) TObjectPtr<AFGPlayerState> Player;
	UPROPERTY(SaveGame, Replicated) float ChargeMJ = 0.f;
	UPROPERTY(SaveGame, Replicated) float CapacityMJ = 0.f;
	UPROPERTY(SaveGame, Replicated) TSubclassOf<UFGItemDescriptor> Opened;
	UPROPERTY(Replicated) float UsageMW = 0.f;
	UPROPERTY(SaveGame, Replicated) bool bPackFirst = false;
	/** Présentation du pistolet laser rendue aux parties où il a déjà été pris en main sans elle (25/12). */
	UPROPERTY(SaveGame) bool bPistolIntroReset = false;
	/** Doubles sauts faits, pour montrer l'effet aux autres joueurs. */
	UPROPERTY(ReplicatedUsing = OnRep_AirJumps) uint8 AirJumps = 0;
	bool bRaisedJump = false;
	int32 LastJumpCount = 0;

	/** Vitesse choisie, gardée d'un véhicule et d'une partie à l'autre. */
	UPROPERTY(SaveGame, Replicated) uint8 VehicleGear = 0;
	/** Turbo en marche, pour l'effet chez les autres joueurs. */
	UPROPERTY(Replicated) bool bVehicleTurbo = false;
	TWeakObjectPtr<AFGWheeledVehicle> Driven;
	int32 Gear = 0;
	float TurboCharge = 1.f;
	/** Facteur de vitesse appliqué en ce moment (rejoint sa valeur en douceur). */
	float DriveFactor = 1.f;
	bool bTurboOn = false;
	bool bTurboAsked = false;          // touche tenue
	bool bTurboSpent = false;          // jauge vidée : relâcher la touche avant de repartir
	bool bGearKeyHeld = false;

	float DrainedMJ = 0.f;
	float UsageTimer = 0.f;
};

/** Donne sa batterie à chaque joueur (serveur) et affiche la jauge du joueur local (chaque ordinateur). */
UCLASS()
class PROJETFUSION_API APFEquipmentSubsystem : public AModSubsystem
{
	GENERATED_BODY()
public:
	APFEquipmentSubsystem();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void GiveBatteries();

	UPROPERTY(Transient) TObjectPtr<UPFBatteryHud> Hud;
	UPROPERTY(Transient) TObjectPtr<UPFVehicleHud> VehicleHud;
};
