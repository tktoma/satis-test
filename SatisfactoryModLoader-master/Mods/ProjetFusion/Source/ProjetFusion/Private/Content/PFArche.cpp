#include "Content/PFArche.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "FGGamePhase.h"
#include "FGGamePhaseManager.h"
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
		UFGGamePhase* Arche = GetOrCreatePhase();
		if (Phases.Contains(Arche)) { return false; }
		int32 VictoryIndex = INDEX_NONE;
		UFGGamePhase* Phase5 = nullptr;
		for (int32 Index = 0; Index < Phases.Num(); ++Index)
		{
			UFGGamePhase* Phase = Phases[Index];
			if (!Phase) { continue; }
			if (Phase->mGamePhase == EGP_Victory && VictoryIndex == INDEX_NONE) { VictoryIndex = Index; }
			if (Phase->mGamePhase == EGP_FoodCourt) { Phase5 = Phase; }
		}
		// Même visuel que la phase 5 (l'ascenseur au maximum) : même étiquette de phase.
		if (Phase5) { Arche->mPhaseTag = Phase5->mPhaseTag; }
		if (VictoryIndex != INDEX_NONE)
		{
			UFGGamePhase* Victory = Phases[VictoryIndex];
			// Le tri du jeu : palier max, puis priorité. La victoire passe au palier 11, juste après l'Arche.
			Victory->mLastTierOfPhase = FMath::Max(Victory->mLastTierOfPhase, Arche->mLastTierOfPhase);
			Arche->mPriority = Victory->mPriority - 1.f;
			Phases.Insert(Arche, VictoryIndex);
		}
		else
		{
			Arche->mPriority = Phases.Num() > 0 && Phases.Last() ? Phases.Last()->mPriority + 1.f : 0.f;
			Phases.Add(Arche);
		}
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
