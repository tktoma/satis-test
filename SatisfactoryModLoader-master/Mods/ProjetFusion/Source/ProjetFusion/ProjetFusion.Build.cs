using UnrealBuildTool;

public class ProjetFusion : ModuleRules
{
	public ProjetFusion(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"InputCore",
			"GeometryCollectionEngine",
			"AnimGraphRuntime",
			"AssetRegistry",
			"NavigationSystem",
			"AIModule",
			"GameplayTasks",
			"SlateCore", "Slate", "UMG",
			"RenderCore",
			"CinematicCamera",
			"Foliage",
			"NetCore",
			"GameplayTags",
			"Json", "JsonUtilities",
			"Niagara",   // effets des machines (PFMachineFx, 2026-12-15)
			"LevelSequence", "MovieScene",   // temps de la séquence de lancement (PFArcheSubsystem, 2026-12-22)
			"ChaosVehicles", "ChaosVehiclesCore",   // vitesses et turbo des véhicules (PFVehicleDrive, 2026-12-25)
			"AkAudio", "WwiseSoundEngine"   // sons du jeu sur les machines du mod (PFMachineSignals, 2026-12-22)
		});

		PublicDependencyModuleNames.AddRange(new string[] { "DummyHeaders" });

		if (Target.Type == TargetRules.TargetType.Editor)
		{
			PublicDependencyModuleNames.AddRange(new string[] { "AnimGraph" });
		}

		PublicDependencyModuleNames.AddRange(new string[] { "FactoryGame", "SML" });
	}
}
