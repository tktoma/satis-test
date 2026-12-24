#pragma once

#include "CoreMinimal.h"
#include "Hologram/FGPipelineHologram.h"
#include "PFUpgrade.generated.h"

class AFGBuildable;
class AFGBuildablePipeBase;
class APFThermalCable;

/**
 * Remplacement sur place (2026-12-23, tktoma : « reprendre la logique du jeu où on peut poser au même endroit une machine, un câble ou un
 * tuyau du niveau supérieur ou inférieur »). Le jeu fait le reste : coût du nouveau, puis l'ancien est démonté et rendu à l'inventaire.
 *  - câbles thermiques Mk1 / Mk2 / Mk3 : APFThermalCableHologram (parent de Holo_CableThermique, mis par Outils/pf_remplacement.py) ;
 *  - modules de foreuse et d'extracteur : APFDrillModuleHologram ;
 *  - foreuses Mk1-Mk3 <-> foreuse laser, extracteur <-> extracteur laser, tuyau Mk3 : l'hologramme du jeu, complété par un hook quand il refuse.
 */
struct PROJETFUSION_API FPFUpgrade
{
	static void InstallHooks();
	/** Serveur, à chaque image : rebranche ce que le jeu n'a pas repris après un remplacement d'extracteur (câbles thermiques, tuyaux, module). */
	static void Tick(UWorld* World);
	/** Passe les tapis et tuyaux de l'ancien bâtiment au nouveau, pour les sorties qui sont au même endroit. Renvoie le nombre de raccords perdus. */
	static int32 TransferConnections(AFGBuildable* Old, AFGBuildable* New);

	/** L'hologramme de tuyau / câble prend le tracé de celui qu'on vise ; ses supports sont mis de côté. */
	static void EnterSpline(AFGPipelineHologram* Hologram, const AFGBuildablePipeBase* Target);
	/** Remet l'hologramme comme avant (on ne vise plus un tuyau à remplacer). */
	static void LeaveSpline(AFGPipelineHologram* Hologram);
};

/** Hologramme des câbles thermiques : comme celui des tuyaux, et on peut viser un câble d'un autre niveau pour le remplacer. */
UCLASS()
class PROJETFUSION_API APFThermalCableHologram : public AFGPipelineHologram
{
	GENERATED_BODY()
public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool TryUpgrade(const FHitResult& hitResult) override;
	virtual AActor* GetUpgradedActor() const override;
	virtual bool IsValidHitResult(const FHitResult& hitResult) const override;
	virtual void OnInvalidHitResult() override;
	virtual bool DoMultiStepPlacement(bool isInputFromARelease) override;
	virtual bool CanTakeNextBuildStep() const override;
	virtual void PostHologramPlacement(const FHitResult& hitResult, bool callForChildren) override;
	virtual void GetIgnoredClearanceActors(TSet<AActor*>& ignoredActors) const override;
	virtual bool ShouldIgnoreClearanceCheckForActor(AActor* actor) const override;

protected:
	virtual void CheckValidPlacement() override;
	void ClearUpgrade();

	/** Câble remplacé. CustomSerialization : envoyé au serveur avec la demande de construction, comme pour les tuyaux du jeu. */
	UPROPERTY(Replicated, CustomSerialization)
	TObjectPtr<APFThermalCable> UpgradedCable;
};
