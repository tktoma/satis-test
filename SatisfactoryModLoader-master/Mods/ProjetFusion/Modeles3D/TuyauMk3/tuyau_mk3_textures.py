"""Textures du tuyau Mk3 du Projet Fusion (2026-12-14), dessinées de zéro.
Le tuyau Mk3 garde le mesh SM_Pipe du jeu (raccords, supports, pompes compatibles) et son matériau maître
MMU_Pipeline (déformation le long du tracé, peinture du joueur). Seules changent les 3 textures, dans un
Material Instance enfant de MI_PipelineBase, comme MI_PipeMK2 du jeu.
Disposition (mesurée sur le mesh SM_Pipe) : U = le long du tuyau (0..1 = un tronçon), V = le tour du tuyau.
Codage (relevé sur les textures du jeu) :
  Albedo RGB = détail en niveaux de gris (multiplié par la peinture) ; Alpha = masque de peinture
  (≈ 64 = couleur principale, 255 = zones « métal » à la couleur secondaire).
  Roughness (paramètre « Roghness ») : R = métal, G = rugosité.
Mk3 : deux larges bandes de renfort boulonnées autour du tuyau, une soudure au milieu, des rainures fines
le long du tuyau sur les bandes, une surface brossée.
python3 tuyau_mk3_textures.py <dossier>
"""
import sys, os, math
import numpy as np
from PIL import Image

N = 1024
OUT = sys.argv[1] if len(sys.argv) > 1 else "."
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)
u = np.linspace(0, 1, N, endpoint=False)[None, :].repeat(N, 0)     # colonnes = le long du tuyau
v = np.linspace(0, 1, N, endpoint=False)[:, None].repeat(N, 1)     # lignes = le tour

def smooth_step(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1); return t * t * (3 - 2 * t)

def band(c, half, soft=0.004):
    return smooth_step(c - half - soft, c - half, u) * (1 - smooth_step(c + half, c + half + soft, u))

# --- surface brossée (traits le long du tuyau) + bruit léger
streak = rng.normal(0, 1, (N, 1)).repeat(N, 1)
streak = np.convolve(streak[:, 0], np.ones(5) / 5, mode="same")[:, None].repeat(N, 1)
noise = rng.normal(0, 1, (N // 8, N // 8))
noise = np.array(Image.fromarray(((noise - noise.min()) / np.ptp(noise) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)) / 255.0
gray = 0.80 + 0.03 * streak + 0.05 * (noise - 0.5)

# --- deux bandes de renfort, soudure au milieu
B1, B2, HALF = 0.36, 0.64, 0.085
bands = np.clip(band(B1, HALF) + band(B2, HALF), 0, 1)
seam = band(0.5, 0.006, 0.003)
# rainures fines sur les bandes (le long du tuyau : lignes de V constant), 24 autour
grooves = bands * (1 - smooth_step(0.0, 0.25, np.abs(((v * 24) % 1.0) - 0.5) * 2))
# bords des bandes (petit chanfrein sombre)
edges = np.zeros_like(u)
for c in (B1, B2):
    for s in (-1, 1):
        edges += band(c + s * HALF, 0.006, 0.003)
# boulons : 8 autour du tuyau, sur chaque bande, en 2 rangées
bolts = np.zeros_like(u)
for c in (B1, B2):
    for du in (-0.05, 0.05):
        for k in range(8):
            cv = (k + 0.5) / 8
            d = np.sqrt(((u - (c + du)) * 1.0) ** 2 + (np.minimum(np.abs(v - cv), 1 - np.abs(v - cv)) * 1.0) ** 2)
            bolts = np.maximum(bolts, 1 - smooth_step(0.010, 0.014, d))
# zone du bas de la texture (V 0,85-1) : le jeu y range des motifs de bride ; on y met une surface neutre

albedo = gray * (1 - 0.25 * bands) + 0.08 * bands
albedo = albedo * (1 - 0.45 * grooves) * (1 - 0.55 * edges) * (1 - 0.6 * seam)
albedo = np.where(bolts > 0.5, 0.72 + 0.1 * noise, albedo)
mask = 64 + (255 - 64) * np.clip(bands - edges * 0.5, 0, 1)
mask = np.where(bolts > 0.5, 64, mask)

rgb = (np.clip(albedo, 0, 1) * 255).astype(np.uint8)
alb = np.dstack([rgb, rgb, rgb, mask.astype(np.uint8)])
Image.fromarray(alb, "RGBA").save(os.path.join(OUT, "TX_TuyauMk3_Albedo.png"))

# --- métal / rugosité
metal = np.clip(bands * 0.85 + bolts * 0.9, 0, 1)
rough = 0.62 - 0.30 * bands - 0.2 * bolts + 0.06 * (noise - 0.5) + 0.15 * grooves
mr = np.dstack([(metal * 255).astype(np.uint8), (np.clip(rough, 0, 1) * 255).astype(np.uint8), np.zeros((N, N), np.uint8)])
Image.fromarray(mr, "RGB").save(os.path.join(OUT, "TX_TuyauMk3_Roughness.png"))

# --- normales depuis une carte de hauteur
h = 1.0 * bands - 0.6 * grooves - 0.8 * edges - 1.0 * seam + 1.6 * bolts + 0.04 * streak
gy, gx = np.gradient(h)
strength = 6.0
nx, ny, nz = -gx * strength, -gy * strength, np.ones_like(h)
l = np.sqrt(nx ** 2 + ny ** 2 + nz ** 2)
nrm = np.dstack([(nx / l * 0.5 + 0.5), (ny / l * 0.5 + 0.5), (nz / l * 0.5 + 0.5)])
Image.fromarray((nrm * 255).astype(np.uint8), "RGB").save(os.path.join(OUT, "TX_TuyauMk3_Normal.png"))

# --- aperçu : peinture orange (principale) et gris acier (secondaire) appliquées comme le jeu
prim = np.array([0.98, 0.58, 0.29]); sec = np.array([0.35, 0.38, 0.42])
m = (mask[..., None] - 64) / (255 - 64)
paint = prim * (1 - m) + sec * m
prev = np.clip(albedo[..., None] * paint * 1.15, 0, 1)
Image.fromarray((prev * 255).astype(np.uint8)).save(os.path.join(OUT, "apercu_peint.png"))
print("FINI", OUT)
