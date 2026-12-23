"""Monte la page d'écoute des sons faits à partir du jeu : python3 monte_page_jeu.py <sons de fabrique_jeu.py> <page>  (modeles_page.py <page> d'abord).
Un mp3 stéréo par machine, tous ses sons à la suite ; f.d = seconde où commence chaque fichier."""
import json, os, sys, wave, subprocess, numpy as np
ICI = os.path.dirname(os.path.abspath(__file__)); SON, O = sys.argv[1:3]; L = json.load(open(SON + "/liste.json")); os.makedirs(O + "/machines", exist_ok=True); G = 9600; Z = np.zeros((G, 2), "<i2")
for m in L:
    P = [Z]; n = G
    for s in m["sons"]:
        for k, f in enumerate(s["fichiers"]):
            w = wave.open("%s/%s/%02d%s.wav" % (SON, m["nom"], s["n"], "_%d" % (k + 1) if s.get("var") else "")); q = np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2)
            if s["genre"] == "boucle" or s.get("fond"): q = np.concatenate([q[-G:], q, q[:G]]); f["d"] = round((n + G) / 48000, 5)
            else: f["d"] = round(n / 48000, 5)
            P += [q, Z]; n += len(q) + G; [f.pop(c, None) for c in ("bandes", "vie", "crete", "couture", "sources")]
        for c in ("vol", "var", "cale"): s.pop(c, None)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "s16le", "-ar", "48000", "-ac", "2", "-i", "-", "-c:a", "libmp3lame", "-b:a", "128k", O + "/machines/%s.mp3" % m["nom"]], input=np.concatenate(P).tobytes(), check=True)
V = ("Accumulateur", "Refroidisseur", "ForeuseLaser")                                    # validées par tktoma le 23/12 à 14:52 : à la fin de la liste
L.sort(key=lambda m: m["nom"] in V); [m.update(valide=1) for m in L if m["nom"] in V]
J = lambda x: json.dumps(x, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
h = open(ICI + "/gabarit_jeu.html", encoding="utf-8").read().replace("/*DATA*/", J(L)).replace("/*MODELES*/", J(json.load(open(O + "/modeles/modeles.json")))).replace("/*ANIM*/", J(json.load(open(O + "/modeles/anim.json")))); open(O + "/index.html", "w", encoding="utf-8").write(h)
print(sum(len(s["fichiers"]) for m in L for s in m["sons"]), "fichiers,", sum(len(m["sons"]) for m in L), "sons")
