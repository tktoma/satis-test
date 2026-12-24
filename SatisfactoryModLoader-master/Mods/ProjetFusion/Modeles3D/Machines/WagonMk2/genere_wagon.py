"""python3 genere_wagon.py : pieces.json (écrit par wagon_mk2.py) → Source/ProjetFusion/Private/Buildables/PFWagonMk2Table.inl."""
import json, os
ICI = os.path.dirname(os.path.abspath(__file__))
OS = json.load(open(os.path.join(ICI, "os_jeu.json")))                      # {nom de l'os : position dans le maillage SK_Freight_Wagon}
def pres(prefixe, p): return min((n for n in OS if n.startswith(prefixe)), key=lambda n: sum((OS[n][i] - p[i]) ** 2 for i in range(3)))
L = ["// Généré par Modeles3D/Machines/WagonMk2/genere_wagon.py : ne pas modifier à la main.",
     "// Maillage, os suivi, rôle, place et axes (repère du maillage SK_Freight_Wagon), réglage (longueur, rang, sens, côté).", "static const FPFWagonPieceDef GPFWagonPieces[] = {"]
f = lambda v: "FVector(%s)" % ", ".join("%.3f" % x for x in v)
for p in json.load(open(os.path.join(ICI, "pieces.json"))):
    os_ = p["os"]
    if os_ == "roue": os_ = pres(("FrontWheel_", "BackWheel_"), p["pos"])
    elif os_ == "caisse": os_ = "body"
    m = ("LocomotiveMk2/mesh/SM_LocomotiveMk2_" if p["piece"] in ("Bogie", "Roue", "Attelage") else "WagonMk2/mesh/SM_WagonMk2_") + p["piece"]
    L.append('\t{ TEXT("%s"), TEXT("%s"), EPFWagonRole::%s, %s, %s, %s, %.3ff },' % (m, os_, p["role"], f(p["pos"]), f(p["x"]), f(p["z"]), p["k"]))
L += ["};", ""]
open(os.path.join(ICI, "..", "..", "..", "Source", "ProjetFusion", "Private", "Buildables", "PFWagonMk2Table.inl"), "w", encoding="utf-8").write("\n".join(L)); print(len(L) - 5, "pièces")
