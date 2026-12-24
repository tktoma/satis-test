#include "Equipment/PFLaserTrail.h"
#include "Core/PFBalance.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

// Outils partagés avec les équipements (PFEquipment.cpp).
namespace PFEquip
{
	UMaterialInterface* Material(const TCHAR* Name);
}

namespace PFTrail
{
	constexpr int32 MaxPieces = 260;       // au-delà, les plus vieux morceaux sont repris
	constexpr float Step = 8.f;            // cm entre deux morceaux
	constexpr float Margin = 4.f;          // fondu de chaque côté d'un joint : deux morceaux voisins s'y additionnent exactement
	constexpr float HalfWidth = 9.f;       // demi-largeur, bords noircis compris
	constexpr float MaxGap = 250.f;        // plus loin d'une image à l'autre : autre surface, autre traînée
	constexpr float FadeStart = 20.f;      // s : la trace noire commence à s'effacer
	constexpr float FadeTime = 8.f;
}

APFLaserTrail::APFLaserTrail()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetCanBeDamaged(false);
	Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	RootComponent = Origin;
}

void APFLaserTrail::Remove(int32 Index)
{
	if (!Pieces.IsValidIndex(Index)) { return; }
	Pieces[Index].bUsed = false;
	if (Decals[Index]) { Decals[Index]->SetVisibility(false); }
}

int32 APFLaserTrail::Lay(const FVector& From, const FVector& To, const FVector& Normal, float HalfWidth, bool bRound)
{
	int32 Index = Next;
	if (Index >= Pieces.Num())
	{
		UMaterialInterface* Base = PFEquip::Material(TEXT("M_PFBrulureLaser"));
		if (!Base)
		{
			static bool bSaid = false;
			if (!bSaid) { bSaid = true; UE_LOG(LogProjetFusion, Warning, TEXT("[Équipements] M_PFBrulureLaser absent : pas de traînée du laser (Outils/pf_equipements.py dans l'éditeur, puis Alpakit)")); }
			return INDEX_NONE;
		}
		UMaterialInstanceDynamic* Burn = UMaterialInstanceDynamic::Create(Base, this);
		UDecalComponent* Mark = NewObject<UDecalComponent>(this);
		Mark->SetMobility(EComponentMobility::Movable);
		Mark->SetupAttachment(RootComponent);
		Mark->SetDecalMaterial(Burn);
		Mark->SetFadeScreenSize(0.0005f);
		Mark->RegisterComponent();
		Decals.Add(Mark);
		Materials.Add(Burn);
		Pieces.AddDefaulted();
	}
	Next = (Index + 1) % PFTrail::MaxPieces;

	const FVector Out = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	FVector Along = FVector::VectorPlaneProject(To - From, Out);
	const float HalfLength = bRound ? 0.f : 0.5f * static_cast<float>(Along.Size());
	if (bRound || !Along.Normalize())
	{
		FVector Other;
		Out.FindBestAxisVectors(Along, Other);
	}
	// Un décalque se projette le long de son axe X ; son image a sa largeur sur Y et sa longueur sur Z.
	const float Reach = bRound ? HalfWidth : HalfLength + PFTrail::Margin;
	UDecalComponent* Mark = Decals[Index];
	Mark->DecalSize = FVector(FMath::Clamp(12.f + HalfLength * 0.6f, 12.f, 70.f), HalfWidth, Reach);
	Mark->SetWorldLocationAndRotation((From + To) * 0.5, FRotationMatrix::MakeFromXZ(-Out, Along).ToQuat());
	Mark->SetVisibility(true);
	Mark->MarkRenderStateDirty();
	UMaterialInstanceDynamic* Burn = Materials[Index];
	Burn->SetScalarParameterValue(TEXT("Demi"), Reach);
	Burn->SetScalarParameterValue(TEXT("Largeur"), HalfWidth);
	Burn->SetScalarParameterValue(TEXT("Marge"), PFTrail::Margin);
	Burn->SetScalarParameterValue(TEXT("Rond"), bRound ? 1.f : 0.f);
	Burn->SetScalarParameterValue(TEXT("Depart"), Travelled + HalfLength);
	Burn->SetScalarParameterValue(TEXT("Age"), 0.f);
	Burn->SetScalarParameterValue(TEXT("Fondu"), 1.f);
	Pieces[Index].Age = 0.f;
	Pieces[Index].bUsed = true;
	return Index;
}

void APFLaserTrail::Follow(const FVector& Point, const FVector& Normal, float DeltaSeconds)
{
	const float Gap = static_cast<float>(FVector::Dist(Point, LastPoint));
	if (bDown && (Gap > PFTrail::MaxGap || FVector::DotProduct(Normal, LastNormal) < 0.35)) { Lift(); }
	if (!bDown)
	{
		bDown = true;
		LastPoint = Point;
		LastNormal = Normal;
		Dwell = 0.f;
		Travelled = FMath::FRandRange(0.f, 500.f);
		Pool = Lay(Point, Point, Normal, PFTrail::HalfWidth, true);
		return;
	}
	if (Gap < PFTrail::Step)
	{
		Dwell += DeltaSeconds;
		if (Pool == INDEX_NONE && Dwell > 0.12f) { Pool = Lay(LastPoint, LastPoint, LastNormal, PFTrail::HalfWidth, true); }
		if (Pool != INDEX_NONE)
		{
			// Rayon immobile : la flaque de matière fondue s'élargit.
			const float Size = PFTrail::HalfWidth * (1.f + 0.7f * (1.f - FMath::Exp(-Dwell * 0.9f)));
			UDecalComponent* Mark = Decals[Pool];
			if (FMath::Abs(Mark->DecalSize.Y - Size) > 0.15)
			{
				Mark->DecalSize = FVector(14.0, Size, Size);
				Mark->MarkRenderStateDirty();
				Materials[Pool]->SetScalarParameterValue(TEXT("Demi"), Size);
				Materials[Pool]->SetScalarParameterValue(TEXT("Largeur"), Size);
			}
		}
		return;
	}
	Lay(LastPoint, Point, (Normal + LastNormal).GetSafeNormal(UE_SMALL_NUMBER, Normal), PFTrail::HalfWidth, false);
	Travelled += Gap;
	// Passage rapide : pas de point plus marqué au départ. Rayon resté sur place : la flaque reste et refroidit.
	if (Pool != INDEX_NONE && Dwell < 0.2f) { Remove(Pool); }
	Pool = INDEX_NONE;
	Dwell = 0.f;
	LastPoint = Point;
	LastNormal = Normal;
}

void APFLaserTrail::Lift()
{
	bDown = false;
	Pool = INDEX_NONE;
	Dwell = 0.f;
}

void APFLaserTrail::Finish()
{
	Lift();
	bFinished = true;
}

void APFLaserTrail::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	bool bAny = false;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece& Piece = Pieces[i];
		if (!Piece.bUsed) { continue; }
		bAny = true;
		if (i == Pool) { continue; }         // encore sous le rayon : ne refroidit pas
		Piece.Age += DeltaSeconds;
		const float Fade = 1.f - (Piece.Age - PFTrail::FadeStart) / PFTrail::FadeTime;
		if (Fade <= 0.f) { Remove(i); continue; }
		if (Piece.Age < 9.f) { Materials[i]->SetScalarParameterValue(TEXT("Age"), Piece.Age); }
		if (Fade < 1.f) { Materials[i]->SetScalarParameterValue(TEXT("Fondu"), Fade); }
	}
	if (bFinished && !bAny) { Destroy(); }
}
