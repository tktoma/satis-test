#include "Buildables/PFMachineFx.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/PFSpaceBuildables.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Patching/NativeHookManager.h"

#include "PFMachineFxTable.inl"

namespace
{
	/** Effets du jeu utilisés (genre écrit dans les fiches des modèles → asset du jeu). */
	struct FPFFxKind { const TCHAR* Kind; const TCHAR* Path; };
	const FPFFxKind GPFFxKinds[] = {
		// panache de la tour de refroidissement de la centrale nucléaire du jeu
		{ TEXT("vapeur_tour"), TEXT("/Game/FactoryGame/VFX/Factory/Generator_Nuclear/NS_NuclearPowerStationExhaustSmoke.NS_NuclearPowerStationExhaustSmoke") },
		// vapeur continue d'un puits géothermique du jeu : évaporation de la tour de refroidissement
		{ TEXT("vapeur_geo"), TEXT("/Game/FactoryGame/Buildable/Factory/GeneratorGeoThermal/Particle/NiagaraSystem/NS_GeoThermalSteam.NS_GeoThermalSteam") },
		// jet de vapeur (stockage d'énergie du jeu)
		{ TEXT("vapeur"), TEXT("/Game/FactoryGame/VFX/Factory/PowerStorage/NiagaraSystem/NS_PowerStorage_SteamExhaust.NS_PowerStorage_SteamExhaust") },
		// fumée de cheminée (fabricant du jeu)
		{ TEXT("fumee"), TEXT("/Game/FactoryGame/VFX/Factory/Manufacturer/P_Manufacturer_Chimney_01.P_Manufacturer_Chimney_01") },
		// flamme (feu de l'épave de capsule du jeu)
		{ TEXT("flamme"), TEXT("/Game/FactoryGame/VFX/World/DropPod/P_FireBig_01.P_FireBig_01") },
		// brume froide (refroidissement du fracker du jeu) : glace du refroidisseur
		{ TEXT("brume_froide"), TEXT("/Game/FactoryGame/VFX/Factory/Fracker/NiagaraSystem/NS_FrackerCoolingSmoke.NS_FrackerCoolingSmoke") },
		// fumée de la grande cheminée de la raffinerie du jeu
		{ TEXT("fumee_torchere"), TEXT("/Game/FactoryGame/VFX/Factory/Oil_Refinery/P_OilRefinery_BigChimney.P_OilRefinery_BigChimney") },
		// arc électrique (électricité de l'accélérateur de particules du jeu) : faisceau entre User.BeamStartLocation et
		// User.BeamEndLocation, dans le repère de l'effet (valeurs du jeu par défaut : (0,0,-420) → (0,0,400)).
		// Dans la table, Axis = vecteur départ → arrivée (cm), pas une direction.
		{ TEXT("arc"), TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01") },
	};

	/** « En marche » pour les animations. Cheminée de dégazage : tant qu'elle relâche du gaz (débit moyen sur 2 s,
	 *  répliqué : continu, sans à-coups, aussi chez les autres joueurs) ; elle n'a pas de recette. Piège : alimenté. Autres : IsProducing. */
	bool IsMachineRunning(const AFGBuildableFactory* Machine)
	{
		if (const APFGasVent* Vent = Cast<APFGasVent>(Machine)) { return Vent->GetVentedPerMinute() > 0.01f; }
		// Piège magnétique : le cylindre tourne dès qu'il est alimenté (2026-12-16, tktoma), même vide.
		if (const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Machine)) { return Trap->IsTrapPowered(); }
		return Machine->IsProducing();
	}

	const FPFFxMachineDef* FindDef(const UClass* Class)
	{
		static TMap<FString, const FPFFxMachineDef*> ByClass;
		if (ByClass.IsEmpty())
		{
			for (const FPFFxMachineDef& Def : GPFMachineFx)
			{
				ByClass.Add(FString::Printf(TEXT("Build_%s_C"), Def.Name), &Def);
			}
		}
		for (const UClass* It = Class; It; It = It->GetSuperClass())
		{
			if (const FPFFxMachineDef* const* Found = ByClass.Find(It->GetName())) { return *Found; }
		}
		return nullptr;
	}

	const TCHAR* EffectPath(const TCHAR* Kind)
	{
		for (const FPFFxKind& K : GPFFxKinds)
		{
			if (FCString::Strcmp(K.Kind, Kind) == 0) { return K.Path; }
		}
		return nullptr;
	}
}

/** Pour accéder à AFGBuildableFactory::BeginPlay dans le hook. */
struct FPFFxFactoryHook : public AFGBuildableFactory
{
	static void Install()
	{
		AFGBuildableFactory* Sample = GetMutableDefault<AFGBuildableFactory>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFFxFactoryHook::BeginPlay, Sample,
			[](AFGBuildableFactory* Self)
			{
				UPFMachineFxComponent::AttachTo(Self);
			});
	}
};

UPFMachineFxComponent::UPFMachineFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UPFMachineFxComponent::InstallHooks()
{
	FPFFxFactoryHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : animations des machines installées (%d machines)"), (int32)UE_ARRAY_COUNT(GPFMachineFx));
}

void UPFMachineFxComponent::AttachTo(AFGBuildableFactory* Machine)
{
	if (!Machine || Machine->GetNetMode() == NM_DedicatedServer || !Machine->GetWorld() || !Machine->GetWorld()->IsGameWorld()) { return; }
	const FPFFxMachineDef* Def = FindDef(Machine->GetClass());
	if (!Def || Machine->FindComponentByClass<UPFMachineFxComponent>()) { return; }
	UPFMachineFxComponent* Fx = NewObject<UPFMachineFxComponent>(Machine, TEXT("PFAnimations"));
	Fx->Build(Machine, *Def);
	Fx->RegisterComponent();
}

void UPFMachineFxComponent::Build(AFGBuildableFactory* Machine, const FPFFxMachineDef& Def)
{
	Owner = Machine;
	USceneComponent* Root = Machine->GetRootComponent();
	if (!Root) { return; }

	// Hélices : maillage à part (origine = moyeu, axe = Z local), tourné autour de son Z.
	for (int32 i = 0; i < Def.NumRotors; ++i)
	{
		const FPFFxRotorDef& R = Def.Rotors[i];
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, R.Mesh, R.Mesh);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name);
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine, FName(R.Mesh));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetupAttachment(Root);
		Comp->SetRelativeLocationAndRotation(R.Location, FRotationMatrix::MakeFromZ(R.Axis).Rotator());
		Comp->RegisterComponent();
		Rotors.Add(Comp);
		RotorDegPerSec.Add(R.TurnsPerSecond * 360.f);
	}

	// Pistons : un maillage partagé, un composant par tige, déplacé le long de son axe dans TickComponent.
	for (int32 i = 0; i < Def.NumPistons; ++i)
	{
		const FPFFxPistonDef& P = Def.Pistons[i];
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, P.Mesh, P.Mesh);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			if (i == 0) { UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name); }
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine, *FString::Printf(TEXT("%s_%d"), P.Mesh, i));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetupAttachment(Root);
		Comp->SetRelativeLocationAndRotation(P.Location, FRotationMatrix::MakeFromZ(P.Axis).Rotator());
		Comp->RegisterComponent();
		Pistons.Add(Comp);
		PistonDefs.Add(P);
	}

	// Effets du jeu : créés éteints, allumés quand la machine produit.
	for (int32 i = 0; i < Def.NumEffects; ++i)
	{
		const FPFFxEffectDef& E = Def.Effects[i];
		const TCHAR* Path = EffectPath(E.Kind);
		UObject* Asset = Path ? LoadObject<UObject>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		const bool bArc = FCString::Strcmp(E.Kind, TEXT("arc")) == 0;
		// Arc : effet non tourné ni agrandi (ses points sont donnés dans son repère, qui suit celui du bâtiment).
		const FRotator Rot = bArc ? FRotator::ZeroRotator : FRotationMatrix::MakeFromZ(E.Axis).Rotator();
		const FVector Scale(bArc ? 1.f : E.Scale);
		UFXSystemComponent* Comp = nullptr;
		if (UNiagaraSystem* System = Cast<UNiagaraSystem>(Asset))
		{
			Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Root, NAME_None, E.Location, Rot, Scale,
				EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, false, false);
			if (UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Comp); Niagara && bArc)
			{
				Niagara->SetVariablePosition(TEXT("User.BeamStartLocation"), FVector::ZeroVector);
				Niagara->SetVariablePosition(TEXT("User.BeamEndLocation"), E.Axis);
				Niagara->SetVariableFloat(TEXT("User.SizeMin"), 2.f * E.Scale);   // jeu : 4 à 8 (faisceau de l'accélérateur)
				Niagara->SetVariableFloat(TEXT("User.SizeMax"), 4.f * E.Scale);
				Niagara->SetVariableLinearColor(TEXT("User.Color"), FLinearColor(0.35f, 0.6f, 1.f, 1.f));
				// L'anneau lumineux autour du tube de l'accélérateur (maillage SM_VFX_Torus_01) n'a rien à faire ici.
				Niagara->SetEmitterEnable(TEXT("Electric_Cylinder_Mesh"), false);
			}
		}
		else if (UParticleSystem* Particles = Cast<UParticleSystem>(Asset))
		{
			Comp = UGameplayStatics::SpawnEmitterAttached(Particles, Root, NAME_None, E.Location, Rot, Scale,
				EAttachLocation::KeepRelativeOffset, false, EPSCPoolMethod::None, false);
		}
		if (!Comp)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] effet introuvable : %s (%s)"), E.Kind, Path ? Path : TEXT("genre inconnu"));
			continue;
		}
		Comp->Deactivate();
		Effects.Add(Comp);
	}

	if (Rotors.IsEmpty() && Effects.IsEmpty() && Pistons.IsEmpty()) { SetComponentTickEnabled(false); }
}

void UPFMachineFxComponent::SetEffectsActive(bool bActive)
{
	if (bEffectsOn == bActive) { return; }
	bEffectsOn = bActive;
	for (UFXSystemComponent* Comp : Effects)
	{
		if (!Comp) { continue; }
		if (bActive) { Comp->Activate(true); }
		else { Comp->Deactivate(); }   // les particules déjà parties finissent leur vie
	}
}

void UPFMachineFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGBuildableFactory* Machine = Owner.Get();
	if (!Machine) { return; }

	const bool bRunning = IsMachineRunning(Machine);
	IdleTime = bRunning ? 0.f : IdleTime + DeltaTime;
	if (bRunning) { SetEffectsActive(true); }
	else if (IdleTime >= 1.f) { SetEffectsActive(false); }   // pas d'extinction sur un raté d'une image
	// Certains effets du jeu ne jouent qu'une fois (ex. NS_FrackerCoolingSmoke : « completed naturally » dans le log
	// du 2026-12-15 12:54, brume visible moins d'une seconde) : on les relance tant que la machine tourne.
	if (bEffectsOn)
	{
		for (UFXSystemComponent* Comp : Effects)
		{
			if (Comp && !Comp->IsActive()) { Comp->Activate(true); }
		}
	}

	if (Rotors.IsEmpty() && Pistons.IsEmpty()) { return; }
	// Comme le ventilateur du radiateur : vitesse selon le curseur (0 à 250 %), démarrage et arrêt progressifs.
	const float Target = bRunning ? FMath::Clamp(Machine->IsA<APFGasVent>() ? 1.f : Machine->GetCurrentPotential(), 0.1f, 2.5f) : 0.f;
	const float Rate = Target > Spin ? PFBalance::RadiatorFanSpinUp : PFBalance::RadiatorFanSpinDown;
	Spin += (Target - Spin) * FMath::Min(1.f, Rate * DeltaTime);
	if (Spin < 0.003f && Target <= 0.f) { Spin = 0.f; return; }
	// Pistons : course sinusoïdale, cadence selon le curseur ; ils s'arrêtent là où ils sont quand la machine s'arrête.
	PumpPhase = FMath::Fmod(PumpPhase + Spin * DeltaTime, 1000.f);
	for (int32 i = 0; i < Pistons.Num(); ++i)
	{
		if (UStaticMeshComponent* Comp = Pistons[i])
		{
			const FPFFxPistonDef& P = PistonDefs[i];
			const float Cycle = PumpPhase * P.StrokesPerSecond + P.Phase;
			const float Offset = P.Stroke * 0.5f * (1.f - FMath::Cos(2.f * PI * Cycle));
			Comp->SetRelativeLocation(P.Location + P.Axis.GetSafeNormal() * Offset);
		}
	}
	for (int32 i = 0; i < Rotors.Num(); ++i)
	{
		if (UStaticMeshComponent* Comp = Rotors[i])
		{
			Comp->AddLocalRotation(FRotator(0.f, RotorDegPerSec[i] * Spin * DeltaTime, 0.f));
		}
	}
}

void UPFMachineFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetEffectsActive(false);
	Super::EndPlay(EndPlayReason);
}
