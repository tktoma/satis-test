#include "Heat/PFHeatHooks.h"
#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Patching/NativeHookManager.h"
#include "Hologram/FGPipelineHologram.h"
#include "FGConstructDisqualifier.h"
#include "Components/SplineComponent.h"
#include "Thermal/PFThermal.h"

namespace
{
	/** Vrai si la machine est en arrêt de sécurité (vitesse 0). Lu depuis les threads de production. */
	bool IsShutdown(const AFGBuildableFactory* Factory)
	{
		return APFHeatSubsystem::GetSpeedMultiplier(Factory) <= 0.001f;
	}
}

/*
 * Factory_TickProducing est protégée dans les classes du jeu.
 * On prend son adresse depuis une classe dérivée (accès autorisé), sans jamais l'instancier.
 * Le hook réduit le temps écoulé (dt) passé à la production : une machine à 50 % de vitesse
 * avance deux fois moins vite, une machine en arrêt de sécurité n'avance plus.
 */

struct FPFManufacturerHook : public AFGBuildableManufacturer
{
	static void Install()
	{
		AFGBuildableManufacturer* Sample = GetMutableDefault<AFGBuildableManufacturer>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableManufacturer* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		// Arrêt de sécurité : la machine ne produit plus du tout (animations, sons et
		// consommation électrique s'arrêtent comme pour une machine sans ingrédients).
		SUBSCRIBE_METHOD_VIRTUAL(FPFManufacturerHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableManufacturer* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

struct FPFExtractorHook : public AFGBuildableResourceExtractor
{
	static void Install()
	{
		AFGBuildableResourceExtractor* Sample = GetMutableDefault<AFGBuildableResourceExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::Factory_TickProducing, Sample,
			[](auto& Scope, AFGBuildableResourceExtractor* Self, float Dt)
			{
				const float Multiplier = APFHeatSubsystem::GetSpeedMultiplier(Self);
				if (Multiplier < 0.999f)
				{
					Scope(Self, Dt * Multiplier);
				}
			});

		SUBSCRIBE_METHOD_VIRTUAL(FPFExtractorHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableResourceExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/** Le puits de fracturation a sa propre version de CanProduce. */
struct FPFFrackingHook : public AFGBuildableFrackingExtractor
{
	static void Install()
	{
		AFGBuildableFrackingExtractor* Sample = GetMutableDefault<AFGBuildableFrackingExtractor>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFFrackingHook::CanProduce_Implementation, Sample,
			[](auto& Scope, const AFGBuildableFrackingExtractor* Self)
			{
				if (IsShutdown(Self)) { Scope.Override(false); }
			});
	}
};

/**
 * Câble thermique : un support n'accepte que 2 bouts de câble (point de passage).
 * Le jeu ne passe pas par nos ports pour s'accrocher à un support : on vérifie donc
 * directement dans l'hologramme du câble, à chaque contrôle de placement.
 */
struct FPFPipeHologramHook : public AFGPipelineHologram
{
	static USplineComponent* Spline(AFGPipelineHologram* Hologram)
	{
		return Hologram->*(&FPFPipeHologramHook::mSplineComponent);
	}

	static void Install()
	{
		AFGPipelineHologram* Sample = GetMutableDefault<AFGPipelineHologram>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFPipeHologramHook::CheckValidPlacement, Sample,
			[](AFGPipelineHologram* Self)
			{
				UClass* Built = Self ? Self->GetBuildClass().Get() : nullptr;
				if (!Built || !Built->IsChildOf(APFThermalCable::StaticClass())) { return; }
				// Diagnostic (temporaire) : à quoi le câble est accroché, 1 fois par seconde au plus.
				{
					static double LastLog = 0.0;
					const double Now = FPlatformTime::Seconds();
					if (Now - LastLog > 1.0)
					{
						LastLog = Now;
						auto& Snapped = Self->*(&FPFPipeHologramHook::mSnappedConnectionComponents);
						auto Describe = [](const UFGPipeConnectionComponentBase* C)
						{
							return C ? FString::Printf(TEXT("%s/%s (%s)"), C->GetOwner() ? *C->GetOwner()->GetName() : TEXT("?"), *C->GetName(), *C->GetClass()->GetName()) : FString(TEXT("rien"));
						};
						UE_LOG(LogProjetFusion, Display, TEXT("[Accroche] Hologramme câble : début = %s, fin = %s"), *Describe(Snapped[0]), *Describe(Snapped[1]));
					}
				}

				USplineComponent* SplineComp = Spline(Self);
				if (!SplineComp || SplineComp->GetNumberOfSplinePoints() < 2) { return; }

				const int32 Last = SplineComp->GetNumberOfSplinePoints() - 1;
				for (const int32 Point : { 0, Last })
				{
					const FVector End = SplineComp->GetLocationAtSplinePoint(Point, ESplineCoordinateSpace::World);
					if (APFThermalCable::CountEndsAt(Self, End) >= 2)
					{
						Self->AddConstructDisqualifier(UFGCDWireTooManyConnections::StaticClass());
						return;
					}
				}
			});
	}
};

void PFHeatHooks::Install()
{
	FPFManufacturerHook::Install();
	FPFExtractorHook::Install();
	FPFFrackingHook::Install();
	FPFPipeHologramHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : hooks de chaleur installés"));
}
