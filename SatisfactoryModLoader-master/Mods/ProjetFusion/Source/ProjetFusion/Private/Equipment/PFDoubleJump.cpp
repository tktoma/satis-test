#include "Equipment/PFDoubleJump.h"
#include "Core/PFBalance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Equipment/FGEquipment.h"
#include "Equipment/FGHoverPack.h"
#include "Equipment/FGJetPack.h"
#include "Equipment/PFPlayerBattery.h"
#include "FGCharacterPlayer.h"
#include "FGJumpingStilts.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

namespace PFEquip
{
	// PFEquipment.cpp
	UStaticMesh* Mesh(const FString& Name);
	UMaterialInterface* Material(const TCHAR* Name);
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Socket, UStaticMesh* InMesh, const FTransform& Relative);
}

namespace PFJump
{
	constexpr float BurstSeconds = 0.32f;
	constexpr float WaveSeconds = 0.5f;
	const TCHAR* const SoundSet = TEXT("HoverMk2");
	constexpr int32 SndBoost = 4;                  // poussée du hover Mk2

	/** Le sac peut-il servir maintenant ? Jetpack : du carburant dans le réservoir ; hover : une prise ou une batterie. */
	bool IsPackReady(const AFGCharacterPlayer* Player)
	{
		const AFGEquipment* Pack = Player->GetEquipmentInSlot(EEquipmentSlot::ES_BACK);
		if (const AFGHoverPack* Hover = Cast<AFGHoverPack>(Pack)) { return Hover->HasConnection(); }
		if (Cast<AFGJetPack>(Pack))
		{
			static const FFloatProperty* Fuel = FindFProperty<FFloatProperty>(AFGJetPack::StaticClass(), TEXT("mCurrentFuel"));
			return Fuel && Fuel->GetPropertyValue_InContainer(Pack) > 0.01f;
		}
		return false;
	}
}

bool PFDoubleJump::IsWearing(const AFGCharacterPlayer* Player)
{
	const AFGEquipment* Legs = Player ? Player->GetEquipmentInSlot(EEquipmentSlot::ES_LEGS) : nullptr;
	return Legs && Legs->GetClass()->GetName().StartsWith(TEXT("Equip_JumpingStiltsMk2"));
}

bool PFDoubleJump::IsReady(const AFGCharacterPlayer* Player)
{
	return Player && Player->JumpMaxCount >= 2 && Player->JumpCurrentCount < 2;
}

// ================================================================ Règle du saut (serveur et joueur concerné)
void APFPlayerBattery::UpdateDoubleJump()
{
	AFGCharacterPlayer* Who = Character;
	if (!IsValid(Who)) { return; }
	const bool bMk2 = PFDoubleJump::IsWearing(Who);
	if (Who->HasAuthority() || Who->IsLocallyControlled())
	{
		// Le personnage d'Unreal sait déjà sauter plusieurs fois : le nombre permis suffit, et le réseau suit. Sac d'abord : le deuxième saut
		// n'est permis que quand le sac ne peut pas servir.
		if (bMk2 || bRaisedJump)
		{
			const int32 Allowed = bMk2 && (!bPackFirst || !PFJump::IsPackReady(Who)) ? 2 : 1;
			if (Who->JumpMaxCount != Allowed) { Who->JumpMaxCount = Allowed; }
			bRaisedJump = bMk2;
		}
		const int32 Count = Who->JumpCurrentCount;
		if (bMk2 && Count >= 2 && LastJumpCount < 2)
		{
			if (HasAuthority())
			{
				++AirJumps;
				ForceNetUpdate();
			}
			PlayAirJump();
		}
		LastJumpCount = Count;
	}
	if (bMk2 && GetNetMode() != NM_DedicatedServer)
	{
		AFGEquipment* Legs = Who->GetEquipmentInSlot(EEquipmentSlot::ES_LEGS);
		if (!Legs->FindComponentByClass<UPFDoubleJumpFx>()) { NewObject<UPFDoubleJumpFx>(Legs, TEXT("PFDoubleJumpFx"))->RegisterComponent(); }
	}
}

void APFPlayerBattery::OnRep_AirJumps()
{
	if (IsValid(Character) && !Character->IsLocallyControlled()) { PlayAirJump(); }     // le joueur lui-même l'a déjà vu
}

void APFPlayerBattery::PlayAirJump() const
{
	const AFGEquipment* Legs = IsValid(Character) ? Character->GetEquipmentInSlot(EEquipmentSlot::ES_LEGS) : nullptr;
	if (UPFDoubleJumpFx* Fx = Legs ? Legs->FindComponentByClass<UPFDoubleJumpFx>() : nullptr) { Fx->Burst(); }
}

// ================================================================ Propulseurs, jets, onde
UPFDoubleJumpFx::UPFDoubleJumpFx()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UPFDoubleJumpFx::Build()
{
	UStaticMesh* Thruster = PFEquip::Mesh(TEXT("SM_LamesMk2_Propulseur"));
	if (!Thruster) { return false; }
	// La lame gauche est sur l'équipement, la droite sur son double (AFGEquipmentChild).
	TArray<AActor*> Owners = { GetOwner() };
	static const FObjectPropertyBase* ChildProp = FindFProperty<FObjectPropertyBase>(AFGEquipment::StaticClass(), TEXT("mChildEquipment"));
	if (AActor* Child = ChildProp ? Cast<AActor>(ChildProp->GetObjectPropertyValue_InContainer(GetOwner())) : nullptr) { Owners.Add(Child); }
	if (Owners.Num() < 2 && BuildTries < 60) { return true; }     // le double arrive un peu après
	UStaticMesh* JetMesh = PFEquip::Mesh(TEXT("SM_PF_Jet"));
	UMaterialInterface* Flame = PFEquip::Material(TEXT("M_PFJetHover"));
	JetMaterial = Flame ? UMaterialInstanceDynamic::Create(Flame, this) : nullptr;
	for (AActor* Side : Owners)
	{
		TInlineComponentArray<USkeletalMeshComponent*> Skeletons(Side);
		for (USkeletalMeshComponent* Skeleton : Skeletons)
		{
			if (!Skeleton || !Skeleton->GetSkeletalMeshAsset() || !Skeleton->GetSkeletalMeshAsset()->GetName().Contains(TEXT("JumpingStilt"))) { continue; }
			UStaticMeshComponent* Body = PFEquip::AddMesh(Side, Skeleton, NAME_None, Thruster, FTransform::Identity);
			if (!Body) { continue; }
			if (!Glow && Body->GetMaterial(0)) { Glow = UMaterialInstanceDynamic::Create(Body->GetMaterial(0), this); }
			if (Glow) { for (int32 i = 0; i < Body->GetNumMaterials(); ++i) { Body->SetMaterial(i, Glow); } }
			Copy(Skeleton, Body);
			Blades.Add(Skeleton);
			Bodies.Add(Body);
			for (const float X : { -7.6f, 7.6f })
			{
				// Sortie des tuyères du modèle (Modeles3D/Equipements/lames.py), penchées de 20° vers l'arrière.
				UStaticMeshComponent* Jet = PFEquip::AddMesh(Side, Body, NAME_None, JetMesh, FTransform(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-20.f)), FVector(X, -25.2, -20.0), FVector(JetWidth, JetWidth, 0.2)));
				if (!Jet) { continue; }
				if (JetMaterial) { Jet->SetMaterial(0, JetMaterial); }
				Jet->SetCastShadow(false);
				Jet->SetHiddenInGame(true);
				Copy(Skeleton, Jet);
				Jets.Add(Jet);
			}
		}
	}
	if (Bodies.Num() == 0) { return false; }
	// Onde sous les pieds : reste là où le joueur a sauté.
	if (UMaterialInterface* Ring = PFEquip::Material(TEXT("M_PFOndeNeutron")))
	{
		Wave = PFEquip::AddMesh(GetOwner(), GetOwner()->GetRootComponent(), NAME_None, PFEquip::Mesh(TEXT("SM_PF_Sphere")), FTransform::Identity);
		if (Wave)
		{
			WaveMaterial = UMaterialInstanceDynamic::Create(Ring, this);
			Wave->SetMaterial(0, WaveMaterial);
			Wave->SetUsingAbsoluteLocation(true);
			Wave->SetUsingAbsoluteRotation(true);
			Wave->SetUsingAbsoluteScale(true);
			Wave->SetCastShadow(false);
			Wave->SetHiddenInGame(true);
		}
	}
	return true;
}

void UPFDoubleJumpFx::Copy(const USkeletalMeshComponent* From, UStaticMeshComponent* To)
{
	To->SetOnlyOwnerSee(From->bOnlyOwnerSee);
	To->SetOwnerNoSee(From->bOwnerNoSee);
	To->SetCastShadow(To->CastShadow && From->CastShadow);
}

void UPFDoubleJumpFx::Burst()
{
	const AFGEquipment* Legs = Cast<AFGEquipment>(GetOwner());
	const AFGCharacterPlayer* Player = Legs ? Cast<AFGCharacterPlayer>(Legs->GetInstigator()) : nullptr;
	const FVector Feet = Player ? Player->GetActorLocation() - FVector(0.f, 0.f, Player->GetSimpleCollisionHalfHeight()) : GetOwner()->GetActorLocation();
	SinceBurst = 0.f;
	if (Wave) { Wave->SetWorldLocation(Feet); }
	if (UWorld* World = GetWorld()) { FPFSoundBank::PlayAt(World, PFJump::SoundSet, PFJump::SndBoost, Feet); }
}

void UPFDoubleJumpFx::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bFailed) { return; }
	if (Bodies.Num() == 0)
	{
		++BuildTries;
		bFailed = !Build();
		if (Bodies.Num() == 0) { return; }
	}
	const AFGEquipment* Legs = Cast<AFGEquipment>(GetOwner());
	const AFGCharacterPlayer* Player = Legs ? Cast<AFGCharacterPlayer>(Legs->GetInstigator()) : nullptr;
	SinceBurst += DeltaTime;
	for (int32 i = 0; i < Bodies.Num(); ++i)
	{
		if (!Bodies[i] || !Blades[i]) { continue; }
		const bool bSeen = Blades[i]->GetVisibleFlag() && !Blades[i]->bHiddenInGame;
		if (Bodies[i]->GetVisibleFlag() != bSeen) { Bodies[i]->SetVisibility(bSeen, true); }
	}

	const float Thrust = FMath::Clamp(1.f - SinceBurst / PFJump::BurstSeconds, 0.f, 1.f);
	for (UStaticMeshComponent* Jet : Jets)
	{
		if (!Jet) { continue; }
		if (Jet->bHiddenInGame != (Thrust <= 0.f)) { Jet->SetHiddenInGame(Thrust <= 0.f); }
		if (Thrust > 0.f) { Jet->SetRelativeScale3D(FVector(JetWidth * (0.8f + 0.2f * Thrust), JetWidth * (0.8f + 0.2f * Thrust), 0.08f + 0.42f * Thrust)); }     // 8 à 50 cm
	}
	// Chevrons et cœur : pleins quand le double saut est prêt, presque éteints tant qu'on n'a pas touché le sol.
	const bool bLocal = Player && Player->IsLocallyControlled();
	const float Wanted = Thrust > 0.f ? 14.f : (bLocal && !PFDoubleJump::IsReady(Player) ? 0.5f : 4.f);
	Light = FMath::FInterpTo(Light, Wanted, DeltaTime, Thrust > 0.f ? 30.f : 7.f);
	if (Glow) { Glow->SetScalarParameterValue(TEXT("Lumiere"), Light); }

	if (!Wave) { return; }
	const float Age = SinceBurst / PFJump::WaveSeconds;
	if (Wave->bHiddenInGame != (Age >= 1.f)) { Wave->SetHiddenInGame(Age >= 1.f); }
	if (Age >= 1.f) { return; }
	const float Reach = 1.f - FMath::Square(1.f - Age);       // vite au départ, puis ralentit
	Wave->SetWorldScale3D(FVector(0.25f + 1.35f * Reach, 0.25f + 1.35f * Reach, 0.10f * (1.f - 0.6f * Age)));
	if (WaveMaterial) { WaveMaterial->SetScalarParameterValue(TEXT("Intensite"), 1.6f * FMath::Square(1.f - Age)); }
}
