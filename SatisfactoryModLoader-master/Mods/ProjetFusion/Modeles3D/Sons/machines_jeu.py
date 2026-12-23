"""Nos sons, machine par machine. Règle de tktoma (23/12) : chaque son vient d'une pièce qu'on voit et suit son mouvement,
comme sur les machines du jeu. « piece » = ce qui bouge ou travaille, « quand » = ce qui le déclenche, « jeu » = machine du jeu qui a la même pièce."""
from pf_sons_jeu import *
A, R, F = {}, {}, {}
# rotation des hélices dans PFMachineFx.cpp : montée 1 - exp(-0,8 t), descente exp(-0,35 t)
monte = lambda T, d=0.0: 1 - np.exp(-.8 * np.clip(temps(T) - d, 0, None))
descend = lambda T: np.exp(-.35 * temps(T))
V = lambda s: .45 + .55 * s                       # vitesse -> hauteur : jamais à l'arrêt complet, le volume fait le reste

# ---------------------------------------------------------------- Accumulateur
def a_tension(T=30):
    y = boucle("_F_PowerStorage_IdleLoop", T) * vie(T, 2.5, 7, 1) + eq(boucle("F_PowerPole_Hum_Downmixed", T), (100, 3, .6)) * db(-3) * vie(T, 2, 5, 2)
    y += eq(boucle("F_Portal_Electricity_Bursts_Loop", T), ("h", 900)) * db(-15) * vie(T, 5, 3, 3); return y
def a_marche(T=40):
    y = boucle("_F_HadronCollider_HadronLoop", T) * vie(T, 2.5, 8, 4)
    y += boucle("_F_HadronColliderRings_01Loop", T, -2) * db(-4) * vie(T, 3, 6, 5)                 # anneaux, plus gros que ceux du jeu
    y += eq(boucle("F_HyperTube_TurbineWind", T, 2), (700, 4, 1.2)) * db(-1) * pales(T, 2 * 6, .35)   # ventilateur : 2 tours/s
    y += boucle("_F_PowerStorage_Discharge", T, -3) * db(-9) * vie(T, 4, 5, 6); return y
def a_anneau(k):
    st, pan = [(-4, .25), (-6, -.25), (-3, -.1), (-7, .1)][k]; n = ["01", "02", "09", "05"][k]
    w = coupe(lit("F_Portal_Idle_OS_Whoosh_%s_M" % n, st), 0, None, .05, .6); y = vide(2.6); i = int(np.argmax(np.convolve(np.abs(w).mean(1), np.ones(9600), "same")))
    w = w[max(0, i - ech(1.1)):]; env = np.exp(-.5 * ((np.arange(len(w)) / FE - 1.1) / .42) ** 2)[:, None]; pose(y, w * env, 0, 0, pan)   # la pièce passe au plus près à 1,1 s
    b = coupe(lit("B_Pump_Oil_Mechanism_Whoosh_0%d" % (k + 1), -2), .3, 2.9, .3, .8); pose(y, b * np.exp(-.5 * ((np.arange(len(b)) / FE - 1.1) / .5) ** 2)[:, None], 0, -19); return y
def verin(k, st, b): return coupe(lit("F_APB_Idle_Producing_Piston_%s" % k, st), 0, b, .01, .25)     # plus grave = plus lent : la course dure 1,5 s comme à l’image
def a_leve(T=4.6):
    y = vide(T)                                                                       # 0 à 1,5 s : les coulisses rentrent ; 1,5 à 3 s : les tiges se relèvent
    pose(y, coupe(lit("B_Pump_Oil_Mechanism_Air_Up"), 0, 1.6, .02, .3), 0, 6)
    for i, t in enumerate((0, .03, .07)): pose(y, verin("Retract_0%d" % (i + 1), -4 - .4 * i, 1.75), t, -3 - 2 * i, (-.5, .5, 0)[i])
    m = coupe(lit("_F_PowerStorage_Animation_Opening"), .1, 2.0, .08, .4); pose(y, m, 1.45, 12)
    pose(y, coupe(lit("F_APB_Idle_Producing_Movement_Arms_Var2_01", 2), .5, 2.1, .1, .4), 1.45, 9)
    for i, t in enumerate((2.95, 2.99, 3.04)): pose(y, coupe(lit("Assembler_Rework_Arm_01_CagePlacer_0%d" % (i + 2), -4), .22, 1.6), t, -1 - 2 * i, (.4, -.4, 0)[i])   # verrouillage
    return y
def a_pose(T=5.0):
    y = vide(T)                                                                       # l'inverse : les tiges s'abaissent, puis les coulisses sortent et touchent la boule à 3 s
    pose(y, coupe(lit("Assembler_Rework_Arm_01_CagePlacer_03", -3), .22, 1.2), 0, -6)
    pose(y, coupe(lit("_F_PowerStorage_Animation_Closing"), .1, 2.0, .05, .5), 0, 11); pose(y, coupe(lit("F_APB_Idle_Producing_Movement_Arms_Var2_02", 1), .5, 2.1, .1, .4), 0, 8)
    for i, t in enumerate((1.5, 1.54, 1.58)): pose(y, verin("Extend_0%d" % (i + 1), -6 - .5 * i, 1.8)[ech(.2):], t, -4 - 2 * i, (.5, -.5, 0)[i])
    pose(y, coupe(lit("_F_PowerStorage_OpeningSweetner", 3), .75, 2.4), 2.95, -2)
    for i, t in enumerate((2.97, 3.02, 3.06, 3.11)): pose(y, coupe(lit("F_APB_Idle_Powered_Movement_Cylinder_End_01", -2 + i), 0, .55, .004, .2), t, -2 - 2 * i, (-.6, .6, -.2, .2)[i])
    return y
def a_champ(T=7):
    y = vide(T); s = lit("F_Portal_Heatup_Start", -2); pose(y, coupe(s, 0, 4.6, .002, 1.5), 0)
    pose(y, coupe(lit("F_APB_Transition_OfflineToPower"), 0, 6.5, .3, 3), .1, -6)
    for i, t in enumerate((.02, .22, .55, 1.3)): pose(y, lit("_F_PowerStorage_LightningBolts0%d" % (i + 1), -1), t, 8 - 3 * i, (-.5, .5, .2, -.3)[i])
    return y
def a_charge(k):
    T = 4.5; y = vide(T); n = ["01", "03", "02"][k]                                   # pic du cycle : la charge se forme, puis les anneaux ralentissent d'un coup
    pose(y, coupe(lit("F_Portal_ThirdPerson_Exit_%s" % n, -2 - k), 0, 3.4, .003, 1.2), 0)
    d = boucle("_F_PowerStorage_Discharge", 4); v = .45 + .75 * np.exp(-1.6 * temps(3.6)); pose(y, coupe(vitesse(d, v) * np.exp(-1.1 * temps(3.6))[:, None], 0, None, .004, 1.4), .05, 1)
    for i in range(2): pose(y, lit("_F_HadronCollider_Explosions_LightningBolts0%d" % (2 * k + i + 1), -2), .02 + .16 * i, 6 - 4 * i, (.4, -.4)[i])
    return coupe(y, 0, T, .002, .8)
def a_arc(k):
    y = vide(1.6); pose(y, lit("_F_PowerStorage_LightningBolts0%d" % (k + 1), [0, 1, -1, 2, -2, .5][k]), 0)
    pose(y, eq(coupe(lit("F_Portal_Idle_OS_Electricity_0%d_M" % (k + 1)), 0, 1.4, .01, .5), ("h", 500)), .02, 0); return coupe(y, 0, 1.6, .001, .4)
ACC = [
 dict(titre="Sous tension", genre="boucle", f=a_tension, vol=-29, piece="Tours de condensateurs et câbles haute tension", quand="Dès que la machine a du courant, même au repos", jeu="Stockage d’énergie, poteau électrique, portail", montre="tension", portee=40),
 dict(titre="Cœur en marche", genre="boucle", f=a_marche, vol=-23, piece="Anneaux, boule et ventilateur", quand="Pendant la production ; monte et descend avec la vitesse des anneaux", jeu="Accélérateur de particules (fond et anneaux), hyper tube", montre="anneaux", portee=150),
 dict(titre="Les tiges se relèvent", genre="demarrage", f=a_leve, vol=-20, piece="Les 8 tiges télescopiques", quand="Au démarrage : les coulisses rentrent (1,5 s), les tiges se lèvent (1,5 s), verrouillage", jeu="Amplificateur d’énergie extraterrestre (vérins), stockage d’énergie (ouverture)", montre="tiges", portee=100),
 dict(titre="Le champ s’allume", genre="demarrage", f=a_champ, vol=-19, piece="La boule", quand="Tiges verrouillées, à 3 s : les anneaux partent", jeu="Portail (mise en chauffe), amplificateur", montre="boule", portee=150),
 dict(titre="Passage d’un anneau", genre="mouvement", f=a_anneau, var=4, vol=-27, piece="Les deux grands anneaux", quand="À chaque demi-tour, plus fort quand ils vont vite", jeu="Portail (souffles), pompe à pétrole (balancier)", montre="anneaux", cale=1.1, portee=60),
 dict(titre="La charge se forme", genre="mouvement", f=a_charge, var=3, vol=-21, piece="La boule et les anneaux", quand="Au pic de chaque cycle, quand les anneaux ralentissent d’un coup", jeu="Portail (sortie), accélérateur (éclairs), stockage d’énergie (décharge)", montre="boule", portee=100),
 dict(titre="Les tiges se reposent", genre="arret", f=a_pose, vol=-21, piece="Les 8 tiges télescopiques", quand="À l’arrêt, anneaux immobiles : les tiges s’abaissent, les coulisses touchent la boule", jeu="Stockage d’énergie (fermeture), amplificateur (vérins)", montre="tiges", portee=100),
 dict(titre="Arc sur un isolateur", genre="detail", f=a_arc, var=6, vol=-27, piece="Isolateurs des 4 pylônes et des tours", quand="Au hasard, toutes les 2 à 6 s, dès qu’il y a du courant", jeu="Stockage d’énergie (éclairs), portail", montre="tension", portee=40)]

# ---------------------------------------------------------------- Refroidisseur
def r_pompe(T=30):
    y = eq(boucle("Water_Pump_Rework_PumpStartUpLoop", T, 3, 4), (55, -4, .7)) * vie(T, 2, 6, 11)                         # pompe à eau du jeu, plus petite
    y += eq(boucle("_F_PipePumpRemake_PipePump_Producing_Engine", T), (900, 3, 1)) * db(9) * pales(T, 4 * 5, .4)                 # moteur et sa petite hélice : 4 tours/s, 5 pales
    y += boucle("Water_Pump_Rework_Rattle", T, 2) * db(-7) * vie(T, 4, 5, 12); return y
def r_echangeur(T=30):
    y = boucle("Pipeline_Loop_Water_V2_3", T, -2) * db(-2) * vie(T, 3, 5, 13) + boucle("_F_BlenderFinal_BlenderResidue", T, -1) * vie(T, 3, 7, 14)
    y += boucle("Pipeline_Loop_Water_V2_4", T, -4) * db(-4) * vie(T, 3, 6, 15); return y
def _ventil(T): return boucle("F_HyperTube_TurbineWind", T, 1) * vie(T, 2, 7, 16) + eq(boucle("F_HyperTube_TurbineClothesWindLoop", T, -1), (1200, 2, 1)) * db(2) + boucle("Foundry_ExhaustLoop", T, 2) * db(-12)
def r_ventil(T=30): return _ventil(T) * pales(T, 2 * 7, .5)                                                                      # 2 tours/s, 7 pales
def r_demarre(T=7):
    y = vide(T); s = monte(T, .35)
    pose(y, coupe(lit("_F_Packager_InGameActivate01", -1), 0, 1.7), 0, 12)                                                       # contacteur
    pose(y, vitesse(r_pompe(20), V(s)) * (s ** 1.2)[:, None], 0, 3); ph = np.cumsum(14 * s) / FE
    pose(y, vitesse(_ventil(20), V(s)) * (s ** 1.6 * (.5 + .5 * (.5 + .5 * np.cos(2 * np.pi * ph))))[:, None], 0, 1)                    # pales qui accélèrent
    pose(y, coupe(lit("_F_Packager_InGameUnPackingResidue", -3), 0, None, .05, .4), .9, -1); return y * courbe(T, (0, 1), (5, 1), (T, 0))
def r_arret(T=9):
    y = vide(T); s = descend(T); pose(y, coupe(lit("_F_Packager_InGameDeActivate01", -2), .3, 1.7), 0, 9)
    pose(y, vitesse(r_pompe(20), V(s)) * (np.exp(-1.0 * temps(T)))[:, None], 0, 3)                                                 # la pompe freinée par l'eau s'arrête avant
    ph = np.cumsum(14 * s) / FE; pose(y, vitesse(_ventil(20), V(s)) * (s ** 1.3 * (.5 + .5 * (.5 + .5 * np.cos(2 * np.pi * ph))))[:, None], 0, 1)
    pose(y, coupe(lit("Water_Pump_Rework_WaterEffectsEnd"), .5, 6, .3, 2), .3, 4); return y * courbe(T, (0, 1), (6.5, 1), (T, 0))
def r_glace(k):
    T = 3.2; y = vide(T); g = coupe(lit("_F_ResourceSink_Debris0%d" % [1, 2, 3, 2][k], [4, 5, 4, 7][k]), .3, 3.2, .02, .6)
    pose(y, eq(g, (90, -8, .8), (3500, 5, .9)), 0); r = np.random.default_rng(k)                                                    # broyeur du jeu, plus aigu et moins terreux
    for i in range(3): pose(y, eq(coupe(lit("SFX_B_Miner_Drilling_EarthCrack_M_0%d" % (1 + (i + k) % 2), 9 + 2 * i), 0, .6), ("h", 600)), .12 + .35 * i + .2 * r.random(), -5 - 2 * i, r.uniform(-.5, .5))
    for i in range(7): c = lit("Miner_Rework_StoneShoot_Loop", 5 + r.integers(0, 4)); a = [.95, 1.75, 2.95, 4.55][r.integers(0, 4)]; pose(y, coupe(c, a * .7, a * .7 + .35, .002, .2), .5 + 1.7 * r.random(), -2 - 6 * r.random(), r.uniform(-.7, .7))
    return coupe(y, 0, T, .002, .6)
def r_brume(k):
    T = 3.0; y = vide(T); pose(y, coupe(lit(["B_OilRefinary_Rework_SteamMedium", "B_OilRefinary_Rework_SteamMedium02", "B_OilRefinary_Rework_SteamMedium03", "B_OilRefinary_Rework_SteamMedium02"][k], [-2, -3, -1, -5][k]), 0, None, .12, .5), 0)
    pose(y, eq(coupe(lit("_F_AlienOverclocking_OneShot_Air_0%d" % (k + 1), -7), 0, 2.8, .25, 1.2), ("b", 5000)), .1, -9); return coupe(y, 0, T, .05, .8)
REF = [
 dict(titre="Pompe de circulation", genre="boucle", f=r_pompe, vol=-25, piece="La pompe et son petit ventilateur, à l’avant", quand="Pendant la production", jeu="Extracteur d’eau (en plus petit), pompe de pipeline", montre="pompe", portee=80),
 dict(titre="Liquide dans l’échangeur", genre="boucle", f=r_echangeur, vol=-28, piece="La cuve couchée et ses tuyaux", quand="Pendant la production", jeu="Pipelines d’eau, mixeur", montre="echangeur", portee=40),
 dict(titre="Ventilateurs", genre="boucle", f=r_ventil, vol=-26, piece="Les 2 grands ventilateurs", quand="Pendant la production ; on entend les 7 pales passer", jeu="Turbine de l’hyper tube, fonderie", montre="ventilateurs", portee=60),
 dict(titre="Démarrage", genre="demarrage", f=r_demarre, vol=-22, piece="Pompe puis ventilateurs", quand="Contacteur, la pompe s’amorce, les pales accélèrent comme à l’image", jeu="Conditionneur (mise en route), extracteur d’eau", montre="pompe+ventilateurs", portee=80),
 dict(titre="Arrêt", genre="arret", f=r_arret, vol=-23, piece="Pompe puis ventilateurs", quand="La pompe s’arrête en premier, les pales finissent sur leur élan", jeu="Conditionneur (arrêt), extracteur d’eau", montre="pompe+ventilateurs", portee=80),
 dict(titre="Glace broyée", genre="detail", f=r_glace, var=4, vol=-23, piece="La trémie à glace et son concasseur", quand="Au début de chaque cycle, puis au hasard", jeu="Broyeur AWESOME (débris, en plus aigu), foreuse (craquements)", montre="tremie", portee=50),
 dict(titre="Bouffée de brume froide", genre="detail", f=r_brume, var=4, vol=-28, piece="Les 2 sorties de brume", quand="Au hasard, toutes les 5 à 12 s en marche", jeu="Raffinerie (vapeur, en plus doux)", montre="brume", portee=40)]

# ---------------------------------------------------------------- Foreuse laser
def f_tour(T=30):
    y = boucle("Miner_Shared_Rework_Engine_Loop_LowRattle", T, -2) * vie(T, 2.5, 6, 21) + boucle("Miner_Shared_Rework_Engine_Loop_Turbine_Whirr", T, -3) * db(1) * vie(T, 3, 7, 22)
    y += eq(boucle("F_PowerPole_Hum_Downmixed", T), (100, 4, .5), (200, 4, .4)) * db(1) * vie(T, 2, 5, 23) + boucle("Miner_Shared_Rework_Engine_Loop_Turbine", T, -5) * db(-8); return y
def f_rayons(T=30):
    y = eq(boucle("F_APB_MainLaser_Producing_Loop", T), (8000, -5, .8)) * vie(T, 2, 5, 24) + boucle("F_APB_MainLaser_Powered", T, -2) * db(1) * pales(T, 1.2 * 3, .3)       # lentilles : 1,2 tour/s, 3 griffes
    y += eq(boucle("F_Portal_Electricity_Bursts_Loop", T, 1), ("h", 700)) * db(-5) * vie(T, 4, 2.5, 25); return y
def f_roche(T=30):
    y = boucle("Miner_Shared_GroundLoop", T, -2) * vie(T, 3, 5, 26) + boucle("F_Generator_Biomass_LavaFire_Downmixed", T, -2) * db(7) * vie(T, 3, 6, 27)
    y += boucle("Miner_Rework_StoneShoot_Loop", T, -1) * db(4) + boucle("B_Pump_Oil_Liquid_Bubbles_02", T, -5) * db(-9) * vie(T, 5, 4, 28); return y
def f_allume(T=7.5):
    y = vide(T); D = 1.2; s = monte(T, .2)                                                      # 0 à 1,2 s : les condensateurs se chargent ; 1,2 s : les 4 rayons partent
    c = lit("F_APB_InitializeLaser_Stinger_V2"); h = coupe(vitesse(boucle("F_APB_MainLaser_Powered", 4), np.interp(temps(D + .05), [0, D], [.45, 1.5])), 0, None, .1, .03); pose(y, h * np.linspace(.05, 1, len(h))[:, None] ** 1.5, 0, 6)
    pose(y, coupe(lit("_F_Packager_InGameActivate01", -4), 0, 1.0), 0, 9)
    pose(y, coupe(c, 0, 4.6, .002, 2.5), D); pose(y, coupe(lit("APB_Laser_PlayerImpact_Launch_02", 1), 0, 2.6, .002, 1), D, -7)
    r = f_rayons(12); pose(y, r[ech(D):ech(T)] * courbe(T - D, (0, 0), (.05, 1), (1, .8)), D, 2)
    g = f_roche(12); pose(y, g[:ech(T - D - .15)] * courbe(T - D - .15, (0, 0), (.8, 1)), D + .15, 0)
    pose(y, vitesse(f_tour(20), V(s)) * s[:, None], 0, 2); return y * courbe(T, (0, 1), (5.5, 1), (T, 0))
def f_eteint(T=8):
    y = vide(T); s = descend(T); pose(y, coupe(lit("F_Portal_NoPower_Deactivate", 1), .1, 2.6, .002, .8), 0)                      # les rayons se coupent
    d = vitesse(boucle("F_APB_MainLaser_Powered", 4), np.interp(temps(1.4), [0, 1.4], [1.1, .35])); pose(y, coupe(d, 0, None, .005, 1.2), 0, 7)
    pose(y, vitesse(f_tour(20), V(s)) * (s ** 1.4)[:, None], 0, 5)
    k = lit("B_Smelter_Offline_Exhaust-ticks"); pose(y, k[:ech(7)] * courbe(min(7, len(k) / FE), (0, 0), (1, 1), (7, .3)), .8, 24)                          # la roche et le métal qui refroidissent
    pose(y, coupe(boucle("F_Generator_Biomass_LavaFire_Downmixed", 7, -3) * np.exp(-.7 * temps(7))[:, None], 0, None, .01, 1), 0, 6); return y * courbe(T, (0, 1), (5.5, 1), (T, 0))
def f_eclat(k):
    T = 3.0; y = vide(T); r = np.random.default_rng(40 + k); pose(y, coupe(lit("SFX_B_Miner_Drilling_EarthCrack_M_0%d" % (1 + k % 2), [-2, -3, 1, 0][k]), 0, None, .002, .3), 0)
    pose(y, coupe(lit("_F_FrackingDebris_NodeExplosion0%d" % (k + 1), 1), .18, 2.6, .002, 1), .01, -4)
    for i in range(6): a = [.95, 1.75, 2.95, 4.55][r.integers(0, 4)]; pose(y, coupe(lit("Miner_Rework_StoneShoot_Loop", -2), a * 1.12, a * 1.12 + .5, .002, .25), .15 + 1.8 * r.random(), 1 - 7 * r.random(), r.uniform(-.7, .7))
    return coupe(y, 0, T, .001, .6)
def f_minerai(k):
    T = 2.6; y = vide(T); pose(y, eq(coupe(lit("_F_ResourceSink_Debris0%d" % [4, 3, 1][k], [2, 1, 3][k]), .25, 2.7, .03, .9), (60, -5, .7)), 0)
    pose(y, coupe(lit("B_Miner_Load_Pipe", [-2, 0, 1][k]), 0, None, .01, .3), .05, -7); return coupe(y, 0, T, .01, .7)
FOR = [
 dict(titre="Tour à bobines", genre="boucle", f=f_tour, vol=-25, piece="Bobines, condensateurs et bloc moteur", quand="Pendant la production", jeu="Foreuse Mk.2 (moteur et turbine, plus graves), poteau électrique", montre="tour", portee=100),
 dict(titre="Les 4 rayons", genre="boucle", f=f_rayons, vol=-25, piece="Rayons et lentilles tournantes", quand="Pendant la production ; la pulsation suit les lentilles", jeu="Amplificateur d’énergie extraterrestre (laser principal), portail", montre="rayons", portee=80),
 dict(titre="Roche en fusion", genre="boucle", f=f_roche, vol=-25, piece="Le point de forage, sous la tour", quand="Pendant la production", jeu="Foreuse (sol et cailloux), générateur à biomasse (lave)", montre="sol", portee=60),
 dict(titre="Allumage", genre="demarrage", f=f_allume, vol=-19, piece="Condensateurs, puis les 4 rayons", quand="Charge pendant 1,2 s, les rayons partent, la roche fond", jeu="Amplificateur (démarrage du laser), foreuse", montre="tour+rayons+sol", portee=100),
 dict(titre="Le minerai sort", genre="mouvement", f=f_minerai, var=3, vol=-27, piece="La sortie vers le convoyeur", quand="Quand du minerai part sur le convoyeur (au plus une fois toutes les 2 s)", jeu="Broyeur AWESOME (débris), foreuse (chargement)", montre="sortie", portee=40),
 dict(titre="Extinction", genre="arret", f=f_eteint, vol=-21, piece="Rayons, lentilles, roche", quand="Les rayons se coupent, les lentilles ralentissent, la roche craque en refroidissant", jeu="Portail (coupure), fonderie à l’arrêt (métal qui refroidit)", montre="tour+rayons+sol", portee=100),
 dict(titre="Éclat de roche", genre="detail", f=f_eclat, var=4, vol=-23, piece="Le point de forage", quand="Au hasard, toutes les 4 à 10 s en marche", jeu="Foreuse (craquements), extracteur de puits", montre="sol", portee=60)]
MACHINES = [("Accumulateur", "Accumulateur", ACC), ("Refroidisseur", "Refroidisseur à fluide", REF), ("ForeuseLaser", "Foreuse laser", FOR)]
