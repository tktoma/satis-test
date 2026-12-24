#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFPhaseTitle.generated.h"

/**
 * Titres des phases 5 et 6 (2026-12-24). Widget invisible, posé par un hook dans les écrans du jeu qui parlent des phases (écran de
 * l'ascenseur, liste des objectifs). Le numéro et le nom viennent des phases elles-mêmes (PFArche.cpp) ; il ne corrige que ce que le jeu
 * a écrit en dur : l'objectif de la phase 6, que le jeu ne connaît pas, et l'image de la phase du mod.
 */
UCLASS(NotBlueprintable)
class PROJETFUSION_API UPFPhaseTitle : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Fix();
	float Timer = 0.f;
};
