#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"

/**
 * Roues des trains Mk2 (25/12, tktoma : « animation saccadée ») : elles ne suivent plus les os du jeu, seulement le bogie, et tournent ici.
 * À 240 km/h, une roue de 74 cm avance d'environ 90° par image à 60 images/s : avec des rayons identiques, l'œil la voit sauter ou reculer.
 * La vitesse visible est donc juste à basse vitesse, puis plafonnée en douceur bien sous un demi-écart entre deux pales, selon la cadence de l'image.
 * Commun à la locomotive et au wagon ; purement visuel.
 */
struct FPFTrainWheels
{
	static constexpr float RadiusCm = 74.f;         // Modeles3D/Machines/LocomotiveMk2/locomotive_mk2.py
	static constexpr float BladeStep = 72.f;        // 5 pales
	static constexpr float MaxStepShare = 0.28f;    // part d'un écart entre deux pales, par image, au plus
	static constexpr float MaxRate = 1300.f;        // degrés par seconde, même à très haute cadence

	void Add(UStaticMeshComponent* Wheel, const FTransform& Rest)
	{
		if (!Wheel) { return; }
		Wheels.Add(Wheel);
		Rests.Add(Rest);
	}

	/** Chaque image, même loin : la place précédente doit rester à jour. bTurn : poser les roues (assez près pour être vues). */
	void Update(const USceneComponent* Vehicle, float DeltaTime, bool bTurn)
	{
		if (!Vehicle || DeltaTime < 1.e-4f) { return; }
		// Chemin parcouru dans le sens du véhicule : juste pour l'hôte et les invités, en marche avant comme en marche arrière.
		const FVector Here = Vehicle->GetComponentLocation();
		const FTransform& Place = Vehicle->GetComponentTransform();
		float Speed = bPlaced ? static_cast<float>(FVector::DotProduct(Here - Previous, Place.GetUnitAxis(EAxis::X))) / DeltaTime : 0.f;
		if (FMath::Abs(Speed) > 12000.f) { Speed = 0.f; }                         // téléporté ou chargé, pas roulé
		Previous = Here;
		bPlaced = true;

		FrameTime = FMath::FInterpTo(FrameTime, FMath::Clamp(DeltaTime, 1.f / 240.f, 1.f / 15.f), DeltaTime, 2.f);
		const float Limit = FMath::Min(MaxStepShare * BladeStep / FrameTime, MaxRate);
		const float Real = FMath::RadiansToDegrees(Speed / RadiusCm);
		const float Share = Real / Limit;
		const float Wanted = Real / FMath::Sqrt(1.f + Share * Share);
		Rate = FMath::Abs(Wanted) < 0.5f ? 0.f : FMath::FInterpTo(Rate, Wanted, DeltaTime, 9.f);
		Angle = FMath::Fmod(Angle + Rate * DeltaTime, 360.f);
		if (!bTurn) { return; }

		const FVector Side = Place.GetUnitAxis(EAxis::Y);
		for (int32 Index = 0; Index < Wheels.Num(); ++Index)
		{
			UStaticMeshComponent* Wheel = Wheels[Index].Get();
			if (!Wheel) { continue; }
			// L'axe des roues sort vers l'extérieur : celles de l'autre flanc tournent à l'envers dans leur repère.
			const float Sense = FVector::DotProduct(Wheel->GetComponentTransform().GetUnitAxis(EAxis::Z), Side) >= 0.0 ? 1.f : -1.f;
			const FQuat Spin(FVector::ZAxisVector, FMath::DegreesToRadians(Angle * Sense));
			Wheel->SetRelativeTransform(FTransform(Spin) * Rests[Index]);
		}
	}

private:
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Wheels;
	TArray<FTransform> Rests;            // par rapport à l'os du bogie
	FVector Previous = FVector::ZeroVector;
	float Rate = 0.f;                    // degrés par seconde
	float Angle = 0.f;
	float FrameTime = 1.f / 60.f;
	bool bPlaced = false;
};
