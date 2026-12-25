#include "MachineEffects/PFMachineFx.h"
#include "MachineEffects/PFAnimBudget.h"
#include "Machines/PFLadders.h"
#include "MachineEffects/PFMachineSignals.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Content/PFContent.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturerVariablePower.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "FGPowerInfoComponent.h"
#include "Curves/CurveFloat.h"
#include "FGRecipe.h"
#include "UObject/UnrealType.h"
#include "Machines/PFBuildables.h"
#include "Space/PFSpaceBuildables.h"
#include "Machines/PFFusionReactor.h"
#include "Machines/PFDrillModule.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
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
		// même jet, allumé par le lanceur de la catapulte (22/12 : vapeur au pied de la tour pendant la montée de la capsule)
		{ TEXT("vapeur_tir"), TEXT("/Game/FactoryGame/VFX/Factory/PowerStorage/NiagaraSystem/NS_PowerStorage_SteamExhaust.NS_PowerStorage_SteamExhaust") },
		// fumée de cheminée (fabricant du jeu)
		{ TEXT("fumee"), TEXT("/Game/FactoryGame/VFX/Factory/Manufacturer/NS_Manufacturer_Chimney_01.NS_Manufacturer_Chimney_01") },
		// flamme (feu de l'épave de capsule du jeu)
		{ TEXT("flamme"), TEXT("/Game/FactoryGame/VFX/World/DropPod/NS_FireBig.NS_FireBig") },
		// brume froide (refroidissement du fracker du jeu) : glace du refroidisseur
		{ TEXT("brume_froide"), TEXT("/Game/FactoryGame/VFX/Factory/Fracker/NiagaraSystem/NS_FrackerCoolingSmoke.NS_FrackerCoolingSmoke") },
		// fumée de la grande cheminée de la raffinerie du jeu
		{ TEXT("fumee_torchere"), TEXT("/Game/FactoryGame/VFX/Factory/Oil_Refinery/P_OilRefinery_BigChimney.P_OilRefinery_BigChimney") },
		// arc électrique (électricité de l'accélérateur de particules du jeu) : faisceau entre User.BeamStartLocation et
		// User.BeamEndLocation, dans le repère de l'effet (valeurs du jeu par défaut : (0,0,-420) → (0,0,400)).
		// Dans la table, Axis = vecteur départ → arrivée (cm), pas une direction.
		{ TEXT("arc"), TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01") },
		// même arc, mais allumé dès que la machine est branchée et alimentée, même à l'arrêt (isolateurs de l'accumulateur)
		{ TEXT("arc_alim"), TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01") },
		// même arc, allumé par le lanceur pendant que la capsule monte dans le tube (isolateurs de la catapulte, 17/12)
		{ TEXT("arc_charge"), TEXT("/Game/FactoryGame/VFX/Factory/HadronCollider/NS_Hadron_Electricity_01.NS_Hadron_Electricity_01") },
	};

	bool IsArcKind(const TCHAR* Kind) { return FCString::Strncmp(Kind, TEXT("arc"), 3) == 0; }
	bool IsPoweredKind(const TCHAR* Kind) { return FCString::Strcmp(Kind, TEXT("arc_alim")) == 0; }
	bool IsChargeKind(const TCHAR* Kind) { return FCString::Strcmp(Kind, TEXT("arc_charge")) == 0 || FCString::Strcmp(Kind, TEXT("vapeur_tir")) == 0; }

	/** « Branchée » : reliée à un réseau qui a du courant (fusible non sauté). HasPower() est répliqué ; chez le serveur on
	 *  vérifie aussi la prise elle-même (leçon du piège magnétique : HasPower() seul ne suffit pas pour les machines du mod). */
	bool IsMachinePowered(const AFGBuildableFactory* Machine)
	{
		if (!Machine->HasPower()) { return false; }
		if (Machine->HasAuthority())
		{
			const UFGPowerInfoComponent* Info = Machine->GetPowerInfo();
			return Info && Info->IsConnected() && Info->HasPower();
		}
		return true;
	}

	float SmoothStep01(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }

	// Cardans et tiges de l'accumulateur (2026-12-16).
	constexpr float GyroMinShare = 0.15f;      // part de la vitesse max au creux du cycle
	constexpr float GyroRateDown = 6.f;        // ralentit vite après le pic
	constexpr float GyroRateUp = 1.2f;         // reprend de la vitesse doucement
	constexpr float GyroCruiseShare = 0.35f;   // à l'arrêt : vitesse de croisière jusqu'au tour entier
	constexpr float GyroCruiseMinDeg = 45.f;   //   (au moins 45°/s : 8 s au plus pour l'anneau lent)
	constexpr float GyroBrakeTime = 2.5f;      // freinage : de la vitesse max à 0 en 2,5 s au plus fort
	constexpr float ArmTransition = 3.f;       // secondes pour lever ou poser les tiges
	constexpr float ArmIdleDelay = 1.f;        // pas de mouvement sur un raté de production d'une seconde
	constexpr float ChaseGlowMax = 2.f;        // « Intensite » de M_PFEffetCable à la tête de la vague (câble surchargé : 0,7)

	/** « En marche » pour les animations. Cheminée de dégazage : tant qu'elle relâche du gaz (débit moyen sur 2 s,
	 *  répliqué : continu, sans à-coups, aussi chez les autres joueurs) ; elle n'a pas de recette. Piège : alimenté. Autres : IsProducing. */
	bool IsMachineRunning(const AFGBuildableFactory* Machine)
	{
		if (const APFGasVent* Vent = Cast<APFGasVent>(Machine)) { return Vent->GetVentedPerMinute() > 0.01f; }
		// Piège magnétique : le cylindre tourne dès qu'il est alimenté (2026-12-16, tktoma), même vide.
		if (const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Machine)) { return Trap->IsTrapPowered(); }
		// Modules de foreuse et d'extracteur (22/12) : tamis, laser et pompes bougent quand la machine à laquelle ils sont fixés tourne.
		if (const APFDrillModule* Module = Cast<APFDrillModule>(Machine)) { return Module->GetLinkedMiner() && Module->IsMinerProducing(); }
		// Gare et quais Mk2 (23/12) : volants, turbines et cardans tournent dès qu'il y a du courant.
		if (Machine->IsA<AFGBuildableTrainPlatform>()) { return Machine->HasPower(); }
		return Machine->IsProducing();
	}

	/** Quai Mk2 : un train est à quai et le chargement est en route (répliqué). */
	bool IsPlatformWorking(const AFGBuildableFactory* Machine)
	{
		const AFGBuildableTrainPlatform* Platform = Cast<AFGBuildableTrainPlatform>(Machine);
		if (!Platform) { return false; }
		const ETrainPlatformDockingStatus Status = Platform->GetDockingStatus();
		return Status == ETrainPlatformDockingStatus::ETPDS_Loading || Status == ETrainPlatformDockingStatus::ETPDS_Unloading
			|| Status == ETrainPlatformDockingStatus::ETPDS_WaitingForTransfer;
	}

	/** Éclairs : toujours en marche, sauf sur les quais Mk2 (seulement pendant un chargement). */
	bool WantsEffects(const AFGBuildableFactory* Machine)
	{
		return !Machine->IsA<AFGBuildableTrainPlatformCargo>() || IsPlatformWorking(Machine);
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
		// Avant : le jeu prépare l'emplacement de Somersloops et les cases de fluide dans son BeginPlay.
		SUBSCRIBE_METHOD_VIRTUAL(FPFFxFactoryHook::BeginPlay, Sample, [](auto& Scope, AFGBuildableFactory* Self) { PFData::ApplyPlacedMachineSettings(Self); });
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFFxFactoryHook::BeginPlay, Sample,
			[](AFGBuildableFactory* Self)
			{
				PFAllowDaisyChaining(Self);                   // câbles de machine à machine (23/12), aussi sur un serveur dédié
				PFSetupLadders(Self);                         // échelles (25/12), aussi sur un serveur dédié
				UPFMachineFxComponent::AttachTo(Self);
				UPFMachineSoundComponent::AttachTo(Self);     // sons du mod (23/12), après les animations qu'ils suivent
				UPFMachineSignalsComponent::AttachTo(Self);   // voyant d'état et sons (22/12)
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

bool UPFMachineFxComponent::IsRunning(const AFGBuildableFactory* Machine) { return Machine && IsMachineRunning(Machine); }

float UPFMachineFxComponent::GetGyroShare(int32 Index) const
{
	if (!GyroDefs.IsValidIndex(Index) || !GyroSpeed.IsValidIndex(Index)) { return 0.f; }
	return FMath::Clamp(GyroSpeed[Index] / FMath::Max(FMath::Abs(GyroDefs[Index].TurnsPerSecond) * 360.f, 1.f), 0.f, 1.f);
}

bool UPFMachineFxComponent::GetCapsuleLocation(FVector& OutLocation) const
{
	if (!Ball) { return false; }
	OutLocation = Ball->GetComponentLocation();
	return true;
}

bool UPFMachineFxComponent::GetPistonLocation(int32 Index, FVector& OutLocation) const
{
	if (!Pistons.IsValidIndex(Index) || !Pistons[Index]) { return false; }
	OutLocation = Pistons[Index]->GetComponentLocation();
	return true;
}

UFXSystemComponent* UPFMachineFxComponent::SpawnEffect(USceneComponent* Root, const FPFFxEffectDef& E)
{
	const TCHAR* Path = EffectPath(E.Kind);
	UObject* Asset = Path ? LoadObject<UObject>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	const bool bArc = IsArcKind(E.Kind);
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
		return nullptr;
	}
	Comp->Deactivate();
	return Comp;
}

void UPFMachineFxComponent::Build(AFGBuildableFactory* Machine, const FPFFxMachineDef& Def)
{
	Owner = Machine;
	// Rayons et flamme : ils partent après le son de charge (23/12, sons validés par tktoma).
	const FString DefName(Def.Name);
	if (DefName == TEXT("ForeuseLaser") || DefName == TEXT("ExtracteurLaser")) { EffectDelay = 1.2f; }
	else if (DefName == TEXT("Cheminee")) { EffectDelay = 0.75f; }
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
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine,
			// nom unique : un même maillage peut être posé plusieurs fois (21/12 : 12 centrifugeuses de la machine de tri)
			*FString::Printf(TEXT("%s_%d"), R.Mesh, i));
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
		UFXSystemComponent* Comp = SpawnEffect(Root, E);
		if (!Comp) { continue; }
		if (IsPoweredKind(E.Kind)) { PoweredEffects.Add(Comp); }
		else if (IsChargeKind(E.Kind)) { ChargeEffects.Add(Comp); }
		else { Effects.Add(Comp); }
	}

	// Cardans : maillage à part (origine = centre), accroché à son porteur ; au repos (angle 0) exactement à sa place du modèle.
	for (int32 i = 0; i < Def.NumGyros; ++i)
	{
		const FPFFxGyroDef& G = Def.Gyros[i];
		GyroDefs.Add(G);
		GyroAngle.Add(0.f);
		GyroSpeed.Add(0.f);
		GyroRemain.Add(-1.f);
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, G.Mesh, G.Mesh);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name);
			Gyros.Add(nullptr);
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine, FName(G.Mesh));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UStaticMeshComponent* Carrier = Gyros.IsValidIndex(G.Parent) ? Gyros[G.Parent].Get() : nullptr;
		if (Carrier)
		{
			Comp->SetupAttachment(Carrier);
			Comp->SetRelativeLocationAndRotation(G.Location - GyroDefs[G.Parent].Location, FQuat::Identity);
		}
		else
		{
			Comp->SetupAttachment(Root);
			Comp->SetRelativeLocationAndRotation(G.Location, FQuat::Identity);
		}
		Comp->RegisterComponent();
		Gyros.Add(Comp);
	}
	if (Def.NumGyros > 0)
	{
		// Courbe de puissance de la machine (accélérateur de particules du jeu : HadronColliderPowerConsumptionCurve) :
		// la vitesse des cardans suit la puissance demandée au fil du cycle. Propriété protégée : lue par réflexion.
		if (const AFGBuildableManufacturerVariablePower* Variable = Cast<AFGBuildableManufacturerVariablePower>(Machine))
		{
			if (const FObjectProperty* Prop = FindFProperty<FObjectProperty>(AFGBuildableManufacturerVariablePower::StaticClass(), TEXT("mPowerConsumptionCurve")))
			{
				PowerCurve = Cast<UCurveFloat>(Prop->GetObjectPropertyValue_InContainer(Variable));
			}
		}
		if (PowerCurve)
		{
			PowerCurve->FloatCurve.GetValueRange(CurveMin, CurveMax);
			if (CurveMax - CurveMin < KINDA_SMALL_NUMBER) { PowerCurve = nullptr; }
		}
	}

	// Tiges : fourreau accroché au bâtiment (charnière), coulisse accrochée au fourreau (glisse le long de son X).
	for (int32 i = 0; i < Def.NumArms; ++i)
	{
		const FPFFxArmDef& A = Def.Arms[i];
		auto LoadMesh = [&](const TCHAR* Name) -> UStaticMesh*
		{
			const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, Name, Name);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Mesh && i == 0) { UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name); }
			return Mesh;
		};
		UStaticMesh* SleeveMesh = LoadMesh(A.SleeveMesh);
		UStaticMesh* SliderMesh = LoadMesh(A.SliderMesh);
		if (!SleeveMesh || !SliderMesh) { continue; }
		UStaticMeshComponent* Sleeve = NewObject<UStaticMeshComponent>(Machine, *FString::Printf(TEXT("%s_%d"), A.SleeveMesh, i));
		Sleeve->SetMobility(EComponentMobility::Movable);
		Sleeve->SetStaticMesh(SleeveMesh);
		Sleeve->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sleeve->SetupAttachment(Root);
		Sleeve->SetRelativeLocationAndRotation(A.Location, FRotationMatrix::MakeFromX(A.RestDir).Rotator());
		Sleeve->RegisterComponent();
		UStaticMeshComponent* Slider = NewObject<UStaticMeshComponent>(Machine, *FString::Printf(TEXT("%s_%d"), A.SliderMesh, i));
		Slider->SetMobility(EComponentMobility::Movable);
		Slider->SetStaticMesh(SliderMesh);
		Slider->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slider->SetupAttachment(Sleeve);
		Slider->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Slider->RegisterComponent();
		ArmSleeves.Add(Sleeve);
		ArmSliders.Add(Slider);
		ArmDefs.Add(A);
	}
	AppliedArmPos = 0.f;

	// Lanceur de la catapulte : capsule (et son parachute), voyants des anneaux, lames de l'iris de la bouche.
	if (Def.Launcher)
	{
		LauncherDef = Def.Launcher;
		const FPFFxLauncherDef& L = *Def.Launcher;
		auto LoadMesh = [&](const TCHAR* Name) -> UStaticMesh*
		{
			const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, Name, Name);
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Mesh) { UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name); }
			return Mesh;
		};
		auto MakeComp = [&](UStaticMesh* Mesh, const FString& CompName, USceneComponent* Parent, const FVector& Location, const FRotator& Rotation) -> UStaticMeshComponent*
		{
			if (!Mesh) { return nullptr; }
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine, *CompName);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetStaticMesh(Mesh);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetupAttachment(Parent);
			Comp->SetRelativeLocationAndRotation(Location, Rotation);
			Comp->RegisterComponent();
			return Comp;
		};
		Ball = MakeComp(LoadMesh(L.BallMesh), TEXT("PFLaunchBall"), Root, L.Breech, FRotator::ZeroRotator);
		if (Ball)
		{
			Chute = MakeComp(LoadMesh(L.ChuteMesh), TEXT("PFLaunchChute"), Ball, FVector::ZeroVector, FRotator::ZeroRotator);
			if (Chute) { Chute->SetVisibility(false); }
		}
		UStaticMesh* LightMesh = LoadMesh(L.LightMesh);
		for (int32 i = 0; i < L.NumLights; ++i)
		{
			UStaticMeshComponent* Comp = MakeComp(LightMesh, FString::Printf(TEXT("PFLaunchLight_%d"), i), Root, L.Lights[i].Location, FRotator(0.f, L.Lights[i].Yaw, 0.f));
			if (Comp) { Comp->SetVisibility(false); Comp->SetCastShadow(false); }
			LaunchLights.Add(Comp);
			LightOn.Add(false);
		}
		UStaticMesh* BladeMesh = LoadMesh(L.BladeMesh);
		for (int32 i = 0; i < L.NumBlades; ++i)
		{
			IrisBlades.Add(MakeComp(BladeMesh, FString::Printf(TEXT("PFLaunchBlade_%d"), i), Root, L.Blades[i].Location, FRotator(0.f, L.Blades[i].Yaw, 0.f)));
		}
		AppliedIris = 0.f;
	}

	// Petites pièces : plus dessinées de très loin (25/12). Pas la capsule de la catapulte ni les lumières, visibles de loin.
	for (const auto& Piece : Rotors) { FPFAnimBudget::LimitDrawDistance(Piece); }
	for (const auto& Piece : Pistons) { FPFAnimBudget::LimitDrawDistance(Piece); }
	for (const auto& Piece : Gyros) { FPFAnimBudget::LimitDrawDistance(Piece); }
	for (const auto& Piece : ArmSleeves) { FPFAnimBudget::LimitDrawDistance(Piece); }
	for (const auto& Piece : ArmSliders) { FPFAnimBudget::LimitDrawDistance(Piece); }
	for (const auto& Piece : IrisBlades) { FPFAnimBudget::LimitDrawDistance(Piece); }

	// Chenillard (centrale à fusion, 17/12) : lumières à part, éteintes au départ. Le matériau lumineux du mod (M_PFEffetCable,
	// additif : « Couleur », « Intensite ») donne la couleur et le fondu ; s'il manque, on allume / éteint le maillage tel quel.
	if (Def.Chase)
	{
		ChaseDef = Def.Chase;
		static UMaterialInterface* Glow = nullptr;
		static bool bGlowTried = false;
		if (!bGlowTried)
		{
			bGlowTried = true;
			Glow = LoadObject<UMaterialInterface>(nullptr, PFBalance::CableEffectMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Glow) { Glow->AddToRoot(); }
			else { UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] M_PFEffetCable absent : chenillard sans couleur (allumé / éteint)")); }
		}
		TMap<FString, UStaticMesh*> ChaseMeshes;
		for (int32 i = 0; i < Def.Chase->NumLights; ++i)
		{
			const FPFFxChaseLightDef& C = Def.Chase->Lights[i];
			UStaticMesh* Mesh = nullptr;
			if (UStaticMesh** Found = ChaseMeshes.Find(C.Mesh)) { Mesh = *Found; }
			else
			{
				const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s/mesh/%s.%s"), Def.Name, C.Mesh, C.Mesh);
				Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh) { UE_LOG(LogProjetFusion, Warning, TEXT("[Animations] maillage absent : %s (à importer depuis Modeles3D/Machines/%s/anim/)"), *Path, Def.Name); }
				ChaseMeshes.Add(C.Mesh, Mesh);
			}
			UStaticMeshComponent* Comp = nullptr;
			UMaterialInstanceDynamic* MID = nullptr;
			if (Mesh)
			{
				Comp = NewObject<UStaticMeshComponent>(Machine, *FString::Printf(TEXT("PFChase_%d"), i));
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetStaticMesh(Mesh);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Comp->SetCastShadow(false);
				Comp->SetupAttachment(Root);
				Comp->SetRelativeLocationAndRotation(C.Location, FRotator(0.f, C.Yaw, 0.f));
				Comp->SetVisibility(false);
				Comp->RegisterComponent();
				if (Glow)
				{
					MID = UMaterialInstanceDynamic::Create(Glow, Comp);
					MID->SetVectorParameterValue(TEXT("Couleur"), C.Color);
					MID->SetScalarParameterValue(TEXT("Intensite"), 0.f);
					for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot) { Comp->SetMaterial(Slot, MID); }
				}
			}
			ChaseLights.Add(Comp);
			ChaseMaterials.Add(MID);
			ChaseLevel.Add(0.f);
		}
	}

	if (Rotors.IsEmpty() && Effects.IsEmpty() && Pistons.IsEmpty() && PoweredEffects.IsEmpty() && GyroDefs.IsEmpty() && ArmDefs.IsEmpty() && !LauncherDef && !ChaseDef)
	{
		SetComponentTickEnabled(false);
	}
}

void UPFMachineFxComponent::TickChase(bool bRunning, float DeltaTime)
{
	// La vague tourne tant que la machine produit ; chaque lumière s'allume au passage de la tête puis s'éteint le long de la
	// traîne, au-dessus d'une lueur de fond. À l'arrêt tout s'éteint en fondu (1 s de délai : pas de clignotement sur un raté).
	const FPFFxChaseDef& D = *ChaseDef;
	ChaseIdle = bRunning ? 0.f : ChaseIdle + DeltaTime;
	// Centrale à fusion (22/12) : pendant l'allumage du plasma, les lumières s'allument une par une avec la progression (60 s).
	float Ignition = -1.f;
	if (!bRunning)
	{
		if (const APFFusionReactor* Reactor = Cast<APFFusionReactor>(Owner.Get()))
		{
			const float Progress = Reactor->GetIgnitionProgress();
			if (Reactor->AreMagnetsEnergized() && Progress > 0.f && Progress < 1.f) { Ignition = Progress; }
		}
	}
	const bool bOn = ChaseIdle < 1.f || Ignition >= 0.f;
	if (!bOn && ChaseLevel.Num() > 0)
	{
		bool bAllOff = true;
		for (float Level : ChaseLevel) { if (Level > 0.f) { bAllOff = false; break; } }
		if (bAllOff) { return; }
	}
	ChaseHead = FMath::Fmod(ChaseHead + D.TurnsPerSecond * 360.f * DeltaTime, 360.f);
	const float Tail = FMath::Max(D.TailDeg, 1.f);
	for (int32 i = 0; i < ChaseLights.Num(); ++i)
	{
		const FPFFxChaseLightDef& C = D.Lights[i];
		float Target = 0.f;
		if (bOn)
		{
			float Behind = FMath::Fmod(ChaseHead - C.Angle, 360.f);
			if (Behind < 0.f) { Behind += 360.f; }
			const float Wave = Behind < Tail ? FMath::Pow(1.f - Behind / Tail, 1.6f) : 0.f;
			Target = FMath::Max(C.Base, Wave);
			if (Ignition >= 0.f) { Target = static_cast<float>(i + 1) <= Ignition * D.NumLights ? 0.55f : 0.f; }
		}
		float& Level = ChaseLevel[i];
		const float Rate = Target > Level ? 12.f : 3.f;                    // s'allume vite, s'éteint doucement
		Level += (Target - Level) * FMath::Min(1.f, Rate * DeltaTime);
		if (!bOn && Level < 0.01f) { Level = 0.f; }
		UStaticMeshComponent* Comp = ChaseLights[i];
		if (!Comp) { continue; }
		if (UMaterialInstanceDynamic* MID = ChaseMaterials[i])
		{
			Comp->SetVisibility(Level > 0.f);
			MID->SetScalarParameterValue(TEXT("Intensite"), Level * ChaseGlowMax);
		}
		else
		{
			Comp->SetVisibility(Level > 0.5f);
		}
	}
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

void UPFMachineFxComponent::SetPoweredEffectsActive(bool bActive)
{
	if (bPoweredOn == bActive) { return; }
	bPoweredOn = bActive;
	for (UFXSystemComponent* Comp : PoweredEffects)
	{
		if (!Comp) { continue; }
		if (bActive) { Comp->Activate(true); }
		else { Comp->Deactivate(); }
	}
}

float UPFMachineFxComponent::UpdateProgress(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime)
{
	// Valeur réelle quand elle bouge (serveur, ou client avec l'interface ouverte) ; sinon on avance au rythme du cycle.
	const float Real = Machine->GetProductionProgress();
	if (!FMath::IsNearlyEqual(Real, LastRealProgress, 1.e-5f))
	{
		LastRealProgress = Real;
		LocalProgress = FMath::Clamp(Real, 0.f, 1.f);
	}
	else if (bRunning)
	{
		const float Cycle = Machine->GetProductionCycleTime();
		if (Cycle > 0.05f) { LocalProgress = FMath::Fmod(LocalProgress + DeltaTime / Cycle, 1.f); }
	}
	return LocalProgress;
}

void UPFMachineFxComponent::ApplyArms()
{
	if (FMath::IsNearlyEqual(AppliedArmPos, ArmPos, 1.e-4f)) { return; }
	AppliedArmPos = ArmPos;
	// 1re moitié : la coulisse rentre (le globe quitte la boule) ; 2e moitié : le fourreau se redresse dans son plan vertical.
	const float In = SmoothStep01(2.f * ArmPos);
	const float Up = SmoothStep01(2.f * ArmPos - 1.f);
	for (int32 i = 0; i < ArmDefs.Num(); ++i)
	{
		const FPFFxArmDef& A = ArmDefs[i];
		const FVector Rest = A.RestDir.GetSafeNormal();
		FVector Flat(Rest.X, Rest.Y, 0.f);
		if (!Flat.Normalize()) { Flat = FVector::XAxisVector; }
		const float E0 = FMath::Asin(FMath::Clamp(Rest.Z, -1.f, 1.f));
		const float E = E0 + (FMath::DegreesToRadians(A.RaisedDeg) - E0) * Up;
		const FVector Dir = Flat * FMath::Cos(E) + FVector::UpVector * FMath::Sin(E);
		if (UStaticMeshComponent* Sleeve = ArmSleeves[i]) { Sleeve->SetRelativeRotation(FRotationMatrix::MakeFromX(Dir).Rotator()); }
		if (UStaticMeshComponent* Slider = ArmSliders[i]) { Slider->SetRelativeLocation(FVector(-A.Retract * In, 0.f, 0.f)); }
	}
}

void UPFMachineFxComponent::TickGyrosAndArms(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime)
{
	// Démarrage : les tiges se relèvent (3 s), puis le cardan tourne. Arrêt : le cardan finit son tour et s'arrête à sa
	// position de repos, puis les tiges se reposent sur la boule. Une reprise pendant l'arrêt repart d'où on en est.
	const bool bWantUp = bRunning || IdleTime < ArmIdleDelay;
	const bool bSpin = bRunning && (ArmDefs.IsEmpty() || ArmPos >= 1.f);

	if (!GyroDefs.IsEmpty())
	{
		float Share = 0.f;
		if (bSpin)
		{
			const float Progress = UpdateProgress(Machine, bRunning, DeltaTime);
			const float F = PowerCurve ? FMath::Clamp((PowerCurve->GetFloatValue(Progress) - CurveMin) / (CurveMax - CurveMin), 0.f, 1.f) : Progress;
			Share = GyroMinShare + (1.f - GyroMinShare) * F;
			// Train Mk2 : pas de cycle de production. Gare : vitesse constante ; quai : au ralenti, plein régime pendant un chargement.
			if (Machine->IsA<AFGBuildableTrainPlatform>()) { Share = !Machine->IsA<AFGBuildableTrainPlatformCargo>() || IsPlatformWorking(Machine) ? 1.f : 0.3f; }
		}
		else
		{
			UpdateProgress(Machine, bRunning, DeltaTime);
		}
		bool bAllRest = true;
		for (int32 i = 0; i < GyroDefs.Num(); ++i)
		{
			const float MaxDeg = FMath::Abs(GyroDefs[i].TurnsPerSecond) * 360.f;
			float& Angle = GyroAngle[i];
			float& Speed = GyroSpeed[i];
			float& Remain = GyroRemain[i];
			const float Before = Angle;
			if (bSpin)
			{
				Remain = -1.f;
				const float Target = MaxDeg * Share;
				const float Rate = Target < Speed ? GyroRateDown : GyroRateUp;
				Speed += (Target - Speed) * FMath::Min(1.f, Rate * DeltaTime);
				Angle = FMath::Fmod(Angle + Speed * DeltaTime, 360.f);
			}
			else if (Speed > 0.f || Angle > 0.f)
			{
				// Freinage jusqu'au prochain tour entier : croisière douce, puis décélération constante pour s'arrêter pile.
				const float Brake = FMath::Max(MaxDeg / GyroBrakeTime, 1.f);
				if (Remain < 0.f)
				{
					Remain = 360.f - Angle;
					while (Remain < Speed * Speed / (2.f * Brake)) { Remain += 360.f; }
				}
				const float Cruise = FMath::Max(MaxDeg * GyroCruiseShare, GyroCruiseMinDeg);
				Speed += (Cruise - Speed) * FMath::Min(1.f, 1.5f * DeltaTime);
				Speed = FMath::Min(Speed, FMath::Sqrt(2.f * Brake * Remain));
				const float Step = FMath::Min(FMath::Max(Speed, 2.f) * DeltaTime, Remain);
				Remain -= Step;
				Angle = FMath::Fmod(Angle + Step, 360.f);
				if (Remain <= 0.05f) { Angle = 0.f; Speed = 0.f; Remain = -1.f; }
			}
			if (Angle > 0.f || Speed > 0.f) { bAllRest = false; }
			UStaticMeshComponent* Comp = Gyros[i];
			if (Comp && Angle != Before)
			{
				Comp->SetRelativeRotation(FQuat(GyroDefs[i].Axis.GetSafeNormal(), FMath::DegreesToRadians(Angle)));
			}
		}
		bGyrosAtRest = bAllRest;
	}

	if (!ArmDefs.IsEmpty())
	{
		const float Target = bWantUp ? 1.f : (bGyrosAtRest ? 0.f : ArmPos);
		ArmPos = FMath::FInterpConstantTo(ArmPos, Target, DeltaTime, 1.f / ArmTransition);
		ApplyArms();
	}
}

void UPFMachineFxComponent::SetChargeEffectsActive(bool bActive)
{
	if (bChargeOn == bActive) { return; }
	bChargeOn = bActive;
	for (UFXSystemComponent* Comp : ChargeEffects)
	{
		if (!Comp) { continue; }
		if (bActive) { Comp->Activate(true); }
		else { Comp->Deactivate(); }
	}
}

void UPFMachineFxComponent::TickLauncher(const AFGBuildableFactory* Machine, bool bRunning, float DeltaTime)
{
	// Catapulte orbitale (17/12, demande de tktoma) : tout se déduit de la recette et de l'avancement du cycle, aussi chez
	// les autres joueurs (avancement estimé entre deux mises à jour par UpdateProgress).
	//  - montée : la capsule monte dans le tube en accélérant, les voyants des anneaux s'allument à sa hauteur et
	//    s'éteignent derrière elle, arcs sur les isolateurs ; l'iris de la bouche s'ouvre juste avant la sortie ;
	//  - éjection : elle file vers le ciel (800 m) et disparaît ; les voyants flashent ; l'iris se referme ;
	//  - mission (la recette rend quelque chose) : à la fin du cycle elle revient sous parachute (de 300 m), se pose dans la
	//    bouche et redescend au fond du tube. Lancement simple de capsule : elle ne revient pas (elle tombe ailleurs).
	const FPFFxLauncherDef& L = *LauncherDef;
	LauncherClock += DeltaTime;
	StoppedTime = bRunning ? 0.f : StoppedTime + DeltaTime;

	const AFGBuildableManufacturer* Manufacturer = Cast<AFGBuildableManufacturer>(Machine);
	TSubclassOf<UFGRecipe> Recipe;
	if (Manufacturer) { Recipe = Manufacturer->GetCurrentRecipe(); }
	const bool bHasRecipe = Recipe.Get() != nullptr;
	const float Progress = UpdateProgress(Machine, bRunning, DeltaTime);
	const float Cycle = FMath::Max(Machine->GetProductionCycleTime(), 1.f);
	const bool bReturn = bHasRecipe && UFGRecipe::GetProducts(Recipe).Num() > 0;
	const float T = Progress * Cycle;

	const APFOrbitalCatapult::FFlightPlan Plan = APFOrbitalCatapult::PlanFlight(Cycle, bReturn);
	const float TLaunch = Plan.Launch, TDescent = Plan.Descent, TSlide = Plan.Slide, TReturn = Plan.Return;
	const float TFlight = FMath::Clamp(TReturn - TLaunch, 0.5f, 4.f);
	const float TRise = FMath::Min(TLaunch, 45.f);      // montée dans le tube, juste avant le tir (lancement de 10 min : elle attend au fond d'abord)
	const float Land = L.MouthZ + 120.f;      // capsule juste au-dessus de la bouche quand le parachute retombe

	FVector BallPos = L.Breech;
	bool bBallVisible = bHasRecipe;
	float Iris = 0.f, ChuteScale = 0.f;
	int32 Mode = 0;                           // voyants : 0 éteints, 1 autour de la capsule, 2 flash, 3 balise en haut
	bool bCharge = false;
	if (!bHasRecipe)
	{
		// pas de recette : rien à lancer, capsule cachée
	}
	else if (T < TLaunch)
	{
		const float U = FMath::Max(0.f, (T - (TLaunch - TRise)) / TRise);
		BallPos.Z = L.Breech.Z + (L.MouthZ - L.Breech.Z) * U * U;
		Mode = 1;
		bCharge = U > 0.f;
		Iris = SmoothStep01((U - 0.86f) / 0.1f);
	}
	else if (T < TLaunch + TFlight)
	{
		const float V = (T - TLaunch) / TFlight;
		BallPos.Z = L.MouthZ + (L.FlightZ - L.MouthZ) * FMath::Pow(V, 1.3f);
		Iris = 1.f;
		Mode = V < 0.35f ? 2 : 0;
	}
	else if (!bReturn || T < TReturn)
	{
		bBallVisible = false;
		Iris = 1.f - SmoothStep01((T - TLaunch - TFlight) / 3.f);
		if (bReturn)
		{
			Iris = FMath::Max(Iris, SmoothStep01((T - (TReturn - 4.f)) / 4.f));
			Mode = 3;
		}
	}
	else if (T < TReturn + TDescent)
	{
		const float W = (T - TReturn) / TDescent;
		BallPos.Z = L.ChuteZ + (Land - L.ChuteZ) * (1.f - FMath::Square(1.f - W));
		const float Sway = 180.f * (1.f - W);
		BallPos.X += Sway * FMath::Sin(0.9f * LauncherClock);
		BallPos.Y += 0.6f * Sway * FMath::Sin(1.3f * LauncherClock + 1.f);
		ChuteScale = W < 0.85f ? 1.f : FMath::Lerp(1.f, 0.05f, (W - 0.85f) / 0.15f);
		Iris = 1.f;
		Mode = 3;
	}
	else
	{
		const float S = TSlide > 0.f ? FMath::Clamp((T - TReturn - TDescent) / TSlide, 0.f, 1.f) : 1.f;
		BallPos.Z = Land + (L.Breech.Z - Land) * SmoothStep01(S);
		Iris = 1.f - SmoothStep01((S - 0.1f) / 0.3f);
		Mode = 1;
	}
	if (!bRunning && StoppedTime > 1.f)
	{
		// machine arrêtée (courant, entrées, pause) : rien ne reste suspendu en l'air
		bCharge = false;
		Mode = 0;
		if (BallPos.Z > L.MouthZ + 150.f) { bBallVisible = false; Iris = 0.f; }
	}

	// Pour les sons : où en est le tir.
	LaunchState.Phase = !bHasRecipe || T < TLaunch - TRise ? EPFLaunchPhase::None
		: T < TLaunch ? EPFLaunchPhase::Rise
		: T < TLaunch + TFlight ? EPFLaunchPhase::Flight
		: (!bReturn || T < TReturn) ? EPFLaunchPhase::Away
		: T < TReturn + TDescent ? EPFLaunchPhase::Descent : EPFLaunchPhase::Slide;
	LaunchState.Share = LaunchState.Phase == EPFLaunchPhase::Rise ? (T - (TLaunch - TRise)) / TRise : 0.f;
	LaunchState.RiseTime = TRise;
	LaunchState.CapsuleZ = static_cast<float>(BallPos.Z);
	LaunchState.TimeToReturn = bReturn ? TReturn - T : 0.f;

	if (Ball)
	{
		Ball->SetVisibility(bBallVisible);
		if (bBallVisible) { Ball->SetRelativeLocationAndRotation(BallPos, FRotator(0.f, FMath::Fmod(LauncherClock * 20.f, 360.f), 0.f)); }
	}
	if (Chute)
	{
		const bool bShow = bBallVisible && ChuteScale > 0.f;
		Chute->SetVisibility(bShow);
		if (bShow) { Chute->SetRelativeScale3D(FVector(ChuteScale)); }
	}
	if (!FMath::IsNearlyEqual(Iris, AppliedIris, 1.e-3f))
	{
		AppliedIris = Iris;
		for (int32 i = 0; i < IrisBlades.Num(); ++i)
		{
			if (UStaticMeshComponent* Blade = IrisBlades[i])
			{
				Blade->SetRelativeRotation(FRotator(0.f, L.Blades[i].Yaw + L.Blades[i].OpenYaw * Iris, 0.f));
			}
		}
	}
	const int32 PerLevel = FMath::Max(1, L.LightsPerLevel);
	const int32 TopLevel = L.NumLights / PerLevel - 1;
	for (int32 i = 0; i < LaunchLights.Num(); ++i)
	{
		const float Z = L.Lights[i].Location.Z;
		bool bOn = false;
		switch (Mode)
		{
		case 1: bOn = Z <= BallPos.Z + 150.f && Z >= BallPos.Z - 420.f; break;
		case 2: bOn = FMath::Fmod(LauncherClock, 0.3f) < 0.18f; break;
		case 3: bOn = i / PerLevel == TopLevel && FMath::Fmod(LauncherClock, 1.2f) < 0.25f; break;
		default: break;
		}
		if (bOn != LightOn[i])
		{
			LightOn[i] = bOn;
			if (UStaticMeshComponent* Light = LaunchLights[i]) { Light->SetVisibility(bOn); }
		}
	}
	SetChargeEffectsActive(bCharge && bRunning);
	if (bChargeOn)
	{
		for (UFXSystemComponent* Comp : ChargeEffects)
		{
			if (Comp && !Comp->IsActive()) { Comp->Activate(true); }
		}
	}
}

void UPFMachineFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGBuildableFactory* Machine = Owner.Get();
	if (!Machine) { return; }

	// Loin ou hors champ : quelques mises à jour par seconde au lieu d'une par image. Sauf la catapulte, dont la capsule se voit de loin.
	BudgetTimer -= DeltaTime;
	if (BudgetTimer <= 0.f)
	{
		BudgetTimer = FPFAnimBudget::CheckPeriod;
		SetComponentTickInterval(LauncherDef ? 0.f : FPFAnimBudget::GetInterval(Machine));
	}

	const bool bRunning = IsMachineRunning(Machine);
	IdleTime = bRunning ? 0.f : IdleTime + DeltaTime;
	EffectClock = bRunning || IdleTime < 1.f ? EffectClock + DeltaTime : 0.f;
	if (bRunning && !WantsEffects(Machine)) { SetEffectsActive(false); }
	else if (bRunning) { if (EffectClock >= EffectDelay) { SetEffectsActive(true); } }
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

	// Arcs des isolateurs : dès que la machine est branchée (½ s de délai à l'extinction, pas de clignotement).
	if (!PoweredEffects.IsEmpty())
	{
		const bool bPowered = IsMachinePowered(Machine);
		UnpoweredTime = bPowered ? 0.f : UnpoweredTime + DeltaTime;
		if (bPowered) { SetPoweredEffectsActive(true); }
		else if (UnpoweredTime >= 0.5f) { SetPoweredEffectsActive(false); }
		if (bPoweredOn)
		{
			for (UFXSystemComponent* Comp : PoweredEffects)
			{
				if (Comp && !Comp->IsActive()) { Comp->Activate(true); }
			}
		}
	}

	if (bTrackProgress && GyroDefs.IsEmpty() && !LauncherDef) { UpdateProgress(Machine, bRunning, DeltaTime); }
	if (!GyroDefs.IsEmpty() || !ArmDefs.IsEmpty()) { TickGyrosAndArms(Machine, bRunning, DeltaTime); }
	if (LauncherDef) { TickLauncher(Machine, bRunning, DeltaTime); }
	if (ChaseDef) { TickChase(bRunning, DeltaTime); }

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
	SetPoweredEffectsActive(false);
	SetChargeEffectsActive(false);
	Super::EndPlay(EndPlayReason);
}
