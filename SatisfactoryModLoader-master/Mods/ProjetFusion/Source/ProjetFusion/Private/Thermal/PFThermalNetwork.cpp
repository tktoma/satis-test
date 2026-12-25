// Réseaux thermiques : ports automatiques, graphe, partage du refroidissement, débit des câbles.
#include "Thermal/PFHeatSubsystem.h"
#include "Thermal/PFThermal.h"
#include "MachineEffects/PFAnimBudget.h"
#include "Machines/PFBuildables.h"
#include "Machines/PFFusionReactor.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGBuildableSubsystem.h"
#include "Core/PFBalance.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Content/PFContentBase.h"
#include "Content/PFResearch.h"

// ------------------------------------------------------------ Appareils
bool APFHeatSubsystem::IsCoolerDevice(const AFGBuildableFactory* Factory)
{
	return Factory && (Factory->IsA<APFRadiator>() || Factory->IsA<APFFluidCooler>());
}

float APFHeatSubsystem::GetCoolerCapacity(const AFGBuildableFactory* Factory)
{
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Factory)) { return Radiator->GetCoolingCapacity(); }
	if (const APFFluidCooler* Cooler = Cast<APFFluidCooler>(Factory)) { return Cooler->GetCoolingCapacity(); }
	return 0.f;
}

const FPFThermalNetwork* APFHeatSubsystem::GetNetworkOf(const AActor* Actor) const
{
	const int32* Index = NetworkIndex.Find(TWeakObjectPtr<const AActor>(Actor));
	return (Index && Networks.IsValidIndex(*Index)) ? &Networks[*Index] : nullptr;
}

float APFHeatSubsystem::GetDisplayedCoolerCapacity(const AFGBuildableFactory* Factory) const
{
	if (HasAuthority()) { return GetCoolerCapacity(Factory); }
	return ClientCoolerCapacity.FindRef(TWeakObjectPtr<const AFGBuildableFactory>(Factory));
}

// ------------------------------------------------------------ Supports
namespace
{
	/** Manchon en caoutchouc dans le collier d'un support, à la taille du plus gros câble posé dessus (visuel seulement). */
	void UpdateSupportSleeve(UPFThermalConnection* Snap, float LargestCableFlow)
	{
		static UStaticMesh* Meshes[3] = { nullptr, nullptr, nullptr };
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Meshes[Index] = LoadObject<UStaticMesh>(nullptr, PFBalance::CableSleeveMeshPaths[Index], nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (Meshes[Index]) { PFKeepAlive(Meshes[Index]); }
			}
		}
		const int32 Tier = LargestCableFlow <= 0.f ? -1
			: (LargestCableFlow <= PFBalance::CableCapacityMk1 + 1.f ? 0 : (LargestCableFlow <= PFBalance::CableCapacityMk2 + 1.f ? 1 : 2));
		UStaticMesh* Wanted = Tier >= 0 ? Meshes[Tier] : nullptr;

		static const FName SleeveTag(TEXT("PFManchon"));
		UStaticMeshComponent* Sleeve = nullptr;
		for (USceneComponent* Child : Snap->GetAttachChildren())
		{
			if (Child && Child->ComponentHasTag(SleeveTag)) { Sleeve = Cast<UStaticMeshComponent>(Child); break; }
		}
		if (!Sleeve)
		{
			if (!Wanted) { return; }
			AActor* Owner = Snap->GetOwner();
			if (!Owner) { return; }
			Sleeve = NewObject<UStaticMeshComponent>(Owner);
			Sleeve->ComponentTags.Add(SleeveTag);
			Sleeve->SetMobility(EComponentMobility::Movable);
			Sleeve->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sleeve->SetupAttachment(Snap);
			Sleeve->RegisterComponent();
		}
		if (Sleeve->GetStaticMesh() != Wanted) { Sleeve->SetStaticMesh(Wanted); FPFAnimBudget::LimitDrawDistance(Sleeve); }
		Sleeve->SetVisibility(Wanted != nullptr);
	}
}

void APFHeatSubsystem::OrientSnapPoints(const TArray<APFThermalCable*>& Cables)
{
	// Avec un seul bout de câble posé sur un support, son point d'accroche est tourné dans le
	// prolongement de ce câble, pour que le câble suivant reparte de l'autre côté (le jeu ne fait
	// ce retournement que pour ses propres tuyaux). Serveur et clients (l'hologramme est local).
	// Bouts de câble rangés dans une grille : chaque support ne regarde que les cases voisines.
	const float MergeDist = PFBalance::CableEndMergeDistance;
	const float MergeSq = FMath::Square(MergeDist);
	auto CellOf = [MergeDist](const FVector& Location)
	{
		return FIntVector(FMath::FloorToInt(Location.X / MergeDist), FMath::FloorToInt(Location.Y / MergeDist), FMath::FloorToInt(Location.Z / MergeDist));
	};
	TMap<FIntVector, TArray<const UPFThermalConnection*, TInlineAllocator<4>>> Grid;
	for (const APFThermalCable* Cable : Cables)
	{
		if (!IsValid(Cable)) { continue; }
		for (int32 End = 0; End < 2; ++End)
		{
			if (const UPFThermalConnection* Connection = Cable->GetThermalConnection(End))
			{
				Grid.FindOrAdd(CellOf(Connection->GetComponentLocation())).Add(Connection);
			}
		}
	}

	for (const TWeakObjectPtr<UPFThermalConnection>& SnapPtr : UPFThermalConnection::GetSnapPoints())
	{
		UPFThermalConnection* Snap = SnapPtr.Get();
		if (!Snap || Snap->GetWorld() != GetWorld()) { continue; }
		const FVector Here = Snap->GetComponentLocation();
		const FIntVector Cell = CellOf(Here);
		const UPFThermalConnection* OnlyEnd = nullptr;
		int32 Count = 0;
		float LargestFlow = 0.f;
		for (int32 X = -1; X <= 1; ++X) for (int32 Y = -1; Y <= 1; ++Y) for (int32 Z = -1; Z <= 1; ++Z)
		{
			if (const auto* Ends = Grid.Find(Cell + FIntVector(X, Y, Z)))
			{
				for (const UPFThermalConnection* Connection : *Ends)
				{
					if (FVector::DistSquared(Connection->GetComponentLocation(), Here) < MergeSq)
					{
						OnlyEnd = Connection;
						++Count;
						if (const APFThermalCable* Cable = Cast<APFThermalCable>(Connection->GetOwner())) { LargestFlow = FMath::Max(LargestFlow, Cable->GetMaxHeatFlow()); }
					}
				}
			}
		}
		if (Count == 1 && OnlyEnd)
		{
			// La connexion d'un bout de câble pointe vers l'extérieur du câble : c'est la sortie
			// pour le câble suivant (dans le prolongement).
			const FRotator Wanted = OnlyEnd->GetComponentRotation();
			if (!Snap->GetComponentRotation().Equals(Wanted, 1.f))
			{
				Snap->SetMobility(EComponentMobility::Movable);
				Snap->SetWorldRotation(Wanted);
			}
		}
		if (!IsNetMode(NM_DedicatedServer)) { UpdateSupportSleeve(Snap, LargestFlow); }
	}

	// Jonctions thermiques : même collier que les supports (SM_JonctionThermique), manchon à la taille du câble branché.
	if (IsNetMode(NM_DedicatedServer)) { return; }
	for (const TWeakObjectPtr<APFThermalJunction>& Known : KnownJunctions)
	{
		const APFThermalJunction* Junction = Known.Get();
		if (!Junction) { continue; }
		for (const TWeakObjectPtr<UPFThermalConnection>& KnownPort : PortsOf(Junction))
		{
			UPFThermalConnection* Port = KnownPort.Get();
			if (!Port) { continue; }
			const FVector Here = Port->GetComponentLocation();
			const FIntVector Cell = CellOf(Here);
			float LargestFlow = 0.f;
			for (int32 X = -1; X <= 1; ++X) for (int32 Y = -1; Y <= 1; ++Y) for (int32 Z = -1; Z <= 1; ++Z)
			{
				if (const auto* Ends = Grid.Find(Cell + FIntVector(X, Y, Z)))
				{
					for (const UPFThermalConnection* Connection : *Ends)
					{
						if (FVector::DistSquared(Connection->GetComponentLocation(), Here) >= MergeSq) { continue; }
						if (const APFThermalCable* Cable = Cast<APFThermalCable>(Connection->GetOwner())) { LargestFlow = FMath::Max(LargestFlow, Cable->GetMaxHeatFlow()); }
					}
				}
			}
			UpdateSupportSleeve(Port, LargestFlow);
		}
	}
}

// ------------------------------------------------------------ Ports automatiques
static const FName AutoPortName(TEXT("PFThermalPort"));
/** Deuxième port, ouvert par la recherche « Double raccord thermique » (2026-12-24). */
static const FName SecondPortName(TEXT("PFThermalPort2"));

namespace
{
	/**
	 * Emplacement du port thermique automatique sur les machines du jeu (2026-12-14) : une face latérale (±X,
	 * les tapis et tuyaux du jeu étant sur ±Y), plate sur toute la largeur du port, vers 1,5 m, loin des échelles,
	 * prises, voyants et raccords, et sans obstacle devant sur 3 m. Trouvé par lancer de rayons sur les maillages
	 * du jeu (Modeles3D/PortsJeu/cherche_ports_v2.py, 17/12 : avec le décalage / la rotation du maillage dans le Blueprint). Position = point de branchement (le modèle du port tient
	 * dans les 24 cm derrière) ; lacet 0 = sortie vers +X, 180 = vers -X. Les classes filles (foreuse laser…)
	 * prennent la position de leur parent.
	 */
	struct FPFPortSpot { const TCHAR* ClassName; FVector Location; float Yaw; };
	const FPFPortSpot GamePortSpots[] = {
		// 25/12 : les deux ports jugés ensemble, avec la vraie taille des plaques (cherche_ports_v3.py) ; avant, fonderie derrière ses ailettes,
		// 2e port de la foreuse Mk1 / Mk2, de l'extracteur de pétrole et du pressuriseur en partie dans le vide.
		{ TEXT("Build_ConstructorMk1_C"), FVector(124.f, 357.f, 148.f), 0.f },
		// 17/12 : maillages placés avec le décalage / la rotation de leur composant dans le Blueprint du jeu (cherche_ports_v2.py) ;
		// avant, assembleuse décalée de 50 cm (port dans le vide), raffinerie et conditionneur tournés de 180° (port dans le mur / à 1,9 m).
		{ TEXT("Build_AssemblerMk1_C"), FVector(-356.f, 500.f, 170.f), 180.f },
		{ TEXT("Build_ManufacturerMk1_C"), FVector(-790.f, 2.f, 150.f), 180.f },
		{ TEXT("Build_SmelterMk1_C"), FVector(199.f, -51.f, 250.f), 0.f },
		{ TEXT("Build_FoundryMk1_C"), FVector(325.f, -231.f, 164.f), 0.f },
		{ TEXT("Build_OilRefinery_C"), FVector(379.f, 697.f, 150.f), 0.f },
		{ TEXT("Build_Blender_C"), FVector(783.f, 3.f, 150.f), 0.f },
		{ TEXT("Build_Packager_C"), FVector(-344.f, 46.f, 150.f), 180.f },
		{ TEXT("Build_HadronCollider_C"), FVector(1796.f, 95.f, 155.f), 0.f },
		{ TEXT("Build_Converter_C"), FVector(722.f, -38.f, 155.f), 0.f },
		{ TEXT("Build_QuantumEncoder_C"), FVector(1020.f, -4.f, 150.f), 0.f },
		{ TEXT("Build_MinerMk1_C"), FVector(-188.f, 597.f, 164.f), 180.f },
		{ TEXT("Build_MinerMk2_C"), FVector(-188.f, 597.f, 164.f), 180.f },
		{ TEXT("Build_MinerMk3_C"), FVector(-188.f, 599.f, 170.f), 180.f },
		{ TEXT("Build_OilPump_C"), FVector(-227.f, 12.f, 166.f), 180.f },
		{ TEXT("Build_WaterPump_C"), FVector(818.f, -4.f, 110.f), 0.f },
		{ TEXT("Build_FrackingExtractor_C"), FVector(-148.f, 2.f, 290.f), 180.f },
		// Centrales et pressuriseur (2026-12-24, cherche_ports_centrales.py, contrôlés en image)
		{ TEXT("Build_GeneratorCoal_C"), FVector(361.f, 446.f, 150.f), 0.f },
		{ TEXT("Build_GeneratorFuel_C"), FVector(-1008.f, 62.f, 190.f), 180.f },
		{ TEXT("Build_GeneratorNuclear_C"), FVector(541.f, -1604.f, 120.f), 0.f },
		{ TEXT("Build_FrackingSmasher_C"), FVector(-479.f, -63.f, 156.f), 180.f },
		// Machines du mod modélisées le 2026-12-15, v2 agrandie (claude/PLAN_MODELES.md) : embase sur la face +Y, point 24 cm devant.
		{ TEXT("Build_Refroidisseur_C"), FVector(0.f, 374.f, 150.f), 90.f },
		{ TEXT("Build_CollecteurGaz_C"), FVector(0.f, 374.f, 150.f), 90.f },
		{ TEXT("Build_MachineTri_C"), FVector(0.f, 774.f, 150.f), 90.f },
		{ TEXT("Build_Electrolyseur_C"), FVector(0.f, 574.f, 150.f), 90.f },
		{ TEXT("Build_ChambreIrradiation_C"), FVector(0.f, 674.f, 150.f), 90.f },
		{ TEXT("Build_CentraleFusion_C"), FVector(0.f, 1574.f, 150.f), 90.f },
		{ TEXT("Build_Accumulateur_C"), FVector(0.f, 774.f, 150.f), 90.f },
		{ TEXT("Build_CatapulteOrbitale_C"), FVector(0.f, 1174.f, 150.f), 90.f },
	};

	/**
	 * Deuxième port : à 78 cm du premier, dans le même plan, au bout d'un collecteur qui les relie. Le côté est choisi pour chaque machine
	 * par lancer de rayons sur les maillages du jeu (Modeles3D/PortsJeu/cherche_ports_v3.py) : mur juste derrière, rien devant le câble.
	 * Roulis autour de la sortie du câble : 0 = au-dessus, 90 = côté +Y du port, -90 = côté -Y. Absente de la table : au-dessus.
	 */
	constexpr float SecondPortGap = 78.f;
	struct FPFSecondPort { const TCHAR* ClassName; float Roll; };
	const FPFSecondPort SecondPorts[] = {
		{ TEXT("Build_SmelterMk1_C"), -90.f },
		{ TEXT("Build_Blender_C"), 90.f },
		{ TEXT("Build_QuantumEncoder_C"), 90.f },
		{ TEXT("Build_MinerMk3_C"), -90.f },
		{ TEXT("Build_WaterPump_C"), 90.f },
		{ TEXT("Build_GeneratorNuclear_C"), -90.f },
		{ TEXT("Build_AssemblerMk1_C"), 90.f },
		{ TEXT("Build_FoundryMk1_C"), -90.f },
		{ TEXT("Build_Converter_C"), 90.f },
		{ TEXT("Build_MinerMk1_C"), -90.f },
		{ TEXT("Build_MinerMk2_C"), -90.f },
		{ TEXT("Build_OilPump_C"), 90.f },
		{ TEXT("Build_GeneratorFuel_C"), -90.f },
	};

	float SecondPortRoll(const UClass* Class)
	{
		for (const UClass* Current = Class; Current; Current = Current->GetSuperClass())
		{
			const FString Name = Current->GetName();
			for (const FPFSecondPort& Entry : SecondPorts) { if (Name == Entry.ClassName) { return Entry.Roll; } }
		}
		return 0.f;
	}

	/** Place du deuxième port par rapport au premier (sa sortie reste +X). */
	FTransform SecondPortOffset(float Roll)
	{
		const float Angle = FMath::DegreesToRadians(Roll);
		return FTransform(FRotator::ZeroRotator, FVector(0.0, SecondPortGap * FMath::Sin(Angle), SecondPortGap * FMath::Cos(Angle)));
	}

	/**
	 * Emplacements choisis en jeu avec /pf_port (17/12) : « Classe;x;y;z;lacet » dans GameUserSettings.ini, section
	 * [ProjetFusion.PortsThermiques]. Ils passent avant la table ; à recopier dans la table une fois bons.
	 */
	const TCHAR* PortSection = TEXT("ProjetFusion.PortsThermiques");
	const TCHAR* PortKey = TEXT("Port");
	struct FPFPortOverride { FVector Location; float Yaw; };
	TMap<FString, FPFPortOverride>& PortOverrides()
	{
		static TMap<FString, FPFPortOverride> Map;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			TArray<FString> Lines;
			GConfig->GetArray(PortSection, PortKey, Lines, GGameUserSettingsIni);
			for (const FString& Line : Lines)
			{
				TArray<FString> Parts;
				Line.ParseIntoArray(Parts, TEXT(";"));
				if (Parts.Num() != 5) { continue; }
				Map.Add(Parts[0], { FVector(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3])), FCString::Atof(*Parts[4]) });
			}
		}
		return Map;
	}
	void SavePortOverrides()
	{
		TArray<FString> Lines;
		for (const TPair<FString, FPFPortOverride>& Pair : PortOverrides())
		{
			Lines.Add(FString::Printf(TEXT("%s;%.0f;%.0f;%.0f;%.0f"), *Pair.Key, Pair.Value.Location.X, Pair.Value.Location.Y, Pair.Value.Location.Z, Pair.Value.Yaw));
		}
		GConfig->SetArray(PortSection, PortKey, Lines, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	/** Emplacement prévu pour cette classe (ou une classe parente) : choisi en jeu, sinon la table. Faux si aucun. */
	bool FindGamePortSpot(const UClass* Class, FVector& OutLocation, FRotator& OutRotation)
	{
		for (const UClass* Current = Class; Current; Current = Current->GetSuperClass())
		{
			if (const FPFPortOverride* Found = PortOverrides().Find(Current->GetName()))
			{
				OutLocation = Found->Location;
				OutRotation = FRotator(0.f, Found->Yaw, 0.f);
				return true;
			}
		}
		for (const UClass* Current = Class; Current; Current = Current->GetSuperClass())
		{
			const FString Name = Current->GetName();
			for (const FPFPortSpot& Spot : GamePortSpots)
			{
				if (Name == Spot.ClassName)
				{
					OutLocation = Spot.Location;
					OutRotation = FRotator(0.f, Spot.Yaw, 0.f);
					return true;
				}
			}
		}
		return false;
	}
}

void APFHeatSubsystem::SetPortSpotOverride(const FString& ClassName, const FVector& Location, float Yaw)
{
	PortOverrides().Add(ClassName, { Location, Yaw });
	SavePortOverrides();
}

bool APFHeatSubsystem::ClearPortSpotOverride(const FString& ClassName)
{
	const bool bRemoved = PortOverrides().Remove(ClassName) > 0;
	if (bRemoved) { SavePortOverrides(); }
	return bRemoved;
}

const APFHeatSubsystem::FPortList& APFHeatSubsystem::PortsOf(const AActor* Actor)
{
	FPortList& List = PortCache.FindOrAdd(TWeakObjectPtr<const AActor>(Actor));
	const bool bStale = List.ContainsByPredicate([](const TWeakObjectPtr<UPFThermalConnection>& Port) { return !Port.IsValid(); });
	if (List.Num() == 0 || bStale)
	{
		List.Reset();
		TInlineComponentArray<UPFThermalConnection*> Ports(Actor);
		for (UPFThermalConnection* Port : Ports) { if (Port) { List.Add(Port); } }
	}
	return List;
}

void APFHeatSubsystem::EnsureThermalPorts(const TArray<AFGBuildableFactory*>& EveryFactory)
{
	// Un bâtiment neuf est préparé tout de suite ; les autres sont revus un dixième à la fois (chacun toutes les 5 s).
	TArray<AFGBuildableFactory*> AllFactories;
	++PortPass;
	for (int32 Index = 0; Index < EveryFactory.Num(); ++Index)
	{
		AFGBuildableFactory* Factory = EveryFactory[Index];
		if (!IsValid(Factory) || !(KindOf(Factory) & (KindLoad | KindCooler | KindReservoir))) { continue; }
		if ((Index + PortPass) % 10 == 0 || !PortCache.Contains(TWeakObjectPtr<const AActor>(Factory))) { AllFactories.Add(Factory); }
	}
	for (AFGBuildableFactory* Factory : AllFactories)
	{

		USceneComponent* Root = Factory->GetRootComponent();
		if (!Root) { continue; }

		// Port automatique déjà présent ? Les ports posés dans un Blueprint (autre nom) sont laissés tels quels.
		UPFThermalConnection* Port = nullptr;
		bool bHasBlueprintPort = false;
		TInlineComponentArray<UPFThermalConnection*> Existing(Factory);
		for (UPFThermalConnection* Connection : Existing)
		{
			if (!Connection || Connection->GetFName() == SecondPortName) { continue; }      // 2e port : EnsureSecondPorts
			if (Connection->GetFName() == AutoPortName) { Port = Connection; }
			else { bHasBlueprintPort = true; }
		}
		if (bHasBlueprintPort && !Port)
		{
			// Ports posés dans le Blueprint (comme les raccords de tapis et de tuyaux) : on leur ajoute
			// seulement le modèle du port, s'il n'y en a pas déjà un sous eux dans le Blueprint.
			for (UPFThermalConnection* Connection : Existing)
			{
				if (!Connection || Connection->GetFName() == SecondPortName || CheckedPorts.Contains(Connection)) { continue; }
				EnsurePortVisual(Factory, Connection);
				CheckedPorts.Add(Connection);
			}
			continue;
		}

		// Ancienne règle (et machines sans emplacement prévu) : côté +Y, à mi-longueur, à 1,5 m du sol,
		// sortie horizontale (comme les ports de tuyau du jeu : l'hologramme du câble part à l'horizontale).
		auto ComputeLocalPos = [Factory]()
		{
			FVector LocalPos(0.f, 300.f, 150.f);
			const FBox Box = Factory->CalculateComponentsBoundingBoxInLocalSpace(true, false);
			if (Box.IsValid && Box.GetExtent().Y > 10.f)
			{
				const float Height = FMath::Min(Box.Min.Z + PFBalance::AutoPortHeight, Box.Max.Z - 30.f);
				LocalPos = FVector(Box.GetCenter().X, Box.Max.Y, Height);
			}
			return LocalPos;
		};
		const FRotator LegacyRot(0.f, 90.f, 0.f); // sortie vers +Y
		// Machines du jeu : emplacement choisi (face latérale plate). Un port déjà relié à un câble garde l'ancienne
		// place, sinon le bout du câble posé avant cette version ne serait plus en face du port.
		FVector SpotPos;
		FRotator SpotRot;
		const bool bHasSpot = FindGamePortSpot(Factory->GetClass(), SpotPos, SpotRot);
		auto PlacePort = [&](UPFThermalConnection* P)
		{
			if (bHasSpot && !P->IsConnected()) { P->SetRelativeLocationAndRotation(SpotPos, SpotRot); }
			else { P->SetRelativeLocationAndRotation(ComputeLocalPos(), LegacyRot); }
		};

		if (!Port)
		{
			// Même nom sur le serveur et les clients : les câbles le retrouvent par ce nom.
			Port = NewObject<UPFThermalConnection>(Factory, AutoPortName);
			Port->SetupAttachment(Root);
			PlacePort(Port);
		}
		else if (CheckedPorts.Contains(Port))
		{
			// Déjà vérifié depuis le chargement. 17/12 : un port libre rejoint son emplacement (câble démonté, emplacement
			// corrigé, ou choisi avec /pf_port) ; un port relié reste au bout de son câble.
			if (bHasSpot && !Port->IsConnected()
				&& (!Port->GetRelativeLocation().Equals(SpotPos, 1.f) || !Port->GetRelativeRotation().Equals(SpotRot, 1.f)))
			{
				Port->SetRelativeLocationAndRotation(SpotPos, SpotRot);
			}
			continue;
		}
		else
		{
			// Port recréé par le chargement de la partie : la sauvegarde le restaure sans l'accrocher
			// ni l'enregistrer, à un endroit quelconque → le câble ne pouvait plus s'y brancher
			// correctement. On le remet en état comme un port neuf.
			// Fait une fois par port, même s'il paraît accroché : seule sa position peut être fausse
			// (le câble neuf partait alors d'un endroit inconnu).
			UE_LOG(LogTemp, Log, TEXT("Projet Fusion : port thermique de %s remis en état après chargement (accroché=%d, enregistré=%d, position=%s)"),
				*Factory->GetName(), Port->GetAttachParent() == Root ? 1 : 0, Port->IsRegistered() ? 1 : 0, *Port->GetComponentLocation().ToCompactString());
			if (Port->IsRegistered()) { Port->UnregisterComponent(); }
			Port->SetMobility(EComponentMobility::Movable);
			if (Port->GetAttachParent() != Root) { Port->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform); }
			PlacePort(Port);
		}
		// Créé séparément sur le serveur et chaque client (jamais répliqué, sinon il existerait en double),
		// mais adressable par son nom : les câbles répliqués le retrouvent.
		Port->SetIsReplicated(false);
		Port->SetNetAddressable();
		if (!Port->IsRegistered()) { Port->RegisterComponent(); }
		Port->UpdateComponentToWorld();
		EnsurePortVisual(Factory, Port);
		CheckedPorts.Add(Port);
	}
	EnsureSecondPorts(AllFactories);
	for (const AFGBuildableFactory* Factory : AllFactories) { PortCache.Remove(TWeakObjectPtr<const AActor>(Factory)); PortsOf(Factory); }
}

// Deuxième câble par machine (2026-12-24, tktoma : « Deux câbles thermiques par machine après une recherche, comme pour l'électricité ») :
// machines, refroidisseurs et réservoirs gagnent un 2e port. La chaleur traverse déjà les machines (SolveThermalNetworks) : on peut donc
// les chaîner l'une à l'autre sans raccord. Un port déjà créé reste, même si la recherche n'est plus lue.
void APFHeatSubsystem::EnsureSecondPorts(const TArray<AFGBuildableFactory*>& AllFactories)
{
	const bool bResearched = PFResearch::HasDoubleCable(GetWorld());
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		USceneComponent* Root = Factory->GetRootComponent();
		UPFThermalConnection* First = nullptr;
		UPFThermalConnection* Second = nullptr;
		int32 Count = 0;
		TInlineComponentArray<UPFThermalConnection*> Existing(Factory);
		for (UPFThermalConnection* Connection : Existing)
		{
			if (!Connection) { continue; }
			if (Connection->GetFName() == SecondPortName) { Second = Connection; continue; }
			++Count;
			if (!First || Connection->GetFName() == AutoPortName) { First = Connection; }
		}
		// Un bâtiment qui a déjà plusieurs ports dans son Blueprint n'en a pas besoin.
		if (!Root || !First || Count > 1 || (!Second && !bResearched)) { continue; }

		const float Roll = SecondPortRoll(Factory->GetClass());
		const FTransform Wanted = (SecondPortOffset(Roll) * First->GetComponentTransform()).GetRelativeTransform(Root->GetComponentTransform());
		if (Second && CheckedPorts.Contains(Second))
		{
			// Comme le premier : un port libre suit son emplacement, un port relié reste au bout de son câble.
			if (!Second->IsConnected() && !Second->GetRelativeLocation().Equals(Wanted.GetLocation(), 1.f)) { Second->SetRelativeLocationAndRotation(Wanted.GetLocation(), Wanted.GetRotation()); }
			continue;
		}
		if (!Second)
		{
			Second = NewObject<UPFThermalConnection>(Factory, SecondPortName);     // même nom sur le serveur et les clients
			Second->SetupAttachment(Root);
		}
		else
		{
			// Restauré par la sauvegarde sans être accroché ni enregistré, comme le premier.
			if (Second->IsRegistered()) { Second->UnregisterComponent(); }
			Second->SetMobility(EComponentMobility::Movable);
			if (Second->GetAttachParent() != Root) { Second->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform); }
		}
		Second->SetRelativeLocationAndRotation(Wanted.GetLocation(), Wanted.GetRotation());
		Second->SetIsReplicated(false);
		Second->SetNetAddressable();
		if (!Second->IsRegistered()) { Second->RegisterComponent(); }
		Second->UpdateComponentToWorld();
		EnsurePortVisual(Factory, Second);
		EnsureManifold(Factory, Second, Roll);
		CheckedPorts.Add(Second);
	}
}

// Collecteur qui relie les deux ports (SM_PortThermiqueDouble, Outils/pf_equipements.py) : origine au 2e port, le 1er est 78 cm plus bas.
void APFHeatSubsystem::EnsureManifold(AFGBuildableFactory* Factory, UPFThermalConnection* Second, float Roll)
{
	if (IsNetMode(NM_DedicatedServer) || !Factory || !Second) { return; }
	static const FName ManifoldName(TEXT("PFThermalPort2_Collecteur"));
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, TEXT("/ProjetFusion/Buildings/PortThermique/SM_PortThermiqueDouble.SM_PortThermiqueDouble"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Model) { return; }
	UStaticMeshComponent* Manifold = nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Factory);
	for (UStaticMeshComponent* Mesh : Meshes) { if (Mesh && Mesh->GetFName() == ManifoldName) { Manifold = Mesh; break; } }
	if (!Manifold)
	{
		Manifold = NewObject<UStaticMeshComponent>(Factory, ManifoldName);
		Manifold->SetupAttachment(Second);
	}
	else if (Manifold->GetAttachParent() != Second) { Manifold->AttachToComponent(Second, FAttachmentTransformRules::KeepRelativeTransform); }
	Manifold->SetStaticMesh(Model);
	// Z du modèle = du 1er port vers le 2e. Un quaternion autour de +X amène Z vers -Y, d'où le signe.
	Manifold->SetRelativeLocationAndRotation(FVector::ZeroVector, FQuat(FVector::ForwardVector, -FMath::DegreesToRadians(Roll)));
	Manifold->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Manifold->SetIsReplicated(false);
	FPFAnimBudget::LimitDrawDistance(Manifold);
	if (!Manifold->IsRegistered()) { Manifold->RegisterComponent(); }
}

// Modèle du port (SM_PortThermique, importé par tktoma) ; à défaut, un repère cylindrique provisoire.
// Le modèle est tourné vers +X comme le port (sortie du câble) et tout entier derrière son point de branchement.
void APFHeatSubsystem::EnsurePortVisual(AFGBuildableFactory* Factory, UPFThermalConnection* Port)
{
	if (IsNetMode(NM_DedicatedServer) || !Factory || !Port) { return; }

	const FName VisualName(*(Port->GetName() + TEXT("_Visuel")));
	static const FName OldVisualName(TEXT("PFThermalPortVisual"));   // repère cylindrique des versions précédentes
	auto IsOurVisual = [&](const UStaticMeshComponent* Mesh)
	{
		return Mesh && (Mesh->GetFName() == VisualName || (Mesh->GetFName() == OldVisualName && Port->GetFName() == AutoPortName));
	};

	// Un mesh mis sous le port dans le Blueprint : c'est lui le visuel, rien à faire.
	for (USceneComponent* Child : Port->GetAttachChildren())
	{
		const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Child);
		if (Mesh && !IsOurVisual(Mesh)) { return; }
	}

	static TWeakObjectPtr<UStaticMesh> PortMesh;
	if (!PortMesh.IsValid())
	{
		PortMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/ProjetFusion/Buildings/PortThermique/SM_PortThermique.SM_PortThermique"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	// Notre visuel existe déjà (créé plus tôt, ou restauré par la sauvegarde) ?
	UStaticMeshComponent* Visual = nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Factory);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (IsOurVisual(Mesh)) { Visual = Mesh; break; }
	}
	const bool bNew = (Visual == nullptr);
	if (bNew)
	{
		Visual = NewObject<UStaticMeshComponent>(Factory, VisualName);
		Visual->SetupAttachment(Port);
	}
	else if (Visual->GetAttachParent() != Port)
	{
		Visual->AttachToComponent(Port, FAttachmentTransformRules::KeepRelativeTransform);
	}

	if (UStaticMesh* Model = PortMesh.Get())
	{
		// Modèle du port (SM_PortThermique) : tourné vers +X comme le port, tout entier derrière le point de branchement.
		if (Visual->GetStaticMesh() != Model) { Visual->SetStaticMesh(Model); }
		Visual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Visual->SetRelativeScale3D(FVector::OneVector);
	}
	else if (bNew)
	{
		// Pas encore importé : repère cylindrique provisoire.
		if (UStaticMesh* Marker = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
		{
			Visual->SetStaticMesh(Marker);
			Visual->SetRelativeRotation(FRotator(90.f, 0.f, 0.f)); // axe du cylindre le long de la sortie
			Visual->SetRelativeScale3D(FVector(0.4f, 0.4f, 0.3f));
		}
	}
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetIsReplicated(false);
	FPFAnimBudget::LimitDrawDistance(Visual);
	if (!Visual->IsRegistered()) { Visual->RegisterComponent(); }
}

// ------------------------------------------------------------ Calcul des réseaux
void APFHeatSubsystem::SolveThermalNetworks(float Dt, const TArray<AFGBuildableFactory*>& AllFactories,
	const TMap<AFGBuildableFactory*, float>& HeatProduced, TMap<AFGBuildableFactory*, float>& OutCooling)
{
	Networks.Reset();
	NetworkIndex.Reset();

	TArray<APFThermalCable*> Cables;
	Cables.Reserve(KnownCables.Num());
	for (const TWeakObjectPtr<APFThermalCable>& Cable : KnownCables) { if (Cable.IsValid()) { Cables.Add(Cable.Get()); } }
	TArray<APFThermalJunction*> Junctions;
	for (const TWeakObjectPtr<APFThermalJunction>& Junction : KnownJunctions) { if (Junction.IsValid()) { Junctions.Add(Junction.Get()); } }

	if (++SnapPass % 2 == 0) { OrientSnapPoints(Cables); }

	// ---- 1. Nœuds : machines, refroidisseurs, câbles (hors surcharge), raccords
	enum class ENodeKind : uint8 { Machine, Cooler, Cable, Junction, Reservoir };
	struct FNode
	{
		AActor* Actor = nullptr;
		ENodeKind Kind = ENodeKind::Junction;
		float Value = 0.f;      // chaleur produite (machine), capacité (refroidisseur), échange (réservoir : + charge, - rend)
		float Net = 0.f;        // chaleur injectée (+) ou absorbée (-) après partage
		TArray<int32, TInlineAllocator<4>> Links;
	};
	TArray<FNode> Nodes;
	TMap<const AActor*, int32> IndexOf;

	auto AddNode = [&Nodes, &IndexOf](AActor* Actor, ENodeKind Kind, float Value)
	{
		const int32 Index = Nodes.AddDefaulted();
		Nodes[Index].Actor = Actor;
		Nodes[Index].Kind = Kind;
		Nodes[Index].Value = Value;
		IndexOf.Add(Actor, Index);
	};

	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (!IsValid(Factory)) { continue; }
		const uint16 Kind = KindOf(Factory);
		if (Kind & KindLoad) { AddNode(Factory, ENodeKind::Machine, HeatProduced.FindRef(Factory)); }
		else if (Kind & KindCooler) { AddNode(Factory, ENodeKind::Cooler, FMath::Max(GetCoolerCapacity(Factory), 0.f)); }
		else if (Kind & KindReservoir) { AddNode(Factory, ENodeKind::Reservoir, 0.f); }
	}
	for (APFThermalCable* Cable : Cables)
	{
		if (!IsValid(Cable)) { continue; }
		if (HasAuthority()) { Cable->ServerMaintainLinks(); }
		if (!Cable->IsOverloaded()) { AddNode(Cable, ENodeKind::Cable, 0.f); }
		else { Cable->SetHeatFlow(0.f); }
	}
	for (APFThermalJunction* Junction : Junctions)
	{
		if (IsValid(Junction)) { AddNode(Junction, ENodeKind::Junction, 0.f); }
	}

	// ---- 2. Liens : chaque connexion entre deux ports de bâtiments différents.
	// Lus des deux côtés (sur un client, un port ajouté par le mod ne connaît pas son câble).
	TSet<uint64> Seen;
	auto Link = [&Nodes, &Seen](int32 A, int32 B)
	{
		if (A == B) { return; }
		const uint64 Key = (uint64(FMath::Min(A, B)) << 32) | uint64(FMath::Max(A, B));
		if (Seen.Contains(Key)) { return; }
		Seen.Add(Key);
		Nodes[A].Links.Add(B);
		Nodes[B].Links.Add(A);
	};
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		for (const TWeakObjectPtr<UPFThermalConnection>& KnownPort : PortsOf(Nodes[Index].Actor))
		{
			const UPFThermalConnection* Port = KnownPort.Get();
			const UFGPipeConnectionComponentBase* Other = Port ? Port->GetConnection() : nullptr;
			if (!Other) { continue; }
			if (const int32* OtherIndex = IndexOf.Find(Other->GetOwner())) { Link(Index, *OtherIndex); }
		}
	}

	// Bouts de câble libres posés au même endroit (sur un support) : reliés entre eux,
	// comme deux tuyaux bout à bout.
	{
		struct FFreeEnd { int32 Node; FVector Location; };
		TArray<FFreeEnd> FreeEnds;
		for (int32 Index = 0; Index < Nodes.Num(); ++Index)
		{
			if (Nodes[Index].Kind != ENodeKind::Cable) { continue; }
			const APFThermalCable* Cable = static_cast<const APFThermalCable*>(Nodes[Index].Actor);
			for (int32 End = 0; End < 2; ++End)
			{
				const UPFThermalConnection* Connection = Cable->GetThermalConnection(End);
				// Libre, ou « branché » au point d'accroche d'un support (anciennes parties) : bout posé sur un support.
				const UFGPipeConnectionComponentBase* Other = Connection ? Connection->GetConnection() : nullptr;
				if (Connection && (!Other || Other->GetPipeConnectionType() == EPipeConnectionType::PCT_SNAP_ONLY))
				{
					FreeEnds.Add({ Index, Connection->GetComponentLocation() });
				}
			}
		}
		// Grille de cases de la taille de la distance de fusion : on ne compare que les voisins proches
		// (au lieu de tous les bouts entre eux).
		const float MergeDist = PFBalance::CableEndMergeDistance;
		const float MergeSq = FMath::Square(MergeDist);
		TMap<FIntVector, TArray<int32, TInlineAllocator<4>>> Grid;
		auto CellOf = [MergeDist](const FVector& Location)
		{
			return FIntVector(FMath::FloorToInt(Location.X / MergeDist), FMath::FloorToInt(Location.Y / MergeDist), FMath::FloorToInt(Location.Z / MergeDist));
		};
		for (int32 A = 0; A < FreeEnds.Num(); ++A)
		{
			const FIntVector Cell = CellOf(FreeEnds[A].Location);
			for (int32 X = -1; X <= 1; ++X) for (int32 Y = -1; Y <= 1; ++Y) for (int32 Z = -1; Z <= 1; ++Z)
			{
				if (const auto* Others = Grid.Find(Cell + FIntVector(X, Y, Z)))
				{
					for (const int32 B : *Others)
					{
						if (FVector::DistSquared(FreeEnds[A].Location, FreeEnds[B].Location) < MergeSq) { Link(FreeEnds[A].Node, FreeEnds[B].Node); }
					}
				}
			}
			Grid.FindOrAdd(Cell).Add(A);
		}
	}

	// ---- 3. Composantes connexes = réseaux, et partage du refroidissement
	TArray<int32> NetworkOfNode;
	NetworkOfNode.Init(INDEX_NONE, Nodes.Num());
	TArray<int32> Parent;
	Parent.Init(INDEX_NONE, Nodes.Num());
	TArray<int32> Order; // ordre de parcours (largeur) de chaque réseau, enchaînés
	Order.Reserve(Nodes.Num());

	for (int32 Start = 0; Start < Nodes.Num(); ++Start)
	{
		if (NetworkOfNode[Start] != INDEX_NONE) { continue; }
		// Racine : de préférence une machine ou un refroidisseur (les câbles n'ont pas de débit en racine).
		const int32 NetIndex = Networks.AddDefaulted();
		FPFThermalNetwork& Net = Networks[NetIndex];

		const int32 OrderBegin = Order.Num();
		Order.Add(Start);
		NetworkOfNode[Start] = NetIndex;
		for (int32 Cursor = OrderBegin; Cursor < Order.Num(); ++Cursor)
		{
			const int32 Current = Order[Cursor];
			for (const int32 Next : Nodes[Current].Links)
			{
				if (NetworkOfNode[Next] != INDEX_NONE) { continue; }
				NetworkOfNode[Next] = NetIndex;
				Parent[Next] = Current;
				Order.Add(Next);
			}
		}

		// Bilan du réseau
		TArray<int32, TInlineAllocator<2>> ReservoirNodes;
		float SmallestCable = TNumericLimits<float>::Max();
		for (int32 Cursor = OrderBegin; Cursor < Order.Num(); ++Cursor)
		{
			const FNode& Node = Nodes[Order[Cursor]];
			switch (Node.Kind)
			{
			case ENodeKind::Machine: Net.Demand += Node.Value; Net.Machines.Add(Cast<AFGBuildableFactory>(Node.Actor)); break;
			case ENodeKind::Cooler:  Net.Supply += Node.Value; Net.Coolers.Add(Cast<AFGBuildableFactory>(Node.Actor)); break;
			case ENodeKind::Cable:
				++Net.CableCount;
				SmallestCable = FMath::Min(SmallestCable, static_cast<APFThermalCable*>(Node.Actor)->GetMaxHeatFlow());
				break;
			case ENodeKind::Reservoir: ReservoirNodes.Add(Order[Cursor]); break;
			default: break;
			}
		}

		// Réservoirs de froid (2026-12-14) : les machines n'ont besoin que du froid qui les garde sous
		// ColdReservoirMachineTarget (pas de perte de rendement en dessous). Le reste est mis en réserve ;
		// quand ça ne suffit plus, la réserve comble le manque. Les centrales à fusion veulent tout leur froid.
		// Chaque machine reçoit une part proportionnelle à sa chaleur : la machine la plus chaude fixe la part
		// minimale f telle que Ambiant + Chaleur × (1 - f) <= cible.
		// Thermostat (24/12) : même calcul pour les refroidisseurs, avec une cible plus basse (ThermostatTarget) : Wanted.
		const float MachineDemand = Net.Demand;
		float Needed = MachineDemand;
		float Wanted = MachineDemand;
		if (MachineDemand > KINDA_SMALL_NUMBER)
		{
			bool bNeedsAll = false;
			float HottestHeat = 0.f;
			for (int32 Cursor = OrderBegin; Cursor < Order.Num(); ++Cursor)
			{
				const FNode& Node = Nodes[Order[Cursor]];
				if (Node.Kind != ENodeKind::Machine || Node.Value <= KINDA_SMALL_NUMBER) { continue; }
				if (Cast<APFFusionReactor>(Node.Actor)) { bNeedsAll = true; break; }
				HottestHeat = FMath::Max(HottestHeat, Node.Value);
			}
			if (!bNeedsAll)
			{
				auto ShareFor = [HottestHeat](float Target)
				{
					return HottestHeat > KINDA_SMALL_NUMBER ? FMath::Clamp(1.f - (Target - PFBalance::AmbientTemp) / HottestHeat, 0.f, 1.f) : 0.f;
				};
				Needed = ShareFor(PFBalance::ColdReservoirMachineTarget) * MachineDemand;
				Wanted = ShareFor(PFBalance::ThermostatTarget) * MachineDemand;
			}
		}
		// Débit que le réservoir ne doit pas faire dépasser (plus petit câble du réseau, avec une marge),
		// sauf si les refroidisseurs seuls font déjà plus : alors il n'ajoute rien au-delà de ce débit-là.
		const float CoolerSupply = Net.Supply;
		const float FlowWithoutReservoir = FMath::Min(Wanted, CoolerSupply);
		const float FlowLimit = FMath::Max(SmallestCable * PFBalance::ColdReservoirCableMargin, FlowWithoutReservoir);
		float Taken = 0.f;
		float Given = 0.f;
		for (const int32 R : ReservoirNodes)
		{
			FNode& Node = Nodes[R];
			APFColdReservoir* Reservoir = static_cast<APFColdReservoir*>(Node.Actor);
			const float Gap = Needed - Net.Supply;           // Supply compte déjà ce que les réservoirs précédents rendent
			const float Surplus = Net.Supply - Wanted - Taken; // froid dont les machines n'ont pas besoin, pas encore stocké
			if (Gap > KINDA_SMALL_NUMBER)
			{
				const float Give = FMath::Max(0.f, FMath::Min3(Gap, Reservoir->GetAvailableRelease(Dt), FlowLimit - Net.Supply));
				Node.Value = -Give;
				Net.Supply += Give;
				Given += Give;
			}
			else if (Surplus > KINDA_SMALL_NUMBER)
			{
				// Ce qui sort des refroidisseurs = froid des machines + charge des réservoirs. Si leur total tient dans la limite,
				// prendre pour le réservoir ne surcharge aucun câble ; sinon il ne prend que la place qui reste.
				const float CableRoom = Net.Supply <= FlowLimit ? Surplus : FlowLimit - Wanted - Taken;
				const float Take = FMath::Max(0.f, FMath::Min3(Surplus, Reservoir->GetAvailableCharge(Dt), CableRoom));
				Node.Value = Take;
				Net.Demand += Take;
				Taken += Take;
			}
			Node.Net = Node.Value;
			Reservoir->ApplyExchange(Node.Value, Dt, HasAuthority());
		}
		// Froid qui va réellement aux machines : ce qu'elles demandent (thermostat), dans la limite de ce qui est disponible.
		const float MachineFlow = FMath::Clamp(Net.Supply - Taken, 0.f, Wanted);
		Net.Flow = MachineFlow + Taken;
		// Part de sa capacité que chaque refroidisseur donne : son électricité et son fluide la suivent.
		const float CoolerShare = CoolerSupply > KINDA_SMALL_NUMBER ? FMath::Clamp((Net.Flow - Given) / CoolerSupply, 0.f, 1.f) : 0.f;

		// Chaque machine reçoit une part proportionnelle à sa chaleur, chaque refroidisseur fournit
		// une part proportionnelle à sa capacité. Une machine seule (sans câble) ne reçoit rien.
		for (int32 Cursor = OrderBegin; Cursor < Order.Num(); ++Cursor)
		{
			FNode& Node = Nodes[Order[Cursor]];
			if (Node.Kind == ENodeKind::Machine && MachineDemand > KINDA_SMALL_NUMBER)
			{
				const float Received = Node.Value * MachineFlow / MachineDemand;
				Node.Net = Received;
				if (Received > 0.f) { OutCooling.Add(Cast<AFGBuildableFactory>(Node.Actor), Received); }
			}
			else if (Node.Kind == ENodeKind::Cooler)
			{
				Node.Net = -Node.Value * CoolerShare;
				if (HasAuthority()) { PFSetThermostat(static_cast<AFGBuildableFactory*>(Node.Actor), CoolerShare); }
			}
		}

		for (int32 Cursor = OrderBegin; Cursor < Order.Num(); ++Cursor)
		{
			NetworkIndex.Add(TWeakObjectPtr<const AActor>(Nodes[Order[Cursor]].Actor), NetIndex);
		}
	}

	// ---- 4. Débit de chaque câble : ce qui traverse le câble dans l'arbre de parcours.
	// Somme des bilans de tout ce qui est « derrière » le câble (ses descendants).
	// Une boucle ne double pas la capacité : seul le chemin du parcours compte.
	TArray<float> Subtree;
	Subtree.SetNumZeroed(Nodes.Num());
	for (int32 Cursor = Order.Num() - 1; Cursor >= 0; --Cursor)
	{
		const int32 Node = Order[Cursor];
		Subtree[Node] += Nodes[Node].Net;
		if (Parent[Node] != INDEX_NONE) { Subtree[Parent[Node]] += Subtree[Node]; }
	}
	for (int32 Index = 0; Index < Nodes.Num(); ++Index)
	{
		if (Nodes[Index].Kind != ENodeKind::Cable) { continue; }
		APFThermalCable* Cable = static_cast<APFThermalCable*>(Nodes[Index].Actor);
		// Racine du parcours : le flux qui la traverse est celui de son plus gros sous-arbre.
		float Flow = FMath::Abs(Subtree[Index]);
		if (Parent[Index] == INDEX_NONE)
		{
			Flow = 0.f;
			for (const int32 Child : Nodes[Index].Links) { if (Parent[Child] == Index) { Flow = FMath::Max(Flow, FMath::Abs(Subtree[Child])); } }
		}
		if (HasAuthority()) { Cable->ServerUpdateCharge(Flow, Dt); }
		else { Cable->SetHeatFlow(Flow); }
	}

	// Les câbles en surcharge se refroidissent aussi (serveur).
	if (HasAuthority())
	{
		for (APFThermalCable* Cable : Cables)
		{
			if (IsValid(Cable) && Cable->IsOverloaded()) { Cable->ServerUpdateCharge(0.f, Dt); }
		}
	}
}
