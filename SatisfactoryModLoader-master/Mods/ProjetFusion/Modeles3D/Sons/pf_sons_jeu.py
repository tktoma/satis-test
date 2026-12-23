"""Boîte à outils : sons de nos machines fabriqués à partir des sons du jeu (coupe, hauteur, couches).
Les fichiers du jeu ne sont pas dans le dépôt : ils sont lus dans PF_SONS_JEU (dossier avec noms.json {nom: id} et wav/<id>.wav),
décodés sur le PC avec PFExtract (commande « brut ») puis vgmstream. Voir claude/SONS_DU_JEU.md."""
import os, json, functools, numpy as np, soundfile as sf
from scipy.signal import resample_poly, sosfilt, butter
from fractions import Fraction
FE = 48000; SRC = os.environ.get("PF_SONS_JEU", "/home/claude/sonsjeu")
NOMS = json.load(open(os.path.join(SRC, "noms.json"))); UTILISES = set()
ech = lambda s: int(round(s * FE)); db = lambda g: 10 ** (g / 20)
@functools.lru_cache(64)
def _lit(nom):
    x, sr = sf.read(os.path.join(SRC, "wav", NOMS[nom] + ".wav"), always_2d=True)
    if x.shape[1] == 1: x = np.repeat(x, 2, 1)
    return resample_poly(x[:, :2], FE, sr) if sr != FE else x[:, :2]
def lit(nom, st=0.0):
    """son du jeu, st demi-tons (plus grave = plus long, comme une bande ralentie : une pièce plus grosse)"""
    UTILISES.add(nom); x = _lit(nom)
    if st: f = Fraction(2 ** (-st / 12)).limit_denominator(60); x = resample_poly(x, f.numerator, f.denominator)
    return x.copy()
def coupe(x, a=0.0, b=None, fe=.004, fs=.08):
    x = x[ech(a):None if b is None else ech(b)].copy(); n, m = max(1, ech(fe)), max(1, min(ech(fs), len(x)))
    x[:n] *= np.linspace(0, 1, n)[:len(x), None]; x[-m:] *= np.linspace(1, 0, m)[:, None] ** 1.5; return x
def boucle(nom, T, st=0.0, a=0.0, xf=1.5):
    """fond de T secondes exactes, sans couture : la fin est fondue dans le début (puissance constante)"""
    x = lit(nom, st); n, m = ech(T), ech(xf); k = int(np.ceil((n + m + ech(a)) / len(x))); x = np.tile(x, (k, 1))[ech(a):ech(a) + n + m]
    y = x[:n].copy(); u = np.linspace(0, np.pi / 2, m)[:, None]; y[:m] = x[:m] * np.sin(u) + x[n:n + m] * np.cos(u); return y
def eq(x, *b):
    """cloches larges (fréquence, dB, demi-largeur en octaves) ; ('h',f) coupe sous f, ('b',f) coupe au-dessus ; 12 dB/octave"""
    X = np.fft.rfft(x, axis=0); f = np.fft.rfftfreq(len(x), 1 / FE); f[0] = 1; g = np.ones(len(f))
    for q in b:
        if q[0] == "h": g *= 1 / np.sqrt(1 + (q[1] / f) ** 4)
        elif q[0] == "b": g *= 1 / np.sqrt(1 + (f / q[1]) ** 4)
        else: g *= db(q[1] * np.exp(-.5 * (np.log2(f / q[0]) / q[2]) ** 2))
    return np.fft.irfft(X * g[:, None], len(x), axis=0)
def vie(T, amp, per, graine):
    """gain qui respire (± amp dB, une ondulation toutes les per secondes), circulaire"""
    n = ech(T); r = np.random.default_rng(graine); k = max(2, int(T / per)); t = np.arange(n) / n; y = np.zeros(n)
    for h in range(1, k + 1): y += r.normal() * np.sin(2 * np.pi * (h * t + r.random()))
    return db(amp * y / (np.abs(y).max() + 1e-9))[:, None]
def pales(T, hz, prof, forme=1.0):
    """passage des pales : hz par seconde, profondeur 0 à 1"""
    c = round(hz * T) / T; return (1 - prof + prof * (.5 + .5 * np.cos(2 * np.pi * c * np.arange(ech(T)) / FE)) ** forme)[:, None]
def vitesse(x, v):
    """rejoue x (une boucle) à la vitesse v(t) : v=1 normale, 0,5 une octave plus bas"""
    p = np.cumsum(v) % (len(x) - 1); i = p.astype(int); f = (p - i)[:, None]; return x[i] * (1 - f) + x[i + 1] * f
def pose(y, x, t, g=0.0, pan=0.0, circulaire=False):
    i = ech(t); x = x * db(g) * np.array([min(1, 1 - pan), min(1, 1 + pan)])
    if circulaire: np.add.at(y, (np.arange(i, i + len(x)) % len(y)), x)
    else: x = x[:max(0, len(y) - i)]; y[i:i + len(x)] += x
    return y
vide = lambda T: np.zeros((ech(T), 2))
def temps(T): return np.arange(ech(T)) / FE
def courbe(T, *pts): return np.interp(temps(T), [p[0] for p in pts], [p[1] for p in pts])[:, None]
def _k(x):
    x = sosfilt(butter(2, 60, "high", fs=FE, output="sos"), x, axis=0); h = sosfilt(butter(1, 1500, "high", fs=FE, output="sos"), x, axis=0); return x + .58 * h
def sonie(x, ponctuel=False):
    """volume perçu (approche LUFS) : moyen pour un fond, plus fort passage de 0,4 s pour un son ponctuel"""
    e = (_k(x) ** 2).mean(1); n = ech(.4)
    if ponctuel: c = np.cumsum(np.concatenate([[0], e, np.zeros(n)])); e = ((c[n:] - c[:-n]) / n).max()
    else: e = e.mean()
    return -.7 + 10 * np.log10(2 * e + 1e-12)
def niveau(x, but, ponctuel=False, crete=.89, boucle=False):
    """met x au volume perçu voulu ; limiteur doux (anticipe de 12 ms, relâche lentement) pour les crêtes, sans saturer, sans couture sur un fond"""
    from scipy.ndimage import minimum_filter1d, gaussian_filter1d
    m = "wrap" if boucle else "nearest"
    for _ in range(3):
        x = x * db(but - sonie(x, ponctuel)); a = np.abs(x).max(1)
        if a.max() <= crete: break
        g = gaussian_filter1d(minimum_filter1d(np.minimum(1, crete / np.maximum(a, 1e-9)), ech(.06), mode=m), ech(.008), mode=m); x = x * g[:, None]
    return np.clip(x, -crete, crete)
