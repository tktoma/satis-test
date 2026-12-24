"""Équipements sur batterie (24/12) : hover Mk2, bouclier électrique, pistolet laser. Mêmes règles que les machines et le train : sons du jeu
coupés, transposés et superposés ; chacun vient d'une pièce visible et suit son mouvement (temps : PFHoverMk2.cpp, PFEquipment.cpp)."""
from train_jeu import *

O0 = (0, 0, 0)
# ================================================================ Hover Mk2 : quatre turbines carénées, couronnes, jets
def hv_turbines(T=20):
    y = fd("_F_AerialResource_DroneLoops_BlastOffDroneTransportLoop", T, -3, 3, 0, (1.5, 5), [("h", 120)]) + fd("Miner_Shared_Rework_Engine_Loop_Turbine_Whirr", T, -4, 5, 0, (1, 6))
    y += fd("F_HyperTube_EngineV3Loop", T, -4, 5, 0, (1, 5)) + fd("F_HyperTube_TurbineWind", T, -3, 4, 0, (2, 4)) + fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", T, -9, 5, 0, (1.5, 4))
    return y * pales(T, 13, .16)
def hv_demarre(T=2.6):
    """0 à 0,6 s : les nacelles se couchent (vérins) ; le régime monte ; les jets s'allument"""
    y = vide(T)
    for i in range(4): pose(y, pt(S("F_APB_Idle_Producing_Piston_ExtendSmall", i), -6, 4 + i % 2, 0, .9, .004, .3, cale="debut"), .03 * i, 0, (-.6, .6, -.4, .4)[i])
    m = monte_ton(hv_turbines(8), .35, 1.0, 1.4); pose(y, m * courbe(1.4, (0, .02), (.7, .7), (1.0, 1), (1.4, 0)), .05, 1)
    pose(y, pt("R_OilRefinery_Furnace_Ignition", -7, 7, 0, 1.0, .002, .7, cale="debut"), .34); pose(y, pt("F_Converter_Power_On", -9, 6, .2, 1.8, .05, .9), .1); pose(y, contact(-8, 5), .62)
    return y * FIN(T, .8)
def hv_arret(T=2.8):
    y = vide(T); pose(y, ralentit(hv_turbines(8), 2.2, 1.6, 1.1), 0, 0)
    for i in range(4): pose(y, pt(S("F_APB_Idle_Producing_Piston_Retract", i), -7, 3 + i % 2, 0, 1.1, .01, .4, cale="debut"), .22 + .04 * i, 0, (-.6, .6, -.4, .4)[i])
    pose(y, pt("Train_Rework_BrakeSteam_001", -12, 4, 0, 1.1, .01, .6), .35); pose(y, contact(-5, 3), 1.12); return y * FIN(T, .9)
def hv_pousse(k):
    """sprint : les volets se rabattent, les jets s'allongent"""
    y = vide(1.9); pose(y, pt("F_Hyper_Tube_Enter", -4, 4 + k, 0, 1.4, .001, .8), 0); pose(y, pt(S("F_Portal_Idle_OS_Whoosh_", 2 + 2 * k), -3, 2 + k, 0, None, .03, .6), 0)
    pose(y, pt(S("_F_AlienOverclocking_OneShot_Air_0", k), -5, 3, 0, 1.0, .002, .5), .02); pose(y, pt(S("F_Converter_Downmix_Producing_HatchHydraulic_0", k), -8, 5, 0, .8, .004, .3, cale="debut"), .03); return y

# ================================================================ Bouclier électrique : couronnes, bobines d'épaule, dôme
def bo_recharge(T=16):
    y = fd("_F_PowerStorage_Discharge", T, -3, 4, 0, (2, 4), [("h", 140)]) + fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", T, -2, 7, 0, (1.5, 3)) + fd("F_PowerPole_Hum_Downmixed", T, -5, 5, 0, (2, 4), [("h", 90)])
    y += fd("F_Portal_Electricity_Bursts_Loop", T, -9, 3, 0, (3, 2), [("h", 700)]) + fd("_F_HadronColliderRings_02Loop", T, -8, 5, 0, (2, 4)); return y * pales(T, 16, .22)      # 8 aimants, 2 tours/s
def bo_impact(k):
    """l'éclair au point d'impact, puis l'onde fait le tour du dôme en 0,7 s"""
    y = vide(1.5); pose(y, pt("APB_Laser_PlayerImpact_Launch_0%d" % (1 + k), -1, 2, 0, .9, .001, .5, cale="debut"), 0); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (1 + k), -2, 3, 0, 1.0, .001, .6), 0)
    pose(y, bosse(pt(S("F_Portal_Idle_OS_Electricity_0", k), -5, 3, 0, 1.1, .01, .4), .35, .25), .05, 0, (-.5, .5, .3, -.3)[k]); pose(y, pt(S("F_Portal_Idle_OS_Whoosh_", 1 + k), -8, 7, 0, .8, .02, .4), .04); return y
def bo_tombe(T=2.6):
    y = vide(T); pose(y, bo_impact(1), 0, 1); pose(y, pt(S("_F_HadronCollider_Explosions_LightningBolts", 2), -3, 0, 0, 1.6, .001, .9), .03)
    pose(y, pt("F_Portal_NoPower_Deactivate", 0, 4, 0, 2.2, .002, .9, cale="debut"), .06); pose(y, ralentit(bo_recharge(8), 1.9, 1.7, 1.3), .1, -1)
    for i in range(5): pose(y, pt(S("F_QuantumEncoder_Particles_RailSpark_0", i), -8 - i, 2 + i, 0, .5, .001, .2), .25 + .11 * i, 0, (-.6, .5, -.2, .6, -.4)[i])
    return y * FIN(T, .8)
def bo_plein(T=1.4):
    y = vide(T); pose(y, pt("F_Portal_HeatUp_End_UI_2", -2, 3, 0, 1.2, .003, .6, cale="debut"), 0); pose(y, pt(S("F_Converter_UI_Hit_0", 1), -4, 7, 0, .5, .001, .25, cale="debut"), .02); pose(y, pt(S("F_Portal_Idle_OS_UI_0", 3), -7, 4, 0, .9, .003, .4), .10)
    pose(y, pt("_F_PowerStorage_LightningBolts03", -14, 6, 0, .6, .001, .3), .05); return y

# ================================================================ Pistolet laser : barreau, couronne d'aimants, griffes
def pl_rayon(T=16):
    y = fd("F_APB_MainLaser_Producing_Loop", T, 0, 7, 0, (1, 4), [("h", 160)]) + fd("F_AlienOverclocking_BaseLayer_Medium_Buzzy_ST", T, -4, 5, 0, (1.5, 3), [("h", 150)]) + fd("_F_HadronColliderRings_01Loop", T, -7, 7)
    y += fd("F_Portal_Electricity_Bursts_Loop", T, -12, 5, 0, (3, 2), [("h", 900)]); return y * pales(T, 12.5, .18)                  # 3 aimants, 1 500°/s
def pl_allume(T=1.3):
    """les griffes s'ouvrent d'un coup (0,1 s), la couronne se lance, le rayon jaillit"""
    y = vide(T); pose(y, pt(S("F_Converter_Hatch_End_0", 1), -5, 7, 0, .4, .001, .2, cale="debut"), 0); pose(y, pt("APB_Laser_PlayerImpact_Launch_03", -1, 5, 0, .9, .001, .5, cale="debut"), .01)
    pose(y, pt("F_APB_InitializeLaser_Stinger_V2", -5, 7, 0, 1.2, .001, .7, cale="debut"), .0); r = monte_ton(pl_rayon(6), .5, 1.05, .8); pose(y, r * courbe(.8, (0, .1), (.15, 1), (.8, 0)), 0, -1); return y
def pl_eteint(T=1.5):
    y = vide(T); pose(y, ralentit(pl_rayon(6), 1.1, 1.8, 1.6), 0, 0); pose(y, pt(S("F_Converter_Hatch_End_0", 4), -6, 5, 0, .4, .001, .2, cale="debut"), .16); pose(y, pt(S("_F_AlienOverclocking_OneShot_Air_0", 3), -8, 4, 0, 1.1, .02, .6), .10)
    pose(y, pt("Train_Rework_BrakeSteam_003", -14, 5, 0, .9, .01, .5), .2); return y
def pl_fond(T=16):
    y = fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -4, 3, 0, (1.5, 3), [("h", 300)]) + fd("B_Smelter_Press_Steam_loop", T, -5, 3, 0, (2, 3)) + fd("F_Generator_Biomass_LavaFire_Downmixed", T, -2, 5, 0, (2, 3)); r = np.random.default_rng(5)
    for i, t in enumerate(np.arange(.2, T - .8, .31)): pose(y, pt(S("Assembler_Weld_0", i), -7 - 4 * r.random(), 2 + 3 * r.random(), 0, .6, .003, .25), t + .1 * r.random(), 0, r.uniform(-.4, .4))
    return y
def pl_vide(T=.7):
    y = vide(T); pose(y, pt("B_Doors_Lock", -3, 8, 0, .4, .001, .2, cale="debut"), 0); pose(y, pt(S("F_Converter_UI_Hit_0", 0), -8, -5, 0, .4, .001, .2, cale="debut"), .05); return y

HOVER = [
 t_("Turbines en vol", "boucle", hv_turbines, -24, "Les 4 turbines et leurs hélices", "En vol ; plus aigu et plus fort avec la vitesse", "Drones, foreuse (turbine), hypertube", O0, 45, suit="lanceur"),
 t_("Décollage", "demarrage", hv_demarre, -20, "Les nacelles se couchent, les jets s'allument", "Quand le vol commence", "Amplificateur (vérins), raffinerie (allumage)", O0, 45),
 t_("Fin du vol", "arret", hv_arret, -21, "Les nacelles se relèvent contre le dos", "Quand le vol s'arrête", "Amplificateur (vérins), train (vapeur)", O0, 45),
 t_("Poussée", "mouvement", hv_pousse, -20, "Les volets se rabattent, les jets s'allongent", "Au passage en sprint", "Hypertube, portail", O0, 45, 2)]
BOUCLIER = [
 t_("Recharge", "boucle", bo_recharge, -28, "Couronnes d'aimants, arc entre les bobines d'épaule", "Pendant la recharge ; la hauteur monte avec les points", "Stockage d'énergie, overclock", O0, 20, suit="lanceur"),
 t_("Impact", "evenement", bo_impact, -17, "Le dôme s'allume au point d'impact, l'onde en fait le tour", "À chaque coup absorbé", "Amplificateur (laser sur un joueur), stockage d'énergie", O0, 40, 4),
 t_("Bouclier tombé", "evenement", bo_tombe, -15, "Le dôme vire à l'orange et s'éteint", "Quand il ne reste plus de points", "Portail (coupure), accélérateur", O0, 50),
 t_("Bouclier plein", "evenement", bo_plein, -24, "Lumières du harnais au maximum", "Fin de la recharge", "Portail et convertisseur (écran)", O0, 15)]
PISTOLET = [
 t_("Rayon", "boucle", pl_rayon, -20, "Barreau, couronne d'aimants, rayon", "Tant que la détente est tenue", "Amplificateur (laser principal), accélérateur", O0, 70, suit="lanceur"),
 t_("Allumage", "demarrage", pl_allume, -16, "Les 3 griffes s'ouvrent, le rayon jaillit", "Au début du tir", "Amplificateur (laser), convertisseur (trappe)", O0, 70),
 t_("Extinction", "arret", pl_eteint, -21, "Les griffes se referment, la buse souffle", "À la fin du tir", "Amplificateur (laser), overclock (air)", O0, 50),
 t_("Matière qui fond", "boucle", pl_fond, -21, "Le point d'impact : étincelles, fumée", "Tant que le rayon touche quelque chose", "Assembleur (soudure), fonderie", O0, 60, suit="lanceur"),
 t_("Batterie vide", "evenement", pl_vide, -29, "Détente", "Détente sans énergie", "Portes, convertisseur", O0, 15)]
# ================================================================ Nobélisques (24/12) : cardans autour du cœur, pétales, griffes. L'explosion du jeu est jouée en plus par le C++.
def nt_ronron(T=12):
    y = fd("F_AlienOverclocking_BaseLayer_Small_Rumbly_ST", T, 0, 3, 0, (1.5, 3), [("h", 90)]) + fd("_F_HadronColliderRings_01Loop", T, -5, 8) + fd("F_Portal_IdleLoop_Close_Adds_S", T, -7, 4, 0, (2, 3), [("h", 200)])
    return y * pales(T, 4, .22)
def nt_colle(k):
    """les griffes accrochent, les pétales basculent, les anneaux s'emballent"""
    y = vide(1.6); pose(y, pt(S("F_Converter_Hatch_End_0", k), -1, 3, 0, .5, .001, .3, cale="debut"), 0); pose(y, pt(S("Assembler_Rework_Arm_01_CagePlacer_", k), -5, 6, 0, .6, .001, .3, cale="debut"), .02)
    for i in range(4): pose(y, pt(S("F_APB_Idle_Producing_Piston_ExtendSmall", i), -10, 9 + i, 0, .5, .002, .2, cale="debut"), .10 + .03 * i, 0, (-.4, .4, -.2, .2)[i])
    r = monte_ton(nt_ronron(6), .7, 1.6, 1.2); pose(y, r * courbe(1.2, (0, .05), (.5, .8), (1.2, 0)), .15, 2); return y
def nt_trou(T=2.6):
    """0 à 0,35 s : l'horizon s'ouvre ; puis l'aspiration monte jusqu'à 1,6 s, où tout se referme"""
    y = vide(T); pose(y, pt("F_Portal_NoPower_Activate", 0, -5, 0, 2.2, .002, .8, cale="debut"), 0); pose(y, pt(S("_F_HadronCollider_Explosions_LightningBolts", 3), -4, -4, 0, 1.4, .001, .7), .02)
    a = monte_ton(fd("_F_TempHyperTube_TubeTravelSpeedWindHigh", 8, 0, -4) + fd("F_HyperTube_TurbineWind", 8, -2, -6, 0, (2, 3)), .5, 1.9, 1.75); pose(y, a * courbe(1.75, (0, .05), (.4, .35), (1.55, 1), (1.62, 1), (1.75, 0)), 0, 3)
    b = monte_ton(fd("F_AlienOverclocking_BaseLayer_Large_Warbly_ST", 8, 0, -7) + fd("_F_HadronCollider_HadronLoop", 8, -3, -3), .7, 1.35, 1.75); pose(y, b * courbe(1.75, (0, 0), (.35, .8), (1.6, 1), (1.75, 0)), 0, 2)
    for i in range(6): pose(y, pt(S("F_Portal_Idle_OS_Electricity_0", i), -8, -2 + i, 0, .7, .005, .3), .3 + .2 * i, 0, (-.7, .7, -.4, .5, -.6, .3)[i])
    return y * FIN(T, .6)
def nt_ferme(T=3.4):
    """l'horizon s'effondre en 0,2 s, puis l'onde part"""
    y = vide(T); pose(y, (lambda x: x[::-1].copy())(pt("F_Portal_NoPower_Deactivate", -2, 3, 0, .5, .001, .1, cale="debut")), 0); pose(y, pt("_F_HadronCollider_Explosions_CollisionChamberPPV3", 0, -5, 0, 3.0, .001, 1.4, cale="debut"), .20)
    pose(y, pt("APB_Laser_PlayerImpact_Launch_02", -3, -9, 0, 1.8, .001, 1.0, cale="debut"), .20); pose(y, pt(S("F_Portal_Idle_OS_Whoosh_", 3), -2, -5, 0, None, .02, 1.0), .22); pose(y, pt("F_Hyper_Tube_Enter", -4, -6, 0, 1.6, .001, .9), .21)
    return y * FIN(T, 1.2)
def ne_ronron(T=12):
    y = fd("F_AlienOverclocking_BaseLayer_Medium_Buzzy_ST", T, 0, 5, 0, (1.5, 3), [("h", 150)]) + fd("F_PowerPole_Hum_Downmixed", T, -2, 9, 0, (2, 3)); r = np.random.default_rng(5); t = .1
    while t < T - .3: pose(y, pt(S("F_QuantumEncoder_Particles_RailSpark_0", int(r.integers(6))), -13 - 5 * r.random(), 11, 0, .12, .001, .06), t); t += r.exponential(.16) + .03       # crépitement de compteur
    return y
def ne_colle(k):
    y = nt_colle(k); pose(y, pt(S("F_Converter_UI_Hit_0", 1), -8, 9, 0, .4, .001, .2, cale="debut"), .55); pose(y, pt(S("F_Converter_UI_Hit_0", 1), -7, 12, 0, .4, .001, .2, cale="debut"), .75); return y
def ne_onde(T=4.2):
    """l'éclair, puis l'onde qui s'éloigne en 1,1 s et le souffle qui revient"""
    y = vide(T); pose(y, pt("_F_HadronCollider_Explosions_CollisionChamberEffectsPPV3", 0, -2, 0, 3.6, .001, 1.6, cale="debut"), 0); pose(y, pt("APB_Laser_PlayerImpact_Launch_01", 0, -3, 0, 1.6, .001, .9, cale="debut"), 0)
    for i in range(4): pose(y, pt(S("_F_HadronCollider_Explosions_LightningBolts", i), -4 - i, -2 + 2 * i, 0, 1.4, .001, .7), .04 + .16 * i, 0, (-.6, .6, -.3, .4)[i])
    w = monte_ton(fd("F_HyperTube_TurbineWind", 8, 0, 2) + fd("F_AlienOverclocking_BaseLayer_Large_Spectral_ST", 8, -1, 3), 1.7, .55, 3.2); pose(y, w * courbe(3.2, (0, .2), (.12, 1), (1.1, .6), (3.2, 0)), .02, 1)
    pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Large_02_m", -8, -6, 0, 3.2, .3, 1.4), .5); return y * FIN(T, 1.5)
def ne_reste(T=16):
    y = fd("F_AlienOverclocking_BaseLayer_Large_Spectral_ST", T, -2, 2, 0, (3, 4), [("h", 180)]) + fd("F_QuantumEncoder_Idle_LoopHigh", T, -9, -2, 0, (3, 4)); r = np.random.default_rng(9); t = .1
    while t < T - .3: pose(y, pt(S("F_QuantumEncoder_Particles_RailSpark_0", int(r.integers(6))), -9 - 7 * r.random(), 10, 0, .12, .001, .06), t, 0, r.uniform(-.7, .7)); t += r.exponential(.10) + .02
    return y
# ================================================================ Fuite de gaz : cheminée, plaques de croûte, jet (vrais sons de gaz et de geyser de la fracturation)
def fg_souffle(T=14):
    y = fd("Pipeline_Loop_Gas_02", T, -2, -2, 0, (2, 4)) + fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -6, -3, 0, (2, 4), [("h", 160)]); r = np.random.default_rng(3)
    for t in np.arange(.4, T - 1.6, 1.7): pose(y, pt(S("_F_FrackingDebris_NodeGasExplosion0", int(r.integers(6))), -17 - 4 * r.random(), 7, 0, .8, .02, .4), t + .8 * r.random(), 0, r.uniform(-.4, .4))      # bulles de vase
    return y
def fg_gronde(T=2.6):
    """2,2 s : le sol tremble, les plaques battent, de plus en plus fort"""
    y = vide(T); g = fd("F_APB_Laser_Idle_Producing_CloseRumble_Loop", 6, 0, -3) + fd("F_AlienOverclocking_BaseLayer_Medium_Rumbly_ST", 6, -3, -5); pose(y, g[:ech(2.4)] * courbe(2.4, (0, .05), (1.4, .5), (2.2, 1), (2.4, 0)), 0, 2)
    r = np.random.default_rng(11)
    for i in range(16): t = 2.1 * (i / 16) ** .7; pose(y, pt("B_Train_Cargo_Impact_Light0%d" % (1 + i % 4), -20 + 8 * t / 2.1, -4 + 3 * r.random(), 0, .35, .001, .2, cale="debut"), t, 0, r.uniform(-.5, .5))
    s = monte_ton(fd("_F_FrackingDebris_NodeGasLoopGeneral", 6, -2, 0), .6, 1.5, 2.2); pose(y, s * courbe(2.2, (0, 0), (2.2, 1)), 0, -2); return y * FIN(T, .25)
def fg_jet(k):
    T = 5.8; y = vide(T); pose(y, pt("_F_FrackingDebris_NodeGasExplosion0%d" % (1 + k), 0, -5, 0, None, .001, 1.2, cale="debut"), 0); pose(y, pt("_F_FrackingDebris_ValveBurst02", -3, -6, 0, 1.6, .002, .9), .01)
    j = fd("_F_FrackingDebris_NodeGasLoopGeneral", 8, 0, -2, k) + fd("B_Smelter_Press_Steam_loop", 8, -3, -4, 0, (2, 3)) + fd("Pipeline_Loop_Gas_03", 8, -3, 0); pose(y, monte_ton(j, 1.25, .85, 5.5) * courbe(5.5, (0, .3), (.12, 1), (3.5, .75), (4.8, .5), (5.5, 0)), .02, 2)
    for i in range(3): pose(y, pt("B_OilRefinary_Rework_Steam%s" % ("Large", "Medium", "Medium02")[i], -8, -3, 0, 1.6, .05, .8), .7 + 1.2 * i, 0, (-.5, .5, 0)[i])
    return y * FIN(T, .7)
def fg_retombe(k):
    y = vide(1.9)
    for i in range(5): pose(y, pt("B_Train_Cargo_Impact_Medium0%d" % (1 + (i + k) % 3), -5 - 2 * i, -3 - i % 3, 0, .7, .001, .4, cale="debut"), .06 * i + .02 * k, 0, (-.6, .5, -.2, .6, -.4)[i])
    pose(y, pt("B_Smelter_Press_Steam-Oneshot_0%d" % (1 + k), -9, -4, 0, 1.4, .01, .8), .1); return y
# ================================================================ Wagon Mk2 : volants de stabilisation, griffes, aérofreins, conteneur
def wa_roule(T=20):
    y = fd("F_HyperTube_EngineV3Loop", T, -1, 1, 0, (1.5, 4)) + fd("_F_HadronColliderRings_02Loop", T, -5, 0) + fd("Train_Rework_Engine_Idle", T, -8, 5, 0, (2, 4), [("h", 110)]) + fd("Vehicle_Train_WindForce", T, -4, 4, 0, (2, 4), [("h", 200)])
    return y * pales(T, 9, .14)
def wa_griffes(k, ferme=True):
    y = vide(1.5)
    for i in range(6):
        t = .05 * i; pose(y, pt(S("F_Converter_Downmix_Producing_%s_0" % ("Pistons_Retract" if ferme else "HatchHydraulic"), k + i), -5, 1 + i % 3, 0, .8, .003, .3, cale="debut"), t, 0, (-.6, .6)[i % 2])
        pose(y, pt(S("Assembler_Rework_Arm_01_CagePlacer_", k + i), -2 if ferme else -9, -2 + i % 2, 0, .7, .001, .35, cale="debut"), t + (.52 if ferme else .02), 0, (-.6, .6)[i % 2])
    if ferme: pose(y, pt("B_Doors_Lock", -4, -5, 0, .5, .001, .25, cale="debut"), .82)
    else: pose(y, pt("Train_Rework_BrakeSteam_002", -10, 1, 0, 1.0, .004, .5), .05)
    return y
def wa_pose(T=2.8):
    y = vide(T); pose(y, pt("B_Train_Cargo_Impact_Medium02", 0, -4, 0, 1.6, .001, .9, cale="debut"), 0); pose(y, pt("B_Train_Cargo_Impact_Light03", -5, -2, 0, .9, .001, .5, cale="debut"), .14); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", -4, -4, 0, .9, cale="debut"), .05)
    pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Small_03_m", -11, -1, 0, 2.0, .1, .9), .2); pose(y, contact(-6, 0), .32); tics(y, .35, .9, 12, -12); return y * FIN(T, .7)
def wa_passe(k):
    y = vide(1.6); pose(y, pt(S("F_Portal_Idle_OS_Whoosh_", 1 + k), 0, -3 - k, 0, None, .08, .7), 0); w = fd("Vehicle_Train_WindForce", 4, 0, 1, k)[:ech(1.4)]; pose(y, w * courbe(1.4, (0, 0), (.45, 1), (.7, .8), (1.4, 0)), 0, 1); return y

NOB_TROU = [
 t_("Cardans", "boucle", nt_ronron, -31, "Les 2 anneaux autour du cœur noir", "Tant que la bombe est dehors ; plus fort une fois collée", "Overclock, accélérateur, portail", O0, 14, suit="lanceur"),
 t_("Collée et armée", "evenement", nt_colle, -21, "Griffes, 4 pétales, anneaux qui s'emballent", "Quand elle touche quelque chose", "Convertisseur (trappe), amplificateur (vérins)", O0, 30, 3),
 t_("Ouverture du trou noir", "evenement", nt_trou, -13, "L'horizon et le disque d'accrétion", "À l'explosion : 1,6 s d'aspiration", "Portail, hypertube, accélérateur", O0, 130),
 t_("Fermeture", "evenement", nt_ferme, -12, "L'horizon s'effondre, l'onde part", "1,6 s après", "Accélérateur (collision), portail", O0, 160)]
NOB_NEUT = [
 t_("Barreaux", "boucle", ne_ronron, -32, "Les 7 barreaux bleus et leurs anneaux", "Tant que la bombe est dehors", "Overclock, encodeur quantique (étincelles)", O0, 14, suit="lanceur"),
 t_("Collée et armée", "evenement", ne_colle, -21, "Griffes, pétales, deux bips", "Quand elle touche quelque chose", "Convertisseur, amplificateur", O0, 30, 3),
 t_("Onde de neutrons", "evenement", ne_onde, -12, "Éclair bleu, sphère de 60 m en 1,1 s", "À l'explosion", "Accélérateur (chambre de collision)", O0, 220),
 t_("Zone radioactive", "boucle", ne_reste, -30, "Brume bleue au sol", "Pendant 3 minutes, de moins en moins fort", "Overclock, encodeur quantique", O0, 60, suit="lanceur")]
FUITE = [
 t_("Souffle", "boucle", fg_souffle, -30, "La cheminée sous les plaques", "En permanence", "Tuyaux de gaz, puits de fracturation", O0, 30, suit="lanceur"),
 t_("Le sol gronde", "evenement", fg_gronde, -20, "Les 5 plaques tremblent", "2 s avant le jet : il faut partir", "Amplificateur (grondement), puits de fracturation", O0, 45),
 t_("Jet de gaz", "evenement", fg_jet, -15, "Les plaques sautent, le jet monte à 9 m", "Pendant 5 s", "Puits de fracturation (jet de gaz), raffinerie", O0, 70, 3),
 t_("Plaques qui retombent", "evenement", fg_retombe, -24, "Les 5 plaques se referment", "À la fin du jet", "Wagon (chocs), fonderie (vapeur)", O0, 30, 3)]
WC = (0, 0, 200)
WAGON = [
 t_("Volants et sustentation", "boucle", wa_roule, -27, "Les 2 volants des flancs, les patins des bogies", "En roulant ; plus aigu avec la vitesse", "Hypertube, accélérateur, train", WC, 45, suit="lanceur"),
 t_("Griffes fermées", "mouvement", lambda k: wa_griffes(k, True), -20, "Les 6 griffes sur le conteneur", "En quittant le quai", "Convertisseur, assembleur, portes", WC, 45, 2),
 t_("Griffes ouvertes", "mouvement", lambda k: wa_griffes(k, False), -22, "Les 6 griffes lâchent le conteneur", "À l'arrêt à quai", "Convertisseur, train (vapeur)", WC, 45, 2),
 t_("Aérofreins sortis", "mouvement", lo_volets, -23, "Les 4 volets des têtes", "Au freinage", "Convertisseur, hypertube", (0, 0, 520), 60, 3),
 t_("Aérofreins rentrés", "mouvement", lo_volets_ferme, -26, "Les 4 volets des têtes", "Fin du freinage", "Convertisseur, assembleur", (0, 0, 520), 45, 3),
 t_("Conteneur posé", "evenement", wa_pose, -18, "Le conteneur touche le berceau, les lumières s'allument", "Quand la grue le dépose", "Train (chocs de wagon), amplificateur", (0, 0, 270), 70),
 t_("Passage", "evenement", wa_passe, -20, "La coque qui passe", "Quand le wagon passe devant le joueur", "Portail, train (vent)", (0, 0, 400), 60, 3)]
MACHINES += [("NobeliskTrouNoir", "Nobélisque à trou noir", NOB_TROU), ("NobeliskNeutrons", "Nobélisque à neutrons", NOB_NEUT), ("FuiteGaz", "Fuite de gaz du marais", FUITE), ("WagonMk2", "Wagon Mk2", WAGON)]
MACHINES += [("HoverMk2", "Hover pack Mk2", HOVER), ("Bouclier", "Bouclier électrique", BOUCLIER), ("PistoletLaser", "Pistolet laser", PISTOLET)]
import train_jeu as _T; _T._direct |= {"HoverMk2", "Bouclier", "PistoletLaser", "NobeliskTrouNoir", "NobeliskNeutrons", "FuiteGaz", "WagonMk2"}
