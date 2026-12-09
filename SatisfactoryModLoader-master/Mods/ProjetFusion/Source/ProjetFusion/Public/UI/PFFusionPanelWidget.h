#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFFusionPanelWidget.generated.h"

class APFFusionReactor;
class UTextBlock;
class UProgressBar;

/**
 * Panneau d'informations de la centrale à fusion, ajouté DANS l'écran de générateur du jeu (Widget_Generator)
 * grâce au hook de widget de SML (/ProjetFusion/UI/WBH_Fusion). L'écran du jeu reste complet.
 *
 * Il retrouve tout seul la centrale affichée et se masque sur les autres générateurs.
 * Toute la logique est ici : le Blueprint (BPW_FusionPanel) ne fait que la mise en page. Widgets reconnus par leur nom :
 *  - InfoText (Text) : plasma, hélium réellement présent, pastilles, production ;
 *  - IgnitionBar (Progress Bar, facultatif) : progression de l'allumage (pleine quand le plasma est allumé).
 */
UCLASS(Abstract, Blueprintable)
class PROJETFUSION_API UPFFusionPanelWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Centrale affichée (nulle sur un autre générateur). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Centrale")
	APFFusionReactor* GetReactor() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> IgnitionBar;

private:
	AActor* FindInteractActor() const;

	TWeakObjectPtr<AActor> Shown;
	float SearchTimer = 0.f;
};
