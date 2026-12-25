#include "Space/PFArcheSubsystem.h"
#include "Space/PFArche.h"
#include "Core/PFBalance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FGGamePhase.h"
#include "FGGamePhaseManager.h"
#include "FGGameState.h"
#include "Buildables/FGBuildableSpaceElevator.h"
#include "FGProjectAssembly.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "UObject/UnrealType.h"

APFArcheSubsystem::APFArcheSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnLocal;
	PrimaryActorTick.bCanEverTick = true;
}

APFArcheSubsystem* APFArcheSubsystem::Trouver(const UObject* Contexte)
{
	UWorld* World = Contexte ? Contexte->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	TActorIterator<APFArcheSubsystem> It(World);
	return It ? *It : nullptr;
}

void APFArcheSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	RetireRig();
	Super::EndPlay(Reason);
}

void APFArcheSubsystem::RetireRig()
{
	if (IsValid(Rig)) { Rig->Destroy(); }
	Rig = nullptr;
}

void APFArcheSubsystem::ChercheAssembly()
{
	if (Assembly.IsValid()) { return; }
	RetireRig();
	TActorIterator<AFGProjectAssembly> It(GetWorld());
	AFGProjectAssembly* PA = It ? *It : nullptr;
	if (!PA) { return; }
	Assembly = PA;
	UE_LOG(LogProjetFusion, Display, TEXT("[Arche] Project Assembly trouvé en %s"), *PA->GetActorLocation().ToCompactString());
	// Posé avant l'ajout de la phase du mod : on complète aussi cet exemplaire et on lui redonne son maillage.
	AFGGamePhaseManager* Manager = AFGGamePhaseManager::Get(GetWorld());
	UFGGamePhase* Copie = PFArche::GetOrCreatePhase();
	if (Manager && PFArche::CompleterProjectAssembly(Manager, PA) && Manager->GetCurrentGamePhase() == Copie)
	{
		UFunction* Fonction = PA->FindFunction(FName(TEXT("SetPAMesh")));
		struct FParametres { UFGGamePhase* Phase; };
		FParametres Parametres{ Copie };
		if (Fonction && Fonction->ParmsSize == sizeof(FParametres)) { PA->ProcessEvent(Fonction, &Parametres); }
	}
}

bool APFArcheSubsystem::AscenseurEnPlace() const
{
	for (TActorIterator<AFGBuildableSpaceElevator> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->GetIsDismantled()) { return true; }
	}
	return false;
}

bool APFArcheSubsystem::EnDeplacement() const
{
	// Ascenseur reposé ailleurs : le jeu amène Project Assembly au-dessus (60 m/s).
	const AFGProjectAssembly* PA = Assembly.Get();
	const FBoolProperty* Propriete = PA ? FindFProperty<FBoolProperty>(PA->GetClass(), TEXT("mIsMovingToTarget")) : nullptr;
	return Propriete && Propriete->GetPropertyValue_InContainer(PA);
}

bool APFArcheSubsystem::AssureRig()
{
	if (IsValid(Rig)) { return true; }
	if (bModelesAbsents || !Assembly.IsValid()) { return false; }
	USkeletalMeshComponent* Maillage = Assembly->FindComponentByClass<USkeletalMeshComponent>();
	if (!Maillage) { return false; }
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Rig = GetWorld()->SpawnActor<APFArcheRig>(APFArcheRig::StaticClass(), FTransform::Identity, Params);
	if (!Rig) { return false; }
	if (!Rig->Construire())
	{
		bModelesAbsents = true;
		RetireRig();
		return false;
	}
	Rig->AttachToComponent(Maillage, FAttachmentTransformRules::SnapToTargetIncludingScale);
	UE_LOG(LogProjetFusion, Display, TEXT("[Arche] structure créée autour de Project Assembly (échelle %.0f)"), Rig->GetActorScale3D().X);
	return true;
}

float APFArcheSubsystem::TempsLancement()
{
	AFGProjectAssembly* PA = Assembly.Get();
	if (!PA) { return -1.f; }
	// Variable du Blueprint du jeu : l'acteur qui joue Sequence_PA_Launch (vide tant que le lancement n'a pas eu lieu).
	const FObjectPropertyBase* Propriete = FindFProperty<FObjectPropertyBase>(PA->GetClass(), TEXT("PALevelSequenceReference"));
	ALevelSequenceActor* Acteur = Propriete ? Cast<ALevelSequenceActor>(Propriete->GetObjectPropertyValue_InContainer(PA)) : nullptr;
	if (!IsValid(Acteur)) { return -1.f; }
	ULevelSequencePlayer* Lecteur = Acteur->GetSequencePlayer();
	if (!Lecteur || !Lecteur->IsPlaying()) { return -1.f; }
	return static_cast<float>(Lecteur->GetCurrentTime().AsSeconds());
}

bool APFArcheSubsystem::LancerApercu(EPFArcheApercu Mode)
{
	Apercu = EPFArcheApercu::Aucun;
	ApercuTemps = 0.f;
	if (Mode == EPFArcheApercu::Aucun) { return true; }
	bModelesAbsents = false;
	ChercheAssembly();
	if (!AssureRig()) { return false; }
	Apercu = Mode;
	return true;
}

bool APFArcheSubsystem::GetFaille(FVector& OutPosition) const
{
	if (!IsValid(Rig)) { return false; }
	OutPosition = Rig->PositionFaille();
	return true;
}

TArray<FString> APFArcheSubsystem::Decrire() const
{
	TArray<FString> Lignes;
	Lignes.Add(FString::Printf(TEXT("Project Assembly : %s | structure de l'Arche : %s%s"), Assembly.IsValid() ? TEXT("trouvé") : TEXT("absent (il faut un ascenseur spatial)"),
		IsValid(Rig) ? TEXT("affichée") : TEXT("pas affichée"), bModelesAbsents ? TEXT(" (modèles absents : pf_arche.py puis Alpakit)") : TEXT("")));
	Lignes.Add(FString::Printf(TEXT("Montage : coque %.0f %%, propulseurs %.0f %%, moteurs %.0f %%, cœur %.0f %% | lancement : %s | lumière x%.1f"),
		Montage[0] * 100.f, Montage[1] * 100.f, Montage[2] * 100.f, Montage[3] * 100.f,
		DernierLancement >= 0.f ? *FString::Printf(TEXT("%.0f s"), DernierLancement) : TEXT("non"), Lumiere));
	Lignes.Add(FString::Printf(TEXT("Ascenseur spatial : %s%s | colonne déployée à %.0f %%"), AscenseurEnPlace() ? TEXT("en place") : TEXT("absent"),
		EnDeplacement() ? TEXT(", vaisseau en déplacement") : TEXT(""), Deploye * 100.f));
	return Lignes;
}

void APFArcheSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer) { return; }
	Minuterie -= DeltaSeconds;
	if (Minuterie <= 0.f)
	{
		Minuterie = 1.f;
		ChercheAssembly();
		const bool bAvant = bAscenseur;
		bAscenseur = AscenseurEnPlace() && !EnDeplacement();
		if (bAscenseur != bAvant && Montage[0] > 0.f)
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Arche] ascenseur spatial %s : la colonne %s"), bAscenseur ? TEXT("en place") : TEXT("démonté ou en déplacement"), bAscenseur ? TEXT("redescend") : TEXT("remonte"));
		}
		AFGGamePhaseManager* Manager = AFGGamePhaseManager::Get(GetWorld());
		if (Manager && Manager->GetCurrentGamePhase())
		{
			PFArche::GetAvancement(Manager, Cible);
			bPartieFinie = Manager->GetGameIsCompleted();
			if (bPremierReleve)
			{
				bPremierReleve = false;
				Deploye = bAscenseur ? 1.f : 0.f;
				for (int32 Index = 0; Index < 4; ++Index) { Montage[Index] = Cible[Index]; Affiche[Index] = Cible[Index]; }
			}
		}
	}
	// Comme aux autres phases (23/12) : l'ascenseur démonté disparaît avec tout ce qui le relie au vaisseau. La colonne et ses cabines se
	// replient dans l'Arche en 6 s, le montage s'arrête ; ascenseur reposé et vaisseau arrivé au-dessus : elle redescend et il reprend.
	Deploye = FMath::FInterpConstantTo(Deploye, bAscenseur ? 1.f : 0.f, DeltaSeconds, 1.f / 6.f);

	// Montage animé vers ce qui a été livré (toute une étape : 40 s ; l'énergie : 8 s).
	bool bVisible = Apercu != EPFArcheApercu::Aucun;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (bAscenseur) { Montage[Index] = FMath::FInterpConstantTo(Montage[Index], Cible[Index], DeltaSeconds, Index == 3 ? 0.125f : 0.025f); }
		bVisible |= Montage[Index] > 0.f;
	}

	FPFArcheEtat Etat;
	Etat.Lumiere = Lumiere;
	for (int32 Index = 0; Index < 4; ++Index) { Etat.Montage[Index] = Montage[Index]; }
	Etat.bApercu = Apercu != EPFArcheApercu::Aucun;
	Etat.Colonne = Apercu == EPFArcheApercu::Aucun ? Deploye : 1.f;
	Etat.Ouverture = Ouverture;
	Etat.Lancement = TempsLancement();
	if (Etat.Lancement >= 0.f)
	{
		// Vrai lancement : toujours la structure complète, et il passe avant tout aperçu.
		if (DernierLancement < 0.f) { UE_LOG(LogProjetFusion, Display, TEXT("[Arche] lancement détecté à %.1f s"), Etat.Lancement); }
		Apercu = EPFArcheApercu::Aucun;
		bVisible = true;
		bVaisseauParti |= Etat.Lancement > 126.f;
		for (float& Part : Etat.Montage) { Part = 1.f; }
	}
	else if (Apercu == EPFArcheApercu::Montage)
	{
		ApercuTemps += DeltaSeconds;
		const float T = ApercuTemps;
		Etat.Montage[0] = FMath::Clamp(T / 25.f, 0.f, 1.f);
		Etat.Montage[1] = FMath::Clamp((T - 18.f) / 30.f, 0.f, 1.f);
		Etat.Montage[2] = FMath::Clamp((T - 48.f) / 12.f, 0.f, 1.f);
		Etat.Montage[3] = FMath::Clamp((T - 60.f) / 5.f, 0.f, 1.f);
		if (T > 132.f) { Apercu = EPFArcheApercu::Aucun; }
	}
	else if (Apercu == EPFArcheApercu::Depart)
	{
		// Sans le vaisseau (il n'est animé que par la séquence du jeu) : visée et porte, puis on saute l'attente jusqu'au tir.
		ApercuTemps += DeltaSeconds;
		const float T = ApercuTemps;
		Etat.Lancement = T < 28.f ? 98.f + T : T < 34.f ? 126.f + (T - 28.f) * 6.f : 162.f + (T - 34.f);
		for (float& Part : Etat.Montage) { Part = 1.f; }
		if (Etat.Lancement > 252.f) { Apercu = EPFArcheApercu::Aucun; }
	}
	else if (Apercu == EPFArcheApercu::Faille)
	{
		// L'ouverture seule (le trou de ver du jeu n'apparaît que pendant le vrai lancement) : 4 s de tir, l'ouverture, puis elle s'effrite.
		static constexpr float Debut = 186.f, Duree = 20.f;
		const int32 Avant = FMath::FloorToInt(ApercuTemps / Duree);
		const bool bPremier = ApercuTemps <= 0.f;
		ApercuTemps += DeltaSeconds;
		const int32 Tour = FMath::FloorToInt(ApercuTemps / Duree);
		if (bToutesOuvertures) { Etat.Ouverture = FMath::Min(Tour + 1, FPFArcheOuverture::NbStyles); }
		if (bPremier || (Tour != Avant && Tour < FPFArcheOuverture::NbStyles && bToutesOuvertures))
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Arche] aperçu de l'ouverture : style %d"), Etat.Ouverture);
		}
		if (Tour >= (bToutesOuvertures ? FPFArcheOuverture::NbStyles : 1)) { Apercu = EPFArcheApercu::Aucun; }
		else
		{
			const float T = ApercuTemps - Tour * Duree;
			Etat.Lancement = FMath::Min(Debut + T, FPFArcheOuverture::Fin - 0.1f);
			Etat.Fermeture = FMath::Clamp((T - (Duree - 2.5f)) / 2.4f, 0.f, 1.f);
			for (float& Part : Etat.Montage) { Part = 1.f; }
		}
	}
	Etat.bParti = Etat.Lancement < 0.f && (bPartieFinie || bVaisseauParti); // pendant le lancement, la porte suit la séquence
	DernierLancement = Etat.Lancement;

	// Rien n'apparaît ni ne disparaît d'un coup (25/12). Quand il reste moins à montrer qu'avant, l'Arche se démonte dans l'ordre inverse :
	// lumières, antennes, bras, puis anneaux et colonne, en une vingtaine de secondes.
	static constexpr float DureeDemontage[4] = { 9.f, 6.f, 3.f, 2.f };
	bool bAuDessus = false;                                             // une étape plus haute est encore en train de se démonter
	for (int32 Index = 3; Index >= 0; --Index)
	{
		const float Voulu = Etat.Montage[Index];
		if (Voulu >= Affiche[Index]) { Affiche[Index] = FMath::FInterpConstantTo(Affiche[Index], Voulu, DeltaSeconds, 0.2f); }
		else
		{
			if (!bAuDessus) { Affiche[Index] = FMath::FInterpConstantTo(Affiche[Index], Voulu, DeltaSeconds, 1.f / DureeDemontage[Index]); }
			bAuDessus = true;
		}
		Etat.Montage[Index] = Affiche[Index];
		bVisible |= Affiche[Index] > 0.f;
	}
	if (!bVisible) { RetireRig(); return; }
	if (AssureRig()) { Rig->Avance(DeltaSeconds, Etat); }
}
