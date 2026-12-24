"""python3 installe_wav.py <dossier de fabrique_jeu.py> [Machine ...] : copie les sons dans wav/<Nom>/SW_<Nom>_<NN>[_<variante>].wav et refait wav/fonds.txt."""
import sys, os, glob, shutil
from equipements_jeu import MACHINES
ICI = os.path.dirname(os.path.abspath(__file__)); src = sys.argv[1]
for nom in sys.argv[2:] or [m[0] for m in MACHINES]:
    d = os.path.join(ICI, "wav", nom); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    for f in sorted(glob.glob(os.path.join(src, nom, "*.wav"))): shutil.copy(f, os.path.join(d, "SW_%s_%s" % (nom, os.path.basename(f))))
fonds = ["SW_%s_%02d" % (m[0], i + 1) for m in MACHINES for i, s in enumerate(m[2]) if s["genre"] == "boucle" or s.get("fond")]
open(os.path.join(ICI, "wav", "fonds.txt"), "w").write("\n".join(fonds) + "\n")
print(len(fonds), "fonds,", sum(s.get("var", 1) for m in MACHINES for s in m[2]), "fichiers attendus")
