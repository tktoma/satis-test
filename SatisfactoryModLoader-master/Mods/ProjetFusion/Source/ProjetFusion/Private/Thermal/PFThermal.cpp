#include "Thermal/PFThermal.h"
#include "PFBalance.h"
#include "Net/UnrealNetwork.h"

// ------------------------------------------------------------------ Port
UPFThermalConnection::UPFThermalConnection()
{
	mPipeConnectionType = EPipeConnectionType::PCT_ANY;
	mConnectorClearance = 50.f;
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
