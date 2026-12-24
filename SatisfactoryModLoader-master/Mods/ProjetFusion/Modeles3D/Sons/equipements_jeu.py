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
MACHINES += [("HoverMk2", "Hover pack Mk2", HOVER), ("Bouclier", "Bouclier électrique", BOUCLIER), ("PistoletLaser", "Pistolet laser", PISTOLET)]
import train_jeu as _T; _T._direct |= {"HoverMk2", "Bouclier", "PistoletLaser"}
