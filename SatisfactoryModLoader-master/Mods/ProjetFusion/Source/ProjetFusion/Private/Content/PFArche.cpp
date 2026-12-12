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
		// Test du 2026-12-12 18:35 : dès qu'Assembly est livrée, le jeu ouvre le terminal de lancement (et l'objectif
		// « Launch Project Assembly »), alors que l'Arche n'est pas livrée ; le lancement tourne en boucle. Le jeu reconnaît
		// la phase finale par son étiquette / son enum : l'Arche les prend, Assembly devient une phase ordinaire.
		// Échange fait une seule fois (les passages suivants trouvent Assembly déjà vidée).
		if (Assembly->mPhaseTag.IsValid())
		{
			Arche->mPhaseTag = Assembly->mPhaseTag;
			Assembly->mPhaseTag = FGameplayTag();
		}
		Arche->mGamePhase = EGP_Victory;
		Assembly->mGamePhase = EGP_NA;
		// Tri du jeu : palier max, puis priorité. Les phases d'après (Launch, Completed) passent au palier 11 pour rester
		// derrière l'Arche ; l'Arche prend une priorité entre Assembly et Launch. Assembly garde son palier (9).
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
