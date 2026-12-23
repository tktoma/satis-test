#pragma once

#include "CoreMinimal.h"
#include "FGSaveInterface.h"
#include "Resources/FGItemDescriptor.h"
#include "Subsystem/ModSubsystem.h"
#include "PFPortFilterSubsystem.generated.h"

class AFGBuildableTrainPlatformCargo;
class UFGFactoryConnectionComponent;

/** Choix d'un quai : la ressource de chaque sortie (vide = ordre de l'inventaire). */
USTRUCT()
struct FPFPortFilter
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TObjectPtr<AFGBuildableTrainPlatformCargo> Platform = nullptr;

	/** Une case par sortie, dans l'ordre des noms Output0, Output1, Output2, Output3. */
	UPROPERTY(SaveGame)
	TArray<TSubclassOf<UFGItemDescriptor>> Items;
};

/**
 * Quai de fret Mk2 (2026-12-23, tktoma : « que l'on puisse choisir quelle ressource sort sur chaque port, rien choisi dans l'ordre de
 * l'inventaire »). Les choix sont sauvegardés et répliqués ; le réglage se fait dans la fenêtre du quai (PFPortFilterWidget).
 * Les tapis demandent leurs objets depuis les threads de l'usine : ils lisent une copie protégée des choix (voir le .cpp).
 */
UCLASS()
class PROJETFUSION_API APFPortFilterSubsystem : public AModSubsystem, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	static constexpr int32 NumPorts = 4;

	APFPortFilterSubsystem();
	static APFPortFilterSubsystem* Get(const UObject* WorldContext);
	static void InstallHooks();

	/** Quai concerné : le quai de fret Mk2 (le quai à fluide ne contient qu'un fluide à la fois). */
	static bool IsSupported(const AActor* Platform);
	/** Les 4 sorties, dans l'ordre Output0 à Output3 (nullptr si l'une manque). */
	static void GetOutputs(const AFGBuildableTrainPlatformCargo* Platform, UFGFactoryConnectionComponent* (&OutPorts)[NumPorts]);

	TSubclassOf<UFGItemDescriptor> GetFilter(const AFGBuildableTrainPlatformCargo* Platform, int32 Port) const;
	/** Hôte seulement (les autres joueurs passent par UPFRemoteCallObject). Item vide : ordre de l'inventaire. */
	void SetFilter(AFGBuildableTrainPlatformCargo* Platform, int32 Port, TSubclassOf<UFGItemDescriptor> Item);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override { RemoveGone(); }
	virtual void PostSaveGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 saveVersion, int32 gameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& out_dependentObjects) override {}
	virtual bool ShouldSave_Implementation() const override { return true; }
	virtual bool NeedTransform_Implementation() override { return false; }

private:
	/** Oublie les quais démontés. */
	void RemoveGone();
	/** Recopie les choix pour les threads de l'usine. */
	void Publish() const;

	UPROPERTY(SaveGame, Replicated)
	TArray<FPFPortFilter> Filters;

	FTimerHandle CleanTimer;
};
