"""python3 fabrique_jeu.py <dossier> [Machine ...] : <dossier>/<Machine>/<n>[_<variante>].wav (48 kHz stéréo) et liste.json, plus les mesures face au jeu."""
import sys, os, json, wave
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from equipements_jeu import *; import pf_sons_jeu as P
BANDES = np.array([50, 110, 220, 450, 900, 1800, 3600, 8000.])
def mesure(x):
    m = x.mean(1); S = np.zeros(4097)
    for k in range(0, max(1, len(m) - 8192), 4096): s = np.pad(m[k:k + 8192], (0, max(0, 8192 - len(m[k:k + 8192])))); S += np.abs(np.fft.rfft(s * np.hanning(8192))) ** 2
    f = np.fft.rfftfreq(8192, 1 / FE); B = np.array([S[(f >= c / 1.41) & (f < c * 1.41)].sum() for c in BANDES]); e = 10 * np.log10(np.array([np.mean(m[j:j + 2400] ** 2) for j in range(0, len(m) - 2399, 2400)]) + 1e-12)
    return [round(float(v)) for v in 10 * np.log10(B / B.sum() + 1e-7)], round(float(np.percentile(e, 95) - np.percentile(e, 20)))
def un(a):
    d, nom, i, k = a; s = dict((m[0], m[2]) for m in MACHINES)[nom][i]; P.UTILISES.clear(); bo = s["genre"] == "boucle" or s.get("fond")
    x = s["f"](k) if s.get("var") else s["f"](); x = eq(x, ("h", 28)) if bo else sosfilt(butter(2, 28, "high", fs=FE, output="sos"), x, axis=0)
    if not bo: e = np.abs(x).max(1); x = coupe(x, 0, (np.nonzero(e > e.max() * .0015)[0][-1] + 1) / FE, .001, .12)      # silence de fin retiré
    x = niveau(x, s["vol"] + gain_presence(nom), not bo, .89, bo); p = os.path.join(d, nom); os.makedirs(p, exist_ok=True); r = np.random.default_rng(0)
    with wave.open(os.path.join(p, "%02d%s.wav" % (i + 1, "_%d" % (k + 1) if s.get("var") else "")), "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(FE); w.writeframes((x * 32767 + r.triangular(-1, 0, 1, x.shape)).round().clip(-32768, 32767).astype("<i2").tobytes())
    e = np.abs(x).max(1); n = 90; q = [float(e[j * len(e) // n:(j + 1) * len(e) // n].max()) for j in range(n)]; B, dy = mesure(x)
    sau = float(np.abs(x[0] - x[-1]).max() / (np.abs(np.diff(x, axis=0)).max() + 1e-9)) if bo else 0
    return nom, i, k, dict(duree=round(len(x) / FE, 4), onde=[int(round(100 * (v / max(q)) ** .7)) for v in q], bandes=B, vie=dy, crete=round(float(e.max()), 2), couture=round(sau, 2), sources=sorted(P.UTILISES))
if __name__ == "__main__":
    d = sys.argv[1]; noms = sys.argv[2:] or [m[0] for m in MACHINES]
    T = [(d, m[0], i, k) for m in MACHINES if m[0] in noms for i, s in enumerate(m[2]) for k in range(s.get("var", 1))]
    with Pool(2) as p: Rr = p.map(un, T, chunksize=1)
    L = []
    for n, titre, S in MACHINES:
        if n in noms: L.append(dict(nom=n, titre=titre, sons=[dict({c: v for c, v in s.items() if c != "f"}, n=i + 1, fichiers=[r for a, j, k, r in Rr if a == n and j == i]) for i, s in enumerate(S)]))
    for m in L:
        print(m["nom"])
        for s in m["sons"]:
            for r in s["fichiers"]: print("  %d %-24s %5.1fs crête %.2f vie %2d couture %.2f %s" % (s["n"], s["titre"], r["duree"], r["crete"], r["vie"], r["couture"], r["bandes"]))
    json.dump(L, open(os.path.join(d, "liste.json"), "w"), ensure_ascii=False)
