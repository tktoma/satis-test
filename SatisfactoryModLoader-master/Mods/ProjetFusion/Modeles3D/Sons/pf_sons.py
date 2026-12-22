"""Atelier de sons des machines (23/12) : tout est fabriqué ici par calcul (aucun enregistrement, aucun son du jeu), mono 48 kHz.
Une boucle est périodique par construction (bruit, filtres et chocs calculés en circulaire) : elle tourne sans clic.
c = Son(graine, secondes, boucle) ; chaque méthode rend une couche ; c.w = régime de la machine (1 = marche, courbe pour démarrage/arrêt)."""
import numpy as np, zlib
FE = 48000
def graine(s): return zlib.crc32(s.encode())
def interp_db(f, pts):
    x = np.log2(np.maximum(f, 1)); return 10 ** (np.interp(x, [np.log2(p[0]) for p in pts], [p[1] for p in pts]) / 20)
def norme(x): return x / (np.sqrt(np.mean(x * x)) + 1e-12)

class Son:
    def __init__(s, nom, duree=8.0, boucle=True, w=None):
        s.r = np.random.default_rng(graine(nom)); s.b = boucle; s.n = int(duree * FE); s.T = duree; s.t = np.arange(s.n) / FE
        s.f = np.fft.rfftfreq(s.n, 1 / FE); s.w = np.ones(s.n) if w is None else w
    # ---- briques
    def filtre(s, x, g): return np.fft.irfft(np.fft.rfft(x) * g, s.n)
    def bruit(s, pts):
        """Bruit de spectre donné [(Hz, dB)...], puissance 1."""
        z = s.r.normal(size=len(s.f)) + 1j * s.r.normal(size=len(s.f)); z[0] = 0; return norme(np.fft.irfft(z * interp_db(s.f, pts), s.n))
    def lent(s, f, a=1.0):
        """Variation lente au hasard, environ de -a à +a."""
        g = np.exp(-(s.f / f) ** 2); z = (s.r.normal(size=len(s.f)) + 1j * s.r.normal(size=len(s.f))) * g; z[0] = 0; return np.tanh(norme(np.fft.irfft(z, s.n)) * .8) * a
    def cyc(s, f): return max(1, round(f * s.T)) / s.T if s.b else f
    def phase(s, f, rug=.0):
        """Phase (tours) d'un ton de fréquence f au régime w, avec un peu d'irrégularité."""
        p = np.cumsum(s.cyc(f) * s.w) / FE if (s.w != 1).any() else s.cyc(f) * s.t
        return p + (s.lent(3, 1) * rug * f / 60 if rug else 0) + s.r.random()
    def ir(s, f1, n=16, d=.2, clic=.3, ecart=1.0, haut=9000):
        """Corps frappé : partiels inharmoniques qui s'éteignent, plus le claquement de l'attaque."""
        L = min(s.n, int(max(d * 7, .05) * FE)); t = np.arange(L) / FE; y = np.zeros(L); k = np.arange(1, n + 1)
        fr = f1 * (1 + (k - 1) * .62 * ecart) ** 1.12 * (1 + s.r.normal(0, .06, n))
        for i, f in enumerate(fr):
            if f < haut: y += s.r.uniform(.4, 1) / (i + 1) ** .55 * np.exp(-t / (d * (f1 / f) ** .6)) * np.sin(2 * np.pi * f * t + s.r.random() * .4)
        m = min(L, int(.012 * FE)); y[:m] += clic * 3 * s.r.normal(size=m) * np.exp(-np.arange(m) / (.0022 * FE)); a = int(.0006 * FE); y[:a] *= np.linspace(0, 1, a); y[-200:] *= np.linspace(1, 0, 200)
        return y / (np.abs(y).max() + 1e-9)
    CORPS = dict(tole=(170, 26, .16, .25), acier=(95, 18, .14, .35), fonte=(52, 9, .10, .25), tube=(310, 14, .7, .15), verre=(1900, 12, .22, .2), relais=(760, 14, .018, .9), cuve=(68, 22, .55, .15), chaine=(900, 18, .07, .5), bois=(140, 8, .05, .3))
    def corps(s, nom, haut=1.0): f, n, d, c = s.CORPS[nom]; return s.ir(f * haut, n, d, c)
    def place(s, temps, amp, irs):
        """Pose un choc à chaque instant ; plusieurs frappes différentes pour que rien ne se répète à l'identique."""
        y = np.zeros(s.n); q = s.r.integers(0, len(irs), len(temps))
        for i, h in enumerate(irs):
            b = np.zeros(s.n); m = q == i; np.add.at(b, (np.asarray(temps)[m] * FE).astype(int) % s.n, np.asarray(amp)[m]); H = np.zeros(s.n); H[:len(h)] = h[:s.n]
            y += np.fft.irfft(np.fft.rfft(b) * np.fft.rfft(H), s.n)
        return y
    def temps(s, cad, jeu=.03):
        """Instants des coups, cadence par seconde au régime w ; jeu = irrégularité (part de la période)."""
        p = np.cumsum(s.cyc(cad) * s.w) / FE; k = np.arange(1, int(p[-1] + 1e-6) + 1) - (1 if s.b else 0); i = np.searchsorted(p, k + .01); i = i[i < s.n]
        return np.clip(i / FE + s.r.normal(0, jeu / cad, len(i)), 0, None)
    # ---- couches
    def moteur(s, f, g=1, dur=.75, rug=.05, k=200, impair=0):
        """Moteur : harmoniques qui décroissent en k^-dur, amplitude un peu rugueuse. impair : favorise les rangs impairs (électrique)."""
        p = s.phase(f, rug); y = np.zeros(s.n)
        for i in range(1, k + 1):
            if f * i > 5200: break
            a = i ** -dur * np.exp(-f * i / 1500) * s.r.uniform(.45, 1) * (1 if i % 2 or not impair else 1 - impair); y += a * np.sin(2 * np.pi * (i * p + s.r.random())) * (1 + s.lent(4 + i, .28))
        return norme(y * (1 + .25 * s.bruit([(4, 0), (40, -4), (120, -40)]))) * g * s.w ** 1.3
    def secteur(s, g=1, f=100, dur=1.0, sature=.6):
        """Ronflement de transformateur (100 Hz et ses rangs), qui vibre un peu."""
        y = np.zeros(s.n); q = s.r.random()
        for i in range(1, 15): y += i ** -dur * s.r.uniform(.4, 1) * np.sin(2 * np.pi * (s.cyc(f) * i * s.t + s.r.random() * .4 + q)) * (1 + s.lent(2, .15))
        y = np.tanh(norme(y) * (1 + 2 * sature)); return norme(y) * g * np.clip(s.w * 1.6, 0, 1)
    def siffle(s, f, g=1, large=14, voix=3, rug=.12):
        """Sifflement de turbine ou d'hélice : quelques voix un peu fausses entourées de souffle étroit (jamais un bip pur)."""
        y = np.zeros(s.n)
        for i in range(voix):
            p = s.phase(f * (1 + (i - (voix - 1) / 2) * .006 * s.r.uniform(.6, 1.4)), rug * .15); m = 1 + .7 * s.bruit([(1, 0), (large, -3), (large * 5, -40)]); y += np.sin(2 * np.pi * p) * m * s.r.uniform(.6, 1) + .22 * np.sin(4 * np.pi * p + 1) * m
        return norme(y) * g * s.w ** 2.2
    def souffle(s, pts, g=1, vie=.25, f=.8): return s.bruit(pts) * (1 + s.lent(f, vie)) * g * s.w ** 1.6
    def ventilo(s, pale, g=1, creux=.45, grave=0, ton=.35):
        """Ventilateur : souffle haché par les pales, plus le ton de passage de pale."""
        p = s.phase(pale, .08); h = 1 + creux * (np.exp(1.6 * np.cos(2 * np.pi * p)) / 2.2 - .7) + creux * .3 * np.cos(2 * np.pi * p / 3 + 1)
        y = s.bruit([(30, -6 + grave), (90, 0 + grave), (300, 0), (900, -5), (2500, -13), (7000, -26), (15000, -44)]) * h
        return norme(y + ton * s.moteur(pale * (3 if pale < 12 else 1), 1, 1.1, .05, 7)) * g * np.maximum(s.w, 1e-3) ** 1.8
    def coups(s, cad, corps, g=1, haut=1, jeu=.02, force=.18, sous=0, n=4):
        """Chocs réguliers. sous = coup plus faible intercalé (0 à 1)."""
        irs = [s.corps(corps, haut * s.r.uniform(.97, 1.03)) for _ in range(n)]; t = s.temps(cad, jeu); a = s.r.normal(1, force, len(t)).clip(.3, 1.8)
        if sous: t2 = t + .47 / cad; t = np.concatenate([t, t2]); a = np.concatenate([a, a * sous])
        return s.place(t, a, irs) * g if len(t) else np.zeros(s.n)
    def grains(s, cad, corps="chaine", g=1, haut=1, vagues=.4, f=.7):
        """Pluie de petits chocs au hasard : minerai, gravier, débris."""
        e = np.clip(1 + s.lent(f, vagues * 1.4), 0, None) * s.w; N = s.r.poisson(cad * e.mean() * s.T); c = np.cumsum(e); t = np.searchsorted(c, s.r.random(N) * c[-1]) / FE
        irs = [s.corps(corps, haut * s.r.uniform(.55, 1.7)) for _ in range(14)]; return norme(s.place(t, s.r.pareto(2.6, N).clip(.03, 5), irs)) * g
    def arcs(s, cad=6, g=1, rafale=9, aigu=0):
        """Arcs électriques : rafales de claquements secs, chacune hachée à 100 Hz."""
        N = max(1, s.r.poisson(cad * s.T)); T, A = [], []
        for t0 in s.r.random(N) * s.T:
            m = 1 + s.r.poisson(rafale); a = s.r.pareto(2.2) * .5 + .3; t = t0 + np.cumsum(s.r.exponential(.006, m)) + np.arange(m) * s.r.choice([0, .01]); T += list(t if s.b else t[t < s.T - .02]); A += list(a * np.exp(-np.arange(m) / (m * .6)) * s.r.uniform(.3, 1, len(t)))
        A = A[:len(T)]; y = np.zeros(s.n); irs = []
        for _ in range(6): L = int(.02 * FE); q = s.r.normal(size=L) * np.exp(-np.arange(L) / (s.r.uniform(.0008, .0035) * FE)); irs.append(q)
        y = s.filtre(s.place(T, A, irs), interp_db(s.f, [(60, -30), (400, -12), (1500, -2), (4000, 2 + aigu), (9000, 0 + aigu), (16000, -10)])); return y / (np.abs(y).max() + 1e-9) * 2.6 * g * np.clip(s.w * 1.4, 0, 1)
    def bulles(s, cad=14, f0=260, f1=1100, g=1, d=.05):
        """Bulles : petites notes qui montent en s'éteignant."""
        y = np.zeros(s.n); N = s.r.poisson(cad * s.T)
        for t0 in s.r.random(N) * s.T:
            f = np.exp(s.r.uniform(np.log(f0), np.log(f1))); dd = d * (f0 / f) ** .5 * s.r.uniform(.6, 1.5); L = int(dd * 6 * FE); t = np.arange(L) / FE
            q = np.sin(2 * np.pi * f * (t + .9 * t * t / dd * .12)) * np.exp(-t / dd) * np.minimum(1, t / .002) * s.r.uniform(.2, 1); i = (int(t0 * FE) + np.arange(L)); i = i % s.n if s.b else i[i < s.n]; y[i] += q[:len(i)] * s.w[i]
        return norme(y) * g if N else y
    def vapeur(s, g=1, f=3200, pulse=0, forme=.3):
        """Vapeur ou gaz sous pression ; pulse = bouffées par seconde."""
        y = s.bruit([(80, -34), (f * .25, -14), (f * .6, -3), (f, 0), (f * 2.2, -4), (f * 5, -16), (20000, -34)]) * (1 + .35 * s.bruit([(5, 0), (60, -6), (300, -40)]))
        if pulse: p = (s.phase(pulse, .1)) % 1; y *= np.exp(-p / forme) * np.minimum(1, p / .03) * 1.8 + .06
        return y * (1 + s.lent(1.2, .2)) * g * s.w ** 1.5
    def tuyau(s, f=110, g=1, q=10, n=9):
        """Écoulement dans un tuyau : souffle grave coloré par les résonances du tube."""
        x = s.bruit([(25, -8), (80, 0), (400, -4), (1500, -14), (5000, -34)]); H = np.full(len(s.f), .12, complex)
        for k in range(1, n + 1): fk = f * k * s.r.uniform(.98, 1.02); H += k ** -.6 / (1 + 1j * q * (s.f / fk - fk / np.maximum(s.f, 1)))
        return norme(s.filtre(x, H)) * (1 + s.lent(.9, .25)) * g * s.w ** 1.4
    def champ(s, f, g=1, batt=.6, rang=(1, 1.5, 2, 3, 4.02, 5, 6.03), rug=.3):
        """Champ d'énergie : accord grave qui bat, saturé, traversé de souffle ; pour le magnétisme et le plasma."""
        y = np.zeros(s.n)
        for i, k in enumerate(rang):
            for d in (-1, 1): y += (i + 1) ** -.7 * np.sin(2 * np.pi * (s.phase(f * k + d * batt * s.r.uniform(.3, 1), .02))) * (1 + s.lent(1.5, .35))
        y = np.tanh(norme(y) * 1.3) * (1 + rug * s.bruit([(8, 0), (70, -4), (260, -40)])); return norme(y) * g * s.w ** 1.4
    def faisceau(s, f=180, g=1, f1=1400, vit=.5):
        """Faisceau laser : train d'impulsions grésillant dont la couleur bouge lentement."""
        p = s.phase(f, .05); y = np.zeros(s.n); c = f1 * 2 ** (s.lent(vit, .45))
        for k in range(1, 40):
            if f * k > 9000: break
            y += np.sin(2 * np.pi * (k * p) + k * k * .37) * np.exp(-(np.log2(f * k / c) / .85) ** 2) + k ** -1.2 * .25 * np.sin(2 * np.pi * k * p)
        return norme(np.tanh(norme(y) * 1.2) * (1 + .35 * s.bruit([(10, 0), (150, -3), (500, -40)]))) * g * s.w ** 1.2
    def grince(s, f=240, g=1, cad=.5, long=.5):
        """Grincement de métal (frottement qui accroche) par moments."""
        e = np.zeros(s.n)
        for t0 in s.temps(cad, .15): u = ((s.t - t0) % s.T if s.b else s.t - t0) / (long * s.r.uniform(.6, 1.3)); e += np.where((u > 0) & (u < 1), np.sin(np.pi * np.clip(u, 0, 1)) ** 1.5, 0) * s.r.uniform(.5, 1)
        p = np.cumsum(s.cyc(f) * (1 + s.lent(1.5, .10))) / FE; 
        if s.b: p += s.t / s.T * (round(p[-1]) - p[-1])
        y = np.zeros(s.n)
        for k in range(1, 18): y += k ** -.8 * np.sin(2 * np.pi * k * p + s.r.random() * 6) * (1 + .5 * s.lent(9, 1))
        x = s.filtre(norme(y) * (1 + .6 * s.bruit([(20, 0), (200, -4), (800, -30)])), s.reso([(620, 9, 1), (1130, 12, .9), (2050, 14, .7), (3300, 16, .4)], .08)); return norme(x) * 1.6 * e * g
    def reso(s, L, sec=.3):
        H = np.full(len(s.f), sec, complex)
        for f, q, g in L: H = H + g / (1 + 1j * q * (s.f / f - f / np.maximum(s.f, 1)))
        return H
    def coup(s, t, corps, g=1, haut=1, n=1, ecart=.05): return s.place([t + i * ecart * s.r.uniform(.8, 1.2) for i in range(n)], [g * .8 ** i for i in range(n)], [s.corps(corps, haut * s.r.uniform(.96, 1.04)) for _ in range(2)])
    def env(s, t0, att, tenue, rel):
        """Enveloppe d'un évènement : montée att, tenue, descente exponentielle rel."""
        u = s.t - t0; return np.where(u < 0, 0, np.where(u < att, u / max(att, 1e-4), np.where(u < att + tenue, 1, np.exp(-np.clip(u - att - tenue, 0, None) / rel))))
    def pschitt(s, t0, g=1, f=3000, tenue=.15, rel=.25): return s.bruit([(80, -34), (f * .25, -12), (f, 0), (f * 2.5, -4), (18000, -26)]) * s.env(t0, .008, tenue, rel) * g
    def glisse(s, t0, d, f0, f1, g=1, dur=.8, k=16, rug=.35, rel=.06):
        """Ton rugueux qui glisse de f0 à f1 (charge, décharge), puis s'éteint en rel secondes."""
        u = np.clip((s.t - t0) / d, 0, 1); f = f0 * (f1 / f0) ** u; f = f * (1 + s.lent(7, .012)); p = np.cumsum(f) / FE; y = np.zeros(s.n)
        for i in range(1, k + 1): y += i ** -dur * s.r.uniform(.35, 1) * np.exp(-f * i / 2600) * (1 + s.lent(11, .4)) * np.sin(2 * np.pi * i * p + s.r.random() * 6)
        return norme(y) * (1 + rug * s.bruit([(15, 0), (120, -4), (500, -40)])) * np.clip((s.t - t0) / .03, 0, 1) * np.where(s.t < t0 + d, 1, np.exp(-np.clip(s.t - t0 - d, 0, None) / rel)) * g
    def boum(s, t0, g=1, f=48, d=.5):
        """Coup sourd : grave qui retombe, avec assez de souffle et d'harmoniques pour s'entendre sur de petites enceintes."""
        u = np.clip(s.t - t0, 0, None); p = 2 * np.pi * (f * u + f * .06 * (1 - np.exp(-u / .04))); y = np.sin(p) + .5 * np.sin(2 * p + .4) * np.exp(-u / (d * .5)) + .35 * np.sin(3 * p + 1) * np.exp(-u / (d * .3))
        n = s.bruit([(60, -4), (180, 0), (600, -7), (2500, -20), (9000, -40)]) * np.exp(-u / (d * .35))
        return np.where(s.t >= t0, (y * np.exp(-u / d) + .8 * n) * np.minimum(1, u / .003), 0) * 1.05 * g
    # ---- finition
    def caisse(s, x, f=140, mel=.5):
        """Le son sort d'une grosse caisse en tôle : quelques résonances larges qui collent les couches ensemble."""
        L = [(f * k * s.r.uniform(.93, 1.07), s.r.uniform(3, 7), k ** -.35) for k in (1, 1.7, 2.6, 3.9, 5.7, 8.3)]; return x * (1 - mel) + mel * s.filtre(x, s.reso(L, .25)) * 1.3
    def salle(s, x, rt=.7, mel=.16, sourd=3500):
        L = min(s.n, int(rt * 1.3 * FE)); t = np.arange(L) / FE; h = s.r.normal(size=L) * 10 ** (-3 * t / rt); h[:int(.006 * FE)] = 0
        for d in (.011, .019, .031, .047): h[int(d * FE)] += 9 * s.r.choice([-1, 1]) * .8
        H = np.zeros(s.n); H[:L] = h / np.sqrt((h * h).sum()); return x + mel * s.filtre(x, np.fft.rfft(H) / (1 + (s.f / sourd) ** 2))

def sonie(x, bloc=.4):
    """Volume perçu approché (pondération K, moyenne des blocs les plus forts), en dB."""
    n = len(x); f = np.fft.rfftfreq(n, 1 / FE); g = (f / 60) ** 2 / (1 + (f / 60) ** 2) * (1 + .58 * (f / 1700) ** 2 / (1 + (f / 1700) ** 2)); y = np.fft.irfft(np.fft.rfft(x) * g, n); m = int(bloc * FE); q = np.add.reduceat(y * y, np.arange(0, n, m)) / m; q = np.sort(q)[::-1]; return 10 * np.log10(q[:max(1, int(len(q) * .4))].mean() + 1e-12) - .7

EQUILIBRE = [(50, -9), (110, -6), (220, -6), (450, -8), (900, -10), (1800, -13), (3600, -17), (8000, -23)]   # octave par octave
def equilibre(s, x, part=.33, borne=9):
    """Ramène en partie chaque octave vers l'équilibre d'une machine réelle, pour qu'aucun son ne soit que du grave (inaudible sur un portable)."""
    P = np.abs(np.fft.rfft(x)) ** 2; c = np.array([e[0] for e in EQUILIBRE]); B = np.array([P[(s.f >= f / 1.41) & (s.f < f * 1.41)].sum() for f in c]); B = 10 * np.log10(B / B.sum() + 1e-6)
    d = np.clip((np.array([e[1] for e in EQUILIBRE]) - B) * part, -borne, borne); return s.filtre(x, 10 ** (np.interp(np.log2(np.maximum(s.f, 1)), np.log2(c), d) / 20))

def finit(s, x, cible, crete=.82):
    """Coupe l'extrême grave et adoucit l'aigu, sature un peu, met au volume voulu sans dépasser la crête."""
    H = (s.f / 38) ** 2 / (1 + (s.f / 38) ** 2) / np.sqrt(1 + (s.f / 9500) ** 4); x = equilibre(s, s.filtre(x, H)); x = x * 10 ** ((cible - sonie(x)) / 20)
    for _ in range(3): x = np.tanh(x / crete) * crete; x = x * 10 ** (np.clip(cible - sonie(x), -6, 3) / 20)
    return np.clip(np.tanh(x / .92) * .92, -.95, .95)
