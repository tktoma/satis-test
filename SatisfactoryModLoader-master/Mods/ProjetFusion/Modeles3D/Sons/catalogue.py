"""Catalogue des sons par machine : 5 boucles « en marche », 2 démarrages, 2 arrêts, 3 bruits propres à la machine (23/12).
Chaque son = (titre, ce qu'on entend, fonction(c) qui empile les couches de pf_sons.Son)."""
import numpy as np
GRAVE = [(25, -4), (60, 0), (150, -6), (500, -20), (2000, -40), (15000, -60)]
AIR = [(40, -14), (120, -4), (400, 0), (1200, -6), (4000, -18), (12000, -36)]
VENT = [(30, -3), (120, 0), (400, -8), (1500, -20), (6000, -38), (15000, -55)]
EAU = [(80, -26), (300, -10), (900, -2), (2500, 0), (6000, -6), (12000, -16), (20000, -30)]

def passe(c, cad, g=1, pts=AIR, raide=2.2):
    """Souffle qui passe et repasse (pièce qui tourne lentement)."""
    p = c.phase(cad, .03); return c.bruit(pts) * np.exp(raide * (np.cos(2 * np.pi * p) - 1)) * 1.7 * g * c.w
def flamme(c, g=1, vif=1.0, grave=0, vit=1.0):
    """Grande flamme : souffle grave qui claque et ondule."""
    m = np.clip(1 + .75 * vif * c.bruit([(2 * vit, 0), (9 * vit, 0), (22 * vit, -10), (60 * vit, -40)]), .05, None); b = np.clip(c.bruit([(4, 0), (14, -2), (40, -40)]), 0, None) ** 2
    return (c.bruit([(25, -2 + grave), (70, 0 + grave), (200, -3), (700, -13), (2500, -26), (9000, -42)]) * m + .5 * c.bruit([(200, -8), (900, 0), (3000, -8), (9000, -24)]) * b * vif) * g * c.w
def geiger(c, cad, g=1): return c.grains(cad, "relais", g, 1.6, .5, .5)
def pas(c, cad, corps, g=1, haut=1, **k): return c.coups(cad, corps, g, haut, **k)
def servo(c, t0, d, f0, f1, g=1): return c.glisse(t0, d, f0, f1, g, .9, 12, .5) + c.coup(t0, "relais", g * 1.5) + c.coup(t0 + d, "acier", g * 1.4, 1.6)
def clunk(c, t, g=1, haut=1): return c.coup(t, "acier", 1.6 * g, haut) + c.coup(t + .012, "fonte", 1.8 * g, haut) + c.coup(t + .03, "relais", .7 * g)
def caisse(c, x, f=120, mel=.45, rt=.6, sal=.14): return c.salle(c.caisse(x, f, mel), rt, sal)

M = {}
def machine(nom, titre, idee, corps, boucles, debut, fin, details): M[nom] = dict(titre=titre, idee=idee, corps=corps, boucles=boucles, debut=debut, fin=fin, details=details)
# ---- débuts et fins communs : pièces qui s'ajoutent à la montée ou à la descente de régime
def d_elec(c): return clunk(c, .12) + c.coup(.34, "relais", 1.2)
def d_vapeur(c): return clunk(c, .15, 1.1, .8) + c.pschitt(.3, .8, 2600, .35, .5)
def d_champ(c): return c.coup(.1, "relais", 1.6) + c.boum(.25, .9, 44, .7) + c.glisse(.3, 2.2, 70, 210, .3, 1.1, 10, .4, .9)
def d_moteur(c): return clunk(c, .1, 1.2) + c.coup(.55, "chaine", .8, .6, 4, .09)
def f_elec(c): return clunk(c, .1, 1.1) + c.coup(c.T - 1.5, "acier", .5, .8)
def f_vapeur(c): return c.coup(.1, "acier", 1.4) + c.pschitt(.18, 1.1, 2400, .5, .9)
def f_champ(c): return c.coup(.08, "relais", 1.5) + c.glisse(.1, 1.8, 190, 46, .4, 1.1, 10, .4, .4) + c.boum(1.7, .8, 40, .6)
def f_moteur(c): return clunk(c, .1) + c.coup(c.T - 1.9, "chaine", .9, .5, 5, .16) + c.coup(c.T - .9, "fonte", 1.3)

machine("CentraleFusion", "Centrale à fusion", "Un tore de plasma tenu par des aimants, des pompes et de la vapeur autour.", (70, 1.1, .22), [
 ("Plasma stable", "Accord grave qui bat lentement, souffle derrière", lambda c: c.champ(46, 1, .5) + c.souffle(GRAVE, .8) + c.souffle(AIR, .22)),
 ("Tore à pleine puissance", "Plus dense, grésillement électrique par-dessus", lambda c: c.champ(58, .9, 1.1, rug=.5) + c.faisceau(116, .7, 1300, .3) + c.secteur(.4) + c.souffle(GRAVE, .35)),
 ("Pompes et tuyauterie", "La salle des machines : moteurs, eau, coups de pompe", lambda c: c.moteur(49, .6, .8) + c.tuyau(85, .9) + c.coups(1.5, "cuve", 1.9, 1, sous=.5) + c.champ(38, .3, .4)),
 ("Turbines au loin", "Sifflement doux et ronflement régulier", lambda c: c.siffle(740, .3) + c.siffle(1115, .13) + c.moteur(50, .7, 1) + c.souffle(VENT, .8) + c.champ(40, .4)),
 ("Cœur qui pulse", "Un battement lent, comme une respiration", lambda c: c.champ(42, 1, .3) * (.45 + .75 * (.5 + .5 * np.cos(2 * np.pi * c.phase(.5))) ** 2) + c.coups(.5, "fonte", 1.6, .8, .005, .05) + c.souffle(GRAVE, .6))],
 (d_champ, d_vapeur), (f_champ, f_vapeur), [
 ("Allumage du plasma", 5, "Charge qui monte, claquement, le plasma prend", lambda c: c.glisse(.1, 2.4, 40, 420, .8, .9) * (c.t / 2.5) ** 1.5 + c.boum(2.5, 1.9, 38, 1.1) + c.arcs(3, .35) * c.env(2.4, .01, .3, .5) + c.champ(46, 1) * c.env(2.55, .5, .8, .5)),
 ("Disjonction", 4, "Le plasma s'effondre d'un coup, la structure résonne", lambda c: c.boum(.12, 2, 34, .9) + c.coup(.12, "cuve", 2.4, .7) + c.coup(.2, "tole", 1.4, .6, 5, .11) + c.glisse(.15, 1.4, 260, 30, .6) + c.pschitt(.7, .6, 2000, .5, .8)),
 ("Purge de vapeur", 4, "Longue décharge des échappements", lambda c: c.coup(.08, "acier", 1.3) + c.pschitt(.12, 1.2, 2600, 1.5, .7) + c.tuyau(140, .6) * c.env(.1, .05, 1.5, .5))])

machine("Accumulateur", "Accumulateur magnétique", "Une sphère, des anneaux qui tournent et des arcs entre les pylônes.", (95, .9, .2), [
 ("Champ qui respire", "Bourdonnement magnétique grave, calme", lambda c: c.champ(55, 1, .35) + c.souffle(GRAVE, .6) + passe(c, .25, .3)),
 ("Anneaux qui passent", "À chaque tour, un souffle lourd", lambda c: passe(c, .75, 1, VENT) + passe(c, .5, .5, AIR, 4) + c.champ(41, .7, .5) + c.coups(.75, "fonte", .5)),
 ("Haute tension", "Ronflement de transformateur et arcs qui claquent", lambda c: c.secteur(1, 100, .8, 1) + c.arcs(1.6, .75) + c.champ(50, .5)),
 ("Bobines froides", "Pompe cryogénique régulière et sifflement fin", lambda c: c.siffle(1240, .22, 9) + c.coups(1.25, "cuve", 1, 1.4, sous=.6) + c.vapeur(.18, 2600, 1.25) + c.champ(55, .7)),
 ("Cœur profond", "Très grave, avec un coup sourd toutes les deux secondes", lambda c: c.champ(33, 1.1, .25, rang=(1, 2, 3, 4.03, 6)) + c.coups(.5, "cuve", 1.3, .6) + c.siffle(410, .14) + c.souffle(GRAVE, .7))],
 (d_champ, d_elec), (f_champ, f_elec), [
 ("Décharge d'un pylône", 2.6, "Un gros arc isolé, puis la tôle qui vibre", lambda c: c.arcs(5, 1.5, 22, 2) * c.env(.1, .002, .22, .12) + c.boum(.1, .45, 70, .2) + c.coup(.12, "tole", 1.2, .8)),
 ("Charge pleine", 4, "Montée lente qui se pose sur une note", lambda c: c.glisse(.1, 2.6, 60, 240, .7, 1) * (c.t / 2.7) + c.coup(2.7, "tube", 1.2, .7) + c.coup(2.7, "fonte", 1.8) + c.champ(60, .7) * c.env(2.7, .02, .2, .5)),
 ("Anneau qui se cale", 2.4, "Pièce lourde qui se verrouille", lambda c: c.grince(180, .7, .5, .5) * c.env(.0, .1, .5, .1) + clunk(c, .75, 1.5, .8) + c.coup(.78, "tube", .9, .6))])

machine("CatapulteOrbitale", "Catapulte orbitale", "Un canon à bobines de 44 m : attente, charge, tir.", (62, 1.4, .26), [
 ("Pas de tir en veille", "Vent dans le treillis, transformateurs au pied", lambda c: c.souffle(AIR, .8, .6, .35) + c.souffle(VENT, .7, .5, .3) + c.secteur(.18) + c.siffle(320, .12, 24) + c.coups(.375, "tube", .6, .7, .2, .5)),
 ("Bobines en charge", "Pulsation magnétique qui se répète de bas en haut", lambda c: c.champ(52, .6) + sum(np.roll(c.coups(1, "cuve", 1.5 - .15 * i, .8 + .28 * i, .004, .05), int(i * .16 * 48000)) for i in range(5)) + c.secteur(.3)),
 ("Condensateurs pleins", "Haute tension, sifflement aigu, petits arcs", lambda c: c.secteur(1, 100, .6, 1.3) + c.siffle(1860, .26, 7) + c.siffle(2470, .1, 7) + c.arcs(.9, .6) + c.champ(50, .2)),
 ("Ascenseur de capsule", "Treuil, chaîne et rail qui grince un peu", lambda c: c.moteur(38, .8, .6) + c.coups(6, "chaine", 1.3, .6, .05) + c.grince(210, .4, .25) + c.souffle(VENT, .25)),
 ("Canon armé", "Grésillement tendu, prêt à partir", lambda c: c.faisceau(62, .8, 600, .4) + c.champ(62, .8, 1.6, rug=.6) + c.arcs(.5, .4) + c.souffle(GRAVE, .5))],
 (d_elec, d_champ), (f_elec, f_champ), [
 ("Tir", 5, "Les bobines s'enchaînent de plus en plus vite, départ, tonnerre", lambda c: sum(c.boum(.1 + 1.5 * (1 - (1 - i / 14) ** .5), .6 + .05 * i, 48 + 5 * i, .12) + c.coup(.1 + 1.5 * (1 - (1 - i / 14) ** .5), "cuve", .5, .9 + .06 * i) for i in range(14)) + c.glisse(.1, 1.5, 60, 900, .5) * (c.t / 1.6) ** 2 + c.boum(1.62, 2.6, 32, 1.3) + c.bruit(VENT) * c.env(1.62, .004, .25, .8) * 2.2 + c.bruit(AIR) * c.env(1.61, .002, .05, .18) * 2),
 ("Capsule verrouillée", 2.6, "Mâchoires, vérin, clac final", lambda c: servo(c, .1, .8, 90, 150, .5) + clunk(c, 1.0, 1.3) + clunk(c, 1.32, 1.6, .8) + c.pschitt(1.4, .5, 3400, .05, .2)),
 ("Retombée après le tir", 5, "Métal chaud qui claque, vapeur, derniers arcs", lambda c: c.vapeur(.5, 2400) * c.env(.05, .05, .8, 1.2) + c.coup(.5, "tole", .7, 1.2, 9, .37) + c.arcs(2, .5) * c.env(0, .01, 1.2, .8) + c.champ(44, .7) * c.env(0, .01, .1, .9))])

machine("ChambreIrradiation", "Chambre d'irradiation", "Une cuve blindée derrière des vitres violettes, des pistons, une ventilation.", (110, .7, .2), [
 ("Cuve blindée", "Bourdonnement étouffé derrière des murs épais", lambda c: c.filtre(c.champ(60, 1, .5) + c.moteur(48, .6), 1 / (1 + (c.f / 420) ** 4) ** .5) + c.souffle(VENT, .5)),
 ("Compteur actif", "Le même fond, avec les clics du compteur", lambda c: c.champ(60, .8, .4) + c.souffle(VENT, .5) + geiger(c, 13, .32)),
 ("Pistons et transfert", "Vérins qui poussent à un coup par seconde", lambda c: c.coups(1.125, "acier", 1.1, .8, sous=.7) + c.vapeur(.4, 2800, 1.125, .16) + c.moteur(45, .5) + c.souffle(VENT, .4)),
 ("Lueur violette", "Vibration plus aiguë et presque musicale", lambda c: c.champ(110, .7, .7, (1, 1.5, 2, 3, 4), .35) + c.siffle(880, .1, 10) + c.champ(55, .5, .3) + c.souffle(AIR, .15)),
 ("Extraction d'air", "Les ventilateurs du toit dominent", lambda c: c.ventilo(9, 1, .35) + c.ventilo(6, .5, .3) + c.champ(60, .35) + geiger(c, 4, .18))],
 (d_elec, d_champ), (f_elec, f_moteur), [
 ("Porte blindée", 4, "Moteur, masse qui glisse, verrou très lourd", lambda c: servo(c, .1, 1.9, 60, 78, .8) + c.grains(40, "acier", .25) * c.env(.2, .2, 1.5, .1) + clunk(c, 2.1, 2, .6) + c.coup(2.12, "cuve", 1.6, .6)),
 ("Rafale du compteur", 3, "Le niveau monte puis redescend", lambda c: geiger(c, 90, 1) * np.exp(-((c.t - 1.4) / .55) ** 2) + geiger(c, 10, .4)),
 ("Barre qui descend", 3, "Glissement guidé, plongeon, bulles", lambda c: c.glisse(.1, 1.2, 130, 84, .5) + c.bruit(EAU) * c.env(1.3, .01, .1, .3) * .8 + c.boum(1.3, 1.1, 60, .3) + c.bulles(22, 160, 600, .6) * c.env(1.35, .02, .5, .5))])

machine("Electrolyseur", "Électrolyseur", "Des cuves où le courant fait bouillonner l'eau.", (130, .6, .18), [
 ("Bulles dans les cuves", "Bouillonnement régulier, fond électrique léger", lambda c: c.bulles(34, 220, 1300, .8) + c.secteur(.4) + c.tuyau(120, .4)),
 ("Redresseur", "Le courant domine : ronflement épais", lambda c: c.secteur(1, 100, .7, 1.4) + c.secteur(.3, 300, .6) + c.bulles(10, 260, 900, .3) + c.souffle(VENT, .3)),
 ("Électrodes sous tension", "Bulles fines et étincelles", lambda c: c.bulles(60, 500, 2600, .5, .025) + c.arcs(1.4, .55, 6) + c.secteur(.6, 100, .9, 1)),
 ("Pompe à saumure", "Pompe qui tourne, liquide dans les tuyaux", lambda c: c.moteur(48, .8, .7) + c.tuyau(95, .8, 14) + c.coups(3, "cuve", .5, 1.6, .03) + c.bulles(8, 200, 700, .25)),
 ("Dégazage", "Gaz qui s'échappe par bouffées douces", lambda c: c.vapeur(.7, 3600, .75, .45) + c.bulles(26, 180, 800, .6) + c.secteur(.4) + c.tuyau(150, .3))],
 (d_elec, d_moteur), (f_elec, f_vapeur), [
 ("Grosses bulles", 2.8, "Poche de gaz qui remonte et crève", lambda c: c.bulles(16, 70, 240, 1.2, .11) * c.env(.1, .1, 1, .4) + c.bulles(40, 300, 1200, .4) * c.env(.7, .1, .7, .4)),
 ("Étincelle d'électrode", 1.8, "Claquement sec dans le liquide", lambda c: c.arcs(6, 1.4, 14) * c.env(.1, .002, .1, .06) + c.boum(.1, .8, 90, .12) + c.bulles(40, 300, 1400, .5) * c.env(.15, .02, .3, .3)),
 ("Vidange", 4.5, "La cuve se vide, glouglou à la fin", lambda c: c.coup(.08, "acier", 1.2) + c.tuyau(90, 1, 12) * c.env(.1, .2, 1.8, .6) + c.bruit(EAU) * c.env(.15, .3, 1.5, .5) * .35 + c.bulles(13, 90, 320, 1, .1) * c.env(2.1, .3, .9, .5))])

machine("MachineTri", "Machine de tri", "Trois colonnes, des tamis, des turbopompes et un pont roulant.", (100, .8, .2), [
 ("Atelier complet", "Un peu de tout : moteurs, matière, tuyaux", lambda c: c.moteur(47, .8, .7) + c.tuyau(100, .5) + c.grains(90, "chaine", .3, .7) + c.coups(2, "acier", .5, 1, sous=.5)),
 ("Colonnes", "Gaz et liquide qui montent dans les colonnes", lambda c: c.tuyau(72, 1, 16) + c.bulles(18, 180, 700, .4) + c.vapeur(.2, 3000, .5, .4) + c.moteur(32, .3)),
 ("Turbopompes", "Six hélices rapides, sifflement tenu", lambda c: c.siffle(930, .3) + c.siffle(1395, .14) + c.ventilo(18, .6, .25) + c.moteur(62, .6, .9)),
 ("Tri de la matière", "Grains qui roulent et tamis qui secoue", lambda c: c.grains(320, "chaine", .8, .8, .3) + c.coups(4, "tole", .8, .8, .02) + c.moteur(40, .5)),
 ("Compresseur", "Deux temps bien marqués, échappement", lambda c: c.coups(2.375, "fonte", 1.6, 1.1, .01, .08, .65) + c.vapeur(.5, 2600, 2.375, .14) + c.moteur(47.5, .5, .8) + c.tuyau(90, .3))],
 (d_moteur, d_elec), (f_moteur, f_vapeur), [
 ("Pont roulant", 5, "Le chariot avance sur son rail et s'arrête", lambda c: servo(c, .1, 3.2, 72, 80, .7) + c.coups(3.5, "chaine", .5, .5) * c.env(.3, .2, 2.8, .1) + c.grince(230, .3, .7) * c.env(.4, .2, 2.4, .2) + clunk(c, 3.4, 1.1)),
 ("Vanne qui bascule", 1.8, "Aiguillage rapide entre deux conduits", lambda c: c.coup(.1, "relais", 1.4) + c.pschitt(.14, .7, 3800, .04, .1) + clunk(c, .3, 1.4, 1.2) + c.tuyau(160, .5) * c.env(.3, .05, .3, .4)),
 ("Chute de matière", 3, "Une benne se vide dans la goulotte", lambda c: c.coup(.1, "acier", 1.3) + c.grains(900, "chaine", 1, .5, .2) * c.env(.2, .15, .7, .4) + c.grains(200, "tole", .8, .8) * c.env(.25, .1, .7, .3))])

machine("Refroidisseur", "Refroidisseur", "Un gros compresseur de froid, trois ventilateurs et du givre.", (115, .6, .17), [
 ("Grand ventilateur", "Souffle large et pales bien audibles", lambda c: c.ventilo(12, 1, .5) + c.ventilo(8, .4, .3) + c.moteur(48, .35)),
 ("Compresseur de froid", "Moteur rond et régulier, comme un groupe froid", lambda c: c.moteur(49, 1, .6, .03) + c.coups(8.125, "fonte", .5, 1.4, .01, .06) + c.secteur(.35) + c.souffle(VENT, .4)),
 ("Détente du gaz", "Sifflement froid dans le détendeur", lambda c: c.vapeur(.65, 4600) + c.tuyau(210, .5, 12) + c.moteur(49, .5) + c.siffle(2300, .05, 30)),
 ("Chambre froide", "Discret : ronron et air qui circule", lambda c: c.secteur(.6, 100, 1.3, .3) + c.souffle(AIR, .5, .15) + c.moteur(24.5, .5, 1)),
 ("Pompe et givre", "Pompe lente et petits craquements de glace", lambda c: c.coups(1.5, "cuve", 1, 1.3, sous=.55) + c.moteur(46, .5) + c.grains(5, "verre", .3, .8) + c.souffle(VENT, .5))],
 (d_elec, d_moteur), (f_elec, f_vapeur), [
 ("Purge de givre", 3.5, "Jet d'air, plaques de glace qui tombent", lambda c: c.pschitt(.1, 1, 4200, .7, .3) + c.grains(60, "verre", .9, .7) * c.env(.4, .2, .8, .5) + c.coup(.9, "tole", .6, 1.3, 4, .2)),
 ("Glace qui craque", 2.4, "Fissure lente dans le bloc", lambda c: c.grains(45, "verre", .9, 1.1) * c.env(.1, .4, .3, .3) + c.coup(.6, "bois", 1.4, .8, 3, .09) + c.coup(.85, "verre", 1, .5)),
 ("Vanne de détente", 2, "Clac puis filet de gaz froid", lambda c: c.coup(.1, "acier", 1.4, 1.8) + c.pschitt(.12, .9, 5200, .25, .4) + c.tuyau(240, .5, 14) * c.env(.12, .02, .3, .4))])

machine("CollecteurGaz", "Collecteur de gaz", "Six pistons, une turbine d'aspiration, des cuves.", (105, .6, .17), [
 ("Six pistons", "Cadence serrée de six coups décalés", lambda c: sum(np.roll(c.coups(1.5, "fonte" if i % 2 else "acier", .9, .9 + .07 * i, .008, .08), int(i * 48000 / 9)) for i in range(6)) + c.moteur(45, .45) + c.vapeur(.2, 2600, 9, .3)),
 ("Aspiration", "La machine avale l'air en continu", lambda c: c.souffle(AIR, 1.1, .3) + c.tuyau(64, .6, 7) + c.siffle(520, .32, 22) + c.moteur(45, .3)),
 ("Soufflerie", "Hélice du haut qui tourne, pales lentes", lambda c: c.ventilo(4.875, 1, 1.0, 3) + c.moteur(39, .3) + c.coups(.875, "tole", .5, 1)),
 ("Compresseur fatigué", "Rythme boiteux et tôles qui vibrent", lambda c: c.coups(1.5, "fonte", 2.6, 1, .05, .25, .8) + c.coups(3, "tole", 1, .7, .08, .4) + c.moteur(43, .7, .55, .12) + c.vapeur(.35, 2200, 1.5, .2)),
 ("Gaz dans les cuves", "Écoulement grave et souffle dans les conduits", lambda c: c.tuyau(48, 1, 15) + c.vapeur(.25, 3400, .375, .5) + c.coups(.75, "cuve", .7, .8) + c.moteur(45, .25))],
 (d_moteur, d_vapeur), (f_moteur, f_vapeur), [
 ("Soupape", 2.2, "Trop de pression, ça crache", lambda c: c.coup(.08, "tube", .7, 1.4) + c.pschitt(.1, 1.3, 3600, .5, .15) + c.coup(.85, "acier", 1.1, 1.4)),
 ("Clapet qui bat", 2, "Claquements rapides qui ralentissent", lambda c: sum(c.coup(.1 + .055 * i ** 1.35, "tole", 1.1 * .9 ** i, 1.3) for i in range(11)) + c.tuyau(90, .5) * c.env(.05, .05, .5, .4)),
 ("Bourrasque avalée", 4, "Rafale de vent aspirée dans la tour", lambda c: c.bruit(AIR) * np.exp(-((c.t - 1.5) / .7) ** 2) * 1.2 + c.tuyau(64, 1) * np.exp(-((c.t - 1.8) / .8) ** 2) + c.siffle(560, .3, 25) * np.exp(-((c.t - 1.7) / .5) ** 2))])

machine("Cheminee", "Cheminée torchère", "Une flamme en haut d'un long conduit.", (48, 1.3, .2), [
 ("Torchère", "Grande flamme qui ondule", lambda c: flamme(c, 1) + c.tuyau(42, .4, 6)),
 ("Petite flamme", "Feu bas, plus doux", lambda c: flamme(c, .8, .3, -8) + c.vapeur(.3, 1900) + c.bulles(6, 300, 900, .1)),
 ("Tirage du conduit", "On entend surtout la colonne d'air", lambda c: c.tuyau(41, 1, 22, 9) + c.souffle(VENT, .25, .4) + flamme(c, .15, .7)),
 ("Flamme dans le vent", "La flamme claque comme une voile", lambda c: flamme(c, 1.1, 2.2, 4, .5) + c.souffle(VENT, .5, .8, .4) + c.coups(.5, "tole", .5, .6, .3, .6)),
 ("Gaz et brûleur", "Le gaz siffle avant de brûler", lambda c: c.vapeur(.55, 2900) + flamme(c, .7, .8) + c.siffle(1480, .05, 40) + c.tuyau(60, .4))],
 (d_vapeur, d_elec), (f_vapeur, f_moteur), [
 ("Allumage", 3.6, "Étincelles, puis le gaz prend d'un coup", lambda c: c.vapeur(.35, 3000) * c.env(.05, .1, .9, .1) + c.arcs(9, .8, 5) * c.env(.35, .01, .5, .05) + c.boum(1.05, 2, 42, .5) + flamme(c, 1.6) * c.env(1.05, .03, .5, .9)),
 ("Retour de flamme", 2.6, "Bouffée lourde qui descend dans le conduit", lambda c: c.boum(.1, 2.2, 36, .6) + flamme(c, 1.8, 1.4) * c.env(.08, .01, .15, .4) + c.coup(.14, "cuve", 1.6, .6) + c.tuyau(38, 1, 14) * c.env(.2, .05, .3, .7)),
 ("Tôle qui claque", 2, "Le conduit se dilate", lambda c: c.coup(.1, "tole", 1.7, .6) + c.coup(.42, "tole", .9, .75) + c.coup(.98, "tube", .5, .6) + c.coup(1.1, "tole", .5, .9))])

machine("PiegeMagnetique", "Piège magnétique", "Il retient quelque chose de dangereux : calme, mais jamais rassurant.", (85, .8, .2), [
 ("Confinement stable", "Bourdonnement tenu, rassurant", lambda c: c.champ(65, 1, .3, rug=.2) + c.secteur(.35) + c.souffle(GRAVE, .4)),
 ("Bobines serrées", "Accord plus tendu, battement rapide", lambda c: c.champ(73, 1, 2.4, (1, 1.06, 2, 3.02, 4.1), .45) + c.secteur(.5, 100, .8, 1) + c.souffle(GRAVE, .3)),
 ("Pompe à vide", "Petite pompe régulière à côté du champ", lambda c: c.coups(3.25, "cuve", 1.5, 1.8, .01, .05, .6) + c.moteur(52, .6, .8) + c.champ(65, .4) + c.vapeur(.25, 3200, 3.25, .2)),
 ("Quelque chose bouge", "Le champ vacille et gronde par moments", lambda c: c.champ(49, 1, .9, (1, 1.41, 2, 2.83, 4), .5) * (1 + c.lent(.7, .55)) + c.faisceau(49, .3, 420, .8) + c.coups(.375, "cuve", .8, .55, .2, .4)),
 ("Ronde lente", "Un souffle grave fait le tour du tore", lambda c: passe(c, .375, .9, VENT, 1.6) + c.champ(58, .8, .4) + c.siffle(690, .07, 16) * (.6 + .4 * np.cos(2 * np.pi * c.phase(.375))))],
 (d_champ, d_elec), (f_champ, f_elec), [
 ("Vibration anormale", 4, "Le champ décroche, l'acier tremble", lambda c: c.champ(65, 1, 5, rug=.9) * c.env(.05, .8, 1.4, .5) + c.coups(13, "tole", .7, .7, .06, .4) * c.env(.7, .5, .8, .3) + c.arcs(3, .5) * c.env(1, .2, .8, .3)),
 ("Capture", 2.6, "Aspiration puis verrouillage du champ", lambda c: c.glisse(.05, .8, 420, 66, .7, .8) + c.bruit(AIR) * np.exp(-((c.t - .75) / .2) ** 2) * .9 + c.boum(.86, 1.8, 46, .5) + c.champ(65, .9) * c.env(.86, .02, .4, .5)),
 ("Avant l'explosion", 4, "Plus de courant : le champ lâche et tout s'emballe", lambda c: c.coup(.08, "relais", 1.6) + c.glisse(.15, 3.2, 50, 520, .9, .7, 16, .5) * (.25 + c.t / 3.4) + c.coups(9, "acier", .8, .8, .1, .4) * c.env(.6, 1.5, 1.2, .02) + c.arcs(8, .8, 10) * c.env(.8, 1.6, .9, .02))])

machine("TourRefroidissement", "Tour de refroidissement", "De l'eau qui tombe dans une grande tour ouverte.", (40, 1.6, .28), [
 ("Pluie dans la tour", "Averse régulière et grande résonance", lambda c: c.bruit(EAU) * (1 + c.lent(1, .12)) * 1 + c.bulles(70, 500, 2400, .5, .015) + c.tuyau(33, .25, 5)),
 ("Tirage de la tour", "L'air monte, l'eau reste derrière", lambda c: c.tuyau(29, 1, 9, 8) + c.souffle(VENT, .7, .3) + c.bruit(EAU) * .22),
 ("Cascade lourde", "Gros débit au pied de la tour", lambda c: c.bruit([(60, -8), (200, 0), (700, -1), (2000, -5), (6000, -14), (16000, -30)]) * (1 + c.lent(3, .2)) + c.bulles(45, 120, 600, .5) + c.souffle(GRAVE, .4)),
 ("Pompes au pied", "Les moteurs de pompe, l'eau au second plan", lambda c: c.moteur(48.5, 1.2, .6) + c.tuyau(82, .3) + c.bruit(EAU) * .35 + c.coups(1.25, "cuve", 1.4, 1.2, sous=.5)),
 ("Vapeur qui s'élève", "Souffle doux et goutte à goutte", lambda c: c.vapeur(.3, 1100) + c.souffle(VENT, .8, .45, .4) + c.bulles(5, 700, 2200, .4, .035))],
 (d_moteur, d_vapeur), (f_moteur, f_vapeur), [
 ("Arrivée d'eau", 4, "La vanne s'ouvre, l'eau tombe", lambda c: c.grince(170, .5, .5, .7) * c.env(0, .1, .8, .1) + clunk(c, .8, .9) + c.tuyau(75, 1) * c.env(.8, .5, 1, .7) + c.bruit(EAU) * c.env(1.2, .9, .8, .6) * .9),
 ("Bouffée de vapeur", 3.5, "Grosse masse d'air chaud qui sort", lambda c: c.bruit(VENT) * np.exp(-((c.t - 1.1) / .6) ** 2) * 1.6 + c.vapeur(.7, 1300) * np.exp(-((c.t - 1.4) / .7) ** 2)),
 ("Coup de bélier", 2.4, "Le tuyau cogne quand la vanne se ferme", lambda c: c.coup(.1, "cuve", 2.2, .8, 5, .19) + c.boum(.1, 1.6, 50, .25) + c.tuyau(75, .6) * c.env(.1, .02, .2, .4))])

machine("TurbineVapeur", "Turbine à vapeur", "Une ligne d'arbre lancée à pleine vitesse.", (90, .7, .18), [
 ("Pleine charge", "Sifflement franc, grondement dessous", lambda c: c.siffle(1500, .32) + c.siffle(750, .25) + c.moteur(50, .9, .7) + c.vapeur(.25, 3000) + c.souffle(GRAVE, .5)),
 ("Régime doux", "Même turbine, plus ronde et moins aiguë", lambda c: c.siffle(560, .3) + c.siffle(1120, .09) + c.moteur(37.5, .9, 1) + c.souffle(VENT, .7)),
 ("Alternateur", "Ronflement électrique épais", lambda c: c.secteur(1, 100, .7, 1.2) + c.moteur(50, .7, .8, impair=.5) + c.siffle(1200, .08) + c.souffle(VENT, .3)),
 ("Arrivée de vapeur", "Vapeur sous pression dans les tuyères", lambda c: c.vapeur(.9, 2700) + c.tuyau(130, .6, 12) + c.siffle(980, .12, 30) + c.moteur(50, .5)),
 ("Paliers lourds", "On sent l'arbre tourner, trois coups par seconde", lambda c: c.coups(3, "fonte", 1.2, .9, .01, .08, .4) + c.moteur(48, .9, .6, .08) + c.siffle(720, .16) + c.souffle(GRAVE, .6))],
 (d_vapeur, d_moteur), (f_vapeur, f_moteur), [
 ("Soupape de sécurité", 3, "Jet puissant, coupé net", lambda c: c.coup(.08, "acier", 1) + c.pschitt(.1, 1.4, 2300, 1.3, .08) + c.siffle(1300, .3, 60) * c.env(.1, .05, 1.2, .08) + clunk(c, 1.45, 1.1, 1.3)),
 ("Purge des condensats", 3, "Eau et vapeur crachées par à-coups", lambda c: sum(c.pschitt(.1 + .42 * i, .9 - .1 * i, 1900, .06, .13) + c.bruit(EAU) * c.env(.12 + .42 * i, .02, .08, .12) * .6 for i in range(5))),
 ("L'arbre grogne", 3.6, "Passage d'une vitesse critique, tout vibre", lambda c: c.glisse(.05, 3.2, 26, 58, 1, .55, 22, .5) * np.exp(-((c.t - 1.7) / .8) ** 2) * 1.4 + c.coups(16, "tole", .6, .8, .05, .3) * np.exp(-((c.t - 1.7) / .45) ** 2))])

machine("ForeuseLaser", "Foreuse laser", "Quatre têtes laser qui mangent la roche.", (100, .7, .18), [
 ("Faisceau continu", "Grésillement tenu, moteurs en fond", lambda c: c.faisceau(95, .9, 1100, .3) + c.moteur(47, .6) + c.souffle(GRAVE, .5)),
 ("Faisceau et roche", "Le laser plus les éclats qui tombent", lambda c: c.faisceau(82, .7, 900, .5) + c.grains(160, "bois", .55, 2.2, .5) + c.grains(40, "chaine", .25, .5) + c.moteur(47, .5) + c.vapeur(.18, 2400)),
 ("Quatre têtes", "Quatre faisceaux un peu décalés qui battent", lambda c: sum(c.faisceau(f, .6, 700 + 330 * i, .25) for i, f in enumerate((88, 89.25, 132, 133.5))) + c.moteur(44, .25) + c.souffle(GRAVE, .2)),
 ("Refroidissement des têtes", "Pompes et ventilateurs, le laser en retrait", lambda c: c.ventilo(9.5, .7, .35) + c.moteur(48, .6) + c.tuyau(130, .5) + c.faisceau(95, .22, 900, .3)),
 ("Roche en fusion", "Bouillonnement épais et crépitement", lambda c: c.bulles(12, 60, 210, .9, .1) + c.vapeur(.35, 1900) + c.arcs(1.5, .3, 4, -6) + c.faisceau(70, .4, 600, .4) + c.souffle(GRAVE, .6))],
 (d_elec, d_champ), (f_elec, f_vapeur), [
 ("Tir du laser", 2.6, "Charge courte, impact, grésillement", lambda c: c.glisse(.05, .6, 120, 1100, .5, .6) * (c.t / .65) ** 2 + c.boum(.66, 1.6, 55, .3) + c.faisceau(110, 1.1, 1500, .6) * c.env(.66, .005, .5, .4) + c.grains(200, "bois", .6, 2) * c.env(.7, .02, .4, .4)),
 ("Roche qui éclate", 2.6, "Craquement, bloc qui casse, débris", lambda c: c.coup(.1, "bois", 2, .7) + c.boum(.12, 1.8, 48, .3) + c.grains(500, "bois", 1, 1.6) * c.env(.12, .004, .1, .35) + c.grains(60, "bois", .6, 2.4) * c.env(.5, .1, .5, .4)),
 ("Tête qui se replace", 2, "Servomoteur et butée", lambda c: servo(c, .1, .55, 140, 260, .7) + servo(c, .95, .3, 250, 170, .5) + c.pschitt(1.3, .4, 3600, .03, .12))])

machine("ExtracteurLaser", "Extracteur laser", "Le même laser, mais au fond d'un puits de fluide.", (75, .9, .22), [
 ("Laser dans le puits", "Faisceau étouffé, résonance du forage", lambda c: c.filtre(c.faisceau(76, 1, 800, .3), c.reso([(76, 5, 1), (152, 6, .8), (228, 7, .6), (410, 7, .5), (780, 6, .35)], .1)) * 1.6 + c.tuyau(38, .7, 12) + c.moteur(47, .4)),
 ("Pompage", "Deux coups par seconde, fluide aspiré", lambda c: c.coups(1.125, "cuve", 1.4, .9, .01, .08, .7) + c.tuyau(70, .8, 14) * (.6 + .5 * np.cos(2 * np.pi * c.phase(1.125))) + c.moteur(45, .5)),
 ("Fluide qui monte", "Écoulement épais dans la colonne", lambda c: c.tuyau(55, 1, 18) + c.bulles(16, 90, 420, .6, .08) + c.moteur(46, .35)),
 ("Faisceau pulsé", "Impulsions laser rapides et régulières", lambda c: c.faisceau(110, 1, 1300, .3) * np.clip(1.4 * np.exp(-((c.phase(5, 0) % 1) / .28)), .05, 1.2) + c.coups(5, "fonte", .5, 1.3, .004, .05) + c.moteur(47, .5) + c.souffle(GRAVE, .5)),
 ("Boue qui bout", "Grosses bulles visqueuses et vapeur", lambda c: c.bulles(9, 55, 170, 1, .13) + c.bulles(20, 160, 500, .35) + c.vapeur(.25, 1600) + c.faisceau(76, .3, 600, .4) + c.souffle(GRAVE, .5))],
 (d_elec, d_moteur), (f_vapeur, f_moteur), [
 ("Jaillissement", 3.6, "Le fluide arrive sous pression", lambda c: c.boum(.3, 1.4, 45, .4) + c.tuyau(60, 1.3, 10) * c.env(.1, .4, 1, .6) + c.bruit(EAU) * c.env(.35, .05, .9, .5) * .7 + c.bulles(30, 100, 500, .7) * c.env(1, .3, .8, .5)),
 ("Clapet de puits", 2, "Lourd, au fond du trou", lambda c: c.coup(.1, "cuve", 2, .7) + c.coup(.13, "fonte", 1.8, .8) + c.coup(.62, "cuve", .7, .72) + c.tuyau(44, .6, 16) * c.env(.1, .02, .2, .7)),
 ("Recalage du laser", 2.2, "La tête s'aligne puis redonne un coup", lambda c: servo(c, .08, .5, 190, 130, .6) + c.coup(.75, "relais", 1.4) + c.faisceau(100, .9, 1200, .5) * c.env(.95, .02, .35, .2) + c.boum(.95, .9, 58, .2))])

def modules_foreuse(nom, titre, idee, cad, extra, boucles, details): machine(nom, titre, idee, (140, .45, .14), boucles, (d_moteur, d_elec), (f_moteur, f_elec), details)
modules_foreuse("ModuleForeuse", "Module de foreuse Mk1", "Un tamis monté sur ressorts, 3 secousses par seconde.", 3.25, None, [
 ("Tamis à vide", "Secousse nette et tôle qui vibre", lambda c: c.coups(3.25, "tole", 1, .9, .01, .1, .7) + c.moteur(39, .5, .7)),
 ("Tamis chargé", "Le minerai saute sur la grille", lambda c: c.grains(420, "chaine", .8, .55, .2) * (.55 + .6 * np.exp(-((c.phase(3.25, 0) % 1) / .3))) + c.coups(3.25, "tole", .7, .8, .02, .1, .7) + c.moteur(39, .4)),
 ("Moteur à balourd", "Moteur qui secoue tout le châssis", lambda c: c.moteur(26, 1, .5, .1) * (1 + .5 * np.cos(2 * np.pi * c.phase(3.25))) + c.coups(6.5, "acier", .4, .9, .03)),
 ("Ressorts", "Couinement discret à chaque aller-retour", lambda c: c.grince(520, .4, 3.25, .13) + c.coups(3.25, "fonte", 1.1, 1.1, .01, .08, .8) + c.moteur(39, .4)),
 ("Goulotte", "La matière glisse et tombe en continu", lambda c: c.grains(700, "bois", .8, 2.4, .5) + c.grains(120, "tole", .3, 1.1, .5) + c.moteur(39, .45) + c.coups(3.25, "fonte", .5))], [
 ("Pierre coincée", 2.2, "Coup sec, le tamis force puis repart", lambda c: c.coup(.1, "acier", 1.9, 1.1) + c.glisse(.12, .7, 46, 30, .9, .5) + c.grince(300, .7, 1.6, .5) * c.env(.15, .05, .5, .05) + clunk(c, .9, 1.4) + c.grains(300, "chaine", .5, .6) * c.env(.9, .02, .3, .3)),
 ("Paquet de minerai", 2.4, "Une charge tombe sur la grille", lambda c: c.coup(.1, "tole", 1.5, .6) + c.grains(900, "chaine", 1, .5) * c.env(.1, .02, .25, .4) + c.boum(.1, .8, 60, .18)),
 ("Accroche à la foreuse", 2.2, "Le module se verrouille sur la machine", lambda c: servo(c, .08, .5, 80, 120, .5) + clunk(c, .7, 1.7, .9) + clunk(c, .95, 1.2, 1.2) + c.coup(1.25, "relais", 1.2, 1, 2, .12))])
modules_foreuse("ModuleForeuseMk2", "Module de foreuse Mk2", "Double tamis plus une tête laser qui balaie.", 4, None, [
 ("Double tamis", "Deux grilles en opposition, cadence rapide", lambda c: c.coups(4, "tole", .9, 1, .01, .1) + np.roll(c.coups(4, "acier", .8, 1.1, .01, .1), 6000) + c.moteur(48, .5, .7)),
 ("Tamis et laser", "La secousse, traversée par le faisceau", lambda c: c.coups(4, "tole", .7, .9, .01, .1, .6) + c.faisceau(120, .6, 1400, .25) * (.6 + .4 * np.cos(2 * np.pi * c.phase(.25))) + c.moteur(48, .4)),
 ("Pluie fine", "Minerai plus petit, plus serré", lambda c: c.grains(1100, "chaine", .7, 1.1, .2) * (.6 + .5 * np.exp(-((c.phase(4, 0) % 1) / .3))) + c.moteur(48, .5) + c.coups(4, "fonte", .7, 1.2, .01)),
 ("Vibreur électrique", "Bourdonnement serré, presque sans choc", lambda c: c.secteur(.8, 50, .6, 1.6) + c.moteur(48, .7, .5, .08) + c.grains(260, "chaine", .3, .9) + c.coups(8, "tole", .25, 1.2)),
 ("Balayage laser", "Le faisceau va et vient, doux", lambda c: c.faisceau(96, .9, 1000, .2) * (.65 + .35 * np.cos(2 * np.pi * c.phase(.25))) + c.siffle(1650, .05) + c.moteur(48, .4) + c.coups(4, "fonte", .4))], [
 ("Balayage qui revient", 2.4, "Le chariot du laser change de sens", lambda c: servo(c, .1, .7, 150, 210, .6) + servo(c, 1.05, .7, 210, 150, .6)),
 ("Bloc fendu au laser", 2.4, "Impulsion, la pierre se fend", lambda c: c.faisceau(130, 1, 1800, .5) * c.env(.05, .02, .4, .05) + c.coup(.5, "bois", 2, .9) + c.grains(500, "bois", .9, 2) * c.env(.5, .005, .1, .35) + c.boum(.5, 1.1, 60, .2)),
 ("Accroche à la foreuse", 2.2, "Verrouillage plus rapide, plus électrique", lambda c: servo(c, .06, .35, 110, 200, .5) + clunk(c, .5, 1.6, 1.1) + c.glisse(.7, .7, 90, 240, .5, .9) + c.coup(1.4, "relais", 1.4))])
modules_foreuse("ModuleForeuseMk3", "Module de foreuse Mk3", "Deux tamis autour d'une colonne magnétique.", 4.375, None, [
 ("Colonne magnétique", "Le champ porte la matière, tamis en dessous", lambda c: c.champ(70, 1, .8) + c.coups(4.375, "tole", .5, 1.1, .01, .08, .6) + c.moteur(52, .4)),
 ("Tamis jumeaux", "Mécanique précise et rapide", lambda c: c.coups(4.375, "acier", .9, 1.3, .006, .06, .8) + c.coups(8.75, "relais", .25, 1, .01) + c.moteur(52.5, .6, .8) + c.champ(70, .35)),
 ("Matière en suspension", "Grains fins qui tournent sans tomber", lambda c: c.grains(1500, "verre", .7, .9, .3) + passe(c, 1.125, .8) + c.champ(70, .5, .5)),
 ("Pleine puissance", "Tout ensemble, dense", lambda c: c.champ(70, .8, 1.6, rug=.5) + c.faisceau(140, .35, 1500, .3) + c.coups(4.375, "tole", .7, .9, .01, .1, .7) + c.grains(700, "chaine", .2, .8) + c.moteur(52, .5)),
 ("Silencieux", "Version discrète et moderne", lambda c: c.champ(70, .8, .3, rug=.15) + c.siffle(840, .08) + c.ventilo(14, .3, .2) + c.coups(4.375, "fonte", .35, 1.3))], [
 ("Impulsion magnétique", 2.4, "La colonne propulse une charge vers le haut", lambda c: c.glisse(.05, .5, 60, 380, .7) * (c.t / .55) + c.boum(.56, 1.7, 52, .35) + passe(c, 1, .9) * c.env(.56, .01, .2, .3) + c.coup(.57, "tube", .6, 1)),
 ("Séparation", 2.6, "La matière se divise en deux flux", lambda c: c.grains(1200, "verre", .8, .8) * c.env(.1, .2, .5, .2) + c.grains(700, "chaine", .9, .5) * c.env(.7, .1, .6, .3) + c.coup(.75, "acier", 1.2, 1.3) + c.champ(70, .6) * c.env(.05, .1, 1, .4)),
 ("Accroche à la foreuse", 2.4, "Aimants qui tirent, plaque qui se colle", lambda c: c.champ(60, .8, 3) * c.env(.05, .35, .05, .1) * 1.2 + clunk(c, .5, 2, .8) + c.glisse(.6, 1, 70, 280, .5, .9) + c.coup(1.6, "relais", 1.4))])

machine("ModuleExtracteurMk1", "Module d'extracteur Mk1", "Deux pistons lents qui aident la pompe.", (120, .5, .15), [
 ("Deux pistons", "Coups lents bien séparés", lambda c: c.coups(.875, "fonte", 1.8, 1, .01, .06, .85) + c.moteur(37, .6, .7) + c.vapeur(.3, 2400, 1.75, .14)),
 ("Pompe à huile", "Moteur rond et fluide dans les tuyaux", lambda c: c.moteur(42, .9, .6) + c.tuyau(85, .8, 14) + c.coups(1.75, "cuve", .6, 1.5)),
 ("Diesel", "Petit moteur qui cogne", lambda c: c.coups(10.5, "fonte", 2, 1.3, .03, .2) + c.coups(10.5, "tole", .6, 1.4, .05, .3) + c.moteur(21, .5, .45, .1) + c.souffle(VENT, .3)),
 ("Aspiration", "Glouglou régulier dans le tuyau d'entrée", lambda c: c.bulles(16, 110, 480, 1.4, .07) * (.35 + .9 * np.cos(np.pi * c.phase(.875)) ** 2) + c.tuyau(66, .5) + c.moteur(37, .3)),
 ("Hydraulique", "Pompe qui gémit, vérins souples", lambda c: c.siffle(310, .4, 18) + c.moteur(62, .6, .9) + c.vapeur(.2, 2000, .875, .35) + c.coups(.875, "acier", .7, .8))],
 (d_moteur, d_elec), (f_moteur, f_vapeur), [
 ("Joint qui fuit", 2.4, "Petit jet sous pression", lambda c: c.pschitt(.1, 1, 5200, .9, .3) + c.siffle(2600, .15, 60) * c.env(.1, .1, .8, .2) + c.bulles(20, 300, 900, .3) * c.env(.3, .2, .8, .2)),
 ("Piston en butée", 1.8, "Fin de course brutale", lambda c: c.glisse(.05, .35, 60, 90, .5) + clunk(c, .4, 2, .8) + c.coup(.44, "cuve", 1, 1) + c.pschitt(.5, .5, 2800, .05, .2)),
 ("Accroche à l'extracteur", 2.2, "Raccord qui se visse, clac", lambda c: c.coups(9, "chaine", .9, .6, .04) * c.env(.05, .02, .75, .03) + clunk(c, .95, 1.8) + c.tuyau(90, .5) * c.env(1, .1, .3, .4))])
machine("ModuleExtracteurMk2", "Module d'extracteur Mk2", "Quatre pistons et une pompe plus forte.", (110, .55, .16), [
 ("Quatre pistons", "Cadence serrée, sans temps mort", lambda c: sum(np.roll(c.coups(.875, "fonte" if i % 2 else "acier", 1.3, .9 + .1 * i, .008, .06), int(i * 48000 / 3.5)) for i in range(4)) + c.moteur(42, .6, .7) + c.vapeur(.22, 2600, 3.5, .16)),
 ("Pompe double", "Deux moteurs un peu désaccordés", lambda c: c.moteur(42, .7, .6) + c.moteur(43.25, .7, .6) + c.tuyau(98, .6, 14) + c.coups(3.5, "cuve", .5, 1.6)),
 ("Haute pression", "Fluide rapide, sifflement dans les conduites", lambda c: c.tuyau(160, .9, 16) + c.vapeur(.25, 4000) + c.siffle(1050, .12, 26) + c.moteur(50, .6)),
 ("Gros débit", "Le liquide pousse, grave et continu", lambda c: c.tuyau(46, .8, 16) + c.bulles(20, 80, 420, 1.1, .09) + c.moteur(42, .2) + c.coups(1.75, "cuve", 1.1, .8)),
 ("Compresseur rapide", "Tac-tac serré et souffle de turbo", lambda c: c.coups(7, "acier", .7, 1.5, .01, .1, .5) + c.siffle(1300, .14) + c.moteur(56, .7, .8) + c.vapeur(.2, 3000, 7, .25))],
 (d_moteur, d_vapeur), (f_moteur, f_vapeur), [
 ("Surpression", 2.6, "La pression monte et la soupape lâche", lambda c: c.glisse(.05, 1.1, 180, 520, .5, .8) * (c.t / 1.2) + c.tuyau(160, .8) * c.env(.05, 1, .1, .1) + c.pschitt(1.18, 1.4, 3400, .35, .3) + c.coup(1.17, "tube", .9, 1.2)),
 ("Changement de piston", 2, "Bascule hydraulique d'un groupe à l'autre", lambda c: clunk(c, .1, 1.3, 1.1) + c.pschitt(.14, .6, 2600, .08, .15) + servo(c, .35, .5, 95, 70, .5) + clunk(c, 1.0, 1.6, .9)),
 ("Accroche à l'extracteur", 2.4, "Deux brides, serrage, mise en pression", lambda c: clunk(c, .1, 1.5) + clunk(c, .36, 1.5, .9) + c.coups(11, "chaine", .7, .7, .04) * c.env(.5, .02, .6, .03) + c.tuyau(110, .8) * c.env(1.2, .3, .3, .3))])

machine("Radiateur", "Radiateur", "Un ventilateur devant des ailettes chaudes.", (150, .5, .14), [
 ("Souffle régulier", "Ventilateur propre et continu", lambda c: c.ventilo(14, 1, .5, 0, .6) + c.moteur(47, .25)),
 ("Pales lentes", "Gros brassage d'air grave", lambda c: c.ventilo(4.5, 1, 1.0, 5) + c.moteur(30, .35)),
 ("Air dans les ailettes", "Le souffle devient plus fin et plus clair", lambda c: c.ventilo(16, .6, .2) + c.souffle([(200, -20), (900, -3), (2400, 0), (5000, -5), (12000, -20)], .55) + c.siffle(1250, .05, 30)),
 ("Moteur usé", "On entend le roulement qui frotte", lambda c: c.ventilo(12, .5, .4) + c.grince(410, .4, 2, .22) + c.coups(4, "tole", .8, 1.3, .03, .3) + c.moteur(47, .8, .5, .1)),
 ("Plein régime", "Rapide, presque une soufflerie", lambda c: c.ventilo(26, .8, .25, -4, .8) + c.siffle(780, .42) + c.siffle(1560, .15) + c.moteur(78, .6))],
 (d_elec, d_moteur), (f_elec, f_moteur), [
 ("Métal qui chauffe", 4, "Cliquetis des ailettes qui se dilatent", lambda c: c.grains(6, "tole", .9, 2.2, .5) + c.grains(4, "relais", .5, 1.2)),
 ("Pale qui frotte", 2.2, "Quelques coups rapides puis ça passe", lambda c: c.coups(12, "tole", 1.2, 1.5, .02, .2) * c.env(.05, .05, .7, .3) + c.ventilo(12, .7) * c.env(0, .1, 1.3, .3)),
 ("Coup de chaud", 3, "Le ventilateur accélère d'un coup", lambda c: c.ventilo(15, 1, .3) * (.3 + .9 / (1 + np.exp(-(c.t - .9) * 6))) + c.glisse(.3, 1.4, 140, 330, .3) * c.env(.3, .5, .6, .4))])

machine("ConvoyeurMagnetique", "Convoyeur magnétique", "Un tapis sous tension qui repousse et électrocute.", (120, .5, .15), [
 ("Glisse magnétique", "Doux et rapide, presque un train", lambda c: c.champ(78, .8, .6, rug=.3) + c.siffle(620, .16, 18) + c.souffle(AIR, .35)),
 ("Bobines en cascade", "Petites impulsions qui courent le long du tapis", lambda c: c.champ(100, .8, .4) * (.3 + .9 * np.exp(-((c.phase(8, 0) % 1) / .3))) + c.coups(8, "relais", .2, .8, .005, .1) + c.champ(50, .4)),
 ("Sous tension", "On sent que ça pique : ronflement et arcs", lambda c: c.secteur(.9, 100, .6, 1.5) + c.arcs(2.5, .6, 6) + c.champ(50, .4)),
 ("Survol", "Très discret, pour de longues lignes", lambda c: c.champ(60, .7, .25, (1, 2, 3, 4), .12) + c.souffle(AIR, .25, .15)),
 ("Champ menaçant", "Battement rapide, avertit avant le danger", lambda c: c.champ(66, 1, 3.5, (1, 1.06, 2, 3.1), .6) + c.arcs(1, .4) + c.faisceau(66, .3, 700, .6))],
 (d_champ, d_elec), (f_champ, f_elec), [
 ("Repousse le joueur", 1.6, "Choc grave et souffle : à jouer quand on est éjecté", lambda c: c.boum(.05, 2.4, 58, .28) + c.arcs(6, 1, 14) * c.env(.05, .002, .1, .08) + c.bruit(AIR) * c.env(.05, .004, .06, .15) * 1.3 + c.glisse(.05, .5, 300, 60, .7)),
 ("Décharge", 1.4, "Électrocution courte et sèche", lambda c: c.arcs(14, 1.6, 26, 2) * c.env(.05, .001, .3, .08) + c.secteur(1, 100, .4, 2) * c.env(.05, .004, .3, .06)),
 ("Objet qui passe", 1.4, "Un colis lancé devant soi", lambda c: c.siffle(700, .7, 20) * np.exp(-((c.t - .5) / .16) ** 2) + c.bruit(AIR) * np.exp(-((c.t - .52) / .17) ** 2) * 1.1 + c.champ(90, .7) * np.exp(-((c.t - .5) / .22) ** 2))])
