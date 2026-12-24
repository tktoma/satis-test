"""python3 genere_table.py : écrit Source/ProjetFusion/Private/MachineEffects/PFMachineSoundsTable.inl (sons de chaque machine : genre, variantes,
déclencheur, place, portée) d'après machines_jeu.py, machines_jeu2.py et train_jeu.py (là, la place est donnée : « pos »). Places : repères P de page/gabarit_jeu.html (repère Blender, Y inversé)."""
import os, sys, json, subprocess, re
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ICI)
from equipements_jeu import *
h = open(os.path.join(ICI, "page", "gabarit_jeu.html"), encoding="utf-8").read(); i = h.index("const P={Accumulateur"); j = h.index("\nfunction ptsDe", i)
js = h[i:j].rstrip().rstrip(";") + ";const R={};for(const m in P){R[m]={};for(const k in P[m]){const v=P[m][k];if(Array.isArray(v))R[m][k]=v;else if(typeof v==='function')R[m][k]=k}}console.log(JSON.stringify(R))"
P = json.loads(subprocess.run(["node", "-e", js], capture_output=True, text=True, check=True).stdout)
GENRE = dict(boucle="Fond", demarrage="Depart", arret="Arret", mouvement="Mouvement", detail="Detail", evenement="Evenement")
SUIT = dict(chariot="Chariot", allumage="AlaMain", lanceur="AlaMain", parachute="AlaMain")
A_PART = ("Accumulateur", "CentraleFusion", "CatapulteOrbitale", "PiegeMagnetique")       # déroulé écrit dans le C++ (seuls « hasard » restent automatiques)
QUOI = {("Refroidisseur", 6): hasard(5, 10), ("Refroidisseur", 7): hasard(5, 12), ("ForeuseLaser", 5): hasard(2.5, 5), ("ForeuseLaser", 7): hasard(4, 10)}
def f(x): x = "%.3f" % x; x = x.rstrip("0"); return (x + "0" if x.endswith(".") else x) + "f"
L = ["// Généré par Modeles3D/Sons/genere_table.py depuis machines_jeu.py et machines_jeu2.py : ne pas modifier à la main.",
     "// Genre, variantes, en boucle, déclencheur (A, B : secondes ; piston : coups/s et avance en s), phases du piston, suivi, cadence du chariot, place, position (repère du bâtiment), portée (cm).", ""]
D = []
for nom, titre, S_ in MACHINES:
    L.append("static const FPFMachineSoundDef GPFSounds_%s[] = {" % nom)
    for n, s in enumerate(S_, 1):
        q = QUOI.get((nom, n)) or s.get("quoi"); dec, a, b, ph = "Aucun", 0, 0, (0, 0)
        if q and q["type"] == "hasard" and not (nom == "Accumulateur"): dec, a, b = "Hasard", q["a"], q["b"]
        elif q and q["type"] == "piston": dec, a, b, ph = "Piston", q["f"], q["av"], q["ph"]
        elif q and q["type"] == "cycle" and nom not in A_PART: dec, a, b = ("FinDeCycle", q["avant"], 0) if q["avant"] >= 0 else ("Periode", q["T"], q["a"])
        suit = SUIT.get(s.get("suit"), "Marche"); place = "Fixe"; pts = []
        if "pos" in s: pts = [(s["pos"][0], -s["pos"][1], s["pos"][2])]
        for k in (s["montre"].split("+") if s["montre"] else []):
            v = P[nom][k]
            if isinstance(v, str): place = dict(capsule="Capsule", pont="Piston0", tete="Piston2")[v]
            else: pts += v
        c = [sum(p[i] for p in pts) / len(pts) for i in range(3)] if pts else [0, 0, 500]
        L.append("\t{ EPFSoundKind::%s, %d, %s, EPFSoundTrigger::%s, %s, %s, %s, %s, EPFSoundFollow::%s, %s, EPFSoundPlace::%s, FVector(%d, %d, %d), %s },   // %d %s" % (
            GENRE[s["genre"]], s.get("var", 1), "true" if s["genre"] == "boucle" or s.get("fond") else "false", dec, f(a), f(b), f(ph[0]), f(ph[1]), suit, f(s.get("f_", 0)), place, round(c[0]), round(-c[1]), round(c[2]), f(s["portee"] * 100), n, s["titre"]))
    L += ["};"]; D.append("\t{ TEXT(\"%s\"), GPFSounds_%s, %d }," % (nom, nom, len(S_)))
L += ["", "static const FPFMachineSoundSetDef GPFMachineSounds[] = {"] + D + ["};", ""]
open(os.path.join(ICI, "..", "..", "Source", "ProjetFusion", "Private", "MachineEffects", "PFMachineSoundsTable.inl"), "w", encoding="utf-8-sig").write("\n".join(L)); print(len(MACHINES), "machines,", sum(len(m[2]) for m in MACHINES), "sons")
