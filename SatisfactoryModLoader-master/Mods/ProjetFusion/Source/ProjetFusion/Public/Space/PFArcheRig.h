#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Space/PFArcheOuverture.h"
#include "PFArcheRig.generated.h"

class UInstancedStaticMeshComponent;
class UAkAudioEvent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture;
class UFXSystemComponent;

/** Ce que l'Arche doit montrer à cet instant (calculé par APFArcheSubsystem). */
struct FPFArcheEtat
{
	/** Avancement 0 à 1 : coque (colonne + anneaux), propulseurs (pylônes), moteurs (antennes laser), cœur (énergie). */
	float Montage[4] = { 0.f, 0.f, 0.f, 0.f };
	/** Temps (s) dans la séquence de lancement du jeu (Sequence_PA_Launch, 253 s) ; négatif = pas de lancement. */
	float Lancement = -1.f;
	/** Le vaisseau est parti : la porte du quai reste ouverte. */
	bool bParti = false;
	/** Colonne vers l'ascenseur : 1 déployée, 0 repliée dans l'Arche (ascenseur démonté, ou reposé ailleurs et vaisseau en route). */
	float Colonne = 1.f;
	/** Aperçu demandé dans le chat : les sons du montage s'entendent partout. */
	bool bApercu = false;
	/** Multiplicateur de toutes les lumières (/pf_arche lumiere). */
	float Lumiere = 1.f;
	/** Façon dont la faille s'ouvre (PFArcheOuverture.h) : 1 naissance, 2 déchirure, 3 implosion, 4 tourbillon, 0 l'ancienne. */
	int32 Ouverture = 3;
	/** Fin d'un aperçu de l'ouverture : la faille s'effrite (0 à 1) au lieu de disparaître d'un coup. */
	float Fermeture = 0.f;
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
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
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
	/** Instance dynamique d'un des matériaux lumineux (rayon, panache, etoile, halo), éteinte au départ. */
	UMaterialInstanceDynamic* Effet(const TCHAR* Emplacement, const FLinearColor& Couleur, float Doux = -1.f);
	/** Carré lumineux tourné vers la caméra. */
	void PoseEtoile(UStaticMeshComponent* Comp, const FVector& Place, float Rayon, float Tourne);
	void Capsules(const FPFArcheEtat& E);
	void Debris(const FPFArcheEtat& E);
	/** Le trou de ver du jeu (NS_PA_Wormhole), que sa séquence supprime d'un coup à 231,7 s (25/12) :
	 *  caché dès l'éclair du passage du vaisseau, il ne reste que notre faille, qui s'effrite. Réduire son échelle ne fait rien : ses particules sont dans le repère du monde. */
	void FermeTrouDeVer(float T);
	void Sons(const FPFArcheEtat& E);
	void SonsDuJeu(float Avant, float T);
	/** Son en boucle : Rang dans VoixFond, Numero dans la table. */
	void Fond(int32 Rang, int32 Numero, float Volume, float Hauteur, float Dt);
	/**
	 * Construction plaque par plaque, comme Project Assembly aux phases 1 à 5 (25/12) : même texture de plaques et même durée que le jeu.
	 * Pendant le chantier, la pièce porte M_PFArcheMontage ; les plaques avancent le long de Axe, de Debut sur Longueur (repère du maillage).
	 */
	void Construit(UStaticMeshComponent* Comp, float Avancement, const FVector& Axe, float Debut, float Longueur);
	void Colonne(const FPFArcheEtat& E);
	void Anneaux(float Dt, const FPFArcheEtat& E);
	void Bras(const FPFArcheEtat& E);
	void Faille(const FPFArcheEtat& E);
	void Lumieres(const FPFArcheEtat& E);

	UPROPERTY() TObjectPtr<USceneComponent> Racine;
	UPROPERTY() TObjectPtr<USceneComponent> Centre;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tour;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Pivots;                    // 3 anneaux
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Segments;    // 3 variantes par anneau : technique, hublots, antennes
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pylones;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Propulseurs;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Panaches;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fourches;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Tetes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RayonsCoeur;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RayonsHalo;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Etincelles;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Impulsions;           // 2 par rayon
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Vapeurs;              // 2 par antenne
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Soudures;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> CapsulesTour;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Cailloux;
	UPROPERTY() TObjectPtr<UPointLightComponent> LumiereFaille;
	UPROPERTY() TObjectPtr<USceneComponent> FailleRacine;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FailleHalo;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> FailleBord;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FailleEclairs;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Boule;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BouleHalo;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Eclair;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Onde;

	/** Pièces en cours de construction (matériaux de chantier posés). */
	UPROPERTY() TSet<TObjectPtr<UStaticMeshComponent>> EnChantier;
	UPROPERTY() TObjectPtr<UMaterialInterface> MatMontage;
	UPROPERTY() TObjectPtr<UTexture> Plaques;
	TWeakObjectPtr<UFXSystemComponent> TrouDeVer;
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Lampes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatCoeur;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatHalo;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatPanache;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatBord;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatBoule;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatOnde;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatLueur;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatImpulsion;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatSoudure;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatVapeur;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatEclair;
	UPROPERTY() TMap<FName, TObjectPtr<UAkAudioEvent>> SonsCharges;
	static constexpr int32 NbFonds = 5;                                        // chantier, veille, anneaux, rayons, faille
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> VoixFond;
	float NiveauFond[NbFonds] = {};
	float MontageAvant[4] = { -1.f, -1.f, -1.f, -1.f };
	float MinuterieSoudure = 0.f;

	FPFArcheOuverture Ouverture;      // réglages de l'image en cours (calculés dans Avance)
	float Temps = 0.f;
	float Rotation[3] = { 0.f, 0.f, 0.f };
	float TempsPose = -1.f;           // temps du lancement pour les poses : continue après la fin de la séquence, le temps que tout reprenne sa place
	float ColonneTir = 1.f;           // 1 déployée, 0,5 à demi repliée pendant le tir : le grand anneau passe dessous en pivotant
	float DernierMontage = -1.f;      // coque et porte au dernier calcul des segments
	float DernierePorte = -1.f;
	float MinuterieEclairs = 0.f;
	float LancementAvant = -1.f;      // pour les sons : temps de la séquence à l'image précédente
	FVector PointSoudure[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	int32 NbSoudures = 0;
};
