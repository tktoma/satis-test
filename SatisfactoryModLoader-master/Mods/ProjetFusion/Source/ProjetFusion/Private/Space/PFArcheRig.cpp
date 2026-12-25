#include "Space/PFArcheRig.h"
#include "Core/PFBalance.h"
#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/UObjectIterator.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include <initializer_list>

// Repère : celui de SK_PA (os du vaisseau du jeu), en unités du maillage. Les cotes viennent de arche_demo3.py
// (mètres de la démo) multipliées par PFK ; Blender (x, y, z) = Unreal (x, -y, z).
namespace
{
	constexpr float PFK = 1.f / 0.6f;
	const TCHAR* const JeuDeSons = TEXT("Arche");   // PFMachineSoundsTable.inl
	constexpr int32 NbSegments = 24;            // par anneau
	constexpr int32 NbBras = 6;
	constexpr int32 NbVariantes = 3;            // modèles de segment par anneau (A technique, B hublots, C antennes)
	constexpr int32 NbCapsules = 5;
	constexpr int32 NbCailloux = 48;
	constexpr float HauteurTour = 355.f;
	constexpr float PiedAntenne = 12.5f;        // l'antenne est posée sur le plateau du propulseur (dessus à 29 - 18, arche_jeu.py)
	const FVector CentreArche(0.0, 0.0, 125.0);
	const FVector PointFaille(-367.0, 1664.0, 828.0);          // EffectWormhole06 pendant Sequence_PA_Launch
	const FVector AxeDepart = FVector(-1120.0, 3430.0, 1997.0).GetSafeNormal(); // trajet final du vaisseau
	constexpr float RayonAnneau[3] = { 165.f, 215.f, 265.f };

	/** Rotation donnée dans Blender (axe, degrés), convertie pour Unreal (miroir en Y). */
	FQuat QuatBlender(const FVector& Axe, float Degres)
	{
		return FQuat(FVector(-Axe.X, Axe.Y, -Axe.Z), FMath::DegreesToRadians(Degres));
	}

	float Doux(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	float Rampe(float T, float T0, float T1) { return FMath::Clamp((T - T0) / (T1 - T0), 0.f, 1.f); }

	/** Courbe à clés (temps, valeur), adoucie entre deux clés. */
	float Cles(float T, std::initializer_list<FVector2f> Liste)
	{
		const FVector2f* Avant = nullptr;
		for (const FVector2f& Cle : Liste)
		{
			if (T <= Cle.X) { return Avant ? FMath::Lerp(Avant->Y, Cle.Y, Doux((T - Avant->X) / (Cle.X - Avant->X))) : Cle.Y; }
			Avant = &Cle;
		}
		return Avant ? Avant->Y : 0.f;
	}

	/** Avancement d'une pièce parmi plusieurs qui se posent l'une après l'autre, avec un chevauchement. */
	float Piece(float Avancement, int32 Index, int32 Nombre, float Chevauchement)
	{
		return FMath::Clamp((Avancement * (Nombre + Chevauchement) - Index) / (1.f + Chevauchement), 0.f, 1.f);
	}

	/** Un bras (pylône puis propulseur) ou une antenne : trois se construisent en même temps, environ 18 s chacun. */
	constexpr float ChevauchementBras = 3.f;

	void Montre(USceneComponent* Comp, bool bVisible)
	{
		if (Comp && Comp->GetVisibleFlag() != bVisible) { Comp->SetVisibility(bVisible, true); }
	}

	void Regle(USceneComponent* Comp)
	{
		Comp->SetMobility(EComponentMobility::Movable);
	}

	void RegleMaillage(UStaticMeshComponent* Comp)
	{
		Regle(Comp);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetCastShadow(false);
		Comp->bAffectDistanceFieldLighting = false;
		Comp->bAffectDynamicIndirectLighting = false;
		Comp->bVisibleInRayTracing = false;
		Comp->bAllowCullDistanceVolume = false;
	}
}

APFArcheRig::APFArcheRig()
{
	PrimaryActorTick.bCanEverTick = false;       // piloté par APFArcheSubsystem
	bReplicates = false;
	SetCanBeDamaged(false);
	Racine = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Racine->SetMobility(EComponentMobility::Movable);
	RootComponent = Racine;
}

UStaticMesh* APFArcheRig::Maillage(const TCHAR* Nom)
{
	const FString Chemin = FString::Printf(TEXT("/ProjetFusion/Arche/SM_Arche_%s.SM_Arche_%s"), Nom, Nom);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh) { UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] modèle absent : %s (lancer Outils/pf_arche.py dans l'éditeur)"), *Chemin); }
	return Mesh;
}

void APFArcheRig::BrancheLumieres(UStaticMeshComponent* Comp)
{
	static const FName Noms[] = { FName(TEXT("MI_PFArche_balise")), FName(TEXT("MI_PFArche_bandeau")), FName(TEXT("MI_PFArche_antenne")), FName(TEXT("MI_PFArche_tuyere")),
		FName(TEXT("MI_PFArche_feu")), FName(TEXT("MI_PFArche_faille")) };
	for (int32 Index = 0; Index < Comp->GetNumMaterials(); ++Index)
	{
		UMaterialInterface* Materiau = Comp->GetMaterial(Index);
		if (!Materiau) { continue; }
		for (const FName& Nom : Noms)
		{
			if (Materiau->GetFName() != Nom) { continue; }
			TObjectPtr<UMaterialInstanceDynamic>& Lampe = Lampes.FindOrAdd(Nom);
			if (!Lampe) { Lampe = UMaterialInstanceDynamic::Create(Materiau, this); }
			Comp->SetMaterial(Index, Lampe);
		}
	}
}

UStaticMeshComponent* APFArcheRig::Ajoute(const TCHAR* Nom, USceneComponent* Parent)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
	RegleMaillage(Comp);
	Comp->SetupAttachment(Parent);
	Comp->SetStaticMesh(Maillage(Nom));
	BrancheLumieres(Comp);
	Comp->RegisterComponent();
	Comp->SetVisibility(false);
	return Comp;
}

UMaterialInstanceDynamic* APFArcheRig::Effet(const TCHAR* Emplacement, const FLinearColor& Couleur, float BordDoux)
{
	const FString Chemin = FString::Printf(TEXT("/ProjetFusion/Arche/Materiaux/MI_PFArche_%s.MI_PFArche_%s"), Emplacement, Emplacement);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) { return nullptr; }
	UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base, this);
	Mat->SetVectorParameterValue(TEXT("Couleur"), Couleur);
	if (BordDoux >= 0.f) { Mat->SetScalarParameterValue(TEXT("Doux"), BordDoux); }
	Mat->SetScalarParameterValue(TEXT("Intensite"), 0.f);
	return Mat;
}

bool APFArcheRig::Construire()
{
	if (!Maillage(TEXT("Seg0A")) || !Maillage(TEXT("Propulseur")) || !Maillage(TEXT("Faille"))) { return false; }

	auto Vide = [this](USceneComponent* Parent) -> USceneComponent*
	{
		USceneComponent* Comp = NewObject<USceneComponent>(this);
		Regle(Comp);
		Comp->SetupAttachment(Parent);
		Comp->RegisterComponent();
		return Comp;
	};
	MatCoeur = Effet(TEXT("rayon"), FLinearColor(0.75f, 0.92f, 1.f), 0.6f);
	MatHalo = Effet(TEXT("rayon"), FLinearColor(0.12f, 0.45f, 1.f), 2.f);
	MatPanache = Effet(TEXT("panache"), FLinearColor(0.10f, 1.f, 0.28f));       // vert : l'annihilation du propulseur à antimatière
	MatBord = Effet(TEXT("rayon"), FLinearColor(0.35f, 0.62f, 1.f), 1.2f);
	MatBoule = Effet(TEXT("etoile"), FLinearColor(0.35f, 0.7f, 1.f));
	MatOnde = Effet(TEXT("onde"), FLinearColor(0.30f, 0.62f, 1.f));
	MatLueur = Effet(TEXT("halo"), FLinearColor(0.25f, 0.5f, 1.f));
	MatImpulsion = Effet(TEXT("rayon"), FLinearColor(0.8f, 0.95f, 1.f), 1.6f);
	MatSoudure = Effet(TEXT("etoile"), FLinearColor(0.7f, 0.85f, 1.f));
	MatVapeur = Effet(TEXT("rayon"), FLinearColor(0.75f, 0.85f, 1.f), 3.f);
	MatEclair = Effet(TEXT("etoile"), FLinearColor(0.6f, 0.82f, 1.f));

	MatMontage = LoadObject<UMaterialInterface>(nullptr, TEXT("/ProjetFusion/Arche/M_PFArcheMontage.M_PFArcheMontage"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!MatMontage) { UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] M_PFArcheMontage absent : les bras et la colonne apparaîtront d'un coup (relancer Outils/pf_arche.py)")); }
	// Les plaques de Project Assembly (MM_BuildEffect_PA) ; absente, le matériau garde celles du mod.
	Plaques = LoadObject<UTexture>(nullptr, TEXT("/Game/Developers/deHulluB/PA/PA_Build_Effect_Mask_Mask.PA_Build_Effect_Mask_Mask"), nullptr, LOAD_NoWarn | LOAD_Quiet);

	Centre = Vide(Racine);
	Centre->SetRelativeLocation(CentreArche);
	// Colonne : du dessous de Project Assembly jusqu'à environ 1 km au-dessus de l'ascenseur (pas de tour dans la base).
	Tour = Ajoute(TEXT("Colonne"), Racine);
	Tour->SetRelativeLocation(FVector(0.0, 0.0, -HauteurTour));
	for (int32 Index = 0; Index < NbCapsules; ++Index) { CapsulesTour.Add(Ajoute(TEXT("Capsule"), Racine)); }

	for (int32 Anneau = 0; Anneau < 3; ++Anneau)
	{
		USceneComponent* Pivot = Vide(Centre);
		Pivots.Add(Pivot);
		for (int32 Variante = 0; Variante < NbVariantes; ++Variante)
		{
			UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(this);
			RegleMaillage(Comp);
			Comp->SetupAttachment(Pivot);
			Comp->SetStaticMesh(Maillage(*FString::Printf(TEXT("Seg%d%c"), Anneau, static_cast<TCHAR>(TEXT('A') + Variante))));
			BrancheLumieres(Comp);
			Comp->RegisterComponent();
			for (int32 Index = 0; Index < NbSegments / NbVariantes; ++Index)
			{
				Comp->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)));
			}
			Segments.Add(Comp);
		}
	}

	auto AjouteEffet = [this](const TCHAR* Nom, USceneComponent* Parent, UMaterialInstanceDynamic* Mat)
	{
		UStaticMeshComponent* Comp = Ajoute(Nom, Parent);
		if (Mat) { Comp->SetMaterial(0, Mat); }
		return Comp;
	};
	for (int32 Index = 0; Index < NbBras; ++Index)
	{
		Pylones.Add(Ajoute(TEXT("Pylone"), Centre));
		Propulseurs.Add(Ajoute(TEXT("Propulseur"), Centre));
		Panaches.Add(AjouteEffet(TEXT("Panache"), Centre, MatPanache));
		Fourches.Add(Ajoute(TEXT("Fourche"), Centre));
		Tetes.Add(Ajoute(TEXT("Tete"), Centre));
		RayonsCoeur.Add(AjouteEffet(TEXT("Rayon"), Centre, MatCoeur));
		RayonsHalo.Add(AjouteEffet(TEXT("Rayon"), Centre, MatHalo));
		Etincelles.Add(AjouteEffet(TEXT("Etoile"), Centre, MatBoule));
		for (int32 Numero = 0; Numero < 2; ++Numero)
		{
			Impulsions.Add(AjouteEffet(TEXT("Eclat"), Centre, MatImpulsion));
			Vapeurs.Add(AjouteEffet(TEXT("Eclat"), Centre, MatVapeur));
		}
	}
	for (int32 Index = 0; Index < 3; ++Index) { Soudures.Add(AjouteEffet(TEXT("Etoile"), Centre, MatSoudure)); }

	FailleRacine = Vide(Racine);
	FailleRacine->SetRelativeLocationAndRotation(PointFaille, FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart));
	Ajoute(TEXT("Faille"), FailleRacine);
	FailleHalo = AjouteEffet(TEXT("FailleHalo"), FailleRacine, MatLueur);
	FailleBord = AjouteEffet(TEXT("FailleBord"), FailleRacine, MatBord);
	for (int32 Index = 0; Index < 4; ++Index) { FailleEclairs.Add(AjouteEffet(*FString::Printf(TEXT("FailleEclair%d"), Index), FailleRacine, MatBord)); }
	Boule = AjouteEffet(TEXT("Eclat"), Racine, MatCoeur);
	BouleHalo = AjouteEffet(TEXT("Etoile"), Racine, MatBoule);
	Eclair = AjouteEffet(TEXT("Etoile"), Racine, MatEclair);
	// Débris aspirés par la faille, et sa lumière sur l'Arche et le vaisseau.
	Cailloux = NewObject<UInstancedStaticMeshComponent>(this);
	RegleMaillage(Cailloux);
	Cailloux->SetupAttachment(Racine);
	Cailloux->SetStaticMesh(Maillage(TEXT("Debris")));
	Cailloux->RegisterComponent();
	for (int32 Index = 0; Index < NbCailloux; ++Index) { Cailloux->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001))); }
	Cailloux->SetVisibility(false);
	LumiereFaille = NewObject<UPointLightComponent>(this);
	Regle(LumiereFaille);
	LumiereFaille->SetupAttachment(Racine);
	LumiereFaille->SetRelativeLocation(PointFaille - AxeDepart * 150.0);
	LumiereFaille->bUseInverseSquaredFalloff = false;
	LumiereFaille->LightFalloffExponent = 2.f;
	LumiereFaille->IntensityUnits = ELightUnits::Unitless;
	LumiereFaille->Intensity = 0.f;
	LumiereFaille->LightColor = FColor(110, 160, 255);
	LumiereFaille->CastShadows = false;
	LumiereFaille->bAffectTranslucentLighting = false;
	LumiereFaille->VolumetricScatteringIntensity = 0.f;
	LumiereFaille->RegisterComponent();
	LumiereFaille->SetVisibility(false);
	Onde = AjouteEffet(TEXT("Onde"), Racine, MatOnde);
	// Le modèle a deux emplacements (« rayon », reste de sa première version, puis « onde », le seul affiché) : sans cette boucle, l'anneau visible
	// gardait ses réglages fixes (plein éclat, aucune usure) et disparaissait d'un coup.
	if (MatOnde) { for (int32 Index = 0; Index < Onde->GetNumMaterials(); ++Index) { Onde->SetMaterial(Index, MatOnde); } }
	Boule->SetRelativeLocation(PointFaille);
	BouleHalo->SetRelativeLocation(PointFaille);
	Onde->SetRelativeLocationAndRotation(PointFaille, FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart));
	return true;
}

FVector APFArcheRig::PositionFaille() const
{
	return GetActorTransform().TransformPosition(PointFaille);
}

void APFArcheRig::Construit(UStaticMeshComponent* Comp, float Avancement, const FVector& Axe, float Debut, float Longueur)
{
	const bool bPose = EnChantier.Contains(Comp);
	if (Avancement >= 1.f || Avancement <= 0.f)
	{
		if (bPose)
		{
			Comp->EmptyOverrideMaterials();
			BrancheLumieres(Comp);
			EnChantier.Remove(Comp);
		}
		return;
	}
	if (!MatMontage) { return; }
	if (!bPose)
	{
		// Une instance par emplacement, aux couleurs du matériau fini. Les lampes restent éteintes jusqu'à la fin du chantier.
		static const FName Copies[] = { FName(TEXT("Metal")), FName(TEXT("Rugosite")) };
		for (int32 Index = 0; Index < Comp->GetNumMaterials(); ++Index)
		{
			const UMaterialInterface* Fini = Comp->GetMaterial(Index);
			UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(MatMontage, this);
			FLinearColor Teinte(0.3f, 0.3f, 0.3f);
			if (Fini && Fini->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(TEXT("Couleur"))), Teinte)) { Mat->SetVectorParameterValue(TEXT("Couleur"), Teinte); }
			for (const FName& Nom : Copies)
			{
				float Valeur = 0.f;
				if (Fini && Fini->GetScalarParameterValue(FHashedMaterialParameterInfo(Nom), Valeur)) { Mat->SetScalarParameterValue(Nom, Valeur); }
			}
			if (Plaques) { Mat->SetTextureParameterValue(TEXT("Plaques"), Plaques); }
			Mat->SetVectorParameterValue(TEXT("Axe"), FLinearColor(static_cast<float>(Axe.X), static_cast<float>(Axe.Y), static_cast<float>(Axe.Z), 0.f));
			Mat->SetScalarParameterValue(TEXT("Debut"), Debut);
			Mat->SetScalarParameterValue(TEXT("Longueur"), Longueur);
			Comp->SetMaterial(Index, Mat);
		}
		EnChantier.Add(Comp);
	}
	for (int32 Index = 0; Index < Comp->GetNumMaterials(); ++Index)
	{
		if (UMaterialInstanceDynamic* Mat = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(Index))) { Mat->SetScalarParameterValue(TEXT("Avance"), Avancement); }
	}
}

void APFArcheRig::Colonne(const FPFArcheEtat& E)
{
	// Construite plaque par plaque depuis Project Assembly vers le sol, pendant la première moitié des anneaux.
	const float Pousse = Rampe(E.Montage[0], 0.f, 0.5f);
	Construit(Tour, Pousse, FVector(0.0, 0.0, -1.0), -400.f, 400.f);
	// Ascenseur démonté : elle se replie vers le haut, dans l'Arche (E.Colonne de 1 à 0).
	const float Deploye = Doux(E.Colonne);
	Montre(Tour, Pousse > 0.f && Deploye > 0.001f);
	Tour->SetRelativeLocation(FVector(0.0, 0.0, -HauteurTour * Deploye));
	Tour->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Max(0.001f, Deploye * HauteurTour / 400.f)));
}

void APFArcheRig::Capsules(const FPFArcheEtat& E)
{
	// Cabines qui montent sans arrêt le long de la colonne, chacune sur sa face ; plus nombreuses quand le cœur est livré.
	const float Deploye = Doux(E.Colonne);
	const bool bTour = E.Montage[0] >= 0.5f && Deploye > 0.05f;
	const int32 Nombre = E.Montage[3] > 0.f ? NbCapsules : 3;
	for (int32 Index = 0; Index < CapsulesTour.Num(); ++Index)
	{
		const float Course = Temps / 95.f + static_cast<float>(Index) / Nombre;
		const float U = FMath::Frac(Course);
		const bool bVisible = bTour && Index < Nombre;
		Montre(CapsulesTour[Index], bVisible);
		if (!bVisible) { continue; }
		const float Demi = 0.2f + 7.7f * FMath::Pow(U, 1.7f);             // demi-largeur de la colonne à cette hauteur (arche_jeu.py)
		const float Taille = 0.32f + 0.42f * Demi;
		const float Fondu = FMath::Clamp(FMath::Min(U, 1.f - U) * 30.f, 0.001f, 1.f);
		const FQuat Face(FVector::ZAxisVector, FMath::DegreesToRadians(90.f * ((FMath::FloorToInt(Course) + Index) % 4)));
		CapsulesTour[Index]->SetRelativeTransform(FTransform(Face, Face.GetAxisX() * (1.32f * Demi + 0.55f * Taille) + FVector(0.0, 0.0, HauteurTour * Deploye * (U - 1.f)), FVector(Taille * Fondu)));
	}
}

void APFArcheRig::PoseEtoile(UStaticMeshComponent* Comp, const FVector& Place, float Rayon, float Tourne)
{
	const APlayerController* Joueur = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const USceneComponent* Parent = Comp->GetAttachParent();
	if (!Joueur || !Joueur->PlayerCameraManager || !Parent) { return; }
	const FVector Oeil = Parent->GetComponentTransform().InverseTransformPosition(Joueur->PlayerCameraManager->GetCameraLocation());
	const FVector Vers = (Oeil - Place).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FQuat Face = FRotationMatrix::MakeFromZX(Vers, FVector::UpVector).ToQuat();
	Comp->SetRelativeTransform(FTransform(Face * FQuat(FVector::ZAxisVector, Tourne), Place, FVector(Rayon)));
}

void APFArcheRig::Anneaux(float Dt, const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	// 1. Pivots : inclinaison au repos, puis les deux grands anneaux s'alignent sur le trajet du vaisseau.
	static const FQuat Repos[3] = {
		FQuat::Identity,
		QuatBlender(FVector::ZAxisVector, -30.f) * QuatBlender(FVector::XAxisVector, 62.f),
		QuatBlender(FVector::ZAxisVector, 60.f) * QuatBlender(FVector::YAxisVector, 62.f) };
	const float Aligne = Doux(Rampe(TempsPose, 163.f, 184.f)) * (1.f - Doux(Rampe(TempsPose, 236.f, 252.f)));
	// Aligné, le grand anneau passait dans une antenne laser et frôlait un propulseur (tktoma, 25/12) : il s'ouvre de 16 % pendant le tir.
	const float Ouvre = 1.f + 0.16f * Doux(Rampe(TempsPose, 150.f, 172.f)) * (1.f - Doux(Rampe(TempsPose, 247.f, 263.f)));
	Pivots[2]->SetRelativeScale3D(FVector(Ouvre));
	// Vitesse (degrés / s) : lente au repos dès que le cœur est livré, montée en régime pour le tir.
	const float Vitesse = E.Montage[3] * (T >= 0.f ? Cles(T, { {150.f, 2.f}, {178.f, 20.f}, {221.f, 60.f}, {230.f, 50.f}, {250.f, 2.f} }) : 2.f);
	for (int32 Anneau = 0; Anneau < 3; ++Anneau)
	{
		FQuat Pivot = Repos[Anneau];
		if (Anneau > 0)
		{
			const FVector Normale = Pivot.GetAxisZ();
			const FVector Cible = (Normale | AxeDepart) > 0.0 ? AxeDepart : -AxeDepart;
			Pivot = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Normale, Cible), Aligne) * Pivot;
			Rotation[Anneau] = FMath::Fmod(Rotation[Anneau] + (Anneau == 1 ? -1.f : 1.3f) * Vitesse * Dt, 360.f);
		}
		// L'onde de choc secoue les anneaux : elle arrive 1,5 s après la fermeture, puis le tremblement s'éteint.
		const float Secousse = T >= 233.2f && T < 241.f ? FMath::Square(1.f - Rampe(T, 233.2f, 241.f)) : 0.f;
		if (Secousse > 0.f)
		{
			const FVector Axe = FVector(FMath::Sin(Temps * 1.3f + Anneau), FMath::Cos(Temps * 1.7f), 0.0).GetSafeNormal();
			Pivot = FQuat(Axe, FMath::DegreesToRadians(1.6f * Secousse * FMath::Sin(Temps * (19.f + 3.f * Anneau)))) * Pivot;
		}
		Pivots[Anneau]->SetRelativeLocation(AxeDepart * (-6.0 * Secousse * FMath::Sin(Temps * 15.f + Anneau)));
		Pivots[Anneau]->SetRelativeRotation(Pivot * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Rotation[Anneau])));
	}

	// 2. Segments : recalculés seulement pendant le montage ou quand la porte bouge.
	// Soudures : étincelles là où un segment vient de toucher l'anneau.
	const bool bMontage = E.Montage[0] > 0.12f && E.Montage[0] < 1.f;
	for (int32 Index = 0; Index < Soudures.Num(); ++Index)
	{
		const bool bBrille = bMontage && Index < NbSoudures && FMath::Sin(Temps * 1.7f + Index * 2.f) > -0.3f && FMath::FRand() < 0.65f;
		Montre(Soudures[Index], bBrille);
		if (bBrille) { PoseEtoile(Soudures[Index], PointSoudure[Index], FMath::FRandRange(14.f, 34.f), FMath::FRandRange(0.f, 1.5f)); }
	}

	const float Porte = E.bParti ? 1.f : T >= 0.f ? Doux(Rampe(T, 117.f, 126.f)) : 0.f;
	if (FMath::IsNearlyEqual(E.Montage[0], DernierMontage, 1.e-5f) && FMath::IsNearlyEqual(Porte, DernierePorte, 1.e-5f)) { return; }
	DernierMontage = E.Montage[0];
	DernierePorte = Porte;
	const float Pose = FMath::Clamp((E.Montage[0] - 0.12f) / 0.88f, 0.f, 1.f);
	NbSoudures = 0;
	for (int32 Anneau = 0; Anneau < 3; ++Anneau)
	{
		TArray<FTransform> Poses[NbVariantes];
		for (int32 Index = 0; Index < NbSegments; ++Index)
		{
			const float S = Piece(Pose, Anneau * NbSegments + Index, 3 * NbSegments, 5.f);
			const float Loin = FMath::Square(1.f - Doux(S));                     // arrive de l'extérieur (40 unités = 2,5 km : jamais dans le sol)
			float Azimut = Index * 360.f / NbSegments + 7.5f;
			FVector Taille(FMath::Clamp(S * 5.f, 0.001f, 1.f));
			const FVector Radial = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Azimut)).GetAxisX();
			if (Anneau == 0)
			{
				// Porte du quai : les 6 segments devant le vaisseau (+Y) glissent derrière leurs voisins.
				const float Ecart = FMath::FindDeltaAngleDegrees(90.f, Azimut);
				if (FMath::Abs(Ecart) < 45.f)
				{
					Azimut += (Ecart > 0.f ? 45.f : -45.f) * Porte;
					const float Retrait = FMath::Clamp(Porte * 4.f, 0.f, 1.f);
					Taille *= FVector(FMath::Lerp(1.f, 0.915f, Retrait), FMath::Lerp(1.f, 0.915f, Retrait), FMath::Lerp(1.f, 0.9f, Retrait));
				}
			}
			const FQuat Tourne(FVector::ZAxisVector, FMath::DegreesToRadians(Azimut + 25.f * Loin));
			Poses[Index % NbVariantes].Add(FTransform(Tourne, Radial * (40.0 * Loin) + FVector(0.0, 0.0, -40.0 * Loin), Taille));
			if (S > 0.62f && S < 1.f && NbSoudures < 3)
			{
				const FQuat Joint(FVector::ZAxisVector, FMath::DegreesToRadians(Azimut - 180.f / NbSegments));
				PointSoudure[NbSoudures++] = Pivots[Anneau]->GetRelativeTransform().TransformPosition(Joint.GetAxisX() * ((RayonAnneau[Anneau] + 16.f) * PFK));
			}
		}
		for (int32 Variante = 0; Variante < NbVariantes; ++Variante)
		{
			UInstancedStaticMeshComponent* Comp = Segments[Anneau * NbVariantes + Variante];
			Montre(Comp, Pose > 0.f);
			Comp->BatchUpdateInstancesTransforms(0, Poses[Variante], false, true, true);
		}
	}
}

void APFArcheRig::Bras(const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	const FVector Cible = PointFaille - CentreArche;                  // tout est dans le repère de Centre
	// Visée en deux temps, retour après celui des anneaux : aucune antenne ne traverse un cerceau (calculé sur toute la séquence, 25/12).
	const float Visee = 0.7f * Doux(Rampe(TempsPose, 100.f, 124.f)) * (1.f - Doux(Rampe(TempsPose, 253.f, 269.f)))
		+ 0.3f * Doux(Rampe(TempsPose, 166.f, 177.f)) * (1.f - Doux(Rampe(TempsPose, 242.f, 251.f)));
	const float Souffle = E.Montage[3] * (T >= 0.f ? Cles(T, { {0.f, 0.45f}, {118.f, 0.6f}, {178.f, 1.f}, {220.f, 1.5f}, {226.f, 0.4f} }) : 0.45f);
	for (int32 Index = 0; Index < NbBras; ++Index)
	{
		const FQuat Azimut(FVector::ZAxisVector, FMath::DegreesToRadians(60.f * Index));
		const FVector Radial = Azimut.GetAxisX();
		// Pylône puis propulseur, plaque par plaque et déjà à leur place, comme les morceaux de Project Assembly aux phases précédentes.
		const float S = Piece(E.Montage[1], Index, NbBras, ChevauchementBras);
		const float Bras1 = Rampe(S, 0.f, 0.6f), Prop = Rampe(S, 0.4f, 1.f);
		Montre(Pylones[Index], Bras1 > 0.f);
		Construit(Pylones[Index], Bras1, FVector::XAxisVector, -5.f, 260.f);
		Pylones[Index]->SetRelativeTransform(FTransform(Azimut, Radial * (118.f * PFK) + FVector(0.0, 0.0, -18.f * PFK), FVector::OneVector));
		Montre(Propulseurs[Index], Prop > 0.f);
		Construit(Propulseurs[Index], Prop, FVector::XAxisVector, -90.f, 160.f);
		const FVector Place = Radial * (278.f * PFK) + FVector(0.0, 0.0, -18.f * PFK);
		Propulseurs[Index]->SetRelativeTransform(FTransform(Azimut, Place, FVector::OneVector));

		const float Tremble = 1.f + 0.05f * FMath::Sin(Temps * 23.f + Index * 1.7f) + 0.04f * FMath::Sin(Temps * 41.f + Index);
		// Après le passage du vaisseau, les propulseurs s'éteignent un par un, puis se rallument en veille.
		const float Eteint = T >= 0.f ? Doux(Rampe(T, 227.f + 0.9f * Index, 227.8f + 0.9f * Index)) * (1.f - Doux(Rampe(T, 244.f + 0.6f * Index, 246.f + 0.6f * Index))) : 0.f;
		const float Jet = Souffle * (1.f - Eteint);
		const bool bSouffle = Prop > 0.99f && Jet > 0.01f;
		Montre(Panaches[Index], bSouffle);
		if (bSouffle)
		{
			const float Large = 19.f * PFK * (0.75f + 0.3f * Jet);
			Panaches[Index]->SetRelativeTransform(FTransform(Azimut, Place + FVector(0.0, 0.0, -40.f * PFK), FVector(Large, Large, 210.f * PFK * Jet * Tremble)));
		}

		// Antenne laser : fourche (cap) et tête (inclinaison). Au repos elle balaie lentement le ciel.
		// Construite plaque par plaque comme le bras (25/12) : fourche, puis tête, dressée ; une fois finie, elle s'incline et se met à balayer.
		const float SAnt = Prop > 0.99f ? Piece(E.Montage[2], Index, NbBras, ChevauchementBras) : 0.f;
		const float Pose1 = Rampe(SAnt, 0.f, 0.4f), Pose2 = Rampe(SAnt, 0.3f, 0.85f);
		const float Ant = Doux(Rampe(SAnt, 0.85f, 1.f));
		const FVector Pied = Radial * (278.f * PFK) + FVector(0.0, 0.0, PiedAntenne * PFK);
		const FVector Axe = Pied + FVector(0.0, 0.0, 20.f * PFK);
		const FVector Tir = (Cible - Axe).GetSafeNormal();
		const float CapRepos = FMath::DegreesToRadians(60.f * Index) + 0.6f * FMath::Sin(Temps * 0.05f + Index);
		const float PenteRepos = 0.5f + 0.25f * FMath::Sin(Temps * 0.08f + Index * 2.f);
		const float Cap = CapRepos + FMath::FindDeltaAngleRadians(CapRepos, static_cast<float>(FMath::Atan2(Tir.Y, Tir.X))) * Visee;
		const float Pente = FMath::Lerp(PenteRepos, static_cast<float>(FMath::Acos(Tir.Z)), Visee) * Ant;
		const FQuat TourneCap(FVector::ZAxisVector, Cap);
		const FQuat TourneTete = TourneCap * FQuat(FVector::YAxisVector, Pente);
		Montre(Fourches[Index], Pose1 > 0.f);
		Construit(Fourches[Index], Pose1, FVector::ZAxisVector, -5.f, 48.f);
		Fourches[Index]->SetRelativeTransform(FTransform(TourneCap, Pied, FVector::OneVector));
		Montre(Tetes[Index], Pose2 > 0.f);
		Construit(Tetes[Index], Pose2, FVector::ZAxisVector, -36.f, 184.f);

		// Rayon : de la pointe à la faille, un propulseur après l'autre. Recul sec au départ du tir, puis retour lent.
		const float Debut = 178.f + 0.35f * Index;
		const float Recul = T >= Debut && T < 221.f ? 11.f * Rampe(T, Debut, Debut + 0.08f) * (1.f - 0.75f * Doux(Rampe(T, Debut + 0.1f, Debut + 1.6f))) + 0.5f * FMath::Sin(Temps * 47.f + Index) : 0.f;
		Tetes[Index]->SetRelativeTransform(FTransform(TourneTete, Axe - TourneTete.GetAxisZ() * (Recul * PFK), FVector::OneVector));
		const float Allume = T >= Debut && T < 221.f && Ant > 0.99f ? Doux(Rampe(T, Debut, Debut + 1.2f)) : 0.f;
		const float Coupe = 1.f - Doux(Rampe(T, 219.6f, 221.f));
		const FVector Pointe = Axe + TourneTete.GetAxisZ() * ((86.f - Recul) * PFK);
		const FVector Vers = Cible - Pointe;
		const FQuat Oriente = FQuat::FindBetweenNormals(FVector::UpVector, Vers.GetSafeNormal());
		const bool bRayon = Allume > 0.f && Coupe > 0.01f;
		Montre(RayonsCoeur[Index], bRayon);
		Montre(RayonsHalo[Index], bRayon);
		if (bRayon)
		{
			const float Bat = (1.f + 0.18f * FMath::Sin(Temps * 37.f + Index * 2.1f)) * Coupe;
			RayonsCoeur[Index]->SetRelativeTransform(FTransform(Oriente, Pointe, FVector(0.9f * PFK * Bat, 0.9f * PFK * Bat, Vers.Size() * Allume)));
			RayonsHalo[Index]->SetRelativeTransform(FTransform(Oriente, Pointe, FVector(4.f * PFK * Bat, 4.f * PFK * Bat, Vers.Size() * Allume)));
		}
		// Impulsions qui courent de la pointe vers la faille.
		for (int32 Numero = 0; Numero < 2; ++Numero)
		{
			UStaticMeshComponent* Impulsion = Impulsions[Index * 2 + Numero];
			const float Course = FMath::Frac(Temps * 0.85f + 0.5f * Numero + 0.17f * Index);
			const bool bCourt = bRayon && Course < Allume;
			Montre(Impulsion, bCourt);
			if (bCourt) { Impulsion->SetRelativeTransform(FTransform(Oriente, Pointe + Vers * Course, FVector(5.5f * PFK * Coupe, 5.5f * PFK * Coupe, 48.f * PFK))); }
			// Vapeur : deux bouffées sortent de la culasse et montent pendant le refroidissement.
			UStaticMeshComponent* Vapeur = Vapeurs[Index * 2 + Numero];
			const float Age = FMath::Frac((T - 221.f) / 3.2f + 0.5f * Numero);
			const float Force = T >= 221.f && T < 236.f && Ant > 0.99f ? (1.f - Rampe(T, 228.f, 236.f)) * FMath::Sin(Age * UE_PI) : 0.f;
			Montre(Vapeur, Force > 0.03f);
			if (Force > 0.03f)
			{
				const float Gros = (6.f + 20.f * Age) * PFK * FMath::Sqrt(Force);
				Vapeur->SetRelativeTransform(FTransform(FQuat::Identity, Axe - TourneTete.GetAxisZ() * (12.f * PFK) + FVector(4.f * FMath::Sin(Index * 2.f + Numero), 4.f * FMath::Cos(Index * 3.f), 46.f * Age) * PFK, FVector(Gros, Gros, Gros * 1.3f)));
			}
		}
		// Charge à la pointe, avant et pendant le tir.
		const float Charge = T >= 0.f && Ant > 0.99f ? Cles(T, { {165.f, 0.f}, {177.f, 5.f}, {178.5f, 12.f}, {181.f, 7.f}, {219.f, 9.f}, {221.f, 0.f} }) : 0.f;
		Montre(Etincelles[Index], Charge > 0.05f);
		if (Charge > 0.05f) { PoseEtoile(Etincelles[Index], Pointe, 5.f * Charge * PFK * Tremble, 0.4f * Index + 0.2f * FMath::Sin(Temps * 9.f)); }
	}
}

void APFArcheRig::Faille(const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	// Les missiles du jeu arrivent vers 190 s, sa faille (NS_PA_Wormhole) vit de 191,8 à 231,7 s, le vaisseau y entre vers 226 s.
	// Après le passage du vaisseau (25/12) : elle ne se referme plus en fente, elle s'effrite du bord vers le centre jusqu'à 237,5 s.
	// L'ouverture (190 à 206 s) a plusieurs styles : PFArcheOuverture.h.
	const FPFArcheOuverture& O = Ouverture;
	const bool bOuverte = T >= 190.f && T < 237.6f;
	Montre(FailleRacine, bOuverte);
	if (bOuverte)
	{
		constexpr float Taille = 1.9f * PFK;                          // rayon 190 m de la démo ; maillage : rayon 100
		const float X = O.X * Cles(T, { {206.f, 1.f}, {225.5f, 1.05f}, {227.f, 1.25f}, {230.f, 1.f}, {237.5f, 0.82f} });
		const float Y = O.Y * Cles(T, { {206.f, 1.f}, {225.5f, 1.05f}, {227.f, 1.25f}, {230.f, 1.f}, {237.5f, 0.82f} });
		const float Vit = 1.f + 0.015f * FMath::Sin(Temps * 3.1f);
		FailleRacine->SetRelativeScale3D(FVector(X * Vit, Y * Vit, FMath::Max(X, 0.05f)) * Taille);
		FailleRacine->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart) * FQuat(FVector::ZAxisVector, O.Tourne));
		// Le cercle lumineux et les arcs suivent le bord du trou pendant qu'il grandit.
		const FVector Front(O.Front(), O.Front(), 1.0);
		if (FailleHalo) { FailleHalo->SetRelativeScale3D(Front); }
		if (FailleBord) { FailleBord->SetRelativeScale3D(Front); }
		for (UStaticMeshComponent* Arc : FailleEclairs) { Arc->SetRelativeScale3D(Front); }
		MinuterieEclairs -= GetWorld()->GetDeltaSeconds();
		if (MinuterieEclairs <= 0.f)
		{
			MinuterieEclairs = FMath::FRandRange(0.05f, 0.14f);
			for (UStaticMeshComponent* Arc : FailleEclairs) { Arc->SetVisibility(T < 231.5f && E.Fermeture <= 0.f && FMath::FRand() < O.Arcs); }
		}
	}
	// Boule d'énergie au point de convergence, puis éclair du passage du vaisseau.
	const float RayonBoule = O.Boule * PFK;
	Montre(Boule, RayonBoule > 0.2f);
	Montre(BouleHalo, RayonBoule > 0.2f);
	if (RayonBoule > 0.2f)
	{
		const float Bat = 1.f + 0.06f * FMath::Sin(Temps * 29.f);
		Boule->SetRelativeScale3D(FVector(RayonBoule * 0.35f * Bat));
		PoseEtoile(BouleHalo, PointFaille, 5.f * RayonBoule * Bat, 0.1f * Temps);
	}
	// Passage du vaisseau et fermeture : éclair en étoile avec halo.
	const float RayonEclair = T >= 0.f && T < FPFArcheOuverture::Fin ? (O.EclairForce > 0.01f ? O.Eclair * PFK : 0.f) : T >= 0.f ? Cles(T, { {225.8f, 0.f}, {226.7f, 260.f}, {227.2f, 720.f}, {229.8f, 60.f}, {231.4f, 90.f}, {232.2f, 360.f}, {237.f, 560.f} }) * PFK : 0.f;
	// Fermeture : l'éclair ne rétrécit plus d'un coup, il pâlit en s'étalant pendant cinq secondes (son intensité est dans Lumieres).
	Montre(Eclair, RayonEclair > 2.f && T < 237.f);
	if (RayonEclair > 2.f) { PoseEtoile(Eclair, PointFaille, RayonEclair, 0.f); }
	// Lumière de la faille : elle suit son ouverture, tremble avec les éclairs et claque au passage du vaisseau.
	const float Eclaire = T >= 0.f && T < FPFArcheOuverture::Fin ? O.Lumiere * (1.f - E.Fermeture) : T >= 0.f ? Cles(T, { {225.5f, 1.f}, {227.f, 3.f}, {230.f, 1.f}, {231.8f, 1.8f}, {238.f, 0.f} }) : 0.f;
	Montre(LumiereFaille, Eclaire > 0.01f);
	if (Eclaire > 0.01f)
	{
		LumiereFaille->SetAttenuationRadius(static_cast<float>(2600.0 * GetActorScale3D().X));
		LumiereFaille->SetIntensity(9.f * Eclaire * E.Lumiere * (0.9f + 0.1f * FMath::Sin(Temps * 23.f) + 0.08f * FMath::Sin(Temps * 57.f)));
	}
	// Onde de choc (25/12, tktoma : « fais-le se désagréger petit à petit, et moins dérangeant ») : plus fine et moins blanche, elle s'effrite
	// par morceaux en s'éloignant pendant 18 s (Usure, dans M_PFArcheOnde).
	const bool bOnde = T >= 231.7f && T < 247.f;
	const bool bContracte = O.OndeForce > 0.001f;          // ouverture « implosion » : le même anneau, qui se referme sur le point
	Montre(Onde, bOnde || bContracte);
	if (bContracte)
	{
		if (MatOnde)
		{
			MatOnde->SetScalarParameterValue(TEXT("Usure"), O.OndeUsure);
			MatOnde->SetScalarParameterValue(TEXT("Deforme"), 0.03f);
		}
		Onde->SetRelativeScale3D(FVector(O.Onde * PFK));
	}
	else if (bOnde)
	{
		// Anneau doux qui s'élargit et part en poussière en s'éloignant (M_PFArcheOnde) : plus rien à voir vers 245 s, bien avant qu'on le cache.
		const float Part = Rampe(T, 231.7f, 247.f);
		const float Rayon = FMath::Lerp(130.f, 640.f, 1.f - FMath::Pow(1.f - Part, 2.2f)) * PFK;
		const float Usure = Doux(Rampe(T, 231.2f, 246.5f));
		if (MatOnde)
		{
			MatOnde->SetScalarParameterValue(TEXT("Usure"), Usure);
			MatOnde->SetScalarParameterValue(TEXT("Deforme"), 0.05f * FMath::Square(1.f - Usure));
		}
		Onde->SetRelativeScale3D(FVector(Rayon, Rayon, Rayon * FMath::Lerp(1.6f, 0.7f, Part)));
	}
}

void APFArcheRig::FermeTrouDeVer(float T)
{
	if (T < 226.f || T >= 231.8f)
	{
		TrouDeVer.Reset();
		return;
	}
	if (!TrouDeVer.IsValid())
	{
		if (T > 229.f) { return; }                    // aperçu sans la séquence du jeu : il n'y en a pas, on ne cherche plus
		for (TObjectIterator<UFXSystemComponent> It; It; ++It)
		{
			const UFXSystemAsset* Effet = It->GetWorld() == GetWorld() ? It->GetFXSystemAsset() : nullptr;
			if (Effet && Effet->GetFName() == FName(TEXT("NS_PA_Wormhole")))
			{
				TrouDeVer = *It;
				UE_LOG(LogProjetFusion, Display, TEXT("[Arche] trou de ver du jeu trouvé à %.1f s"), T);
				break;
			}
		}
	}
	if (UFXSystemComponent* Comp = TrouDeVer.Get(); Comp && T >= 227.15f && Comp->GetVisibleFlag())
	{
		Comp->SetVisibility(false, true);
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] trou de ver du jeu caché à %.1f s, dans l'éclair"), T);
	}
}

void APFArcheRig::Debris(const FPFArcheEtat& E)
{
	// Débris en spirale, aspirés vers le centre de la faille (repère de Racine).
	const float T = E.Lancement;
	const bool bActif = T >= 193.f && T < 232.f;
	Montre(Cailloux, bActif);
	if (!bActif) { return; }
	const FQuat Plan = FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart);
	const float Force = Rampe(T, 193.f, 199.f) * (1.f - Rampe(T, 229.5f, 231.8f));
	TArray<FTransform> Poses;
	Poses.Reserve(NbCailloux);
	for (int32 Index = 0; Index < NbCailloux; ++Index)
	{
		const float Graine = FMath::Frac(FMath::Sin(Index * 12.9898f) * 43758.547f), Graine2 = FMath::Frac(FMath::Sin(Index * 78.233f) * 12543.123f);
		const float Vie = FMath::Frac(Temps * (0.05f + 0.05f * Graine) + Graine2);         // 0 = au loin, 1 = avalé
		const float Rayon = 560.f * FMath::Pow(1.f - Vie, 0.6f) * (0.6f + 0.5f * Graine2) + 6.f;
		const float Angle = UE_TWO_PI * Graine + 5.f * Vie * Vie + 0.4f * Vie;
		const FVector Local(Rayon * FMath::Cos(Angle), Rayon * FMath::Sin(Angle), -(1.f - Vie) * (60.f + 260.f * Graine));
		const float Taille = (6.f + 19.f * Graine * Graine2 + 7.f * Graine) * FMath::Clamp(Vie * 6.f, 0.f, 1.f) * FMath::Clamp((1.f - Vie) * 8.f, 0.f, 1.f) * Force;
		const FQuat Roule(FVector(Graine, Graine2, 0.5).GetSafeNormal(), Temps * (0.6f + 2.f * Graine));
		Poses.Add(FTransform(Roule, PointFaille + Plan.RotateVector(Local), FVector(FMath::Max(0.001f, Taille))));
	}
	Cailloux->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
}

void APFArcheRig::SonsDuJeu(float Avant, float T)
{
	// Secours tant que les sons du mod ne sont pas importés (pf_sons.py) : trois sons du jeu, joués à la caméra.
	struct FSon { float Quand; const TCHAR* Nom; };
	static const FSon Liste[] = {
		{ 117.f, TEXT("Play_F_PA_Sequence_4_PropulsionCage_Retract") },                    // la porte du quai s'ouvre
		{ 172.f, TEXT("Play_F_PA_Sequence_Ship_StartMoving_ChargeAndIgnition") },          // charge puis tir des antennes
		{ 231.7f, TEXT("Play_F_ProjectAssembly_Launch_ShockWave") } };                     // onde de choc
	const APlayerController* Joueur = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	USceneComponent* Camera = Joueur && Joueur->PlayerCameraManager ? Joueur->PlayerCameraManager->GetRootComponent() : nullptr;
	if (!Camera) { return; }
	for (const FSon& Son : Liste)
	{
		if (Avant >= Son.Quand || T < Son.Quand) { continue; }
		TObjectPtr<UAkAudioEvent>& Evenement = SonsCharges.FindOrAdd(FName(Son.Nom));
		if (!Evenement)
		{
			const FString Chemin = FString::Printf(TEXT("/Game/WwiseAudio/Events/Buildable/Factory/ProjectAssembly/%s.%s"), Son.Nom, Son.Nom);
			Evenement = LoadObject<UAkAudioEvent>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!Evenement) { UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] son du jeu introuvable : %s"), Son.Nom); continue; }
		int32 Lecture = 0;
		UAkGameplayStatics::PostAkEventAttached(Evenement, Camera, NAME_None, 0, FOnAkPostEventCallback(), TArray<FAkExternalSourceInfo>(), Lecture, true);
	}
}

void APFArcheRig::Fond(int32 Rang, int32 Numero, float Volume, float Hauteur, float Dt)
{
	NiveauFond[Rang] = FMath::FInterpConstantTo(NiveauFond[Rang], Volume, Dt, 0.8f);
	UAudioComponent* Voix = VoixFond[Rang];
	if (NiveauFond[Rang] < 0.01f)
	{
		if (Voix) { FPFSoundBank::Release(Voix, 0.1f); VoixFond[Rang] = nullptr; }
		return;
	}
	if (!IsValid(Voix) || !Voix->IsPlaying())
	{
		if (Voix) { FPFSoundBank::Release(Voix, 0.f); }
		Voix = FPFSoundBank::Play2D(GetWorld(), JeuDeSons, Numero, NiveauFond[Rang], Hauteur);
		VoixFond[Rang] = Voix;
	}
	if (Voix)
	{
		Voix->SetVolumeMultiplier(FMath::Max(0.001f, NiveauFond[Rang] * FPFSoundBank::GetVolume()));
		Voix->SetPitchMultiplier(Hauteur);
	}
}

/**
 * Sons de l'Arche (Modeles3D/Sons/train_jeu.py, 23/12), calés sur les mêmes temps que les mouvements. La séquence du jeu garde les siens
 * (vaisseau, missiles). Montage : entendu autour de l'ascenseur (plein à 150 m, plus rien à 900 m), quand quelque chose bouge vraiment.
 */
void APFArcheRig::Sons(const FPFArcheEtat& E)
{
	const float T = E.Lancement, Avant = LancementAvant;
	LancementAvant = T;
	float MontagePrecedent[4];
	for (int32 Index = 0; Index < 4; ++Index) { MontagePrecedent[Index] = MontageAvant[Index]; MontageAvant[Index] = E.Montage[Index]; }
	const bool bAvance = T >= 0.f && Avant >= 0.f && T > Avant && T - Avant <= 1.f;
	UWorld* World = GetWorld();
	if (!World) { return; }
	if (VoixFond.Num() != NbFonds) { VoixFond.SetNum(NbFonds); }
	if (!FPFSoundBank::HasSounds(JeuDeSons))
	{
		if (bAvance) { SonsDuJeu(Avant, T); }
		return;
	}
	const float Dt = World->GetDeltaSeconds();
	const APlayerController* Joueur = World->GetFirstPlayerController();
	const float Distance = Joueur && Joueur->PlayerCameraManager ? static_cast<float>(FVector::Dist2D(Joueur->PlayerCameraManager->GetCameraLocation(), GetActorLocation())) : 1.e9f;
	const float Pres = FMath::Max(E.bApercu ? 0.7f : 0.f, 1.f - Rampe(Distance, 15000.f, 90000.f));
	auto Joue = [World](int32 Numero, float Volume, float Hauteur = 1.f) { if (Volume > 0.02f) { FPFSoundBank::Play2D(World, JeuDeSons, Numero, Volume, Hauteur); } };

	// ---- Montage : une pièce qui se pose, un treillis qui se déploie, une antenne qui se dresse.
	bool bChantier = false;
	if (T < 0.f && MontagePrecedent[0] >= 0.f)
	{
		auto Avancee = [&](int32 Index) { const float D = E.Montage[Index] - MontagePrecedent[Index]; return D > 0.f && D < 0.1f; };
		for (int32 Index = 0; Index < 3; ++Index) { bChantier |= Avancee(Index); }
		if (Avancee(0))
		{
			auto Poses = [](float M) { return FMath::Clamp(FMath::FloorToInt((M - 0.12f) / 0.88f * (3 * NbSegments + 5) - 6.f) + 1, 0, 3 * NbSegments); };
			const int32 Maintenant = Poses(E.Montage[0]);
			if (Maintenant / 3 > Poses(MontagePrecedent[0]) / 3) { Joue(2, Pres * FMath::FRandRange(0.6f, 1.f), FMath::FRandRange(0.9f, 1.08f)); }
			MinuterieSoudure -= Dt;
			if (E.Montage[0] > 0.12f && MinuterieSoudure <= 0.f)
			{
				MinuterieSoudure = FMath::FRandRange(0.5f, 1.6f);
				Joue(3, Pres * FMath::FRandRange(0.5f, 1.f));
			}
		}
		for (int32 Etape = 1; Etape <= 2; ++Etape)
		{
			if (!Avancee(Etape)) { continue; }
			const float A = MontagePrecedent[Etape] * NbBras, B = E.Montage[Etape] * NbBras;       // un bras commence ou finit à chaque sixième, à peu près
			const bool bDebut = A <= 0.f || (FMath::FloorToInt(B) > FMath::FloorToInt(A) && B < NbBras);
			if (bDebut) { Joue(Etape == 1 ? 4 : 6, Pres, FMath::FRandRange(0.95f, 1.05f)); }
			if (Etape == 1 && FMath::FloorToInt(B + 0.01f) > FMath::FloorToInt(A + 0.01f)) { Joue(5, Pres, FMath::FRandRange(0.94f, 1.04f)); }
		}
		if (Avancee(3) && MontagePrecedent[3] <= 0.f) { Joue(7, FMath::Max(Pres, 0.35f)); }           // le cœur : entendu de loin
	}
	Fond(0, 1, bChantier ? Pres : 0.f, 1.f, Dt);
	Fond(1, 8, T < 0.f && E.Montage[3] >= 1.f && !E.bParti ? Pres : 0.f, 1.f, Dt);

	// ---- Lancement.
	const float Tour_s = T >= 0.f ? Cles(T, { {150.f, 2.f}, {178.f, 20.f}, {221.f, 60.f}, {230.f, 50.f}, {250.f, 2.f} }) / 60.f : 0.f;      // même loi que Anneaux
	Fond(2, 11, T >= 150.f ? Rampe(T, 150.f, 165.f) * (1.f - Rampe(T, 238.f, 251.f)) * (0.35f + 0.65f * Tour_s) : 0.f, 0.62f + 0.7f * Tour_s, Dt);
	Fond(3, 14, T >= 178.f && T < 221.f ? Rampe(T, 178.f, 180.f) : 0.f, 1.f + 0.06f * Rampe(T, 190.f, 221.f), Dt);
	Fond(4, 17, T >= 194.f && T < 230.8f ? Rampe(T, 194.f, 199.f) * (1.f + 0.4f * Rampe(T, 225.5f, 227.f)) : 0.f, 1.f + 0.18f * Rampe(T, 225.f, 227.f), Dt);
	if (!bAvance) { return; }
	struct FMoment { float Quand; int32 Numero; float Volume; float Hauteur; };
	static const FMoment Moments[] = {
		{ 100.f, 9, 1.f, 1.f }, { 117.f, 10, 1.f, 1.f }, { 165.f, 12, 1.f, 1.f },
		{ 178.f, 13, 1.f, 1.f }, { 178.35f, 13, 0.85f, 1.04f }, { 178.7f, 13, 0.9f, 0.96f }, { 179.05f, 13, 0.8f, 1.06f }, { 179.4f, 13, 0.85f, 0.98f }, { 179.75f, 13, 0.95f, 0.93f },
		{ 179.f, 15, 1.f, 1.f }, { 191.f, 16, 0.9f, 1.f }, { 221.f, 21, 1.f, 1.f }, { 222.8f, 18, 0.9f, 1.f },
		{ 227.f, 20, 1.f, 1.f }, { 227.9f, 20, 0.9f, 0.97f }, { 228.8f, 20, 0.9f, 0.94f }, { 229.7f, 20, 0.85f, 0.91f }, { 230.6f, 20, 0.8f, 0.88f }, { 231.5f, 20, 0.7f, 0.85f },
		{ 229.7f, 19, 1.f, 1.f } };
	for (const FMoment& Moment : Moments)
	{
		if (Avant < Moment.Quand && T >= Moment.Quand) { Joue(Moment.Numero, Moment.Volume, Moment.Hauteur); }
	}
}

void APFArcheRig::EndPlay(const EEndPlayReason::Type Raison)
{
	for (TObjectPtr<UAudioComponent>& Voix : VoixFond)
	{
		FPFSoundBank::Release(Voix, Raison == EEndPlayReason::Destroyed ? 1.f : 0.f);
		Voix = nullptr;
	}
	Super::EndPlay(Raison);
}

void APFArcheRig::Lumieres(const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	const float L = E.Lumiere;
	auto Lampe = [this, L](const TCHAR* Nom, float Valeur)
	{
		if (const TObjectPtr<UMaterialInstanceDynamic>* Mat = Lampes.Find(FName(Nom))) { (*Mat)->SetScalarParameterValue(TEXT("Lumiere"), Valeur * L); }
	};
	auto Fx = [L](UMaterialInstanceDynamic* Mat, float Valeur) { if (Mat) { Mat->SetScalarParameterValue(TEXT("Intensite"), Valeur * L); } };
	const float Coeur = E.Montage[3];
	// Impulsion lente au repos, rapide pendant la charge des lasers.
	const float Pouls = 0.5f + 0.5f * FMath::Sin(Temps * (T >= 163.f && T < 221.f ? 7.f : 1.4f));
	const float Regime = T >= 0.f ? Cles(T, { {100.f, 1.f}, {126.f, 1.6f}, {178.f, 3.f}, {220.f, 4.f}, {224.f, 1.f} }) : 1.f;
	Lampe(TEXT("MI_PFArche_bandeau"), 0.4f + Coeur * (3.f + 2.f * Pouls) * Regime);
	Lampe(TEXT("MI_PFArche_feu"), 0.4f + Coeur * 4.f * Regime);
	Lampe(TEXT("MI_PFArche_tuyere"), 0.2f + Coeur * 4.f * Regime);
	Lampe(TEXT("MI_PFArche_antenne"), 0.3f + Coeur * (T >= 0.f ? Cles(T, { {100.f, 2.f}, {124.f, 6.f}, {165.f, 8.f}, {178.f, 25.f}, {219.f, 30.f}, {223.f, 2.f} }) : 2.f));
	// Feux d'obstacle rouges : un éclat toutes les 2 s.
	const float Phase = FMath::Frac(Temps * 0.5f);
	Lampe(TEXT("MI_PFArche_balise"), Phase < 0.16f ? 30.f : 0.6f);
	if (const TObjectPtr<UMaterialInstanceDynamic>* Mat = Lampes.Find(FName(TEXT("MI_PFArche_antenne"))))
	{
		(*Mat)->SetScalarParameterValue(TEXT("Vague"), T >= 163.f && T < 221.f ? 1.f : 0.6f);     // la lumière court de la base vers la pointe
	}
	Fx(MatPanache, 2.2f * Regime);
	Fx(MatLueur, (5.f + 0.8f * FMath::Sin(Temps * 2.3f)) * (1.f - 0.6f * Rampe(T, 228.f, 237.5f)));
	Fx(MatImpulsion, 12.f);
	Fx(MatSoudure, 10.f);
	Fx(MatVapeur, 0.35f);
	// Fermeture : décroissance exponentielle, car une lumière bien plus forte que le blanc reste blanche puis s'éteint d'un coup. Le rond autour s'efface aussi.
	const float Ferme = FMath::Max(0.f, T - 231.9f);
	const FPFArcheOuverture& O = Ouverture;
	const bool bIntro = T >= 0.f && T < FPFArcheOuverture::Fin;
	Fx(MatEclair, bIntro ? O.EclairForce : FMath::Lerp(9.f, 3.f, Rampe(T, 228.f, 230.f)) * FMath::Exp(-0.9f * Ferme) * (1.f - Rampe(T, 235.5f, 237.f)));
	if (MatEclair) { MatEclair->SetScalarParameterValue(TEXT("Branches"), FMath::Lerp(1.f, 0.2f, Rampe(T, 231.4f, 232.2f))); }
	Fx(MatCoeur, 14.f);
	Fx(MatHalo, 3.f + 1.4f * FMath::Sin(Temps * 31.f));
	// Le cercle blanc du bord pâlit après l'éclair ; la lueur et la faille s'effritent.
	const float UsureFaille = bIntro ? FMath::Max(O.Usure, E.Fermeture) : T >= 0.f ? FMath::Pow(Rampe(T, 228.f, 237.5f), 0.9f) : 0.f;
	Fx(MatBord, 2.2f * O.Bord * (1.f - E.Fermeture) * FMath::Exp(-1.1f * FMath::Max(0.f, T - 227.4f)));
	if (MatLueur) { MatLueur->SetScalarParameterValue(TEXT("Usure"), UsureFaille); }
	Fx(MatBoule, 6.f);
	Fx(MatOnde, bIntro ? O.OndeForce : 0.62f * Doux(Rampe(T, 231.7f, 233.2f)) * FMath::Pow(1.f - Doux(Rampe(T, 231.2f, 246.5f)), 0.8f));
	if (const TObjectPtr<UMaterialInstanceDynamic>* Mat = Lampes.Find(FName(TEXT("MI_PFArche_faille")))) 
	{
		(*Mat)->SetScalarParameterValue(TEXT("Intensite"), 3.f * L * (bIntro ? O.Eclat : 1.f - 0.4f * UsureFaille));
		(*Mat)->SetScalarParameterValue(TEXT("Ouvert"), O.Ouvert);
		(*Mat)->SetScalarParameterValue(TEXT("Usure"), UsureFaille);
	}
}

void APFArcheRig::Avance(float DeltaSeconds, const FPFArcheEtat& Etat)
{
	if (!Tour) { return; }
	Temps += DeltaSeconds;
	Ouverture = FPFArcheOuverture::Calcule(Etat.Ouverture, Etat.Lancement);
	// Pendant le tir, le grand anneau bascule et passait au travers de la colonne : le vaisseau parti (126 s), elle remonte de moitié, et
	// redescend quand les anneaux ont repris leur place (252 s).
	if (Etat.Lancement >= 0.f) { TempsPose = Etat.Lancement; }
	else if (TempsPose >= 0.f) { TempsPose = TempsPose < 100.f || TempsPose > 270.f ? -1.f : FMath::Max(TempsPose, 236.f) + DeltaSeconds; }
	const bool bTir = Etat.Lancement >= 128.f && Etat.Lancement < 252.f;
	ColonneTir = FMath::FInterpConstantTo(ColonneTir, bTir ? 0.5f : 1.f, DeltaSeconds, 0.1f);
	FPFArcheEtat EtatTour = Etat;
	EtatTour.Colonne = FMath::Min(Etat.Colonne, ColonneTir);
	Colonne(EtatTour);
	Capsules(EtatTour);
	Anneaux(DeltaSeconds, Etat);
	Bras(Etat);
	Faille(Etat);
	FermeTrouDeVer(Etat.Lancement);
	Debris(Etat);
	Lumieres(Etat);
	Sons(Etat);
}
