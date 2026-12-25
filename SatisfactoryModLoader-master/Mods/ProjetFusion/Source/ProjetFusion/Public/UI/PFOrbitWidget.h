#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"
#include "Styling/SlateBrush.h"
#include "PFOrbitWidget.generated.h"

class APFOrbitalCatapult;
class UCanvasPanel;
class UImage;
class UTextBlock;

/** L'écran dessiné derrière les images et les textes : ciel, planète, trajectoire, capsules en orbite. */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFOrbitScreen : public UUserWidget
{
	GENERATED_BODY()
public:
	bool bMission = false;
	/** Part du chemin aller-retour déjà faite (0 à 1). */
	float Travel = 0.f;
	/** Capsules en orbite : part du temps passé, de 0 (tir) à 1 (chute). */
	TArray<float> Orbiting;
	float Clock = 0.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateBrush ScreenBrush;
	FSlateBrush PlanetBrush;
	FSlateBrush AirBrush;
	FSlateBrush DotBrush;
};

/**
 * Suivi du vol dans la fenêtre de la catapulte (2026-12-25, tktoma : « un petit widget sur la progression à la place de la prog de base du
 * jeu »). Prend la place de l'affichage de production du jeu (158 × 300, au milieu de Widget_Manufacturing) :
 *  - mission : la trajectoire aller-retour, la capsule à sa place dessus, l'objet visé en haut, l'étape et le temps avant le retour ;
 *  - capsule orbitale : l'orbite, les capsules encore en l'air, et le temps avant la prochaine chute.
 * Se cache sur toutes les autres machines.
 * Habille aussi le tir de la capsule orbitale dans la liste des recettes : elle ne produit rien, le jeu montrerait un rond vide.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFOrbitWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UTextBlock* NewText(float Size, float Y, const FLinearColor& Color);
	void SetTakesOver(bool bCatapult);
	void Refresh();
	/** Onglet des recettes : images, nom et description du tir orbital. Sur minuterie, car ce widget est dans l'autre onglet, caché. */
	void DressLaunch();
	void PlaceImage(UImage* Image, const FVector2D& Center) const;

	TWeakObjectPtr<APFOrbitalCatapult> Catapult;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Root;
	UPROPERTY(Transient) TObjectPtr<UPFOrbitScreen> Screen;
	UPROPERTY(Transient) TObjectPtr<UImage> CapsuleIcon;
	UPROPERTY(Transient) TObjectPtr<UImage> TargetIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StepText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TimeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NoteText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatText;
	UPROPERTY(Transient) TObjectPtr<UObject> GameFont;

	bool bShown = false;
	float RefreshTimer = 0.f;
	FTimerHandle DressTimer;
};
