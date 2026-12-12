#include "Content/PFArche.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "FGGamePhase.h"
#include "FGGamePhaseManager.h"
#include "Buildables/FGBuildableSpaceElevator.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace PFArche
{
	static const TCHAR* PhaseName = TEXT("PFGamePhase_Arche");

	UFGGamePhase* GetOrCreatePhase()
	{
		// Même méthode que les messages du codex : propriétaire et nom fixes.
		UObject* Outer = GetMutableDefault<UPFSchematic_Thermodynamique>();
		if (UFGGamePhase* Existing = FindObject<UFGGamePhase>(Outer, PhaseName)) { return Existing; }
		UFGGamePhase* Phase = NewObject<UFGGamePhase>(Outer, UFGGamePhase::StaticClass(), PhaseName, RF_Public | RF_MarkAsRootSet);
		Phase->mDisplayName = LOCTEXT("Phase_Arche", "Phase 6 : L'Arche");
		Phase->mLastTierOfPhase = PFBalance::ArcheLastTier;
		Phase->mPriority = 0.f; // fixée à l'insertion (juste avant la victoire)
		Phase->mGamePhase = EGP_NA;
		// Coûts du prototype (réglables) : les 4 pièces de l'Arche.
		Phase->mCosts = {
			FItemAmount(UPFDesc_ArcheCoque::StaticClass(), PFBalance::ArcheCoque),
			FItemAmount(UPFDesc_ArchePropulseur::StaticClass(), PFBalance::ArchePropulseur),
			FItemAmount(UPFDesc_ArcheMoteur::StaticClass(), PFBalance::ArcheMoteur),
			FItemAmount(UPFDesc_ArcheCoeur::StaticClass(), PFBalance::ArcheCoeur),
		};
		return Phase;
	}

	bool InsertInto(TArray<UFGGamePhase*>& Phases)
	{
		// Phases du jeu 1.0 (relevé /pf_phases du 2026-12-12) : 0 Onboarding, 1 Distribution Platform, 2 Construction Dock,
		// 3 Main Body, 4 Propulsion Systems (enum FoodCourt), 5 Assembly (enum Victory, dernière livraison du jeu),
		// puis Launch et Completed (sans coût, enum N/A). L'Arche se place APRÈS Assembly et AVANT Launch :
		// livrer Assembly ouvre les paliers 10-11 sans finir la partie ; livrer l'Arche lance la fin normale.
		// (Avant ce correctif, l'Arche était insérée avant Assembly : fin du jeu jamais atteinte, phase « 7 » invalide.)
		UFGGamePhase* Arche = GetOrCreatePhase();
		if (Phases.Contains(Arche)) { return false; }
		// Assembly : la phase d'enum Victory au premier passage ; ensuite on s'en souvient (son enum est changé plus bas,
		// et la liste triée du jeu repasse ici sans l'Arche).
		static TWeakObjectPtr<UFGGamePhase> KnownAssembly;
		int32 AssemblyIndex = KnownAssembly.IsValid() ? Phases.IndexOfByKey(KnownAssembly.Get()) : INDEX_NONE;
		for (int32 Index = 0; AssemblyIndex == INDEX_NONE && Index < Phases.Num(); ++Index)
		{
			if (Phases[Index] && Phases[Index] != Arche && Phases[Index]->mGamePhase == EGP_Victory) { AssemblyIndex = Index; }
		}
		if (AssemblyIndex != INDEX_NONE) { KnownAssembly = Phases[AssemblyIndex]; }
		if (AssemblyIndex == INDEX_NONE)
		{
			Arche->mPriority = Phases.Num() > 0 && Phases.Last() ? Phases.Last()->mPriority + 1.f : 0.f;
			Phases.Add(Arche);
			return true;
		}
		UFGGamePhase* Assembly = Phases[AssemblyIndex];
		// Tests du 2026-12-12 : le terminal de lancement s'ouvre dès que la phase ACTUELLE (dernière livrée) a un enum
		// ≥ Victory — vu avec Assembly en Victory (18:35) puis en N/A (18:48), jamais avec Propulsion (FoodCourt).
		// Donc : Assembly passe en FoodCourt, l'Arche prend Victory. L'étiquette d'Assembly reste en place (sans elle,
		// l'ascenseur n'affichait plus les coûts de l'Arche) et l'Arche la copie (visuel de l'ascenseur au maximum).
		Arche->mPhaseTag = Assembly->mPhaseTag;
		Arche->mGamePhase = EGP_Victory;
		Assembly->mGamePhase = EGP_FoodCourt;
		// Paliers accessibles = palier max de la phase ACTUELLE (dernière livrée) : Assembly livrée doit ouvrir 10-11,
		// sinon les pièces de l'Arche sont infabricables.
		Assembly->mLastTierOfPhase = FMath::Max(Assembly->mLastTierOfPhase, Arche->mLastTierOfPhase);
		// Tri du jeu : palier max, puis priorité. Les phases d'après (Launch, Completed) passent au palier 11 pour rester
		// derrière l'Arche ; l'Arche prend une priorité entre Assembly et Launch.
		const UFGGamePhase* Next = Phases.IsValidIndex(AssemblyIndex + 1) ? Phases[AssemblyIndex + 1] : nullptr;
		Arche->mPriority = Next ? (Assembly->mPriority + Next->mPriority) * 0.5f : Assembly->mPriority + 1.f;
		for (int32 Index = AssemblyIndex + 1; Index < Phases.Num(); ++Index)
		{
			if (Phases[Index]) { Phases[Index]->mLastTierOfPhase = FMath::Max(Phases[Index]->mLastTierOfPhase, Arche->mLastTierOfPhase); }
		}
		Phases.Insert(Arche, AssemblyIndex + 1);
		return true;
	}

	static TArray<TObjectPtr<UFGGamePhase>>* CachedPhases(AFGGamePhaseManager* Manager)
	{
		static FArrayProperty* Property = FindFProperty<FArrayProperty>(AFGGamePhaseManager::StaticClass(), TEXT("mCachedGamePhases"));
		return Property && Manager ? Property->ContainerPtrToValuePtr<TArray<TObjectPtr<UFGGamePhase>>>(Manager) : nullptr;
	}

	void InjectInto(AFGGamePhaseManager* Manager, const TCHAR* When)
	{
		TArray<TObjectPtr<UFGGamePhase>>* Cached = CachedPhases(Manager);
		if (!Cached)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] %s : liste des phases introuvable (mCachedGamePhases)"), When);
			return;
		}
		TArray<UFGGamePhase*> Phases;
		for (const TObjectPtr<UFGGamePhase>& Phase : *Cached) { Phases.Add(Phase.Get()); }
		if (Phases.Num() == 0)
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s : liste encore vide, rien à faire"), When);
			return;
		}
		if (!InsertInto(Phases)) { return; }
		Cached->Reset();
		for (UFGGamePhase* Phase : Phases) { Cached->Add(Phase); }
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s : phase « L'Arche » insérée. Phases :"), When);
		for (const FString& Line : Describe(Manager)) { UE_LOG(LogProjetFusion, Display, TEXT("[Arche]   %s"), *Line); }
	}

	/** Vrai tant que l'Arche n'est pas livrée (phase actuelle avant elle dans la liste). */
	static bool BeforeArche(AFGGamePhaseManager* Manager)
	{
		TArray<TObjectPtr<UFGGamePhase>>* Cached = CachedPhases(Manager);
		if (!Cached || !Manager) { return false; }
		const int32 ArcheIndex = Cached->IndexOfByKey(GetOrCreatePhase());
		const int32 CurrentIndex = Cached->IndexOfByKey(Manager->GetCurrentGamePhase());
		return ArcheIndex != INDEX_NONE && CurrentIndex != INDEX_NONE && CurrentIndex < ArcheIndex;
	}

	TArray<FString> Describe(AFGGamePhaseManager* Manager)
	{
		TArray<FString> Lines;
		TArray<TObjectPtr<UFGGamePhase>>* Cached = CachedPhases(Manager);
		if (!Cached) { Lines.Add(TEXT("liste des phases introuvable")); return Lines; }
		const UFGGamePhase* Current = Manager->GetCurrentGamePhase();
		const UFGGamePhase* Target = Manager->GetTargetGamePhase();
		for (int32 Index = 0; Index < Cached->Num(); ++Index)
		{
			const UFGGamePhase* Phase = (*Cached)[Index].Get();
			if (!Phase) { Lines.Add(FString::Printf(TEXT("%d : (vide)"), Index)); continue; }
			Lines.Add(FString::Printf(TEXT("%d : %s | palier max %d | priorité %.1f | enum %d | %d coût(s)%s%s"),
				Index, *Phase->mDisplayName.ToString(), Phase->mLastTierOfPhase, Phase->mPriority, static_cast<int32>(Phase->mGamePhase.GetValue()),
				Phase->mCosts.Num(), Phase == Current ? TEXT(" | ACTUELLE") : TEXT(""), Phase == Target ? TEXT(" | CIBLE") : TEXT("")));
		}
		Lines.Add(FString::Printf(TEXT("Partie terminée : %s"), Manager->GetGameIsCompleted() ? TEXT("oui") : TEXT("non")));
		return Lines;
	}

	void InstallHooks()
	{
		AFGGamePhaseManager* Sample = GetMutableDefault<AFGGamePhaseManager>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGGamePhaseManager::PostInitializeComponents, Sample,
			[](AFGGamePhaseManager* Self) { InjectInto(Self, TEXT("création")); });
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGGamePhaseManager::BeginPlay, Sample,
			[](AFGGamePhaseManager* Self) { InjectInto(Self, TEXT("démarrage")); });
		// Terminal de lancement ouvert dès Assembly livrée (tests du 2026-12-12, ni l'enum ni l'étiquette n'y font rien) :
		// l'ascenseur et le gestionnaire ne se disent « au bout » qu'une fois l'Arche livrée.
		SUBSCRIBE_METHOD(AFGBuildableSpaceElevator::IsFullyUpgraded,
			[](auto& Scope, AFGBuildableSpaceElevator* Self)
			{
				if (BeforeArche(AFGGamePhaseManager::Get(Self))) { Scope.Override(false); }
			});
		SUBSCRIBE_METHOD(AFGGamePhaseManager::IsLastGamePhaseReached,
			[](auto& Scope, const AFGGamePhaseManager* Self)
			{
				if (BeforeArche(const_cast<AFGGamePhaseManager*>(Self))) { Scope.Override(false); }
			});
		// Liste triée utilisée ailleurs (interface de l'ascenseur ?) : même insertion.
		SUBSCRIBE_METHOD(UFGGamePhase::GetAllGamePhaseAssetsSorted,
			[](auto& Scope)
			{
				TArray<UFGGamePhase*> Phases = Scope();
				if (InsertInto(Phases)) { Scope.Override(Phases); }
			});
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] hooks du gestionnaire de phases installés (prototype)"));
	}
}

#undef LOCTEXT_NAMESPACE
