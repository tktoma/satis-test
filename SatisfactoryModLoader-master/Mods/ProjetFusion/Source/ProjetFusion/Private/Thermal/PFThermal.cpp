#include "Thermal/PFThermal.h"
#include "Core/PFBalance.h"
#include "Net/UnrealNetwork.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/MeshComponent.h"
#include "StaticMeshResources.h"
#include "Components/BoxComponent.h"
#include "Content/PFContentBase.h"
#include "FGBuildableSubsystem.h"
#include "FGSplineCollisionComponent.h"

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
	return bResult;
}

bool UPFThermalConnection::CheckCompatibility(UFGPipeConnectionComponentBase* OtherConnection, AFGHologram* BuildStepOwner)
{
	const bool bResult = OtherConnection && OtherConnection->IsA<UPFThermalConnection>();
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

namespace
{
	/**
	 * Collision à la taille du câble (2026-12-15, tktoma : « les câbles thermiques ont une trop grosse hitbox »).
	 * La classe de base (tuyau du jeu) pose des boîtes fixes de 80 x 160 x 160 cm : bien trop gros pour un câble de 14 à 23 cm.
	 * 23/12 (tktoma : « je peux toujours pas démanteler les câbles ») : la collision de remplacement était un second
	 * UFGSplineCollisionComponent créé en jeu, qui ne donnait aucun corps physique (le composant est enregistré avant d'avoir ses
	 * boîtes) : le pistolet passait à travers. Maintenant, de simples boîtes d'Unreal, vérifiées une par une ; si elles ne
	 * marchent pas, on garde la grosse collision du jeu, qui permet au moins de démonter.
	 */
	void ResizeCableCollision(AFGBuildablePipeBase* Cable, USplineComponent* Spline, UFGSplineCollisionComponent* BaseCollision)
	{
		if (!Spline || Spline->GetNumberOfSplinePoints() < 2) { return; }
		const float Length = Spline->GetSplineLength();
		if (Length <= 1.f) { return; }

		constexpr ECollisionChannel BuildGunChannel = ECC_GameTraceChannel5;      // « BuildGun » dans DefaultEngine.ini
		const float Half = PFBalance::CableCollisionHalfSize;
		auto PointAt = [Spline](float Distance) { return Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local); };
		// Une boîte par morceau presque droit (écart de 5 cm au plus, 10 m au plus).
		auto IsStraight = [&PointAt](float From, float To)
		{
			const FVector A = PointAt(From), B = PointAt(To);
			for (float D = From + 25.f; D < To; D += 25.f)
			{
				if (FMath::PointDistToSegment(PointAt(D), A, B) > 5.f) { return false; }
			}
			return true;
		};

		TArray<UBoxComponent*> Boxes;
		bool bAllSolid = true;
		float From = 0.f;
		while (From < Length - 0.5f && Boxes.Num() < 1000)
		{
			float To = FMath::Min(From + 50.f, Length);
			while (To < Length && To - From < 1000.f)
			{
				const float Next = FMath::Min(To + 50.f, Length);
				if (!IsStraight(From, Next)) { break; }
				To = Next;
			}
			const FVector A = PointAt(From), B = PointAt(To);
			const FVector Along = B - A;
			From = To;
			if (Along.SizeSquared() < 1.0) { continue; }

			UBoxComponent* Box = NewObject<UBoxComponent>(Cable);
			Box->SetMobility(EComponentMobility::Movable);
			Box->SetupAttachment(Spline);
			Box->SetRelativeLocationAndRotation((A + B) * 0.5, Along.Rotation());
			Box->InitBoxExtent(FVector(Along.Size() * 0.5 + 2.0, Half, Half));
			Box->SetCollisionProfileName(TEXT("ConveyorSpline"));                     // profil des tapis et des tuyaux du jeu
			Box->SetCollisionObjectType(ECC_WorldStatic);
			Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Box->SetCollisionResponseToChannel(BuildGunChannel, ECR_Block);          // visée du pistolet : démontage et remplacement
			Box->SetGenerateOverlapEvents(false);
			Box->SetCanEverAffectNavigation(false);
			Box->RegisterComponent();
			Boxes.Add(Box);

			FHitResult Test;
			const FVector Center = Box->GetComponentLocation(), Up = Box->GetUpVector() * (Half + 50.f);
			bAllSolid &= Box->LineTraceComponent(Test, Center + Up, Center - Up, FCollisionQueryParams(TEXT("PFCable"), false));
		}

		static bool bLogged = false;
		if (!bLogged || !bAllSolid)
		{
			bLogged = true;
			UE_LOG(LogProjetFusion, Display, TEXT("[Câble] collision de %s : %d boîte(s) pour %.0f m, %s"), *Cable->GetName(), Boxes.Num(), Length / 100.f,
				bAllSolid ? TEXT("visables par le pistolet") : TEXT("ÉCHEC, collision du jeu gardée"));
		}
		if (bAllSolid && Boxes.Num() > 0 && BaseCollision)
		{
			BaseCollision->DestroyPhysics();
			BaseCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void APFThermalCable::BeginPlay()
{
	Super::BeginPlay();
	PlaceConnectionsAtEnds();
	BuildVisualMeshes();
	ResizeCableCollision(this, mSplineComponent, mCollisionComponent);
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

/** Niveaux de détail de loin (à partir du 3e, environ 140 m) : pas d'ombre. L'éditeur n'enregistre pas ce réglage, on le pose ici (25/12). */
static void CutFarShadows(UStaticMesh* Mesh)
{
	FStaticMeshRenderData* Data = Mesh ? Mesh->GetRenderData() : nullptr;
	if (!Data) { return; }
	for (int32 Level = 2; Level < Data->LODResources.Num(); ++Level)
	{
		for (FStaticMeshSection& Section : Data->LODResources[Level].Sections) { Section.bCastShadow = false; }
	}
}

void APFThermalCable::BuildVisualMeshes()
{
	if (IsNetMode(NM_DedicatedServer) || !mMesh || !mSplineComponent) { return; }

	for (USplineMeshComponent* Old : VisualMeshes) { if (Old) { Old->DestroyComponent(); } }
	VisualMeshes.Reset();

	CutFarShadows(mMesh);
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
		Segment->SetCastShadow(true);      // coupée de loin, voir CutFarShadows
		Segment->SetCullDistance(60000.f); // 600 m : 32 cm d'épaisseur, moins d'un point à l'écran
		Segment->RegisterComponent();
		Segment->UpdateMesh();
		VisualMeshes.Add(Segment);
	}
	UpdateHeatEffect();
}

void APFThermalCable::OnRep_ThermalState()
{
	UpdateHeatEffect();
}

void APFThermalCable::UpdateHeatEffect()
{
	if (GetNetMode() == NM_DedicatedServer) { return; }
	if (!EffectMID)
	{
		UMaterialInterface* Base = EffectMaterial;
		if (!Base)
		{
			static UMaterialInterface* Default = nullptr;
			static bool bTried = false;
			if (!bTried)
			{
				bTried = true;
				Default = LoadObject<UMaterialInterface>(nullptr, PFBalance::CableEffectMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
				PFKeepAlive(Default);
				UE_LOG(LogProjetFusion, Display, TEXT("[Câble] effet visuel : %s"), Default ? TEXT("matériau trouvé") : TEXT("M_PFEffetCable absent (pas d'effet)"));
			}
			Base = Default;
		}
		if (!Base) { return; }
		EffectMID = UMaterialInstanceDynamic::Create(Base, this);
	}
	const float CurrentCharge = GetCharge(); // pas « Charge » : masquerait le membre (C4458)
	FLinearColor Color(0.15f, 0.55f, 1.f); // froid
	// Discret : un léger reflet bleu selon la charge, l'orange puis le rouge seulement quand il faut réagir.
	float Intensity = CurrentCharge * PFBalance::CableEffectColdMax;
	if (bOverloaded)
	{
		Color = FLinearColor(1.f, 0.12f, 0.02f);
		Intensity = PFBalance::CableEffectOverload;
	}
	else
	{
		const float Warning = FMath::Clamp((CurrentCharge - 0.8f) / 0.2f, 0.f, 1.f); // de 80 % à 100 % : vers l'orange
		Color = FMath::Lerp(Color, FLinearColor(1.f, 0.5f, 0.05f), Warning);
		Intensity = FMath::Lerp(Intensity, PFBalance::CableEffectWarningMax, Warning);
	}
	EffectMID->SetVectorParameterValue(TEXT("Couleur"), Color);
	EffectMID->SetScalarParameterValue(TEXT("Intensite"), Intensity);
	TInlineComponentArray<UMeshComponent*> Meshes(this);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh) { Mesh->SetOverlayMaterial(Intensity > 0.01f ? EffectMID.Get() : nullptr); }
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
		if (bNewOverloaded != bOverloaded)
		{
			// Trace [Câble] : un câble en surcharge coupe le réseau thermique (2026-12-09 : centrale privée de froid par à-coups).
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Câble] %s (%s, max %.0f °C) : %s (débit demandé %.0f °C)"), *GetName(), *GetClass()->GetName(),
				MaxHeatFlow, bNewOverloaded ? TEXT("SURCHARGE, coupé") : TEXT("rebranché"), Flow);
		}
		bOverloaded = bNewOverloaded;
		ReplicatedChargePercent = NewPercent;
		FlushNetDormancy();
		ForceNetUpdate();
		UpdateHeatEffect(); // partie solo ou hôte : pas de réplication vers soi-même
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
		// Deux ports par machine (24/12) : au chargement, le 2e port est créé juste après le 1er. Sans attendre, le 2e câble prendrait la
		// place du 1er. Un port éloigné du bout du câble n'est donc accepté qu'après quelques passages.
		if (Best && BestDistSq > FMath::Square(40.f) && FarPortWaits[Index] < 5) { ++FarPortWaits[Index]; continue; }
		FarPortWaits[Index] = 0;
		if (Best) { Mine->SetConnection(Best); }
	}
}

bool APFThermalCable::IsLinkedTo(int32 Index, const AActor* Building) const
{
	if (!Building) { return false; }
	const UPFThermalConnection* Mine = GetThermalConnection(Index);
	const UFGPipeConnectionComponentBase* Other = Mine ? Mine->GetConnection() : nullptr;
	const AActor* Linked = Index == 0 ? LinkedActor0.Get() : LinkedActor1.Get();
	return (Other && Other->GetOwner() == Building) || Linked == Building;
}

void APFThermalCable::RelinkTo(int32 Index, AActor* Building)
{
	UPFThermalConnection* Mine = GetThermalConnection(Index);
	if (!Mine || !Building) { return; }
	const UFGPipeConnectionComponentBase* Other = Mine->GetConnection();
	if (Other && Other->GetOwner() != Building) { Mine->ClearConnection(); }
	TObjectPtr<AActor>& Linked = Index == 0 ? LinkedActor0 : LinkedActor1;
	Linked = Building;      // ServerMaintainLinks le branchera sur le port libre le plus proche
}

void APFThermalCable::Upgrade_Implementation(AActor* newActor)
{
	// Même tracé : le bout 0 reste le bout 0. On prend les branchements avant et après le travail du jeu.
	AActor* Buildings[2] = { LinkedActor0.Get(), LinkedActor1.Get() };
	UFGPipeConnectionComponentBase* Ports[2] = { nullptr, nullptr };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (const UPFThermalConnection* Mine = GetThermalConnection(Index)) { Ports[Index] = Mine->GetConnection(); }
		if (Ports[Index]) { Buildings[Index] = Ports[Index]->GetOwner(); }
	}
	Super::Upgrade_Implementation(newActor);

	APFThermalCable* New = Cast<APFThermalCable>(newActor);
	if (!New || !HasAuthority()) { return; }
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UPFThermalConnection* Mine = GetThermalConnection(Index);
		UPFThermalConnection* Theirs = New->GetThermalConnection(Index);
		if (!Mine || !Theirs || Theirs->GetConnection()) { continue; }
		if (Mine->GetConnection()) { Mine->ClearConnection(); }
		if (Ports[Index] && !Ports[Index]->GetConnection()) { Theirs->SetConnection(Ports[Index]); }
		if (Index == 0) { New->LinkedActor0 = Buildings[0]; LinkedActor0 = nullptr; }
		else { New->LinkedActor1 = Buildings[1]; LinkedActor1 = nullptr; }
		// Câble branché directement sur un autre câble : l'autre bout doit aussi connaître le nouveau.
		if (APFThermalCable* Neighbour = Cast<APFThermalCable>(Buildings[Index]))
		{
			if (Neighbour->LinkedActor0.Get() == this) { Neighbour->LinkedActor0 = New; }
			if (Neighbour->LinkedActor1.Get() == this) { Neighbour->LinkedActor1 = New; }
		}
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Remplacement] câble thermique : %s à la place de %s"), *New->GetClass()->GetName(), *GetClass()->GetName());
}
