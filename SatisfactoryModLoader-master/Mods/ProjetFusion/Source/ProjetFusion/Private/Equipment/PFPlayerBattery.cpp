#include "Equipment/PFPlayerBattery.h"
#include "Core/PFBalance.h"
#include "Blueprint/UserWidget.h"
#include "Content/PFItems.h"
#include "Engine/World.h"
#include "Equipment/PFEquipment.h"
#include "EngineUtils.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "FGPlayerState.h"
#include "FGPowerConnectionComponent.h"
#include "Net/UnrealNetwork.h"
#include "Resources/FGItemDescriptor.h"
#include "UI/PFBatteryWidgets.h"
#include "UI/PFVehicleHud.h"
#include "UObject/UnrealType.h"

namespace PFBatteries
{
	/** Batteries de la partie en cours (peu nombreuses : une par joueur). */
	TArray<TWeakObjectPtr<APFPlayerBattery>>& All()
	{
		static TArray<TWeakObjectPtr<APFPlayerBattery>> List;
		return List;
	}
}

APFPlayerBattery::APFPlayerBattery()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(5.f);

	USceneComponent* Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	RootComponent = Origin;
	BatterySlot = CreateDefaultSubobject<UFGInventoryComponent>(TEXT("BatterySlot"));
	BatterySlot->SetDefaultSize(1);
	Relay = CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("Relay"));
	Relay->SetupAttachment(Origin);
}

void APFPlayerBattery::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFPlayerBattery, Character);
	DOREPLIFETIME(APFPlayerBattery, Player);
	DOREPLIFETIME(APFPlayerBattery, ChargeMJ);
	DOREPLIFETIME(APFPlayerBattery, CapacityMJ);
	DOREPLIFETIME(APFPlayerBattery, Opened);
	DOREPLIFETIME(APFPlayerBattery, UsageMW);
	DOREPLIFETIME(APFPlayerBattery, bPackFirst);
	DOREPLIFETIME(APFPlayerBattery, AirJumps);
	DOREPLIFETIME(APFPlayerBattery, VehicleGear);
	DOREPLIFETIME(APFPlayerBattery, bVehicleTurbo);
}

void APFPlayerBattery::BeginPlay()
{
	Super::BeginPlay();
	PFBatteries::All().AddUnique(this);
	BatterySlot->mItemFilter.BindUObject(this, &APFPlayerBattery::FilterItem);
	if (HasAuthority())
	{
		if (!BatterySlot->GetIsReplicated()) { BatterySlot->SetIsReplicated(true); }
		if (BatterySlot->GetSizeLinear() < 1) { BatterySlot->Resize(1); }
		if (!FMath::IsFinite(ChargeMJ) || ChargeMJ < 0.f) { ChargeMJ = 0.f; }
	}
	SetRelayPowered(HasEnergy());
}

void APFPlayerBattery::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseVehicle();
	PFBatteries::All().Remove(this);
	Super::EndPlay(Reason);
}

APFPlayerBattery* APFPlayerBattery::Find(const AFGCharacterPlayer* Character)
{
	if (!Character) { return nullptr; }
	const UWorld* World = Character->GetWorld();
	const APlayerState* State = Character->GetPlayerState();
	APFPlayerBattery* ByPlayer = nullptr;
	for (const TWeakObjectPtr<APFPlayerBattery>& Weak : PFBatteries::All())
	{
		APFPlayerBattery* Battery = Weak.Get();
		if (!Battery || Battery->GetWorld() != World) { continue; }
		if (Battery->Character.Get() == Character) { return Battery; }
		if (State && Battery->Player.Get() == State) { ByPlayer = Battery; }
	}
	return ByPlayer;
}

bool APFPlayerBattery::IsBattery(TSubclassOf<UFGItemDescriptor> Item)
{
	if (!Item) { return false; }
	static const FName GameBattery(TEXT("Desc_Battery_C"));
	return Item->GetFName() == GameBattery || Item->IsChildOf(UPFDesc_BatteriePhotonique::StaticClass());
}

bool APFPlayerBattery::FilterItem(TSubclassOf<UObject> Item, int32 Index) const
{
	UClass* Class = Item.Get();
	return Class && Class->IsChildOf(UFGItemDescriptor::StaticClass()) && IsBattery(TSubclassOf<UFGItemDescriptor>(Class));
}

TSubclassOf<UFGItemDescriptor> APFPlayerBattery::GetNext(int32& OutCount) const
{
	OutCount = 0;
	FInventoryStack Stack;
	if (!BatterySlot || BatterySlot->GetSizeLinear() < 1 || !BatterySlot->GetStackFromIndex(0, Stack) || Stack.NumItems <= 0) { return nullptr; }
	const TSubclassOf<UFGItemDescriptor> Item = Stack.Item.GetItemClass();
	if (!IsBattery(Item)) { return nullptr; }
	OutCount = Stack.NumItems;
	return Item;
}

bool APFPlayerBattery::HasEnergy() const
{
	int32 Count = 0;
	return ChargeMJ > 0.f || GetNext(Count) != nullptr;
}

float APFPlayerBattery::GetTotalMJ() const
{
	int32 Count = 0;
	const TSubclassOf<UFGItemDescriptor> Next = GetNext(Count);
	return ChargeMJ + (Next ? Count * UFGItemDescriptor::GetEnergyValue(Next) : 0.f);
}

bool APFPlayerBattery::OpenNext()
{
	int32 Count = 0;
	const TSubclassOf<UFGItemDescriptor> Next = GetNext(Count);
	const float Energy = Next ? UFGItemDescriptor::GetEnergyValue(Next) : 0.f;
	if (Energy <= 0.f) { return false; }
	BatterySlot->RemoveFromIndex(0, 1);
	Opened = Next;
	CapacityMJ = Energy;
	ChargeMJ = Energy;
	ForceNetUpdate();
	return true;
}

float APFPlayerBattery::Drain(float MJ)
{
	if (!HasAuthority() || !(MJ > 0.f)) { return 0.f; }
	float Left = MJ;
	while (Left > 0.f && (ChargeMJ > 0.f || OpenNext()))
	{
		const float Taken = FMath::Min(Left, ChargeMJ);
		ChargeMJ -= Taken;
		Left -= Taken;
	}
	DrainedMJ += MJ - Left;
	return MJ - Left;
}

void APFPlayerBattery::SetRelayPowered(bool bPowered)
{
	// Le hover demande seulement à sa borne si elle a du courant : pas besoin de circuit.
	static const FBoolProperty* HasPowerProp = FindFProperty<FBoolProperty>(UFGPowerConnectionComponent::StaticClass(), TEXT("mHasPower"));
	if (Relay && HasPowerProp && HasPowerProp->GetPropertyValue_InContainer(Relay) != bPowered) { HasPowerProp->SetPropertyValue_InContainer(Relay, bPowered); }
}

void APFPlayerBattery::SetOwnerPlayer(AFGCharacterPlayer* NewCharacter)
{
	Character = NewCharacter;
	if (AFGPlayerState* State = NewCharacter ? NewCharacter->GetPlayerState<AFGPlayerState>() : nullptr) { Player = State; }
	ForceNetUpdate();
}

void APFPlayerBattery::Forget()
{
	Player = nullptr;
}

void APFPlayerBattery::ResetPistolIntro()
{
	AFGPlayerState* State = IsValid(Character) ? Character->GetPlayerState<AFGPlayerState>() : nullptr;
	if (!State) { return; }
	bPistolIntroReset = true;
	const FArrayProperty* Seen = FindFProperty<FArrayProperty>(AFGPlayerState::StaticClass(), TEXT("mRememberedFirstTimeEquipmentClasses"));
	const FObjectPropertyBase* Inner = Seen ? CastField<FObjectPropertyBase>(Seen->Inner) : nullptr;
	if (!Inner) { return; }
	FScriptArrayHelper List(Seen, Seen->ContainerPtrToValuePtr<void>(State));
	for (int32 i = List.Num() - 1; i >= 0; --i)
	{
		if (Inner->GetObjectPropertyValue(List.GetRawPtr(i)) == APFLaserPistol::StaticClass()) { List.RemoveValues(i, 1); }
	}
}

void APFPlayerBattery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsValid(Character)) { SetActorLocation(Character->GetActorLocation()); }
	UpdateDoubleJump();
	UpdateVehicle(DeltaSeconds);
	SetRelayPowered(HasEnergy());
	if (!HasAuthority()) { return; }
	if (!bPistolIntroReset) { ResetPistolIntro(); }
	UsageTimer += DeltaSeconds;
	if (UsageTimer >= 0.5f)
	{
		const float Now = DrainedMJ / UsageTimer;   // MJ par seconde = MW
		UsageMW = FMath::Abs(Now - UsageMW) < 1.f ? Now : FMath::Lerp(UsageMW, Now, Now > UsageMW ? 1.f : 0.6f);
		if (UsageMW < 1.f) { UsageMW = 0.f; }
		DrainedMJ = 0.f;
		UsageTimer = 0.f;
	}
}

// ---------------------------------------------------------------- Sous-système
APFEquipmentSubsystem::APFEquipmentSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnLocal;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}

void APFEquipmentSubsystem::GiveBatteries()
{
	UWorld* World = GetWorld();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		AFGCharacterPlayer* Character = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
		if (!Character) { continue; }   // en véhicule ou en train de réapparaître : rien à changer
		APFPlayerBattery* Battery = APFPlayerBattery::Find(Character);
		if (!Battery)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Battery = World->SpawnActor<APFPlayerBattery>(APFPlayerBattery::StaticClass(), FTransform::Identity, Params);
			if (!Battery) { continue; }
			UE_LOG(LogProjetFusion, Display, TEXT("[Batterie] emplacement créé pour %s"), *Character->GetName());
		}
		const AFGPlayerState* State = Character->GetPlayerState<AFGPlayerState>();
		if (Battery->GetCharacter() != Character || (State && Battery->GetPlayer() != State)) { Battery->SetOwnerPlayer(Character); }
		// Une seule batterie par joueur : celle du personnage rechargé avec la partie l'emporte sur une neuve.
		if (!State) { continue; }
		for (TActorIterator<APFPlayerBattery> Other(World); Other; ++Other)
		{
			if (*Other == Battery || Other->GetPlayer() != State) { continue; }
			Other->Forget();
			if (!IsValid(Other->GetCharacter()) && Other->GetTotalMJ() <= 0.f) { Other->Destroy(); }
		}
	}
}

void APFEquipmentSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	if (!World) { return; }
	if (GetNetMode() != NM_Client) { GiveBatteries(); }
	if (GetNetMode() == NM_DedicatedServer) { return; }
	AFGPlayerController* Local = Cast<AFGPlayerController>(World->GetFirstPlayerController());
	if (!Local || !Local->IsLocalController() || !Local->GetHUD()) { return; }
	if (!Hud || Hud->GetOwningPlayer() != Local)
	{
		if (Hud) { Hud->RemoveFromParent(); }
		Hud = CreateWidget<UPFBatteryHud>(Local, UPFBatteryHud::StaticClass());
		if (Hud) { Hud->AddToViewport(-5); }   // sous les fenêtres du jeu
		if (VehicleHud) { VehicleHud->RemoveFromParent(); }
		VehicleHud = CreateWidget<UPFVehicleHud>(Local, UPFVehicleHud::StaticClass());
		if (VehicleHud) { VehicleHud->AddToViewport(-5); }
	}
}

void APFEquipmentSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hud) { Hud->RemoveFromParent(); Hud = nullptr; }
	if (VehicleHud) { VehicleHud->RemoveFromParent(); VehicleHud = nullptr; }
	Super::EndPlay(Reason);
}
