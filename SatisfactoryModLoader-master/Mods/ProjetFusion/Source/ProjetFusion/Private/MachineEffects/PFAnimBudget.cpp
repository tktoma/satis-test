#include "MachineEffects/PFAnimBudget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"

float FPFAnimBudget::GetInterval(const AActor* Actor)
{
	constexpr double NearDistance = 10000.0;    // 100 m : à chaque image
	constexpr double SmoothDistance = 25000.0;  // 250 m : à chaque image si la machine est à l'écran
	constexpr double FarDistance = 60000.0;     // 600 m : au-delà, les pièces ne se distinguent plus

	const UWorld* World = Actor ? Actor->GetWorld() : nullptr;
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player || !Player->PlayerCameraManager) { return 0.f; }
	const double DistanceSq = FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(), Actor->GetActorLocation());
	if (DistanceSq < FMath::Square(NearDistance)) { return 0.f; }
	if (DistanceSq > FMath::Square(FarDistance)) { return 0.5f; }
	if (!Actor->WasRecentlyRendered(0.6f)) { return 0.25f; }
	return DistanceSq < FMath::Square(SmoothDistance) ? 0.f : 0.05f;
}

void FPFAnimBudget::LimitDrawDistance(UStaticMeshComponent* Piece)
{
	constexpr double SizeFactor = 800.0;
	constexpr double MinDistance = 40000.0;     // 400 m
	constexpr double MaxDistance = 200000.0;    // 2 km : au-delà, pas de limite

	const UStaticMesh* Model = Piece ? Piece->GetStaticMesh() : nullptr;
	if (!Model) { return; }
	const double Size = 2.0 * Model->GetBounds().SphereRadius * Piece->GetRelativeScale3D().GetAbsMax();
	const double Limit = FMath::Max(Size * SizeFactor, MinDistance);
	Piece->SetCullDistance(Limit < MaxDistance ? static_cast<float>(Limit) : 0.f);
}
