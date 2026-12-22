#include "World/PFArcheRig.h"
#include "PFBalance.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include <initializer_list>

// Repère : celui de SK_PA (os du vaisseau du jeu), en unités du maillage. Les cotes viennent de arche_demo3.py
// (mètres de la démo) multipliées par PFK ; Blender (x, y, z) = Unreal (x, -y, z).
namespace
{
	constexpr float PFK = 1.f / 0.6f;
	constexpr int32 NbSegments = 24;            // par anneau
	constexpr int32 NbBras = 6;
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
	static const FName Noms[] = { FName(TEXT("MI_PFArche_bandeau")), FName(TEXT("MI_PFArche_antenne")), FName(TEXT("MI_PFArche_tuyere")),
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

UMaterialInstanceDynamic* APFArcheRig::Effet(const FLinearColor& Couleur, float BordDoux)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/ProjetFusion/Arche/Materiaux/MI_PFArche_rayon.MI_PFArche_rayon"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Base) { return nullptr; }
	UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base, this);
	Mat->SetVectorParameterValue(TEXT("Couleur"), Couleur);
	Mat->SetScalarParameterValue(TEXT("Doux"), BordDoux);
	Mat->SetScalarParameterValue(TEXT("Intensite"), 0.f);
	return Mat;
}

bool APFArcheRig::Construire()
{
	if (!Maillage(TEXT("Seg0")) || !Maillage(TEXT("Propulseur")) || !Maillage(TEXT("Faille"))) { return false; }

	auto Vide = [this](USceneComponent* Parent) -> USceneComponent*
	{
		USceneComponent* Comp = NewObject<USceneComponent>(this);
		Regle(Comp);
		Comp->SetupAttachment(Parent);
		Comp->RegisterComponent();
		return Comp;
	};
	MatCoeur = Effet(FLinearColor(0.75f, 0.92f, 1.f), 0.6f);
	MatHalo = Effet(FLinearColor(0.12f, 0.45f, 1.f), 2.f);
	MatPanache = Effet(FLinearColor(0.45f, 0.08f, 1.f), 2.f);
	MatBord = Effet(FLinearColor(0.6f, 0.88f, 1.f), 0.6f);
	MatBoule = Effet(FLinearColor(0.35f, 0.7f, 1.f), 2.5f);
	MatOnde = Effet(FLinearColor(0.35f, 0.7f, 1.f), 1.5f);

	Centre = Vide(Racine);
	Centre->SetRelativeLocation(CentreArche);
	// Colonne : du dessous de Project Assembly jusqu'à environ 1 km au-dessus de l'ascenseur (pas de tour dans la base).
	Tour = Ajoute(TEXT("Colonne"), Racine);
	Tour->SetRelativeLocation(FVector(0.0, 0.0, -355.0));

	UMaterialInterface* Gris = LoadObject<UMaterialInterface>(nullptr, TEXT("/ProjetFusion/Arche/Materiaux/MI_PFArche_gris.MI_PFArche_gris"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (int32 Anneau = 0; Anneau < 3; ++Anneau)
	{
		USceneComponent* Pivot = Vide(Centre);
		Pivots.Add(Pivot);
		UStaticMesh* Mesh = Maillage(*FString::Printf(TEXT("Seg%d"), Anneau));
		for (int32 Teinte = 0; Teinte < 2; ++Teinte)
		{
			UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(this);
			RegleMaillage(Comp);
			Comp->SetupAttachment(Pivot);
			Comp->SetStaticMesh(Mesh);
			if (Teinte == 1 && Gris)
			{
				for (int32 Index = 0; Index < Comp->GetNumMaterials(); ++Index)
				{
					const UMaterialInterface* Materiau = Comp->GetMaterial(Index);
					if (Materiau && Materiau->GetFName() == FName(TEXT("MI_PFArche_orange"))) { Comp->SetMaterial(Index, Gris); }
				}
			}
			BrancheLumieres(Comp);
			Comp->RegisterComponent();
			for (int32 Index = 0; Index < NbSegments / 2; ++Index)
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
		Etincelles.Add(AjouteEffet(TEXT("Eclat"), Centre, MatBoule));
	}

	FailleRacine = Vide(Racine);
	FailleRacine->SetRelativeLocationAndRotation(PointFaille, FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart));
	Ajoute(TEXT("Faille"), FailleRacine);
	AjouteEffet(TEXT("FailleBord"), FailleRacine, MatBord);
	for (int32 Index = 0; Index < 4; ++Index) { FailleEclairs.Add(AjouteEffet(*FString::Printf(TEXT("FailleEclair%d"), Index), FailleRacine, MatBord)); }
	Boule = AjouteEffet(TEXT("Eclat"), Racine, MatCoeur);
	BouleHalo = AjouteEffet(TEXT("Eclat"), Racine, MatBoule);
	Onde = AjouteEffet(TEXT("Onde"), Racine, MatOnde);
	Boule->SetRelativeLocation(PointFaille);
	BouleHalo->SetRelativeLocation(PointFaille);
	Onde->SetRelativeLocationAndRotation(PointFaille, FQuat::FindBetweenNormals(FVector::UpVector, AxeDepart));
	return true;
}

FVector APFArcheRig::PositionFaille() const
{
	return GetActorTransform().TransformPosition(PointFaille);
}

void APFArcheRig::Colonne(const FPFArcheEtat& E)
{
	const float Pousse = Doux(E.Montage[0] / 0.15f);
	Montre(Tour, Pousse > 0.001f);
	Tour->SetRelativeScale3D(FVector(1.0, 1.0, FMath::Max(0.001f, Pousse * 355.f / 400.f)));
}

void APFArcheRig::Anneaux(float Dt, const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	// 1. Pivots : inclinaison au repos, puis les deux grands anneaux s'alignent sur le trajet du vaisseau.
	static const FQuat Repos[3] = {
		FQuat::Identity,
		QuatBlender(FVector::ZAxisVector, -30.f) * QuatBlender(FVector::XAxisVector, 62.f),
		QuatBlender(FVector::ZAxisVector, 60.f) * QuatBlender(FVector::YAxisVector, 62.f) };
	const float Aligne = T >= 0.f ? Doux(Rampe(T, 163.f, 184.f)) * (1.f - Doux(Rampe(T, 236.f, 252.f))) : 0.f;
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
		Pivots[Anneau]->SetRelativeRotation(Pivot * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Rotation[Anneau])));
	}

	// 2. Segments : recalculés seulement pendant le montage ou quand la porte bouge.
	const float Porte = E.bParti ? 1.f : T >= 0.f ? Doux(Rampe(T, 117.f, 126.f)) : 0.f;
	if (FMath::IsNearlyEqual(E.Montage[0], DernierMontage, 1.e-5f) && FMath::IsNearlyEqual(Porte, DernierePorte, 1.e-5f)) { return; }
	DernierMontage = E.Montage[0];
	DernierePorte = Porte;
	const float Pose = FMath::Clamp((E.Montage[0] - 0.12f) / 0.88f, 0.f, 1.f);
	for (int32 Anneau = 0; Anneau < 3; ++Anneau)
	{
		TArray<FTransform> Poses[2];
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
			Poses[Index % 2].Add(FTransform(Tourne, Radial * (40.0 * Loin) + FVector(0.0, 0.0, -40.0 * Loin), Taille));
		}
		for (int32 Teinte = 0; Teinte < 2; ++Teinte)
		{
			UInstancedStaticMeshComponent* Comp = Segments[Anneau * 2 + Teinte];
			Montre(Comp, Pose > 0.f);
			Comp->BatchUpdateInstancesTransforms(0, Poses[Teinte], false, true, true);
		}
	}
}

void APFArcheRig::Bras(const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	const FVector Cible = PointFaille - CentreArche;                  // tout est dans le repère de Centre
	const float Visee = T >= 0.f ? Doux(Rampe(T, 100.f, 124.f)) * (1.f - Doux(Rampe(T, 238.f, 250.f))) : 0.f;
	const float Souffle = E.Montage[3] * (T >= 0.f ? Cles(T, { {0.f, 0.45f}, {118.f, 0.6f}, {178.f, 1.f}, {220.f, 1.5f}, {226.f, 0.4f} }) : 0.45f);
	for (int32 Index = 0; Index < NbBras; ++Index)
	{
		const FQuat Azimut(FVector::ZAxisVector, FMath::DegreesToRadians(60.f * Index));
		const FVector Radial = Azimut.GetAxisX();
		// Pylône puis propulseur : la première moitié de la pièce déploie le treillis, la seconde amène le propulseur.
		const float S = Piece(E.Montage[1], Index, NbBras, 0.f);
		const float Bras1 = Doux(S / 0.55f), Prop = Doux((S - 0.45f) / 0.55f);
		Montre(Pylones[Index], Bras1 > 0.001f);
		Pylones[Index]->SetRelativeTransform(FTransform(Azimut, Radial * (118.f * PFK) + FVector(0.0, 0.0, -18.f * PFK), FVector(FMath::Max(0.001f, Bras1), 1.0, 1.0)));
		Montre(Propulseurs[Index], Prop > 0.001f);
		const FVector Place = Radial * (278.f * PFK) + FVector(0.0, 0.0, -18.f * PFK);
		Propulseurs[Index]->SetRelativeTransform(FTransform(Azimut, Place + (Radial * 180.0 + FVector(0.0, 0.0, -220.0)) * FMath::Square(1.f - Prop), FVector(FMath::Clamp(Prop * 4.f, 0.001f, 1.f))));

		const float Tremble = 1.f + 0.05f * FMath::Sin(Temps * 23.f + Index * 1.7f) + 0.04f * FMath::Sin(Temps * 41.f + Index);
		const bool bSouffle = Prop > 0.99f && Souffle > 0.01f;
		Montre(Panaches[Index], bSouffle);
		if (bSouffle)
		{
			const float Large = 20.f * PFK * (0.8f + 0.3f * Souffle);
			Panaches[Index]->SetRelativeTransform(FTransform(Azimut, Place + FVector(0.0, 0.0, -44.f * PFK), FVector(Large, Large, 160.f * PFK * Souffle * Tremble)));
		}

		// Antenne laser : fourche (cap) et tête (inclinaison). Au repos elle balaie lentement le ciel.
		const float Ant = Prop > 0.99f ? Doux(Piece(E.Montage[2], Index, NbBras, 0.f)) : 0.f;
		const FVector Pied = Radial * (278.f * PFK) + FVector(0.0, 0.0, 30.f * PFK);
		const FVector Axe = Pied + FVector(0.0, 0.0, 20.f * PFK * Ant);
		const FVector Tir = (Cible - Axe).GetSafeNormal();
		const float CapRepos = FMath::DegreesToRadians(60.f * Index) + 0.6f * FMath::Sin(Temps * 0.05f + Index);
		const float PenteRepos = 0.5f + 0.25f * FMath::Sin(Temps * 0.08f + Index * 2.f);
		const float Cap = CapRepos + FMath::FindDeltaAngleRadians(CapRepos, static_cast<float>(FMath::Atan2(Tir.Y, Tir.X))) * Visee;
		const float Pente = FMath::Lerp(PenteRepos, static_cast<float>(FMath::Acos(Tir.Z)), Visee) * Ant;
		const FQuat TourneCap(FVector::ZAxisVector, Cap);
		const FQuat TourneTete = TourneCap * FQuat(FVector::YAxisVector, Pente);
		Montre(Fourches[Index], Ant > 0.001f);
		Fourches[Index]->SetRelativeTransform(FTransform(TourneCap, Pied, FVector(1.0, 1.0, FMath::Max(0.001f, Ant))));
		Montre(Tetes[Index], Ant > 0.001f);
		Tetes[Index]->SetRelativeTransform(FTransform(TourneTete, Axe, FVector(FMath::Max(0.001f, Ant))));

		// Rayon : de la pointe à la faille, un propulseur après l'autre.
		const float Debut = 178.f + 0.35f * Index;
		const float Allume = T >= Debut && T < 221.f && Ant > 0.99f ? Doux(Rampe(T, Debut, Debut + 1.2f)) : 0.f;
		const float Coupe = 1.f - Doux(Rampe(T, 219.6f, 221.f));
		const FVector Pointe = Axe + TourneTete.GetAxisZ() * (86.f * PFK);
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
		// Charge à la pointe, avant et pendant le tir.
		const float Charge = T >= 0.f && Ant > 0.99f ? Cles(T, { {165.f, 0.f}, {177.f, 5.f}, {178.5f, 12.f}, {181.f, 7.f}, {219.f, 9.f}, {221.f, 0.f} }) : 0.f;
		Montre(Etincelles[Index], Charge > 0.05f);
		if (Charge > 0.05f) { Etincelles[Index]->SetRelativeTransform(FTransform(FQuat::Identity, Pointe, FVector(Charge * PFK * Tremble))); }
	}
}

void APFArcheRig::Faille(const FPFArcheEtat& E)
{
	const float T = E.Lancement;
	// Les missiles du jeu arrivent vers 190 s, sa faille (NS_PA_Wormhole) vit de 191,8 à 231,7 s, le vaisseau y entre vers 226 s.
	const bool bOuverte = T >= 190.f && T < 232.6f;
	Montre(FailleRacine, bOuverte);
	if (bOuverte)
	{
		constexpr float Taille = 1.9f * PFK;                          // rayon 190 m de la démo ; maillage : rayon 100
		const float X = Cles(T, { {190.f, 0.002f}, {192.f, 0.03f}, {194.f, 0.06f}, {198.f, 0.85f}, {200.f, 1.f}, {225.5f, 1.05f}, {227.f, 1.25f}, {229.5f, 0.8f}, {231.7f, 0.05f}, {232.5f, 0.002f} });
		const float Y = Cles(T, { {190.f, 0.01f}, {192.f, 0.9f}, {194.f, 1.15f}, {198.f, 1.02f}, {200.f, 1.f}, {225.5f, 1.05f}, {227.f, 1.25f}, {229.5f, 1.1f}, {231.7f, 1.f}, {232.5f, 0.01f} });
		const float Vit = 1.f + 0.015f * FMath::Sin(Temps * 3.1f);
		FailleRacine->SetRelativeScale3D(FVector(X * Vit, Y * Vit, FMath::Max(X, 0.05f)) * Taille);
		MinuterieEclairs -= GetWorld()->GetDeltaSeconds();
		if (MinuterieEclairs <= 0.f)
		{
			MinuterieEclairs = FMath::FRandRange(0.05f, 0.14f);
			for (UStaticMeshComponent* Eclair : FailleEclairs) { Eclair->SetVisibility(FMath::FRand() < 0.4f); }
		}
	}
	// Boule d'énergie au point de convergence, puis éclair du passage du vaisseau.
	const float RayonBoule = T >= 0.f ? Cles(T, { {179.f, 0.f}, {183.f, 18.f}, {189.f, 34.f}, {191.f, 60.f}, {193.5f, 0.f}, {225.6f, 0.f}, {226.6f, 26.f}, {227.4f, 58.f}, {229.5f, 0.f} }) * PFK : 0.f;
	Montre(Boule, RayonBoule > 0.2f);
	Montre(BouleHalo, RayonBoule > 0.2f);
	if (RayonBoule > 0.2f)
	{
		const float Bat = 1.f + 0.06f * FMath::Sin(Temps * 29.f);
		Boule->SetRelativeScale3D(FVector(RayonBoule * 0.35f * Bat));
		BouleHalo->SetRelativeScale3D(FVector(RayonBoule * Bat));
	}
	const bool bOnde = T >= 231.7f && T < 237.5f;
	Montre(Onde, bOnde);
	if (bOnde) { Onde->SetRelativeScale3D(FVector(FMath::Lerp(5.f, 900.f, Rampe(T, 231.7f, 237.5f)) * PFK)); }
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
	Fx(MatPanache, 2.f * Regime);
	Fx(MatCoeur, 14.f);
	Fx(MatHalo, 3.f + 1.4f * FMath::Sin(Temps * 31.f));
	Fx(MatBord, 9.f);
	Fx(MatBoule, 6.f);
	Fx(MatOnde, 4.f * FMath::Square(1.f - Rampe(T, 231.7f, 237.5f)));
	if (const TObjectPtr<UMaterialInstanceDynamic>* Mat = Lampes.Find(FName(TEXT("MI_PFArche_faille")))) { (*Mat)->SetScalarParameterValue(TEXT("Intensite"), 3.f * L); }
}

void APFArcheRig::Avance(float DeltaSeconds, const FPFArcheEtat& Etat)
{
	if (!Tour) { return; }
	Temps += DeltaSeconds;
	Colonne(Etat);
	Anneaux(DeltaSeconds, Etat);
	Bras(Etat);
	Faille(Etat);
	Lumieres(Etat);
}
