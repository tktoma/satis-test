"""python3 genere_loco.py : pieces.json (écrit par locomotive_mk2.py) → Source/ProjetFusion/Private/Buildables/PFLocoMk2Table.inl.
Chaque aérofreins, bloc moteur et turbine est relié à l'os du jeu le plus proche, dont il suit l'animation."""
import json, os
ICI = os.path.dirname(os.path.abspath(__file__))
OS = json.load(open(os.path.join(ICI, "os_jeu.json")))                      # {nom de l'os : position dans le maillage SK_Locomotive}
def pres(prefixe, p): return min((n for n in OS if n.startswith(prefixe)), key=lambda n: sum((OS[n][i] - p[i]) ** 2 for i in range(3)))
L = ["// Généré par Modeles3D/Machines/LocomotiveMk2/genere_loco.py : ne pas modifier à la main.",
     "// Maillage, os du jeu, rôle, place et axes (repère du maillage SK_Locomotive), réglage (côté, course en cm, sens ou rang).", "static const FPFLocoPieceDef GPFLocoPieces[] = {"]
f = lambda v: "FVector(%s)" % ", ".join("%.3f" % x for x in v)
for p in json.load(open(os.path.join(ICI, "pieces.json"))):
    os_ = p["os"]; q = p["pos"]
    if os_ == "volet": os_ = pres("brakeflap_", (q[0] - 85, q[1], 677))
    elif os_ == "moteur": os_ = pres("engineblock_", (q[0], q[1] * .3, 393))
    elif os_ == "roue": os_ = pres(("FrontWheel_", "BackWheel_"), q)
    elif os_ == "caisse": os_ = "body"
    L.append('\t{ TEXT("SM_LocomotiveMk2_%s"), TEXT("%s"), EPFLocoRole::%s, %s, %s, %s, %.3ff },' % (p["piece"], os_, p["role"], f(q), f(p["x"]), f(p["z"]), p["k"]))
L += ["};", ""]
open(os.path.join(ICI, "..", "..", "..", "Source", "ProjetFusion", "Private", "Buildables", "PFLocoMk2Table.inl"), "w", encoding="utf-8").write("\n".join(L)); print(len(L) - 5, "pièces")
