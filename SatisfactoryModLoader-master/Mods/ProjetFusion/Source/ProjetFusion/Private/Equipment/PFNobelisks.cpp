#include "Equipment/PFNobelisks.h"
#include "Core/PFBalance.h"
#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Camera/CameraShakeBase.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Content/PFContentBase.h"
#include "Creature/FGCreature.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/FGWeapon.h"
#include "FGCategory.h"
#include "FGCharacterPlayer.h"
#include "FGNoise.h"
#include "FGProjectileMovementComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"
#include "World/PFSitesSubsystem.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

// Outils partagés avec les équipements (PFEquipment.cpp).
namespace PFEquip
{
	UStaticMesh* Mesh(const FString& Name);
	UMaterialInterface* Material(const TCHAR* Name);
	UTexture2D* Texture(const TCHAR* Name);
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Socket, UStaticMesh* InMesh, const FTransform& Relative);
}

namespace PFNobeliskFx
{
	const TCHAR* const NukePath = TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/Desc_NobeliskNuke.Desc_NobeliskNuke_C");
	const TCHAR* const PulsePath = TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/Desc_NobeliskShockwave.Desc_NobeliskShockwave_C");
	const TCHAR* const DetonatorPath = TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Equip_NobeliskDetonator.Equip_NobeliskDetonator_C");
	// Sons (Modeles3D/Sons/equipements_jeu.py) : 1 ronronnement (boucle), 2 choc et collage, 3 explosion, 4 fin (trou noir) ou grésillement qui reste (neutrons).
	constexpr int32 SndHum = 1, SndStick = 2, SndBlast = 3, SndAfter = 4;

	float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	/** Son du jeu au même endroit que le nôtre : l'explosion et le choc gardent la signature des nobélisques. */
	void PlayGameSound(const TCHAR* Name, const AActor* From)
	{
		const FString Path = FString::Printf(TEXT("/Game/WwiseAudio/Events/Equipment/Nobelisk/%s.%s"), Name, Name);
		UAkAudioEvent* Event = LoadObject<UAkAudioEvent>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Event && From) { UAkGameplayStatics::PostAkEventAtLocation(From->GetWorld(), Event, From->GetActorLocation(), FRotator::ZeroRotator); }
	}

	UClass* LoadKept(const TCHAR* Path)
	{
		UClass* Class = LoadClass<UObject>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Class);
		if (!Class) { UE_LOG(LogProjetFusion, Warning, TEXT("[Nobélisques] introuvable dans le jeu : %s"), Path); }
		return Class;
	}

	/** Lancer, prise en main, modèle dans la main, animations, sons et bruit de la munition From ; sa bombe et ses dégâts d'explosion ne sont pas repris. */
	void CopyAmmo(UFGAmmoTypeProjectile* To, const UFGAmmoTypeProjectile* From)
	{
		static const TSet<FName> Skipped = { TEXT("mWeapon"), TEXT("mInstigator"), TEXT("mFiringTransform"), TEXT("mFiringDirection"), TEXT("mHasBeenInitialized"), TEXT("mAmmoTarget"),
			TEXT("mWeaponDamageMultiplier"), TEXT("mAmmoTickFunction"), TEXT("mAudioEventsCache"), TEXT("mProjectileClass"), TEXT("mDamageTypesAtEndOfLife") };
		for (const UClass* Level = UFGAmmoTypeProjectile::StaticClass(); Level && Level != UFGItemDescriptor::StaticClass(); Level = Level->GetSuperClass())
		{
			for (TFieldIterator<FProperty> It(Level, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				if (!Skipped.Contains(It->GetFName())) { It->CopyCompleteValue_InContainer(To, From); }
			}
		}
	}
}

// ================================================================ Objets
void UPFNobeliskDescBase::PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc, TSubclassOf<AFGProjectile> Bomb)
{
	AssetName = InAssetName;
	mProjectileClass = Bomb;
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = EResourceForm::RF_SOLID;
	mStackSize = EStackSize::SS_SMALL;
	mCachedStackSize = 50;
	mCanBeDiscarded = true;
	mRememberPickUp = true;
	mMagazineSize = 1;
	mProjectileLifespan = -1.f;
	mProjectileStickspan = -1.f;
}

void UPFNobeliskDescBase::PFFinish(TSubclassOf<UFGAmmoTypeProjectile> Model, float MenuPriority)
{
	if (const UFGAmmoTypeProjectile* Source = Model ? Model.GetDefaultObject() : nullptr)
	{
		PFNobeliskFx::CopyAmmo(this, Source);
		for (const TCHAR* Name : { TEXT("mCategory"), TEXT("mCompatibleItemDescriptors"), TEXT("mDescriptorStatBars") })
		{
			if (const FProperty* Prop = FindFProperty<FProperty>(UFGItemDescriptor::StaticClass(), Name)) { Prop->CopyCompleteValue_InContainer(this, Source); }
		}
	}
	mMenuPriority = MenuPriority;
	mCachedStackSize = 50;
	const FString IconPath = FString::Printf(TEXT("/ProjetFusion/Icons/T_%s.T_%s"), *AssetName, *AssetName);
	if (UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *IconPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		PFKeepAlive(Icon);
		UFGItemDescriptor::SetSmallIcon(GetClass(), Icon);
		UFGItemDescriptor::SetBigIcon(GetClass(), Icon);
	}
	else { UE_LOG(LogProjetFusion, Warning, TEXT("[Nobélisques] icône absente : %s (Outils/pf_equipements.py)"), *IconPath); }
	if (UStaticMesh* Whole = PFEquip::Mesh(TEXT("SM_") + AssetName))
	{
		PFKeepAlive(Whole);
		mConveyorMesh = Whole;
	}
}

void UPFNobeliskDescBase::PostInitProperties()
{
	Super::PostInitProperties();
	// L'arme crée un objet de cette classe à chaque chargement. Unreal n'y recopie pas ce que PFFinish a écrit dans les valeurs par défaut
	// d'une classe C++ : sans cette copie, la munition n'avait ni modèle ni animations dans la main.
	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) { PFNobeliskFx::CopyAmmo(this, GetClass()->GetDefaultObject<UPFNobeliskDescBase>()); }
}

UPFDesc_NobeliskTrouNoir::UPFDesc_NobeliskTrouNoir()
{
	PFSetup(TEXT("NobeliskTrouNoir"), LOCTEXT("NobTrouNoir", "Nobélisque à trou noir"),
		LOCTEXT("NobTrouNoir_D", "Ouvre un trou noir d'une seconde et demie. Tout ce qui vit à moins de 15 mètres est aspiré, puis recraché ailleurs : les créatures quelques centaines de mètres plus loin, les pionniers n'importe où sur la carte.\n\nS'utilise avec le détonateur de nobélisques. Ne casse ni les rochers, ni les bâtiments."),
		APFNobelisk_TrouNoir::StaticClass());
}

UPFDesc_NobeliskNeutrons::UPFDesc_NobeliskNeutrons()
{
	PFSetup(TEXT("NobeliskNeutrons"), LOCTEXT("NobNeutrons", "Nobélisque à neutrons"),
		LOCTEXT("NobNeutrons_D", "Une onde de neutrons traverse tout sur 60 mètres, murs compris, et tue les créatures. Vos bâtiments, les rochers et les arbres restent intacts.\n\nLa zone reste radioactive trois minutes : combinaison antiradiation et filtres obligatoires. Un pionnier pris dans l'onde est gravement blessé.\n\nS'utilise avec le détonateur de nobélisques."),
		APFNobelisk_Neutrons::StaticClass());
}

// ================================================================ Bombes lancées
APFNobelisk::APFNobelisk()
{
	PrimaryActorTick.bCanEverTick = true;
	// Mêmes réglages que les Blueprints des nobélisques du jeu.
	if (UFGProjectileMovementComponent* Move = GetProjectileMovement())
	{
		Move->MaxSpeed = 5000.f;
		Move->bInitialVelocityInLocalSpace = false;
		Move->ProjectileGravityScale = 1.f;
	}
	mCanBeHitByHomingAmmo = true;
	mDestroysRelevantActors = false;
	mDestroysFoliage = false;
	mProjectileLifespan = -1.f;
	mProjectileStickspan = -1.f;
}

APFNobelisk_TrouNoir::APFNobelisk_TrouNoir()
{
	AssetName = TEXT("NobeliskTrouNoir");
	BlastClass = APFBlackHoleBlast::StaticClass();
}

APFNobelisk_Neutrons::APFNobelisk_Neutrons()
{
	AssetName = TEXT("NobeliskNeutrons");
	BlastClass = APFNeutronBlast::StaticClass();
}

void APFNobelisk::BeginPlay()
{
	Super::BeginPlay();
	LastPlace = GetActorLocation();
	if (GetNetMode() == NM_DedicatedServer) { return; }
	Model = NewObject<UPFNobeliskModel>(this, TEXT("PFNobeliskModele"));
	Model->SetupAttachment(GetRootComponent());
	Model->SetRelativeScale3D(FVector(1.5));      // comme les nobélisques du jeu, plus grosses une fois lancées
	Model->RegisterComponent();
	Model->Build(AssetName);
	Hum = FPFSoundBank::PlayAt(GetWorld(), AssetName, PFNobeliskFx::SndHum, GetActorLocation(), 0.7f);
	if (Hum) { Hum->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale); }
}

void APFNobelisk::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hum) { FPFSoundBank::Release(Hum, 0.05f); Hum = nullptr; }
	Super::EndPlay(Reason);
}

void APFNobelisk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer || !Model) { return; }
	if (mHasExploded)
	{
		Model->SetShown(false);
		if (Hum) { FPFSoundBank::Release(Hum, 0.05f); Hum = nullptr; }
		return;
	}
	// Collée : elle ne bouge plus. Elle s'arme alors, pétales ouverts.
	const FVector Here = GetActorLocation();
	const float Speed = DeltaSeconds > 1.e-4f ? static_cast<float>(FVector::Dist(Here, LastPlace)) / DeltaSeconds : 0.f;
	LastPlace = Here;
	const UFGProjectileMovementComponent* Move = GetProjectileMovement();
	if (!bStuck && GetGameTimeSinceCreation() > 0.1f && (GetAttachParentActor() || !Move || !Move->UpdatedComponent || (Speed < 1.f && Move->Velocity.IsNearlyZero(1.0))))
	{
		bStuck = true;
		FPFSoundBank::PlayAt(GetWorld(), AssetName, PFNobeliskFx::SndStick, Here, 1.f, FMath::FRandRange(0.94f, 1.06f));
		PFNobeliskFx::PlayGameSound(TEXT("Play_E_Nobelisk_Explosion_StickBump"), this);
	}
	Model->Armed = bStuck ? 1.f : 0.f;
}

void APFNobelisk::OnExplode_Implementation()
{
	Super::OnExplode_Implementation();
	if (!HasAuthority() || bBlastDone || !BlastClass) { return; }
	bBlastDone = true;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Instigator = GetInstigator();
	Params.ObjectFlags |= RF_Transient;
	GetWorld()->SpawnActor<APFNobeliskBlast>(BlastClass, FTransform(GetActorLocation()), Params);
}

// ================================================================ Effets : base
APFNobeliskBlast::APFNobeliskBlast()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(60000.f));
	Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	RootComponent = Origin;
}

void APFNobeliskBlast::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFNobeliskBlast, StartTime);
}

void APFNobeliskBlast::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		const AGameStateBase* State = GetWorld()->GetGameState();
		StartTime = State ? static_cast<float>(State->GetServerWorldTimeSeconds()) : 0.f;
	}
	if (GetNetMode() == NM_DedicatedServer) { return; }
	Light = NewObject<UPointLightComponent>(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(RootComponent);
	Light->SetCastShadows(false);
	Light->bUseInverseSquaredFalloff = false;
	Light->LightFalloffExponent = 3.f;
	Light->SetIntensity(0.f);
	Light->RegisterComponent();
	BuildVisual();
}

void APFNobeliskBlast::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Voice) { FPFSoundBank::Release(Voice, 0.5f); Voice = nullptr; }
	Super::EndPlay(Reason);
}

void APFNobeliskBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AGameStateBase* State = GetWorld()->GetGameState();
	const float Age = State ? FMath::Max(0.f, static_cast<float>(State->GetServerWorldTimeSeconds()) - StartTime) : 0.f;
	if (HasAuthority()) { ServerTick(Age, DeltaSeconds); }
	if (GetNetMode() != NM_DedicatedServer && !IsActorBeingDestroyed()) { ShowTick(Age, DeltaSeconds); }
}

UStaticMeshComponent* APFNobeliskBlast::AddPart(const TCHAR* MeshName, const TCHAR* MaterialName, TObjectPtr<UMaterialInstanceDynamic>& OutMaterial)
{
	UStaticMeshComponent* Part = PFEquip::AddMesh(this, RootComponent, NAME_None, PFEquip::Mesh(MeshName), FTransform::Identity);
	if (!Part) { return nullptr; }
	Part->SetCastShadow(false);
	Part->SetVisibility(false);
	if (UMaterialInterface* Base = PFEquip::Material(MaterialName))
	{
		OutMaterial = UMaterialInstanceDynamic::Create(Base, this);
		Part->SetMaterial(0, OutMaterial);
	}
	Shapes.Add(Part);
	return Part;
}

TArray<ACharacter*> APFNobeliskBlast::FindTargets(float Radius) const
{
	TArray<ACharacter*> Found;
	const FVector Here = GetActorLocation();
	for (TActorIterator<AFGCharacterBase> It(GetWorld()); It; ++It)
	{
		if (!IsValid(*It) || !It->IsAliveAndWell()) { continue; }
		if (!It->IsA<AFGCreature>() && !It->IsA<AFGCharacterPlayer>()) { continue; }
		if (FVector::DistSquared(It->GetActorLocation(), Here) <= FMath::Square(Radius)) { Found.Add(*It); }
	}
	Found.Sort([Here](const ACharacter& A, const ACharacter& B) { return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here); });
	return Found;
}

void APFNobeliskBlast::Shake(float Radius, float Scale) const
{
	static TSubclassOf<UCameraShakeBase> ShakeClass = nullptr;
	static bool bLooked = false;
	if (!bLooked)
	{
		bLooked = true;
		ShakeClass = LoadClass<UCameraShakeBase>(nullptr, TEXT("/Game/FactoryGame/Character/Player/CameraShake/NobeliskExplosion_01.NobeliskExplosion_01_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(ShakeClass.Get());
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!ShakeClass || !Player || !Player->PlayerCameraManager) { return; }
	const float Near = 1.f - FMath::Clamp(static_cast<float>(FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), GetActorLocation())) / Radius, 0.f, 1.f);
	if (Near > 0.f) { Player->PlayerCameraManager->StartCameraShake(ShakeClass, Scale * Near); }
}

// ================================================================ Trou noir
APFBlackHoleBlast::APFBlackHoleBlast()
{
	InitialLifeSpan = PFBalance::NobeliskHoleSeconds + 2.5f;
}

void APFBlackHoleBlast::ServerTick(float Age, float DeltaSeconds)
{
	if (bSwallowed) { return; }
	const FVector Here = GetActorLocation();
	if (Age < PFBalance::NobeliskHoleSeconds)
	{
		// Aspiration, de plus en plus forte.
		PullTimer -= DeltaSeconds;
		if (PullTimer > 0.f) { return; }
		PullTimer = 0.1f;
		const float Strength = 500.f + 1500.f * Age / PFBalance::NobeliskHoleSeconds;
		for (ACharacter* Target : FindTargets(PFBalance::NobeliskHoleRadius))
		{
			const FVector Toward = Here - Target->GetActorLocation();
			const float Reach = static_cast<float>(Toward.Size());
			if (Reach < 120.f) { Target->LaunchCharacter(FVector(0.0, 0.0, 60.0), true, true); continue; }
			Target->LaunchCharacter(Toward / Reach * FMath::Min(Strength, Reach * 5.f) + FVector(0.0, 0.0, 130.0), true, true);
		}
		return;
	}
	bSwallowed = true;
	APFSitesSubsystem* Sites = APFSitesSubsystem::Get(this);
	if (!Sites) { return; }
	int32 Players = 0, Creatures = 0;
	for (ACharacter* Target : FindTargets(PFBalance::NobeliskHoleRadius))
	{
		if (AFGCharacterPlayer* Player = Cast<AFGCharacterPlayer>(Target)) { Sites->BlackHoleTeleport(Player, false); ++Players; }
		else if (Sites->ThrowCreature(Target, Here)) { ++Creatures; }
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Nobélisque] trou noir : %d créature(s) et %d pionnier(s) recrachés ailleurs"), Creatures, Players);
}

void APFBlackHoleBlast::BuildVisual()
{
	Hole = AddPart(TEXT("SM_PF_Sphere"), TEXT("M_PFHorizon"), HoleMaterial);
	Disc = AddPart(TEXT("SM_PF_Disque"), TEXT("M_PFDisqueAccretion"), DiscMaterial);
	Wave = AddPart(TEXT("SM_PF_Sphere"), TEXT("M_PFOndeNeutron"), WaveMaterial);
	if (WaveMaterial) { WaveMaterial->SetVectorParameterValue(TEXT("Couleur"), FLinearColor(0.55f, 0.25f, 1.f)); }
	if (Disc) { Disc->SetRelativeRotation(FRotator(14.f, FMath::FRandRange(0.f, 360.f), 9.f)); }
	if (Light) { Light->SetAttenuationRadius(3500.f); Light->SetLightColor(FLinearColor(1.f, 0.5f, 0.18f)); }
	FPFSoundBank::PlayAt(GetWorld(), TEXT("NobeliskTrouNoir"), PFNobeliskFx::SndBlast, GetActorLocation(), 1.f);
	Shake(6000.f, 0.6f);
}

void APFBlackHoleBlast::ShowTick(float Age, float DeltaSeconds)
{
	const float End = PFBalance::NobeliskHoleSeconds;
	const float Grow = PFNobeliskFx::Ease(Age / 0.35f) * (1.f + 0.12f * FMath::Sin(Age * 21.f) * FMath::Exp(-Age * 3.f));
	const float Shrink = Age < End ? 1.f : FMath::Max(0.f, 1.f - (Age - End) / 0.22f);
	const float Size = FMath::Max(Grow * Shrink * Shrink, 0.f);
	const FVector Middle(0.0, 0.0, 160.0 * Grow);
	if (Hole)
	{
		Hole->SetVisibility(Size > 0.01f);
		Hole->SetRelativeLocation(Middle);
		Hole->SetRelativeScale3D(FVector(FMath::Max(1.9f * Size, 0.01f)));           // sphère d'un mètre de rayon
	}
	if (Disc)
	{
		Disc->SetVisibility(Size > 0.01f);
		Disc->SetRelativeLocation(Middle);
		Disc->SetRelativeScale3D(FVector(FMath::Max(3.4f * Size * (1.f + 0.25f * Age), 0.01f)));
		if (DiscMaterial) { DiscMaterial->SetScalarParameterValue(TEXT("Vitesse"), 1.f + 2.5f * Age); DiscMaterial->SetScalarParameterValue(TEXT("Intensite"), 0.5f + Age); }
	}
	if (Age >= End && !bClosed)
	{
		bClosed = true;
		FPFSoundBank::PlayAt(GetWorld(), TEXT("NobeliskTrouNoir"), PFNobeliskFx::SndAfter, GetActorLocation() + Middle, 1.f);
		PFNobeliskFx::PlayGameSound(TEXT("Play_E_Nobelisk_Explosion"), this);
		Shake(9000.f, 1.f);
	}
	const float After = Age - End - 0.12f;
	if (Wave)
	{
		const float X = FMath::Clamp(After / 0.7f, 0.f, 1.f);
		Wave->SetVisibility(After > 0.f && X < 1.f);
		Wave->SetRelativeLocation(Middle);
		Wave->SetRelativeScale3D(FVector(FMath::Max(PFBalance::NobeliskHoleRadius * 0.01f * FMath::Pow(X, 0.45f), 0.01f)));
		if (WaveMaterial) { WaveMaterial->SetScalarParameterValue(TEXT("Intensite"), 3.f * FMath::Square(1.f - X)); }
	}
	if (Light)
	{
		Light->SetRelativeLocation(Middle);
		const float Flash = After > 0.f ? 260.f * FMath::Exp(-After * 9.f) : 0.f;
		Light->SetIntensity(Size * (22.f + 8.f * FMath::Sin(Age * 37.f)) + Flash);
		if (After > 0.f) { Light->SetLightColor(FLinearColor(0.75f, 0.55f, 1.f)); }
	}
}

// ================================================================ Neutrons
APFNeutronBlast::APFNeutronBlast()
{
	InitialLifeSpan = PFBalance::NobeliskFalloutSeconds;
}

void APFNeutronBlast::ServerTick(float Age, float DeltaSeconds)
{
	if (!bFallout) { bFallout = true; SpawnFallout(); }
	if (Age > PFBalance::NobeliskWaveSeconds + 0.3f) { return; }
	// L'onde touche chacun quand elle passe sur lui, à travers les murs.
	const float Front = PFBalance::NobeliskNeutronRadius * FMath::Pow(FMath::Clamp(Age / PFBalance::NobeliskWaveSeconds, 0.f, 1.f), 0.6f);
	static TSubclassOf<UDamageType> Damage = nullptr;
	if (!Damage)
	{
		Damage = LoadClass<UDamageType>(nullptr, TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_RadialDamageType_Explosive.BP_RadialDamageType_Explosive_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Damage) { Damage = UDamageType::StaticClass(); }
		PFKeepAlive(Damage.Get());
	}
	for (ACharacter* Target : FindTargets(Front))
	{
		bool bAlready = false;
		Hit.Add(Target, &bAlready);
		if (bAlready) { continue; }
		const float Distance = static_cast<float>(FVector::Dist(Target->GetActorLocation(), GetActorLocation()));
		const float Amount = Target->IsA<AFGCreature>() ? PFBalance::NobeliskNeutronDamage
			: PFBalance::NobeliskNeutronPlayerDamage * FMath::Clamp(1.15f - Distance / PFBalance::NobeliskNeutronRadius, 0.15f, 1.f);
		UGameplayStatics::ApplyDamage(Target, Amount, GetInstigatorController(), this, Damage);
	}
}

void APFNeutronBlast::SpawnFallout()
{
	// Retombées de la bombe atomique du jeu, qui durent plus longtemps (son Blueprint fait décroître la radioactivité sur mLifespan).
	UClass* Class = LoadClass<AActor>(nullptr, TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/BP_NobeliskNuke_Fallout.BP_NobeliskNuke_Fallout_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Class) { UE_LOG(LogProjetFusion, Warning, TEXT("[Nobélisque] retombées du jeu introuvables : pas de radiations")); return; }
	PFKeepAlive(Class);
	AActor* Fallout = GetWorld()->SpawnActorDeferred<AActor>(Class, GetActorTransform(), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Fallout) { return; }
	auto Set = [Fallout, Class](const TCHAR* Name, double Value)
	{
		if (const FNumericProperty* Prop = FindFProperty<FNumericProperty>(Class, Name); Prop && Prop->IsFloatingPoint()) { Prop->SetFloatingPointPropertyValue(Prop->ContainerPtrToValuePtr<void>(Fallout), Value); }
	};
	Set(TEXT("mLifespan"), PFBalance::NobeliskFalloutSeconds);
	Set(TEXT("mDecay"), PFBalance::NobeliskFalloutDecay);
	Fallout->FinishSpawning(GetActorTransform());
}

void APFNeutronBlast::BuildVisual()
{
	Wave = AddPart(TEXT("SM_PF_Sphere"), TEXT("M_PFOndeNeutron"), WaveMaterial);
	Core = AddPart(TEXT("SM_PF_Sphere"), TEXT("M_PFOndeNeutron"), CoreMaterial);
	Haze = AddPart(TEXT("SM_PF_Sphere"), TEXT("M_PFBrumeNeutron"), HazeMaterial);
	if (WaveMaterial) { WaveMaterial->SetVectorParameterValue(TEXT("Couleur"), FLinearColor(0.12f, 0.5f, 1.f)); }
	if (CoreMaterial) { CoreMaterial->SetVectorParameterValue(TEXT("Couleur"), FLinearColor(0.65f, 0.85f, 1.f)); }
	if (Light) { Light->SetAttenuationRadius(PFBalance::NobeliskNeutronRadius * 1.2f); Light->SetLightColor(FLinearColor(0.35f, 0.65f, 1.f)); }
	const AGameStateBase* State = GetWorld()->GetGameState();
	// Joueur qui arrive plus tard : la zone radioactive seulement, pas l'explosion.
	if (!State || HasAuthority() || static_cast<float>(State->GetServerWorldTimeSeconds()) - StartTime < 2.f)
	{
		FPFSoundBank::PlayAt(GetWorld(), TEXT("NobeliskNeutrons"), PFNobeliskFx::SndBlast, GetActorLocation(), 1.f);
		PFNobeliskFx::PlayGameSound(TEXT("Play_E_Nobelisk_Explosion_Nuke"), this);
		Shake(12000.f, 1.f);
	}
}

void APFNeutronBlast::ShowTick(float Age, float DeltaSeconds)
{
	const float Radius = PFBalance::NobeliskNeutronRadius * 0.01f;
	const float X = FMath::Clamp(Age / PFBalance::NobeliskWaveSeconds, 0.f, 1.f);
	if (Wave)
	{
		Wave->SetVisibility(X < 1.f);
		Wave->SetRelativeScale3D(FVector(FMath::Max(Radius * FMath::Pow(X, 0.6f), 0.01f)));
		if (WaveMaterial) { WaveMaterial->SetScalarParameterValue(TEXT("Intensite"), 2.6f * FMath::Pow(1.f - X, 0.7f)); }
	}
	if (Core)
	{
		const float C = FMath::Clamp(Age / 0.8f, 0.f, 1.f);
		Core->SetVisibility(C < 1.f);
		Core->SetRelativeScale3D(FVector(FMath::Max(7.f * PFNobeliskFx::Ease(Age / 0.10f) * (1.f - 0.85f * C), 0.01f)));
		if (CoreMaterial) { CoreMaterial->SetScalarParameterValue(TEXT("Intensite"), 9.f * FMath::Square(1.f - C)); }
	}
	// Ce qui reste : une brume bleutée près du sol, qui s'éteint avec les radiations.
	const float Left = FMath::Clamp(1.f - Age / PFBalance::NobeliskFalloutSeconds, 0.f, 1.f);
	if (Haze)
	{
		Haze->SetVisibility(Age > 0.3f && Left > 0.f);
		Haze->SetRelativeScale3D(FVector(Radius * 0.42f, Radius * 0.42f, 3.2f + 0.5f * FMath::Sin(Age * 0.8f)));
		if (HazeMaterial) { HazeMaterial->SetScalarParameterValue(TEXT("Intensite"), 0.55f * FMath::Sqrt(Left) * FMath::Clamp((Age - 0.3f) / 1.5f, 0.f, 1.f)); }
	}
	if (Light) { Light->SetIntensity(420.f * FMath::Exp(-Age * 4.5f) + 1.6f * Left * (0.8f + 0.2f * FMath::Sin(Age * 6.f))); }
	if (!Voice && Age > 0.6f) { Voice = FPFSoundBank::PlayAt(GetWorld(), TEXT("NobeliskNeutrons"), PFNobeliskFx::SndAfter, GetActorLocation(), 0.8f); }
	if (Voice) { Voice->SetVolumeMultiplier(FMath::Max(0.001f, 0.8f * FMath::Sqrt(Left) * FPFSoundBank::GetVolume())); }
}

// ================================================================ Modèle animé
UPFNobeliskModel::UPFNobeliskModel()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetMobility(EComponentMobility::Movable);
}

void UPFNobeliskModel::Build(const FString& AssetName)
{
	Asset = AssetName;
	auto Put = [this, &AssetName](const TCHAR* Piece, const FTransform& Place)
	{
		return PFEquip::AddMesh(GetOwner(), this, NAME_None, PFEquip::Mesh(FString::Printf(TEXT("SM_%s_%s"), *AssetName, Piece)), Place);
	};
	if (UStaticMeshComponent* Part = Put(TEXT("Base"), FTransform::Identity)) { Fixed.Add(Part); }
	Core = Put(TEXT("Coeur"), FTransform::Identity);
	for (int32 i = 0; i < 2; ++i) { if (UStaticMeshComponent* Part = Put(i == 0 ? TEXT("Anneau") : TEXT("Anneau2"), FTransform::Identity)) { Rings.Add(Part); } }
	for (int32 i = 0; i < 4; ++i) { if (UStaticMeshComponent* Part = Put(TEXT("Petale"), FTransform(FRotator(0.f, 90.f * i, 0.f)))) { Petals.Add(Part); } }
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* List : { &Fixed, &Rings, &Petals })
	{
		for (UStaticMeshComponent* Part : *List)
		{
			if (!Glow && Part->GetMaterial(0)) { Glow = UMaterialInstanceDynamic::Create(Part->GetMaterial(0), this); }
			if (Glow) { Part->SetMaterial(0, Glow); }
		}
	}
	if (Core && Glow) { Core->SetMaterial(0, Glow); }
}

void UPFNobeliskModel::SetFirstPerson(bool bFirst)
{
	if (bFirstPerson == bFirst) { return; }
	bFirstPerson = bFirst;
	if (bFirst && !HandGlow)
	{
		const TCHAR* const Path = TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Material/MI_NobelsikShockWave_01_1p.MI_NobelsikShockWave_01_1p");
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		UTexture2D* Color = PFEquip::Texture(*FString::Printf(TEXT("T_%s_BC"), *Asset));
		UTexture2D* Refl = PFEquip::Texture(*FString::Printf(TEXT("T_%s_MRE"), *Asset));
		UTexture2D* Masks = PFEquip::Texture(TEXT("T_PF_Masques"));
		UTexture2D* Flat = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineMaterials/DefaultNormal.DefaultNormal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Base && Color && Refl)
		{
			HandGlow = UMaterialInstanceDynamic::Create(Base, this);
			HandGlow->SetTextureParameterValue(TEXT("Albedo"), Color);
			HandGlow->SetTextureParameterValue(TEXT("ReflectionMap"), Refl);
			if (Masks) { HandGlow->SetTextureParameterValue(TEXT("AOMasks"), Masks); }
			if (Flat) { HandGlow->SetTextureParameterValue(TEXT("Normal"), Flat); }
			HandGlow->SetVectorParameterValue(TEXT("Emissive Color"), Asset == TEXT("NobeliskNeutrons") ? FLinearColor(0.12f, 0.5f, 1.f) : FLinearColor(1.f, 0.36f, 0.06f));
		}
	}
	UMaterialInstanceDynamic* Wanted = bFirst && HandGlow ? HandGlow.Get() : Glow.Get();
	TArray<UStaticMeshComponent*> All = { Core };
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* List : { &Fixed, &Rings, &Petals }) { for (UStaticMeshComponent* Part : *List) { All.Add(Part); } }
	for (UStaticMeshComponent* Part : All)
	{
		if (!Part) { continue; }
		if (Wanted) { Part->SetMaterial(0, Wanted); }
		Part->SetCastShadow(!bFirst);
	}
}

void UPFNobeliskModel::SetShown(bool bShow)
{
	if (bShown == bShow) { return; }
	bShown = bShow;
	SetVisibility(bShow, true);
}

void UPFNobeliskModel::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	for (TArray<TObjectPtr<UStaticMeshComponent>>* List : { &Fixed, &Rings, &Petals })
	{
		for (UStaticMeshComponent* Part : *List) { if (IsValid(Part)) { Part->DestroyComponent(); } }
		List->Reset();
	}
	if (IsValid(Core)) { Core->DestroyComponent(); }
	Core = nullptr;
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UPFNobeliskModel::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bShown) { return; }
	Time += DeltaTime;
	Open = FMath::FInterpTo(Open, Armed, DeltaTime, 7.f);
	Angle = FMath::Fmod(Angle + DeltaTime * (90.f + 620.f * Open), 360.f);
	// Anneaux : deux cardans croisés autour du cœur, comme un gyroscope. Leur centre est l'origine du modèle.
	if (Rings.IsValidIndex(0) && Rings[0]) { Rings[0]->SetRelativeRotation(FQuat(FVector::RightVector, FMath::DegreesToRadians(Angle)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(Angle * 0.37f))); }
	if (Rings.IsValidIndex(1) && Rings[1]) { Rings[1]->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Angle)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(-Angle * 0.21f))); }
	if (Core)
	{
		Core->SetRelativeScale3D(FVector(1.f + (0.05f + 0.10f * Open) * FMath::Sin(Time * (5.f + 16.f * Open))));
		Core->SetRelativeRotation(FRotator(0.f, -Angle * 2.f, 0.f));
	}
	// Pétales du haut : charnière à 7 cm de l'axe, à 7 cm au-dessus du centre ; ils basculent vers l'extérieur.
	const FVector Hinge(6.6, 0.0, 7.5);
	for (int32 i = 0; i < Petals.Num(); ++i)
	{
		if (!Petals[i]) { continue; }
		const FQuat Tilt(FVector::RightVector, FMath::DegreesToRadians(52.f * PFNobeliskFx::Ease(Open)));
		const FTransform Local(Tilt, Hinge - Tilt.RotateVector(Hinge));
		Petals[i]->SetRelativeTransform(Local * FTransform(FRotator(0.f, 90.f * i, 0.f)));
	}
	if (Glow)
	{
		const float Blink = Open > 0.5f ? 0.55f + 0.45f * FMath::Sin(Time * 13.f) : 0.75f + 0.25f * FMath::Sin(Time * 2.4f);
		Glow->SetScalarParameterValue(TEXT("Lumiere"), (3.f + 6.f * Open) * Blink);
		if (HandGlow) { HandGlow->SetScalarParameterValue(TEXT("Emissive Strenght"), (3.f + 6.f * Open) * Blink); }
	}
}

// ================================================================ Dans la main
UPFNobeliskHandFx::UPFNobeliskHandFx()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UPFNobeliskHandFx::Clear()
{
	if (IsValid(Model)) { Model->DestroyComponent(); }
	Model = nullptr;
	if (Magazine.IsValid()) { Magazine->SetHiddenInGame(false, false); }
	Magazine = nullptr;
	Shown.Reset();
}

void UPFNobeliskHandFx::EndPlay(const EEndPlayReason::Type Reason)
{
	Clear();
	Super::EndPlay(Reason);
}

void UPFNobeliskHandFx::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGWeapon* Weapon = Cast<AFGWeapon>(GetOwner());
	static const FObjectPropertyBase* MagazineProp = FindFProperty<FObjectPropertyBase>(AFGWeapon::StaticClass(), TEXT("mCurrentMagazineMesh"));
	USkeletalMeshComponent* Current = Weapon && MagazineProp ? Cast<USkeletalMeshComponent>(MagazineProp->GetObjectPropertyValue_InContainer(Weapon)) : nullptr;
	const UPFNobeliskDescBase* Ammo = Weapon ? Cast<UPFNobeliskDescBase>(Weapon->GetAmmoTypeDescriptor()) : nullptr;
	const bool bWanted = Current && Ammo && Weapon->IsEquipped() && Current->GetSkeletalMeshAsset() != nullptr;
	if (!bWanted)
	{
		if (Model || Magazine.IsValid()) { Clear(); }
		return;
	}
	if (Magazine.Get() != Current || Shown != Ammo->AssetName) { Clear(); }
	if (!Model)
	{
		Magazine = Current;
		Shown = Ammo->AssetName;
		// Accroché à l'os de la bombe, avec sa pose de repos : le modèle suit les animations de rechargement et de lancer.
		const USkeletalMesh* Asset = Current->GetSkeletalMeshAsset();
		const FName Bone(TEXT("Bomb"));
		const bool bBone = Asset->GetRefSkeleton().FindBoneIndex(Bone) != INDEX_NONE;
		Model = NewObject<UPFNobeliskModel>(GetOwner());
		Model->SetupAttachment(Current, bBone ? Bone : NAME_None);
		if (bBone) { Model->SetRelativeTransform(FTransform(Asset->GetComposedRefPoseMatrix(Bone)).Inverse()); }
		Model->RegisterComponent();
		Model->Build(Shown);
	}
	if (!Current->bHiddenInGame) { Current->SetHiddenInGame(true, false); }
	const AFGCharacterPlayer* Holder = Weapon->GetInstigatorCharacter();
	Model->SetFirstPerson(Holder && Holder->IsLocallyControlled() && Holder->IsFirstPerson());
	// Chargée, ou en train d'être prise dans le sac.
	const bool bInHand = Weapon->GetCurrentAmmo() > 0 || Weapon->GetWeaponState() == EWeaponState::EWS_Reloading;
	Model->SetShown(Current->GetVisibleFlag() && bInHand && !Weapon->IsHidden());
	Model->Armed = 0.f;
}

struct FPFWeaponHook : public AFGWeapon
{
	static void Install()
	{
		AFGWeapon* Sample = GetMutableDefault<AFGWeapon>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFWeaponHook::Equip, Sample, [](AFGWeapon* Self, AFGCharacterPlayer* Character)
		{
			if (!Self || Self->GetNetMode() == NM_DedicatedServer || !Self->GetClass()->GetName().Contains(TEXT("NobeliskDetonator"))) { return; }
			if (Self->FindComponentByClass<UPFNobeliskHandFx>()) { return; }
			NewObject<UPFNobeliskHandFx>(Self, TEXT("PFNobeliskHandFx"))->RegisterComponent();
		});
	}
};

void PFNobelisks::InstallHooks()
{
	FPFWeaponHook::Install();
}

void PFNobelisks::Apply()
{
	UClass* Pulse = PFNobeliskFx::LoadKept(PFNobeliskFx::PulsePath);
	UClass* Nuke = PFNobeliskFx::LoadKept(PFNobeliskFx::NukePath);
	GetMutableDefault<UPFDesc_NobeliskTrouNoir>()->PFFinish(Pulse, 206.f);
	GetMutableDefault<UPFDesc_NobeliskNeutrons>()->PFFinish(Nuke, 207.f);

	// Détonateur du jeu : il accepte nos munitions, avec le bruit de prise en main de la nobélisque du jeu qui leur ressemble.
	UClass* Detonator = PFNobeliskFx::LoadKept(PFNobeliskFx::DetonatorPath);
	UObject* Weapon = Detonator ? Detonator->GetDefaultObject() : nullptr;
	const FArrayProperty* Allowed = FindFProperty<FArrayProperty>(AFGWeapon::StaticClass(), TEXT("mAllowedAmmoClasses"));
	if (!Weapon || !Allowed || !Weapon->IsA<AFGWeapon>())
	{
		UE_LOG(LogProjetFusion, Error, TEXT("[Nobélisques] détonateur du jeu introuvable : nos nobélisques ne pourront pas être lancées"));
		return;
	}
	TArray<TSubclassOf<UFGAmmoType>>* List = Allowed->ContainerPtrToValuePtr<TArray<TSubclassOf<UFGAmmoType>>>(Weapon);
	const FMapProperty* Sounds = FindFProperty<FMapProperty>(Detonator, TEXT("AmmoTypeToAkEvent"));
	const TPair<UClass*, UClass*> Added[] = { { UPFDesc_NobeliskTrouNoir::StaticClass(), Pulse }, { UPFDesc_NobeliskNeutrons::StaticClass(), Nuke } };
	for (const TPair<UClass*, UClass*>& Entry : Added)
	{
		List->AddUnique(TSubclassOf<UFGAmmoType>(Entry.Key));
		const FObjectPropertyBase* Key = Sounds ? CastField<FObjectPropertyBase>(Sounds->KeyProp) : nullptr;
		const FObjectPropertyBase* Value = Sounds ? CastField<FObjectPropertyBase>(Sounds->ValueProp) : nullptr;
		if (!Key || !Value) { continue; }
		FScriptMapHelper_InContainer Map(Sounds, Weapon);
		UObject* Event = nullptr;
		bool bKnown = false;
		for (int32 i = 0; i < Map.GetMaxIndex(); ++i)
		{
			if (!Map.IsValidIndex(i)) { continue; }
			const UObject* Ammo = Key->GetObjectPropertyValue(Map.GetKeyPtr(i));
			if (Ammo == Entry.Key) { bKnown = true; }
			if (Ammo == Entry.Value) { Event = Value->GetObjectPropertyValue(Map.GetValuePtr(i)); }
		}
		if (!bKnown && Event)
		{
			UObject* NewKey = Entry.Key;
			Map.AddPair(&NewKey, &Event);
		}
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Nobélisques] détonateur : %d munitions acceptées, dont trou noir et neutrons"), List->Num());
}

#undef LOCTEXT_NAMESPACE
