#include "World/PFMagneticBeltSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableConveyorBelt.h"
#include "FGBuildableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"

APFMagneticBeltSubsystem::APFMagneticBeltSubsystem()
{
	// Sur le serveur ET sur chaque client (instances locales) : dégâts côté serveur, arcs pour le joueur local.
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnLocal;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
}

bool APFMagneticBeltSubsystem::IsMagneticBelt(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("ConvoyeurMagnetique"));
}

void APFMagneticBeltSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	for (UNiagaraComponent* Arc : Arcs)
	{
		if (IsValid(Arc)) { Arc->DestroyComponent(); }
	}
	Arcs.Reset();
	Super::EndPlay(Reason);
}

void APFMagneticBeltSubsystem::RefreshBelts()
{
	Belts.Reset();
	TArray<AFGBuildableConveyorBelt*> All;
	if (AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld())) { Buildables->GetTypedBuildable<AFGBuildableConveyorBelt>(All); }
	for (AFGBuildableConveyorBelt* Belt : All)
	{
		if (IsValid(Belt) && IsMagneticBelt(Belt)) { Belts.Add(Belt); }
	}
}

void APFMagneticBeltSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RefreshTimer -= DeltaSeconds;
	if (RefreshTimer <= 0.f)
	{
		RefreshBelts();
		RefreshTimer = 3.f;
	}
	if (Belts.IsEmpty())
	{
		HideArcs();
		return;
	}
	if (GetNetMode() != NM_Client) { UpdateContacts(); }
	ArcTimer -= DeltaSeconds;
	if (ArcTimer <= 0.f)
	{
		UpdateArcs();
		ArcTimer = PFBalance::MagBeltArcPeriod;
	}
}

bool APFMagneticBeltSubsystem::FindContact(const FVector& Feet, FVector& OutPoint, FVector& OutSide) const
{
	for (const TWeakObjectPtr<AFGBuildableConveyorBelt>& Weak : Belts)
	{
		const AFGBuildableConveyorBelt* Belt = Weak.Get();
		if (!Belt) { continue; }
		// Tri rapide : le pivot est au début du tapis.
		if (FVector::DistSquared(Belt->GetActorLocation(), Feet) > FMath::Square(Belt->GetLength() + 300.f)) { continue; }
		FVector Point, Direction;
		Belt->GetLocationAndDirectionAtOffset(Belt->FindOffsetClosestToLocation(Feet), Point, Direction);
		const FVector Along = Direction.GetSafeNormal();
		const FVector Rel = Feet - Point;
		FVector Side = Rel - Along * FVector::DotProduct(Rel, Along);
		Side.Z = 0.f;
		const float Height = Feet.Z - Point.Z;
		if (Side.Size() > PFBalance::MagBeltHalfWidth || Height < -60.f || Height > 160.f) { continue; }
		OutPoint = Point;
		OutSide = Side.Size() > 5.f ? Side.GetSafeNormal() : FVector::CrossProduct(Along, FVector::UpVector).GetSafeNormal2D();
		return true;
	}
	return false;
}

void APFMagneticBeltSubsystem::UpdateContacts()
{
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		AFGCharacterPlayer* Player = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
		if (!Player || !Player->IsAliveAndWell()) { continue; }
		if (const double* Last = LastHit.Find(Player); Last && Now - *Last < PFBalance::MagBeltHitInterval) { continue; }
		const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
		const FVector Feet = Player->GetActorLocation() - FVector(0.f, 0.f, Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f);
		FVector Point, Side;
		if (!FindContact(Feet, Point, Side)) { continue; }
		LastHit.Add(Player, Now);
		UGameplayStatics::ApplyDamage(Player, PFBalance::MagBeltDamage, nullptr, this, UDamageType::StaticClass());
		Player->LaunchCharacter(Side * PFBalance::MagBeltPushSide + FVector(0.f, 0.f, PFBalance::MagBeltPushUp), true, true);
		UE_LOG(LogProjetFusion, Display, TEXT("[Convoyeur magnétique] %s : %.0f dégâts, repoussé"), *Player->GetName(), PFBalance::MagBeltDamage);
	}
}

void APFMagneticBeltSubsystem::HideArcs()
{
	for (UNiagaraComponent* Arc : Arcs)
	{
		if (IsValid(Arc) && Arc->IsActive()) { Arc->Deactivate(); }
	}
}

void APFMagneticBeltSubsystem::UpdateArcs()
{
	UWorld* World = GetWorld();
	APlayerController* Local = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = Local && Local->IsLocalController() ? Local->GetPawn() : nullptr;
	if (!Pawn) { HideArcs(); return; }
	if (!ArcSystem)
	{
		ArcSystem = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!ArcSystem) { return; }
	}
	const FVector Here = Pawn->GetActorLocation();

	// Points au hasard le long des convoyeurs magnétiques proches (autour du point le plus près du joueur).
	struct FSpot { FVector Point; FVector Right; };
	TArray<FSpot> Spots;
	for (const TWeakObjectPtr<AFGBuildableConveyorBelt>& Weak : Belts)
	{
		const AFGBuildableConveyorBelt* Belt = Weak.Get();
		if (!Belt) { continue; }
		const float Length = Belt->GetLength();
		if (FVector::DistSquared(Belt->GetActorLocation(), Here) > FMath::Square(Length + PFBalance::MagBeltArcRange)) { continue; }
		const float Center = Belt->FindOffsetClosestToLocation(Here);
		for (int32 Try = 0; Try < 3; ++Try)
		{
			const float Offset = FMath::Clamp(Center + FMath::FRandRange(-1500.f, 1500.f), 0.f, Length);
			FVector Point, Direction;
			Belt->GetLocationAndDirectionAtOffset(Offset, Point, Direction);
			if (FVector::DistSquared(Point, Here) > FMath::Square(PFBalance::MagBeltArcRange)) { continue; }
			Spots.Add({ Point, FVector::CrossProduct(Direction.GetSafeNormal(), FVector::UpVector).GetSafeNormal() });
		}
	}
	const int32 Wanted = FMath::Min(Spots.Num(), PFBalance::MagBeltArcs);
	while (Arcs.Num() < Wanted)
	{
		UNiagaraComponent* Arc = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, ArcSystem, Here, FRotator::ZeroRotator, FVector(1.f), false, false);
		if (!Arc) { break; }
		Arc->SetEmitterEnable(TEXT("Electric_Cylinder_Mesh"), false);
		Arcs.Add(Arc);
	}
	for (int32 i = 0; i < Arcs.Num(); ++i)
	{
		UNiagaraComponent* Arc = Arcs[i];
		if (!IsValid(Arc)) { continue; }
		if (i >= Wanted) { if (Arc->IsActive()) { Arc->Deactivate(); } continue; }
		const FSpot& Spot = Spots[FMath::RandRange(0, Spots.Num() - 1)];
		// D'un rail à l'autre (z -6, rails à ±38 cm du tracé), parfois en arche au-dessus des objets.
		const float Side = FMath::RandBool() ? 1.f : -1.f;
		const FVector Start = Spot.Right * (38.f * Side) + FVector(0.f, 0.f, -6.f);
		const FVector End = FMath::FRand() < 0.4f ? FVector(0.f, 0.f, FMath::FRandRange(25.f, 60.f)) + Spot.Right * FMath::FRandRange(-15.f, 15.f)
			: Spot.Right * (-38.f * Side) + FVector(0.f, 0.f, -6.f);
		Arc->SetWorldLocation(Spot.Point);
		Arc->SetVariablePosition(TEXT("User.BeamStartLocation"), Start);
		Arc->SetVariablePosition(TEXT("User.BeamEndLocation"), End);
		Arc->SetVariableFloat(TEXT("User.SizeMin"), 1.f);
		Arc->SetVariableFloat(TEXT("User.SizeMax"), 2.5f);
		Arc->SetVariableLinearColor(TEXT("User.Color"), FLinearColor(0.4f, 0.75f, 1.f, 1.f));
		if (!Arc->IsActive()) { Arc->Activate(true); }
	}
}
