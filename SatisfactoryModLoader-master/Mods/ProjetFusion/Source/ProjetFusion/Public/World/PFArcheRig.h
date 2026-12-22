#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PFArcheRig.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Ce que l'Arche doit montrer à cet instant (calculé par APFArcheSubsystem). */
struct FPFArcheEtat
{
	/** Avancement 0 à 1 : coque (colonne + anneaux), propulseurs (pylônes), moteurs (antennes laser), cœur (énergie). */
	float Montage[4] = { 0.f, 0.f, 0.f, 0.f };
	/** Temps (s) dans la séquence de lancement du jeu (Sequence_PA_Launch, 253 s) ; négatif = pas de lancement. */
	float Lancement = -1.f;
	/** Le vaisseau est parti : la porte du quai reste ouverte. */
	bool bParti = false;
	/** Multiplicateur de toutes les lumières (/pf_arche lumiere). */
	float Lumiere = 1.f;
};

/**
 * Structure de l'Arche autour de Project Assembly (2026-12-22, démo v3 validée par tktoma) : colonne, 3 anneaux,
 * 6 pylônes, 6 propulseurs à antenne laser, rayons, faille. Acteur local (pas répliqué, pas sauvegardé), attaché au
 * maillage principal de Project Assembly : mêmes unités que SK_PA, donc à l'échelle 6350 comme lui.
 * Modèles : Modeles3D/Arche/arche_jeu.py -> /ProjetFusion/Arche (Outils/pf_arche.py).
 */
UCLASS(NotBlueprintable, Transient)
class PROJETFUSION_API APFArcheRig : public AActor
{
	GENERATED_BODY()
public:
	APFArcheRig();
	/** Crée les composants ; faux si les modèles ne sont pas dans le mod. */
	bool Construire();
	/** Met toute la structure dans l'état demandé. */
	void Avance(float DeltaSeconds, const FPFArcheEtat& Etat);
	/** Position de la faille dans le monde. */
	FVector PositionFaille() const;

private:
	UStaticMesh* Maillage(const TCHAR* Nom);
	UStaticMeshComponent* Ajoute(const TCHAR* Nom, USceneComponent* Parent);
	/** Emplacements lumineux : une instance dynamique partagée par nom de matériau. */
	void BrancheLumieres(UStaticMeshComponent* Comp);
	UMaterialInstanceDynamic* Effet(const FLinearColor& Couleur, float Doux);
	void Colonne(const FPFArcheEtat& E);
	void Anneaux(float Dt, const FPFArcheEtat& E);
	void Bras(const FPFArcheEtat& E);
	void Faille(const FPFArcheEtat& E);
	void Lumieres(const FPFArcheEtat& E);

	UPROPERTY() TObjectPtr<USceneComponent> Racine;
	UPROPERTY() TObjectPtr<USceneComponent> Centre;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tour;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pivots;                    // 3 anneaux
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Segments;    // 2 par anneau : orange, gris
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pylones;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Propulseurs;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Panaches;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fourches;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Tetes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RayonsCoeur;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RayonsHalo;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Etincelles;
	UPROPERTY() TObjectPtr<USceneComponent> FailleRacine;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FailleEclairs;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Boule;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BouleHalo;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Onde;

	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Lampes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatCoeur;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatHalo;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatPanache;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatBord;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatBoule;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatOnde;

	float Temps = 0.f;
	float Rotation[3] = { 0.f, 0.f, 0.f };
	float DernierMontage = -1.f;      // coque et porte au dernier calcul des segments
	float DernierePorte = -1.f;
	float MinuterieEclairs = 0.f;
};
