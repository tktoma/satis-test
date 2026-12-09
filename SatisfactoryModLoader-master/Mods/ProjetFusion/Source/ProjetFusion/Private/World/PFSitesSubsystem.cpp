#include "World/PFSitesSubsystem.h"
#include "World/PFHeliumVent.h"
#include "Content/PFItems.h"
#include "PFBalance.h"
#include "Subsystem/SubsystemActorManager.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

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

	/**
	 * Un gisement créé en jeu n'a pas la roche du décor de la carte : invisible et sans prise pour la foreuse.
	 * On copie les meshes (forme, matériaux, collision) d'un vrai gisement de la carte.
	 */
	void CopyNodeLook(UWorld* World, AFGResourceNode* Node)
	{
		AFGResourceNode* Template = nullptr;
		for (TActorIterator<AFGResourceNode> It(World); It && !Template; ++It)
		{
			if (*It == Node) { continue; }
			TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
			for (const UStaticMeshComponent* Mesh : Meshes)
			{
				if (Mesh && Mesh->GetStaticMesh()) { Template = *It; break; }
			}
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] créé %s :%s"), *Node->GetName(), *DescribeMeshes(Node));
		if (!Template)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Gisement] aucun gisement de la carte avec un mesh à copier : le nouveau gisement reste invisible"));
			return;
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] modèle %s :%s"), *Template->GetName(), *DescribeMeshes(Template));

		TInlineComponentArray<UStaticMeshComponent*> TemplateMeshes(Template);
		int32 Copied = 0;
		for (const UStaticMeshComponent* Source : TemplateMeshes)
		{
			if (!Source || !Source->GetStaticMesh()) { continue; }
			UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(Node);
			Copy->SetStaticMesh(Source->GetStaticMesh());
			for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index) { Copy->SetMaterial(Index, Source->GetMaterial(Index)); }
			Copy->SetCollisionProfileName(Source->GetCollisionProfileName());
			Copy->SetupAttachment(Node->GetRootComponent());
			Copy->SetRelativeTransform(Source->GetRelativeTransform());
			Copy->RegisterComponent();
			Node->AddInstanceComponent(Copy);
			++Copied;
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Gisement] %d mesh(es) copié(s) de %s"), Copied, *Template->GetName());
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
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &APFSitesSubsystem::SpawnAll, 5.f, false);
}

void APFSitesSubsystem::SpawnAll()
{
	int32 Spawned = 0;
	for (const FPFSite& Site : GetBuiltInSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	for (const FPFSite& Site : LoadRememberedSites()) { Spawned += SpawnSite(Site) ? 1 : 0; }
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : %d site(s) posé(s)"), Spawned);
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
	const FTransform Transform(FRotator::ZeroRotator, Site.Location);

	if (Site.Kind == EPFSiteKind::Helium)
	{
		for (TActorIterator<APFHeliumVent> It(World); It; ++It)
		{
			if (FVector::DistSquared(It->GetActorLocation(), Site.Location) <= SameSq) { return false; }
		}
		UClass* VentClass = LoadClass<APFHeliumVent>(nullptr, PFHeliumVentBP, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!VentClass) { VentClass = APFHeliumVent::StaticClass(); }
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<APFHeliumVent>(VentClass, Transform, Params) != nullptr;
	}

	for (TActorIterator<AFGResourceNode> It(World); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Site.Location) <= SameSq) { return false; }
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
	Node->FinishSpawning(Transform);
	CopyNodeLook(World, Node);
	return true;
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
