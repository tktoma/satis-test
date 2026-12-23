"""Train Mk2 et phase 6 (23/12 soir, tktoma : « de nouveaux sons en rapport avec le nouvel aspect, en s'inspirant aussi du jeu de base » et « le son
de l'animation de la phase 6 »). Mêmes règles que les machines : sons du jeu coupés, transposés et superposés, chacun vient d'une pièce visible et
suit son mouvement. Les temps des évènements sont ceux du C++ (PFLocoMk2.cpp, PFArcheRig.cpp).
« pos » : place dans le repère de la machine (cm, Unreal) ; portee en m."""
from machines_jeu2 import *
import machines_jeu2 as _M

def t_(titre, genre, f, vol, piece, quand, jeu, pos, portee, var=None, **k): return s_(titre, genre, f, vol, piece, quand, jeu, "", portee, var, pos=pos, **k)
def monte_ton(x, a, b, T): return vitesse(np.tile(x, (int(T * max(a, b) * FE / len(x)) + 2, 1)), courbe(T, (0, a), (T, b))[:, 0])
def tics(y, t0, T, n, g=0, st0=-4, st1=6, noms=("F_Converter_UI_Hit_0",)):
    """n voyants qui s'allument l'un après l'autre, de plus en plus aigus"""
    for i in range(n): pose(y, pt(S(noms[0], i % 5), g - 3 + 3 * i / n, st0 + (st1 - st0) * i / n, 0, .5, .001, .2, cale="debut"), t0 + T * i / n, 0, (-.35, .35)[i % 2])
TITRE_TRAIN = "Locomotive Mk2"

# ================================================================ Locomotive Mk2
def lo_ralenti(T=24):
    y = fd("F_HyperTube_EngineV3Loop", T, 0, -5, 0, (1.5, 6)) + fd("Train_Rework_Engine_Idle", T, -5, 3, 0, (2, 5), [("h", 90)]) + fd("_F_HadronColliderRings_01Loop", T, -7, -2)
    return y + fd("F_PowerPole_Hum_Downmixed", T, -8, 0, 0, (2, 4), [("h", 70)])
def lo_propulsion(T=24):
    y = fd("Train_Rework_Engine_PitchableLoop_Mono", T, -3, 5, 0, (1, 6)) + fd("F_HyperTube_EngineV3Loop", T, 0, 2, 0, (1, 5)) + fd("B_Generator_Coal_TurbineLoop", T, -4, 3, 0, (1, 4))
    y += fd("F_APB_MainLaser_Producing_Loop", T, -9, 2, 0, (2, 3), [("h", 180)]); return y * pales(T, 9, .10)
def lo_air(T=20): return fd("Vehicle_Train_WindForce", T, 0, 2, 0, (2, 4), [("h", 130)]) + fd("F_HyperTube_TurbineWind", T, -1, 3, 0, (3, 5)) + fd("_F_TempHyperTube_TubeTravelSpeedWindHigh", T, -3, 0, 0, (3, 3), [("h", 200)])
def lo_regen(T=20):
    y = fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", T, 0, 4, 0, (1.5, 3)) + fd("_F_PowerStorage_Discharge", T, -3, 2, 0, (3, 3)) + fd("Water_Pump_Rework_TurbineStartUpLoop", T, -4, 5, 4, (1, 4))
    return y + fd("Vehicle_Train_Brake_Squeal_Loop", T, -14, -5, 0, (4, 2)) + fd("F_Portal_Electricity_Bursts_Loop", T, -11, 2, 0, (4, 2), [("h", 900)])
def lo_tension(T=5.2):
    y = vide(T); pose(y, pt("F_Portal_NoPower_Activate", 0, 1, 0, None, .002, .8, cale="debut"), 0); pose(y, pt("F_Converter_Power_On", -3, 2, .2, 4.6, .2, 1.8), .1); tics(y, .05, 2.0, 12, -5)
    pose(y, pt("_F_FrackingDebris_ValveBurst02", -9, 4, 0, 1.4, .004, .8), 1.5); pose(y, pt("B_Pump_Oil_Mechanism_Air_Up", -5, 1, 0, 1.8, .05, .8), .3)
    pose(y, lo_ralenti(12)[:ech(T)] * courbe(T, (0, 0), (.6, .1), (2.4, 1), (3.2, 1), (T, 0)) * db(1), 0); return y
def lo_coupure(T=4.6):
    y = vide(T); pose(y, pt("F_Portal_NoPower_Deactivate", 0, 1, 0, None, .002, .8, cale="debut"), 0); pose(y, ralentit(lo_ralenti(12), T, 1.6, .8), 0, 2)
    pose(y, pt("Train_Rework_BrakeSteam_001", -5, -4, 0, None, .004, .8), 1.3, 0, .3); pose(y, pt("Train_Rework_BrakeSteam_002", -7, -5, 0, None, .004, .8), 1.7, 0, -.3); contact_ = contact(-4, 2); pose(y, contact_, 2.05); return y * FIN(T, 1.2)
def lo_depart(T=6.5):
    """0 à 1,15 s : l'épine se charge ; 0,15 à 0,94 : vapeur, les blocs sortent ; 1,25 à 1,6 : éclat, les aimants accrochent ; puis la poussée"""
    y = vide(T); tics(y, .02, 1.12, 12, -4, -2, 9)
    r = monte_ton(fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", 8, 0, 2) + fd("_F_PowerStorage_IdleLoop", 8, -2, 3), .45, 1.5, 1.35); pose(y, r * courbe(1.35, (0, .05), (1.2, 1), (1.35, .1)), 0, 2)
    for i, t in enumerate((.15, .28, .41, .55, .68, .80)):
        pose(y, pt("Train_Rework_BrakeSteam_00%d" % (i % 5), -7, -2 - i % 3, 0, None, .003, .5), t, 0, (-.6, .6)[i % 2]); pose(y, pt(S("F_APB_Idle_Producing_Piston_Extend_", i), -8, 3, 0, 1.1, .004, .4), t, 0, (-.5, .5)[i % 2])
    pose(y, pt("APB_Laser_PlayerImpact_Launch_02", 1, -4, 0, 2.4, .001, 1.2, cale="debut"), 1.24); pose(y, pt("F_Hyper_Tube_Enter", 1, -3), 1.24)
    for i in range(3): pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (i + 1), -5 - i, 2), 1.24 + .13 * i, 0, (-.5, .5, 0)[i])
    p = monte_ton(lo_propulsion(12), .5, .82, 5.2); pose(y, p * courbe(5.2, (0, 0), (.5, 1), (2.4, 1), (5.2, 0)), 1.25, 1); pose(y, pt("Train_Rework_StartGroan_02", -7, 3, 0, 4.6, .4, 1.8), 1.5)
    pose(y, pt(S("F_Portal_Idle_OS_Whoosh_", 3), -3, -4, 0, None, .1, .8), 1.2); return y * FIN(T, 1.4)
def lo_arret(T=5.4):
    y = vide(T)                                                                 # la caisse rebondit sur ses aimants (ressort, 0,8 battement/s), puis tout se relâche
    pose(y, pt("Train_Rework_Engine_BrakePiston", 0, 2, 0, 2.2, .004, .6, cale="debut"), 0); pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Small_03_m", -9, 2, 0, 2.2, .1, .8), .15)
    for i, (t, g, k) in enumerate(((.10, 0, 0), (.32, -3, 3), (1.15, -5, 4), (2.3, -9, 1))): pose(y, pt("Train_Rework_BrakeSteam_00%d" % k, g - 2, -3 - i, 0, None, .003, .7), t, 0, (-.5, .5, .2, -.2)[i])
    pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", -6, 0, 0, .8, cale="debut"), .62); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", -11, 1, 0, .8, cale="debut"), 1.24)
    pose(y, ralentit(lo_propulsion(12), 4.6, 2.0, 1.1), 0, -4); return y * FIN(T, 1.4)
def lo_volets(k):
    y = vide(2.6); st = [0, 1.5, -1.5][k]
    for i in range(3):
        pose(y, pt(S("F_Converter_Downmix_Producing_HatchHydraulic_0", k + i), -1 - i, 3 + st, 0, 1.2, .003, .5, cale="debut"), .035 * i, 0, (-.5, .5, 0)[i])
        pose(y, pt(S("Assembler_Rework_Arm_01_CagePlacer_", k + i), -3 - i, 1 + st, 0, .8, .001, .4, cale="debut"), .20 + .035 * i, 0, (.4, -.4, 0)[i])
    w = fd("_F_TempHyperTube_TubeTravelSpeedWindHigh", 6, 0, -1, k) [:ech(2.5)]; pose(y, w * courbe(2.5, (0, 0), (.22, .1), (.40, 1), (1.1, .55), (2.5, 0)), 0, 1); pose(y, pt("F_Hyper_Tube_InsideTubeHit0%d" % (k + 1), 0, -2), .22); return y
def lo_volets_ferme(k):
    y = vide(1.6)
    for i in range(3): pose(y, pt(S("F_Converter_Downmix_Producing_Pistons_Retract_0", k + i), -1 - i, 3, 0, 1.2, .004, .4, cale="debut"), .04 * i, 0, (-.5, .5, 0)[i])
    for i in range(3): pose(y, pt(S("Assembler_Rework_Arm_01_CagePlacer_", 3 + k + i), -4 - i, 0, 0, .7, .001, .35, cale="debut"), .52 + .03 * i, 0, (.4, -.4, 0)[i])
    return y
def lo_ailerons(T=2.0):
    y = vide(T)                                                                 # nez : 0 à 1 s ; arrière : 0,25 à 1,25 s
    for t, g, p, n in ((0, 0, .5, 1), (.25, -2, -.5, 2)): pose(y, pt("F_QuantumEncoder_Scanning_ArmRL_0%d" % n, g, 3, 0, 1.0, .02, .3), t, 0, p); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", g - 3, 3, 0, .5, cale="debut"), t + .98, 0, p)
    return y
def lo_passage(k):
    y = vide(3.4); n = "Train_Rework_Passby_0%d" % (k + 2)                       # au plus près à 0,5 s
    pose(y, coupe(lit(n, 3), .3 * k, 3.4 + .3 * k, .05, .8) * courbe(3.4, (0, .15), (.38, .7), (.5, 1), (.75, .6), (3.4, 0))[:len(coupe(lit(n, 3), .3 * k, 3.4 + .3 * k))], 0)
    pose(y, bosse(pt(S("F_Portal_Idle_OS_Whoosh_", [0, 3, 6][k]), 2, -1 - k, 0, None, .05, .6, cale=.5), .5, .28), 0); w = fd("Vehicle_Train_WindForce", 8, 1, 4, k)[:ech(3.2)]; pose(y, w * courbe(3.2, (0, .05), (.45, 1), (.9, .5), (3.2, 0)), 0)
    pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 1), -8, 3), .46); return y
def lo_detail(k):
    y = vide(1.9)
    if k == 0: pose(y, contact(-2, 3), 0); pose(y, pt("_F_AlienOverclocking_OneShot_Air_02", -4, 2, 0, 1.5, .05, .7), .12)
    elif k == 1: pose(y, pt("Train_Rework_Engine_PistonsInIdle", 0, 4, .2, 1.8, .05, .5), 0)
    elif k == 2: pose(y, pt("_F_AlienOverclocking_OneShot_Spark_03", -3, 1), 0); pose(y, pt(S("F_Portal_Idle_OS_Morph_", 2), -4, 3, 0, 1.6, .02, .7), .05)
    else: pose(y, pt("Train_Rework_BrakeSteam_004", -3, 2, 0, 1.4, .02, .6), 0); pose(y, contact(-8, 5), .3)
    return y
LOCO = [
 t_("Aimants au repos", "boucle", lo_ralenti, -25, "Les bogies et l'épine dorsale", "Sous tension ; plus discret quand le train roule", "Hypertube (moteur), locomotive du jeu (ralenti), accélérateur", (0, 0, 220), 70),
 t_("Propulsion", "boucle", lo_propulsion, -15, "Les 6 turbines de flanc et les tubes accélérateurs", "En roulant : la hauteur suit la vitesse (0 à 240 km/h), la force suit la traction", "Locomotive du jeu (moteur), hypertube, turbine à charbon, amplificateur (laser)", (-300, 0, 350), 280, suit="lanceur"),
 t_("Air à grande vitesse", "boucle", lo_air, -18, "Le nez et la verrière", "À partir de 45 km/h, plein à 235 ; plus fort aérofreins sortis", "Trains du jeu (vent), hypertube (vitesse)", (350, 0, 520), 220, suit="lanceur"),
 t_("Freinage magnétique", "boucle", lo_regen, -18, "Les patins au-dessus du rail", "Pendant un freinage : le son descend avec la vitesse", "Stockage d'énergie (décharge), pompe à eau (turbine), trains du jeu (crissement)", (0, 0, 80), 180, suit="lanceur"),
 t_("Mise sous tension", "evenement", lo_tension, -17, "La caisse se soulève, l'épine s'allume de l'arrière vers l'avant (2 s)", "Quand le courant arrive", "Portail, convertisseur, pompe à pétrole (air)", (0, 0, 450), 120),
 t_("Coupure", "evenement", lo_coupure, -19, "L'épine se vide, la caisse redescend", "Quand le courant est coupé", "Portail, locomotive du jeu (vapeur)", (0, 0, 450), 120),
 t_("Charge et départ", "evenement", lo_depart, -13, "Épine dorsale, 6 blocs moteurs qui sortent, arcs des tubes accélérateurs", "Au départ après un arrêt : charge 1,2 s, décharge, poussée", "Locomotive du jeu (vapeur, départ), amplificateur (pistons, tir), stockage d'énergie", (-200, 0, 350), 260),
 t_("Arrêt", "evenement", lo_arret, -17, "La caisse rebondit sur ses aimants, les freins se relâchent", "Quand le train s'immobilise", "Locomotive du jeu (piston de frein, vapeur)", (0, 0, 220), 180),
 t_("Aérofreins ouverts", "mouvement", lo_volets, -16, "Les 6 volets du toit", "Quand ils s'ouvrent : de plus en plus fort avec la vitesse", "Convertisseur (trappe), fabricant (cage), hypertube (vent)", (100, 0, 640), 170, 3),
 t_("Aérofreins fermés", "mouvement", lo_volets_ferme, -21, "Les 6 volets du toit", "Quand ils se referment", "Convertisseur (pistons), fabricant (cage)", (100, 0, 640), 110, 2),
 t_("Ailerons", "mouvement", lo_ailerons, -23, "2 ailerons du nez, 2 dérives arrière", "Sortent au-dessus de 120 km/h, rentrent sous 95", "Encodeur quantique (bras), amplificateur (vérin)", (0, 0, 480), 90),
 t_("Passage", "evenement", lo_passage, -12, "Tout le train", "Quand il passe près de nous à grande vitesse", "Trains du jeu (passage), portail (souffle)", (0, 0, 350), 130, 3),
 t_("Petits bruits à l'arrêt", "detail", lo_detail, -28, "Relais, valves, pistons", "Au hasard à l'arrêt, toutes les 6 à 15 s", "Locomotive du jeu (pistons), overclock", (-420, 0, 380), 45, 4)]

# ================================================================ Gare et quais Mk2
def qu_volants(T=24): return fd("B_Generator_Coal_TurbineLoop", T, 0, -6, 0, (2, 5)) + fd("_F_HadronColliderRings_02Loop", T, -3, -4) + fd("_F_PowerStorage_IdleLoop", T, -5, -2) + bat(T, .5, [pt(S("B_Pump_Oil_Mechanism_Whoosh_0", k), -4, -3, .2, 2.2, .4, .8) for k in range(4)], 0, 0, 2, 5)
def qu_decharge(k):
    y = vide(1.6); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 1), 0, -1), 0); pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (k + 1), -4, 0), .03); pose(y, contact(-7, -2), .1); return y
def qu_accroche(T=4.0):
    y = vide(T)                                                                 # le wagon est là : les colliers se chargent, les volants prennent leur vitesse
    verrou(y, .02, 0, -4, 0); tics(y, .1, .9, 8, -6, -6, 3); pose(y, pt("Manufacturer_Rework_Ambience_Engine_Startup", -2, -1, 0, 3.8, .1, 1.4), .15); return y * FIN(T, 1.2)
def qu_lache(T=3.4):
    y = vide(T); verrou(y, .05, -2, -5, 3); pose(y, pt("Train_Rework_BrakeSteam_003", -4, -5, 0, None, .004, .8), .18); pose(y, ralentit(qu_volants(12), T, 1.5, .7), 0, -2); return y * FIN(T, 1.2)
QUAI = lambda x: [
 t_("Volants d'inertie", "boucle", qu_volants, -20, "Les 2 volants à cardan du portique", "Pendant un chargement ou un déchargement", "Turbine à charbon, accélérateur (anneaux), pompe à pétrole (souffle)", (0, x, 2100), 110),
 t_("Colliers chargés", "demarrage", qu_accroche, -19, "Bobines autour des poutres du portique", "Quand la grue se met en route", "Fabricant (démarrage, cage)", (0, x, 1300), 100),
 t_("Fin de transfert", "arret", qu_lache, -20, "Bobines et volants", "Quand la grue a fini", "Fabricant (cage), locomotive du jeu (vapeur)", (0, x, 1300), 100),
 t_("Arc dans les colliers", "detail", qu_decharge, -24, "Les bobines du portique", "Au hasard pendant le transfert, toutes les 2 à 5 s", "Stockage d'énergie (éclairs)", (0, x, 1500), 70, 4, quoi=hasard(2, 5))]
def ga_cardan(T=30): return fd("_F_HadronColliderRings_02Loop", T, 0, -7, 0, (2, 7)) + fd("F_HyperTube_EngineV3Loop", T, -4, -8) + fd("F_Portal_IdleLoop_Medium_M", T, -2, -2) + bat(T, .35, [pt(S("F_Portal_Idle_OS_Whoosh_", k), -5, -7, 0, None, .4, 1) for k in (0, 2, 4)], .2, 0, 2, 7)
GARE = [
 t_("Grand cardan du toit", "boucle", ga_cardan, -21, "Les 3 anneaux du régulateur, sur le toit", "Dès que la gare a du courant", "Accélérateur (anneaux), hypertube, portail", (0, 0, 2300), 130),
 t_("Arc du régulateur", "detail", qu_decharge, -26, "Bobines des 4 montants", "Au hasard, toutes les 6 à 14 s", "Stockage d'énergie (éclairs)", (0, 0, 1500), 80, 4, quoi=hasard(6, 14))]

# ================================================================ Phase 6 : l'Arche (joués à la caméra : elle est à 23 km d'altitude)
loin = lambda x, c=2600: eq(x, ("b", c))                                        # l'air mange les aigus
def ar_chantier(T=30): return loin(fd("F_PA_Sequence_AttachPropulsion", T, 0, -3, 2, (3, 6)) + fd("_F_BlenderFinal_BlenderRotorLoopV02", T, -5, -7) + fd("F_AlienOverclocking_BaseLayer_Large_Spectral_ST", T, -4, -4))
def ar_segment(k):
    y = vide(3.2); pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 0, [-3, -5, -2, -6][k], 0, 2.6, .002, 1.4, cale="debut"), .02); pose(y, pt(S("F_AlienOverclocking_OS_MetalGroan_Large_", 2 * k), -6, -3, 0, 3, .1, 1.4), .1)
    verrou(y, .0, -5, -8, k); return loin(y)
def ar_soudure(k):
    y = vide(1.5); pose(y, pt("Assembler_Weld_0%d" % (k + 1), 0, -3, 0, 1.4, .01, .4), 0); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 1), -7, -4), .1 * k); return loin(y, 3500)
def ar_pylone(k):
    y = vide(4.6); pose(y, pt(["F_PA_Sequence_Ship_ExtendParts", "F_PA_Sequence_ReleaseArms_FastenCargo"][k], 0, -2, 1.2, 5.6, .3, 1.6), 0); pose(y, pt("F_APB_Idle_Producing_PistonCylindert_Long", -5, -8, 0, 4, .2, 1.2), .2); return loin(y)
def ar_propulseur(T=7):
    y = vide(T); verrou(y, .02, 2, -9, 1); pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 2, -7, 0, 3, .002, 1.6, cale="debut"), .02)
    pose(y, pt("R_OilRefinery_Furnace_Ignition", 1, -7, 0, 5, .05, 2), .9); pose(y, fd("_F_AerialResource_DroneLoops_BlastOffDroneTransportLoop", 10, 0, -8)[:ech(5.6)] * courbe(5.6, (0, 0), (.8, 1), (2.5, .8), (5.6, 0)), 1.0); return loin(y)
def ar_antenne(k):
    y = vide(3.4); pose(y, pt(S("F_APB_Laser_Arms_Beefy_0", k), 0, -4, 0, 3, .05, 1), 0); pose(y, pt("F_QuantumEncoder_Scanning_ArmRL_0%d" % (k + 1), -5, -4, 0, 2.4, .05, .8), .4); verrou(y, 2.2, -6, -5, k); return loin(y, 3500)
def ar_coeur(T=12):
    """8 s d'énergie qui monte, puis l'Arche s'éveille"""
    y = vide(T); r = monte_ton(fd("F_Portal_Heatup_ShepardLoop_V3", 16, 0) + fd("F_AlienOverclocking_BaseLayer_Large_Warbly_ST", 16, -2, -3), .55, 1.3, 8.2); pose(y, r * courbe(8.2, (0, .1), (7.6, 1), (8.2, .2)), 0)
    pose(y, pt("F_ProjectAssembly_Phase5_SendOff_V2", 2, -3, 0, 5, .002, 2.5, cale="debut"), 7.98); pose(y, pt("F_Portal_Heatup_End_IsTraversable", 0, -5, 0, None, .002, 1.5, cale="debut"), 8.0); return loin(y, 4000) * FIN(T, 2)
def ar_veille(T=40): return loin(fd("F_APB_Idle_Powered_MainLoop", T, 0, -5, 0, (2, 9)) + fd("_F_HadronColliderRings_02Loop", T, -3, -8, 0, (3, 11)) + fd("DarkEnergy_Low", T, -6, -3, 0, (3, 8)), 1800)
def ar_visee(T=24.5):
    """100 à 124 s : 6 antennes tournent vers le même point, chacune à son rythme, puis se verrouillent"""
    y = vide(T); m = fd("F_APB_Idle_Producing_CylinderMovement_Long", T, 0, -7, 0, (3, 5)) + fd("B_LoadingStation_Truck_Traverse_Forward", T, -5, -8, 0, (3, 4)); pose(y, m * courbe(T, (0, 0), (3, .5), (12, 1), (21, .5), (24, 0), (T, 0)), 0)
    for i in range(6): pose(y, pt(S("F_APB_Laser_Arms_Beefy_0", i % 3), -2, -5 - i % 3, 0, 3, .1, 1), 1.0 + 3.1 * i, 0, (-.6, .6, -.3, .3, -.5, .5)[i]); verrou(y, 22.6 + .22 * i, -5, -7, i)
    return loin(y)
def ar_porte(T=11):
    """117 à 126 s : 6 segments de la porte du quai glissent derrière leurs voisins"""
    y = vide(T); pose(y, pt("F_PA_Sequence_PropulsionCage_Retract_NewTiming_V2", 0, -1, 0, 10.8, .02, 2), 0); pose(y, pt("B_Doors_Big_Opening_Start02", 0, -8, 0, 3, .005, 1), .1); pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 1, -8, 0, 2, .002, 1.2, cale="debut"), 8.95); return loin(y)
def ar_anneaux(T=30): return loin(fd("_F_HadronCollider_HadronLoop", T, 0, -3) + fd("_F_HadronColliderRings_01Loop", T, -1, -5) + fd("F_PA_Sequence_RingSequence", T, -4, 0, 8, (3, 5)) + bat(T, .8, [pt(S("F_Portal_Idle_OS_Whoosh_", k), -4, -5, 0, None, .3, .8) for k in (0, 3, 6)], 0, 0, 2, 3), 3500)
def ar_charge(T=13.3):
    """165 à 178 s : la lumière monte vers la pointe des 6 antennes"""
    y = vide(T); pose(y, pt("F_APB_InitializeLaser_Stinger_V2", 0, -3, 0, None, .01, 2, cale=12.6), 0); r = monte_ton(fd("_F_PowerStorage_IdleLoop", 20, 0, -2) + fd("F_AlienOverclocking_BaseLayer_Medium_Buzzy_ST", 20, -2), .4, 1.7, 13.0); pose(y, r * courbe(13.0, (0, .05), (8, .45), (12.7, 1), (13.0, 0)), 0, 1)
    pose(y, fd("F_Portal_Electricity_Bursts_Loop", 16, -3, 0, 0, (4, 2), [("h", 400)])[:ech(T)] * courbe(T, (0, 0), (6, .15), (12.8, 1), (T, 0)), 0); return y
def ar_tir(k):
    y = vide(5); pose(y, pt(S("APB_Laser_PlayerImpact_Launch_0", 2 * k), 2, -6 - k, 0, 3.6, .001, 1.8, cale="debut"), 0); pose(y, pt("F_PA_Sequence_Ship_LaunchMissiles", 0, -2, 6.0, 10, .002, 2), 0); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 1), -2, -3), 0)
    pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 0, -4, 0, 2.5, .002, 1.4, cale="debut"), .06); return y
def ar_rayons(T=24): return fd("F_APB_MainLaser_Producing_Loop", T, 0, -3, 0, (2, 3)) + fd("F_APB_Laser_Idle_Producing_CloseRumble_Loop", T, -1, -3) + fd("F_Portal_Electricity_Bursts_Loop", T, -8, -3, 0, (4, 2)) * pales(T, 5, .2)
def ar_boule(T=15.5):
    """179 à 193,5 s : l'énergie s'amasse au point de tir (gonfle à 183, 189, 191), puis s'effondre d'un coup"""
    y = vide(T); r = monte_ton(fd("DarkEnergy_High", 24, 0) + fd("QuantumEnergy_Med", 24, -2, -2), .6, 1.6, 14.4); pose(y, r * courbe(14.4, (0, 0), (4, .3), (10, .6), (12, 1), (14.2, .5), (14.4, 0)), 0)
    pose(y, pt("F_PA_Sequence_Wormhole_PreExplosion_Equed", 1, 0, 0, None, .8, 1.2, cale=12.0), 0, 0); c = lit("F_Portal_Heatup_End_LostPower", -2)[::-1]; c = c[-ech(1.6):]; pose(y, c * db(-14 - sonie(c, True)) * courbe(len(c) / FE, (0, 0), (len(c) / FE, 1)), 14.4 - len(c) / FE); return y * FIN(T, .4)
def ar_ouverture(T=11):
    """191 à 200 s : la fente s'étire puis s'ouvre (grande ouverture à 198)"""
    y = vide(T); pose(y, pt("F_PA_Sequence_Wormhole_Open", 2, -1, 1.0, 11.8, .01, 2.5), .6); pose(y, pt("_F_FrackingDebris_NodeExplosion01", 0, -6, 0, 4, .002, 2, cale="debut"), .8)
    w = fd("F_HyperTube_TurbineWind", 14, 0, -4)[:ech(T)]; pose(y, w * courbe(T, (0, 0), (3, .3), (7, 1), (T, 0)), 0, 2); pose(y, pt("F_ProjectAssembly_Phase5_SendOff_V2", 1, -2, 0, 4.2, .002, 2.2, cale="debut"), 6.6); return y * FIN(T, 2)
def ar_faille(T=30): return fd("F_AlienOverclocking_BaseLayer_Large_Warbly_ST", T, 0, -3) + fd("F_PA_Sequence_Wormhole_Open", T, 0, -2, 12, (3, 5)) + fd("_F_TempHyperTube_TubeTravelAmbience", T, -3, -4) + fd("F_Portal_Electricity_Bursts_Loop", T, -10, -2, 0, (5, 2))
def ar_passage(T=9):
    """222,8 à 231,8 s : le vaisseau entre, éclair à 226,9 (4,1 s après le début)"""
    y = vide(T); pose(y, pt("F_PA_Sequence_Ship_EnterWormhole", -4, 0, 0, None, .3, 2, cale=4.1) * courbe(20, (0, .3), (4.1, 1), (6, .8), (9, .4), (20, .2))[:len(pt("F_PA_Sequence_Ship_EnterWormhole", -4, 0, 0, None, .3, 2, cale=4.1))], 0); pose(y, pt("F_ProjectAssembly_Phase5_SendOff_V2", 3, -1, 0, 4.9, .002, 2.5, cale="debut") * courbe(6, (0, 1), (1.2, .8), (4.9, .3), (6, .2))[:ech(4.9)], 4.05); pose(y, pt("_F_FrackingDebris_NodeExplosion03", 4, -4, 0, 4, .001, 2, cale="debut"), 4.05); pose(y, pt("F_Portal_ThirdPerson_Enter_02", 0, -7, 0, None, .05, 1.5, cale=4.05), 0); return y * FIN(T, 2)
def ar_onde(T=11.5):
    """229,7 s : la faille se referme ; 231,7 (2,0 s) : claquement et onde ; 233,2 (3,5 s) : l'onde secoue l'Arche, puis tout s'éteint"""
    y = vide(T); pose(y, pt("F_PA_Sequence_Wormhole_Close", 2, -1, 0, None, .05, 3, cale=2.0), 0); c = lit("F_QuantumEncoder_SpecialAnim_Impact", -4)[::-1]; c = c[-ech(1.9):]; pose(y, c * db(-20 - sonie(c, True)) * courbe(len(c) / FE, (0, 0), (len(c) / FE, 1)), 2.0 - len(c) / FE)
    pose(y, pt("F_PA_Sequence_Ship_LeavingDock_Comp", 0, -3, 0, 8, .001, 4, cale="debut") * courbe(8, (0, 1), (1, .7), (3, .35), (8, .1)), 2.0); pose(y, pt("_F_FrackingDebris_NodeExplosion02", 6, -5, 0, 5, .001, 2.5, cale="debut"), 2.0); pose(y, pt("APB_Laser_PlayerImpact_Launch_04", 5, -5, 0, 3, .001, 1.5, cale="debut"), 2.0)
    for i, n in enumerate((1, 5, 9, 3)): pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Large_%02d_m" % n, -7 - 2 * i, -2, 0, 5, .05, 2), 3.5 + .9 * i, 0, (-.5, .5, -.2, .3)[i])
    pose(y, pt("F_Hyper_Tube_InsideTubeHit03", -3, -7), 3.5); return y * FIN(T, 2.5)
def ar_extinction(k):
    y = vide(3.2); pose(y, pt("R_OilRefinery_Furnace_Stop", 0, -5 - k, 0, 3, .004, 1.4, cale="debut"), 0); pose(y, pt("F_Portal_NoPower_Deactivate", -5, -4 - k, 0, 2.6, .002, 1), .05); return loin(y)
def ar_vapeur(T=15):
    """221 à 236 s : les culasses des 6 antennes soufflent, bouffées toutes les 1,6 s, de moins en moins"""
    y = vide(T); r = np.random.default_rng(4)
    for i in range(16): t = .9 * i + .2 * r.random(); pose(y, pt(["B_OilRefinary_Rework_SteamLarge", "B_OilRefinary_Rework_SteamMedium02", "B_OilRefinary_Rework_SteamMedium03", "_F_FrackingDebris_ValveBurst02"][i % 4], -i * .7, -4 - i % 3, 0, 3, .08, 1.4, [("h", 110)]), t, 0, r.uniform(-.6, .6))
    return loin(y, 5000) * FIN(T, 3)
C0 = (0, 0, 0)
ARCHE = [
 t_("Chantier en orbite", "boucle", ar_chantier, -25, "Segments, treillis et propulseurs qui arrivent", "Pendant le montage", "Project Assembly (propulsion), mélangeur", C0, 900, suit="lanceur"),
 t_("Segment posé", "mouvement", ar_segment, -21, "Les 72 segments des 3 anneaux", "Un segment sur trois, quand il touche l'anneau", "Puits de pression (piston), fabricant (cage)", C0, 900, 4),
 t_("Soudure", "detail", ar_soudure, -28, "Étincelles aux joints", "Au hasard pendant le montage des anneaux", "Assembleur (soudure), stockage d'énergie", C0, 900, 4),
 t_("Pylône déployé", "mouvement", ar_pylone, -20, "Les 6 treillis", "Au début de chaque pylône", "Project Assembly (vaisseau), amplificateur (vérin)", C0, 900, 2),
 t_("Propulseur arrimé et allumé", "mouvement", ar_propulseur, -18, "Les 6 propulseurs", "Quand chacun est en place : verrou puis flamme verte", "Raffinerie (allumage), drones (décollage)", C0, 900),
 t_("Antenne déployée", "mouvement", ar_antenne, -21, "Les 6 antennes laser", "Au début de chaque antenne", "Amplificateur (bras du laser), encodeur quantique", C0, 900, 3),
 t_("Le cœur s'éveille", "evenement", ar_coeur, -14, "Lumières de toute l'Arche, anneaux qui se mettent à tourner", "À la livraison du cœur : 8 s de montée", "Portail (mise en chauffe), Project Assembly (envoi)", C0, 900),
 t_("Arche en veille", "boucle", ar_veille, -30, "Anneaux et propulseurs", "Structure complète, près de l'ascenseur ; très discret", "Amplificateur, accélérateur", C0, 900, suit="lanceur"),
 t_("Visée", "evenement", ar_visee, -20, "Les 6 antennes tournent vers le même point", "Lancement, 100 à 124 s", "Amplificateur (bras du laser)", C0, 900),
 t_("Porte du quai", "evenement", ar_porte, -17, "6 segments glissent derrière leurs voisins", "Lancement, 117 à 126 s", "Project Assembly (cage), grandes portes", C0, 900),
 t_("Anneaux", "boucle", ar_anneaux, -19, "Les 2 grands anneaux s'alignent et accélèrent", "Lancement, 150 à 250 s : la hauteur suit la vitesse", "Accélérateur, Project Assembly (anneaux)", C0, 900, suit="lanceur"),
 t_("Charge des antennes", "evenement", ar_charge, -15, "La lumière court de la base à la pointe", "Lancement, 165 à 178 s", "Amplificateur (mise en route du laser), stockage d'énergie", C0, 900),
 t_("Tir", "evenement", ar_tir, -14, "Les 6 antennes, l'une après l'autre (0,35 s)", "Lancement, à partir de 178 s", "Amplificateur (tir), Project Assembly (missiles)", C0, 900, 3),
 t_("Rayons", "boucle", ar_rayons, -18, "Les 6 rayons laser", "Lancement, 178 à 221 s", "Amplificateur (laser principal)", C0, 900, suit="lanceur"),
 t_("Boule d'énergie", "evenement", ar_boule, -15, "Au point où les rayons se croisent", "Lancement, 179 à 193,5 s", "Énergie noire, Project Assembly (avant l'ouverture)", C0, 900),
 t_("La faille s'ouvre", "evenement", ar_ouverture, -13, "La fente s'étire puis s'ouvre", "Lancement, 191 à 202 s", "Project Assembly (ouverture), explosion de puits", C0, 900),
 t_("Faille ouverte", "boucle", ar_faille, -18, "Bord, éclairs, débris aspirés", "Lancement, 194 à 231 s", "Overclock, Project Assembly, hypertube", C0, 900, suit="lanceur"),
 t_("Le vaisseau passe", "evenement", ar_passage, -12, "Le vaisseau entre, éclair en étoile", "Lancement, 222,8 à 231,8 s", "Project Assembly (entrée), portail", C0, 900),
 t_("Fermeture et onde de choc", "evenement", ar_onde, -11, "La faille claque, l'onde secoue les anneaux", "Lancement, 229,7 à 241 s", "Project Assembly (fermeture, départ), overclock (métal)", C0, 900),
 t_("Propulseur éteint", "mouvement", ar_extinction, -20, "Les 6 propulseurs, l'un après l'autre", "Lancement, 227 à 231,5 s", "Raffinerie (arrêt du four)", C0, 900, 3),
 t_("Vapeur des culasses", "evenement", ar_vapeur, -22, "La base des 6 antennes", "Lancement, 221 à 236 s", "Raffinerie (vapeur), puits (valve)", C0, 900)]

TRAIN = [("LocomotiveMk2", TITRE_TRAIN, LOCO), ("QuaiFretMk2", "Quai de fret Mk2", QUAI(0)), ("GareMk2", "Gare Mk2", GARE), ("Arche", "Phase 6 : l'Arche", ARCHE)]
MACHINES += TRAIN
_direct = {m[0] for m in TRAIN}
def gain_presence(nom): return 0.0 if nom in _direct else _M.gain_presence(nom)      # niveaux donnés tels quels
