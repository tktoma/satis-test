"""Les 18 autres machines (23/12 après-midi, tktoma : « c'est nickel, fais la même chose pour les autres »). Mêmes règles que machines_jeu.py.
« quoi » = ce qui lance le son (page d'écoute et, plus tard, jeu) :
  hasard(a, b) toutes les a à b s en marche ; cycle(T, a) toutes les T s, première fois à a s ; cycle(T, a, True) : en jeu, T - a s avant la fin du vrai cycle ; piston(coups/s, phases, avance) quand la pièce est en bout
  de course ; lanceur(moment) = catapulte ; allumage(moment) = centrale ; seul = sur évènement (alarme, joueur, quench).
« suit » d'un fond : ce qui règle son volume et sa hauteur (vitesse d'un chariot, charge de la catapulte…)."""
from machines_jeu import *
import re
def S(debut, k=0):
    """k-ième variante du jeu dont le nom commence par debut"""
    L = sorted(n for n in NOMS if n.startswith(debut)); assert L, debut; return L[k % len(L)]
def fd(nom, T, n=0, st=0, a=0, v=(2.5, 6), e=(), g=None):
    """couche de fond ramenée au même volume perçu, puis n dB ; v = respiration (dB, période)"""
    x = boucle(nom, T, st, a); x = eq(x, *e) if e else x; return x * db(n - 18 - sonie(x)) * vie(T, v[0], v[1], g if g is not None else sum(map(ord, nom)) % 997)
def pt(nom, n=0, st=0, a=0, b=None, fe=.004, fs=.25, e=(), cale=None):
    """son ponctuel ramené au même volume perçu, puis n dB ; cale="debut" coupe avant l'attaque, cale=t met son plus fort à t s"""
    x = lit(nom, st)
    if cale is not None:
        m = np.convolve(np.abs(x).mean(1), np.ones(960) / 960, "same"); p = int(np.argmax(m))
        if cale == "debut": a += max(0, (np.nonzero(m > m[p] * .2)[0][0] - 700) / FE)
        else: a = p / FE - cale; x = np.concatenate([np.zeros((ech(-a), 2)), x]) if a < 0 else x; a = max(0, a)
        if b is not None: b += a if cale == "debut" else 0
    x = coupe(x, a, b, fe, fs); x = eq(x, *e) if e else x; return x * db(n - 18 - sonie(x, True))
def bosse(x, t, l): return x * np.exp(-.5 * ((np.arange(len(x)) / FE - t) / l) ** 2)[:, None]
def bat(T, hz, sons, phase=0.0, n=0, alea=2, graine=0, pan=.3):
    """coups réguliers dans un fond : hz par seconde, sons tirés à tour de rôle, sans couture"""
    y = vide(T); r = np.random.default_rng(graine); N = int(round(T * hz))
    for i in range(N): pose(y, sons[i % len(sons)], ((i + phase) / hz) % T, n - alea * r.random(), r.uniform(-pan, pan), True)
    return y
def lance(fond, T, d=0.0, p=1.3):
    """un fond qui prend sa vitesse comme les hélices"""
    s = monte(T, d); return vitesse(fond, V(s)) * (s ** p)[:, None]
def ralentit(fond, T, p=1.4, k=.35): s = np.exp(-k * temps(T)); return vitesse(fond, V(s)) * (s ** p)[:, None]
FIN = lambda T, d=2.0: courbe(T, (0, 1), (T - d, 1), (T, 0))
hasard = lambda a, b: dict(type="hasard", a=a, b=b); cycle = lambda T, a, vrai=False: dict(type="cycle", T=T, a=a, avant=round(T - a, 2) if vrai else -1); seul = lambda t="": dict(type="seul", t=t)
piston = lambda f, ph, av=0.0: dict(type="piston", f=f, ph=ph, av=av); lanceur = lambda m: dict(type="lanceur", m=m); allumage = lambda m: dict(type="allumage", m=m)
def s_(titre, genre, f, vol, piece, quand, jeu, montre, portee, var=None, **k):
    d = dict(titre=titre, genre=genre, f=f, vol=vol, piece=piece, quand=quand, jeu=jeu, montre=montre, portee=portee, **k)
    if var: d["var"] = var
    return d
contact = lambda n=0, st=0: pt("_F_Packager_InGameActivate01", n, -1 + st, 0, 1.6)
def verrou(y, t, n=0, st=-3, k=0):
    for i in range(3): pose(y, pt(S("Assembler_Rework_Arm_01_CagePlacer_", k + i), n - 2 * i, st, 0, .75, cale="debut", fs=.45), t + .035 * i, 0, (-.4, .4, 0)[i])

# ---------------------------------------------------------------- Centrale à fusion : tore, 16 bobines, vague de lumière 0,35 tour/s, vapeur d'hélium
def cf_plasma(T=40):
    y = fd("F_Portal_IdleLoop_Close_Adds_S", T, 0) + fd("_F_HadronColliderRings_02Loop", T, -2, -1) + fd("QuantumEnergy_High", T, -9, 0, 0, (3, 4), [("h", 250)]); return y * pales(T, .35, .22)
def cf_pompes(T=40): return fd("Water_Pump_Rework_TurbineStartUpLoop", T, 0, -2, 4) + fd("Pipeline_Loop_Water_V2_2", T, -7, -3) + fd("_F_PowerStorage_IdleLoop", T, -3, -1) + fd("_F_Pipe_Rattle_Rework_Loop", T, -8, 0, 0, (4, 5))
def cf_montee(T=30): return fd(S("F_Portal_Heatup_ShepardLoop_V"), T, 0) + fd("F_PowerPole_Hum_Downmixed", T, -4, 0, 0, (2, 4), [("h", 60)]) + fd("F_Portal_Electricity_Bursts_Loop", T, -12, 0, 0, (4, 3), [("h", 700)])
def cf_prend(T=8):
    y = vide(T); pose(y, pt("F_QuantumEncoder_SpecialAnim_Impact", 3, -2, cale="debut"), 0); pose(y, pt("F_Portal_Heatup_End_IsTraversable", 2, -2, 0, None, .002, 1, cale="debut"), .02)
    pose(y, pt("F_Converter_Power_On", -4, -1, .3, 7, .5, 2.5), .2); p = cf_plasma(20)[:ech(T)]; pose(y, p * db(-1) * courbe(T, (0, 0), (.4, 1)), 0)
    for i, t in enumerate((.03, .3, .8)): pose(y, pt("_F_HadronCollider_Explosions_LightningBolts0%d" % (i + 1), -3 - 3 * i, -3), t, 0, (-.5, .5, 0)[i])
    return y * FIN(T, 2.5)
def cf_vague(k):
    y = vide(2.4); pose(y, bosse(pt(S("F_Portal_Idle_OS_Whoosh_", [0, 2, 4, 6][k]), 0, -5 - k, 0, None, .05, .4, cale=.95), .95, .4), 0, 0, (-.2, .2, .1, -.1)[k])
    pose(y, bosse(pt(S("F_Converter_Idle_Breathe_Out_", k), -2, -2, 0, None, .05, .4, cale=.95), .95, .45), 0); return coupe(y, 0, 2.4, .05, .4)
def cf_bobine(k):
    y = vide(2); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 0, [-4, -5, -3][k], 0, .55, cale="debut"), .01); pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (k + 1), -8, -3), 0)
    pose(y, pt(S("F_Portal_Idle_OS_Morph_", k), -7, -3, 0, 1.8, .02, .9), .05); return y
def cf_vapeur(k):
    y = vide(3.4); n = ["B_OilRefinary_Rework_SteamLarge", "B_OilRefinary_Rework_SteamMedium02", "B_OilRefinary_Rework_SteamMedium03", "_F_Packager_InGameSteamVent"][k]
    pose(y, pt(n, 0, [2, -2, -3, 3][k], 0, 3.2, .06, 1, [("h", 150)]), 0); pose(y, pt("_F_AlienOverclocking_OneShot_Air_0%d" % (k + 1), -9, -6, 0, 2.6, .1, 1.2), .05); return y
def cf_arret(T=9):
    y = vide(T); pose(y, pt("F_GeneratorNuclear_Engine_ShutDown", -2, -1, 0, 8.6, .004, 3), 0); pose(y, pt("F_Portal_NoPower_Deactivate", 0, -2, 0, None, .002, .8), 0)
    pose(y, ralentit(cf_plasma(20), T, 1.6, .5), 0, 3); return y * FIN(T, 3)
def cf_quench(T=8):
    y = vide(T); pose(y, pt("F_Portal_Heatup_End_LostPower", 3, -2, 0, None, .002, 1.5, cale="debut"), 0); pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 1, -1, 0, None, .002, 2, cale="debut"), .03)
    pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Large_01_m", -1, -3, 0, 7, .3, 2), .35); pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Large_05_m", -5, -1, 0, 5, .3, 2), 1.4)
    pose(y, pt("B_OilRefinary_Rework_SteamLarge", 0, -1, 0, 5, .02, 2.5), .55); pose(y, pt("_F_FrackingDebris_ValveBurst01", -2, 0, 0, 4, .005, 1.5), .5)                # l'hélium des aimants se vaporise
    for i in range(4): pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (i + 1), -4 - i, -2), .02 + .3 * i, 0, (-1) ** i * .5)
    return y * FIN(T, 2)
CEN = [
 s_("Plasma dans le tore", "boucle", cf_plasma, -23, "Le tore et ses 16 bobines", "Pendant la production ; le volume ondule avec la vague de lumière (0,35 tour/s)", "Portail (fond), accélérateur (anneaux)", "tore", 200),
 s_("Pompes et hélium", "boucle", cf_pompes, -27, "Usine cryogénique, échangeur, poste électrique", "Dès que les aimants sont sous tension", "Extracteur d’eau, pipelines, stockage d’énergie", "pompes", 80),
 s_("Montée de l’allumage", "boucle", cf_montee, -24, "Le tore avant le plasma", "Pendant les 60 s d’allumage ; le son grimpe avec la progression", "Portail (mise en chauffe)", "tore", 200, suit="allumage"),
 s_("Une bobine s’allume", "demarrage", cf_bobine, -26, "Lumières des bobines et des hublots", "Allumage : à chaque lumière qui s’allume (22 en 60 s)", "Amplificateur d’énergie extraterrestre (cylindres), portail", "tore", 100, 3, quoi=allumage("lumiere")),
 s_("Le plasma prend", "demarrage", cf_prend, -18, "Le tore", "À la fin de l’allumage", "Encodeur quantique (impact), portail, convertisseur", "tore", 250, quoi=allumage("prend")),
 s_("La vague passe", "mouvement", cf_vague, -29, "Vague de lumière autour du tore", "À chaque tour (2,9 s), quand elle passe devant", "Portail (souffles), convertisseur", "tore", 80, 4, quoi=cycle(1 / .35, 1)),
 s_("Extinction du plasma", "arret", cf_arret, -20, "Le tore", "À l’arrêt : le plasma retombe, les pompes ralentissent", "Centrale nucléaire (arrêt), portail", "tore", 200),
 s_("Quench : surchauffe", "evenement", cf_quench, -17, "Un aimant qui lâche", "À 150 °C plasma allumé : choc, métal qui se tord, hélium qui s’échappe", "Portail (perte de courant), extracteur de puits, grincements d’overclock", "tore", 250, quoi=seul("150 °C")),
 s_("Vapeur d’hélium", "detail", cf_vapeur, -28, "Soupapes des 3 réservoirs d’hélium", "Au hasard, toutes les 5 à 14 s en marche", "Raffinerie, conditionneur (vapeur)", "helium", 50, 4, quoi=hasard(5, 14))]

# ---------------------------------------------------------------- Catapulte orbitale : tube de 44 m, 13 anneaux de voyants, iris, capsule
def co_tension(T=40): return fd("_F_PowerStorage_IdleLoop", T, 0, -3) + fd("F_HyperTube_TurbineClothesWindLoop", T, -3, -4, 0, (5, 6)) + fd("F_AlienOverclocking_BaseLayer_Large_Spectral_ST", T, -4, -1) + fd("F_PowerPole_Hum_Downmixed", T, -7, 0, 0, (2, 5), [("h", 60)])
def co_charge(T=30): return fd("_F_HadronCollider_HadronLoop", T, 0) + fd("F_Portal_Electricity_Bursts_Loop", T, -7, -1, 0, (4, 2.5), [("h", 500)]) + fd("_F_PowerStorage_Discharge", T, -2, 0, 0, (3, 4)) + fd("B_OilRefinary_Rework_SteamLarge", T, -14, 0, 0, (4, 3), [("h", 400)])
def co_verrou(T=3.2):
    y = vide(T); pose(y, pt("_F_PowerStorage_Animation_Closing", -2, -1, .1, 1.1, .05, .3), 0); pose(y, pt("B_LoadingStation_Truck_Arm_Pickup_Box", -3, -3, 0, 1.2, .02, .3), 0)
    pose(y, pt("B_LoadingStation_Truck_Door_Close", 2, -4, cale="debut"), .95); verrou(y, 1.0, 0, -5); pose(y, pt("B_Smelter_Press_Steam-Oneshot_01", -5, -3), 1.25); verrou(y, 1.6, -4, -2, 2); return y
def co_anneau(k):
    y = vide(1.3); pose(y, pt(S("F_HyperTube_EnterTubeV"), 1, [-5, -3, -4, -6][k], cale="debut", fs=.1), 0); pose(y, pt(S("F_Hyper_Tube_InsideTubeHit", k), 0, -3, 0, .9, cale="debut"), 0)
    pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (k + 1), -7, -2), 0); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", -3, -6 + k, 0, .55, cale="debut"), .01); return y
def _lames(y, d, n, st, inv=False):
    """12 lames qui glissent pendant d secondes puis butent"""
    pose(y, pt("_F_PowerStorage_Animation_%s" % ("Closing" if inv else "Opening"), n, st, .1, d + .2, .04, .3), 0); pose(y, pt("F_APB_Idle_Producing_Movement_Arms_Var2_01", n - 3, st + 3, .5, .5 + d, .05, .3), 0)
    r = np.random.default_rng(int(d * 10))
    for i in range(12): pose(y, pt("B_TrainTrack_0%d" % (1 + i % 5), n - 9, 3, 0, .3, cale="debut", fs=.15), d * (i + .5) / 12 + .03 * r.random(), 0, r.uniform(-.6, .6))
def co_ouvre(T=2.2): y = vide(T); _lames(y, 1.1, 0, 2); verrou(y, 1.12, 0, -1); return y
def co_ferme(T=4.2): y = vide(T); _lames(y, 3.0, 0, -2, True); verrou(y, 3.0, 2, -4); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 0, -5, 0, .55, cale="debut"), 3.0); return y
def co_tir(T=9):
    y = vide(T); pose(y, pt("_F_Launchpad_LaunchExtremeV1" if "_F_Launchpad_LaunchExtremeV1" in NOMS else S("_F_Launchpad_LaunchExtremeV"), 2, -8, cale="debut", fs=1), 0)            # le lanceur d'hypertube du jeu, en géant
    pose(y, pt("F_Portal_ThirdPerson_Exit_01", 2, -5, 0, None, .002, 1.2, cale="debut"), 0); pose(y, pt(S("F_ProjectAssembly_Phase5_SendOff_V"), 0, -2, 0, 8.5, .02, 4), .05)
    pose(y, pt("_F_AlienOverclocking_OneShot_Exhaust_01", -1, -2, 0, 8, .02, 4, cale="debut"), .1); pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Large_10_m", -7, -4, 0, 6, .4, 2), .7)       # la tour encaisse
    for i in range(5): pose(y, pt("_F_HadronCollider_Explosions_LightningBolts0%d" % (i + 1), -4 - i, -3), .02 + .12 * i ** 1.4, 0, (-1) ** i * .5)
    return y * FIN(T, 3)
def co_para(T=20): return fd("_F_TempHyperTube_TubeTravelSpeedWindHigh", T, 0, -1, 0, (4, 4)) + fd("F_HyperTube_TurbineClothesWindLoop", T, 0, 1, 0, (5, 2.5)) + fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -9, 0, 0, (4, 3))
def co_repose(T=5):
    y = vide(T); pose(y, pt("_F_FrackingDebris_PistonImpact01", 2, 1, 0, None, .002, 1.5, cale="debut"), 0); pose(y, pt("B_LoadingStation_Truck_Drop_Box_Impact", 1, -3, cale="debut"), .02); pose(y, pt("F_AlienOverclocking_OS_MetalGroan_Medium_10_m", -8, -2, 0, 3, .2, 1.5), .25)
    pose(y, pt("F_HyperTube_TurbineWind", -4, -3, 0, 3.4, .5, 1.5), .9); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 0, -6, 0, .55, cale="debut"), 3.6); return y
CAT = [
 s_("Pas de tir sous tension", "boucle", co_tension, -27, "La tour, les transformateurs et les isolateurs", "Dès que la catapulte marche ; le vent passe dans la charpente", "Stockage d’énergie, hyper tube (vent), poteau électrique", "tour", 150),
 s_("Bobines en charge", "boucle", co_charge, -21, "Isolateurs, vapeur au pied, tube", "Pendant la montée de la capsule ; le son grimpe avec sa vitesse", "Accélérateur, stockage d’énergie, portail", "isolateurs+pied", 250, suit="lanceur"),
 s_("Capsule verrouillée", "demarrage", co_verrou, -22, "La capsule au fond du tube", "Au début de chaque cycle", "Gare de camions (bras et portes), assembleuse", "pied", 80, quoi=lanceur("debut")),
 s_("La capsule passe un anneau", "mouvement", co_anneau, -22, "Les 13 anneaux de voyants du tube", "À chaque anneau, de plus en plus vite", "Hyper tube (entrée et chocs dans le tube)", "capsule", 150, 4, quoi=lanceur("anneau")),
 s_("L’iris s’ouvre", "mouvement", co_ouvre, -23, "Les 12 lames en haut du tube", "Juste avant la sortie de la capsule", "Stockage d’énergie (ouverture), amplificateur", "iris", 150, quoi=lanceur("ouvre")),
 s_("Tir", "mouvement", co_tir, -14, "La capsule qui sort du tube", "Quand elle quitte la bouche", "Lanceur du jeu en géant, portail, ascenseur orbital", "iris+tour", 350, quoi=lanceur("tir")),
 s_("L’iris se referme", "mouvement", co_ferme, -24, "Les 12 lames en haut du tube", "Après le tir, pendant 3 s", "Stockage d’énergie (fermeture), amplificateur", "iris", 150, quoi=lanceur("ferme")),
 s_("Descente en parachute", "boucle", co_para, -26, "La capsule et sa toile", "Missions : pendant le retour, de 300 m jusqu’à la bouche", "Hyper tube (vent dans les vêtements)", "capsule", 150, suit="parachute"),
 s_("La capsule se pose", "arret", co_repose, -20, "La capsule dans la bouche du tube", "Missions : elle touche, puis redescend au fond", "Extracteur de puits (piston), gare de camions", "iris", 150, quoi=lanceur("pose"))]

# ---------------------------------------------------------------- Chambre d'irradiation : carrousel, pompe à tritium 1,1 coup/s, barres 0,35, paniers, ventilateurs
def ci_air(T=40): return fd("Foundry_ExhaustLoop", T, 0, -1, 0, (2, 7), [("b", 1500)]) + fd("F_HyperTube_TurbineWind", T, -4, 2) * pales(T, 12, .4) + fd("F_HyperTube_EngineV3Loop", T, -5, 1) * pales(T, 10.5, .35) + fd("F_QuantumEncoder_Idle_LoopLow", T, -2)
def ci_pompe(T=40):
    c = [pt(S("F_APB_Idle_Producing_Piston_ExtendSmall_", k), 0, 2 + k % 2, 0, .4, cale="debut", fs=.2) for k in range(4)]; s = [pt(S("B_Smelter_Press_Steam-Oneshot_", k), 0, 1, 0, .3, fs=.2) for k in range(4)]
    return bat(T, 2.2, c, 0, -1, 2, 5) + bat(T, 2.2, s, .45, -11, 3, 6) + fd("_F_PipePumpMk2_Engine", T, -7, 1) + fd("Pipeline_Loop_Gas_02", T, -10, 0)
def ci_demarre(T=7):
    y = vide(T); pose(y, contact(2, -2), 0); pose(y, pt("F_Converter_Power_On", -2, 1, .3, 6, .3, 3), .1); pose(y, lance(ci_air(20), T, .3), 0, 1); pose(y, lance(ci_pompe(20), T, .8), 0, -3); return y * FIN(T, 2)
def ci_arret(T=8): y = vide(T); pose(y, pt("_F_Packager_InGameDeActivate01", 1, -3), 0); pose(y, ralentit(ci_air(20), T), 0, 1); pose(y, ralentit(ci_pompe(20), T, 2.4), 0, -3); return y * FIN(T, 2.5)
def ci_barre(k):
    y = vide(2); pose(y, bosse(pt("F_APB_Idle_Producing_Movement_Arms_Var2_0%d" % (1 + k % 2), -3, 4 + k, .4, 1.6, .1, .4), .4, .35), 0)
    pose(y, pt("_F_Packager_ResidueSplashLiquid0%d" % (k + 1), 0, -2 - k), .5); pose(y, pt("B_Pump_Oil_Liquid_Bubbles_02", -9, 2, .4 * k, .4 * k + 1.1, .1, .6), .6); return y
def ci_panier(k):
    y = vide(1.6); pose(y, pt("B_TrainTrack_0%d" % (k + 1), 0, 2, 0, .6, cale="debut"), 0); pose(y, pt("B_TrainTrack_0%d" % (k + 2), -3, 3, 0, .6, cale="debut"), .16)
    pose(y, pt("B_Pump_Oil_Mechanism_Screech_0%d" % (k + 1), -10, 5, .4, 1.6, .2, .5), .1); return y
def ci_radio(k):
    y = vide(2.2); r = np.random.default_rng(60 + k); t = 0                                                            # portique de contrôle : clics serrés quand un fût passe
    while t < 2.0:
        d = 6 + 34 * np.exp(-.5 * ((t - 1) / .38) ** 2); t += r.exponential(1 / d)
        if t < 2.1: pose(y, pt("_F_Launchpad_Tilt0%dOrganic" % r.integers(1, 4), -4 * r.random(), 5, 0, .12, .001, .05), t, 0, r.uniform(-.2, .2))
    return y
def ci_fut(k):
    y = vide(2.8); pose(y, pt("SFX_ConveyorBelt_Loop_M", -4, 1, .5 * k, .5 * k + 1.5, .2, .3), 0); pose(y, pt("B_LoadingStation_Truck_Drop_Box_Impact", 1, [1, 2, 0][k], cale="debut"), 1.4); pose(y, pt("F_GeneratorNuclear_Loader_Add_Rod", -4, -2 + k), 1.45); return y
CHA = [
 s_("Ventilation des filtres", "boucle", ci_air, -26, "Ventilateurs de la galerie, filtres et cheminée", "Pendant la production", "Fonderie (échappement), hyper tube, encodeur quantique", "ventilation", 80),
 s_("Pompe à tritium", "boucle", ci_pompe, -28, "Les 2 pistons de la pompe, derrière la vitrine", "Pendant la production, 1,1 coup par seconde et par piston", "Amplificateur (petits pistons), pompe de pipeline", "pompe", 40),
 s_("Mise en route", "demarrage", ci_demarre, -22, "Ventilateurs, puis la pompe", "Au démarrage", "Conditionneur, convertisseur", "ventilation+pompe", 80),
 s_("Barre dans la piscine", "mouvement", ci_barre, -28, "Les 2 barres qui plongent dans l’eau lumineuse", "À chaque descente (1 toutes les 1,4 s)", "Conditionneur (éclaboussures), amplificateur (bras)", "piscine", 40, 4, quoi=piston(.35, [0, .5], .5)),
 s_("Un panier passe", "mouvement", ci_panier, -31, "Convoyeur suspendu, 12 chariots", "Toutes les 4,2 s, au passage d’un chariot", "Rails de train, pompe à pétrole (grincement)", "galerie", 40, 4, quoi=cycle(1 / (.02 * 12), 2)),
 s_("Un fût de déchets sort", "mouvement", ci_fut, -26, "Convoyeur à rouleaux et trappe de sortie", "À la fin de chaque cycle", "Convoyeur, gare de camions, centrale nucléaire", "sortie", 50, 3, quoi=cycle(12, 9, True)),
 s_("Arrêt", "arret", ci_arret, -23, "Pompe, puis ventilateurs", "La pompe s’arrête avant, les pales finissent sur leur élan", "Conditionneur, fonderie", "ventilation+pompe", 80),
 s_("Contrôle de radioactivité", "detail", ci_radio, -30, "Le portique au-dessus des fûts", "Quand un fût passe dessous, juste avant la sortie", "Clics du lanceur du jeu, plus aigus", "sortie", 30, 4, quoi=cycle(12, 6.8, True))]

# ---------------------------------------------------------------- Cheminée de dégazage : torchère de 24 m
def ch_flamme(T=30): return fd("B_Pump_Oil_GasFire_Small", T, 0, -6, 0, (5, 2.5)) + fd("F_Generator_Biomass_LavaFire_Downmixed", T, -2, -3, 0, (4, 3)) + fd("B_Generator_Coal_Furnace", T, -4, -2, 0, (3, 5))
def ch_gaz(T=30): return fd("Pipeline_Loop_Gas_01", T, -2, -1) + fd("Foundry_ExhaustLoop", T, 0, -4) + fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -5, -2, 0, (3, 4)) + fd("_F_TempHyperTube_TubeTravelAmbience", T, -3, -3)
def ch_allume(T=5.5):
    y = vide(T); pose(y, pt("B_Smelter_Press_Steam_Intro", -8, -3, 0, .9, .1, .3), 0)
    for i, t in enumerate((.12, .3, .46, .6)): pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (i + 1), -4, 0, 0, .2, .001, .1), t, 0, (-1) ** i * .3)
    pose(y, pt("R_OilRefinery_Furnace_Ignition", 3, -3, 0, None, .002, 1.5, cale="debut"), .75); pose(y, pt("_F_FrackingDebris_NodeGasExplosion01", 0, -4, 0, None, .002, 1, cale="debut"), .76)
    pose(y, ch_flamme(12)[:ech(T - .75)] * courbe(T - .75, (0, 0), (.1, 1.5), (1.5, 1)), .75, 2); return y * FIN(T, 2)
def ch_eteint(T=6):
    y = vide(T); pose(y, pt("R_OilRefinery_Furnace_Stop", 0, -5, cale="debut"), 0); pose(y, ch_flamme(12)[:ech(3)] * np.exp(-1.7 * temps(3))[:, None], 0, 3); pose(y, pt("_F_Packager_InGameSteamVent", -4, -2, 0, 4, .1, 2), .3)
    k = lit("B_Smelter_Offline_Exhaust-ticks", -2)[:ech(5.2)]; pose(y, k * db(-28 - sonie(k, True)) * courbe(len(k) / FE, (0, 0), (1, 1), (5.2, .3)), .7); return y * FIN(T, 1.5)
def ch_bouffee(k):
    y = vide(3.2); pose(y, bosse(pt("_F_FrackingDebris_NodeGasExplosion0%d" % (k + 1), 0, -5 - k % 2, 0, None, .08, 1, cale=.5), .6, .6), 0); f = fd("B_Pump_Oil_GasFire_Small", 5, 0, -5 + k)[:ech(3.2)]; pose(y, bosse(f, .8, .55), 0, 6); return coupe(y, 0, 3.2, .1, 1)
CHE = [
 s_("La flamme", "boucle", ch_flamme, -22, "La flamme en haut de la torchère", "Tant qu’elle relâche du gaz", "Pompe à pétrole (petite flamme, en géant), générateurs", "flamme", 150),
 s_("Gaz dans le fût", "boucle", ch_gaz, -28, "Le fût, la ligne de vapeur et le ballon", "Tant qu’elle relâche du gaz", "Pipelines de gaz, fonderie, hyper tube", "fut", 60),
 s_("Allumage", "demarrage", ch_allume, -18, "Brûleurs pilotes, puis la flamme", "Le gaz arrive, les étincelles claquent, la flamme prend à 0,75 s", "Raffinerie (allumage du four), extracteur de puits", "flamme", 150),
 s_("Extinction", "arret", ch_eteint, -23, "La flamme et la tête de torchère", "La flamme meurt, la vapeur souffle, le métal craque", "Raffinerie (arrêt du four), fonderie", "flamme", 120),
 s_("Bouffée de flamme", "detail", ch_bouffee, -24, "La flamme", "Au hasard, toutes les 4 à 12 s", "Extracteur de puits (poche de gaz), pompe à pétrole", "flamme", 120, 4, quoi=hasard(4, 12))]

# ---------------------------------------------------------------- Collecteur de gaz : ventilateur 0,8 tour/s à 9 pales, 8 pistons à 1,5 coup/s
def cg_air(T=40): return fd("_F_TempHyperTube_TubeTravelAmbience", T, 0, -2) + fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -4, -1, 0, (4, 5)) + fd("Pipeline_Loop_Gas_03", T, -5, -1)
def cg_helice(T=40): return (fd("F_HyperTube_TurbineWind", T, 0, -3) + fd("F_HyperTube_TurbineClothesWindLoop", T, -3, -3)) * pales(T, .8 * 9, .65) + fd("Foundry_ProducingLoop", T, -7, -2)
def cg_comp(T=40):
    c = [pt(S("F_APB_Idle_Producing_Piston_ExtendSmall_", k), 0, 1 + k % 3, 0, .3, cale="debut", fs=.18) for k in range(5)]
    return bat(T, 6, c, 0, -4, 3, 8, .6) + bat(T, 1.5, [c[0], c[2]], 0, -1, 1, 9) + fd("B_Pump_Oil_Pump_Engine", T, -3, 1) + fd("_F_PipePumpRemake_PipePump_Producing_Engine", T, -5, 0)
def cg_demarre(T=7): y = vide(T); pose(y, contact(1), 0); pose(y, pt("B_Smelter_StartUp", 0, 0, 0, 2.2, .01, .8), .1); pose(y, lance(cg_comp(20), T, .2), 0, 1); pose(y, lance(cg_helice(20), T, .4, 1.6), 0, 1); pose(y, lance(cg_air(20), T, .8, 1.8), 0, -1); return y * FIN(T, 2)
def cg_arret(T=9): y = vide(T); pose(y, pt("_F_Packager_InGameDeActivate01", 0, -2), 0); pose(y, ralentit(cg_comp(20), T, 2), 0, 1); pose(y, ralentit(cg_helice(20), T), 0, 2); pose(y, pt("_F_Packager_InGameSteamVent", -6, 0, 0, 5, .3, 2), 1.2); return y * FIN(T, 2.5)
def cg_soupape(k):
    y = vide(2.4); pose(y, pt(S("B_Smelter_Shared_Press_Mixdown_", k), 0, -4 - k % 3, 0, None, .003, .5), 0); pose(y, pt("_F_AlienOverclocking_OneShot_Air_0%d" % (k + 1), -5, -5, 0, 2.2, .01, .9), .05); pose(y, pt("Assembler_Rework_Arm_01_CagePlacer_0%d" % (k + 1), -5, 3, 0, .5, cale="debut"), .75 + .1 * k); return y
COL = [
 s_("Air aspiré", "boucle", cg_air, -26, "La cheminée d’aspiration et ses filtres", "Pendant la production", "Hyper tube (intérieur), pipelines de gaz", "filtres", 80),
 s_("Grand ventilateur", "boucle", cg_helice, -25, "L’hélice sous le chapeau", "Pendant la production ; on entend les 9 pales passer (7 par seconde)", "Turbine de l’hyper tube, fonderie", "helice", 80),
 s_("Compresseurs à pistons", "boucle", cg_comp, -26, "Les 8 pistons autour de la cheminée", "Pendant la production, 1,5 coup par seconde et par piston", "Amplificateur (petits pistons), pompe à pétrole, pompe de pipeline", "pistons", 60),
 s_("Démarrage", "demarrage", cg_demarre, -21, "Compresseurs, puis le ventilateur", "Au démarrage", "Conditionneur, fonderie", "pistons+helice", 80),
 s_("Arrêt", "arret", cg_arret, -22, "Compresseurs, puis le ventilateur", "Les pistons s’arrêtent, l’hélice finit sur son élan, la pression tombe", "Conditionneur (arrêt et vapeur)", "pistons+helice", 80),
 s_("Soupape", "detail", cg_soupape, -26, "Réservoirs-tampons", "Au hasard, toutes les 5 à 13 s en marche", "Fonderie (presse), overclock (air)", "reservoirs", 50, 4, quoi=hasard(5, 13))]

# ---------------------------------------------------------------- Électrolyseur : redresseur (2 arcs), 2 empilements, cuve d'eau tournante 0,25 tour/s à 6 nervures
def el_courant(T=40): return fd("F_PowerPole_Hum_Downmixed", T, 0, 0, 0, (1.5, 5), [("h", 60), (200, 6, .5)]) + fd("F_AlienOverclocking_BaseLayer_Medium_Buzzy_ST", T, 0, 0) + fd("F_Portal_Electricity_Bursts_Loop", T, -8, 0, 0, (4, 2.5), [("h", 800)])
def el_bulles(T=40): return fd("B_Pump_Oil_Liquid_Bubbles_02", T, 0, 5, 0, (3, 4)) + fd("B_Pump_Oil_Liquid_Bubbles_03" if "B_Pump_Oil_Liquid_Bubbles_03" in NOMS else S("B_Pump_Oil_Liquid_Bubbles_"), T, -2, 8, 0, (3, 3)) + fd("_F_FrackingDebris_NodeWaterLoopImPure", T, -9, 1, 0, (3, 5)) + fd("_F_BlenderFinal_BlenderResidue", T, -4)
def el_cuve(T=40): return (fd("Pipeline_Loop_Water_V2_1", T, 0, -4) + fd("Water_Pump_Rework_WaterEffectsLoop", T, -4, -4)) * pales(T, 1.5, .55, 1.5) + fd("Miner_Shared_Rework_Engine_Loop_LowRattle", T, -3, 1) + fd("_F_BlenderFinal_BlenderRotorLoopV1" if "_F_BlenderFinal_BlenderRotorLoopV1" in NOMS else S("_F_BlenderFinal_BlenderRotorLoopV"), T, -7, -2)
def el_demarre(T=7):
    y = vide(T); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 1, 0, 0, .55, cale="debut"), 0); pose(y, contact(0), 0); c = el_courant(20); s = np.clip(temps(T) / 1.2, .02, 1); pose(y, vitesse(c, .6 + .4 * s) * s[:, None], .05, 2)
    pose(y, lance(el_cuve(20), T, .5), 0); pose(y, el_bulles(20)[:ech(T)] * courbe(T, (0, 0), (1.2, 0), (4.5, 1)), 0); return y * FIN(T, 2)
def el_arret(T=8):
    y = vide(T); pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 0, -2, 0, .55, cale="debut"), 0); pose(y, el_courant(20)[:ech(.5)] * courbe(.5, (0, 1), (.06, .4), (.5, 0)), 0, 1); pose(y, ralentit(el_cuve(20), T), 0, 2); pose(y, el_bulles(20)[:ech(T)] * np.exp(-.7 * temps(T))[:, None], 0); return y * FIN(T, 2.5)
def el_bulle(k):
    y = vide(2.2); pose(y, pt("_F_Packager_ResidueSplashLiquid0%d" % (k + 1), 0, -6 - k, cale="debut", fs=.4), .25); pose(y, pt(S("B_Pump_Oil_Liquid_Bubbles_"), -2, -4 + k, .5 * k, .5 * k + 1.8, .15, .8), 0); return y
def el_arc(k): y = vide(1.4); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 3), 0, [1, 2, 0, 3][k]), 0); pose(y, pt(S("F_Portal_Idle_OS_Electricity_", k + 2), -5, 1, 0, 1.2, .01, .5, [("h", 500)]), .02); return y
ELE = [
 s_("Redresseur", "boucle", el_courant, -27, "Transformateur, barres de courant et leurs 2 arcs", "Pendant la production", "Poteau électrique, overclock, portail", "redresseur", 50),
 s_("Bulles dans les cellules", "boucle", el_bulles, -26, "Les 2 empilements et les séparateurs", "Pendant la production", "Pompe à pétrole (bulles, plus fines), extracteur de puits, mixeur", "cellules", 60),
 s_("Cuve d’eau qui tourne", "boucle", el_cuve, -26, "La grande cuve couchée", "Pendant la production ; l’eau bascule à chaque nervure (1,5 fois par seconde)", "Pipelines d’eau, mixeur, foreuse (moteur)", "cuve", 60),
 s_("Démarrage", "demarrage", el_demarre, -21, "Contacteur, cuve, puis les bulles", "Le courant arrive d’abord, l’eau bouillonne ensuite", "Amplificateur, conditionneur", "redresseur+cuve", 80),
 s_("Arrêt", "arret", el_arret, -22, "Contacteur, cuve, bulles", "Le courant se coupe net, la cuve ralentit, les bulles s’éteignent", "Amplificateur, pipelines", "redresseur+cuve", 80),
 s_("Grosse bulle", "detail", el_bulle, -28, "Séparateurs gaz-liquide", "Au hasard, toutes les 3 à 9 s en marche", "Conditionneur (éclaboussures), pompe à pétrole", "separateurs", 40, 4, quoi=hasard(3, 9)),
 s_("Arc aux barres de courant", "detail", el_arc, -29, "Les 2 arcs du redresseur", "Au hasard, toutes les 5 à 12 s en marche", "Stockage d’énergie, portail", "redresseur", 40, 4, quoi=hasard(5, 12))]

# ---------------------------------------------------------------- Extracteur laser : 2 rayons, lentilles 1,2 tour/s, puits de pétrole
def xl_rayons(T=30):
    y = fd("F_APB_MainLaser_Producing_Loop", T, 0, -2, 0, (2, 5), [(8000, -7, 1)]) + fd("F_APB_MainLaser_Powered", T, -4, -4) * pales(T, 3.6, .3) + fd("F_Portal_Electricity_Bursts_Loop", T, -9, -1, 0, (4, 2.5), [("h", 600)]); return y
def xl_petrole(T=30): return fd("B_Pump_Oil_Liquid_Loop", T, 0, -2) + fd(S("Pipeline_Loop_Oil_V2_", 1), T, -1) + fd("B_Pump_Oil_Liquid_Bubbles_02", T, -5, -3, 0, (5, 3))
def xl_tour(T=30): return fd("B_Pump_Oil_Pump_Engine", T, 0, -1) + fd("B_Pump_Oil_Pump_Rattle_Bass", T, -2) + fd("_F_PowerStorage_IdleLoop", T, -1) + fd("B_Pump_Oil_Pump_Rattle_Light", T, -13, 0, 0, (4, 4))
def xl_allume(T=7.5):
    y = vide(T); D = 1.2; s = monte(T, .2); h = vitesse(boucle("F_APB_MainLaser_Powered", 4), np.interp(temps(D + .05), [0, D], [.4, 1.3])); h = coupe(h, 0, None, .1, .03) * np.linspace(.05, 1, ech(D + .05))[:, None] ** 1.5; pose(y, h * db(-20 - sonie(h, True)), 0)
    pose(y, contact(-2, -3), 0); pose(y, pt("F_APB_InitializeLaser_Stinger_V2", 3, -2, 0, 4.6, .002, 2.5), D); pose(y, pt("APB_Laser_PlayerImpact_Launch_03", 0, -1, 0, 2.6, .002, 1), D)
    pose(y, xl_rayons(12)[ech(D):ech(T)] * courbe(T - D, (0, 0), (.05, 1), (1, .8)), D, 2); pose(y, xl_petrole(12)[:ech(T - 2)] * courbe(T - 2, (0, 0), (1.5, 1)), 2, 1)
    pose(y, pt("_F_FrackingDebris_NodeGasExplosion02", 0, -3, 0, None, .01, .8), 1.9); pose(y, lance(xl_tour(20), T, .2, 1), 0, 1); return y * FIN(T, 2)
def xl_eteint(T=8):
    y = vide(T); pose(y, pt("F_Portal_NoPower_Deactivate", 0, 0, .1, 2.6, .002, .8), 0); d = vitesse(boucle("F_APB_MainLaser_Powered", 4), np.interp(temps(1.4), [0, 1.4], [1.0, .3])); pose(y, coupe(d, 0, None, .005, 1.2) * db(-24 - sonie(d, True)), 0)
    pose(y, ralentit(xl_tour(20), T), 0, 2); pose(y, xl_petrole(12)[:ech(T)] * np.exp(-.6 * temps(T))[:, None], 0, 2); pose(y, pt("B_Pump_Oil_Mechanism_Stress", -3, -3, 0, None, .1, 1), 1.6); return y * FIN(T, 2.5)
def xl_bulle(k): y = vide(2.4); pose(y, pt("_F_FrackingDebris_NodeGasExplosion0%d" % (k + 2), 0, -2 - k, 0, None, .01, .6, [("b", 2500)]), 0); pose(y, pt("B_Pump_Oil_Liquid_Bubbles_02", -3, -5 + k, .7 * k, .7 * k + 2, .05, .8), .15); return y
def xl_pression(k): y = vide(3); pose(y, pt("B_Pump_Oil_Mechanism_Stress", 0, [-1, 1, -3][k], 0, 2.8, .1, 1), 0); pose(y, pt("_F_Pipe_Rattle_Rework_Loop", -4, 0, 1 + 3 * k, 3 + 3 * k, .2, 1), .2); pose(y, pt("B_TrainTrack_0%d" % (k + 1), -9, -3, 0, .7, cale="debut"), .55); return y
EXL = [
 s_("Les 2 rayons", "boucle", xl_rayons, -25, "Rayons et lentilles tournantes, visés sur la tête de puits", "Pendant la production ; la pulsation suit les lentilles", "Amplificateur (laser principal, plus grave), portail", "rayons", 80),
 s_("Pétrole qui monte", "boucle", xl_petrole, -25, "La tête de puits et la conduite", "Pendant la production", "Pompe à pétrole (liquide et bulles), pipelines d’huile", "puits", 60),
 s_("Tour et cellules d’énergie", "boucle", xl_tour, -26, "La tour et les 2 cellules à bobines", "Pendant la production", "Pompe à pétrole (moteur, tôles), stockage d’énergie", "cellules", 100),
 s_("Allumage", "demarrage", xl_allume, -19, "Lentilles, les 2 rayons, puis le puits", "Charge pendant 1,2 s, les rayons partent, le pétrole arrive", "Amplificateur (démarrage du laser), extracteur de puits", "rayons+puits", 100),
 s_("Coup de pression", "mouvement", xl_pression, -28, "La conduite entre le puits et les cellules", "Toutes les 6 à 14 s, quand une charge de pétrole monte", "Pompe à pétrole (contrainte), pipelines (vibration)", "conduite", 50, 3, quoi=hasard(6, 14)),
 s_("Extinction", "arret", xl_eteint, -21, "Rayons, lentilles, puits", "Les rayons se coupent, la tour ralentit, le pétrole retombe", "Portail (coupure), pompe à pétrole", "rayons+puits", 100),
 s_("Bulle de pétrole", "detail", xl_bulle, -27, "La tête de puits", "Au hasard, toutes les 4 à 10 s en marche", "Extracteur de puits (poche de gaz), pompe à pétrole", "puits", 50, 4, quoi=hasard(4, 10))]

# ---------------------------------------------------------------- Machine de tri : 12 centrifugeuses 1,5 tour/s, compresseurs, colonnes, pont roulant 33 s
def mt_centri(T=40): return (fd("B_Generator_Coal_TurbineLoop", T, 0, 2) + fd("F_HyperTube_EngineV3Loop", T, -2, 2)) * pales(T, 3, .18) + fd("Miner_Shared_Rework_Engine_Loop_Turbine_Whirr", T, -5, 1) + fd("F_HyperTube_TurbineWind", T, -7, 4) * pales(T, 4.5, .3)
def mt_colonnes(T=40): return fd("R_OilRefinery_Tank_MixDown", T, 0) + fd("Manufacturer_Rework_Ambience_Loop", T, -3, -1) + fd("_F_BlenderFinal_BlenderResidue", T, -3, 1) + fd("Pipeline_Loop_Gas_02", T, -7, -1)
def mt_pont(T=20): return fd("SFX_ConveyorBelt_Loop_M", T, 0, -4) + fd("F_HyperTube_TravelRattleV%s" % re.search(r"RattleV(\d+)", S("F_HyperTube_TravelRattleV")).group(1), T, -2, -2) + fd("Miner_Rework_Add_Starter_Clank_Looping", T, -7, 0, 0, (4, 3))
def mt_demarre(T=8): y = vide(T); pose(y, contact(1), 0); pose(y, pt("Manufacturer_Rework_Ambience_Startup", -1, 0, 0, 7, .1, 3), 0); pose(y, lance(mt_centri(20), T, .2, 1.2), 0, 3); pose(y, mt_colonnes(20)[:ech(T)] * courbe(T, (0, 0), (1, 0), (5, 1)), 0); return y * FIN(T, 2)
def mt_arret(T=10): y = vide(T); pose(y, pt("_F_Packager_InGameDeActivate01", 0, -2), 0); pose(y, ralentit(mt_centri(20), T, 1.2), 0, 3); pose(y, pt("Manufacturer_Rework_Ambience_ShutDown", -4, 0, 0, 8, .1, 3), 0); return y * FIN(T, 3)
def mt_bout(k): y = vide(2.6); pose(y, pt("B_LoadingStation_Truck_Arm_Grip_Box", 0, -3 + k, cale="debut"), 0); verrou(y, .02, -2, -2, k); pose(y, pt("B_Smelter_Press_Steam-Oneshot_0%d" % (k + 1), -10, -2), .3); pose(y, pt("B_Pump_Oil_Mechanism_Screech_0%d" % (k + 1), -11, 1, .3, 1.8, .2, .6), .6); return y
def mt_vanne(k): y = vide(2.4); pose(y, pt("B_Pump_Oil_Mechanism_Screech_0%d" % (k + 1), -6, 6, .3, 1.3, .1, .3), 0); pose(y, pt("F_GeneratorNuclear_Loader_Add_Rod", 0, [-1, 1, 0][k], cale="debut"), .7); pose(y, pt("Pipeline_Loop_Gas_0%d" % (k + 1), -6, 2, 1, 2.5, .1, .8), .8); return y
def mt_remous(k): y = vide(3); pose(y, bosse(pt("_F_FrackingDebris_NodeWaterExplosion0%d" % (k + 1), 0, -3 - k, 0, 3, .15, 1, [("b", 1200)], cale=.6), .9, .7), 0); pose(y, pt("B_Pump_Oil_Liquid_Bubbles_02", -3, -2 + k, .5 * k, .5 * k + 2.6, .4, 1), .2); return y
TRI = [
 s_("Centrifugeuses", "boucle", mt_centri, -24, "Les 12 bols tournants", "Pendant la production, 1,5 tour par seconde", "Générateur à charbon (turbine), hyper tube, foreuse", "bols", 80),
 s_("Colonnes et compresseurs", "boucle", mt_colonnes, -26, "Les 3 colonnes, le ballon et les 2 compresseurs", "Pendant la production", "Raffinerie (cuve), fabricant, mixeur", "colonnes+compresseurs", 80),
 s_("Pont roulant", "boucle", mt_pont, -28, "Le pont au-dessus des centrifugeuses", "Pendant qu’il roule ; se tait quand il change de sens", "Convoyeur, hyper tube (vibration), foreuse", "pont", 60, suit="chariot", f_=.03),
 s_("Démarrage", "demarrage", mt_demarre, -21, "Centrifugeuses, puis les colonnes", "Les bols prennent leur vitesse, les colonnes se remplissent", "Conditionneur, fabricant (mise en route)", "bols", 100),
 s_("Pont en bout de course", "mouvement", mt_bout, -25, "Le pont et ses butées", "À chaque bout, toutes les 16,7 s", "Gare de camions (pince), assembleuse", "pont", 60, 3, quoi=piston(.03, [0, .5])),
 s_("Vanne d’une colonne", "mouvement", mt_vanne, -28, "Les 3 volants qui tournent au pied des colonnes", "Toutes les 7 à 15 s en marche", "Centrale nucléaire (chargeur), pompe à pétrole, pipelines", "vannes", 40, 3, quoi=hasard(7, 15)),
 s_("Arrêt", "arret", mt_arret, -22, "Les 12 bols", "Ils finissent longtemps sur leur élan", "Conditionneur, fabricant (arrêt)", "bols", 100),
 s_("Remous dans une colonne", "detail", mt_remous, -28, "Les plateaux des colonnes", "Au hasard, toutes les 5 à 12 s en marche", "Extracteur de puits (eau), pompe à pétrole", "colonnes", 50, 4, quoi=hasard(5, 12))]

# ---------------------------------------------------------------- Piège magnétique : cylindre 0,4 tour/s, 5 halos (2 par seconde), gyrophare 1,1 tour/s
def pm_champ(T=40): return (fd("F_AlienOverclocking_BaseLayer_Medium_Buzzy_ST", T, 0, -1) + fd("QuantumEnergy_Med", T, -6, -2, 0, (3, 4))) * pales(T, 2, .3) + fd("F_QuantumEncoder_Idle_LoopLow", T, 0) + fd("F_PowerPole_Hum_Downmixed", T, -5, 0, 0, (2, 5), [("h", 60)])
def pm_cylindre(T=40): return fd("_F_HadronColliderRings_02Loop", T, 0, -4) * pales(T, .8, .35) + fd("F_HyperTube_EngineV3Loop", T, -3, -4) + fd("_F_PipePumpMk2_Engine", T, -5, 0)
def pm_forme(T=6):
    y = vide(T); pose(y, contact(0, -2), 0); pose(y, pt("F_Portal_NoPower_Activate", 1, -2, 0, None, .01, 1), .1); pose(y, pt("F_CentralStorage_OS_Producing_Start_01", -3, -3, 0, 5, .2, 2.5), .4)
    c = pm_champ(20); pose(y, vitesse(c, np.interp(temps(T), [0, 2.2], [.35, 1])) * courbe(T, (0, 0), (2.2, 1)), 0, 2); pose(y, lance(pm_cylindre(20), T, .3), 0, 1); return y * FIN(T, 2)
def pm_lache(T=6):
    y = vide(T); pose(y, pt("F_Portal_NoPower_Deactivate", 2, -3, 0, None, .002, .8), 0); c = pm_champ(20); pose(y, vitesse(c, np.interp(temps(1.8), [0, 1.8], [1, .25])) * np.exp(-1.6 * temps(1.8))[:, None], 0, 3)
    pose(y, pt("F_APB_Idle_Powered_Movement_Cylinder_End_01", 0, -4, 0, .55, cale="debut"), .03); pose(y, ralentit(pm_cylindre(20), T), 0, 2); return y * FIN(T, 2)
def pm_capture(k):
    y = vide(2.6); pose(y, bosse(pt(S("F_Portal_ThirdPerson_Enter_", k), 0, -2 - k, 0, None, .1, .4, cale=.4), .4, .5), 0); pose(y, pt(S("F_Converter_Hatch_End_", k), 0, -1, 0, 1.6, cale="debut"), .55); pose(y, pt(S("F_Portal_Idle_OS_Morph_", k + 2), -5, -2, 0, 2, .1, 1), .2); return y
def pm_alarme(T=12 / 1.1):
    a = pt("_F_FrackerStartUp_Alarm", 0, 0, 0, 1.75, .01, .4); y = vide(T)                                 # un coup de klaxon tous les 2 tours du gyrophare
    for i in range(6): pose(y, a, i * 2 / 1.1, 0, 0, True)
    return y * pales(T, 1.1, .5)                                                                           # plus fort quand le faisceau passe devant
def pm_explose(T=10):
    y = vide(T); D = 2.0; c = pm_champ(20); pose(y, pt("F_Portal_NoPower_Deactivate", 0, -3, 0, 1, .002, .5), 0)                       # 2 s : MagneticTrapGraceSeconds
    pose(y, vitesse(c, np.interp(temps(D), [0, D], [.5, 2.2])) * np.linspace(.15, 1, ech(D))[:, None] ** 1.5 * courbe(D, (0, 1), (D - .05, 1), (D - .02, 0)), 0, -5); pose(y, coupe(pt("F_AlienOverclocking_OS_MetalGroan_Large_12_m", -8, 1, 0, 2, .2, .05), 0, 2, .2, .03), 0)
    pose(y, pt("F_QuantumEncoder_SpecialAnim_Impact", 8, -5, 0, None, .001, 1.5, cale="debut"), D); pose(y, pt("F_PA_Sequence_Wormhole_PreExplosion_Equed", 6, -3, 0, 4.5, .001, 3.5, cale="debut"), D); pose(y, pt("_F_FrackingDebris_PistonImpactHeavy01", 7, -5, 0, None, .001, 3, cale="debut"), D + .02)
    pose(y, pt(S("_W_SAM_Explosion_Drill_"), 1, -3, 0, 6, .002, 3, cale="debut"), D + .05)
    for i in range(5): pose(y, pt("_F_ResourceSink_Debris0%d" % (i % 5 + 1), -3 - i, -1, .3, 2.6, .02, .8), D + .5 + .5 * i, 0, (-1) ** i * .6)
    return y * FIN(T, 3)
def pm_fremit(k): y = vide(2.6); pose(y, pt(S("F_Converter_Idle_AlienVoice_", 2 * k), 0, -3, 0, 2.4, .2, 1), 0); pose(y, pt(S("F_Converter_Idle_Rumbling_", 2 * k), 0, -1, 0, 2.4, .1, 1), 0); pose(y, pt(S("F_Portal_Idle_OS_Electricity_", k), -9, -2, 0, 1.6, .05, .8), .2); return y
PIE = [
 s_("Champ magnétique", "boucle", pm_champ, -26, "Les bobines et les halos bleus", "Dès qu’il a du courant, même vide ; bat avec les halos (2 par seconde)", "Overclock, encodeur quantique, poteau électrique", "bobines", 60),
 s_("Cylindre qui tourne", "boucle", pm_cylindre, -27, "L’enceinte et les pompes à vide", "Dès qu’il a du courant", "Accélérateur (anneau), hyper tube, pompe de pipeline", "bobines+pompes", 60),
 s_("Le champ se forme", "demarrage", pm_forme, -21, "Halos et cylindre", "Quand le courant arrive", "Portail (activation), stockage central", "bobines", 80),
 s_("Antimatière capturée", "mouvement", pm_capture, -24, "La liaison avec l’accumulateur", "À chaque antimatière aspirée", "Portail (entrée), convertisseur (trappe)", "liaison", 60, 3, quoi=cycle(8, 7)),
 s_("Le champ lâche", "arret", pm_lache, -20, "Halos et cylindre", "Coupure de courant, piège vide", "Portail (coupure), amplificateur", "bobines", 100),
 s_("Alarme du gyrophare", "evenement", pm_alarme, -22, "Le gyrophare rouge", "Coupure de courant : 12 s d’alarme ; plus fort quand le faisceau passe", "Extracteur de puits (alarme)", "gyrophare", 200, quoi=seul("coupure"), fond=True),
 s_("Perte du confinement", "evenement", pm_explose, -13, "Le piège entier", "Coupure avec de l’antimatière : le champ s’emballe 2 s, puis tout explose", "Ascenseur orbital (trou de ver), encodeur quantique, extracteur de puits", "bobines", 400, quoi=seul("antimatière")),
 s_("Frémissement du champ", "detail", pm_fremit, -30, "L’enceinte", "Au hasard, toutes les 6 à 16 s", "Convertisseur (voix et grondements), portail", "bobines", 40, 4, quoi=hasard(6, 16))]

# ---------------------------------------------------------------- Tour de refroidissement : eau qui tombe, tirage d'air, station de pompage
def tr_fond(T=40): return fd("Water_Pump_Rework_PumpStartUpLoop", T, 0, -1, 4) + fd("_F_FrackingDebris_NodeWaterLoopPure", T, -9, -5, 0, (3, 6), [("b", 3500)]) + fd("Pipeline_Loop_Water_V2_4", T, -6, -5) + fd("_F_FrackingDebris_NodeWaterLoopImPure", T, -13, -8, 0, (3, 5), [("b", 2500)])   # tktoma (15:46) : « le bruit de l’eau est trop présent après le démarrage »
def tr_pluie(T=40): return fd("_F_FrackingDebris_NodeWaterLoopPure", T, 0, -4, 0, (2, 6)) + fd("_F_FrackingDebris_NodeWaterLoopImPure", T, -3, -7, 0, (3, 5)) + fd("Water_Pump_Rework_PumpStartUpLoop", T, -1, -1, 4) + fd("Pipeline_Loop_Water_V2_4", T, -4, -5)
def tr_tirage(T=40): return fd("B_Generator_Coal_Exhaust", T, 0, -3, 0, (3, 5)) + fd("Foundry_ExhaustLoop", T, -2, -6, 0, (3, 6)) + fd("_F_TempHyperTube_TubeTravelSpeedWindLow", T, -1, -2) + fd("F_HyperTube_TurbineClothesWindLoop", T, -7, -5, 0, (4, 4))
def tr_demarre(T=8):
    y = vide(T); pose(y, contact(0, -2), 0); pose(y, lance(fd("Water_Pump_Rework_PumpStartUpLoop", 20, 0, -1, 4), T, .1, 1), 0, 2); pose(y, pt("_F_FrackingDebris_NodeWaterExplosion01", 0, -5, 0, 6, .3, 3, [("b", 3000)]), 1.6)               # l'eau arrive en haut, puis tombe
    pose(y, tr_pluie(12)[:ech(T - 1.8)] * courbe(T - 1.8, (0, 0), (1.6, 1)), 1.8, 1); pose(y, tr_tirage(12)[:ech(T)] * courbe(T, (0, 0), (2.5, 0), (6, 1)), 0); return y * FIN(T, 2)
def tr_arret(T=9):
    y = vide(T); pose(y, pt("_F_Packager_InGameDeActivate01", 0, -3), 0); pose(y, ralentit(fd("Water_Pump_Rework_PumpStartUpLoop", 20, 0, -1, 4), T, 2.4, .6), 0, 1); pose(y, tr_pluie(12)[:ech(T)] * courbe(T, (0, 1), (1.2, .9), (4.5, .08), (T, 0)), 0, 2)
    pose(y, tr_tirage(12)[:ech(T)] * np.exp(-.4 * temps(T))[:, None], 0); r = np.random.default_rng(3)
    for i in range(12): pose(y, pt("_F_Packager_ResidueSplashLiquid0%d" % (1 + i % 4), -12 - 5 * r.random(), 5 + r.uniform(-1, 3), 0, .5, cale="debut"), 3.6 + 4.6 * r.random(), 0, r.uniform(-.7, .7))
    return y * FIN(T, 1)
def tr_paquet(k): y = vide(3.2); pose(y, pt("_F_FrackingDebris_NodeWaterExplosion0%d" % (k + 1), 0, -4 - k, 0, 3, .08, 1.6, [("b", 3500)], cale=.35), 0); pose(y, pt("_F_Packager_ResidueSplashLiquid0%d" % (k + 1), -3, -7, cale="debut"), .3); return y
TOU = [
 s_("Eau qui tombe", "boucle", tr_fond, -31, "Rampes d’arrosage, bassin et pompe", "Pendant le refroidissement", "Extracteur de puits (eau), extracteur d’eau (pompe)", "bassin", 80),
 s_("Tirage et panache", "boucle", tr_tirage, -26, "L’air qui monte et la vapeur au sommet", "Pendant le refroidissement", "Générateur à charbon (échappement), fonderie, hyper tube", "sommet", 120),
 s_("Mise en eau", "demarrage", tr_demarre, -21, "Pompe, puis les rampes et le bassin", "La pompe démarre, l’eau tombe à 1,8 s, l’air se met à monter", "Extracteur d’eau, extracteur de puits", "bassin", 100),
 s_("Arrêt", "arret", tr_arret, -23, "Pompe, rampes, bassin", "La pluie s’arrête, la tour s’égoutte", "Conditionneur, extracteur d’eau", "bassin", 100),
 s_("Paquet d’eau", "detail", tr_paquet, -27, "Le bassin", "Au hasard, toutes les 4 à 11 s en marche", "Extracteur de puits (eau), conditionneur (éclaboussures)", "bassin", 60, 4, quoi=hasard(4, 11))]

# ---------------------------------------------------------------- Turbine à vapeur : ventilateur 3 tours/s à 8 pales, arc entre 2 isolateurs, évent
def tv_corps(T=30): return fd("B_Generator_Coal_TurbineLoop", T, 0) + fd("GeoThermal_Turbine_Loop", T, -2, 1) + fd("Water_Pump_Rework_TurbineStartUpLoop", T, -5, 3, 5) + fd("_F_FrackingDebris_NodeGasLoopGeneral", T, -11, 0, 0, (3, 4))
def tv_alter(T=30): return fd("B_Generator_Fuel_EngineAmbienceLoop", T, 0, 1) + fd("F_PowerPole_Hum_Downmixed", T, -2, 0, 0, (2, 5), [("h", 60), (200, 5, .5)]) + fd("F_HyperTube_TurbineWind", T, -5, 3) * pales(T, 24, .35) + fd("F_Portal_Electricity_Bursts_Loop", T, -13, 0, 0, (4, 3), [("h", 900)])
def tv_demarre(T=9):
    y = vide(T); pose(y, pt("B_Smelter_Press_Steam_Intro", -2, -6, 0, None, .02, .5), .05); pose(y, verin("Retract_01", -2, 1.2) * 1.0, 0, -4); pose(y, pt("B_OilRefinary_Rework_SteamLarge", -2, -2, 0, 5, .2, 2.5), .5)
    pose(y, lance(tv_corps(20), T, .5, 1.1), 0, 4); pose(y, lance(tv_alter(20), T, 1.2, 1.6), 0, 1); return y * FIN(T, 2)
def tv_arret(T=10):
    y = vide(T); verrou(y, 0, 0, -3); pose(y, pt("_F_Packager_InGameSteamVent", 0, -3, 0, None, .02, 2.5), .1); pose(y, ralentit(tv_corps(20), T, 1.2), 0, 4); pose(y, ralentit(tv_alter(20), T, 2.2), 0, 1); return y * FIN(T, 3)
def tv_jet(k): y = vide(3.6); pose(y, pt(["B_OilRefinary_Rework_SteamLarge", "_F_Packager_InGameSteamVent", "B_OilRefinary_Rework_SteamMedium02", "_F_AlienOverclocking_OneShot_Exhaust_02"][k], 0, [0, 0, -5, 3][k], 0, 3.5, .03, 1.5), 0); pose(y, pt(S("B_Smelter_Shared_Press_Mixdown_", k), -5, -6, 0, None, .01, .8), 0); return y
TUR = [
 s_("Corps de turbine", "boucle", tv_corps, -23, "Corps haute et basse pression, conduite de liaison", "Pendant la production", "Générateur à charbon et géothermie (turbines), extracteur d’eau", "corps", 100),
 s_("Alternateur", "boucle", tv_alter, -26, "Alternateur, ventilateur du bout et isolateurs", "Pendant la production ; 8 pales à 3 tours par seconde", "Générateur à carburant, poteau électrique, hyper tube", "alternateur", 60),
 s_("Montée en régime", "demarrage", tv_demarre, -20, "Soupapes et vérins d’admission, puis l’arbre", "La vapeur entre, la turbine prend sa vitesse", "Fonderie (presse), raffinerie, générateur à charbon", "soupapes+corps", 120),
 s_("Arrêt", "arret", tv_arret, -21, "Soupapes, puis l’arbre", "La vapeur se coupe, l’arbre finit longtemps sur son élan", "Assembleuse, conditionneur, générateur à charbon", "soupapes+corps", 120),
 s_("Jet de vapeur", "detail", tv_jet, -26, "L’évent au-dessus de la boîte à soupapes", "Au hasard, toutes les 5 à 13 s en marche", "Raffinerie, conditionneur, overclock (échappement)", "event", 70, 4, quoi=hasard(5, 13))]

# ---------------------------------------------------------------- Radiateur : ventilateur 1 tour/s à 6 pales, ailettes
def ra_vent(T=30): return (fd("F_HyperTube_TurbineWind", T, 0, -1) + fd("F_HyperTube_TurbineClothesWindLoop", T, -3, -1)) * pales(T, 6, .6) + fd("Foundry_ExhaustLoop", T, -6, 1) + fd("_F_PipePumpRemake_PipePump_Producing_Engine", T, -9, -2)
def ra_fluide(T=30): return fd("Pipeline_Loop_Water_V2_2", T, 0, -2) + fd("_F_Pipe_Rattle_Rework_Loop", T, -1) + fd("_F_Packager_InGameAmbience", T, -4)
def ra_demarre(T=6): y = vide(T); pose(y, contact(1), 0); pose(y, lance(ra_vent(20), T, .1), 0, 2); pose(y, ra_fluide(20)[:ech(T)] * courbe(T, (0, 0), (2, 1)), 0, -4); return y * FIN(T, 2)
def ra_arret(T=8): y = vide(T); pose(y, pt("_F_Packager_InGameDeActivate01", -1, -1), 0); pose(y, ralentit(ra_vent(20), T), 0, 2); return y * FIN(T, 2)
def ra_tole(k):
    y = vide(2); r = np.random.default_rng(80 + k); t = .02
    for i in range(3 + k % 2): pose(y, pt("B_TrainTrack_0%d" % (1 + (i + k) % 5), -3 * i, 4 + r.uniform(-1, 2), 0, .5, cale="debut"), t, 0, r.uniform(-.5, .5)); t += r.uniform(.15, .5)
    pose(y, pt(S("F_AlienOverclocking_OS_MetalGroan_Small_", k), -8, 0, 0, 1.8, .2, .8), .1); return y
RAD = [
 s_("Ventilateur", "boucle", ra_vent, -26, "La grande hélice du dessus", "Pendant le refroidissement ; 6 pales, 1 tour par seconde", "Turbine de l’hyper tube, fonderie", "helice", 60),
 s_("Fluide dans les ailettes", "boucle", ra_fluide, -31, "Les ailettes et leurs collecteurs", "Pendant le refroidissement", "Pipelines (eau et vibration), conditionneur", "ailettes", 30),
 s_("Démarrage", "demarrage", ra_demarre, -24, "La grande hélice", "Au démarrage", "Conditionneur, hyper tube", "helice", 60),
 s_("Arrêt", "arret", ra_arret, -25, "La grande hélice", "Elle finit sur son élan", "Conditionneur, hyper tube", "helice", 60),
 s_("La tôle travaille", "detail", ra_tole, -31, "Les ailettes qui chauffent", "Au hasard, toutes les 8 à 20 s", "Rails de train, grincements d’overclock", "ailettes", 30, 4, quoi=hasard(8, 20))]

# ---------------------------------------------------------------- Modules de foreuse : tamis 3,2 / 4 / 4,4 secousses par seconde
def tamis(T, hz, st, deux, gr):
    """secousses à la cadence du tamis ; le minerai saute juste après chaque secousse"""
    c = [pt("B_TrainTrack_0%d" % (k + 1), 0, st, 0, .28, cale="debut", fs=.15) for k in range(5)]; d = [pt(S("F_APB_Idle_Producing_Piston_ExtendSmall_", k), 0, st - 1, 0, .22, cale="debut", fs=.12) for k in range(4)]
    y = bat(T, hz, d, 0, -2, 1.5, gr) + bat(T, hz, c, .02, -8, 2.5, gr + 1); y = y + bat(T, hz, d, .5, -4, 1.5, gr + 2) if deux else y; m = pales(T, hz * (2 if deux else 1), .6, 1.4); m = np.roll(m, ech(.09), 0)
    return y + (fd("Miner_Rework_StoneShoot_Loop", T, -7, -2, 0, (3, 3)) + fd("_F_ResourceSink_Debris01", T, -6, 3, 0, (3, 4))) * m + fd("_F_BlenderFinal_BlenderRattle", T, -4, 1) + fd("Miner_Shared_Rework_Engine_Loop_LowRattle", T, -5, 2)
def f1_tamis(T=20): return tamis(T, 3.2, -1, False, 31)
def f2_tamis(T=20): return tamis(T, 4, 0, True, 32)
def f3_tamis(T=20): return tamis(T, 4.4, 1, True, 33)
def mo_pierre(st):
    def f(k):
        y = vide(1.5); r = np.random.default_rng(90 + k)
        for i in range(3): a = [.95, 1.75, 2.95, 4.55][r.integers(0, 4)]; pose(y, pt("Miner_Rework_StoneShoot_Loop", -2 * i, st - 3, a, a + .4, .002, .25), .02 + .22 * i + .1 * r.random(), 0, r.uniform(-.6, .6))
        pose(y, pt("B_TrainTrack_0%d" % (k + 1), 0, st - 2, 0, .8, cale="debut"), 0); return y
    return f
def mo_sort(st): return lambda k: coupe(f_minerai(k) if not st else np.concatenate([pt("_F_ResourceSink_Debris0%d" % [4, 3, 1][k], 0, 3 + st, .25, 2.3, .03, .8, [(60, -5, .7)])]), 0, None, .01, .4)
def f2_laser(T=20): return fd("F_APB_MainLaser_Producing_Loop", T, 0, 2, 0, (2, 4), [(60, -8, .8)]) + fd("SFX_ConveyorBelt_Loop_M", T, -6, 4) + fd("F_Portal_Electricity_Bursts_Loop", T, -8, 2, 0, (3, 2), [("h", 700)])
def f2_tour(k): y = vide(1.2); pose(y, pt("B_Doors_Big_Closing_Start01" if "B_Doors_Big_Closing_Start01" in NOMS else S("B_Doors_Big_Closing_Start"), 0, 4 + k, 0, .7, cale="debut"), 0); pose(y, pt("B_Doors_%s" % ("Lock", "Unlock", "Lock")[k], -6, -4), .02); pose(y, pt("F_GeneratorNuclear_Loader_Add_Rod", -5, 5 + k, 0, .5, cale="debut"), .06); return y
def f2_fend(k): y = vide(1.8); pose(y, pt("SFX_B_Miner_Drilling_EarthCrack_M_0%d" % (1 + k % 2), 0, 6 + k, 0, .8, cale="debut"), .06); pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (k + 1), -3, -2), 0); pose(y, pt("Miner_Rework_StoneShoot_Loop", -4, 0, 1.75, 2.6, .01, .4), .2); return y
def f3_colonne(T=20): return (fd("QuantumEnergy_High", T, 0, -1) + fd("_F_HadronColliderRings_02Loop", T, -1, 3)) * pales(T, .8 * 3, .3) + fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", T, -2) + fd("F_APB_MainLaser_Powered", T, -7, 0)
SORT = lambda st: s_("Le minerai sort", "mouvement", mo_sort(st), -29, "Les sorties vers les convoyeurs", "Quand du minerai part sur un convoyeur", "Broyeur AWESOME (débris), foreuse", "sortie", 40, 3, quoi=hasard(2.5, 5))
MF1 = [
 s_("Tamis vibrant", "boucle", f1_tamis, -26, "Le tamis et le minerai qui saute dessus", "Quand la foreuse tourne, 3,2 secousses par seconde", "Amplificateur (petits pistons), rails, foreuse (cailloux), mixeur", "tamis", 50),
 SORT(0), s_("Pierre qui saute", "detail", mo_pierre(0), -28, "Le tamis", "Au hasard, toutes les 2 à 7 s", "Foreuse (cailloux), rails de train", "tamis", 40, 4, quoi=hasard(2, 7))]
MF2 = [
 s_("Double tamis", "boucle", f2_tamis, -26, "Les 2 tamis en opposition", "Quand la foreuse tourne, 4 secousses par seconde et par tamis", "Amplificateur, rails, foreuse, mixeur", "tamis", 50),
 s_("Laser qui balaie", "boucle", f2_laser, -28, "La tête laser sous son portique", "Pendant qu’elle avance ; baisse quand elle change de sens", "Amplificateur (laser, plus petit), convoyeur", "tete", 40, suit="chariot", f_=.22),
 s_("La tête change de sens", "mouvement", f2_tour, -31, "La tête laser en bout de portique", "À chaque bout, toutes les 2,3 s", "Portes du jeu, centrale nucléaire (chargeur)", "tete", 30, 3, quoi=piston(.22, [0, .5])),
 SORT(1), s_("Pierre fendue", "detail", f2_fend, -27, "Le minerai sous le laser", "Au hasard, toutes les 2 à 7 s", "Foreuse (craquement, plus aigu), overclock (étincelle)", "tamis", 40, 4, quoi=hasard(2, 7))]
MF3 = [
 s_("Tamis jumeaux", "boucle", f3_tamis, -26, "Les 2 tamis de chaque côté de la colonne", "Quand la foreuse tourne, 4,4 secousses par seconde et par tamis", "Amplificateur, rails, foreuse, mixeur", "tamis", 50),
 s_("Colonne laser", "boucle", f3_colonne, -26, "La colonne centrale et son optique tournante", "Quand la foreuse tourne ; bat avec l’optique (0,8 tour par seconde)", "Énergie quantique, accélérateur, amplificateur", "colonne", 60),
 SORT(2), s_("Pierre fendue", "detail", f2_fend, -27, "Le minerai dans la colonne", "Au hasard, toutes les 2 à 7 s", "Foreuse (craquement, plus aigu), overclock (étincelle)", "colonne", 40, 4, quoi=hasard(2, 7))]

# ---------------------------------------------------------------- Modules d'extracteur : pistons 0,8 coup/s, volant 0,8 tour/s
def xm_moteur(st):
    def f(T=20): return fd("B_Pump_Oil_Pump_Engine", T, 0, 3 + st) + fd("_F_PipePumpMk2_Engine", T, -1, st) * pales(T, .8, .25) + fd("Miner_Shared_Rework_Engine_Loop_LowRattle", T, -4, 2 + st) + fd(S("Pipeline_Loop_Oil_V2_", 0), T, -3)
    return f
def xm_piston(st):
    def f(k): y = vide(1.1); pose(y, pt(S("F_APB_Idle_Producing_Piston_ExtendSmall_", k), 0, st, 0, .8, cale="debut"), 0); pose(y, pt("B_Pump_Oil_Mechanism_Whoosh_0%d" % (k + 1), -4, 3 + st, .3, 1.2, .1, .4), 0); pose(y, pt("_F_Packager_ResidueSplashLiquid0%d" % (k + 1), -9, -5), .12); return y
    return f
def xm_clapet(st):
    def f(k): y = vide(1.6); pose(y, pt("B_Pump_Oil_Liquid_Bubbles_02", 0, st + k, .8 * k, .8 * k + 1.3, .02, .5), .05); pose(y, pt("F_GeneratorNuclear_Loader_Add_Rod", -2, 2 + st + k, 0, .6, cale="debut"), 0); pose(y, pt(S("B_Smelter_Press_Steam-Oneshot_", k), -10, -3), .05); return y
    return f
def modx(st, deux): return [
 s_("Moteur et volant", "boucle", xm_moteur(st), -27, "Le moteur et le volant d’inertie", "Quand l’extracteur tourne, 0,8 tour par seconde", "Pompe à pétrole (moteur), pompe de pipeline", "volant", 50),
 s_("Coup de piston", "mouvement", xm_piston(st), -26, "Les 4 pistons des deux pompes, par paires" if deux else "Les 2 pistons de la pompe", "À chaque bout de course, 1,6 fois par seconde", "Amplificateur (petits pistons), pompe à pétrole (balancier)", "pistons", 50, 4, quoi=piston(.8, [0, .5])),
 s_("Clapet", "detail", xm_clapet(st), -29, "Clapets et vase d’expansion", "Au hasard, toutes les 3 à 9 s", "Pompe à pétrole (bulles), centrale nucléaire (chargeur)", "clapets", 40, 3, quoi=hasard(3, 9))]

# ---------------------------------------------------------------- Convoyeur magnétique : lit de bobines, arcs, décharge sur le joueur
def cm_lit(T=20): return fd("F_AlienOverclocking_BaseLayer_Small_Tonal_ST", T, 0) + fd(S("F_ConveyorBeltMK6_Hologram_Loop_01_Squash_TopLayer_"), T, -1) + fd("F_PowerPole_Hum_Downmixed", T, -5, 0, 0, (2, 4), [("h", 60)])
def cm_arc(k): y = vide(.9); pose(y, pt("_F_HadronCollider_Explosions_LightningBolts0%d" % (k + 1), 0, [3, 5, 4, 6, 2, 5][k], 0, .8, .001, .3, [("h", 200)]), 0); pose(y, pt("_F_AlienOverclocking_OneShot_Spark_0%d" % (k % 5 + 1), -4, 2), 0); return y
def cm_choc(k):
    y = vide(2.2); pose(y, pt("APB_Laser_PlayerImpact_Launch_0%d" % (k + 1), 0, 2, 0, 2, .001, 1, cale="debut"), 0); pose(y, pt("_F_PowerStorage_LightningBolts0%d" % (k + 1), 0, 1), 0); pose(y, pt(S("_F_Launchpad_LaunchLowV"), -3, 1 - k, 0, 1.6, .001, .8, cale="debut"), .02); return y
CON = [
 s_("Lit magnétique", "boucle", cm_lit, -33, "Les bobines tous les 50 cm et les rails", "Tant que le convoyeur existe ; très discret", "Overclock, convoyeur Mk.6, poteau électrique", "lit", 20),
 s_("Décharge sur un joueur", "evenement", cm_choc, -20, "Le champ au-dessus du lit", "Quand quelqu’un monte dessus : choc et projection", "Amplificateur (tir sur le joueur), lanceur du jeu", "lit", 40, 3, quoi=seul("joueur dessus")),
 s_("Arc entre les rails", "detail", cm_arc, -32, "Les arcs bleus sur le lit", "Au hasard, toutes les 0,8 à 3 s, près du joueur", "Accélérateur (éclairs), overclock (étincelle)", "arcs", 20, 6, quoi=hasard(.8, 3))]

# Présence (23/12 15:49, tktoma : « que le gain soit similaire aux machines du jeu et à la présence de la machine »). Niveau d'ensemble visé en marche
# (somme des fonds, volume perçu), d'après les fichiers du jeu mesurés de la même façon : conditionneur -25, pompe à eau -23, constructeur -21,
# mixeur -20, stockage d'énergie -19, fabricant -18, géothermie -17, accélérateur -15, foreuses et fonderie -14, nucléaire -13, charbon et extracteur
# de puits -12, raffinerie -10. Tous les sons d'une machine montent ensemble : le mélange validé ne change pas.
PRESENCE = dict(CentraleFusion=-11, CatapulteOrbitale=-18, Accumulateur=-15, MachineTri=-15, TurbineVapeur=-14, Cheminee=-15, ForeuseLaser=-14, ExtracteurLaser=-14,
 Electrolyseur=-17, CollecteurGaz=-17, TourRefroidissement=-19, ChambreIrradiation=-19, PiegeMagnetique=-18, Refroidisseur=-19, Radiateur=-23,
 ModuleForeuse=-22, ModuleForeuseMk2=-20.5, ModuleForeuseMk3=-19.5, ModuleExtracteurMk1=-22, ModuleExtracteurMk2=-20.5, ConvoyeurMagnetique=-30)
MACHINES += [("CentraleFusion", "Centrale à fusion", CEN), ("CatapulteOrbitale", "Catapulte orbitale", CAT), ("ChambreIrradiation", "Chambre d’irradiation", CHA), ("MachineTri", "Machine de tri", TRI),
 ("PiegeMagnetique", "Piège magnétique", PIE), ("Electrolyseur", "Électrolyseur", ELE), ("CollecteurGaz", "Collecteur de gaz", COL), ("ExtracteurLaser", "Extracteur laser", EXL), ("TurbineVapeur", "Turbine à vapeur", TUR),
 ("TourRefroidissement", "Tour de refroidissement", TOU), ("Cheminee", "Cheminée de dégazage", CHE), ("Radiateur", "Radiateur", RAD), ("ModuleForeuse", "Module de foreuse Mk1", MF1), ("ModuleForeuseMk2", "Module de foreuse Mk2", MF2),
 ("ModuleForeuseMk3", "Module de foreuse Mk3", MF3), ("ModuleExtracteurMk1", "Module d’extracteur Mk1", modx(0, False)), ("ModuleExtracteurMk2", "Module d’extracteur Mk2", modx(-3, True)), ("ConvoyeurMagnetique", "Convoyeur magnétique", CON)]

def gain_presence(nom):
    """dB à ajouter à tous les sons de la machine ; fonds qui ne jouent pas en marche normale (montée, charge, parachute…) non comptés"""
    S = dict((m[0], m[2]) for m in MACHINES)[nom]
    return PRESENCE[nom] - 10 * np.log10(sum(10 ** (s["vol"] / 10) for s in S if s["genre"] == "boucle" and s.get("suit") not in ("allumage", "lanceur", "parachute")))
