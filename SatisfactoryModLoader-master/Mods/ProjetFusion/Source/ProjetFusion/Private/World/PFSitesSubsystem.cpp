#include "World/PFSitesSubsystem.h"
#include "World/PFHeliumVent.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Content/PFItems.h"
#include "PFBalance.h"
#include "Subsystem/SubsystemActorManager.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Resources/FGResourceNodeBase.h"

namespace
{
	FString DescribeMeshes(const AActor* Actor)
	{
		FString Text;
		TInlineComponentArray<UActorComponent*> Components(Actor);
		for (const UActorComponent* Component : Components)
		{
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
			Text += FString::Printf(TEXT(" [%s %s%s]"), *Component->GetClass()->GetName(), *Component->GetName(),
				Mesh ? *FString::Printf(TEXT(" mesh=%s collision=%s"), *GetNameSafe(Mesh->GetStaticMesh()), *Mesh->GetCollisionProfileName().ToString()) : TEXT(""));
		}
		return Text;
	}

	/** Accès aux membres protégés des gisements du jeu. Jamais instanciée. */
	struct FPFNodeAccess : public AFGResourceNode
	{
		static void SetupComponents(AFGResourceNode* Node, UMaterial* DecalMaterial)
		{
			Node->*(&FPFNodeAccess::mAllowDecal) = true;
			(Node->*(&FPFNodeAccess::ConditionallySetupComponents))(true, DecalMaterial);
		}
		static bool HasBox(const AFGResourceNode* Node) { return Node->*(&FPFNodeAccess::mBoxComponent) != nullptr; }
		static UBoxComponent* GetBox(AFGResourceNode* Node) { return Node->*(&FPFNodeAccess::mBoxComponent); }
	};

	/**
	 * Zone de récolte à la main = boîte du gisement. Le jeu la fait petite (place pour une seule foreuse portable,
	 * 2026-12-10) : on l'agrandit à toute la roche, pour pouvoir viser n'importe où dessus.
	 */
	void FitBoxToRock(AFGResourceNode* Node, const AActor* Rock)
	{
		UBoxComponent* Box = FPFNodeAccess::GetBox(Node);
		if (!Box || !Rock) { return; }
		const FBox Bounds = Rock->GetComponentsBoundingBox(true);
		if (!Bounds.IsValid) { return; }
		const FVector Extent = Bounds.GetExtent();
		const FVector Old = Box->GetUnscaledBoxExtent();
		Box->SetBoxExtent(FVector(FMath::Max(Old.X, Extent.X * 0.9f), FMath::Max(Old.Y, Extent.Y * 0.9f), FMath::Max(Old.Z, Extent.Z)));
		Box->SetWorldLocation(FVector(Node->GetActorLocation().X, Node->GetActorLocation().Y, Bounds.GetCenter().Z));
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s : zone de récolte %s -> %s"), *Node->GetName(), *Old.ToCompactString(), *Box->GetUnscaledBoxExtent().ToCompactString());
	}

	static const FName PFNodeVisualTag(TEXT("PFNodeVisual"));

	/**
	 * Un gisement du jeu n'a pas de forme : sa roche est un objet séparé du décor (AFGNodeMeshActor), et sans roche le jeu
	 * lui donne une marque au sol + une boîte de collision (visée par la foreuse) au moment de la mise en place.
	 * Créé en cours de partie, il n'avait ni l'un ni l'autre (log 2026-12-09 16:22) : on appelle la fonction du jeu,
	 * puis on pose une copie de la roche d'un vrai gisement, sans collision, pour qu'on le voie.
	 */
	void SetupNode(UWorld* World, AFGResourceNode* Node)
	{
		if (!World || !Node) { return; }

		// 1. Marque au sol + boîte de collision (fonction du jeu). Matériau de marque : le sien, sinon celui d'un vrai gisement.
		if (!FPFNodeAccess::HasBox(Node))
		{
			UMaterial* Decal = Node->GetDecalMaterial();
			for (TActorIterator<AFGResourceNode> It(World); It && !Decal; ++It)
			{
				if (*It != Node) { Decal = It->GetDecalMaterial(); }
			}
			FPFNodeAccess::SetupComponents(Node, Decal);
		}

		// 2. Roche visible (sans collision), une seule par gisement.
		const FVector Here = Node->GetActorLocation();
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(PFNodeVisualTag) && FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(100.f))
			{
				UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] %s :%s (roche déjà là)"), *Node->GetName(), *DescribeMeshes(Node));
				FitBoxToRock(Node, *It);
				return;
			}
		}
		const UStaticMeshComponent* Source = nullptr;
		for (TActorIterator<AFGNodeMeshActor> It(World); It && !Source; ++It)
		{
			const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
			if (Mesh && Mesh->GetStaticMesh()) { Source = Mesh; }
		}
		if (Source)
		{
			// Roche du jeu (AFGNodeMeshActor) reliée au gisement, avec la même collision qu'une vraie roche : comme sur un
			// gisement de la carte, on marche dessus, on la vise pour miner à la main et la foreuse s'y accroche
			// (2026-12-10 : sans collision, on traversait la roche, la récolte à la main ratait selon l'angle et la foreuse ne se posait pas).
			const FTransform Transform(FRotator::ZeroRotator, Here, Source->GetComponentScale());
			AFGNodeMeshActor* Visual = World->SpawnActorDeferred<AFGNodeMeshActor>(AFGNodeMeshActor::StaticClass(), Transform, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Visual)
			{
				Visual->mNodeActor = Node;
				Visual->Tags.Add(PFNodeVisualTag);
				UStaticMeshComponent* Mesh = Visual->GetStaticMeshComponent();
				Mesh->SetMobility(EComponentMobility::Movable);
				Visual->FinishSpawning(Transform);
				Mesh->SetStaticMesh(Source->GetStaticMesh());
				for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index) { Mesh->SetMaterial(Index, Source->GetMaterial(Index)); }
				Mesh->SetCollisionProfileName(Source->GetCollisionProfileName());
				Mesh->SetCollisionEnabled(Source->GetCollisionEnabled());
				Visual->SetNodeActor(Node);
				FitBoxToRock(Node, Visual);
				UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s : roche %s posée (collision %s)"), *Node->GetName(),
					*GetNameSafe(Source->GetStaticMesh()), *Source->GetCollisionProfileName().ToString());
			}
		}
		UE_LOG(LogProjetFusion, Verbose, TEXT("[Gisement] %s :%s, roche %s"), *Node->GetName(), *DescribeMeshes(Node),
			Source ? *GetNameSafe(Source->GetStaticMesh()) : TEXT("AUCUNE (pas de gisement de la carte à copier)"));
	}
}

static const TCHAR* PFSitesSection = TEXT("ProjetFusion.Sites");
static const TCHAR* PFSitesKey = TEXT("Site");
static const TCHAR* PFResourceNodeClass = TEXT("/Game/FactoryGame/Resource/BP_ResourceNode.BP_ResourceNode_C");
static const TCHAR* PFHeliumVentBP = TEXT("/ProjetFusion/World/BP_HeliumVent.BP_HeliumVent_C");
/** Deux sites plus proches que ça sont considérés comme identiques (cm). */
static constexpr float PFSameSiteDistance = 300.f;

APFSitesSubsystem::APFSitesSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer;
}

APFSitesSubsystem* APFSitesSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	return Manager ? Manager->GetSubsystemActor<APFSitesSubsystem>() : nullptr;
}

void APFSitesSubsystem::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) { return; }

	// On attend que la sauvegarde soit chargée, pour ne pas recréer des gisements déjà présents.
	// Puis toutes les 15 s : un site loin du joueur (terrain pas encore chargé) est posé quand on s'en approche.
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &APFSitesSubsystem::SpawnAll, 15.f, true, 5.f);
}

void APFSitesSubsystem::SpawnAll()
{
	int32 Spawned = 0;
	for (const FPFSite& Site : GetBuiltInSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	for (const FPFSite& Site : LoadRememberedSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	if (Spawned > 0) { UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %d site(s) posé(s)"), Spawned); }
}

bool APFSitesSubsystem::AddSite(const FPFSite& Site, bool bRemember)
{
	const bool bSpawned = SpawnSite(Site);
	if (bSpawned && bRemember) { RememberSite(Site); }
	return bSpawned;
}

bool APFSitesSubsystem::SpawnSite(const FPFSite& Site)
{
	UWorld* World = GetWorld();
	if (!World) { return false; }
	const float SameSq = FMath::Square(PFSameSiteDistance);

	// Posé au sol : une position relevée sur une carte (ou celle du joueur) peut être un peu au-dessus ou en dessous.
	// Les comparaisons « même site » se font à plat (X, Y) pour ne pas dépendre de cette hauteur.
	// On cherche le sol de 3 m au-dessus à 20 m en dessous ; sans sol trouvé (terrain pas encore chargé), on garde la hauteur donnée.
	FVector Location = Site.Location;
	// Traces par type d'objet « décor fixe » : ni le joueur ni les véhicules ne sont pris pour le sol.
	// Hauteur inconnue (position relevée sur une carte en X, Y seulement) : premier sol trouvé à la verticale.
	// Terrain pas encore chargé (loin du joueur) : rien ici, nouvel essai dans 15 s.
	if (FMath::IsNearlyEqual(Site.Location.Z, PFSiteAutoZ))
	{
		for (TActorIterator<AFGResourceNode> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { return false; }
		}
		FHitResult Ground;
		FCollisionQueryParams GroundParams(TEXT("PFSiteGroundAuto"), false);
		if (!World->LineTraceSingleByObjectType(Ground, FVector(Location.X, Location.Y, 300000.f), FVector(Location.X, Location.Y, -300000.f), FCollisionObjectQueryParams(ECC_WorldStatic), GroundParams))
		{
			return false;
		}
		Location = Ground.ImpactPoint;
	}
	else
	{
		FHitResult Ground;
		FCollisionQueryParams GroundParams(TEXT("PFSiteGround"), false);
		if (World->LineTraceSingleByObjectType(Ground, Location + FVector(0.f, 0.f, 300.f), Location - FVector(0.f, 0.f, 2000.f), FCollisionObjectQueryParams(ECC_WorldStatic), GroundParams))
		{
			Location = Ground.ImpactPoint;
		}
	}
	const FTransform Transform(FRotator::ZeroRotator, Location);

	if (Site.Kind == EPFSiteKind::Helium)
	{
		for (TActorIterator<APFHeliumVent> It(World); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { return false; }
		}
		UClass* VentClass = LoadClass<APFHeliumVent>(nullptr, PFHeliumVentBP, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!VentClass) { VentClass = APFHeliumVent::StaticClass(); }
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<APFHeliumVent>(VentClass, Transform, Params) != nullptr;
	}

	for (TActorIterator<AFGResourceNode> It(World); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq)
		{
			// Gisement déjà là (sauvegardé avec la partie) : on lui redonne sa ressource, sa boîte et sa roche.
			if (!It->GetResourceClass()) { RepairNodeResource(*It); }
			const TSubclassOf<UFGResourceDescriptor> Existing = It->GetResourceClass();
			if (Existing == UPFDesc_Lithium::StaticClass() || Existing == UPFDesc_TerresRares::StaticClass()) { SetupNode(World, *It); }
			return false;
		}
	}

	UClass* NodeClass = LoadClass<AFGResourceNode>(nullptr, PFResourceNodeClass);
	if (!NodeClass)
	{
		UE_LOG(LogProjetFusion, Error, TEXT("Classe de gisement introuvable : %s"), PFResourceNodeClass);
		return false;
	}

	const TSubclassOf<UFGResourceDescriptor> Resource = (Site.Kind == EPFSiteKind::Lithium)
		? TSubclassOf<UFGResourceDescriptor>(UPFDesc_Lithium::StaticClass())
		: TSubclassOf<UFGResourceDescriptor>(UPFDesc_TerresRares::StaticClass());

	AFGResourceNode* Node = World->SpawnActorDeferred<AFGResourceNode>(NodeClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Node) { return false; }
	Node->InitResource(Resource, RA_Infinite, Site.Purity);
	// La sauvegarde ne garde que la ressource « de remplacement » : sans elle, le gisement revient vide au chargement.
	Node->SetResourceClassOverride(Resource);
	Node->FinishSpawning(Transform);
	SetupNode(World, Node);
	return true;
}

void APFSitesSubsystem::RepairNodeResource(AFGResourceNode* Node)
{
	if (!Node || Node->GetResourceClass()) { return; }
	EPFSiteKind Kind = EPFSiteKind::Lithium;
	float BestSq = FMath::Square(PFSameSiteDistance);
	for (const FPFSite& Site : GetDefault<APFSitesSubsystem>()->GetAllSites())
	{
		const float DistSq = FVector::DistSquared2D(Site.Location, Node->GetActorLocation()); // à plat : le gisement est posé au sol
		if (Site.Kind != EPFSiteKind::Helium && DistSq <= BestSq) { BestSq = DistSq; Kind = Site.Kind; }
	}
	const TSubclassOf<UFGResourceDescriptor> Resource = (Kind == EPFSiteKind::TerresRares)
		? TSubclassOf<UFGResourceDescriptor>(UPFDesc_TerresRares::StaticClass())
		: TSubclassOf<UFGResourceDescriptor>(UPFDesc_Lithium::StaticClass());
	Node->SetResourceClass(Resource);
	Node->SetResourceClassOverride(Resource);
	UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %s revenu de la sauvegarde sans ressource : %s rendu"), *Node->GetName(), *GetNameSafe(Resource));
}

// -------------------------------------------------------- Liste (/pf_tp)
TArray<FPFSite> APFSitesSubsystem::GetAllSites() const
{
	TArray<FPFSite> All = GetBuiltInSites();
	All.Append(LoadRememberedSites());
	return All;
}

FVector APFSitesSubsystem::GetSiteViewPoint(const FPFSite& Site) const
{
	if (UWorld* World = GetWorld())
	{
		const float SameSq = FMath::Square(PFSameSiteDistance);
		if (Site.Kind == EPFSiteKind::Helium)
		{
			for (TActorIterator<APFHeliumVent> It(World); It; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { return It->GetActorLocation(); }
			}
		}
		else
		{
			for (TActorIterator<AFGResourceNode> It(World); It; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { return It->GetActorLocation(); }
			}
		}
	}
	// Pas encore posé : sa position, ou très haut si la hauteur est inconnue (on tombe jusqu'au sol, le gisement apparaît dans les 15 s).
	return FMath::IsNearlyEqual(Site.Location.Z, PFSiteAutoZ) ? FVector(Site.Location.X, Site.Location.Y, 60000.f) : Site.Location;
}

// -------------------------------------------------------- Retrait (/pf_retirer)
int32 APFSitesSubsystem::RemoveSites(const FVector& Where, float Radius, bool bAll, TArray<FString>& OutLines)
{
	UWorld* World = GetWorld();
	if (!World) { return 0; }
	const float SameSq = FMath::Square(PFSameSiteDistance);

	// Sites à retirer : ceux mémorisés (pf_ajouter), le plus proche ou tous.
	TArray<FPFSite> Remembered = LoadRememberedSites();
	TArray<int32> Targets;
	if (bAll)
	{
		for (int32 Index = 0; Index < Remembered.Num(); ++Index) { Targets.Add(Index); }
	}
	else
	{
		int32 Best = INDEX_NONE;
		float BestSq = FMath::Square(Radius);
		for (int32 Index = 0; Index < Remembered.Num(); ++Index)
		{
			const float DistSq = FVector::DistSquared2D(Remembered[Index].Location, Where);
			if (DistSq <= BestSq) { BestSq = DistSq; Best = Index; }
		}
		if (Best != INDEX_NONE) { Targets.Add(Best); }
		else
		{
			for (const FPFSite& Site : GetBuiltInSites())
			{
				if (FVector::DistSquared2D(Site.Location, Where) <= FMath::Square(Radius))
				{
					OutLines.Add(TEXT("Le site proche fait partie du mod (liste intégrée, PFSites.cpp) : il faut le retirer du code."));
					break;
				}
			}
		}
	}

	TArray<int32> Removed;
	for (const int32 Index : Targets)
	{
		const FPFSite& Site = Remembered[Index];
		const FString Name = FString::Printf(TEXT("%s (%.0f, %.0f)"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y);

		if (Site.Kind == EPFSiteKind::Helium)
		{
			for (TActorIterator<APFHeliumVent> It(World); It; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { It->Destroy(); }
			}
		}
		else
		{
			AFGResourceNode* Node = nullptr;
			for (TActorIterator<AFGResourceNode> It(World); It && !Node; ++It)
			{
				if (FVector::DistSquared2D(It->GetActorLocation(), Site.Location) <= SameSq) { Node = *It; }
			}
			if (Node)
			{
				// Une foreuse posée dessus planterait sans son gisement : il faut la démonter d'abord.
				bool bHasMiner = false;
				for (TActorIterator<AFGBuildableResourceExtractor> It(World); It && !bHasMiner; ++It)
				{
					bHasMiner = It->GetExtractableResource().GetObject() == Node;
				}
				if (bHasMiner)
				{
					OutLines.Add(FString::Printf(TEXT("%s : démonte d'abord la foreuse posée dessus."), *Name));
					continue;
				}
				const FVector Here = Node->GetActorLocation();
				for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
				{
					if (It->ActorHasTag(PFNodeVisualTag) && FVector::DistSquared2D(It->GetActorLocation(), Here) < FMath::Square(100.f)) { It->Destroy(); }
				}
				Node->Destroy();
			}
		}
		Removed.Add(Index);
		OutLines.Add(FString::Printf(TEXT("Site %s retiré."), *Name));
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] site %s retiré (pf_retirer)"), *Name);
	}

	// Config : on réécrit la liste sans les sites retirés.
	if (Removed.Num() > 0)
	{
		TArray<FString> Lines;
		for (int32 Index = 0; Index < Remembered.Num(); ++Index)
		{
			if (Removed.Contains(Index)) { continue; }
			const FPFSite& Site = Remembered[Index];
			Lines.Add(FString::Printf(TEXT("%s;%.0f;%.0f;%.0f;%d"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y, Site.Location.Z, static_cast<int32>(Site.Purity)));
		}
		GConfig->SetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	return Removed.Num();
}

// -------------------------------------------------------- Sites mémorisés
TArray<FPFSite> APFSitesSubsystem::LoadRememberedSites() const
{
	TArray<FPFSite> Result;
	TArray<FString> Lines;
	GConfig->GetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	for (const FString& Line : Lines)
	{
		TArray<FString> Parts;
		Line.ParseIntoArray(Parts, TEXT(";"));
		if (Parts.Num() != 5) { continue; }
		FPFSite Site;
		if (!KindFromString(Parts[0], Site.Kind)) { continue; }
		Site.Location = FVector(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]));
		Site.Purity = static_cast<EResourcePurity>(FMath::Clamp(FCString::Atoi(*Parts[4]), 0, 2));
		Result.Add(Site);
	}
	return Result;
}

void APFSitesSubsystem::RememberSite(const FPFSite& Site) const
{
	TArray<FString> Lines;
	GConfig->GetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	Lines.Add(FString::Printf(TEXT("%s;%.0f;%.0f;%.0f;%d"), *KindToString(Site.Kind), Site.Location.X, Site.Location.Y, Site.Location.Z, static_cast<int32>(Site.Purity)));
	GConfig->SetArray(PFSitesSection, PFSitesKey, Lines, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

FString APFSitesSubsystem::KindToString(EPFSiteKind Kind)
{
	switch (Kind)
	{
	case EPFSiteKind::Lithium: return TEXT("lithium");
	case EPFSiteKind::TerresRares: return TEXT("terresrares");
	case EPFSiteKind::Helium: return TEXT("helium");
	}
	return TEXT("lithium");
}

bool APFSitesSubsystem::KindFromString(const FString& Text, EPFSiteKind& OutKind)
{
	const FString Lower = Text.ToLower();
	if (Lower == TEXT("lithium")) { OutKind = EPFSiteKind::Lithium; return true; }
	if (Lower == TEXT("terresrares") || Lower == TEXT("terres_rares")) { OutKind = EPFSiteKind::TerresRares; return true; }
	if (Lower == TEXT("helium") || Lower == TEXT("hélium")) { OutKind = EPFSiteKind::Helium; return true; }
	return false;
}
