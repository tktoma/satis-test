// Généré par Modeles3D/Machines/genere_fx.py depuis les fiches <Nom>_bp.json : ne pas modifier à la main.
// Hélices : maillage /ProjetFusion/Buildings/<Nom>/mesh/<Mesh>, position et axe dans le repère du bâtiment, tours/s à 100 %.
// Effets : genre (voir PFMachineFx.cpp), position, axe, échelle.
// Pistons : maillage partagé, pied de tige, axe, course (cm), coups/s à 100 %, décalage (tours).
// Cardans : maillage, indice du parent (-1 : bâtiment), centre, axe (repère du parent au repos = celui du bâtiment), tours/s max.
// Tiges : fourreau, coulisse, charnière, direction au repos, retrait de la coulisse (cm), angle levé (degrés).
// Lanceur : capsule, parachute, voyant, lame d'iris, repos de la capsule, haut du tube, hauteur de disparition,
//   hauteur de retour sous parachute, voyants (position, lacet), voyants par anneau, lames (pivot, lacet fermée, lacet d'ouverture).
// Chenillard : lumières (maillage, position, lacet, angle autour de la machine, couleur, lueur de fond), tours/s, queue (degrés).

static const FPFFxRotorDef GPFRotors_Accumulateur[] = {
	{ TEXT("SM_Accumulateur_Helice1"), FVector(0, -620, 630), FVector(0.000, 0.000, 1.000), 2.00f },
};
static const FPFFxEffectDef GPFEffects_Accumulateur[] = {
	{ TEXT("arc_alim"), FVector(-560, 560, 1381), FVector(-35, -35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(-560, 560, 1381), FVector(35, 35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(-560, -560, 1381), FVector(35, -35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(-560, -560, 1381), FVector(-35, 35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(560, 560, 1381), FVector(-35, 35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(560, 560, 1381), FVector(35, -35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(560, -560, 1381), FVector(35, 35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(560, -560, 1381), FVector(-35, -35, -114), 1.00f },
	{ TEXT("arc_alim"), FVector(485, -201, 712), FVector(-20, -48, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(201, -485, 712), FVector(-48, -20, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(-201, -485, 712), FVector(-48, 20, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(-485, -201, 712), FVector(-20, 48, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(-485, 201, 712), FVector(20, 48, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(-201, 485, 712), FVector(48, 20, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(201, 485, 712), FVector(48, -20, -60), 1.00f },
	{ TEXT("arc_alim"), FVector(485, 201, 712), FVector(20, -48, -60), 1.00f },
};
static const FPFFxGyroDef GPFGyros_Accumulateur[] = {
	{ TEXT("SM_Accumulateur_Anneau2"), -1, FVector(0, 0, 980), FVector(-0.707, -0.707, 0.000), 0.200f },
	{ TEXT("SM_Accumulateur_Anneau1"), 0, FVector(0, 0, 980), FVector(0.000, 0.000, 1.000), 0.350f },
	{ TEXT("SM_Accumulateur_Sphere"), 1, FVector(0, 0, 980), FVector(1.000, 0.000, 0.000), 0.600f },
};
static const FPFFxArmDef GPFArms_Accumulateur[] = {
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(485, -201, 720), FVector(-0.653, 0.271, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(201, -485, 720), FVector(-0.271, 0.653, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(-201, -485, 720), FVector(0.271, 0.653, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(-485, -201, 720), FVector(0.653, 0.271, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(-485, 201, 720), FVector(0.653, -0.271, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(-201, 485, 720), FVector(0.271, -0.653, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(201, 485, 720), FVector(-0.271, -0.653, 0.708), 93.0f, 84.0f },
	{ TEXT("SM_Accumulateur_TigeFourreau"), TEXT("SM_Accumulateur_TigeCoulisse"), FVector(485, 201, 720), FVector(-0.653, -0.271, 0.708), 93.0f, 84.0f },
};
static const FPFFxRotorDef GPFRotors_CatapulteOrbitale[] = {
	{ TEXT("SM_CatapulteOrbitale_Helice1"), FVector(-650, -900, 1180), FVector(0.000, 0.000, 1.000), 0.03f },
};
static const FPFFxEffectDef GPFEffects_CatapulteOrbitale[] = {
	{ TEXT("arc_charge"), FVector(138, 650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(298, 650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(458, 650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(618, 650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(138, -650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(298, -650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(458, -650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("arc_charge"), FVector(618, -650, 884), FVector(144, 0, 0), 1.00f },
	{ TEXT("vapeur_tir"), FVector(408, -408, 510), FVector(0.354, -0.354, 1.000), 2.60f },
	{ TEXT("vapeur_tir"), FVector(-408, -408, 510), FVector(-0.354, -0.354, 1.000), 2.60f },
	{ TEXT("vapeur_tir"), FVector(-408, 408, 510), FVector(-0.354, 0.354, 1.000), 2.60f },
	{ TEXT("vapeur_tir"), FVector(408, 408, 510), FVector(0.354, 0.354, 1.000), 2.60f },
};
static const FPFFxLightDef GPFLights_CatapulteOrbitale[] = {
	{ FVector(243, -243, 1020), -45.00f },
	{ FVector(-243, -243, 1020), -135.00f },
	{ FVector(-243, 243, 1020), -225.00f },
	{ FVector(243, 243, 1020), -315.00f },
	{ FVector(243, -243, 1280), -45.00f },
	{ FVector(-243, -243, 1280), -135.00f },
	{ FVector(-243, 243, 1280), -225.00f },
	{ FVector(243, 243, 1280), -315.00f },
	{ FVector(243, -243, 1540), -45.00f },
	{ FVector(-243, -243, 1540), -135.00f },
	{ FVector(-243, 243, 1540), -225.00f },
	{ FVector(243, 243, 1540), -315.00f },
	{ FVector(243, -243, 1800), -45.00f },
	{ FVector(-243, -243, 1800), -135.00f },
	{ FVector(-243, 243, 1800), -225.00f },
	{ FVector(243, 243, 1800), -315.00f },
	{ FVector(243, -243, 2060), -45.00f },
	{ FVector(-243, -243, 2060), -135.00f },
	{ FVector(-243, 243, 2060), -225.00f },
	{ FVector(243, 243, 2060), -315.00f },
	{ FVector(243, -243, 2320), -45.00f },
	{ FVector(-243, -243, 2320), -135.00f },
	{ FVector(-243, 243, 2320), -225.00f },
	{ FVector(243, 243, 2320), -315.00f },
	{ FVector(243, -243, 2580), -45.00f },
	{ FVector(-243, -243, 2580), -135.00f },
	{ FVector(-243, 243, 2580), -225.00f },
	{ FVector(243, 243, 2580), -315.00f },
	{ FVector(243, -243, 2840), -45.00f },
	{ FVector(-243, -243, 2840), -135.00f },
	{ FVector(-243, 243, 2840), -225.00f },
	{ FVector(243, 243, 2840), -315.00f },
	{ FVector(243, -243, 3100), -45.00f },
	{ FVector(-243, -243, 3100), -135.00f },
	{ FVector(-243, 243, 3100), -225.00f },
	{ FVector(243, 243, 3100), -315.00f },
	{ FVector(243, -243, 3360), -45.00f },
	{ FVector(-243, -243, 3360), -135.00f },
	{ FVector(-243, 243, 3360), -225.00f },
	{ FVector(243, 243, 3360), -315.00f },
	{ FVector(243, -243, 3620), -45.00f },
	{ FVector(-243, -243, 3620), -135.00f },
	{ FVector(-243, 243, 3620), -225.00f },
	{ FVector(243, 243, 3620), -315.00f },
	{ FVector(243, -243, 3880), -45.00f },
	{ FVector(-243, -243, 3880), -135.00f },
	{ FVector(-243, 243, 3880), -225.00f },
	{ FVector(243, 243, 3880), -315.00f },
	{ FVector(243, -243, 4140), -45.00f },
	{ FVector(-243, -243, 4140), -135.00f },
	{ FVector(-243, 243, 4140), -225.00f },
	{ FVector(243, 243, 4140), -315.00f },
};
static const FPFFxBladeDef GPFBlades_CatapulteOrbitale[] = {
	{ FVector(194.0, -111.0, 4412.0), -0.00f, -69.884f },
	{ FVector(113.0, -193.0, 4415.0), -30.00f, -69.884f },
	{ FVector(1.0, -223.0, 4412.0), -60.00f, -69.884f },
	{ FVector(-111.0, -194.0, 4415.0), -90.00f, -69.884f },
	{ FVector(-193.0, -113.0, 4412.0), -120.00f, -69.884f },
	{ FVector(-223.0, -1.0, 4415.0), -150.00f, -69.884f },
	{ FVector(-194.0, 111.0, 4412.0), -180.00f, -69.884f },
	{ FVector(-113.0, 193.0, 4415.0), -210.00f, -69.884f },
	{ FVector(-1.0, 223.0, 4412.0), -240.00f, -69.884f },
	{ FVector(111.0, 194.0, 4415.0), -270.00f, -69.884f },
	{ FVector(193.0, 113.0, 4412.0), -300.00f, -69.884f },
	{ FVector(223.0, 1.0, 4415.0), -330.00f, -69.884f },
};
static const FPFFxLauncherDef GPFLauncher_CatapulteOrbitale = { TEXT("SM_CatapulteOrbitale_Capsule"), TEXT("SM_CatapulteOrbitale_Parachute"), TEXT("SM_CatapulteOrbitale_Voyant"), TEXT("SM_CatapulteOrbitale_Volet"), FVector(0, 0, 892), 4400.0f, 84400.0f, 34400.0f, GPFLights_CatapulteOrbitale, 52, 4, GPFBlades_CatapulteOrbitale, 12 };
static const FPFFxEffectDef GPFEffects_CentraleFusion[] = {
	{ TEXT("vapeur"), FVector(1300, 1430, 735), FVector(0.000, 0.000, 1.000), 0.50f },
	{ TEXT("vapeur"), FVector(1060, 1430, 735), FVector(0.000, 0.000, 1.000), 0.50f },
	{ TEXT("vapeur"), FVector(820, 1430, 735), FVector(0.000, 0.000, 1.000), 0.50f },
};
static const FPFFxChaseLightDef GPFChaseLights_CentraleFusion[] = {
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(1005.0, -200.0, 1000.0), -11.25f, -11.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(852.0, -569.0, 1000.0), -33.75f, -33.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(569.0, -852.0, 1000.0), -56.25f, -56.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(200.0, -1005.0, 1000.0), -78.75f, -78.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-200.0, -1005.0, 1000.0), -101.25f, -101.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-569.0, -852.0, 1000.0), -123.75f, -123.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-852.0, -569.0, 1000.0), -146.25f, -146.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-1005.0, -200.0, 1000.0), -168.75f, -168.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-1005.0, 200.0, 1000.0), -191.25f, -191.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-852.0, 569.0, 1000.0), -213.75f, -213.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-569.0, 852.0, 1000.0), -236.25f, -236.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(-200.0, 1005.0, 1000.0), -258.75f, -258.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(200.0, 1005.0, 1000.0), -281.25f, -281.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(569.0, 852.0, 1000.0), -303.75f, -303.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(852.0, 569.0, 1000.0), -326.25f, -326.25f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Plaque"), FVector(1005.0, 200.0, 1000.0), -348.75f, -348.75f, FLinearColor(1.000f, 1.000f, 1.000f), 0.10f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(945.0, 0.0, 1040.0), 0.00f, 0.00f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(362.0, -873.0, 1040.0), -67.50f, -67.50f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(-362.0, -873.0, 1040.0), -112.50f, -112.50f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(-945.0, 0.0, 1040.0), -180.00f, -180.00f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(-668.0, 668.0, 1040.0), -225.00f, -225.00f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
	{ TEXT("SM_CentraleFusion_Hublot"), FVector(362.0, 873.0, 1040.0), -292.50f, -292.50f, FLinearColor(1.000f, 0.040f, 0.020f), 0.30f },
};
static const FPFFxChaseDef GPFChase_CentraleFusion = { GPFChaseLights_CentraleFusion, 22, 0.350f, 140.0f };
static const FPFFxRotorDef GPFRotors_ChambreIrradiation[] = {
	{ TEXT("SM_ChambreIrradiation_Helice1"), FVector(-507, -315, 300), FVector(0.000, 0.000, 1.000), 0.25f },
	{ TEXT("SM_ChambreIrradiation_Helice2"), FVector(0, 0, 0), FVector(0.000, 0.000, 1.000), 0.02f },
	{ TEXT("SM_ChambreIrradiation_Helice3"), FVector(-343, 545, 340), FVector(1.000, 0.000, 0.000), 2.00f },
	{ TEXT("SM_ChambreIrradiation_Helice4"), FVector(444, -285, 515), FVector(1.000, 0.000, 0.000), 1.50f },
	{ TEXT("SM_ChambreIrradiation_Helice5"), FVector(-315, -470, 391), FVector(0.000, 0.000, 1.000), 0.15f },
};
static const FPFFxEffectDef GPFEffects_ChambreIrradiation[] = {
	{ TEXT("fumee"), FVector(-380, 320, 1420), FVector(0.000, 0.000, 1.000), 0.80f },
};
static const FPFFxPistonDef GPFPistons_ChambreIrradiation[] = {
	{ TEXT("SM_ChambreIrradiation_Piston"), FVector(-560, 345, 362), FVector(0.000, 0.000, 1.000), 28.00f, 1.10f, 0.000f },
	{ TEXT("SM_ChambreIrradiation_Piston"), FVector(-560, 285, 362), FVector(0.000, 0.000, 1.000), 28.00f, 1.10f, 0.500f },
	{ TEXT("SM_ChambreIrradiation_Piston"), FVector(225, -490, 330), FVector(0.000, 0.000, 1.000), 40.00f, 0.35f, 0.000f },
	{ TEXT("SM_ChambreIrradiation_Piston"), FVector(305, -490, 330), FVector(0.000, 0.000, 1.000), 40.00f, 0.35f, 0.500f },
};
static const FPFFxEffectDef GPFEffects_Cheminee[] = {
	{ TEXT("flamme"), FVector(0, 0, 2400), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("fumee_torchere"), FVector(0, 0, 2550), FVector(0.000, 0.000, 1.000), 1.00f },
};
static const FPFFxChaseLightDef GPFChaseLights_Cheminee[] = {
	{ TEXT("SM_Cheminee_Feu"), FVector(0.0, 114.0, 2422.0), 0.00f, 0.00f, FLinearColor(1.000f, 0.030f, 0.010f), 0.05f },
	{ TEXT("SM_Cheminee_Feu"), FVector(0.0, -114.0, 2422.0), 0.00f, 180.00f, FLinearColor(1.000f, 0.030f, 0.010f), 0.05f },
};
static const FPFFxChaseDef GPFChase_Cheminee = { GPFChaseLights_Cheminee, 2, 0.600f, 150.0f };
static const FPFFxRotorDef GPFRotors_CollecteurGaz[] = {
	{ TEXT("SM_CollecteurGaz_Helice1"), FVector(0, 0, 940), FVector(0.000, 0.000, 1.000), 0.80f },
};
static const FPFFxPistonDef GPFPistons_CollecteurGaz[] = {
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(-278, 230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.000f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(-222, 230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.500f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(-278, -230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.250f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(-222, -230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.750f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(222, 230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.500f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(278, 230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.000f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(222, -230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.750f },
	{ TEXT("SM_CollecteurGaz_Piston"), FVector(278, -230, 492), FVector(0.000, 0.000, 1.000), 22.00f, 1.50f, 0.250f },
};
static const FPFFxRotorDef GPFRotors_Electrolyseur[] = {
	{ TEXT("SM_Electrolyseur_Helice1"), FVector(-582, 0, 335), FVector(0.000, 1.000, 0.000), 0.25f },
};
static const FPFFxEffectDef GPFEffects_Electrolyseur[] = {
	{ TEXT("arc"), FVector(-280, -430, 562), FVector(80, 0, 0), 1.00f },
	{ TEXT("arc"), FVector(-200, -430, 562), FVector(80, 0, 0), 1.00f },
};
static const FPFFxRotorDef GPFRotors_ExtracteurLaser[] = {
	{ TEXT("SM_ExtracteurLaser_Helice1"), FVector(-62, -307, 341), FVector(0.558, 0.824, -0.096), 1.20f },
	{ TEXT("SM_ExtracteurLaser_Helice1"), FVector(62, -307, 341), FVector(-0.558, 0.824, -0.096), 1.20f },
};
static const FPFFxEffectDef GPFEffects_ExtracteurLaser[] = {
	{ TEXT("arc"), FVector(-58, -300, 340), FVector(58, 85, -10), 1.00f },
	{ TEXT("arc"), FVector(58, -300, 340), FVector(-58, 85, -10), 1.00f },
};
static const FPFFxRotorDef GPFRotors_ForeuseLaser[] = {
	{ TEXT("SM_ForeuseLaser_Helice1"), FVector(-104, 104, 349), FVector(0.304, -0.304, -0.903), 1.20f },
	{ TEXT("SM_ForeuseLaser_Helice1"), FVector(-104, -104, 349), FVector(0.304, 0.304, -0.903), 1.20f },
	{ TEXT("SM_ForeuseLaser_Helice1"), FVector(104, 104, 349), FVector(-0.304, -0.304, -0.903), 1.20f },
	{ TEXT("SM_ForeuseLaser_Helice1"), FVector(104, -104, 349), FVector(-0.304, 0.304, -0.903), 1.20f },
};
static const FPFFxEffectDef GPFEffects_ForeuseLaser[] = {
	{ TEXT("arc"), FVector(-101, 101, 340), FVector(101, -101, -300), 1.00f },
	{ TEXT("arc"), FVector(-101, -101, 340), FVector(101, 101, -300), 1.00f },
	{ TEXT("arc"), FVector(101, 101, 340), FVector(-101, -101, -300), 1.00f },
	{ TEXT("arc"), FVector(101, -101, 340), FVector(-101, 101, -300), 1.00f },
};
static const FPFFxRotorDef GPFRotors_GareMk2[] = {
	{ TEXT("SM_GareMk2_Helice1"), FVector(-180, 960, 2103), FVector(0.000, 0.000, 1.000), -0.40f },
	{ TEXT("SM_GareMk2_Helice2"), FVector(-180, -960, 2103), FVector(0.000, 0.000, 1.000), 0.40f },
};
static const FPFFxEffectDef GPFEffects_GareMk2[] = {
	{ TEXT("arc"), FVector(-500, 330, 1555), FVector(950, 0, 0), 1.60f },
	{ TEXT("arc"), FVector(-500, -330, 1555), FVector(950, 0, 0), 1.60f },
};
static const FPFFxGyroDef GPFGyros_GareMk2[] = {
	{ TEXT("SM_GareMk2_AnneauA"), -1, FVector(330, 0, 2375), FVector(0.000, -1.000, 0.000), 0.120f },
	{ TEXT("SM_GareMk2_AnneauB"), 0, FVector(330, 0, 2375), FVector(0.000, 0.000, 1.000), 0.200f },
	{ TEXT("SM_GareMk2_AnneauC"), 1, FVector(330, 0, 2375), FVector(1.000, 0.000, 0.000), 0.350f },
};
static const FPFFxRotorDef GPFRotors_LocomotiveMk2[] = {
	{ TEXT("SM_LocomotiveMk2_Helice1"), FVector(272, 262, 574), FVector(1.000, 0.000, 0.000), -5.00f },
	{ TEXT("SM_LocomotiveMk2_Helice2"), FVector(272, -262, 574), FVector(1.000, 0.000, 0.000), 5.00f },
	{ TEXT("SM_LocomotiveMk2_Helice3"), FVector(-766, 0, 470), FVector(1.000, 0.000, 0.000), 3.00f },
};
static const FPFFxEffectDef GPFEffects_LocomotiveMk2[] = {
	{ TEXT("arc"), FVector(-629, 100, 748), FVector(141, 0, 0), 0.80f },
	{ TEXT("arc"), FVector(-629, -100, 748), FVector(141, 0, 0), 0.80f },
	{ TEXT("arc"), FVector(-436, 100, 748), FVector(160, 0, 0), 0.80f },
	{ TEXT("arc"), FVector(-436, -100, 748), FVector(160, 0, 0), 0.80f },
};
static const FPFFxRotorDef GPFRotors_MachineTri[] = {
	{ TEXT("SM_MachineTri_Helice1"), FVector(-620, 260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-620, 0, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-620, -260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-490, 260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-490, 0, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-490, -260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-360, 260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-360, 0, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-360, -260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-230, 260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-230, 0, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice1"), FVector(-230, -260, 597), FVector(0.000, 0.000, 1.000), 1.50f },
	{ TEXT("SM_MachineTri_Helice13"), FVector(690, -490, 420), FVector(0.000, 0.000, 1.000), 0.25f },
	{ TEXT("SM_MachineTri_Helice14"), FVector(690, -90, 420), FVector(0.000, 0.000, 1.000), 0.25f },
	{ TEXT("SM_MachineTri_Helice15"), FVector(690, 310, 420), FVector(0.000, 0.000, 1.000), 0.25f },
};
static const FPFFxPistonDef GPFPistons_MachineTri[] = {
	{ TEXT("SM_MachineTri_Pont"), FVector(-640, 0, 968), FVector(1.000, 0.000, 0.000), 380.00f, 0.03f, 0.000f },
};
static const FPFFxRotorDef GPFRotors_ModuleExtracteurMk1[] = {
	{ TEXT("SM_ModuleExtracteurMk1_Helice1"), FVector(62, 100, 157), FVector(1.000, 0.000, 0.000), 0.80f },
};
static const FPFFxPistonDef GPFPistons_ModuleExtracteurMk1[] = {
	{ TEXT("SM_ModuleExtracteurMk1_Piston"), FVector(-80, 155, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.000f },
	{ TEXT("SM_ModuleExtracteurMk1_Piston"), FVector(-80, 45, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.500f },
};
static const FPFFxRotorDef GPFRotors_ModuleExtracteurMk2[] = {
	{ TEXT("SM_ModuleExtracteurMk2_Helice1"), FVector(0, 100, 157), FVector(1.000, 0.000, 0.000), 0.80f },
};
static const FPFFxPistonDef GPFPistons_ModuleExtracteurMk2[] = {
	{ TEXT("SM_ModuleExtracteurMk2_Piston"), FVector(-150, 155, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.000f },
	{ TEXT("SM_ModuleExtracteurMk2_Piston"), FVector(-150, 45, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.500f },
	{ TEXT("SM_ModuleExtracteurMk2_Piston"), FVector(150, 155, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.500f },
	{ TEXT("SM_ModuleExtracteurMk2_Piston"), FVector(150, 45, 307), FVector(0.000, 0.000, 1.000), 46.00f, 0.80f, 0.000f },
};
static const FPFFxPistonDef GPFPistons_ModuleForeuse[] = {
	{ TEXT("SM_ModuleForeuse_Tamis"), FVector(-75, 40, 272), FVector(0.000, -0.614, 0.789), 5.00f, 3.20f, 0.000f },
};
static const FPFFxPistonDef GPFPistons_ModuleForeuseMk2[] = {
	{ TEXT("SM_ModuleForeuseMk2_Tamis"), FVector(0, 45, 320), FVector(0.000, -0.568, 0.823), 5.00f, 4.00f, 0.000f },
	{ TEXT("SM_ModuleForeuseMk2_TamisBas"), FVector(0, 37, 216), FVector(0.000, -0.597, 0.802), 5.00f, 4.00f, 0.500f },
	{ TEXT("SM_ModuleForeuseMk2_TeteLaser"), FVector(-130, 40, 498), FVector(1.000, 0.000, 0.000), 260.00f, 0.22f, 0.000f },
};
static const FPFFxRotorDef GPFRotors_ModuleForeuseMk3[] = {
	{ TEXT("SM_ModuleForeuseMk3_Helice1"), FVector(0, 70, 265), FVector(0.000, 0.000, 1.000), 0.80f },
};
static const FPFFxPistonDef GPFPistons_ModuleForeuseMk3[] = {
	{ TEXT("SM_ModuleForeuseMk3_Tamis"), FVector(-255, 40, 272), FVector(0.000, -0.614, 0.789), 5.00f, 4.40f, 0.000f },
	{ TEXT("SM_ModuleForeuseMk3_TamisD"), FVector(255, 40, 272), FVector(0.000, -0.614, 0.789), 5.00f, 4.40f, 0.500f },
};
static const FPFFxRotorDef GPFRotors_PiegeMagnetique[] = {
	{ TEXT("SM_PiegeMagnetique_Helice1"), FVector(0, 0, 500), FVector(1.000, 0.000, 0.000), 0.40f },
};
static const FPFFxChaseLightDef GPFChaseLights_PiegeMagnetique[] = {
	{ TEXT("SM_PiegeMagnetique_Halo"), FVector(-160.0, 0.0, 500.0), 0.00f, 0.00f, FLinearColor(0.080f, 0.350f, 1.000f), 0.45f },
	{ TEXT("SM_PiegeMagnetique_Halo"), FVector(-80.0, 0.0, 500.0), 0.00f, 72.00f, FLinearColor(0.080f, 0.350f, 1.000f), 0.45f },
	{ TEXT("SM_PiegeMagnetique_Halo"), FVector(0.0, 0.0, 500.0), 0.00f, 144.00f, FLinearColor(0.080f, 0.350f, 1.000f), 0.45f },
	{ TEXT("SM_PiegeMagnetique_Halo"), FVector(80.0, 0.0, 500.0), 0.00f, 216.00f, FLinearColor(0.080f, 0.350f, 1.000f), 0.45f },
	{ TEXT("SM_PiegeMagnetique_Halo"), FVector(160.0, 0.0, 500.0), 0.00f, 288.00f, FLinearColor(0.080f, 0.350f, 1.000f), 0.45f },
};
static const FPFFxChaseDef GPFChase_PiegeMagnetique = { GPFChaseLights_PiegeMagnetique, 5, 0.400f, 200.0f };
static const FPFFxRotorDef GPFRotors_QuaiFluideMk2[] = {
	{ TEXT("SM_QuaiFluideMk2_Helice1"), FVector(-672, 1600, 700), FVector(0.000, 1.000, 0.000), -1.60f },
	{ TEXT("SM_QuaiFluideMk2_Helice2"), FVector(672, 1600, 700), FVector(0.000, 1.000, 0.000), 1.60f },
};
static const FPFFxEffectDef GPFEffects_QuaiFluideMk2[] = {
	{ TEXT("arc"), FVector(-60, 1046, 2040), FVector(0, -442, 0), 1.00f },
	{ TEXT("arc"), FVector(-60, -604, 2040), FVector(0, -402, 0), 1.00f },
};
static const FPFFxGyroDef GPFGyros_QuaiFluideMk2[] = {
	{ TEXT("SM_QuaiFluideMk2_Volant1A"), -1, FVector(4, 1330, 2222), FVector(1.000, 0.000, 0.000), -0.450f },
	{ TEXT("SM_QuaiFluideMk2_Volant1B"), 0, FVector(4, 1330, 2222), FVector(0.000, -1.000, 0.000), -0.720f },
	{ TEXT("SM_QuaiFluideMk2_Volant2A"), -1, FVector(4, -1290, 2222), FVector(1.000, 0.000, 0.000), 0.450f },
	{ TEXT("SM_QuaiFluideMk2_Volant2B"), 2, FVector(4, -1290, 2222), FVector(0.000, -1.000, 0.000), 0.720f },
};
static const FPFFxRotorDef GPFRotors_QuaiFretMk2[] = {
	{ TEXT("SM_QuaiFretMk2_Helice1"), FVector(-672, 1479, 846), FVector(0.000, 0.000, 1.000), -2.20f },
	{ TEXT("SM_QuaiFretMk2_Helice2"), FVector(672, 1479, 846), FVector(0.000, 0.000, 1.000), 2.20f },
};
static const FPFFxEffectDef GPFEffects_QuaiFretMk2[] = {
	{ TEXT("arc"), FVector(-60, 1046, 2052), FVector(0, -442, 0), 1.00f },
	{ TEXT("arc"), FVector(-60, -604, 2052), FVector(0, -402, 0), 1.00f },
};
static const FPFFxGyroDef GPFGyros_QuaiFretMk2[] = {
	{ TEXT("SM_QuaiFretMk2_Volant1A"), -1, FVector(4, 1330, 2234), FVector(1.000, 0.000, 0.000), -0.450f },
	{ TEXT("SM_QuaiFretMk2_Volant1B"), 0, FVector(4, 1330, 2234), FVector(0.000, -1.000, 0.000), -0.720f },
	{ TEXT("SM_QuaiFretMk2_Volant2A"), -1, FVector(4, -1290, 2234), FVector(1.000, 0.000, 0.000), 0.450f },
	{ TEXT("SM_QuaiFretMk2_Volant2B"), 2, FVector(4, -1290, 2234), FVector(0.000, -1.000, 0.000), 0.720f },
};
static const FPFFxRotorDef GPFRotors_Refroidisseur[] = {
	{ TEXT("SM_Refroidisseur_Helice1"), FVector(250, 220, 394), FVector(0.000, 0.000, 1.000), 4.00f },
	{ TEXT("SM_Refroidisseur_Helice2"), FVector(-190, 240, 315), FVector(0.000, 0.000, 1.000), 2.00f },
	{ TEXT("SM_Refroidisseur_Helice3"), FVector(70, 240, 315), FVector(0.000, 0.000, 1.000), 2.00f },
};
static const FPFFxEffectDef GPFEffects_Refroidisseur[] = {
	{ TEXT("brume_froide"), FVector(-250, -250, 560), FVector(0.000, 0.000, 1.000), 0.60f },
	{ TEXT("brume_froide"), FVector(150, 135, 300), FVector(0.000, 0.000, 1.000), 0.70f },
};
static const FPFFxEffectDef GPFEffects_TourRefroidissement[] = {
	{ TEXT("vapeur_tour"), FVector(0, 0, 1760), FVector(0.000, 0.000, 1.000), 0.70f },
	{ TEXT("vapeur_geo"), FVector(0, 0, 1660), FVector(0.000, 0.000, 1.000), 1.50f },
};
static const FPFFxRotorDef GPFRotors_TurbineVapeur[] = {
	{ TEXT("SM_TurbineVapeur_Helice1"), FVector(765, 0, 380), FVector(1.000, 0.000, 0.000), 3.00f },
};
static const FPFFxEffectDef GPFEffects_TurbineVapeur[] = {
	{ TEXT("arc"), FVector(380, 0, 650), FVector(200, 0, 0), 1.00f },
	{ TEXT("vapeur"), FVector(-570, 0, 840), FVector(0.000, 0.000, 1.000), 1.00f },
};

static const FPFFxMachineDef GPFMachineFx[] = {
	{ TEXT("Accumulateur"), GPFRotors_Accumulateur, 1, GPFEffects_Accumulateur, 16, nullptr, 0, GPFGyros_Accumulateur, 3, GPFArms_Accumulateur, 8, nullptr, nullptr },
	{ TEXT("CatapulteOrbitale"), GPFRotors_CatapulteOrbitale, 1, GPFEffects_CatapulteOrbitale, 12, nullptr, 0, nullptr, 0, nullptr, 0, &GPFLauncher_CatapulteOrbitale, nullptr },
	{ TEXT("CentraleFusion"), nullptr, 0, GPFEffects_CentraleFusion, 3, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, &GPFChase_CentraleFusion },
	{ TEXT("ChambreIrradiation"), GPFRotors_ChambreIrradiation, 5, GPFEffects_ChambreIrradiation, 1, GPFPistons_ChambreIrradiation, 4, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("Cheminee"), nullptr, 0, GPFEffects_Cheminee, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, &GPFChase_Cheminee },
	{ TEXT("CollecteurGaz"), GPFRotors_CollecteurGaz, 1, nullptr, 0, GPFPistons_CollecteurGaz, 8, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("Electrolyseur"), GPFRotors_Electrolyseur, 1, GPFEffects_Electrolyseur, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ExtracteurLaser"), GPFRotors_ExtracteurLaser, 2, GPFEffects_ExtracteurLaser, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ForeuseLaser"), GPFRotors_ForeuseLaser, 4, GPFEffects_ForeuseLaser, 4, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("GareMk2"), GPFRotors_GareMk2, 2, GPFEffects_GareMk2, 2, nullptr, 0, GPFGyros_GareMk2, 3, nullptr, 0, nullptr, nullptr },
	{ TEXT("LocomotiveMk2"), GPFRotors_LocomotiveMk2, 3, GPFEffects_LocomotiveMk2, 4, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("MachineTri"), GPFRotors_MachineTri, 15, nullptr, 0, GPFPistons_MachineTri, 1, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ModuleExtracteurMk1"), GPFRotors_ModuleExtracteurMk1, 1, nullptr, 0, GPFPistons_ModuleExtracteurMk1, 2, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ModuleExtracteurMk2"), GPFRotors_ModuleExtracteurMk2, 1, nullptr, 0, GPFPistons_ModuleExtracteurMk2, 4, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ModuleForeuse"), nullptr, 0, nullptr, 0, GPFPistons_ModuleForeuse, 1, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ModuleForeuseMk2"), nullptr, 0, nullptr, 0, GPFPistons_ModuleForeuseMk2, 3, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("ModuleForeuseMk3"), GPFRotors_ModuleForeuseMk3, 1, nullptr, 0, GPFPistons_ModuleForeuseMk3, 2, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("PiegeMagnetique"), GPFRotors_PiegeMagnetique, 1, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, &GPFChase_PiegeMagnetique },
	{ TEXT("QuaiFluideMk2"), GPFRotors_QuaiFluideMk2, 2, GPFEffects_QuaiFluideMk2, 2, nullptr, 0, GPFGyros_QuaiFluideMk2, 4, nullptr, 0, nullptr, nullptr },
	{ TEXT("QuaiFretMk2"), GPFRotors_QuaiFretMk2, 2, GPFEffects_QuaiFretMk2, 2, nullptr, 0, GPFGyros_QuaiFretMk2, 4, nullptr, 0, nullptr, nullptr },
	{ TEXT("Refroidisseur"), GPFRotors_Refroidisseur, 3, GPFEffects_Refroidisseur, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("TourRefroidissement"), nullptr, 0, GPFEffects_TourRefroidissement, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
	{ TEXT("TurbineVapeur"), GPFRotors_TurbineVapeur, 1, GPFEffects_TurbineVapeur, 2, nullptr, 0, nullptr, 0, nullptr, 0, nullptr, nullptr },
};
