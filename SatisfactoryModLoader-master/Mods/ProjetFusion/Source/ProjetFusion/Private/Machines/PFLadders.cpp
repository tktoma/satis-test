#include "Machines/PFLadders.h"
#include "Buildables/FGBuildableFactory.h"
#include "Components/BoxComponent.h"
#include "FGLadderComponent.h"
#include "FGPipeConnectionComponent.h"

void PFSetupLadders(AFGBuildableFactory* Machine)
{
	USceneComponent* Root = Machine ? Machine->GetRootComponent() : nullptr;
	if (!Root) { return; }

	// Les boîtes d'échelle dépassent de 30 cm au-dessus du plancher d'arrivée et en dessous du pied (Modeles3D/commun/pf_machines.py).
	constexpr double Margin = 30.0;
	constexpr double HalfDepth = 4.0;
	constexpr double HalfWidth = 30.0;

	TInlineComponentArray<UFGLadderComponent*> Ladders(Machine);
	for (UFGLadderComponent* Ladder : Ladders)
	{
		// Seulement les échelles de nos Blueprints ; celles héritées d'une machine du jeu (lasers) restent telles quelles.
		if (!Ladder || !Ladder->GetArchetype() || !Ladder->GetArchetype()->GetPathName().StartsWith(TEXT("/ProjetFusion/"))) { continue; }

		// Collecteur de gaz : l'échelle est rangée sous la prise du tuyau dans le Blueprint. Le jeu refuse cette attache (« is not static,
		// cannot attach ») et l'échelle reste près du centre de la carte. On la remet sur la machine, à la place écrite dans le Blueprint.
		const USceneComponent* Parent = Ladder->GetAttachParent();
		const bool bLost = !Parent || Parent->IsA<UFGPipeConnectionComponentBase>();
		// Cheminée : le ballon voisin frôle le joueur, 12 cm de l'autre côté suffisent.
		const bool bShift = Machine->GetClass()->GetName().Contains(TEXT("Cheminee"));
		if (bLost || bShift)
		{
			const FVector Wanted = Ladder->GetRelativeLocation() + (bShift ? FVector(0.0, 12.0, 0.0) : FVector::ZeroVector);
			Ladder->SetMobility(EComponentMobility::Movable);
			if (bLost) { Ladder->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform); }
			Ladder->SetRelativeLocation(Wanted);
			Ladder->ReregisterComponent();   // le jeu retient la direction de la paroi à l'enregistrement
		}

		const double HalfHeight = Ladder->GetUnscaledBoxExtent().Z - Margin;
		if (HalfHeight <= 0.0) { continue; }
		UBoxComponent* Plate = NewObject<UBoxComponent>(Machine);
		Plate->SetMobility(EComponentMobility::Movable);
		Plate->SetupAttachment(Root);
		Plate->SetRelativeLocationAndRotation(Ladder->GetRelativeLocation(), Ladder->GetRelativeRotation());
		Plate->InitBoxExtent(FVector(HalfDepth, HalfWidth, HalfHeight));
		// Pour le joueur seulement : ni le pistolet de construction, ni les tirs, ni les véhicules ne la voient.
		Plate->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Plate->SetCollisionObjectType(ECC_WorldStatic);
		Plate->SetCollisionResponseToAllChannels(ECR_Ignore);
		Plate->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Plate->SetGenerateOverlapEvents(false);
		Plate->SetCanEverAffectNavigation(false);
		Plate->CanCharacterStepUpOn = ECB_No;
		Plate->RegisterComponent();
	}
}
