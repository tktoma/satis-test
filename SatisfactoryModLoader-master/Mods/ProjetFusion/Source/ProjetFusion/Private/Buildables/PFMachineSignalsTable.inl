// Généré par Modeles3D/Machines/genere_fx.py (voyants des fiches <Nom>_bp.json, sons choisis dans ce script) : ne pas modifier à la main.
static const FPFMachineSignalsDef GPFMachineSignals[] = {
	{ TEXT("Accumulateur"), true, FVector(750, 700, 296), 90.0f, FVector(0, 0, 900), { TEXT("HadronCollider/Play_HadronCollider_Ambience"), TEXT("HadronCollider/Play_HadronCollider_Ring01") } },
	{ TEXT("CatapulteOrbitale"), true, FVector(1150, 1090, 416), 90.0f, FVector(0, 0, 800), { TEXT("Portal/Play_F_Portal_IdleLoop"), nullptr } },
	{ TEXT("CentraleFusion"), true, FVector(-1550, -330, 411), -90.0f, FVector(0, 0, 700), { TEXT("HadronCollider/Play_HadronCollider_Chamber"), TEXT("HadronCollider/Play_HadronCollider_Ambience") } },
	{ TEXT("Cheminee"), true, FVector(350, 305, 236), 90.0f, FVector(0, 0, 1500), { TEXT("Generator/Generator_Fuel/Play_F_Generator_Fuel_Exhaust"), nullptr } },
	{ TEXT("CollecteurGaz"), true, FVector(350, -305, 256), 90.0f, FVector(0, 0, 700), { TEXT("Smelter/_Shared/Play_Smelter_Shared_ExhaustLoop"), TEXT("Pipeline/Play_PipelinePumpMk2_Engine") } },
	{ TEXT("MachineTri"), true, FVector(750, 700, 296), 90.0f, FVector(-300, 0, 500), { TEXT("Blender/Play_Blender_Ambience"), TEXT("Blender/Play_Blender_Rattle") } },
	{ TEXT("ModuleExtracteurMk1"), true, FVector(-250, -190, 170), -90.0f, FVector(0, 0, 200), { TEXT("Pipeline/Play_PipelinePumpMk2_Engine"), nullptr } },
	{ TEXT("ModuleExtracteurMk2"), true, FVector(-250, -190, 170), -90.0f, FVector(0, 0, 200), { TEXT("Pipeline/Play_PipelinePumpMk2_Engine"), TEXT("Pump/Pump_Oil/Play_F_Pump_Oil_Pump_Engine") } },
	{ TEXT("ModuleForeuse"), true, FVector(-250, -190, 170), -90.0f, FVector(0, 0, 280), { TEXT("Blender/Play_Blender_Rattle"), nullptr } },
	{ TEXT("ModuleForeuseMk2"), true, FVector(-250, -190, 170), -90.0f, FVector(0, 0, 280), { TEXT("Blender/Play_Blender_Rattle"), TEXT("Converter/Play_Converter_Idle_Powered") } },
	{ TEXT("ModuleForeuseMk3"), true, FVector(-400, -190, 170), -90.0f, FVector(0, 0, 300), { TEXT("Blender/Play_Blender_Rattle"), TEXT("HadronCollider/Play_HadronCollider_Ring02") } },
	{ TEXT("PiegeMagnetique"), true, FVector(350, 280, 206), 90.0f, FVector(0, 0, 450), { TEXT("HadronCollider/Play_HadronCollider_Ring03"), nullptr } },
	{ TEXT("Radiateur"), false, FVector::ZeroVector, 0.0f, FVector(0, 0, 300), { TEXT("Smelter/_Shared/Play_Smelter_Shared_ExhaustLoop"), nullptr } },
	{ TEXT("Refroidisseur"), true, FVector(350, 305, 206), 90.0f, FVector(0, 0, 350), { TEXT("Smelter/_Shared/Play_Smelter_Shared_EngineLoop"), TEXT("Packager/Play_Packager_Ambience") } },
};
