#include "Equipment/PFEquipment.h"
#include "Core/PFBalance.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Components/AudioComponent.h"
#include "Creature/FGCreature.h"
#include "TimerManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Content/PFContentBase.h"
#include "Engine/DamageEvents.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "FGDestructibleActor.h"
#include "FGFoliageIdentifier.h"
#include "FGFoliageLibrary.h"
#include "FGFoliageRemovalSubsystem.h"
#include "Equipment/PFPlayerBattery.h"
#include "FactoryGame.h"
#include "FGCategory.h"
#include "FGCharacterPlayer.h"
#include "Equipment/PFLaserTrail.h"
#include "FGHealthComponent.h"
#include "Resources/FGResourceDescriptor.h"
#include "Resources/FGResourceNode.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace PFEquip
{
	const TCHAR* const SoundShield = TEXT("Bouclier");
	const TCHAR* const SoundPistol = TEXT("PistoletLaser");
	// Bouclier : 1 recharge (boucle), 2 impact, 3 bouclier tombé, 4 bouclier plein.
	constexpr int32 ShieldLoop = 1, ShieldHit = 2, ShieldBreak = 3, ShieldFull = 4;
	// Pistolet : 1 rayon (boucle), 2 allumage, 3 extinction, 4 matière qui fond (boucle), 5 détente à vide.
	constexpr int32 PistolBeam = 1, PistolStart = 2, PistolStop = 3, PistolImpact = 4, PistolDry = 5;

	UStaticMesh* Mesh(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Equipment/Mesh/%s.%s"), *Name, *Name);
		UStaticMesh* Found = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Found) { UE_LOG(LogProjetFusion, Warning, TEXT("[Équipements] maillage absent : %s (Outils/pf_equipements.py dans l'éditeur)"), *Path); }
		return Found;
	}

	UMaterialInterface* Material(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Equipment/Materials/%s.%s"), Name, Name);
		return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UTexture2D* Texture(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Equipment/Textures/%s.%s"), Name, Name);
		UTexture2D* Found = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		// Posée à la main sur un matériau du jeu, la texture n'est pas suivie par le chargement progressif d'Unreal : elle resterait floue
		// (pistolet laser en main, tktoma, 25/12). On demande toute sa finesse.
		if (Found) { Found->SetForceMipLevelsToBeResident(1.0e7f); }
		return Found;
	}

	UNiagaraSystem* Effect(const TCHAR* Path)
	{
		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		return System;
	}

	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Socket, UStaticMesh* InMesh, const FTransform& Relative)
	{
		if (!Owner || !Parent || !InMesh) { return nullptr; }
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(InMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(Parent, Socket);
		Part->SetRelativeTransform(Relative);
		Part->RegisterComponent();
		return Part;
	}

	/** Pose de repos d'un os, dans le repère du maillage. */
	FTransform RestPose(const USkeletalMeshComponent* Skeletal, FName Bone)
	{
		const USkeletalMesh* Asset = Skeletal ? Skeletal->GetSkeletalMeshAsset() : nullptr;
		return Asset && Asset->GetRefSkeleton().FindBoneIndex(Bone) != INDEX_NONE ? FTransform(Asset->GetComposedRefPoseMatrix(Bone)) : FTransform::Identity;
	}

	/** Un seul matériau animable pour toutes ces pièces. */
	UMaterialInstanceDynamic* ShareMaterial(UObject* Outer, const TArray<TObjectPtr<UStaticMeshComponent>>& Parts, UMaterialInstanceDynamic* Existing = nullptr)
	{
		UMaterialInstanceDynamic* Shared = Existing;
		for (UStaticMeshComponent* Part : Parts)
		{
			if (!Part) { continue; }
			if (!Shared && Part->GetMaterial(0)) { Shared = UMaterialInstanceDynamic::Create(Part->GetMaterial(0), Outer); }
			if (Shared) { for (int32 i = 0; i < Part->GetNumMaterials(); ++i) { Part->SetMaterial(i, Shared); } }
		}
		return Shared;
	}

	void Destroy(TObjectPtr<UStaticMeshComponent>& Part) { if (IsValid(Part)) { Part->DestroyComponent(); } Part = nullptr; }
	void DestroyAll(TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
	{
		for (UStaticMeshComponent* Part : Parts) { if (IsValid(Part)) { Part->DestroyComponent(); } }
		Parts.Reset();
	}

	/** Boucle qui suit un point : lancée, déplacée ou éteinte selon le niveau voulu (0 à 1). */
	void Loop(UWorld* World, TObjectPtr<UAudioComponent>& Voice, const TCHAR* Set, int32 Index, const FVector& At, float Level, float Pitch = 1.f)
	{
		if (Voice && !Voice->IsPlaying()) { FPFSoundBank::Release(Voice, 0.f); Voice = nullptr; }
		if (Level <= 0.01f) { if (Voice) { FPFSoundBank::Release(Voice, 0.12f); Voice = nullptr; } return; }
		if (!Voice && FPFSoundBank::HasSounds(Set)) { Voice = FPFSoundBank::PlayAt(World, Set, Index, At, 0.05f); }
		if (!Voice) { return; }
		Voice->SetWorldLocation(At);
		Voice->SetVolumeMultiplier(FMath::Max(Level * FPFSoundBank::GetVolume(), 0.001f));
		Voice->SetPitchMultiplier(Pitch);
	}
}

// ================================================================ Objets
void UPFEquipmentDescBase::PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc)
{
	AssetName = InAssetName;
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_ONE;
	mCachedStackSize = 1;
	mCanBeDiscarded = true;
	mRememberPickUp = true;
}

void UPFEquipmentDescBase::PFFinish(UClass* EquipmentClass, TSubclassOf<UFGCategory> Category)
{
	PFKeepAlive(EquipmentClass);
	mEquipmentClass = EquipmentClass;
	mCategory = Category;
	mCachedStackSize = 1;
	const FString IconPath = FString::Printf(TEXT("/ProjetFusion/Icons/T_%s.T_%s"), *AssetName, *AssetName);
	if (UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *IconPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		PFKeepAlive(Icon);
		UFGItemDescriptor::SetSmallIcon(GetClass(), Icon);
		UFGItemDescriptor::SetBigIcon(GetClass(), Icon);
	}
	else { UE_LOG(LogProjetFusion, Warning, TEXT("[Équipements] icône absente : %s"), *IconPath); }
	if (UStaticMesh* Mesh = PFEquip::Mesh(TEXT("SM_") + AssetName))
	{
		PFKeepAlive(Mesh);
		mConveyorMesh = Mesh;
	}
}

UPFDesc_HoverMk2::UPFDesc_HoverMk2()
{
	PFSetup(TEXT("HoverMk2"), LOCTEXT("HoverMk2", "Hover pack Mk2"),
		LOCTEXT("HoverMk2_D", "Quatre turbines et un cœur photonique : vole partout, deux fois plus vite que le hover pack (59 km/h, 112 km/h en sprint).\n\nHors du réseau électrique, il tire 200 MW de la batterie du joueur : 30 secondes de vol par batterie, 2 minutes par batterie photonique. Près d'une prise du réseau, il se branche tout seul et n'use pas la batterie."));
}
UPFDesc_LamesMk2::UPFDesc_LamesMk2()
{
	PFSetup(TEXT("LamesMk2"), LOCTEXT("LamesMk2", "Blade Runners Mk2"),
		LOCTEXT("LamesMk2_D", "Blade Runners à propulseurs photoniques : la même course et le même saut, plus un deuxième saut en l'air.\n\nAvec un jetpack ou un hover pack (Mk1 ou Mk2), choisissez dans l'inventaire ce que la touche de saut lance en premier : le double saut ou le sac à dos."));
}
UPFDesc_Bouclier::UPFDesc_Bouclier()
{
	PFSetup(TEXT("Bouclier"), LOCTEXT("Bouclier", "Bouclier électrique"),
		LOCTEXT("Bouclier_D", "Harnais à champ électrique, porté à la place de la combinaison. Absorbe 200 points de dégâts, puis se recharge après 5 secondes sans coup. L'assaut d'une créature est arrêté net, et la créature repoussée si elle est encore en vie.\n\nLa recharge prend 100 MJ par point dans la batterie du joueur : 60 points par batterie, 240 par batterie photonique. Arrête aussi toutes les radiations tant que la batterie a du courant. Le coût suit la jauge de radiations : de 20 MW loin de la source à 600 MW jauge pleine, soit 10 secondes par batterie et 40 par batterie photonique. Ne protège pas du gaz."));
}
UPFDesc_PistoletLaser::UPFDesc_PistoletLaser()
{
	PFSetup(TEXT("PistoletLaser"), LOCTEXT("PistoletLaser", "Pistolet laser"),
		LOCTEXT("PistoletLaser_D", "Rayon continu tant que la détente est tenue : 50 points de dégâts par seconde, jusqu'à 150 mètres, sans recharger.\n\nTire 500 MJ par seconde de la batterie du joueur : 12 secondes de rayon par batterie, 48 secondes par batterie photonique.\n\nÀ moins de 15 mètres, il sert d'outil : il fauche les plantes, abat les arbres (0,8 seconde) et casse les rochers (1,5 seconde). Il ramasse aussi le minerai des gisements, trois fois plus vite que la pioche. Tout va dans l'inventaire."));
}

// ================================================================ Bouclier électrique
APFEnergyShield::APFEnergyShield()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	bReplicates = true;
	mEquipmentSlot = EEquipmentSlot::ES_BODY;
	if (!RootComponent) { RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("PFOrigin")); }
}

void APFEnergyShield::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFEnergyShield, Points);
	DOREPLIFETIME(APFEnergyShield, bRecharging);
	DOREPLIFETIME(APFEnergyShield, RadiationMW);
	DOREPLIFETIME(APFEnergyShield, HitDirection);
	DOREPLIFETIME(APFEnergyShield, HitStrength);
	DOREPLIFETIME(APFEnergyShield, bBroken);
	DOREPLIFETIME(APFEnergyShield, HitCount);
}

void APFEnergyShield::Listen(bool bOn)
{
	if (!HasAuthority()) { return; }
	AFGCharacterPlayer* Wearer = bOn ? GetInstigatorCharacter() : nullptr;
	if (Listened.Get() == Wearer) { return; }
	FAdjustDamageDelegate Delegate;
	Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(APFEnergyShield, OnDamage));
	if (IsValid(Listened) && Listened->GetHealthComponent()) { Listened->GetHealthComponent()->RemoveAdjustDamageListener(Delegate); }
	if (IsValid(Listened)) { Listened->SetRadiationImmunity(0.f); }      // la combinaison du jeu fait pareil quand on la retire
	Listened = Wearer;
	if (IsValid(Listened) && Listened->GetHealthComponent()) { Listened->GetHealthComponent()->AddAdjustDamageListener(Delegate); }
}

void APFEnergyShield::Equip(AFGCharacterPlayer* character)
{
	Super::Equip(character);
	SetActorTickEnabled(true);
	Listen(true);
}

void APFEnergyShield::UnEquip()
{
	Listen(false);
	RemoveVisual();
	bRecharging = false;
	RadiationMW = 0.f;
	Super::UnEquip();
}

void APFEnergyShield::EndPlay(const EEndPlayReason::Type Reason)
{
	Listen(false);
	RemoveVisual();
	Super::EndPlay(Reason);
}

namespace PFEquip
{
	/** Jauge de radiations du jeu autour du joueur, de 0 à 1 ; 0 hors d'une zone. Les accès du jeu sont réservés au Blueprint du joueur. */
	float RadiationAround(const AFGCharacterPlayer* Player)
	{
		static const FBoolProperty* Zone = FindFProperty<FBoolProperty>(AFGCharacterPlayer::StaticClass(), TEXT("mInRadioactiveZone"));
		static const FFloatProperty* Level = FindFProperty<FFloatProperty>(AFGCharacterPlayer::StaticClass(), TEXT("mRadiationIntensity"));
		if (!Player || !Zone || !Level || !Zone->GetPropertyValue_InContainer(Player)) { return 0.f; }
		return FMath::Clamp(Level->GetPropertyValue_InContainer(Player), 0.f, 1.f);
	}
}

float APFEnergyShield::GetRadiationGauge() const { return PFEquip::RadiationAround(GetInstigatorCharacter()); }

float APFEnergyShield::OnDamage(AActor* DamagedActor, float DamageAmount, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (!(DamageAmount > 0.f)) { return DamageAmount; }
	// Ni le gaz ni la noyade : le champ arrête les chocs, et une partie des radiations.
	if (DamageType)
	{
		const FString Name = DamageType->GetClass()->GetName();
		if (Name.Contains(TEXT("Radia")))
		{
			// Payé en continu sur la batterie (Tick), selon la jauge, sans toucher à la réserve du champ ni à sa recharge.
			const APFPlayerBattery* Battery = APFPlayerBattery::Find(Cast<AFGCharacterPlayer>(DamagedActor));
			return Battery && Battery->HasEnergy() ? DamageAmount * (1.f - PFBalance::ShieldRadiationShare) : DamageAmount;
		}
		for (const TCHAR* Word : { TEXT("Gas"), TEXT("Poison"), TEXT("Toxic"), TEXT("Suffoc"), TEXT("Drown"), TEXT("Suicide") })
		{
			if (Name.Contains(Word)) { return DamageAmount; }
		}
		for (const TCHAR* Flag : { TEXT("mIsGasPointType"), TEXT("mIsGasRadialType") })
		{
			const FBoolProperty* Prop = FindFProperty<FBoolProperty>(DamageType->GetClass(), Flag);
			if (Prop && Prop->GetPropertyValue_InContainer(DamageType)) { return DamageAmount; }
		}
	}
	SinceHit = 0.f;
	bRecharging = false;
	if (Points <= 0.f) { return DamageAmount; }
	// Assaut : une créature vivante, toute proche, et pas un tir (énergie, chaleur, explosion).
	AFGCreature* Attacker = Cast<AFGCreature>(DamageCauser);
	if (!Attacker && InstigatedBy) { Attacker = Cast<AFGCreature>(InstigatedBy->GetPawn()); }
	if (!Attacker && DamageCauser) { Attacker = Cast<AFGCreature>(DamageCauser->GetInstigator()); }
	bool bAssault = Attacker && DamagedActor && FVector::Dist(Attacker->GetActorLocation(), DamagedActor->GetActorLocation()) <= PFBalance::ShieldPushReach;
	if (bAssault && DamageType)
	{
		const FString Kind = DamageType->GetClass()->GetName();
		for (const TCHAR* Word : { TEXT("Energy"), TEXT("Heat"), TEXT("Explosive") }) { if (Kind.Contains(Word)) { bAssault = false; } }
	}
	const float Absorbed = bAssault ? DamageAmount : FMath::Min(Points, DamageAmount);      // le dernier coup avant la chute du champ est arrêté en entier
	Points = FMath::Max(0.f, Points - Absorbed);
	if (bAssault) { PushBack(Attacker); }
	bBroken = Points <= 0.f;
	const AActor* Source = DamageCauser ? DamageCauser : (InstigatedBy ? Cast<AActor>(InstigatedBy->GetPawn()) : nullptr);
	FVector Direction = Source && DamagedActor && Source != DamagedActor ? (Source->GetActorLocation() - DamagedActor->GetActorLocation()).GetSafeNormal() : FVector::ZeroVector;
	if (Direction.IsNearlyZero()) { Direction = -FVector::UpVector; }   // chute : par-dessous
	HitDirection = Direction;
	HitStrength = FMath::Clamp(0.45f + Absorbed / 60.f, 0.45f, 1.f);
	++HitCount;
	if (GetNetMode() != NM_DedicatedServer) { ShowHit(); }
	ForceNetUpdate();
	return DamageAmount - Absorbed;
}

void APFEnergyShield::PushBack(AFGCreature* Creature) const
{
	if (!IsValid(Creature) || !Creature->IsAliveAndWell()) { return; }
	if (Creature->CanBeStunned()) { Creature->BeginStun(PFBalance::ShieldPushStun); }
	// À l'image suivante : le coup est fini, et l'étourdissement ne freine plus la poussée.
	TWeakObjectPtr<AFGCreature> Target = Creature;
	TWeakObjectPtr<const AFGCharacterPlayer> From = GetInstigatorCharacter();
	GetWorldTimerManager().SetTimerForNextTick([Target, From]()
	{
		AFGCreature* Beast = Target.Get();
		const AFGCharacterPlayer* Player = From.Get();
		if (!Beast || !Player || !Beast->IsAliveAndWell()) { return; }
		FVector Away = (Beast->GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		if (Away.IsNearlyZero()) { Away = Player->GetActorForwardVector(); }
		const float Bulk = FMath::Clamp((Beast->GetSimpleCollisionRadius() - 60.f) / 140.f, 0.f, 1.f);
		const float Speed = PFBalance::ShieldPushSpeed * (1.f - 0.5f * Bulk);
		Beast->LaunchCharacter(Away * Speed + FVector(0.0, 0.0, Speed * 0.35), true, true);
	});
}

void APFEnergyShield::OnRep_Hit() { ShowHit(); }

void APFEnergyShield::ShowHit()
{
	const AFGCharacterPlayer* Wearer = GetInstigatorCharacter();
	if (!Wearer) { return; }
	FlashAge = 0.f;
	RingSpeed = 1400.f;
	ArcTimer = 0.f;
	const FVector At = Wearer->GetActorLocation() + FVector(HitDirection) * 60.f;
	FPFSoundBank::PlayAt(GetWorld(), PFEquip::SoundShield, bBroken ? PFEquip::ShieldBreak : PFEquip::ShieldHit, At, bBroken ? 1.f : 0.6f + 0.4f * HitStrength, FMath::FRandRange(0.95f, 1.06f));
}

void APFEnergyShield::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AFGCharacterPlayer* Wearer = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	if (HasAuthority())
	{
		Listen(Wearer != nullptr);
		SinceHit += DeltaSeconds;
		RadiationMW = 0.f;
		if (Wearer)
		{
			APFPlayerBattery* Source = APFPlayerBattery::Find(Wearer);
			const float Gauge = PFEquip::RadiationAround(Wearer);
			if (Gauge > 0.f && Source && Wearer->IsAliveAndWell())
			{
				const float MW = FMath::Lerp(PFBalance::ShieldRadiationMinMW, PFBalance::ShieldRadiationMaxMW, Gauge);
				if (Source->Drain(MW * DeltaSeconds) > 0.f) { RadiationMW = MW; }
			}
			// Brouillage de l'écran, crépitement et voyant du jeu : protégé, comme avec la combinaison, tant qu'il y a du courant.
			Wearer->SetRadiationImmunity(Source && Source->HasEnergy() ? PFBalance::ShieldRadiationShare : 0.f);
		}
		bool bNow = false;
		if (Wearer && Wearer->IsAliveAndWell() && Points < PFBalance::ShieldMax && SinceHit >= PFBalance::ShieldRechargeDelay)
		{
			if (APFPlayerBattery* Battery = APFPlayerBattery::Find(Wearer))
			{
				const float Wanted = FMath::Min(PFBalance::ShieldRechargeRate * DeltaSeconds, PFBalance::ShieldMax - Points);
				const float Given = Battery->Drain(Wanted * PFBalance::ShieldMJPerPoint) / PFBalance::ShieldMJPerPoint;
				Points = FMath::Min(Points + Given, PFBalance::ShieldMax);
				bNow = Given > 0.f;
				if (Points > 0.f) { bBroken = false; }
			}
		}
		bRecharging = bNow;
	}
	if (GetNetMode() == NM_DedicatedServer) { return; }
	if (!Wearer) { RemoveVisual(); return; }
	if (Worn.Get() != Wearer) { RemoveVisual(); BuildVisual(Wearer); }
	UpdateVisual(Wearer, DeltaSeconds);
}

void APFEnergyShield::BuildVisual(AFGCharacterPlayer* Wearer)
{
	Worn = Wearer;
	LastPoints = Points;
	USkeletalMeshComponent* Skeleton = Wearer->GetMesh3P();
	if (!Skeleton) { return; }
	auto Put = [&](const TCHAR* Piece, FName Bone, const FVector& Pivot, const FQuat& Rotation, float Scale) -> UStaticMeshComponent*
	{
		// Position dessinée sur le corps au repos -> repère de l'os qui la porte.
		const FTransform Relative = FTransform(Rotation, Pivot, FVector(Scale)).GetRelativeTransform(PFEquip::RestPose(Skeleton, Bone));
		return PFEquip::AddMesh(Wearer, Skeleton, Bone, PFEquip::Mesh(FString::Printf(TEXT("SM_Bouclier_%s"), Piece)), Relative);
	};
	const FName Chest(TEXT("spine_03")), Hips(TEXT("pelvis"));
	if (UStaticMeshComponent* Part = Put(TEXT("Base"), Chest, FVector::ZeroVector, FQuat::Identity, 1.f)) { Parts.Add(Part); }
	if (UStaticMeshComponent* Part = Put(TEXT("Ceinture"), Hips, FVector(0.0, -1.2, 101.3), FQuat::Identity, 1.f)) { Parts.Add(Part); }
	// Couronnes (équipements.py, monte_bouclier) : réacteur de poitrine, puis bobines d'épaule. Blender (x, y, z) = Unreal (x, -y, z).
	const FQuat ChestTilt = FQuat(FVector(-1.0, 0.0, 0.0), FMath::DegreesToRadians(95.f));
	const FVector ChestAt = FVector(0.0, 21.6, 135.0) + ChestTilt.RotateVector(FVector(0.0, 0.0, 4.1));
	if (UStaticMeshComponent* Part = Put(TEXT("Couronne"), Chest, ChestAt, ChestTilt, 1.f)) { Rings.Add(Part); RingRest.Add(Part->GetRelativeRotation().Quaternion()); }
	for (const float Side : { -1.f, 1.f })
	{
		const FQuat Tilt = FQuat(FVector(0.0, 1.0, 0.0), FMath::DegreesToRadians(22.f * Side));
		const FVector At = FVector(22.1 * Side, -2.0, 157.6) + Tilt.RotateVector(FVector(0.0, 0.0, 6.6));
		if (UStaticMeshComponent* Part = Put(TEXT("Couronne"), Chest, At, Tilt, 0.72f)) { Rings.Add(Part); RingRest.Add(Part->GetRelativeRotation().Quaternion()); }
	}
	GlowMaterial = PFEquip::ShareMaterial(this, Parts);
	GlowMaterial = PFEquip::ShareMaterial(this, Rings, GlowMaterial);

	Dome = PFEquip::AddMesh(Wearer, Wearer->GetCapsuleComponent(), NAME_None, PFEquip::Mesh(TEXT("SM_PF_Dome")), FTransform(FQuat::Identity, FVector(0.0, 0.0, 5.0), FVector(0.92, 0.92, 1.18)));
	if (Dome)
	{
		Dome->SetCastShadow(false);
		Dome->SetHiddenInGame(true);
		if (UMaterialInterface* Base = PFEquip::Material(TEXT("M_PFBouclier")))
		{
			DomeMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Dome->SetMaterial(0, DomeMaterial);
		}
	}
	if (UNiagaraSystem* System = PFEquip::Effect(TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01")))
	{
		for (int32 i = 0; i < 3; ++i)
		{
			UNiagaraComponent* Arc = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Wearer->GetCapsuleComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false);
			if (!Arc) { break; }
			Arc->SetEmitterEnable(TEXT("Electric_Cylinder_Mesh"), false);
			Arc->SetVariableFloat(TEXT("User.SizeMin"), 0.8f);
			Arc->SetVariableFloat(TEXT("User.SizeMax"), 2.f);
			Arc->SetVariableLinearColor(TEXT("User.Color"), FLinearColor(0.35f, 0.75f, 1.f, 1.f));
			Arcs.Add(Arc);
		}
	}
}

void APFEnergyShield::RemoveVisual()
{
	PFEquip::DestroyAll(Parts);
	PFEquip::DestroyAll(Rings);
	RingRest.Reset();
	for (UNiagaraComponent* Arc : Arcs) { if (IsValid(Arc)) { Arc->DestroyComponent(); } }
	Arcs.Reset();
	PFEquip::Destroy(Dome);
	DomeMaterial = nullptr;
	GlowMaterial = nullptr;
	if (RechargeVoice) { FPFSoundBank::Release(RechargeVoice, 0.1f); RechargeVoice = nullptr; }
	Worn = nullptr;
}

void APFEnergyShield::UpdateVisual(AFGCharacterPlayer* Wearer, float DeltaSeconds)
{
	const bool bOwnEyes = Wearer->IsLocallyControlled() && Wearer->IsFirstPerson();
	const float Fill = Points / PFBalance::ShieldMax;
	RingSpeed = FMath::FInterpTo(RingSpeed, bRecharging || RadiationMW > 0.f ? 720.f : 60.f + 120.f * Fill, DeltaSeconds, 2.f);
	RingAngle = FMath::Fmod(RingAngle + RingSpeed * DeltaSeconds, 360.f);
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		if (IsValid(Rings[i])) { Rings[i]->SetRelativeRotation(RingRest[i] * FQuat(FVector::UpVector, FMath::DegreesToRadians(i == 1 ? -RingAngle : RingAngle))); }
	}
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* List : { &Parts, &Rings })
	{
		for (UStaticMeshComponent* Part : *List)
		{
			if (!IsValid(Part)) { continue; }
			if (Part->bHiddenInGame != bOwnEyes) { Part->SetHiddenInGame(bOwnEyes); }
			if (!Part->GetVisibleFlag()) { Part->SetVisibility(true); }
		}
	}
	const float Time = GetWorld()->GetTimeSeconds();
	if (GlowMaterial)
	{
		const float Pulse = bRecharging ? 0.75f + 0.35f * FMath::Sin(Time * 9.f) : 1.f;
		GlowMaterial->SetScalarParameterValue(TEXT("Lumiere"), (0.5f + 4.f * Fill) * Pulse + 6.f * FMath::Max(0.f, 1.f - FlashAge * 3.f));
	}

	// Dôme : l'onde part du point d'impact et fait le tour en 0,7 s ; léger voile pendant la recharge.
	FlashAge += DeltaSeconds;
	const float WaveTime = bBroken ? 1.1f : 0.7f;
	const bool bWave = FlashAge < WaveTime;
	if (IsValid(Dome))
	{
		const bool bShow = bWave || bRecharging;
		if (Dome->bHiddenInGame == bShow) { Dome->SetHiddenInGame(!bShow); }
		if (!Dome->GetVisibleFlag()) { Dome->SetVisibility(true); }
		if (bShow && DomeMaterial)
		{
			const FVector Direction = FVector(HitDirection).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			DomeMaterial->SetVectorParameterValue(TEXT("Direction"), FLinearColor(Direction));
			DomeMaterial->SetVectorParameterValue(TEXT("Couleur"), bBroken && bWave ? FLinearColor(1.f, 0.35f, 0.12f) : FLinearColor(0.18f, 0.6f, 1.f));
			DomeMaterial->SetScalarParameterValue(TEXT("Age"), bWave ? FlashAge / WaveTime : 1.f);
			DomeMaterial->SetScalarParameterValue(TEXT("Onde"), bWave ? HitStrength : 0.f);
			DomeMaterial->SetScalarParameterValue(TEXT("Fond"), bRecharging ? (bOwnEyes ? 0.05f : 0.14f) : 0.f);
			DomeMaterial->SetScalarParameterValue(TEXT("Intensite"), bOwnEyes ? 1.6f : 5.f);
		}
	}

	// Arcs : autour du point d'impact, puis quelques étincelles entre les bobines pendant la recharge.
	ArcTimer -= DeltaSeconds;
	const bool bArcs = FlashAge < 0.45f || (bRecharging && !bOwnEyes);
	if (ArcTimer <= 0.f)
	{
		ArcTimer = FlashAge < 0.45f ? 0.06f : 0.3f;
		const FTransform Frame = Wearer->GetCapsuleComponent()->GetComponentTransform();
		for (int32 i = 0; i < Arcs.Num(); ++i)
		{
			UNiagaraComponent* Arc = Arcs[i];
			if (!IsValid(Arc)) { continue; }
			if (!bArcs || (FlashAge >= 0.45f && i > 0)) { if (Arc->IsActive()) { Arc->Deactivate(); } continue; }
			FVector Start, End;
			if (FlashAge < 0.45f)
			{
				const FVector Hit = Frame.InverseTransformVectorNoScale(FVector(HitDirection));
				Start = (Hit + FMath::VRand() * 0.35).GetSafeNormal() * FVector(90.0, 90.0, 112.0);
				End = (Hit + FMath::VRand() * 1.1).GetSafeNormal() * FVector(90.0, 90.0, 112.0);
			}
			else
			{
				Start = FVector(0.0, -24.0, 72.0);
				End = FVector(FMath::FRandRange(-8.f, 8.f), 24.0, 72.0);
			}
			Arc->SetVariablePosition(TEXT("User.BeamStartLocation"), Start);
			Arc->SetVariablePosition(TEXT("User.BeamEndLocation"), End);
			if (!Arc->IsActive()) { Arc->Activate(true); }
		}
	}

	PFEquip::Loop(GetWorld(), RechargeVoice, PFEquip::SoundShield, PFEquip::ShieldLoop, Wearer->GetActorLocation(), bRecharging ? 0.8f : 0.f, 0.9f + 0.25f * Fill);
	if (LastPoints < PFBalance::ShieldMax && Points >= PFBalance::ShieldMax) { FPFSoundBank::PlayAt(GetWorld(), PFEquip::SoundShield, PFEquip::ShieldFull, Wearer->GetActorLocation()); }
	LastPoints = Points;
}

// ================================================================ Pistolet laser
APFLaserPistol::APFLaserPistol()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // après les bras : le rayon part du canon de cette image
	bReplicates = true;
	mEquipmentSlot = EEquipmentSlot::ES_ARMS;
	mAttachSocket = TEXT("hand_rSocket");
	mArmAnimation = EArmEquipment::AE_RebarGun;
	mNeedsDefaultEquipmentMappingContext = true;
	mDefaultEquipmentActions = static_cast<uint8>(EDefaultEquipmentAction::PrimaryFire);
	Origin = CreateDefaultSubobject<USceneComponent>(TEXT("PFOrigin"));
	if (!RootComponent) { RootComponent = Origin; }
	else { Origin->SetupAttachment(RootComponent); }
	// Même pose dans la main que le pistolet à clous (son composant est tourné de -90°).
	Gun = CreateDefaultSubobject<USceneComponent>(TEXT("PFGun"));
	Gun->SetupAttachment(Origin);
	Gun->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
}

void APFLaserPistol::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFLaserPistol, bBeamOn);
}

void APFLaserPistol::PFCopyPosesFrom(const AFGEquipment* GameGun)
{
	if (!GameGun) { return; }
	auto Clean = [](const FFGWeightedEquipmentMontageArray& From)
	{
		FFGWeightedEquipmentMontageArray Copy = From;
		for (FFGWeightedEquipmentMontage& Montage : Copy.Montages) { Montage.Montage_Equipment = nullptr; }   // animations du modèle du pistolet à clous
		return Copy;
	};
	mEquipMontage = Clean(GameGun->mEquipMontage);
	mUnEquipMontage = GameGun->mUnEquipMontage;
	mSprintHeadBobCameraAnim = GameGun->mSprintHeadBobCameraAnim;
	mMontageBlendOutTime = GameGun->mMontageBlendOutTime;
	// Présentation à la première prise en main (tktoma, 25/12) : celle du pistolet à clous.
	mStingerMontage = Clean(GameGun->mStingerMontage);
	mHasStingerMontage = GameGun->mHasStingerMontage;
	for (const TCHAR* Name : { TEXT("m1PAnimClass"), TEXT("mIdlePoseAnimation"), TEXT("mIdlePoseAnimation3p"), TEXT("mCrouchPoseAnimation3p"), TEXT("mSlidePoseAnimation3p"), TEXT("mAttachmentIdleAO") })
	{
		if (const FProperty* Prop = FindFProperty<FProperty>(AFGEquipment::StaticClass(), Name)) { Prop->CopyCompleteValue_InContainer(this, GameGun); }
	}
	// Un CDO natif ne protège pas ce qu'il référence du ramasse-miettes : on garde la classe du jeu, qui tient toutes ces animations.
	PFKeepAlive(GameGun->GetClass());
	bPosesCopied = true;
}

void APFLaserPistol::PostInitProperties()
{
	Super::PostInitProperties();
	// Unreal ne recopie pas dans une instance ce qui a été changé en jeu dans les valeurs par défaut d'une classe C++ : on le fait nous-mêmes.
	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && GetDefault<APFLaserPistol>()->bPosesCopied) { PFCopyPosesFrom(GetDefault<APFLaserPistol>()); }
}

void APFLaserPistol::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);
}

void APFLaserPistol::HandleDefaultEquipmentActionEvent(EDefaultEquipmentAction action, EDefaultEquipmentActionEvent actionEvent)
{
	Super::HandleDefaultEquipmentActionEvent(action, actionEvent);
	if (action == EDefaultEquipmentAction::PrimaryFire) { bTrigger = actionEvent == EDefaultEquipmentActionEvent::Pressed; }
}

void APFLaserPistol::UnEquip()
{
	bTrigger = false;
	if (HasAuthority()) { bBeamOn = false; }
	StopBeam();
	Super::UnEquip();
}

void APFLaserPistol::EndPlay(const EEndPlayReason::Type Reason)
{
	StopBeam();
	if (Trail.IsValid()) { Trail->Finish(); }
	Super::EndPlay(Reason);
}

bool APFLaserPistol::TraceBeam(AFGCharacterPlayer* Shooter, FVector& OutEnd, FHitResult& OutHit, const FVector* Through) const
{
	FVector From;
	FRotator Aim;
	if (const APlayerController* Controller = Cast<APlayerController>(Shooter->GetController())) { Controller->GetPlayerViewPoint(From, Aim); }
	else { From = Shooter->GetPawnViewLocation(); Aim = Shooter->GetBaseAimRotation(); }
	const FVector Direction = Through ? (*Through - From).GetSafeNormal(UE_SMALL_NUMBER, Aim.Vector()) : Aim.Vector();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PFLaserPistol), true, Shooter);
	Params.AddIgnoredActor(this);
	TArray<AActor*> Worn;
	Shooter->GetAttachedActors(Worn);
	Params.AddIgnoredActors(Worn);
	// En vue de dos, la caméra est derrière le joueur : rien de ce qui est entre les deux ne doit arrêter le rayon.
	const float Skip = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Shooter->GetPawnViewLocation() - From, Direction)));
	const FVector Start = From + Direction * Skip;
	OutEnd = Start + Direction * PFBalance::LaserPistolRange;
	constexpr ECollisionChannel WeaponChannel = ECC_GameTraceChannel6;      // « WeaponInstantHit » dans DefaultEngine.ini (TC_WeaponInstantHit n'existe pas au link)
	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, OutEnd, WeaponChannel, Params);
	if (bHit) { OutEnd = OutHit.ImpactPoint; }
	return bHit;
}

void APFLaserPistol::ServerFire(AFGCharacterPlayer* Shooter, float DeltaSeconds)
{
	APFPlayerBattery* Battery = Shooter && bTrigger && Shooter->IsAliveAndWell() ? APFPlayerBattery::Find(Shooter) : nullptr;
	const float Given = Battery ? Battery->Drain(PFBalance::LaserPistolMJPerSecond * DeltaSeconds) : 0.f;
	const bool bNow = Given > 0.f;
	if (bBeamOn != bNow) { bBeamOn = bNow; ForceNetUpdate(); }
	if (!bNow) { DamageTimer = 0.f; CutTarget.Reset(); CutTime = 0.f; return; }
	DamageTimer += DeltaSeconds;
	if (DamageTimer < PFBalance::LaserPistolHitInterval) { return; }
	const float Elapsed = FMath::Min(DamageTimer, 0.5f);
	const float Damage = PFBalance::LaserPistolDPS * Elapsed;
	DamageTimer = 0.f;
	FVector End;
	FHitResult Hit;
	const bool bHit = TraceBeam(Shooter, End, Hit);
	if (bHit && IsValid(Hit.GetActor()))
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal(), Hit, Shooter->GetController(), this, UPFDamageType_Laser::StaticClass());
	}
	ServerCut(Shooter, Hit, End, Elapsed);
}

/** SetDestructibleActorState est protégé : adresse prise depuis une classe fille (comme les autres accès du mod). */
struct FPFDestructibleAccess : public AFGDestructibleActor
{
	static void Break(AFGDestructibleActor* Rock) { (Rock->*(&FPFDestructibleAccess::SetDestructibleActorState))(EDestructibleActorState::DSS_Fracturing); }
	static bool IsIntact(const AFGDestructibleActor* Rock) { return Rock->*(&FPFDestructibleAccess::mDestructibleActorState) == EDestructibleActorState::DSS_Intact; }
};

namespace PFEquip
{
	/** Gisement à ramasser au point touché. Le rayon traverse souvent leur volume et touche le sol dessous : on compare donc à leur boîte. */
	AFGResourceNode* NodeAt(UWorld* World, const FHitResult& Hit, AFGResourceNode* Last)
	{
		const auto Covers = [&Hit](const AFGResourceNode* Node)
		{
			if (!IsValid(Node) || !Node->HasAnyResources()) { return false; }
			if (Hit.GetActor() == Node) { return true; }
			if (FVector::DistSquared(Node->GetActorLocation(), Hit.ImpactPoint) > FMath::Square(2500.0)) { return false; }
			const FBox Box = Node->GetComponentsBoundingBox(false);
			return Box.IsValid ? Box.ExpandBy(FVector(20.0, 20.0, 150.0)).IsInsideOrOn(Hit.ImpactPoint)
				: FVector::Dist2D(Node->GetActorLocation(), Hit.ImpactPoint) < 250.0 && FMath::Abs(Node->GetActorLocation().Z - Hit.ImpactPoint.Z) < 300.0;
		};
		if (Covers(Last)) { return Last; }
		for (TActorIterator<AFGResourceNode> It(World); It; ++It)
		{
			const TSubclassOf<UFGResourceDescriptor> Resource = It->GetResourceClass();
			if (Resource && UFGItemDescriptor::GetForm(Resource) == EResourceForm::RF_SOLID && Covers(*It)) { return *It; }
		}
		return nullptr;
	}
}

void APFLaserPistol::ServerCut(AFGCharacterPlayer* Shooter, const FHitResult& Hit, const FVector& End, float DeltaSeconds)
{
	const FVector From = Shooter->GetPawnViewLocation();
	APlayerController* Controller = Cast<APlayerController>(Shooter->GetController());
	AFGFoliageRemovalSubsystem* Foliage = AFGFoliageRemovalSubsystem::Get(GetWorld());
	const bool bNear = Hit.bBlockingHit && FVector::Dist(From, Hit.ImpactPoint) <= PFBalance::LaserToolRange;

	// Enlève des plantes ; feuilles, bois et mycélium vont dans l'inventaire tant qu'il reste de la place, comme avec la tronçonneuse.
	const auto Remove = [&](UHierarchicalInstancedStaticMeshComponent* Mesh, const TArray<int32>& Ids)
	{
		if (UFGFoliageLibrary::HasPlayerInventorySpaceFor(Shooter, Mesh, 0))
		{
			for (int32 i = 0; i < Ids.Num(); ++i) { UFGFoliageLibrary::TryAddToPlayerInventory(Shooter, Mesh, static_cast<uint32>(FMath::Rand())); }
		}
		Foliage->RemoveFoliageInstances(Controller, Mesh, Ids);
	};

	// Plantes basses : elles n'arrêtent pas le rayon, on cherche donc autour de lui.
	if (Foliage && Controller)
	{
		const FVector Direction = (End - From).GetSafeNormal();
		const float Length = FMath::Min(static_cast<float>(FVector::Dist(From, End)), PFBalance::LaserToolRange);
		constexpr float Step = PFBalance::LaserToolPlantRadius * 1.5f;
		for (float Along = Length; Along > 100.f; Along -= Step)
		{
			TMap<UHierarchicalInstancedStaticMeshComponent*, TArray<int32>> Found;
			if (!Foliage->GetFoliageWithinRadius(From + Direction * Along, PFBalance::LaserToolPlantRadius, Found)) { continue; }
			for (const TPair<UHierarchicalInstancedStaticMeshComponent*, TArray<int32>>& Pair : Found)
			{
				if (!IsValid(Pair.Key) || Pair.Value.Num() == 0) { continue; }
				if (AFGFoliageRemovalSubsystem::HasIdentifier(Pair.Key, UFGFoliageIdentifier_Chainsawable::StaticClass())) { continue; }   // arbre : plus bas
				if (!AFGFoliageRemovalSubsystem::HasIdentifier(Pair.Key, UFGFoliageIdentifier_Pickupable::StaticClass())
					&& !AFGFoliageRemovalSubsystem::HasIdentifier(Pair.Key, UFGFoliageIdentifier_VehicleDestroyable::StaticClass())) { continue; }
				Remove(Pair.Key, Pair.Value);
			}
		}
	}

	// Arbre ou rocher touché : il faut tenir le rayon dessus.
	UHierarchicalInstancedStaticMeshComponent* Tree = bNear && Foliage && Controller ? Cast<UHierarchicalInstancedStaticMeshComponent>(Hit.GetComponent()) : nullptr;
	if (Tree && (Hit.Item == INDEX_NONE || !AFGFoliageRemovalSubsystem::HasIdentifier(Tree, UFGFoliageIdentifier_Chainsawable::StaticClass()))) { Tree = nullptr; }
	AFGDestructibleActor* Rock = bNear && !Tree ? Cast<AFGDestructibleActor>(Hit.GetActor()) : nullptr;
	if (Rock && !FPFDestructibleAccess::IsIntact(Rock)) { Rock = nullptr; }
	// Gisement ou dépôt : le rayon en détache des morceaux, comme la pioche mais trois fois plus vite.
	AFGResourceNode* Node = bNear && !Tree && !Rock ? PFEquip::NodeAt(GetWorld(), Hit, Cast<AFGResourceNode>(CutTarget.Get())) : nullptr;
	UObject* Target = Tree ? static_cast<UObject*>(Tree) : Rock ? static_cast<UObject*>(Rock) : static_cast<UObject*>(Node);
	const int32 Instance = Tree ? Hit.Item : INDEX_NONE;
	if (!Target || CutTarget.Get() != Target || CutInstance != Instance) { CutTime = 0.f; }
	CutTarget = Target;
	CutInstance = Instance;
	if (!Target) { return; }
	CutTime += DeltaSeconds;
	if (CutTime < (Tree ? PFBalance::LaserToolTreeSeconds : Rock ? PFBalance::LaserToolRockSeconds : PFBalance::LaserToolMineSeconds)) { return; }
	if (Node)
	{
		CutTime = 0.f;
		Node->ExtractResourceAndGiveToPlayer(Shooter, Node->GetNumResourcesPerExtract());      // ne donne rien si l'inventaire est plein
		return;
	}
	if (Tree) { Remove(Tree, { Instance }); }
	else { FPFDestructibleAccess::Break(Rock); }
	CutTarget.Reset();
	CutTime = 0.f;
}

void APFLaserPistol::BuildVisual()
{
	bVisualTried = true;
	Body = PFEquip::AddMesh(this, Gun, NAME_None, PFEquip::Mesh(TEXT("SM_PistoletLaser_Base")), FTransform::Identity);
	if (!Body) { return; }
	// Positions de equipements.py (monte_pistolet), en repère Unreal.
	Ring = PFEquip::AddMesh(this, Gun, NAME_None, PFEquip::Mesh(TEXT("SM_PistoletLaser_Couronne")), FTransform(FVector(0.0, 12.4, 5.8)));
	for (int32 i = 0; i < 3; ++i)
	{
		const FQuat Around(FVector(0.0, 1.0, 0.0), 2.f * UE_PI / 3.f * i);
		if (UStaticMeshComponent* Claw = PFEquip::AddMesh(this, Gun, NAME_None, PFEquip::Mesh(TEXT("SM_PistoletLaser_Griffe")), FTransform(Around, FVector(0.0, 15.7, 5.8) + Around.RotateVector(FVector(0.0, 0.0, 3.0))))) { Claws.Add(Claw); }
	}
	// Matériaux d'équipement du jeu avec nos textures : le deuxième suit la déformation de l'image à la première personne.
	UTexture2D* Color = PFEquip::Texture(TEXT("T_PistoletLaser_BC"));
	UTexture2D* Refl = PFEquip::Texture(TEXT("T_PistoletLaser_MRE"));
	UTexture2D* Masks = PFEquip::Texture(TEXT("T_PF_Masques"));
	// « DefaultNormal » n'est pas plate : c'est une surface cabossée, vue en jeu sur tout le pistolet (tktoma, 25/12). La plate est « FlatNormal ».
	UTexture2D* Relief = PFEquip::Texture(TEXT("T_PistoletLaser_N"));
	UTexture2D* Flat = Relief ? Relief : LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/FlatNormal.FlatNormal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const TCHAR* Path : { TEXT("/Game/FactoryGame/Equipment/RebarGun/Material/MI_RebarGun_01.MI_RebarGun_01"), TEXT("/Game/FactoryGame/Equipment/RebarGun/Material/MI_RebarGun_01_1p.MI_RebarGun_01_1p") })
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInstanceDynamic* Material = Base && Color && Refl && Masks ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
		if (Material)
		{
			Material->SetTextureParameterValue(TEXT("Albedo"), Color);
			Material->SetTextureParameterValue(TEXT("ReflectionMap"), Refl);
			Material->SetTextureParameterValue(TEXT("AOMasks"), Masks);
			if (Flat) { Material->SetTextureParameterValue(TEXT("Normal"), Flat); }
			Material->SetVectorParameterValue(TEXT("Emissive Color"), FLinearColor(1.f, 0.16f, 0.05f));
		}
		GunMaterials.Add(Material);
	}
	Beam = PFEquip::AddMesh(this, Gun, NAME_None, PFEquip::Mesh(TEXT("SM_PF_Rayon")), FTransform::Identity);
	if (Beam)
	{
		Beam->SetUsingAbsoluteLocation(true);
		Beam->SetUsingAbsoluteRotation(true);
		Beam->SetUsingAbsoluteScale(true);
		Beam->SetCastShadow(false);
		Beam->SetHiddenInGame(true);
		if (UMaterialInterface* Base = PFEquip::Material(TEXT("M_PFRayonLaser")))
		{
			BeamMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Beam->SetMaterial(0, BeamMaterial);
		}
	}
	auto Light = [this](float Radius)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(Gun);
		Lamp->SetUsingAbsoluteLocation(true);
		Lamp->SetLightColor(FLinearColor(1.f, 0.22f, 0.08f));
		Lamp->SetAttenuationRadius(Radius);
		Lamp->SetIntensity(0.f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		return Lamp;
	};
	MuzzleLight = Light(250.f);
	ImpactLight = Light(500.f);
	// Pas de reflet de lampe sur le sol : ce sont les brûlures qui brillent, pas la lumière.
	ImpactLight->SpecularScale = 0.f;
	ImpactLight->MarkRenderStateDirty();
}

void APFLaserPistol::Burn(AFGCharacterPlayer* Shooter, bool bHit, const FHitResult& Hit, float DeltaSeconds)
{
	// Rien sur ce qui bouge (créatures, joueurs, véhicules) : la brûlure resterait en l'air.
	const AActor* Touched = bHit ? Hit.GetActor() : nullptr;
	if (!bHit || (Touched && Touched->IsA<APawn>()))
	{
		if (Trail.IsValid()) { Trail->Lift(); }
		bBurning = false;
		return;
	}
	if (!Trail.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Trail = GetWorld()->SpawnActor<APFLaserTrail>(APFLaserTrail::StaticClass(), FTransform::Identity, Params);
		if (!Trail.IsValid()) { return; }
	}
	const FVector Here = Hit.ImpactPoint;
	// Balayage rapide : points intermédiaires cherchés par des rayons, pour que la traînée épouse le relief.
	const float Gap = bBurning ? static_cast<float>(FVector::Dist(Here, LastBurn)) : 0.f;
	if (Gap > 50.f && Gap < 2500.f)
	{
		const int32 Count = FMath::Clamp(FMath::CeilToInt(Gap / 50.f), 2, 16);
		const FVector Before = LastBurn;
		for (int32 i = 1; i < Count; ++i)
		{
			const FVector Between = FMath::Lerp(Before, Here, static_cast<double>(i) / Count);
			FVector End;
			FHitResult Mid;
			if (TraceBeam(Shooter, End, Mid, &Between) && !(Mid.GetActor() && Mid.GetActor()->IsA<APawn>())) { Trail->Follow(FVector(Mid.ImpactPoint), FVector(Mid.ImpactNormal), 0.f); }
			else { Trail->Lift(); }
		}
	}
	Trail->Follow(Here, FVector(Hit.ImpactNormal), DeltaSeconds);
	LastBurn = Here;
	bBurning = true;
}

void APFLaserPistol::StopBeam()
{
	if (Beam) { Beam->SetHiddenInGame(true); }
	if (MuzzleLight) { MuzzleLight->SetIntensity(0.f); }
	if (ImpactLight) { ImpactLight->SetIntensity(0.f); }
	if (BeamVoice) { FPFSoundBank::Release(BeamVoice, 0.1f); BeamVoice = nullptr; }
	if (ImpactVoice) { FPFSoundBank::Release(ImpactVoice, 0.1f); ImpactVoice = nullptr; }
	if (Trail.IsValid()) { Trail->Lift(); }
	bBurning = false;
	bWasOn = false;
}

void APFLaserPistol::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AFGCharacterPlayer* Shooter = IsEquipped() ? GetInstigatorCharacter() : nullptr;
	if (HasAuthority()) { ServerFire(Shooter, DeltaSeconds); }
	if (GetNetMode() == NM_DedicatedServer) { return; }
	if (!bVisualTried) { BuildVisual(); }
	if (!Shooter) { if (bWasOn) { StopBeam(); } return; }
	UpdateVisual(Shooter, DeltaSeconds);
}

void APFLaserPistol::UpdateVisual(AFGCharacterPlayer* Shooter, float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const bool bLocal = Shooter->IsLocallyControlled();
	const bool bFirst = bLocal && Shooter->IsFirstPerson();
	if (ViewMode != (bFirst ? 1 : 0))
	{
		ViewMode = bFirst ? 1 : 0;
		UMaterialInstanceDynamic* Material = GunMaterials.IsValidIndex(ViewMode) ? GunMaterials[ViewMode].Get() : nullptr;
		TArray<UStaticMeshComponent*> All = { Body, Ring };
		for (UStaticMeshComponent* Claw : Claws) { All.Add(Claw); }
		for (UStaticMeshComponent* Part : All)
		{
			if (!Part) { continue; }
			if (Material) { for (int32 i = 0; i < Part->GetNumMaterials(); ++i) { Part->SetMaterial(i, Material); } }
			Part->SetCastShadow(!bFirst);
		}
	}
	// Le joueur qui tire voit son rayon tout de suite, sans attendre l'hôte.
	bool bOn = bBeamOn;
	if (bLocal && !HasAuthority())
	{
		const APFPlayerBattery* Battery = APFPlayerBattery::Find(Shooter);
		bOn = bTrigger && Battery && Battery->HasEnergy();
	}
	Clock += DeltaSeconds;
	RingSpeed = FMath::FInterpTo(RingSpeed, bOn ? 1500.f : 40.f, DeltaSeconds, bOn ? 7.f : 1.6f);
	RingAngle = FMath::Fmod(RingAngle + RingSpeed * DeltaSeconds, 360.f);
	if (Ring) { Ring->SetRelativeRotation(FQuat(FVector(0.0, 1.0, 0.0), FMath::DegreesToRadians(RingAngle))); }
	Open = FMath::FInterpTo(Open, bOn ? 1.f : 0.f, DeltaSeconds, bOn ? 18.f : 6.f);
	for (int32 i = 0; i < Claws.Num(); ++i)
	{
		const float Shake = bOn ? FMath::Sin(Clock * 61.f + i * 2.1f) * 1.2f : 0.f;
		Claws[i]->SetRelativeRotation(FQuat(FVector(0.0, 1.0, 0.0), 2.f * UE_PI / 3.f * i) * FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(34.f * Open + Shake)));
	}
	for (UMaterialInstanceDynamic* Material : GunMaterials)
	{
		if (Material) { Material->SetScalarParameterValue(TEXT("Emissive Strenght"), 3.f + 14.f * Open * (0.9f + 0.1f * FMath::Sin(Clock * 47.f))); }
	}
	const FVector Muzzle = Gun->GetComponentTransform().TransformPosition(FVector(0.0, 17.5, 5.8));

	// Détente sans énergie : petit claquement.
	DryTimer -= DeltaSeconds;
	if (bLocal && bTrigger && !bOn && !bWasOn && DryTimer <= 0.f)
	{
		const APFPlayerBattery* Battery = APFPlayerBattery::Find(Shooter);
		if (!Battery || !Battery->HasEnergy()) { FPFSoundBank::PlayAt(World, PFEquip::SoundPistol, PFEquip::PistolDry, Muzzle); DryTimer = 0.6f; }
	}
	if (!bTrigger) { DryTimer = FMath::Min(DryTimer, 0.f); }

	if (!bOn)
	{
		if (bWasOn) { StopBeam(); FPFSoundBank::PlayAt(World, PFEquip::SoundPistol, PFEquip::PistolStop, Muzzle); }
		return;
	}
	FVector End;
	FHitResult Hit;
	const bool bHit = TraceBeam(Shooter, End, Hit);
	if (!bWasOn) { FPFSoundBank::PlayAt(World, PFEquip::SoundPistol, PFEquip::PistolStart, Muzzle); SparkTimer = 0.f; }
	bWasOn = true;
	const FVector Along = End - Muzzle;
	const float Length = FMath::Max(1.f, static_cast<float>(Along.Size()));
	const float Beat = 1.f + 0.18f * FMath::Sin(Clock * 83.f) + 0.1f * FMath::Sin(Clock * 137.f);
	if (Beam)
	{
		Beam->SetWorldTransform(FTransform(Along.ToOrientationQuat(), Muzzle, FVector(Length / 100.f, 1.5f * Beat, 1.5f * Beat)));
		Beam->SetHiddenInGame(false);
		if (BeamMaterial) { BeamMaterial->SetScalarParameterValue(TEXT("Longueur"), Length / 100.f); }
	}
	if (MuzzleLight) { MuzzleLight->SetWorldLocation(Muzzle); MuzzleLight->SetIntensity(1500.f * Beat); }
	if (ImpactLight)
	{
		ImpactLight->SetWorldLocation(End + (bHit ? FVector(Hit.ImpactNormal) * 40.0 : FVector::ZeroVector));
		ImpactLight->SetIntensity(bHit ? 5000.f * Beat : 0.f);
	}
	Burn(Shooter, bHit, Hit, DeltaSeconds);
	SparkTimer -= DeltaSeconds;
	if (bHit && SparkTimer <= 0.f)
	{
		SparkTimer = 0.14f;
		// NS_WeldSparks_01 pose une petite lampe au sol à chaque gerbe : vue de près, une tache blanche par gerbe. Le 02 a les étincelles et la fumée sans lampe.
		static TWeakObjectPtr<UNiagaraSystem> Sparks;
		if (!Sparks.IsValid()) { Sparks = PFEquip::Effect(TEXT("/Game/FactoryGame/VFX/Factory/Assembler/NS_WeldSparks_02.NS_WeldSparks_02")); PFKeepAlive(Sparks.Get()); }
		if (Sparks.IsValid()) { UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sparks.Get(), End, Hit.ImpactNormal.Rotation(), FVector(0.8), true, true, ENCPoolMethod::AutoRelease); }
	}
	PFEquip::Loop(World, BeamVoice, PFEquip::SoundPistol, PFEquip::PistolBeam, Muzzle, 0.9f, 0.98f + 0.02f * Beat);
	PFEquip::Loop(World, ImpactVoice, PFEquip::SoundPistol, PFEquip::PistolImpact, End, bHit ? 0.9f : 0.f);
}

#undef LOCTEXT_NAMESPACE
