#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PFOverclockWidget.generated.h"

class AFGBuildableFactory;
class UEditableText;
class USlider;
class UProgressBar;
class UTextBlock;
class UButton;

/**
 * Panneau d'overclock du mod (jusqu'à 400 %), ajouté par-dessus la partie gauche
 * du panneau d'overclock du jeu (Widget_Overclock) grâce au hook de widget de SML.
 *
 * Il ne s'affiche que si « Thermodynamique avancée » est débloquée et que la machine
 * chauffe ; sinon il se replie et le panneau du jeu reste visible tel quel.
 * Les emplacements de shards du jeu (à droite) restent ceux du jeu (« x/2 »).
 *
 * Toute la logique est ici : le Blueprint (BPW_Overclock) ne fait que la mise en page.
 * Si le Blueprint contient des widgets avec les noms ci-dessous, ils sont remplis et
 * branchés automatiquement (aucun graphe à faire) : Content (obligatoire), PercentInput,
 * Slider, FillBar, LimitBar, RateText, ShardText, AddShardButton, RemoveShardButton,
 * et des Image nommées ShardIcon_0 à ShardIcon_5 (une par shard possible).
 * Les valeurs sont en pourcentage (100 = vitesse normale).
 */
UCLASS(Abstract, Blueprintable)
class PROJETFUSION_API UPFOverclockWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Machine affichée (trouvée automatiquement dans le panneau du jeu). Peut être nulle. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	AFGBuildableFactory* GetFactory() const { return Factory.Get(); }

	/** Vrai si le panneau du mod doit remplacer celui du jeu. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	bool IsPanelActive() const;

	/** Vitesse réglée (en attente d'application), en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetPercent() const;

	/** Vitesse minimum autorisée, en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetMinPercent() const;

	/** Vitesse maximum avec les shards actuellement posés, en %. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetMaxPercent() const;

	/** Vitesse maximum si tous les emplacements étaient pleins (400 %), en %. Fin de la barre. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetCapacityPercent() const;

	/** Shards d'overclock posés dans la machine. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	int32 GetShardCount() const;

	/** Shards d'overclock que la machine peut accueillir (6 après l'amélioration). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	int32 GetShardCapacity() const;

	/** Position sur la barre (0 à 1) d'un pourcentage. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float PercentToFraction(float Percent) const;

	/** Pourcentage correspondant à une position sur la barre (0 à 1). */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float FractionToPercent(float Fraction) const;

	/** Position du réglage actuel sur la barre (0 à 1). Pour le Slider et la barre de remplissage. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetFraction() const { return PercentToFraction(GetPercent()); }

	/** Position de la limite actuelle (shards posés) sur la barre (0 à 1). Au-delà, la barre est verrouillée. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetMaxFraction() const { return PercentToFraction(GetMaxPercent()); }

	/** Production visée par minute à ce pourcentage (premier produit de la recette). -1 si inconnue. */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	float GetTargetRatePerMinute(float Percent) const;

	/** Texte prêt à afficher, ex. « 237,5 % ». */
	UFUNCTION(BlueprintPure, Category = "Projet Fusion|Overclock")
	static FText FormatPercent(float Percent);

	/** Règle la vitesse (bornée entre min et max). Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetPercent(float Percent);

	/** Pose un shard de l'inventaire du joueur dans la machine. Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void AddShard();

	/** Retire un shard de la machine et le rend au joueur. Fonctionne aussi en multijoueur. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void RemoveShard();

	/** Règle la vitesse depuis une position sur la barre (0 à 1), arrondie à 1 %. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetFraction(float Fraction);

	/** Règle la vitesse depuis un texte saisi (« 250 », « 250% », « 237,5 »). Ignore un texte invalide. */
	UFUNCTION(BlueprintCallable, Category = "Projet Fusion|Overclock")
	void SetPercentFromText(const FText& Text);

protected:
	/**
	 * Conteneur de tout l'affichage, OBLIGATOIRE : un widget nommé exactement « Content » dans le Blueprint.
	 * C'est lui qui est caché quand le panneau est inactif (le widget racine doit rester visible pour se mettre à jour).
	 */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "Projet Fusion|Overclock")
	TObjectPtr<UWidget> Content;

	/** Champ de saisie du pourcentage (EditableText). Validé avec Entrée ou en cliquant ailleurs. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UEditableText> PercentInput;

	/** Curseur (Slider, de 0 à 1). La vitesse est envoyée quand on relâche. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<USlider> Slider;

	/** Barre remplie jusqu'à la vitesse réglée (ProgressBar). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UProgressBar> FillBar;

	/** Barre remplie jusqu'au maximum permis par les shards posés (ProgressBar, derrière FillBar). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UProgressBar> LimitBar;

	/** Production visée, ex. « 160 / min » (TextBlock). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UTextBlock> RateText;

	/** Shards posés, ex. « Shards : 3 / 6 » (TextBlock). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UTextBlock> ShardText;

	/** Bouton « + » : pose un shard depuis l'inventaire. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UButton> AddShardButton;

	/** Bouton « − » : retire un shard. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Projet Fusion|Overclock")
	TObjectPtr<UButton> RemoveShardButton;

	virtual void NativeConstruct() override;
	/** Glisser-déposer d'un shard depuis l'inventaire sur le panneau : le pose dans la machine. */
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION()
	void HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION()
	void HandleSliderChanged(float Value);
	UFUNCTION()
	void HandleSliderCaptureBegin();
	UFUNCTION()
	void HandleSliderCaptureEnd();
	UFUNCTION()
	void HandleAddShardClicked() { AddShard(); }
	UFUNCTION()
	void HandleRemoveShardClicked() { RemoveShard(); }

private:
	/** Met à jour les widgets nommés (texte, curseur, barres). */
	void RefreshDisplay();

	/** Remonte la hiérarchie des widgets jusqu'à trouver la machine du panneau du jeu. */
	AFGBuildableFactory* FindFactory() const;
	void UpdateVisibility();

	TWeakObjectPtr<AFGBuildableFactory> Factory;
	float RefreshTimer = 0.f;
	/** Vrai pendant qu'on fait glisser le curseur : on affiche la valeur visée sans l'envoyer. */
	bool bDragging = false;
	float DragPercent = 100.f;
};
