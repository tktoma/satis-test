# -*- coding: utf-8 -*-
"""Propulseur photonique des véhicules (2026-12-25, tktoma : « effet particulier de turbo avec la batterie photonique »). Même atelier que
equipements.py (repris par exec). Une nacelle le long de X, avant vers +X, tuyère vers -X, support au-dessus ; symétrique, donc la même à gauche
et à droite. Posée en jeu par deux à l'arrière des véhicules, agrandie selon leur taille : Private/Vehicles/PFVehicleTurbo.cpp.
Dans le fichier FBX, recentré : bout de la tuyère à x = -32,3, axe à z = 14,6.   python3 turbo.py -- <dossier des icônes>   APERCU=1 : aperçu rapide dans /tmp/pf_design"""
import os
_ici = os.path.dirname(os.path.abspath(__file__))
_s = open(os.path.join(_ici, "equipements.py"), encoding="utf-8").read()
_a, _r = _s.split("# nom : dessin, montage", 1)
_b = _r[_r.index("def assemble("):].replace("{\"HoverMk2\": 0.45, \"Bouclier\": 0.6}.get(nom, 1.4)", "1.0")
_b = _b[:_b.index("# ================================================================== effets")]
__file__ = os.path.join(_ici, "equipements.py")
exec(compile(_a, "equipements_a", "exec"))

def TurboVehicule():
    lueur = matiere("lueur", (90, 205, 255), lum=3.2, lum_rgb=(70, 200, 255)); coeur = matiere("coeur", (165, 235, 255), lum=4.0, lum_rgb=(100, 215, 255))
    T = Matrix.Rotation(PI / 2, 4, "Y")                  # Z local -> +X (avant)
    piece("Corps")
    # entrée d'air et cône
    revol([(10.2, 27), (12.6, 29.6), (14.2, 28.4), (14.6, 24), (14.6, 12), (13.2, 10.6), (10.6, 10.6), (10.2, 27)], ORANGE, T, n=40)
    revol([(0, 25.5), (2.4, 24.2), (4.6, 20.5), (5.2, 16), (0, 16)], ACIER, T, n=28); revol([(0, 17), (10.4, 17), (10.4, 15), (0, 15)], SOMBRE, T, n=32)
    for i in range(12):                                  # aubes
        o = groupe(lambda: boite(0.7, 6.0, 3.4, loc=(0, 7.4, 18.6), mat=GRIS, bevel=0.2)); place(o, T @ Matrix.Rotation(2 * PI * i / 12, 4, "Z") @ Matrix.Rotation(0.0, 4, "X"))
    # corps : anneaux photoniques entre trois brides
    revol([(0, 11.5), (12.2, 11.5), (12.2, -14), (0, -14)], GRIS, T, n=40)
    for z in (6.8, 0.0, -6.8): revol([(12.0, z + 1.5), (12.9, z + 1.1), (12.9, z - 1.1), (12.0, z - 1.5)], lueur, T, n=40)
    for z in (10.0, 3.4, -3.4, -10.2): revol([(12.0, z + 1.3), (14.3, z + 0.9), (14.3, z - 0.9), (12.0, z - 1.3)], SOMBRE, T, n=40)
    for a in (0.25, 0.75, 1.25, 1.75):                   # tirants
        c, s_ = math.cos(a * PI), math.sin(a * PI); barre((11, c * 14.0, s_ * 14.0), (-13, c * 14.0, s_ * 14.0), 0.9, ACIER, n=12)
        for x in (10.6, -12.2): cyl(1.5, 1.6, loc=(x, c * 14.0, s_ * 14.0), rot=(0, PI / 2, 0), mat=ACIER, n=6, bevel=0.2)
    # tuyère : carter, pétales, bord lumineux
    revol([(11.6, -13), (14.4, -14.2), (14.4, -19), (12.4, -21.6), (9.4, -22), (9.4, -13), (11.6, -13)], ORANGE, T, n=40)
    revol([(9.2, -20), (10.4, -21.5), (13.0, -33.6), (12.2, -34.2), (9.6, -23), (8.2, -20), (9.2, -20)], SOMBRE, T, n=40)
    for i in range(10):
        o = groupe(lambda: boite(5.4, 1.0, 11.5, loc=(0, 12.3, -27.4), mat=ACIER, bevel=0.3)); place(o, T @ Matrix.Rotation(2 * PI * i / 10, 4, "Z") @ Matrix.Translation((0, 12.3, -27.4)) @ Matrix.Rotation(math.radians(12), 4, "X") @ Matrix.Translation((0, -12.3, 27.4)))
    revol([(11.9, -33.2), (13.2, -33.2), (13.4, -34.4), (12.6, -35), (11.7, -34.6), (11.9, -33.2)], lueur, T, n=40)
    revol([(0, -22.4), (8.8, -22.4), (8.8, -23.6), (3.0, -25.0), (0, -27.4)], coeur, T, n=32)
    # support au-dessus, avec deux vérins et la conduite photonique
    boite(26, 9, 3.2, loc=(-1, 0, 18.4), mat=SOMBRE, bevel=0.6); boite(20, 6.4, 3.0, loc=(-1, 0, 15.4), mat=GRIS, bevel=0.5)
    for x in (-10.5, 8.5):
        for y in (-3.0, 3.0): cyl(1.0, 0.9, loc=(x, y, 20.3), mat=ACIER, n=6, bevel=0.15)
    for y in (-5.2, 5.2): barre((8, y, 17.4), (12.5, y * 1.35, 12.8), 0.8, ACIER, n=12)
    for y in (-1, 1): cable([(-9, y * 3.6, 17.6), (-15, y * 6.4, 15.6), (-17.5, y * 9.0, 11.0)], 0.8, CAOUTCHOUC)

def monte(P): return [("Corps", (0, 0, 0), 1, Matrix.Identity(4))]
EQUIPEMENTS = {"TurboVehicule": (TurboVehicule, monte, 1.0, 0.8, (-1.15, 0.95, 0.5))}
exec(compile(_b, "equipements_b", "exec"))
if not APERCU: os.remove(os.path.join(EQ, "SM_TurboVehicule_Corps.fbx"))      # la même pièce que l'ensemble
