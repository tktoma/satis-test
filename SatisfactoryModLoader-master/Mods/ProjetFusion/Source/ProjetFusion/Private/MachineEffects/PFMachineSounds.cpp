#include "MachineEffects/PFMachineSounds.h"
#include "Core/PFBalance.h"
#include "AkComponent.h"
#include "Buildables/FGBuildableFactory.h"
#include "Machines/PFBuildables.h"
#include "Machines/PFFusionReactor.h"
#include "MachineEffects/PFMachineFx.h"
#include "Space/PFSpaceBuildables.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "FGOptionInterface.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

#include "PFMachineSoundsTable.inl"

namespace
{
	constexpr float IdleTick = 0.25f;            // contrôle des machines loin du joueur
	constexpr int32 MaxMachines = 8;             // machines entendues à la fois (environ 3 fonds chacune, 32 voix dans le jeu)
	constexpr float StopDelay = 1.2f;            // un raté de production d'une seconde n'est pas un arrêt
	constexpr float LoadGrace = 6.f;             // au chargement, les machines qui repartent n'ont pas de son de démarrage
	constexpr float LoopFadePerSecond = 1.6f;    // fondu des fonds
	constexpr float BaseVolume = 0.7f;           // marge pour plusieurs machines proches à la fois
	constexpr float AlarmLength = 12.f;
	const TCHAR* const ConfigSection = TEXT("ProjetFusion.Sons");
	const TCHAR* const ConfigKey = TEXT("Volume");

	/** Sons chargés d'une machine : [son][variante]. Gardés en mémoire (AddToRoot). */
	struct FPFLoadedSet
	{
		TArray<TArray<USoundWave*>> Waves;
		bool bComplete = false;
	};

	const FPFLoadedSet& LoadSet(const FPFMachineSoundSetDef& SetDef)
	{
		static TMap<FString, FPFLoadedSet> Loaded;
		if (const FPFLoadedSet* Found = Loaded.Find(SetDef.Name)) { return *Found; }
		FPFLoadedSet NewSet;
		NewSet.bComplete = true;
		FString Missing;
		for (int32 i = 0; i < SetDef.NumSounds; ++i)
		{
			const FPFMachineSoundDef& Sound = SetDef.Sounds[i];
			TArray<USoundWave*>& Variants = NewSet.Waves.AddDefaulted_GetRef();
			for (int32 k = 0; k < Sound.Variants; ++k)
			{
				const FString Asset = Sound.Variants > 1 ? FString::Printf(TEXT("SW_%s_%02d_%d"), SetDef.Name, i + 1, k + 1) : FString::Printf(TEXT("SW_%s_%02d"), SetDef.Name, i + 1);
				const FString Path = FString::Printf(TEXT("/ProjetFusion/Sounds/%s/%s.%s"), SetDef.Name, *Asset, *Asset);
				USoundWave* Wave = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (Wave)
				{
					Wave->AddToRoot();
					Wave->bLooping = Sound.bLooped;
					Variants.Add(Wave);
				}
				else
				{
					NewSet.bComplete = false;
					if (Missing.IsEmpty()) { Missing = Path; }
				}
			}
		}
		if (NewSet.bComplete) { UE_LOG(LogProjetFusion, Display, TEXT("[Sons] %s : %d sons chargés"), SetDef.Name, SetDef.NumSounds); }
		else { UE_LOG(LogProjetFusion, Warning, TEXT("[Sons] %s : son absent (%s), lancer Outils/pf_sons.py dans l'éditeur ; anciens sons gardés"), SetDef.Name, *Missing); }
		return Loaded.Add(SetDef.Name, MoveTemp(NewSet));
	}

	/** Baisse avec la distance : plein volume autour de la machine, puis courbe naturelle jusqu'à la portée, aigus étouffés au loin. */
	USoundAttenuation* AttenuationFor(float Range)
	{
		static TMap<int32, USoundAttenuation*> ByRange;
		const int32 Key = FMath::RoundToInt(Range);
		if (USoundAttenuation** Found = ByRange.Find(Key)) { return *Found; }
		USoundAttenuation* Asset = NewObject<USoundAttenuation>(GetTransientPackage());
		Asset->AddToRoot();
		const float Inner = FMath::Min(200.f + 0.08f * Range, 0.4f * Range);
		FSoundAttenuationSettings& Settings = Asset->Attenuation;
		Settings.bAttenuate = true;
		Settings.bSpatialize = true;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Settings.dBAttenuationAtMax = -50.f;
		Settings.AttenuationShapeExtents = FVector(Inner, 0.0, 0.0);
		Settings.FalloffDistance = Range - Inner;
		Settings.StereoSpread = FMath::Clamp(0.04f * Range, 150.f, 900.f);
		Settings.bAttenuateWithLPF = true;
		Settings.LPFRadiusMin = 0.35f * Range;
		Settings.LPFRadiusMax = Range;
		Settings.LPFFrequencyAtMin = 20000.f;
		Settings.LPFFrequencyAtMax = 2500.f;
		ByRange.Add(Key, Asset);
		return Asset;
	}

	float ReadOption(const IFGOptionInterface* Settings, const TCHAR* Name)
	{
		const FVariant Value = Settings->GetOptionValue(FString(Name));
		float Result = 1.f;
		if (Value.GetType() == EVariantTypes::Float) { Result = Value.GetValue<float>(); }
		else if (Value.GetType() == EVariantTypes::Double) { Result = static_cast<float>(Value.GetValue<double>()); }
		else if (Value.GetType() == EVariantTypes::Int32) { Result = static_cast<float>(Value.GetValue<int32>()); }
		else { return 1.f; }                                  // option absente : on ne coupe pas le son
		if (Result > 1.5f) { Result /= 100.f; }                // au cas où l'option serait en pour cent
		return FMath::Clamp(Result, 0.f, 1.f);
	}

	float& UserPercentRef()
	{
		static float Percent = -1.f;
		if (Percent < 0.f)
		{
			Percent = 100.f;
			if (GConfig) { GConfig->GetFloat(ConfigSection, ConfigKey, Percent, GGameUserSettingsIni); }
			Percent = FMath::Clamp(Percent, 0.f, 400.f);
		}
		return Percent;
	}

	TArray<TWeakObjectPtr<UPFMachineSoundComponent>>& AllMachines()
	{
		static TArray<TWeakObjectPtr<UPFMachineSoundComponent>> List;
		return List;
	}

	bool GetListener(const UWorld* World, FVector& OutLocation)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		if (!Player || !Player->PlayerCameraManager) { return false; }
		OutLocation = Player->PlayerCameraManager->GetCameraLocation();
		return true;
	}

	float Smooth01(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

// ---------------------------------------------------------------- Banque de sons
const FPFMachineSoundSetDef* FPFSoundBank::FindSet(const TCHAR* Name)
{
	for (const FPFMachineSoundSetDef& Def : GPFMachineSounds)
	{
		if (FCString::Strcmp(Def.Name, Name) == 0) { return &Def; }
	}
	return nullptr;
}

bool FPFSoundBank::HasSounds(const TCHAR* Name)
{
	const FPFMachineSoundSetDef* Found = FindSet(Name);
	return Found && LoadSet(*Found).bComplete;
}

USoundWave* FPFSoundBank::GetWave(const TCHAR* Name, int32 Index, int32 Variant)
{
	const FPFMachineSoundSetDef* Found = FindSet(Name);
	if (!Found) { return nullptr; }
	const TArray<TArray<USoundWave*>>& Waves = LoadSet(*Found).Waves;
	if (!Waves.IsValidIndex(Index - 1) || Waves[Index - 1].Num() == 0) { return nullptr; }
	const TArray<USoundWave*>& Variants = Waves[Index - 1];
	return Variants[Variant >= 0 ? Variant % Variants.Num() : FMath::RandRange(0, Variants.Num() - 1)];
}

float FPFSoundBank::GetUserPercent() { return UserPercentRef(); }

void FPFSoundBank::SetUserPercent(float Percent)
{
	UserPercentRef() = FMath::Clamp(Percent, 0.f, 400.f);
	if (GConfig)
	{
		GConfig->SetFloat(ConfigSection, ConfigKey, UserPercentRef(), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

float FPFSoundBank::GetVolume()
{
	static double LastRead = -10.0;
	static float GameVolume = 1.f;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastRead > 0.5)
	{
		LastRead = Now;
		if (const IFGOptionInterface* Settings = Cast<IFGOptionInterface>(UGameUserSettings::GetGameUserSettings()))
		{
			GameVolume = ReadOption(Settings, TEXT("RTPC.Menu_Volume_Master")) * ReadOption(Settings, TEXT("RTPC.Menu_Volume_SoundEffects")) * ReadOption(Settings, TEXT("RTPC.Menu_Volume_Factory"));
		}
	}
	return BaseVolume * GameVolume * UserPercentRef() / 100.f;
}

UAudioComponent* FPFSoundBank::PlayAt(UWorld* World, const TCHAR* Name, int32 Index, const FVector& Location, float Gain, float Pitch, float StartTime, int32 Variant)
{
	const FPFMachineSoundSetDef* Found = FindSet(Name);
	USoundWave* Wave = GetWave(Name, Index, Variant);
	if (!World || !Found || !Wave) { return nullptr; }
	const FPFMachineSoundDef& Sound = Found->Sounds[Index - 1];
	return UGameplayStatics::SpawnSoundAtLocation(World, Wave, Location, FRotator::ZeroRotator, Gain * GetVolume(), Pitch, StartTime, AttenuationFor(Sound.Range), nullptr, !Sound.bLooped);
}

UAudioComponent* FPFSoundBank::Play2D(UWorld* World, const TCHAR* Name, int32 Index, float Gain, float Pitch, float StartTime, int32 Variant)
{
	const FPFMachineSoundSetDef* Found = FindSet(Name);
	USoundWave* Wave = GetWave(Name, Index, Variant);
	if (!World || !Found || !Wave) { return nullptr; }
	return UGameplayStatics::SpawnSound2D(World, Wave, Gain * GetVolume(), Pitch, StartTime, nullptr, false, !Found->Sounds[Index - 1].bLooped);
}

void FPFSoundBank::Release(UAudioComponent* Voice, float FadeSeconds)
{
	if (!IsValid(Voice)) { return; }
	Voice->bAutoDestroy = true;
	if (Voice->IsPlaying() && FadeSeconds > 0.f) { Voice->FadeOut(FadeSeconds, 0.f); }
	else { Voice->Stop(); Voice->DestroyComponent(); }
}

// ---------------------------------------------------------------- Composant
UPFMachineSoundComponent::UPFMachineSoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = IdleTick;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UPFMachineSoundComponent::AttachTo(AFGBuildableFactory* Machine)
{
	if (!Machine || Machine->GetNetMode() == NM_DedicatedServer || !Machine->GetWorld() || !Machine->GetWorld()->IsGameWorld()) { return; }
	const FPFMachineSoundSetDef* Def = nullptr;
	for (const UClass* It = Machine->GetClass(); It && !Def; It = It->GetSuperClass())
	{
		FString ClassName = It->GetName();
		if (ClassName.RemoveFromStart(TEXT("Build_")) && ClassName.RemoveFromEnd(TEXT("_C"))) 
		{
			if (ClassName == TEXT("QuaiFluideMk2")) { ClassName = TEXT("QuaiFretMk2"); }      // même portique, mêmes sons
			Def = FPFSoundBank::FindSet(*ClassName);
		}
	}
	if (!Def || !LoadSet(*Def).bComplete || Machine->FindComponentByClass<UPFMachineSoundComponent>()) { return; }
	UPFMachineSoundComponent* Sounds = NewObject<UPFMachineSoundComponent>(Machine, TEXT("PFSons"));
	Sounds->Set = Def;
	Sounds->Owner = Machine;
	Sounds->Fx = Machine->FindComponentByClass<UPFMachineFxComponent>();
	const FString Name(Def->Name);
	if (Name == TEXT("Accumulateur")) { Sounds->Logic = EMachineLogic::Accumulateur; }
	else if (Name == TEXT("CentraleFusion")) { Sounds->Logic = EMachineLogic::Centrale; }
	else if (Name == TEXT("CatapulteOrbitale")) { Sounds->Logic = EMachineLogic::Catapulte; }
	else if (Name == TEXT("PiegeMagnetique")) { Sounds->Logic = EMachineLogic::Piege; }
	// Ces deux Blueprints héritent d'une machine du jeu (foreuse Mk.3, extracteur) et donc de ses sons : on les coupe.
	Sounds->bMuteInherited = Name == TEXT("ForeuseLaser") || Name == TEXT("ExtracteurLaser");
	Sounds->Loops.SetNum(Def->NumSounds);
	Sounds->LoopTarget.Init(0.f, Def->NumSounds);
	Sounds->LoopLevel.Init(0.f, Def->NumSounds);
	Sounds->LoopPitch.Init(1.f, Def->NumSounds);
	Sounds->TriggerTimer.Init(0.f, Def->NumSounds);
	for (int32 i = 0; i < Def->NumSounds; ++i) {
		Sounds->MaxRange = FMath::Max(Sounds->MaxRange, Def->Sounds[i].Range);
		if (Def->Sounds[i].Kind == EPFSoundKind::Fond) { Sounds->LoopRange = FMath::Max(Sounds->LoopRange, Def->Sounds[i].Range); }
	}
	if (UPFMachineFxComponent* Animations = Sounds->Fx.Get())
	{
		Animations->TrackProgress();
		Sounds->AddTickPrerequisiteComponent(Animations);      // on lit les pièces après leur mouvement de l'image
	}
	Sounds->RegisterComponent();
	AllMachines().Add(Sounds);
}

void UPFMachineSoundComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopLoops(EndPlayReason == EEndPlayReason::Destroyed ? 0.3f : 0.f);
	FPFSoundBank::Release(StartVoice, 0.3f);
	StartVoice = nullptr;
	AllMachines().Remove(this);
	Super::EndPlay(EndPlayReason);
}

void UPFMachineSoundComponent::RefreshActive(UWorld* World)
{
	static double LastRefresh = -10.0;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastRefresh < 0.2) { return; }
	LastRefresh = Now;
	FVector Listener;
	const bool bListener = GetListener(World, Listener);
	struct FScore { UPFMachineSoundComponent* Machine; double Order; };
	TArray<FScore> Scores;
	TArray<TWeakObjectPtr<UPFMachineSoundComponent>>& List = AllMachines();
	for (int32 i = List.Num() - 1; i >= 0; --i)
	{
		UPFMachineSoundComponent* Sounds = List[i].Get();
		const AFGBuildableFactory* Machine = Sounds ? Sounds->Owner.Get() : nullptr;
		if (!Machine) { List.RemoveAtSwap(i); continue; }
		if (Sounds->GetWorld() != World) { continue; }
		const double Distance = bListener ? FVector::Dist(Machine->GetActorLocation(), Listener) : 1.e9;
		const double Kept = Sounds->bActive ? 0.9 : 1.0;          // pas de va-et-vient à la limite
		Sounds->bAllowed = false;
		// À portée de n'importe lequel de ses sons ; priorité à celles dont on entend les fonds (un tir ou une alarme porte bien plus loin).
		if (Kept * Distance < Sounds->MaxRange) { Scores.Add({ Sounds, Kept * Distance / FMath::Max(Sounds->LoopRange, 1.f) }); }
	}
	Scores.Sort([](const FScore& L, const FScore& R) { return L.Order < R.Order; });
	for (int32 i = 0; i < Scores.Num() && i < MaxMachines; ++i) { Scores[i].Machine->bAllowed = true; }
}

bool UPFMachineSoundComponent::IsMachineOn(const AFGBuildableFactory* Machine) const
{
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Machine)) { return Radiator->IsProducing(); }
	return UPFMachineFxComponent::IsRunning(Machine);
}

FVector UPFMachineSoundComponent::PlaceOf(int32 Index) const
{
	const AFGBuildableFactory* Machine = Owner.Get();
	const FPFMachineSoundDef& Sound = Set->Sounds[Index - 1];
	if (const UPFMachineFxComponent* Animations = Fx.Get(); Animations && Sound.Place != EPFSoundPlace::Fixe)
	{
		FVector Location;
		const bool bFound = Sound.Place == EPFSoundPlace::Capsule ? Animations->GetCapsuleLocation(Location)
			: Animations->GetPistonLocation(Sound.Place == EPFSoundPlace::Piston2 ? 2 : 0, Location);
		if (bFound) { return Location; }
	}
	return Machine ? Machine->GetActorTransform().TransformPosition(Sound.Location) : FVector::ZeroVector;
}

int32 UPFMachineSoundComponent::FindKind(EPFSoundKind Kind) const
{
	for (int32 i = 0; i < Set->NumSounds; ++i)
	{
		if (Set->Sounds[i].Kind == Kind && Set->Sounds[i].Trigger == EPFSoundTrigger::Aucun) { return i + 1; }
	}
	return 0;
}

UAudioComponent* UPFMachineSoundComponent::PlayOne(int32 Index, float Gain, float Pitch, int32 Variant)
{
	if (Index < 1 || Index > Set->NumSounds || Gain <= 0.01f) { return nullptr; }
	if (!bActive && Set->Sounds[Index - 1].Kind != EPFSoundKind::Evenement) { return nullptr; }
	const FVector Location = PlaceOf(Index);
	FVector Listener;
	if (!GetListener(GetWorld(), Listener) || FVector::DistSquared(Listener, Location) > FMath::Square(1.05 * Set->Sounds[Index - 1].Range)) { return nullptr; }
	return FPFSoundBank::PlayAt(GetWorld(), Set->Name, Index, Location, Gain, Pitch * FMath::FRandRange(0.98f, 1.02f), 0.f, Variant);
}

void UPFMachineSoundComponent::SetLoop(int32 Index, float Gain, float Pitch)
{
	LoopTarget[Index - 1] = FMath::Clamp(Gain, 0.f, 1.5f);
	LoopPitch[Index - 1] = FMath::Clamp(Pitch, 0.4f, 2.f);
}

void UPFMachineSoundComponent::UpdateLoops(float DeltaTime)
{
	const float Volume = FPFSoundBank::GetVolume();
	FVector Listener;
	const bool bListener = GetListener(GetWorld(), Listener);
	for (int32 i = 0; i < Set->NumSounds; ++i)
	{
		if (!Set->Sounds[i].bLooped) { continue; }
		// Machine active grâce à un son qui porte loin : ses fonds hors de portée ne jouent pas.
		if (LoopTarget[i] > 0.f && (!bListener || FVector::DistSquared(Listener, PlaceOf(i + 1)) > FMath::Square(1.05 * Set->Sounds[i].Range))) { LoopTarget[i] = 0.f; }
		LoopLevel[i] = FMath::FInterpConstantTo(LoopLevel[i], LoopTarget[i], DeltaTime, LoopFadePerSecond);
		UAudioComponent* Voice = Loops[i];
		if (LoopLevel[i] < 0.012f)
		{
			if (Voice && LoopTarget[i] < 0.012f) { FPFSoundBank::Release(Voice, 0.05f); Loops[i] = nullptr; }
			continue;
		}
		if (Voice && (!IsValid(Voice) || !Voice->IsPlaying()))      // coupé par le jeu (trop de sons à la fois) : on le relance
		{
			FPFSoundBank::Release(Voice, 0.f);
			Voice = nullptr;
			Loops[i] = nullptr;
		}
		if (!Voice)
		{
			const USoundWave* Wave = FPFSoundBank::GetWave(Set->Name, i + 1, 0);
			const float Start = Wave ? FMath::FRandRange(0.f, 0.8f * FMath::Min(Wave->Duration, 60.f)) : 0.f;     // deux machines pareilles ne battent pas ensemble
			Voice = FPFSoundBank::PlayAt(GetWorld(), Set->Name, i + 1, PlaceOf(i + 1), LoopLevel[i], LoopPitch[i], Start, 0);
			Loops[i] = Voice;
			if (!Voice) { continue; }
		}
		if (Set->Sounds[i].Place != EPFSoundPlace::Fixe) { Voice->SetWorldLocation(PlaceOf(i + 1)); }
		Voice->SetVolumeMultiplier(FMath::Max(LoopLevel[i] * Volume, 0.001f));
		Voice->SetPitchMultiplier(LoopPitch[i]);
	}
}

void UPFMachineSoundComponent::StopLoops(float FadeSeconds)
{
	for (int32 i = 0; i < Loops.Num(); ++i)
	{
		if (Loops[i]) { FPFSoundBank::Release(Loops[i], FadeSeconds); Loops[i] = nullptr; }
		LoopLevel[i] = 0.f;
		LoopTarget[i] = 0.f;
	}
}

void UPFMachineSoundComponent::ResetTriggers()
{
	for (int32 i = 0; i < Set->NumSounds; ++i)
	{
		const FPFMachineSoundDef& Sound = Set->Sounds[i];
		TriggerTimer[i] = Sound.Trigger == EPFSoundTrigger::Hasard ? FMath::FRandRange(0.4f * Sound.A, 0.8f * Sound.B) : Sound.B;
	}
}

void UPFMachineSoundComponent::TickTriggers(const AFGBuildableFactory* Machine, float DeltaTime)
{
	const float Progress = Fx.IsValid() ? Fx->GetCycleProgress() : Machine->GetProductionProgress();
	for (int32 i = 0; i < Set->NumSounds; ++i)
	{
		const FPFMachineSoundDef& Sound = Set->Sounds[i];
		if (Sound.Trigger == EPFSoundTrigger::Hasard)
		{
			TriggerTimer[i] -= DeltaTime;
			if (TriggerTimer[i] <= 0.f) { TriggerTimer[i] = FMath::FRandRange(Sound.A, Sound.B); PlayOne(i + 1, FMath::FRandRange(0.6f, 1.f)); }
		}
		else if (Sound.Trigger == EPFSoundTrigger::Periode)
		{
			TriggerTimer[i] -= DeltaTime * FMath::Max(Spin, 0.1f);
			if (TriggerTimer[i] <= 0.f) { TriggerTimer[i] += Sound.A; PlayOne(i + 1); }
		}
		else if (Sound.Trigger == EPFSoundTrigger::FinDeCycle)
		{
			const float Cycle = Machine->GetProductionCycleTime();
			const float Mark = Cycle > 0.1f ? FMath::Max(1.f - Sound.A / Cycle, 0.02f) : 2.f;
			if (LastProgress < Mark && Progress >= Mark) { PlayOne(i + 1); }
		}
		else if (Sound.Trigger == EPFSoundTrigger::Piston)
		{
			for (const float Offset : { Sound.PhaseA, Sound.PhaseB })
			{
				const float Shift = Offset - Sound.B * Sound.A;
				if (FMath::FloorToInt(Phase * Sound.A - Shift) > FMath::FloorToInt(LastPhase * Sound.A - Shift)) { PlayOne(i + 1); }
			}
		}
	}
	LastProgress = Progress;
}

void UPFMachineSoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGBuildableFactory* Machine = Owner.Get();
	if (!Machine || !Set) { return; }
	Age += DeltaTime;
	RefreshActive(GetWorld());
	if (bMuteInherited && (MuteTimer -= DeltaTime) <= 0.f)
	{
		MuteTimer = IdleTick;                                   // le jeu crée ses sources de son au fil de l'eau
		TArray<UAkComponent*> Inherited;
		Machine->GetComponents(Inherited);
		for (UAkComponent* Source : Inherited) { if (Source) { Source->SetOutputBusVolume(0.f); } }
	}

	if (bAllowed != bActive)
	{
		bActive = bAllowed;
		Quiet = 0.f;
		SetComponentTickInterval(bActive ? 0.f : IdleTick);
		if (!bActive)
		{
			StopLoops(0.8f);
			FPFSoundBank::Release(StartVoice, 0.8f);
			StartVoice = nullptr;
		}
		else { ResetTriggers(); }
	}
	if (bActive) { Quiet += DeltaTime; }

	// Même loi que les hélices (PFMachineFx) ; la phase des pistons est celle de l'animation quand la machine en a.
	const bool bOn = IsMachineOn(Machine);
	const float Wanted = bOn ? FMath::Clamp(Machine->GetCurrentPotential(), 0.1f, 2.5f) : 0.f;
	Spin += (Wanted - Spin) * FMath::Min(1.f, (Wanted > Spin ? PFBalance::RadiatorFanSpinUp : PFBalance::RadiatorFanSpinDown) * DeltaTime);
	LastPhase = Phase;
	if (Fx.IsValid() && Fx->HasPistons())
	{
		Phase = Fx->GetPumpPhase();
		if (Phase < LastPhase) { LastPhase = Phase; }              // remise à zéro tous les 1000 tours
	}

	switch (Logic)
	{
	case EMachineLogic::Accumulateur: TickAccumulator(Machine, DeltaTime); break;
	case EMachineLogic::Centrale: TickReactor(Machine, DeltaTime); break;
	case EMachineLogic::Catapulte: TickCatapult(Machine, DeltaTime); break;
	case EMachineLogic::Piege: TickTrap(Machine, DeltaTime); break;
	default: TickGeneric(Machine, DeltaTime); break;
	}
	if (bActive) { UpdateLoops(DeltaTime); }
}

void UPFMachineSoundComponent::TickGeneric(const AFGBuildableFactory* Machine, float DeltaTime)
{
	const bool bOn = IsMachineOn(Machine);
	IdleTime = bOn ? 0.f : IdleTime + DeltaTime;
	const bool bNow = bOn || (bRun && IdleTime < StopDelay);
	RunClock += DeltaTime;
	const int32 StopIndex = FindKind(EPFSoundKind::Arret);
	if (bNow && !bRun)
	{
		const int32 StartIndex = FindKind(EPFSoundKind::Depart);
		const USoundWave* Wave = StartIndex ? FPFSoundBank::GetWave(Set->Name, StartIndex, 0) : nullptr;
		StartLength = Wave ? Wave->Duration : 0.f;
		// Démarrage entendu seulement si la machine démarre vraiment devant nous.
		const bool bHeard = bActive && Quiet > 0.5f && Age > LoadGrace;
		RunClock = bHeard ? 0.f : 100.f;
		if (bHeard && StartIndex) { StartVoice = PlayOne(StartIndex); }
		ResetTriggers();
	}
	else if (!bNow && bRun)
	{
		FPFSoundBank::Release(StartVoice, 0.4f);
		StartVoice = nullptr;
		if (StopIndex) { StopLoops(0.35f); PlayOne(StopIndex); }
	}
	bRun = bNow;
	if (!bActive) { return; }

	const float Share = FMath::Min(Spin, 1.f);
	const float Speed = 1.f + 0.08f * (FMath::Clamp(Machine->GetCurrentPotential(), 0.f, 2.5f) - 1.f);     // un peu plus aigu quand elle est poussée
	float Level = 0.f;
	if (bRun) { Level = StartLength > 0.f ? Smooth01((RunClock - StartLength + 2.2f) / 2.f) : FMath::Min(1.f, 1.1f * Share); }
	else if (!StopIndex) { Level = Share; }                       // sans son d'arrêt, les fonds suivent les pièces qui ralentissent
	const float Pitch = StartLength > 0.f ? Speed : (0.55f + 0.45f * Share) * Speed;
	for (int32 i = 0; i < Set->NumSounds; ++i)
	{
		const FPFMachineSoundDef& Sound = Set->Sounds[i];
		if (Sound.Kind != EPFSoundKind::Fond || Sound.Follow == EPFSoundFollow::AlaMain) { continue; }
		if (Sound.Follow == EPFSoundFollow::Chariot)
		{
			const float Cart = FMath::Abs(FMath::Sin(2.f * PI * Phase * Sound.CartRate)) * Share;
			SetLoop(i + 1, Level * (0.06f + 0.94f * Cart), 0.75f + 0.25f * Cart);
		}
		else { SetLoop(i + 1, Level, Pitch); }
	}
	if (bRun && Level > 0.5f) { TickTriggers(Machine, DeltaTime); }
}

void UPFMachineSoundComponent::TickAccumulator(const AFGBuildableFactory* Machine, float DeltaTime)
{
	// 1 sous tension, 2 cœur, 3 tiges levées, 4 champ, 5 anneau, 6 charge formée, 7 tiges posées, 8 arc.
	const UPFMachineFxComponent* A = Fx.Get();
	if (!A) { TickGeneric(Machine, DeltaTime); return; }
	const bool bPowered = A->IsPowered();
	const float Arm = A->GetArmPosition();
	const float Progress = A->GetCycleProgress();
	const bool bOn = IsMachineOn(Machine);
	const bool bHeard = bActive && Quiet > 0.5f && Age > LoadGrace;
	if (bHeard)
	{
		if (bOn && Arm > LastArm && LastArm <= 0.f) { StartVoice = PlayOne(3); }
		if (Arm >= 1.f && LastArm < 1.f) { PlayOne(4); }
		if (Arm < LastArm && LastArm >= 1.f && !bOn) { PlayOne(7); }
		if (bOn && Arm >= 1.f && Progress < LastProgress - 0.5f) { PlayOne(6); }
	}
	LastArm = Arm;
	LastProgress = Progress;
	if (!bActive) { return; }

	SetLoop(1, bPowered ? 1.f : 0.f);
	float Share = 0.f;
	for (int32 i = 0; i < 3; ++i) { Share += A->GetGyroShare(i) / 3.f; }
	SetLoop(2, 0.25f * FMath::Min(1.f, 6.f * Share) + 0.75f * Share, 0.84f + 0.16f * Share);
	for (int32 i = 0; i < 2; ++i)
	{
		// Le souffle est au plus fort à 1,1 s du fichier : lancé 1,1 s avant que l'anneau passe (tous les demi-tours).
		const float Speed = A->GetGyroSpeed(i);
		const float Ring = A->GetGyroShare(i);
		const float Left = (180.f - FMath::Fmod(A->GetGyroAngle(i), 180.f)) / FMath::Max(Speed, 1.f);
		if (Ring > 0.3f && RingArmed[i] && Left < 1.1f)
		{
			RingArmed[i] = false;
			PlayOne(5, 0.25f + 0.75f * Ring * Ring, 0.85f + 0.15f * Ring, 2 * (1 - i) + FMath::RandRange(0, 1));
		}
		if (Left > 1.3f) { RingArmed[i] = true; }
	}
	ArcTimer -= DeltaTime;
	if (ArcTimer <= 0.f)
	{
		ArcTimer = FMath::FRandRange(2.f, 6.f);
		if (bPowered) { PlayOne(8, FMath::FRandRange(0.6f, 1.f)); }
	}
}

void UPFMachineSoundComponent::TickReactor(const AFGBuildableFactory* Machine, float DeltaTime)
{
	// 1 plasma, 2 pompes, 3 montée, 4 bobine, 5 le plasma prend, 6 vague, 7 extinction, 8 quench, 9 vapeur (hasard).
	const APFFusionReactor* Reactor = Cast<APFFusionReactor>(Machine);
	if (!Reactor) { TickGeneric(Machine, DeltaTime); return; }
	const bool bLit = Reactor->IsPlasmaLit();
	const bool bEnergized = Reactor->AreMagnetsEnergized();
	const float Ignition = bLit ? 1.f : Reactor->GetIgnitionProgress();
	const bool bHeard = bActive && Quiet > 0.5f && Age > LoadGrace;
	RunClock += DeltaTime;
	if (bLit && !bWasLit)
	{
		RunClock = bHeard ? 0.f : 100.f;
		if (bHeard) { StartVoice = PlayOne(5); }
		ResetTriggers();
	}
	else if (!bLit && bWasLit)
	{
		FPFSoundBank::Release(StartVoice, 0.4f);
		StartVoice = nullptr;
		if (bHeard) { StopLoops(0.3f); PlayOne(Reactor->GetMagnetCount() < LastMagnets ? 8 : 7); }    // un quench détruit un aimant
	}
	bWasLit = bLit;
	LastMagnets = Reactor->GetMagnetCount();
	const bool bIgniting = !bLit && bEnergized && Ignition > 0.f && Ignition < 1.f;
	const int32 Lights = bIgniting ? FMath::FloorToInt(22.f * Ignition) : 0;
	if (bHeard && Lights > LastLights && Lights < 22) { PlayOne(4, 0.5f + 0.5f * Ignition, 0.85f + 0.3f * Ignition); }
	LastLights = Lights;
	if (!bActive) { return; }

	SetLoop(1, bLit ? Smooth01((RunClock - 5.5f) / 2.f) : 0.f);
	SetLoop(2, bEnergized ? 1.f : 0.f);
	SetLoop(3, bIgniting ? 0.3f + 0.7f * Ignition : 0.f, 0.7f + 0.7f * Ignition);
	if (!bLit) { return; }
	if (RunClock > 6.f) { TickTriggers(Machine, DeltaTime); }

	// La vague de lumière passe devant le joueur : son au plus fort 0,95 s après son début.
	FVector Listener;
	if (const UPFMachineFxComponent* A = Fx.Get(); A && IsMachineOn(Machine) && RunClock > 6.f && GetListener(GetWorld(), Listener))
	{
		const FVector Local = Machine->GetActorTransform().InverseTransformPosition(Listener);
		const float Facing = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)));
		const float Lead = 0.95f * 360.f * A->GetChaseTurnsPerSecond();
		const float Wave = FMath::Fmod(A->GetChaseHead() - Facing + Lead + 1080.f, 360.f);
		if (Wave < LastWave - 180.f) { PlayOne(6, 0.8f); }
		LastWave = Wave;
	}
}

void UPFMachineSoundComponent::TickCatapult(const AFGBuildableFactory* Machine, float DeltaTime)
{
	// 1 sous tension, 2 charge, 3 capsule verrouillée, 4 anneau, 5 iris ouvert, 6 tir, 7 iris fermé, 8 parachute, 9 capsule posée.
	const UPFMachineFxComponent* A = Fx.Get();
	if (!A) { TickGeneric(Machine, DeltaTime); return; }
	const bool bOn = IsMachineOn(Machine);
	IdleTime = bOn ? 0.f : IdleTime + DeltaTime;
	const bool bNow = bOn || (bRun && IdleTime < StopDelay);
	const FPFLaunchState& S = A->GetLaunchState();
	const bool bHeard = bActive && Quiet > 0.5f && Age > LoadGrace && bNow;
	const bool bRise = S.Phase == EPFLaunchPhase::Rise;
	if (bHeard)
	{
		const bool bWasRise = LastLaunchPhase == static_cast<int32>(EPFLaunchPhase::Rise);
		if (bRise && (!bWasRise || !bRun) && S.Share < 0.5f) { PlayOne(3); }
		if (bRise)
		{
			if (!bWasRise) { LastRing = 0; bIrisPlayed = false; }
			const int32 Ring = FMath::Clamp(FMath::FloorToInt((S.CapsuleZ - 1020.f) / 260.f) + 1, 0, 13);        // 13 anneaux de voyants
			if (Ring > LastRing) { PlayOne(4, 0.35f + 0.65f * S.Share, 0.75f + 0.5f * S.Share); }
			LastRing = Ring;
			if (S.Share >= 0.86f && !bIrisPlayed) { bIrisPlayed = true; PlayOne(5, 1.f, FMath::Clamp(11.f / FMath::Max(S.RiseTime, 1.f), 0.6f, 1.5f)); }
		}
		if (S.Phase == EPFLaunchPhase::Flight && bWasRise) { PlayOne(6); bIrisPlayed = false; }
		if (S.Phase == EPFLaunchPhase::Away)
		{
			if (LastLaunchPhase == static_cast<int32>(EPFLaunchPhase::Flight)) { PlayOne(7); }
			if (S.TimeToReturn > 0.f && S.TimeToReturn < 3.f && !bIrisPlayed) { bIrisPlayed = true; PlayOne(5, 0.8f, 0.8f); }
		}
		if (S.Phase == EPFLaunchPhase::Slide && LastLaunchPhase == static_cast<int32>(EPFLaunchPhase::Descent)) { PlayOne(9); }
	}
	else if (bRise) { LastRing = FMath::Clamp(FMath::FloorToInt((S.CapsuleZ - 1020.f) / 260.f) + 1, 0, 13); }
	LastLaunchPhase = static_cast<int32>(S.Phase);
	bRun = bNow;
	if (!bActive) { return; }
	SetLoop(1, bRun ? 1.f : 0.f);
	SetLoop(2, bRun && bRise ? FMath::Min(1.f, 6.f * S.Share) * (0.3f + 0.7f * S.Share) : 0.f, 0.6f + 0.9f * S.Share);
	SetLoop(8, bRun && S.Phase == EPFLaunchPhase::Descent ? 1.f : 0.f);
}

void UPFMachineSoundComponent::TickTrap(const AFGBuildableFactory* Machine, float DeltaTime)
{
	// 1 champ, 2 cylindre, 3 le champ se forme, 4 capture, 5 le champ lâche, 6 alarme, 7 perte du confinement, 8 frémissement (hasard).
	const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Machine);
	if (!Trap) { TickGeneric(Machine, DeltaTime); return; }
	const bool bPowered = Trap->IsTrapPowered();
	const bool bHeard = bActive && Quiet > 0.5f && Age > LoadGrace;
	const int32 Stored = Trap->GetStoredAntimatter();
	RunClock += DeltaTime;
	StopClock += DeltaTime;
	CaptureTimer -= DeltaTime;
	if (bPowered && !bRun)
	{
		RunClock = bHeard ? 0.f : 100.f;
		if (bHeard) { StartVoice = PlayOne(3); }
		ResetTriggers();
		// Le courant revient à temps : plus d'explosion, plus d'alarme.
		if (StopClock < PFBalance::MagneticTrapGraceSeconds) { FPFSoundBank::Release(DoomVoice, 0.3f); }
		DoomVoice = nullptr;
		AlarmTime = -1.f;
	}
	else if (!bPowered && bRun)
	{
		StopClock = 0.f;
		FPFSoundBank::Release(StartVoice, 0.4f);
		StartVoice = nullptr;
		StopLoops(0.3f);
		if (Age > LoadGrace)
		{
			AlarmTime = 0.f;
			if (FMath::Max(Stored, LastStored) > 0) { DoomVoice = PlayOne(7); }
			else { PlayOne(5); }
		}
	}
	bRun = bPowered;
	if (bHeard && bPowered && Stored > LastStored && CaptureTimer <= 0.f) { CaptureTimer = 1.5f; PlayOne(4); }
	LastStored = Stored;
	if (AlarmTime >= 0.f)
	{
		AlarmTime += DeltaTime;
		if (AlarmTime > AlarmLength) { AlarmTime = -1.f; }
	}
	if (!bActive) { return; }
	const float Level = bPowered ? Smooth01((RunClock - 3.8f) / 2.f) : 0.f;
	SetLoop(1, Level);
	SetLoop(2, Level);
	SetLoop(6, AlarmTime >= 0.f ? 0.9f : 0.f);
	if (bPowered && Level > 0.5f) { TickTriggers(Machine, DeltaTime); }
}
