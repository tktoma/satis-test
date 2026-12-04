#include "Thermal/PFThermal.h"
#include "PFBalance.h"
#include "Net/UnrealNetwork.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FGBuildableSubsystem.h"

// ------------------------------------------------------------------ Port
UPFThermalConnection::UPFThermalConnection()
{
	mPipeConnectionType = EPipeConnectionType::PCT_ANY;
	mConnectorClearance = 50.f;
}

int32 APFThermalCable::CountEndsAt(const UObject* WorldContext, const FVector& Location)
{
	AFGBuildableSubsystem* Buildables = WorldContext ? AFGBuildableSubsystem::Get(WorldContext->GetWorld()) : nullptr;
	if (!Buildables) { return 0; }
	TArray<APFThermalCable*> Cables;
	Buildables->GetTypedBuildable<APFThermalCable>(Cables);
	int32 Count = 0;
	for (const APFThermalCable* Cable : Cables)
	{
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const UPFThermalConnection* End = Cable ? Cable->GetThermalConnection(Index) : nullptr;
			if (End && FVector::DistSquared(End->GetComponentLocation(), Location) < FMath::Square(PFBalance::CableEndMergeDistance)) { ++Count; }
		}
	}
	return Count;
}

TSet<TWeakObjectPtr<UPFThermalConnection>> UPFThermalConnection::SnapPoints;

namespace
{
	/** Diagnostic (temporaire) : trace les tests d'accroche qui concernent un support, 2 fois par seconde au plus. */
	void LogSnapTest(const TCHAR* What, const UPFThermalConnection* Self, const UFGPipeConnectionComponentBase* Other, bool bResult)
	{
		const bool bSupportInvolved = (Self && Self->GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY)
			|| (Other && Other->GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY);
		if (!bSupportInvolved) { return; }
		static double LastLog = 0.0;
		const double Now = FPlatformTime::Seconds();
		if (Now - LastLog < 0.5) { return; }
		LastLog = Now;
		UE_LOG(LogProjetFusion, Display, TEXT("[Accroche] %s : %s (%s, %s) -> %s (%s, %s) = %s"), What,
			Self ? *Self->GetName() : TEXT("?"), Self && Self->GetOwner() ? *Self->GetOwner()->GetName() : TEXT("?"), Self ? *Self->GetClass()->GetName() : TEXT("?"),
			Other ? *Other->GetName() : TEXT("?"), Other && Other->GetOwner() ? *Other->GetOwner()->GetName() : TEXT("?"), Other ? *Other->GetClass()->GetName() : TEXT("?"),
			bResult ? TEXT("oui") : TEXT("non"));
	}
}

void UPFThermalConnection::BeginPlay()
{
	Super::BeginPlay();
	if (GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY && !GetOwner()->IsA<APFThermalCable>())
	{
		SnapPoints.Add(this);
	}
}

void UPFThermalConnection::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SnapPoints.Remove(this);
	Super::EndPlay(EndPlayReason);
}

bool UPFThermalConnection::CanSnapTo(UFGPipeConnectionComponentBase* OtherConnection) const
{
	bool bResult = true;
	if (!OtherConnection || OtherConnection == this || !OtherConnection->IsA<UPFThermalConnection>()) { bResult = false; }
	// Un support n'est qu'un point de passage : 2 bouts de câble au maximum (pour faire
	// une dérivation, il faut un fusionneur ou un répartiteur). Son point d'accroche peut être
	// « branché » au 1ᵉʳ câble (anciennes parties) : on ne regarde donc que le nombre de bouts.
	else if (OtherConnection->GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY)
	{
		bResult = APFThermalCable::CountEndsAt(OtherConnection, OtherConnection->GetComponentLocation()) < 2;
	}
	else if (OtherConnection->IsConnected()) { bResult = false; }
	LogSnapTest(TEXT("CanSnapTo"), this, OtherConnection, bResult);
	return bResult;
}

bool UPFThermalConnection::CanConnectTo(const UFGPipeConnectionComponentBase* OtherConnection) const
{
	// Jamais de branchement sur le point d'accroche d'un support : il ne sert qu'à placer le câble.
	// (Testé : le 1ᵉʳ câble s'y branchait, et le support refusait ensuite le 2ᵉ.) Les bouts de câble
	// posés sur un même support sont reliés par le calcul du réseau.
	const bool bResult = OtherConnection && OtherConnection != this && OtherConnection->IsA<UPFThermalConnection>()
		&& !OtherConnection->IsConnected()
		&& OtherConnection->GetPipeConnectionType() != EPipeConnectionType::PCT_SNAP_ONLY
		&& GetPipeConnectionType() != EPipeConnectionType::PCT_SNAP_ONLY;
	LogSnapTest(TEXT("CanConnectTo"), this, OtherConnection, bResult);
	return bResult;
}

bool UPFThermalConnection::CheckCompatibility(UFGPipeConnectionComponentBase* OtherConnection, AFGHologram* BuildStepOwner)
{
	const bool bResult = OtherConnection && OtherConnection->IsA<UPFThermalConnection>();
	LogSnapTest(TEXT("CheckCompatibility"), this, OtherConnection, bResult);
	return bResult;
}

// ------------------------------------------------------------------ Support
APFThermalSupport::APFThermalSupport()
{
	// Le support du jeu crée un point d'accroche « tuyau » générique (SnapOnly0) : on le remplace
	// par un port thermique. L'ancien reste (impossible à supprimer ici) mais est désactivé au BeginPlay.
	UPFThermalConnection* Snap = CreateDefaultSubobject<UPFThermalConnection>(TEXT("ThermalSnapOnly0"));
	Snap->SetPipeConnectionType(EPipeConnectionType::PCT_SNAP_ONLY);
	Snap->SetMobility(EComponentMobility::Static);
	Snap->SetupAttachment(RootComponent);
	if (UFGPipeConnectionComponentBase* Old = Cast<UFGPipeConnectionComponentBase>(mSnapOnly0))
	{
		Old->SetDisallowSnappingTo(true);
	}
	mSnapOnly0 = Snap;
}

void APFThermalSupport::BeginPlay()
{
	// Le Blueprint (copie du support du jeu) peut encore pointer mSnapOnly0 vers l'ancien point
	// d'accroche générique : on remet le nôtre AVANT le BeginPlay du jeu (qui le place en hauteur),
	// et on met l'ancien hors d'usage. Sans ça, le support avait deux points d'accroche.
	UPFThermalConnection* Thermal = nullptr;
	TInlineComponentArray<UFGPipeConnectionComponentBase*> Connections(this);
	for (UFGPipeConnectionComponentBase* Connection : Connections)
	{
		if (UPFThermalConnection* AsThermal = Cast<UPFThermalConnection>(Connection)) { Thermal = AsThermal; }
	}
	UFGPipeConnectionComponentBase* Old = Cast<UFGPipeConnectionComponentBase>(mSnapOnly0);
	// (Un composant « Static » déjà enregistré refuse d'être déplacé : on le passe en Movable.)
	if (Thermal) { Thermal->SetMobility(EComponentMobility::Movable); }
	if (Thermal && Old && Old != Thermal)
	{
		Thermal->SetRelativeTransform(Old->GetRelativeTransform());
	}
	if (Thermal)
	{
		Thermal->SetPipeConnectionType(EPipeConnectionType::PCT_SNAP_ONLY);
		mSnapOnly0 = Thermal;
	}

	Super::BeginPlay();

	UE_LOG(LogProjetFusion, Display, TEXT("[Accroche] Support %s : point thermique %s à %s, mSnapOnly0 = %s"),
		*GetName(), Thermal ? *Thermal->GetName() : TEXT("aucun"), Thermal ? *Thermal->GetComponentLocation().ToString() : TEXT("-"),
		mSnapOnly0 ? *mSnapOnly0->GetName() : TEXT("aucun"));

	for (UFGPipeConnectionComponentBase* Connection : Connections)
	{
		if (Connection && Connection != Thermal)
		{
			Connection->SetDisallowSnappingTo(true);
			Connection->SetPipeConnectionType(EPipeConnectionType::PCT_SNAP_ONLY);
			// Loin sous le support : plus aucun câble ne peut le viser.
			Connection->SetMobility(EComponentMobility::Movable);
			Connection->SetRelativeLocation(FVector(0.f, 0.f, -100000.f));
		}
	}
}

// ------------------------------------------------------------------ Câble
APFThermalCable::APFThermalCable()
{
	// La classe de base laisse ces deux pointeurs vides : chaque type de tuyau crée les siens
	// (PipelineConnection0/1 pour les tuyaux, PipeHyperConnection0/1 pour les hypertubes).
	mConnection0 = CreateDefaultSubobject<UPFThermalConnection>(TEXT("ThermalConnection0"));
	mConnection0->SetMobility(EComponentMobility::Static);
	mConnection0->SetupAttachment(RootComponent);
	mConnection1 = CreateDefaultSubobject<UPFThermalConnection>(TEXT("ThermalConnection1"));
	mConnection1->SetMobility(EComponentMobility::Static);
	mConnection1->SetupAttachment(RootComponent);
}

APFThermalCableMk1::APFThermalCableMk1() { MaxHeatFlow = PFBalance::CableCapacityMk1; }
APFThermalCableMk2::APFThermalCableMk2() { MaxHeatFlow = PFBalance::CableCapacityMk2; }
APFThermalCableMk3::APFThermalCableMk3() { MaxHeatFlow = PFBalance::CableCapacityMk3; }

void APFThermalCable::BeginPlay()
{
	Super::BeginPlay();
	PlaceConnectionsAtEnds();
	BuildVisualMeshes();
}

void APFThermalCable::PlaceConnectionsAtEnds()
{
	// Les tuyaux du jeu placent leurs connexions aux deux bouts du tracé, mais pas la classe
	// de base que nous utilisons : sans ça, les deux connexions restaient au point de départ
	// (un support croyait porter 2 câbles, la suite d'un câble partait à l'envers…).
	if (!mSplineComponent || mSplineComponent->GetNumberOfSplinePoints() < 2) { return; }
	const int32 Last = mSplineComponent->GetNumberOfSplinePoints() - 1;

	auto Place = [this](UFGPipeConnectionComponentBase* Connection, int32 Point, float OutwardSign)
	{
		if (!Connection) { return; }
		const FVector Location = mSplineComponent->GetLocationAtSplinePoint(Point, ESplineCoordinateSpace::World);
		const FVector Tangent = mSplineComponent->GetTangentAtSplinePoint(Point, ESplineCoordinateSpace::World).GetSafeNormal();
		Connection->SetMobility(EComponentMobility::Movable);
		// La connexion pointe vers l'extérieur du câble (comme les ports des machines).
		Connection->SetWorldLocationAndRotation(Location, (Tangent * OutwardSign).Rotation());
	};
	Place(mConnection0, 0, -1.f);
	Place(mConnection1, Last, 1.f);
}

void APFThermalCable::BuildVisualMeshes()
{
	if (IsNetMode(NM_DedicatedServer) || !mMesh || !mSplineComponent) { return; }

	for (USplineMeshComponent* Old : VisualMeshes) { if (Old) { Old->DestroyComponent(); } }
	VisualMeshes.Reset();

	// Le composant spline est rempli par la classe de base pendant son BeginPlay.
	if (mSplineComponent->GetNumberOfSplinePoints() < 2) { return; }

	const float Length = mSplineComponent->GetSplineLength();
	if (Length <= 1.f) { return; }

	// Tronçons d'environ la longueur du mesh, déformés le long du tracé.
	const float MeshLength = mMeshLength > 1.f ? mMeshLength : 200.f;
	const int32 Count = FMath::Clamp(FMath::RoundToInt(Length / MeshLength), 1, 500);
	const float Step = Length / Count;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float D0 = Step * Index;
		const float D1 = Step * (Index + 1);
		const FVector P0 = mSplineComponent->GetLocationAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local);
		const FVector P1 = mSplineComponent->GetLocationAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local);
		const FVector T0 = mSplineComponent->GetTangentAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local).GetSafeNormal() * Step;
		const FVector T1 = mSplineComponent->GetTangentAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local).GetSafeNormal() * Step;

		USplineMeshComponent* Segment = NewObject<USplineMeshComponent>(this);
		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetupAttachment(mSplineComponent);
		Segment->SetStaticMesh(mMesh);
		Segment->SetForwardAxis(ESplineMeshAxis::X, false);
		Segment->SetStartAndEnd(P0, T0, P1, T1, false);
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision); // la collision est gérée par la classe de base
		Segment->SetCastShadow(true);
		Segment->RegisterComponent();
		Segment->UpdateMesh();
		VisualMeshes.Add(Segment);
	}
}

void APFThermalCable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFThermalCable, ReplicatedChargePercent);
	DOREPLIFETIME(APFThermalCable, bOverloaded);
}

TSubclassOf<UFGPipeConnectionComponentBase> APFThermalCable::GetConnectionType_Implementation()
{
	return UPFThermalConnection::StaticClass();
}

UPFThermalConnection* APFThermalCable::GetThermalConnection(int32 Index) const
{
	return Cast<UPFThermalConnection>(Index == 0 ? mConnection0 : mConnection1);
}

void APFThermalCable::ServerUpdateCharge(float Flow, float Dt)
{
	HeatFlow = Flow;
	// En surcharge, le câble ne transporte rien : sa charge redescend.
	const float TargetCharge = bOverloaded ? 0.f : Flow / FMath::Max(MaxHeatFlow, 1.f);
	const float Gap = FMath::Abs(TargetCharge - Charge);
	// Inertie rapide, d'autant plus rapide que l'écart est grand.
	const float Tau = PFBalance::CableTimeConstant / (1.f + Gap / PFBalance::CableGapScale);
	Charge += (TargetCharge - Charge) * (1.f - FMath::Exp(-Dt / FMath::Max(Tau, 0.05f)));

	bool bNewOverloaded = bOverloaded;
	if (!bOverloaded && Charge >= 1.f) { bNewOverloaded = true; }
	else if (bOverloaded && Charge <= PFBalance::CableReconnectCharge) { bNewOverloaded = false; }

	const uint8 NewPercent = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Charge * 100.f), 0, 255));
	// On ne réplique que les changements visibles (le bâtiment est souvent « endormi » côté réseau).
	if (bNewOverloaded != bOverloaded || FMath::Abs(int32(NewPercent) - int32(ReplicatedChargePercent)) >= 5 || (NewPercent == 0) != (ReplicatedChargePercent == 0))
	{
		bOverloaded = bNewOverloaded;
		ReplicatedChargePercent = NewPercent;
		FlushNetDormancy();
		ForceNetUpdate();
	}
}

void APFThermalCable::ServerMaintainLinks()
{
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UPFThermalConnection* Mine = GetThermalConnection(Index);
		if (!Mine) { continue; }
		TObjectPtr<AActor>& Linked = Index == 0 ? LinkedActor0 : LinkedActor1;

		if (UFGPipeConnectionComponentBase* Other = Mine->GetConnection())
		{
			// Anciennes parties : bout de câble branché au point d'accroche d'un support → on le libère
			// (le support ne sert qu'à placer ; le réseau relie les bouts posés dessus).
			if (Other->GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY)
			{
				Mine->ClearConnection();
				Linked = nullptr;
				continue;
			}
			Linked = Other->GetOwner();
			continue;
		}
		if (!IsValid(Linked)) { Linked = nullptr; continue; }

		// Rebranchement : le port libre du bâtiment mémorisé le plus proche de notre bout.
		TInlineComponentArray<UPFThermalConnection*> Ports(Linked.Get());
		UPFThermalConnection* Best = nullptr;
		float BestDistSq = FMath::Square(300.f);
		for (UPFThermalConnection* Port : Ports)
		{
			if (!Port || Port->IsConnected()) { continue; }
			const float DistSq = FVector::DistSquared(Port->GetComponentLocation(), Mine->GetComponentLocation());
			if (DistSq < BestDistSq) { BestDistSq = DistSq; Best = Port; }
		}
		if (Best) { Mine->SetConnection(Best); }
	}
}
