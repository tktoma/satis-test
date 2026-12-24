// Généré par Modeles3D/Sons/genere_table.py depuis machines_jeu.py et machines_jeu2.py : ne pas modifier à la main.
// Genre, variantes, en boucle, déclencheur (A, B : secondes ; piston : coups/s et avance en s), phases du piston, suivi, cadence du chariot, place, position (repère du bâtiment), portée (cm).

static const FPFMachineSoundDef GPFSounds_Accumulateur[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 927), 4000.0f },   // 1 Sous tension
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 980), 15000.0f },   // 2 Cœur en marche
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 800), 10000.0f },   // 3 Les tiges se relèvent
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 980), 15000.0f },   // 4 Le champ s’allume
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 980), 6000.0f },   // 5 Passage d’un anneau
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 980), 10000.0f },   // 6 La charge se forme
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 800), 10000.0f },   // 7 Les tiges se reposent
	{ EPFSoundKind::Detail, 6, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 927), 4000.0f },   // 8 Arc sur un isolateur
};
static const FPFMachineSoundDef GPFSounds_Refroidisseur[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(250, 220, 350), 8000.0f },   // 1 Pompe de circulation
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 450), 4000.0f },   // 2 Liquide dans l’échangeur
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-60, 240, 330), 6000.0f },   // 3 Ventilateurs
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(43, 233, 337), 8000.0f },   // 4 Démarrage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(43, 233, 337), 8000.0f },   // 5 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 10.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-250, -250, 520), 5000.0f },   // 6 Glace broyée
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 12.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-50, -58, 450), 4000.0f },   // 7 Bouffée de brume froide
};
static const FPFMachineSoundDef GPFSounds_ForeuseLaser[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1250), 10000.0f },   // 1 Tour à bobines
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 349), 8000.0f },   // 2 Les 4 rayons
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 30), 6000.0f },   // 3 Roche en fusion
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 647), 10000.0f },   // 4 Allumage
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 2.5f, 5.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 950, 130), 4000.0f },   // 5 Le minerai sort
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 647), 10000.0f },   // 6 Extinction
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 4.0f, 10.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 30), 6000.0f },   // 7 Éclat de roche
};
static const FPFMachineSoundDef GPFSounds_CentraleFusion[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 20000.0f },   // 1 Plasma dans le tore
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(353, 477, 300), 8000.0f },   // 2 Pompes et hélium
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 20000.0f },   // 3 Montée de l’allumage
	{ EPFSoundKind::Depart, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 10000.0f },   // 4 Une bobine s’allume
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 25000.0f },   // 5 Le plasma prend
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 8000.0f },   // 6 La vague passe
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 20000.0f },   // 7 Extinction du plasma
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1040), 25000.0f },   // 8 Quench : surchauffe
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 14.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(1060, 1430, 735), 5000.0f },   // 9 Vapeur d’hélium
};
static const FPFMachineSoundDef GPFSounds_CatapulteOrbitale[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2600), 15000.0f },   // 1 Pas de tir sous tension
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(300, 0, 856), 25000.0f },   // 2 Bobines en charge
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 800), 8000.0f },   // 3 Capsule verrouillée
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Capsule, FVector(0, 0, 500), 15000.0f },   // 4 La capsule passe un anneau
	{ EPFSoundKind::Mouvement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 4412), 15000.0f },   // 5 L’iris s’ouvre
	{ EPFSoundKind::Mouvement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 3053), 35000.0f },   // 6 Tir
	{ EPFSoundKind::Mouvement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 4412), 15000.0f },   // 7 L’iris se referme
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Capsule, FVector(0, 0, 500), 15000.0f },   // 8 Descente en parachute
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 4412), 15000.0f },   // 9 La capsule se pose
};
static const FPFMachineSoundDef GPFSounds_ChambreIrradiation[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-93, 193, 758), 8000.0f },   // 1 Ventilation des filtres
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-560, 315, 390), 4000.0f },   // 2 Pompe à tritium
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-210, 224, 666), 8000.0f },   // 3 Mise en route
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Piston, 0.35f, 0.5f, 0.0f, 0.5f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(265, -490, 330), 4000.0f },   // 4 Barre dans la piscine
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Periode, 4.167f, 2.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-292, -292, 470), 4000.0f },   // 5 Un panier passe
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::FinDeCycle, 3.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(640, 315, 250), 5000.0f },   // 6 Un fût de déchets sort
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-210, 224, 666), 8000.0f },   // 7 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::FinDeCycle, 5.2f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(640, 315, 250), 3000.0f },   // 8 Contrôle de radioactivité
};
static const FPFMachineSoundDef GPFSounds_MachineTri[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-425, 0, 597), 8000.0f },   // 1 Centrifugeuses
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(388, 0, 652), 8000.0f },   // 2 Colonnes et compresseurs
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Chariot, 0.03f, EPFSoundPlace::Piston0, FVector(0, 0, 500), 6000.0f },   // 3 Pont roulant
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-425, 0, 597), 10000.0f },   // 4 Démarrage
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Piston, 0.03f, 0.0f, 0.0f, 0.5f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Piston0, FVector(0, 0, 500), 6000.0f },   // 5 Pont en bout de course
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 7.0f, 15.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(690, -90, 420), 4000.0f },   // 6 Vanne d’une colonne
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-425, 0, 597), 10000.0f },   // 7 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 12.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(560, 0, 800), 5000.0f },   // 8 Remous dans une colonne
};
static const FPFMachineSoundDef GPFSounds_PiegeMagnetique[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 6000.0f },   // 1 Champ magnétique
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-30, 160, 460), 6000.0f },   // 2 Cylindre qui tourne
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 8000.0f },   // 3 Le champ se forme
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-380, 0, 500), 6000.0f },   // 4 Antimatière capturée
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 10000.0f },   // 5 Le champ lâche
	{ EPFSoundKind::Evenement, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(300, 290, 559), 20000.0f },   // 6 Alarme du gyrophare
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 40000.0f },   // 7 Perte du confinement
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 6.0f, 16.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 4000.0f },   // 8 Frémissement du champ
};
static const FPFMachineSoundDef GPFSounds_Electrolyseur[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-240, -430, 520), 5000.0f },   // 1 Redresseur
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-130, 0, 330), 6000.0f },   // 2 Bulles dans les cellules
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-582, 0, 335), 6000.0f },   // 3 Cuve d’eau qui tourne
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-496, -108, 381), 8000.0f },   // 4 Démarrage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-496, -108, 381), 8000.0f },   // 5 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 3.0f, 9.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(480, 0, 330), 4000.0f },   // 6 Grosse bulle
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 12.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-240, -430, 520), 4000.0f },   // 7 Arc aux barres de courant
};
static const FPFMachineSoundDef GPFSounds_CollecteurGaz[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 700), 8000.0f },   // 1 Air aspiré
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 940), 8000.0f },   // 2 Grand ventilateur
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 500), 6000.0f },   // 3 Compresseurs à pistons
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 588), 8000.0f },   // 4 Démarrage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 588), 8000.0f },   // 5 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 13.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(290, 0, 560), 5000.0f },   // 6 Soupape
};
static const FPFMachineSoundDef GPFSounds_ExtracteurLaser[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -307, 341), 8000.0f },   // 1 Les 2 rayons
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -215, 320), 6000.0f },   // 2 Pétrole qui monte
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 543, 665), 10000.0f },   // 3 Tour et cellules d’énergie
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -276, 334), 10000.0f },   // 4 Allumage
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 6.0f, 14.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -140, 520), 5000.0f },   // 5 Coup de pression
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -276, 334), 10000.0f },   // 6 Extinction
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 4.0f, 10.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -215, 320), 5000.0f },   // 7 Bulle de pétrole
};
static const FPFMachineSoundDef GPFSounds_TurbineVapeur[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-190, 0, 380), 10000.0f },   // 1 Corps de turbine
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(622, 0, 390), 6000.0f },   // 2 Alternateur
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-317, 0, 467), 12000.0f },   // 3 Montée en régime
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-317, 0, 467), 12000.0f },   // 4 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 5.0f, 13.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-570, 0, 860), 7000.0f },   // 5 Jet de vapeur
};
static const FPFMachineSoundDef GPFSounds_TourRefroidissement[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 170), 8000.0f },   // 1 Eau qui tombe
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1760), 12000.0f },   // 2 Tirage et panache
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 170), 10000.0f },   // 3 Mise en eau
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 170), 10000.0f },   // 4 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 4.0f, 11.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 170), 6000.0f },   // 5 Paquet d’eau
};
static const FPFMachineSoundDef GPFSounds_Cheminee[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2520), 15000.0f },   // 1 La flamme
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1200), 6000.0f },   // 2 Gaz dans le fût
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2520), 15000.0f },   // 3 Allumage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2520), 12000.0f },   // 4 Extinction
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 4.0f, 12.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2520), 12000.0f },   // 5 Bouffée de flamme
};
static const FPFMachineSoundDef GPFSounds_Radiateur[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 360), 6000.0f },   // 1 Ventilateur
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-65, 0, 190), 3000.0f },   // 2 Fluide dans les ailettes
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 360), 6000.0f },   // 3 Démarrage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 360), 6000.0f },   // 4 Arrêt
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 8.0f, 20.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-65, 0, 190), 3000.0f },   // 5 La tôle travaille
};
static const FPFMachineSoundDef GPFSounds_ModuleForeuse[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-75, 40, 290), 5000.0f },   // 1 Tamis vibrant
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 2.5f, 5.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(290, 0, 110), 4000.0f },   // 2 Le minerai sort
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 2.0f, 7.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-75, 40, 290), 4000.0f },   // 3 Pierre qui saute
};
static const FPFMachineSoundDef GPFSounds_ModuleForeuseMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 41, 278), 5000.0f },   // 1 Double tamis
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Chariot, 0.22f, EPFSoundPlace::Piston2, FVector(0, 0, 500), 4000.0f },   // 2 Laser qui balaie
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Piston, 0.22f, 0.0f, 0.0f, 0.5f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Piston2, FVector(0, 0, 500), 3000.0f },   // 3 La tête change de sens
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 2.5f, 5.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -290, 110), 4000.0f },   // 4 Le minerai sort
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 2.0f, 7.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 41, 278), 4000.0f },   // 5 Pierre fendue
};
static const FPFMachineSoundDef GPFSounds_ModuleForeuseMk3[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 40, 285), 5000.0f },   // 1 Tamis jumeaux
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 70, 300), 6000.0f },   // 2 Colonne laser
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Hasard, 2.5f, 5.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, -290, 110), 4000.0f },   // 3 Le minerai sort
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 2.0f, 7.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 70, 300), 4000.0f },   // 4 Pierre fendue
};
static const FPFMachineSoundDef GPFSounds_ModuleExtracteurMk1[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(62, 100, 157), 5000.0f },   // 1 Moteur et volant
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Piston, 0.8f, 0.0f, 0.0f, 0.5f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-80, 100, 340), 5000.0f },   // 2 Coup de piston
	{ EPFSoundKind::Detail, 3, false, EPFSoundTrigger::Hasard, 3.0f, 9.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-80, 100, 250), 4000.0f },   // 3 Clapet
};
static const FPFMachineSoundDef GPFSounds_ModuleExtracteurMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 100, 157), 5000.0f },   // 1 Moteur et volant
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Piston, 0.8f, 0.0f, 0.0f, 0.5f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 100, 340), 5000.0f },   // 2 Coup de piston
	{ EPFSoundKind::Detail, 3, false, EPFSoundTrigger::Hasard, 3.0f, 9.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 100, 250), 4000.0f },   // 3 Clapet
};
static const FPFMachineSoundDef GPFSounds_ConvoyeurMagnetique[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 2000.0f },   // 1 Lit magnétique
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4000.0f },   // 2 Décharge sur un joueur
	{ EPFSoundKind::Detail, 6, false, EPFSoundTrigger::Hasard, 0.8f, 3.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-40, 0, 10), 2000.0f },   // 3 Arc entre les rails
};
static const FPFMachineSoundDef GPFSounds_LocomotiveMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 220), 7000.0f },   // 1 Aimants au repos
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(-300, 0, 350), 28000.0f },   // 2 Propulsion
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(350, 0, 520), 22000.0f },   // 3 Air à grande vitesse
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 80), 18000.0f },   // 4 Freinage magnétique
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 450), 12000.0f },   // 5 Mise sous tension
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 450), 12000.0f },   // 6 Coupure
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-200, 0, 350), 26000.0f },   // 7 Charge et départ
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 220), 18000.0f },   // 8 Arrêt
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(100, 0, 640), 17000.0f },   // 9 Aérofreins ouverts
	{ EPFSoundKind::Mouvement, 2, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(100, 0, 640), 11000.0f },   // 10 Aérofreins fermés
	{ EPFSoundKind::Mouvement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 480), 9000.0f },   // 11 Ailerons
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 350), 13000.0f },   // 12 Passage
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(-420, 0, 380), 4500.0f },   // 13 Petits bruits à l'arrêt
};
static const FPFMachineSoundDef GPFSounds_QuaiFretMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2100), 11000.0f },   // 1 Volants d'inertie
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1300), 10000.0f },   // 2 Colliers chargés
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1300), 10000.0f },   // 3 Fin de transfert
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 2.0f, 5.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1500), 7000.0f },   // 4 Arc dans les colliers
};
static const FPFMachineSoundDef GPFSounds_GareMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 2300), 13000.0f },   // 1 Grand cardan du toit
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Hasard, 6.0f, 14.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 1500), 8000.0f },   // 2 Arc du régulateur
};
static const FPFMachineSoundDef GPFSounds_Arche[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 1 Chantier en orbite
	{ EPFSoundKind::Mouvement, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 2 Segment posé
	{ EPFSoundKind::Detail, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 3 Soudure
	{ EPFSoundKind::Mouvement, 2, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 4 Pylône déployé
	{ EPFSoundKind::Mouvement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 5 Propulseur arrimé et allumé
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 6 Antenne déployée
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 7 Le cœur s'éveille
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 8 Arche en veille
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 9 Visée
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 10 Porte du quai
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 11 Anneaux
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 12 Charge des antennes
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 13 Tir
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 14 Rayons
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 15 Boule d'énergie
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 16 La faille s'ouvre
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 17 Faille ouverte
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 18 Le vaisseau passe
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 19 Fermeture et onde de choc
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 20 Propulseur éteint
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 90000.0f },   // 21 Vapeur des culasses
};
static const FPFMachineSoundDef GPFSounds_NobeliskTrouNoir[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 1400.0f },   // 1 Cardans
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 3000.0f },   // 2 Collée et armée
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 13000.0f },   // 3 Ouverture du trou noir
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 16000.0f },   // 4 Fermeture
};
static const FPFMachineSoundDef GPFSounds_NobeliskNeutrons[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 1400.0f },   // 1 Barreaux
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 3000.0f },   // 2 Collée et armée
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 22000.0f },   // 3 Onde de neutrons
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 6000.0f },   // 4 Zone radioactive
};
static const FPFMachineSoundDef GPFSounds_FuiteGaz[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 3000.0f },   // 1 Souffle
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4500.0f },   // 2 Le sol gronde
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 7000.0f },   // 3 Jet de gaz
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 3000.0f },   // 4 Plaques qui retombent
};
static const FPFMachineSoundDef GPFSounds_WagonMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 200), 4500.0f },   // 1 Volants et sustentation
	{ EPFSoundKind::Mouvement, 2, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 200), 4500.0f },   // 2 Griffes fermées
	{ EPFSoundKind::Mouvement, 2, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 200), 4500.0f },   // 3 Griffes ouvertes
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 520), 6000.0f },   // 4 Aérofreins sortis
	{ EPFSoundKind::Mouvement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 520), 4500.0f },   // 5 Aérofreins rentrés
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 270), 7000.0f },   // 6 Conteneur posé
	{ EPFSoundKind::Evenement, 3, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 400), 6000.0f },   // 7 Passage
};
static const FPFMachineSoundDef GPFSounds_HoverMk2[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4500.0f },   // 1 Turbines en vol
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4500.0f },   // 2 Décollage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4500.0f },   // 3 Fin du vol
	{ EPFSoundKind::Mouvement, 2, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4500.0f },   // 4 Poussée
};
static const FPFMachineSoundDef GPFSounds_Bouclier[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 2000.0f },   // 1 Recharge
	{ EPFSoundKind::Evenement, 4, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 4000.0f },   // 2 Impact
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 5000.0f },   // 3 Bouclier tombé
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 1500.0f },   // 4 Bouclier plein
};
static const FPFMachineSoundDef GPFSounds_PistoletLaser[] = {
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 7000.0f },   // 1 Rayon
	{ EPFSoundKind::Depart, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 7000.0f },   // 2 Allumage
	{ EPFSoundKind::Arret, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 5000.0f },   // 3 Extinction
	{ EPFSoundKind::Fond, 1, true, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::AlaMain, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 6000.0f },   // 4 Matière qui fond
	{ EPFSoundKind::Evenement, 1, false, EPFSoundTrigger::Aucun, 0.0f, 0.0f, 0.0f, 0.0f, EPFSoundFollow::Marche, 0.0f, EPFSoundPlace::Fixe, FVector(0, 0, 0), 1500.0f },   // 5 Batterie vide
};

static const FPFMachineSoundSetDef GPFMachineSounds[] = {
	{ TEXT("Accumulateur"), GPFSounds_Accumulateur, 8 },
	{ TEXT("Refroidisseur"), GPFSounds_Refroidisseur, 7 },
	{ TEXT("ForeuseLaser"), GPFSounds_ForeuseLaser, 7 },
	{ TEXT("CentraleFusion"), GPFSounds_CentraleFusion, 9 },
	{ TEXT("CatapulteOrbitale"), GPFSounds_CatapulteOrbitale, 9 },
	{ TEXT("ChambreIrradiation"), GPFSounds_ChambreIrradiation, 8 },
	{ TEXT("MachineTri"), GPFSounds_MachineTri, 8 },
	{ TEXT("PiegeMagnetique"), GPFSounds_PiegeMagnetique, 8 },
	{ TEXT("Electrolyseur"), GPFSounds_Electrolyseur, 7 },
	{ TEXT("CollecteurGaz"), GPFSounds_CollecteurGaz, 6 },
	{ TEXT("ExtracteurLaser"), GPFSounds_ExtracteurLaser, 7 },
	{ TEXT("TurbineVapeur"), GPFSounds_TurbineVapeur, 5 },
	{ TEXT("TourRefroidissement"), GPFSounds_TourRefroidissement, 5 },
	{ TEXT("Cheminee"), GPFSounds_Cheminee, 5 },
	{ TEXT("Radiateur"), GPFSounds_Radiateur, 5 },
	{ TEXT("ModuleForeuse"), GPFSounds_ModuleForeuse, 3 },
	{ TEXT("ModuleForeuseMk2"), GPFSounds_ModuleForeuseMk2, 5 },
	{ TEXT("ModuleForeuseMk3"), GPFSounds_ModuleForeuseMk3, 4 },
	{ TEXT("ModuleExtracteurMk1"), GPFSounds_ModuleExtracteurMk1, 3 },
	{ TEXT("ModuleExtracteurMk2"), GPFSounds_ModuleExtracteurMk2, 3 },
	{ TEXT("ConvoyeurMagnetique"), GPFSounds_ConvoyeurMagnetique, 3 },
	{ TEXT("LocomotiveMk2"), GPFSounds_LocomotiveMk2, 13 },
	{ TEXT("QuaiFretMk2"), GPFSounds_QuaiFretMk2, 4 },
	{ TEXT("GareMk2"), GPFSounds_GareMk2, 2 },
	{ TEXT("Arche"), GPFSounds_Arche, 21 },
	{ TEXT("NobeliskTrouNoir"), GPFSounds_NobeliskTrouNoir, 4 },
	{ TEXT("NobeliskNeutrons"), GPFSounds_NobeliskNeutrons, 4 },
	{ TEXT("FuiteGaz"), GPFSounds_FuiteGaz, 4 },
	{ TEXT("WagonMk2"), GPFSounds_WagonMk2, 7 },
	{ TEXT("HoverMk2"), GPFSounds_HoverMk2, 4 },
	{ TEXT("Bouclier"), GPFSounds_Bouclier, 4 },
	{ TEXT("PistoletLaser"), GPFSounds_PistoletLaser, 5 },
};
