#include "Equipment/PFEquipment.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableRailroadTrack.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Content/PFContentBase.h"
#include "Content/PFItems.h"
#include "FGJetPackFuelParameters.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Equipment/FGHoverPack.h"
#include "Equipment/PFPlayerBattery.h"
#include "FGCharacterPlayer.h"
#include "FGPowerConnectionComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

namespace PFHover
{
	const TCHAR* const Mk2Path = TEXT("/ProjetFusion/Equipment/Equip_HoverPackMk2.Equip_HoverPackMk2_C");
	const TCHAR* const GamePath = TEXT("/Game/FactoryGame/Equipment/HoverPack/Equip_HoverPack.Equip_HoverPack_C");
	const TCHAR* const BladesPath = TEXT("/ProjetFusion/Equipment/Equip_JumpingStiltsMk2.Equip_JumpingStiltsMk2_C");
	const TCHAR* const RebarPath = TEXT("/Game/FactoryGame/Equipment/RebarGun/Equip_RebarGun_Projectile.Equip_RebarGun_Projectile_C");
	const TCHAR* const DronePath = TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/BP_DroneTransport.BP_DroneTransport_C");
	const TCHAR* const SoundSet = TEXT("HoverMk2");
	// 1 turbines (boucle), 2 démarrage, 3 arrêt, 4 poussée du sprint.
	constexpr int32 SndTurbines = 1, SndStart = 2, SndStop = 3, SndBoost = 4;
	const FName PackBone(TEXT("backpack"));
	const FName HiddenBone(TEXT("hoverpackbase"));

	bool IsMk2(const AFGHoverPack* Pack)
	{
		return Pack && Pack->GetClass()->GetName().StartsWith(TEXT("Equip_HoverPackMk2"));
	}

	// Champs privés du hover, lus et écrits par la réflexion.
	template <typename TProp> TProp* Prop(const TCHAR* Name)
	{
		TProp* Found = FindFProperty<TProp>(AFGHoverPack::StaticClass(), Name);
		if (!Found) { UE_LOG(LogProjetFusion, Error, TEXT("[Hover] champ du jeu introuvable : %s"), Name); }
		return Found;
	}
	float GetFloat(const AFGHoverPack* Pack, const TCHAR* Name) { const FFloatProperty* P = Prop<FFloatProperty>(Name); return P ? P->GetPropertyValue_InContainer(Pack) : 0.f; }
	void SetFloat(AFGHoverPack* Pack, const TCHAR* Name, float Value) { if (const FFloatProperty* P = Prop<FFloatProperty>(Name)) { P->SetPropertyValue_InContainer(Pack, Value); } }

	/** Le hover est-il branché sur une prise du réseau qui marche encore ? Mêmes limites que le jeu : rayon à plat et en hauteur. */
	bool GridUsable(const AFGHoverPack* Pack, const UFGPowerConnectionComponent* Current)
	{
		if (!IsValid(Current) || !Current->HasPower()) { return false; }
		static const FFloatProperty* RadiusProp = Prop<FFloatProperty>(TEXT("mPowerConnectionSearchRadius"));
		const float Radius = RadiusProp ? RadiusProp->GetPropertyValue_InContainer(Pack) : 6200.f;
		const float Height = FMath::Abs(Pack->GetHeightAboveCurrentConnection());
		const float Distance = Pack->GetDistanceFromCurrentConnection();
		const float Flat = FMath::Sqrt(FMath::Max(0.f, Distance * Distance - Height * Height));
		return Height < Radius * 0.995f && Flat < Radius * 0.995f;
	}

	/** Branche le hover sur la batterie du joueur (sa borne cachée), sans passer par un câble du jeu. */
	void PlugIntoBattery(AFGHoverPack* Pack, UFGPowerConnectionComponent* Relay)
	{
		static const FObjectProperty* ConnectionProp = Prop<FObjectProperty>(TEXT("mCurrentPowerConnection"));
		static const FObjectProperty* TrackProp = Prop<FObjectProperty>(TEXT("mCurrentRailroadTrack"));
		static const FBoolProperty* HasProp = Prop<FBoolProperty>(TEXT("mHasConnection"));
		static const FObjectProperty* OwnProp = Prop<FObjectProperty>(TEXT("mPowerConnection"));
		if (!ConnectionProp || !HasProp) { return; }
		// Débranché du réseau : sinon le hover continuerait d'y puiser pendant qu'il vole sur la batterie.
		if (UFGPowerConnectionComponent* Own = OwnProp ? Cast<UFGPowerConnectionComponent>(OwnProp->GetObjectPropertyValue_InContainer(Pack)) : nullptr) { Own->ClearHiddenConnections(); }
		ConnectionProp->SetObjectPropertyValue_InContainer(Pack, Relay);
		if (TrackProp) { TrackProp->SetObjectPropertyValue_InContainer(Pack, nullptr); }
		if (HasProp->GetPropertyValue_InContainer(Pack)) { return; }
		HasProp->SetPropertyValue_InContainer(Pack, true);
		Pack->ConnectionStatusUpdatedDelegate.Broadcast(true);
	}

	/** Avant chaque image du hover, sur l'hôte : le réseau d'abord, la batterie du joueur sinon. */
	void ServerPower(AFGHoverPack* Pack, float DeltaTime)
	{
		AFGCharacterPlayer* Player = Pack->IsEquipped() ? Pack->GetInstigatorCharacter() : nullptr;
		APFPlayerBattery* Battery = Player ? APFPlayerBattery::Find(Player) : nullptr;
		if (!Battery) { return; }
		Battery->SetActorLocation(Player->GetActorLocation());
		UFGPowerConnectionComponent* Relay = Battery->GetRelay();
		UFGPowerConnectionComponent* Current = Pack->GetCurrentPowerConnection();
		if (Current == Relay && Pack->IsHoverActive()) { Battery->Drain((IsMk2(Pack) ? PFBalance::HoverMk2MW : PFBalance::HoverBatteryMW) * DeltaTime); }
		const bool bEnergy = Battery->HasEnergy();
		Battery->SetRelayPowered(bEnergy);   // vide : le jeu coupe lui-même, comme pour une prise sans courant
		if (bEnergy && Current != Relay && !GridUsable(Pack, Current)) { PlugIntoBattery(Pack, Relay); }
	}

	UClass* Load(const TCHAR* Path)
	{
		UClass* Class = LoadClass<UObject>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Class);
		return Class;
	}

	/** La batterie photonique dans les drones : plus rapide que la batterie du jeu (1 500 / 7 500), traînée cyan. */
	void AddDroneFuel()
	{
		UClass* Drone = Load(DronePath);
		FArrayProperty* Fuels = Drone ? FindFProperty<FArrayProperty>(Drone, TEXT("mFuelTypes")) : nullptr;
		FStructProperty* Row = Fuels ? CastField<FStructProperty>(Fuels->Inner) : nullptr;
		FClassProperty* ItemProp = Row ? FindFProperty<FClassProperty>(Row->Struct, TEXT("Item")) : nullptr;
		if (!ItemProp) { UE_LOG(LogProjetFusion, Warning, TEXT("[Drones] liste de carburants introuvable : batterie photonique non ajoutée")); return; }
		FScriptArrayHelper_InContainer List(Fuels, Drone->GetDefaultObject());
		UClass* Photonic = UPFDesc_BatteriePhotonique::StaticClass();
		int32 Model = INDEX_NONE;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			const UObject* Item = ItemProp->GetObjectPropertyValue_InContainer(List.GetRawPtr(i));
			if (Item == Photonic) { return; }
			if (Item && Item->GetName() == TEXT("Desc_Battery_C")) { Model = i; }
		}
		if (Model == INDEX_NONE) { UE_LOG(LogProjetFusion, Warning, TEXT("[Drones] batterie du jeu absente de la liste : batterie photonique non ajoutée")); return; }
		const int32 New = List.AddValue();
		void* Data = List.GetRawPtr(New);
		Row->Struct->CopyScriptStruct(Data, List.GetRawPtr(Model));
		ItemProp->SetObjectPropertyValue_InContainer(Data, Photonic);
		auto SetColor = [&](const TCHAR* Name, const FColor& Color)
		{
			const FStructProperty* P = FindFProperty<FStructProperty>(Row->Struct, Name);
			if (P && P->Struct == TBaseStructure<FColor>::Get()) { *P->ContainerPtrToValuePtr<FColor>(Data) = Color; }
		};
		auto SetSpeed = [&](const TCHAR* Name, float Value) { if (const FFloatProperty* P = FindFProperty<FFloatProperty>(Row->Struct, Name)) { P->SetPropertyValue_InContainer(Data, Value); } };
		SetColor(TEXT("ThrusterColor"), FColor(0, 220, 255));
		SetColor(TEXT("ThrusterEndColor"), FColor(255, 240, 190));
		SetSpeed(TEXT("FlightSpeed"), 2000.f);
		SetSpeed(TEXT("TravelSpeed"), 10000.f);
		UE_LOG(LogProjetFusion, Display, TEXT("[Drones] batterie photonique acceptée (%d carburants)"), List.Num());
	}

	/** Le carburant oxygéné en bidon dans le jetpack (2026-12-24). Les véhicules prennent déjà tout objet qui a une énergie. */
	void AddJetPackFuel()
	{
		UClass* Pack = Load(TEXT("/Game/FactoryGame/Equipment/JetPack/Equip_JetPack.Equip_JetPack_C"));
		FArrayProperty* Fuels = Pack ? FindFProperty<FArrayProperty>(Pack, TEXT("mAllowedFuelTypes")) : nullptr;
		FObjectProperty* Entry = Fuels ? CastField<FObjectProperty>(Fuels->Inner) : nullptr;
		if (!Entry) { UE_LOG(LogProjetFusion, Warning, TEXT("[Jetpack] liste de carburants introuvable : bidon oxygéné non ajouté")); return; }
		FScriptArrayHelper_InContainer List(Fuels, Pack->GetDefaultObject());
		UClass* Can = UPFDesc_BidonCarburantOxygene::StaticClass();
		const UFGJetPackFuelParameters* Model = nullptr;
		for (int32 i = 0; i < List.Num(); ++i)
		{
			const UFGJetPackFuelParameters* Fuel = Cast<UFGJetPackFuelParameters>(Entry->GetObjectPropertyValue(List.GetRawPtr(i)));
			if (!Fuel) { continue; }
			if (Fuel->mFuelTypeDesc == Can) { return; }
			if (!Model || (Fuel->mFuelTypeDesc && Fuel->mFuelTypeDesc->GetName() == TEXT("Desc_Fuel_C"))) { Model = Fuel; }
		}
		if (!Model) { UE_LOG(LogProjetFusion, Warning, TEXT("[Jetpack] aucun carburant du jeu à copier : bidon oxygéné non ajouté")); return; }
		// Mêmes réglages que le carburant ordinaire du jeu, mais un bidon remplit plus le réservoir (1 000 MJ au lieu de 750).
		UFGJetPackFuelParameters* Mine = DuplicateObject<UFGJetPackFuelParameters>(Model, GetTransientPackage(), TEXT("PF_JetPack_CarburantOxygene"));
		PFKeepAlive(Mine);
		Mine->mFuelTypeDesc = Can;
		Mine->mFuelWorth *= PFBalance::JetPackOxyFuelWorth;
		Entry->SetObjectPropertyValue(List.GetRawPtr(List.AddValue()), Mine);
		UE_LOG(LogProjetFusion, Display, TEXT("[Jetpack] carburant oxygéné en bidon accepté (%d carburants, copie de %s)"), List.Num(), *Model->GetName());
	}
}

// ================================================================ Mise en place
void PFEquipment::Apply(TSubclassOf<UFGCategory> Category)
{
	PFKeepAlive(Category.Get());
	// Hover Mk2 : enfant du hover du jeu (Outils/pf_equipements.py), réglages posés ici pour ne jamais dépendre du Blueprint.
	UClass* Mk2 = PFHover::Load(PFHover::Mk2Path);
	UClass* Game = PFHover::Load(PFHover::GamePath);
	const AFGHoverPack* GamePack = Game ? Cast<AFGHoverPack>(Game->GetDefaultObject()) : nullptr;
	AFGHoverPack* Pack = Mk2 ? Cast<AFGHoverPack>(Mk2->GetDefaultObject()) : nullptr;
	if (Pack && GamePack)
	{
		PFHover::SetFloat(Pack, TEXT("mHoverSpeed"), PFBalance::HoverMk2Speed);
		PFHover::SetFloat(Pack, TEXT("mHoverAccelerationSpeed"), PFHover::GetFloat(GamePack, TEXT("mHoverAccelerationSpeed")) * PFBalance::HoverMk2Acceleration);
		PFHover::SetFloat(Pack, TEXT("mPowerConsumption"), PFBalance::HoverMk2MW);
	}
	else { UE_LOG(LogProjetFusion, Error, TEXT("[Équipements] Equip_HoverPackMk2 absent : lancer Outils/pf_equipements.py dans l'éditeur, puis Alpakit")); }

	// Pistolet : poses et montages du pistolet à clous.
	if (UClass* Rebar = PFHover::Load(PFHover::RebarPath)) { GetMutableDefault<APFLaserPistol>()->PFCopyPosesFrom(Cast<AFGEquipment>(Rebar->GetDefaultObject())); }

	GetMutableDefault<UPFDesc_HoverMk2>()->PFFinish(Pack ? Mk2 : nullptr, Category);
	UClass* Blades = PFHover::Load(PFHover::BladesPath);
	if (!Blades) { UE_LOG(LogProjetFusion, Error, TEXT("[Équipements] Equip_JumpingStiltsMk2 absent : lancer Outils/pf_equipements.py dans l'éditeur, puis Alpakit")); }
	GetMutableDefault<UPFDesc_LamesMk2>()->PFFinish(Blades, Category);
	GetMutableDefault<UPFDesc_Bouclier>()->PFFinish(APFEnergyShield::StaticClass(), Category);
	GetMutableDefault<UPFDesc_PistoletLaser>()->PFFinish(APFLaserPistol::StaticClass(), Category);
	PFHover::AddDroneFuel();
	PFHover::AddJetPackFuel();
}

struct FPFHoverPackHook : public AFGHoverPack
{
	static void Install()
	{
		AFGHoverPack* Sample = GetMutableDefault<AFGHoverPack>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFHoverPackHook::Tick, Sample, [](auto& Scope, AFGHoverPack* Self, float DeltaTime)
		{
			if (Self->HasAuthority()) { PFHover::ServerPower(Self, DeltaTime); }
			if (Self->GetNetMode() != NM_DedicatedServer && PFHover::IsMk2(Self) && !Self->FindComponentByClass<UPFHoverMk2Fx>())
			{
				NewObject<UPFHoverMk2Fx>(Self, TEXT("PFHoverMk2Fx"))->RegisterComponent();
			}
		});
	}
};

void PFEquipment::InstallHooks()
{
	FPFHoverPackHook::Install();
}

// ================================================================ Modèle animé du hover Mk2
UPFHoverMk2Fx::UPFHoverMk2Fx()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UStaticMeshComponent* UPFHoverMk2Fx::AddPart(const TCHAR* Piece, USceneComponent* Parent, const FVector& Pivot, float Scale, const FQuat& Rotation)
{
	const FString Path = FString::Printf(TEXT("/ProjetFusion/Equipment/Mesh/%s.%s"), Piece, Piece);
	UStaticMesh* PartMesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!PartMesh || !Parent) { return nullptr; }
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(PartMesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent);
	Part->SetRelativeTransform(FTransform(Rotation, Pivot, FVector(Scale)));
	Part->SetVisibility(Pack && Pack->GetVisibleFlag());
	Part->RegisterComponent();
	return Part;
}

bool UPFHoverMk2Fx::Build()
{
	TInlineComponentArray<USkeletalMeshComponent*> Skeletons(GetOwner());
	for (USkeletalMeshComponent* Skeleton : Skeletons)
	{
		if (Skeleton && Skeleton->GetBoneIndex(PFHover::HiddenBone) != INDEX_NONE && Skeleton->GetName().Contains(TEXT("3P"))) { Pack = Skeleton; }
	}
	const USkeletalMesh* Asset = Pack ? Pack->GetSkeletalMeshAsset() : nullptr;
	if (!Asset) { return false; }
	// Repère du personnage au repos, porté par l'os du sac : les pièces gardent les cotes du modèle (equipements.py, monte_hover).
	Frame = NewObject<USceneComponent>(GetOwner(), TEXT("PFHoverMk2Frame"));
	Frame->SetMobility(EComponentMobility::Movable);
	Frame->SetupAttachment(Pack, PFHover::PackBone);
	Frame->SetRelativeTransform(FTransform(Asset->GetComposedRefPoseMatrix(PFHover::PackBone)).Inverse());
	Frame->RegisterComponent();

	UStaticMeshComponent* Base = AddPart(TEXT("SM_HoverMk2_Base"), Frame, FVector::ZeroVector, 1.f, FQuat::Identity);
	if (!Base) { return false; }
	for (const float Z : { 129.5f, 144.5f }) { Crowns.Add(AddPart(TEXT("SM_HoverMk2_Couronne"), Frame, FVector(0.0, -38.5, Z), 1.f, FQuat::Identity)); }
	for (const float Side : { 1.f, -1.f })
	{
		const FQuat Turn(FVector::UpVector, Side > 0.f ? 0.f : UE_PI);
		for (int32 Small = 0; Small < 2; ++Small)
		{
			UStaticMeshComponent* Pod = AddPart(TEXT("SM_HoverMk2_Nacelle"), Frame, Small ? FVector(40.5 * Side, -27.5, 113.6) : FVector(57.0 * Side, -25.5, 151.0), Small ? 0.62f : 1.f, Turn);
			if (!Pod) { continue; }
			Pods.Add(Pod);
			Fans.Add(AddPart(TEXT("SM_HoverMk2_Helice"), Pod, FVector::ZeroVector, 1.f, FQuat::Identity));
			UStaticMeshComponent* Jet = AddPart(TEXT("SM_PF_Jet"), Pod, FVector(0.0, 0.0, -6.0), 1.f, FQuat::Identity);
			if (Jet) { Jet->SetCastShadow(false); Jet->SetHiddenInGame(true); }
			Jets.Add(Jet);
		}
		const FQuat Rest = FQuat(FVector(0.0, 0.0, -1.0), FMath::DegreesToRadians(14.f * Side)) * FQuat(FVector(-1.0, 0.0, 0.0), FMath::DegreesToRadians(18.f));
		Flaps.Add(AddPart(TEXT("SM_HoverMk2_Volet"), Frame, FVector(10.0 * Side, -29.5, 105.6), 1.f, Rest));
		FlapRest.Add(Rest);
	}
	// Une seule matière pour tout le sac : la lumière suit la puissance.
	Glow = Base->GetMaterial(0) ? UMaterialInstanceDynamic::Create(Base->GetMaterial(0), this) : nullptr;
	TArray<UStaticMeshComponent*> Lit = { Base };
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* List : { &Crowns, &Pods, &Fans, &Flaps }) { for (UStaticMeshComponent* Part : *List) { Lit.Add(Part); } }
	for (UStaticMeshComponent* Part : Lit) { if (Part && Glow) { for (int32 i = 0; i < Part->GetNumMaterials(); ++i) { Part->SetMaterial(i, Glow); } } }
	if (UMaterialInterface* Flame = LoadObject<UMaterialInterface>(nullptr, TEXT("/ProjetFusion/Equipment/Materials/M_PFJetHover.M_PFJetHover"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		JetMaterial = UMaterialInstanceDynamic::Create(Flame, this);
		for (UStaticMeshComponent* Jet : Jets) { if (Jet) { Jet->SetMaterial(0, JetMaterial); } }
	}
	// Le corps du sac du jeu disparaît ; ses manettes, dans les mains, restent.
	Pack->HideBoneByName(PFHover::HiddenBone, PBO_None);
	return true;
}

void UPFHoverMk2Fx::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Voice) { FPFSoundBank::Release(Voice, 0.1f); Voice = nullptr; }
	Super::EndPlay(Reason);
}

void UPFHoverMk2Fx::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGHoverPack* Hover = Cast<AFGHoverPack>(GetOwner());
	if (!Hover || bFailed) { return; }
	if (!bBuilt)
	{
		bBuilt = Build();
		if (!bBuilt)
		{
			bFailed = true;
			UE_LOG(LogProjetFusion, Warning, TEXT("[Hover Mk2] modèle absent (Outils/pf_equipements.py) : aspect du hover du jeu gardé"));
			return;
		}
	}
	const AFGCharacterPlayer* Player = Hover->IsEquipped() ? Hover->GetInstigatorCharacter() : nullptr;
	const bool bActive = Player && Hover->IsHoverActive();
	const FVector Velocity = Player ? Player->GetActorRotation().UnrotateVector(Player->GetVelocity()) : FVector::ZeroVector;
	const float Speed = static_cast<float>(Velocity.Size());
	const float Fast = FMath::Clamp((Speed - PFBalance::HoverMk2Speed * 0.9f) / (PFBalance::HoverMk2Speed * 0.8f), 0.f, 1.f);

	Power = FMath::FInterpTo(Power, bActive ? 1.f : 0.f, DeltaTime, bActive ? 4.f : 2.2f);
	const float OldBoost = Boost;
	Boost = FMath::FInterpTo(Boost, bActive ? Fast : 0.f, DeltaTime, 5.f);
	const float Reach = 1.f / PFBalance::HoverMk2Speed;
	Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(static_cast<float>(Velocity.X) * Reach, -1.f, 1.8f) * 32.f, DeltaTime, 6.f);
	Roll = FMath::FInterpTo(Roll, FMath::Clamp(static_cast<float>(Velocity.Y) * Reach, -1.f, 1.f) * 26.f, DeltaTime, 6.f);

	// Repère du corps : +Y devant, +X à gauche. Au repos les turbines sont relevées contre le dos (75°) ; en vol elles se couchent et penchent
	// du côté où l'on va.
	const float Fold = FMath::Lerp(-75.f, 0.f, Power * Power * (3.f - 2.f * Power));
	const FQuat Tilt = FQuat(FVector(0.0, 1.0, 0.0), FMath::DegreesToRadians(-Roll * Power)) * FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(Fold - Pitch * Power));
	FanAngle = FMath::Fmod(FanAngle + (60.f * Power + 2100.f * Power + 900.f * Boost) * DeltaTime, 360.f);
	CrownAngle = FMath::Fmod(CrownAngle + (25.f + 260.f * Power + 420.f * Boost) * DeltaTime, 360.f);
	for (int32 i = 0; i < Pods.Num(); ++i)
	{
		const FQuat Turn(FVector::UpVector, i < 2 ? 0.f : UE_PI);
		if (Pods[i]) { Pods[i]->SetRelativeRotation(Tilt * Turn); }
		if (Fans.IsValidIndex(i) && Fans[i]) { Fans[i]->SetRelativeRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(i % 2 ? -FanAngle : FanAngle))); }
		if (Jets.IsValidIndex(i) && Jets[i])
		{
			const bool bShow = Power > 0.15f;
			if (Jets[i]->bHiddenInGame == bShow) { Jets[i]->SetHiddenInGame(!bShow); }
			const float Width = 1.15f + 0.1f * FMath::Sin(GetWorld()->GetTimeSeconds() * 31.f + i);
			Jets[i]->SetRelativeScale3D(FVector(Width, Width, (0.28f + 0.5f * Boost) * Power + 0.05f));
		}
	}
	for (int32 i = 0; i < Crowns.Num(); ++i)
	{
		if (Crowns[i]) { Crowns[i]->SetRelativeRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(i ? 30.f - CrownAngle : CrownAngle))); }
	}
	for (int32 i = 0; i < Flaps.Num(); ++i)
	{
		// Fermés au sol, ouverts en vol, rabattus vers l'arrière avec la vitesse ; ils se croisent un peu dans les virages.
		const float Side = i == 0 ? 1.f : -1.f;
		const float Lift = -14.f + 26.f * Power + 26.f * Boost + 0.35f * Roll * Side * Power;
		if (Flaps[i]) { Flaps[i]->SetRelativeRotation(FlapRest[i] * FQuat(FVector(-1.0, 0.0, 0.0), FMath::DegreesToRadians(Lift))); }
	}
	if (Glow) { Glow->SetScalarParameterValue(TEXT("Lumiere"), 1.6f + 2.6f * Power + 2.5f * Boost); }
	if (JetMaterial) { JetMaterial->SetScalarParameterValue(TEXT("Intensite"), 0.7f * Power + 1.6f * Boost); }

	// Sons, par-dessus ceux du hover du jeu.
	UWorld* World = GetWorld();
	const FVector At = Player ? Player->GetActorLocation() + FVector(0.0, 0.0, 40.0) : GetOwner()->GetActorLocation();
	if (bActive != bWasActive) { FPFSoundBank::PlayAt(World, PFHover::SoundSet, bActive ? PFHover::SndStart : PFHover::SndStop, At); bWasActive = bActive; }
	if (Boost > 0.35f && OldBoost <= 0.35f) { FPFSoundBank::PlayAt(World, PFHover::SoundSet, PFHover::SndBoost, At); }
	if (Voice && !Voice->IsPlaying()) { FPFSoundBank::Release(Voice, 0.f); Voice = nullptr; }
	if (Power > 0.05f && Player)
	{
		if (!Voice && FPFSoundBank::HasSounds(PFHover::SoundSet)) { Voice = FPFSoundBank::PlayAt(World, PFHover::SoundSet, PFHover::SndTurbines, At, 0.05f); }
		if (Voice)
		{
			Voice->SetWorldLocation(At);
			Voice->SetVolumeMultiplier(FMath::Max((0.55f + 0.45f * Boost) * Power * FPFSoundBank::GetVolume(), 0.001f));
			Voice->SetPitchMultiplier(0.75f + 0.25f * Power + 0.22f * Boost + 0.08f * FMath::Clamp(Speed * Reach, 0.f, 1.f));
		}
	}
	else if (Voice) { FPFSoundBank::Release(Voice, 0.2f); Voice = nullptr; }
}
