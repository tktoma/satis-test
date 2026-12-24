#include "Space/PFArche.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "FGProjectAssembly.h"
#include "FGGamePhase.h"
#include "FGGamePhaseManager.h"
#include "FGSchematicManager.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

namespace PFArche
{
	static const TCHAR* PhaseName = TEXT("PFGamePhase_Arche");

	/** Phase créée par le mod. Depuis le 2026-12-12 soir, c'est la COPIE de la phase 5 du jeu (Assembly : pâte nucléaire,
	 *  sculpteur biochimique…), placée juste avant ; la phase « Assembly » du jeu, elle, devient l'Arche (voir InsertInto).
	 *  Nom d'objet inchangé (PFGamePhase_Arche) : les sauvegardes le retrouvent par son chemin. */
	UFGGamePhase* GetOrCreatePhase()
	{
		// Même méthode que les messages du codex : propriétaire et nom fixes.
		UObject* Outer = GetMutableDefault<UPFSchematic_Thermodynamique>();
		if (UFGGamePhase* Existing = FindObject<UFGGamePhase>(Outer, PhaseName)) { return Existing; }
		UFGGamePhase* Phase = NewObject<UFGGamePhase>(Outer, UFGGamePhase::StaticClass(), PhaseName, RF_Public | RF_MarkAsRootSet);
		Phase->mDisplayName = LOCTEXT("Phase_Assembly", "Assembly"); // remplacé par le nom du jeu, dans sa langue, à l'échange (InsertInto)
		Phase->mLastTierOfPhase = PFBalance::ArcheLastTier; // livrée, elle ouvre les paliers 10 et 11
		Phase->mPriority = 0.5f;
		// Numéro affiché = numéro du jeu (24/12, tktoma : « le grand titre affiche PHASE 5 sur les deux phases et les messages d'ADA de fin
		// de phase 5 n'arrivent qu'à la phase 6 »). Les titres et les messages d'ADA lisent ce numéro : 5 ici, 6 pour l'Arche.
		Phase->mGamePhase = EGP_Victory;
		return Phase;
	}

	bool InsertInto(TArray<UFGGamePhase*>& Phases)
	{
		// Phases du jeu 1.0 (relevé /pf_phases du 2026-12-12) : 0 Onboarding, 1 Distribution Platform, 2 Construction Dock,
		// 3 Main Body, 4 Propulsion Systems, 5 Assembly (dernière livraison), puis Launch et Completed (sans coût).
		// Tests du 2026-12-12 : dès que la phase ACTUELLE est l'asset « Assembly » du jeu, l'ascenseur n'ouvre plus que le
		// terminal de lancement (ni l'enum, ni l'étiquette, ni IsFullyUpgraded n'y changent rien : le Blueprint compare
		// sans doute l'asset lui-même). Donc l'asset Assembly DEVIENT l'Arche (ses coûts = les 4 pièces de l'Arche), et
		// une copie de l'Assembly d'origine (phase du mod) passe devant :
		//   4 Propulsion → 5 copie d'Assembly (coûts du jeu, ouvre 10-11) → 6 Assembly = L'Arche → Launch → Completed.
		UFGGamePhase* Copy = GetOrCreatePhase();
		if (Phases.Contains(Copy)) { return false; }
		static TWeakObjectPtr<UFGGamePhase> KnownAssembly;
		int32 AssemblyIndex = KnownAssembly.IsValid() ? Phases.IndexOfByKey(KnownAssembly.Get()) : INDEX_NONE;
		for (int32 Index = 0; AssemblyIndex == INDEX_NONE && Index < Phases.Num(); ++Index)
		{
			if (Phases[Index] && (Phases[Index]->mGamePhase == EGP_Victory || Phases[Index]->GetName() == TEXT("GP_Project_Assembly_Phase_5"))) { AssemblyIndex = Index; }
		}
		if (AssemblyIndex == INDEX_NONE)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] phase Assembly (enum Victory) introuvable : rien inséré"));
			return false;
		}
		UFGGamePhase* Assembly = Phases[AssemblyIndex];
		KnownAssembly = Assembly;

		// Échange des coûts. Test du 2026-12-12 19:25 : avec un simple drapeau « déjà fait », l'échange était perdu (les
		// assets de phase sont rechargés entre le menu et la partie) → la phase 6 redevenait la phase 5 du jeu. On regarde
		// donc l'asset lui-même : tant que ses coûts ne sont pas ceux de l'Arche, on (re)fait l'échange.
		const bool bAssemblyIsArche = Assembly->mCosts.ContainsByPredicate([](const FItemAmount& Cost) { return Cost.ItemClass == UPFDesc_ArcheCoque::StaticClass(); });
		if (!bAssemblyIsArche)
		{
			Copy->mCosts = Assembly->mCosts;
			Copy->mPhaseTag = Assembly->mPhaseTag; // même visuel
			Copy->mDisplayName = Assembly->mDisplayName; // sans numéro : les écrans du jeu écrivent « PHASE 5 » au-dessus
			Assembly->mDisplayName = LOCTEXT("Phase_Arche", "L'Arche");
			Assembly->mCosts = {
				FItemAmount(UPFDesc_ArcheCoque::StaticClass(), PFBalance::ArcheCoque),
				FItemAmount(UPFDesc_ArchePropulseur::StaticClass(), PFBalance::ArchePropulseur),
				FItemAmount(UPFDesc_ArcheMoteur::StaticClass(), PFBalance::ArcheMoteur),
				FItemAmount(UPFDesc_ArcheCoeur::StaticClass(), PFBalance::ArcheCoeur),
			};
			UE_LOG(LogProjetFusion, Display, TEXT("[Arche] coûts échangés : %s = copie d'Assembly, %s = l'Arche"), *Copy->GetName(), *Assembly->GetPathName());
		}
		Assembly->mGamePhase = EGP_NA; // 6 : « PHASE 6 » dans les titres, et plus de message d'ADA de la phase 5 à sa livraison
		// Tri du jeu : palier max, puis priorité. Copie et Arche au palier 11 (paliers ouverts = palier max de la phase
		// actuelle), copie juste avant l'Arche ; Launch et Completed passent au palier 11 pour rester derrière.
		Assembly->mLastTierOfPhase = FMath::Max(Assembly->mLastTierOfPhase, PFBalance::ArcheLastTier);
		const UFGGamePhase* Previous = AssemblyIndex > 0 ? Phases[AssemblyIndex - 1] : nullptr;
		Copy->mPriority = Previous ? (Previous->mPriority + Assembly->mPriority) * 0.5f : Assembly->mPriority - 1.f;
		for (int32 Index = AssemblyIndex + 1; Index < Phases.Num(); ++Index)
		{
			if (Phases[Index]) { Phases[Index]->mLastTierOfPhase = FMath::Max(Phases[Index]->mLastTierOfPhase, PFBalance::ArcheLastTier); }
		}
		Phases.Insert(Copy, AssemblyIndex);
		return true;
	}

	static TArray<TObjectPtr<UFGGamePhase>>* CachedPhases(AFGGamePhaseManager* Manager)
	{
		static FArrayProperty* Property = FindFProperty<FArrayProperty>(AFGGamePhaseManager::StaticClass(), TEXT("mCachedGamePhases"));
		return Property && Manager ? Property->ContainerPtrToValuePtr<TArray<TObjectPtr<UFGGamePhase>>>(Manager) : nullptr;
	}

	/** La phase « Assembly » du jeu, devenue l'Arche (reconnue à ses coûts), et sa place dans la liste. */
	static UFGGamePhase* TrouverArche(AFGGamePhaseManager* Manager, int32& OutIndex)
	{
		OutIndex = INDEX_NONE;
		const TArray<TObjectPtr<UFGGamePhase>>* Cached = CachedPhases(Manager);
		for (int32 Index = 0; Cached && Index < Cached->Num(); ++Index)
		{
			UFGGamePhase* Phase = (*Cached)[Index].Get();
			if (Phase && Phase->mCosts.ContainsByPredicate([](const FItemAmount& Cost) { return Cost.ItemClass == UPFDesc_ArcheCoque::StaticClass(); }))
			{
				OutIndex = Index;
				return Phase;
			}
		}
		return nullptr;
	}

	void GetAvancement(AFGGamePhaseManager* Manager, float (&Out)[4])
	{
		for (float& Part : Out) { Part = 0.f; }
		int32 ArcheIndex = INDEX_NONE;
		const UFGGamePhase* Arche = Manager ? TrouverArche(Manager, ArcheIndex) : nullptr;
		const UFGGamePhase* Current = Manager ? Manager->GetCurrentGamePhase() : nullptr;
		if (!Arche || !Current) { return; }
		const TArray<TObjectPtr<UFGGamePhase>>* Cached = CachedPhases(Manager);
		const int32 CurrentIndex = Cached->IndexOfByPredicate([Current](const TObjectPtr<UFGGamePhase>& Phase) { return Phase.Get() == Current; });
		if (CurrentIndex >= ArcheIndex) // Arche livrée (puis Launch et Completed)
		{
			for (float& Part : Out) { Part = 1.f; }
			return;
		}
		if (Manager->GetTargetGamePhase() != Arche) { return; }
		UClass* const Pieces[4] = { UPFDesc_ArcheCoque::StaticClass(), UPFDesc_ArchePropulseur::StaticClass(), UPFDesc_ArcheMoteur::StaticClass(), UPFDesc_ArcheCoeur::StaticClass() };
		TArray<FRemainingPhaseCost> Reste;
		Manager->GetRemainingPhaseCosts(Reste);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FRemainingPhaseCost* Cost = Reste.FindByPredicate([&Pieces, Index](const FRemainingPhaseCost& Entry) { return Entry.ItemClass == Pieces[Index]; });
			if (Cost && Cost->TotalCost > 0) { Out[Index] = FMath::Clamp(1.f - static_cast<float>(Cost->RemainingCost) / static_cast<float>(Cost->TotalCost), 0.f, 1.f); }
			else if (!Cost && Reste.Num() > 0) { Out[Index] = 1.f; } // plus dans la liste : payé en entier
		}
	}

	bool CompleterProjectAssembly(AFGGamePhaseManager* Manager, UObject* Objet)
	{
		int32 ArcheIndex = INDEX_NONE;
		const UFGGamePhase* Arche = Manager ? TrouverArche(Manager, ArcheIndex) : nullptr;
		if (!Arche || !Objet) { return false; }
		UObject* Copie = GetOrCreatePhase();
		int32 Tables = 0;
		for (TFieldIterator<FMapProperty> It(Objet->GetClass()); It; ++It)
		{
			const FObjectPropertyBase* Cle = CastField<FObjectPropertyBase>(It->KeyProp);
			if (!Cle || !Cle->PropertyClass || !Cle->PropertyClass->IsChildOf(UFGGamePhase::StaticClass())) { continue; }
			FScriptMapHelper_InContainer Table(*It, Objet);
			int32 Modele = INDEX_NONE;
			bool bDeja = false;
			for (int32 Index = 0; Index < Table.GetMaxIndex(); ++Index)
			{
				if (!Table.IsValidIndex(Index)) { continue; }
				const UObject* Phase = Cle->GetObjectPropertyValue(Table.GetKeyPtr(Index));
				if (Phase == Copie) { bDeja = true; }
				if (Phase == Arche) { Modele = Index; }
			}
			if (bDeja || Modele == INDEX_NONE) { continue; }
			// Copie à part : ajouter une ligne peut déplacer la mémoire de la table.
			const FProperty* Valeur = It->ValueProp;
			void* Tampon = FMemory::Malloc(Valeur->GetSize(), Valeur->GetMinAlignment());
			Valeur->InitializeValue(Tampon);
			Valeur->CopyCompleteValue(Tampon, Table.GetValuePtr(Modele));
			Table.AddPair(&Copie, Tampon);
			Valeur->DestroyValue(Tampon);
			FMemory::Free(Tampon);
			++Tables;
		}
		if (Tables > 0) { UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s : phase du mod ajoutée à %d table(s) de maillages"), *Objet->GetName(), Tables); }
		return Tables > 0;
	}

	/** Complète la classe elle-même, avant que l'ascenseur crée Project Assembly. */
	static void CompleterClasse(AFGGamePhaseManager* Manager)
	{
		UClass* Classe = LoadClass<AFGProjectAssembly>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/ProjectAssembly/BP_ProjectAssembly.BP_ProjectAssembly_C"));
		if (Classe) { CompleterProjectAssembly(Manager, Classe->GetDefaultObject()); }
		else { UE_LOG(LogProjetFusion, Warning, TEXT("[Arche] BP_ProjectAssembly introuvable")); }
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
		if (!InsertInto(Phases)) { CompleterClasse(Manager); return; }
		Cached->Reset();
		for (UFGGamePhase* Phase : Phases) { Cached->Add(Phase); }
		UE_LOG(LogProjetFusion, Display, TEXT("[Arche] %s : phase « L'Arche » insérée. Phases :"), When);
		for (const FString& Line : Describe(Manager)) { UE_LOG(LogProjetFusion, Display, TEXT("[Arche]   %s"), *Line); }
		CompleterClasse(Manager);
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

	/**
	 * Paliers 10 et 11 (2026-12-24, tktoma : « les jalons créés ne se débloquent pas, ils n'ont pas de prix »).
	 * Le gestionnaire de jalons du jeu a un palier maximum (mMaxAllowedTechTier, 9 dans BP_SchematicManager). Au-dessus, il refuse en silence
	 * de choisir le jalon (CanSetAsActiveSchematic : le HUB reste donc sans prix) et de le donner une fois payé. On monte la limite, chez
	 * l'hôte comme chez les autres joueurs ; elle n'est pas sauvegardée, donc c'est refait à chaque chargement.
	 */
	static void RaiseTechTierLimit(AFGSchematicManager* Manager)
	{
		static FIntProperty* Property = FindFProperty<FIntProperty>(AFGSchematicManager::StaticClass(), TEXT("mMaxAllowedTechTier"));
		if (!Property || !Manager)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Jalons] mMaxAllowedTechTier introuvable : les paliers 10 et 11 ne pourront pas être achetés"));
			return;
		}
		const int32 Before = Property->GetPropertyValue_InContainer(Manager);
		if (Before < PFBalance::ArcheLastTier) { Property->SetPropertyValue_InContainer(Manager, PFBalance::ArcheLastTier); }
		UE_LOG(LogProjetFusion, Display, TEXT("[Jalons] palier maximum du HUB : %d -> %d"), Before, Property->GetPropertyValue_InContainer(Manager));
	}

	void InstallHooks()
	{
		AFGSchematicManager* SchematicSample = GetMutableDefault<AFGSchematicManager>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGSchematicManager::PreInitializeComponents, SchematicSample,
			[](AFGSchematicManager* Self) { RaiseTechTierLimit(Self); });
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
