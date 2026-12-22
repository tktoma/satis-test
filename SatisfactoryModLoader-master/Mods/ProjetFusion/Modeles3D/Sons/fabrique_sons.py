"""Fabrique les sons du catalogue : python3 fabrique_sons.py <dossier> [Machine ...]
Sortie : <dossier>/<Machine>/<n>.wav (48 kHz 16 bits mono, boucles exactes) et .mp3 pour l'écoute, plus liste.json.
Boucle en mp3 : 0,1 s de la fin est recopiée avant et 0,1 s du début après, la page lit entre les deux (aucun trou)."""
import sys, os, json, subprocess, wave, numpy as np
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pf_sons import Son, FE, finit, sonie
from catalogue import M, caisse
DB = 8.0; GARDE = .1
def ecrit(p, x, boucle):
    q = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(p + ".wav", "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(FE); w.writeframes(q.tobytes())
    g = int(GARDE * FE); m = np.concatenate([q[-g:], q, q[:g]]) if boucle else q
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", str(FE), "-ac", "1", "-i", "-", "-c:a", "libmp3lame", "-b:a", "96k", p + ".mp3"], input=m.tobytes(), check=True)
def fondu(x, a, b): a, b = int(a * FE), int(b * FE); x = x.copy(); x[:a] *= np.linspace(0, 1, a); x[-b:] *= np.linspace(1, 0, b) ** 1.5; return x
def s_curve(u): u = np.clip(u, 0, 1); return u * u * (3 - 2 * u)
def un(a):
    nom, k, d = a; m = M[nom]; f, rt, sal = m["corps"]
    if k <= 5:
        ti, tx, fn = m["boucles"][k - 1]; c = Son(nom + str(k), DB); x = caisse(c, fn(c), f, .45, rt, sal); x = finit(c, x, -20); genre = "boucle"
    elif k <= 9:
        mont = k in (6, 7); court = k in (6, 8); T = (5.0 if court else 8.0) if mont else (5.0 if court else 7.5); src = m["boucles"][0 if court else [2, 4][nom[0] in "ACFR"]]
        t = np.arange(int(T * FE)) / FE
        if mont: d0 = 1.9 if court else 4.6; w = .02 + .98 * s_curve((t - .35) / d0) ** (1.2 if court else .85)
        else: d0 = 1.0 if court else 1.9; w = np.where(t < .1, 1, np.exp(-np.clip(t - .1, 0, None) / d0)); w = np.where(w < .02, .02, w)
        c = Son(nom + str(k), T, False, w); x = src[2](c) * (np.clip((t - .1) / .5, 0, 1) if mont else np.clip((T - .8 - t) / .8, 0, 1)); e = m["debut" if mont else "fin"][(k - 6) % 2](c)
        x = caisse(c, x + e * 1.15, f, .45, rt, sal); x = fondu(finit(c, x, -19), .004, 1.0 if mont else .5); genre = "demarrage" if mont else "arret"
        ti = ("Démarrage " if mont else "Arrêt ") + ("rapide" if court else "lent"); tx = ("Monte vers" if mont else "Part de") + " « %s »" % src[0]
    else:
        ti, T, tx, fn = m["details"][k - 10]; c = Son(nom + str(k), T + 1.2, False); x = caisse(c, fn(c) * np.clip((T + .3 - c.t) / .5, 0, 1), f, .4, rt, sal * 1.3); x = fondu(finit(c, x, -17), .003, .5); genre = "bruit"
    p = os.path.join(d, nom); os.makedirs(p, exist_ok=True); ecrit(os.path.join(p, "%02d" % k), x, genre == "boucle")
    B = np.array([np.abs(np.fft.rfft(x * np.hanning(len(x)))[(np.fft.rfftfreq(len(x), 1 / FE) >= a) & (np.fft.rfftfreq(len(x), 1 / FE) < b)]).__pow__(2).sum() for a, b in zip([40, 80, 160, 320, 640, 1280, 2560, 5120], [80, 160, 320, 640, 1280, 2560, 5120, 12000])]); B = 10 * np.log10(B / B.sum() + 1e-9)
    e = np.abs(x); q = np.array([e[i * len(e) // 72:(i + 1) * len(e) // 72].max() for i in range(72)])
    return nom, dict(n=k, genre=genre, titre=ti, texte=tx, duree=round(len(x) / FE, 3), sonie=round(float(sonie(x)), 1), crete=round(float(e.max()), 2), bandes=[round(float(v), 1) for v in B], onde=[int(round(v * 99)) for v in q], raccord=round(float(abs(x[0] - x[-1])), 3))
if __name__ == "__main__":
    d = sys.argv[1]; noms = sys.argv[2:] or list(M); T = [(n, k, d) for n in noms for k in range(1, 13)]
    with Pool(2) as p: R = p.map(un, T, chunksize=3)
    L = {}
    for n, r in R: L.setdefault(n, dict(nom=n, titre=M[n]["titre"], idee=M[n]["idee"], sons=[]))["sons"].append(r)
    json.dump(list(L.values()), open(os.path.join(d, "liste.json"), "w"), ensure_ascii=False, separators=(",", ":")); print(len(L), "machines", len(R), "sons")
