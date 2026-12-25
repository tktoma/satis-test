# Objets repris après la revue du 22/12 (choix de tktoma : « Faire » = pistes de la revue + ses remarques).
# Exécuté dans design_objets.py (mêmes outils). Règle suivie : comment on le porte, comment on l'empile, par où ça entre
# et par où ça sort ; plus de socle rond « trophée », plus de sphère qui flotte, usure et étiquettes FICSIT.
from PIL import ImageDraw, ImageFont, ImageFilter, ImageOps

ECHELLE.update(Lithium=3.0, TerresRares=2.8, Thorium=2.8, Iridium=2.3, Bore=2.7, Laitier=2.8, BoueRouge=1.75, Gypse=2.7,
               Glace=2.5, GlaceCarbonique=2.5, LingotLithium=1.35, LingotNeodyme=1.3, AlliageIrNeutronium=1.4, BlindageEtrange=1.25,
               CarbureBore=1.5, Graphite=1.5, PlaqueNeutronium=1.4, VerreNucleaire=1.5, BlocCompresse=1.7, CristalStellaire=1.6,
               NitrureBore=1.6, PoussiereEtoile=1.6, PastilleFusion=1.5, PastilleDHe3=1.5, BidonAzoteLiquide=1.4,
               AimantPermanent=1.5, AimantSupra=1.5, StabilisateurPlasma=1.4, StabilisateurChamp=1.5, EmetteurLaser=1.4,
               BatteriePhotonique=1.7, ProcesseurQuarks=1.5, ChargeNeutrons=1.7, Monopole=1.7, Neutronium=1.7, MatiereEtrange=1.7,
               MatiereExotique=1.7, Antimatiere=1.8, TrouNoir=1.5, TrouNoirEncapsule=1.5, CapsuleTrouNoir=1.5, CapsuleOrbitale=2.2,
               SondeExtraction=1.9, ArcheCoque=2.1, ArchePropulseur=1.9, ArcheMoteur=1.7, ArcheCoeur=1.9)
DETAIL.update(EmetteurLaser=0.42, Neutronium=0.4, MatiereExotique=0.4, TrouNoirEncapsule=0.4, CapsuleTrouNoir=0.4, AimantSupra=0.35, Antimatiere=0.42)
PULSE.update(TrouNoirEncapsule=0.6, BatteriePhotonique=0.25, Antimatiere=0.5, StabilisateurChamp=0.3, Monopole=0.3, ArcheCoeur=0.35, PastilleFusion=0.3, PastilleDHe3=0.3, MatiereEtrange=0.4)

# ------------------------------------------------------------------ étiquettes
POLICE = "/usr/share/fonts/truetype/dejavu/DejaVuSansCondensed-Bold.ttf"
def image_etiquette(texte, w, h, fond, encre, dessin=None, sale=0.35, marge=0.86):
    """Image d'une étiquette (texte centré ; « FICSIT » = logotype) avec éraflures. dessin(d, W, H) : par-dessus."""
    K = 512 / max(w, h); W, H = max(8, int(w * K)), max(8, int(h * K))
    im = Image.new("RGB", (W, H), fond); d = ImageDraw.Draw(im)
    lignes = texte.split("\n") if texte else []
    for i, t in enumerate(lignes):
        hl = H * marge / len(lignes); y0 = H * (1 - marge) / 2 + i * hl
        if t == "FICSIT":
            lg = Image.open(os.path.join(ICI, "logo_ficsit.png")).convert("L"); k = min(W * marge / lg.width, hl * 0.9 / lg.height)
            lg = lg.resize((max(1, int(lg.width * k)), max(1, int(lg.height * k))), Image.LANCZOS)
            im.paste(encre, (int((W - lg.width) / 2), int(y0 + (hl - lg.height) / 2)), lg); continue
        ft = ImageFont.truetype(POLICE, 200); b = d.textbbox((0, 0), t, font=ft)
        ft = ImageFont.truetype(POLICE, max(6, int(200 * min(W * marge / (b[2] - b[0]), hl * 0.92 / (b[3] - b[1]))))); b = d.textbbox((0, 0), t, font=ft)
        d.text(((W - b[2] + b[0]) / 2 - b[0], y0 + (hl - b[3] + b[1]) / 2 - b[1]), t, font=ft, fill=encre)
    if dessin: dessin(d, W, H)
    if sale > 0:
        rnd = random.Random(texte + str(w)); cache = Image.new("L", (W, H), 0); dc = ImageDraw.Draw(cache)
        for _ in range(int(60 * sale)):
            x, y = rnd.uniform(0, W), rnd.uniform(0, H); a = rnd.uniform(-0.5, 0.5); L_ = rnd.uniform(10, 90)
            dc.line((x, y, x + L_ * math.cos(a), y + L_ * math.sin(a)), fill=int(rnd.uniform(60, 190)), width=rnd.choice((1, 1, 2, 3)))
        im = Image.composite(Image.new("RGB", (W, H), tuple(int(c * 0.55 + 60) for c in fond)), im, cache)
    return im

def etiquette(texte, w, h, loc, rot=(math.pi / 2, 0, 0), fond=(240, 190, 30), encre=(24, 24, 26), place_uv=2.2, lum=0.0, met=0.0, rug=0.5, dessin=None, sale=0.35, M=None, ajoute=True):
    """Plaque imprimée (2 triangles) ; par défaut verticale, tournée vers -Y (face des icônes). M = matrice complète à la place de loc/rot."""
    nom = "decal_%d" % len(MATS); pim = image_etiquette(texte, w, h, fond, encre, dessin, sale)
    fp = os.path.join(TMP, "%s_%s.png" % (nom, abs(hash((texte, w, h, fond))) % 10**8)); pim.save(fp)
    m = bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    uv = nt.nodes.new("ShaderNodeUVMap"); uv.uv_map = "decal"; t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(fp)
    nt.links.new(uv.outputs[0], t.inputs[0]); nt.links.new(t.outputs[0], p.inputs["Base Color"]); p.inputs["Roughness"].default_value = rug; p.inputs["Metallic"].default_value = met
    if lum > 0: nt.links.new(t.outputs[0], p.inputs["Emission Color"]); p.inputs["Emission Strength"].default_value = lum
    MATS[nom] = dict(met=met, rug=rug, lum=lum, couleur=t.outputs["Color"], p=p, relief=0, decal=place_uv)
    me = bpy.data.meshes.new(nom); me.from_pydata([(-w / 2, -h / 2, 0), (w / 2, -h / 2, 0), (w / 2, h / 2, 0), (-w / 2, h / 2, 0)], [], [(0, 1, 2, 3)])
    l = me.uv_layers.new(name="decal")
    for k, c in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))): l.data[k].uv = c
    o = bpy.data.objects.new(nom, me); SC.collection.objects.link(o)
    o.data.transform(M if M is not None else Matrix.Translation(loc) @ Euler(rot).to_matrix().to_4x4()); me.materials.append(m)
    if ajoute: OBJS.append(o)
    return o

def danger(taille, loc, rot=(math.pi / 2, 0, 0), signe="!"):
    """Triangle de danger jaune (signe : ! eclair flamme)."""
    def des(d, W, H):
        d.polygon([(W * .5, H * .06), (W * .96, H * .92), (W * .04, H * .92)], fill=(24, 24, 26)); d.polygon([(W * .5, H * .17), (W * .87, H * .86), (W * .13, H * .86)], fill=(240, 190, 30))
        if signe == "eclair": d.polygon([(W * x, H * y) for x, y in ((.55, .3), (.38, .62), (.5, .62), (.43, .84), (.64, .52), (.52, .52))], fill=(24, 24, 26))
        elif signe == "flamme": d.polygon([(W * x, H * y) for x, y in ((.5, .34), (.6, .5), (.62, .44), (.68, .62), (.62, .8), (.38, .8), (.32, .64), (.4, .52), (.43, .6))], fill=(24, 24, 26))
        else: d.polygon([(W * .46, H * .38), (W * .54, H * .38), (W * .525, H * .65), (W * .475, H * .65)], fill=(24, 24, 26)); d.ellipse((W * .46, H * .7, W * .54, H * .78), fill=(24, 24, 26))
    return etiquette("", taille, taille, loc, rot, fond=(226, 228, 230), dessin=des, sale=0.2)

def fic(w, loc, rot=(math.pi / 2, 0, 0), fond=(250, 149, 73), encre=(30, 30, 34), **k): return etiquette("FICSIT", w, w * 0.3, loc, rot, fond=fond, encre=encre, **k)

def special(o, **reglages):
    """Sort l'objet du modèle cuit : il garde son propre emplacement de matériau dans Unreal."""
    OBJS.remove(o); SPECIAUX.append((o, reglages)); return o

def fumee_jeu(r, h, z=0.0, couleur=(225, 238, 255), n=3):
    """Nappe de fumée du modèle (cartes croisées, matériau M_PFFumee dans Unreal)."""
    if PASSE != "modele": return
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap")
    for k in range(n):
        a = math.pi * k / n + 0.35; c, s = math.cos(a) * r, math.sin(a) * r
        f = bm.faces.new([bm.verts.new(p) for p in ((-c, -s, z), (c, s, z), (c, s, z + h), (-c, -s, z + h))])
        for l, u in zip(f.loops, ((0, 1), (1, 1), (1, 0), (0, 0))): l[uvl].uv = u
    me = bpy.data.meshes.new("fumee"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("fumee", me); SC.collection.objects.link(o); OBJS.append(o)
    special(o, materiau="fumee", couleur=list(couleur))

def cable(points, r, mat, res=10): return tube_courbe([Vector(p) for p in points], r, mat, res=res, bev=2)
def barre(a, b, r, mat, n=12):
    a, b = Vector(a), Vector(b); o = cyl(r, (b - a).length, mat=mat, n=n)
    o.data.transform(Matrix.Translation((a + b) / 2) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()); return o

def poignee(l, h, loc, mat=None, ep=2.6, axe="x"):
    g = [boite(l, ep, ep, loc=(0, 0, h), mat=mat or SOMBRE, bevel=0.6)] + [boite(ep, ep, h, loc=(s * (l / 2 - ep / 2), 0, h / 2), mat=mat or SOMBRE, bevel=0.6) for s in (-1, 1)]
    place(g, Matrix.Translation(loc) @ (Matrix.Rotation(math.pi / 2, 4, "Z") if axe == "y" else Matrix.Identity(4))); return g

# ================================================================== minerais
def bloc(r, loc, mat, graine, aplati=1.0, irreg=0.42, allonge=(1, 1, 1), tris=110):
    """Bloc à grandes facettes, ~110 triangles (comme les minerais du jeu), coupé au ras du sol."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=r); o = bpy.context.object; off = Vector((graine * 3.1, graine * 7.7, graine * 1.3))
    for v in o.data.vertices:
        n = _noise.noise(v.co * (1.3 / r) + off) + 0.4 * _noise.noise(v.co * (3.2 / r) + off * 2)
        v.co *= 1 + irreg * n
    o.data.transform(Euler((graine * 0.7, graine * 1.3, graine * 2.1)).to_matrix().to_4x4())
    o.data.transform(Matrix.Translation(loc) @ Matrix.Diagonal((*allonge[:2], allonge[2] * aplati, 1)))
    d = o.modifiers.new("d", "DECIMATE"); d.ratio = tris / len(o.data.polygons); bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="d")
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, 0), plane_no=(0, 0, -1), clear_outer=True)
    bm.to_mesh(o.data); bm.free()
    q_ = globals()["Q"]; globals()["Q"] = 1.0; fin(o, mat); globals()["Q"] = q_
    return aretes_vives(o, 20)

def amas(mats, graine, R=25, n=8, base=True):
    """Tas plein : une masse au sol + des blocs enfoncés dedans, plus haut au centre."""
    rnd = random.Random(graine); g = []
    if base: g.append(bloc(R * 0.82, (0, 0, 2), mats[0], graine + 0.5, aplati=0.52, irreg=0.25, tris=130))
    g.append(bloc(R * 0.52, (rnd.uniform(-3, 3), rnd.uniform(-3, 3), 14), mats[0], graine + 0.9, aplati=0.85))
    for k in range(n):
        a = 2 * math.pi * (k + rnd.uniform(-0.25, 0.25)) / n; r = R * rnd.uniform(0.3, 0.44); d = R * rnd.uniform(0.58, 0.8)
        g.append(bloc(r, (d * math.cos(a), d * math.sin(a), r * rnd.uniform(0.35, 0.6)), mats[k % len(mats)], graine + k * 1.7 + 2, aplati=rnd.uniform(0.7, 0.95)))
    return g

def surface(az, el, C=(0, 0, 4)):
    """Point et normale de la surface vue depuis le centre dans la direction (azimut, élévation) en degrés."""
    bpy.context.view_layer.update(); d = Vector((math.cos(math.radians(az)) * math.cos(math.radians(el)), math.sin(math.radians(az)) * math.cos(math.radians(el)), math.sin(math.radians(el))))
    ok, p, n, *_ = SC.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector(C) + d * 200, -d)
    return (p, n) if ok else (Vector(C) + d * 20, d)

AXES = [(-62, 38), (-20, 30), (-100, 25), (25, 45), (-55, 68), (70, 40), (130, 35), (180, 30), (-140, 48), (-5, 62), (-80, 52), (-40, 14), (-115, 60), (40, 18)]

@design
def Lithium():
    """Lépidolite rose-lilas en gros blocs, livres de mica en feuillets, cristaux de spodumène vert pâle plantés dans la roche."""
    lepi = matiere("lepidolite", (184, 122, 180), met=0.35, rug=0.3, bruit=0.25, usure=0.6, salete=0.45, sombre=(74, 40, 80), relief=0.6, grain=1.2, reflets=0.25)
    lep2 = matiere("lepidolite2", (150, 96, 156), met=0.35, rug=0.36, bruit=0.25, usure=0.55, salete=0.5, sombre=(60, 32, 66), relief=0.6, grain=1.2)
    mica = matiere("mica", (236, 204, 236), met=0.75, rug=0.14, bruit=0.12, usure=0.2, relief=0.3, grain=2.0)
    spod = matiere("spodumene", (176, 226, 186), met=0.0, rug=0.12, bruit=0.1, relief=0.2, reflets=0.5, usure=0.6)
    amas([lepi, lep2], 1); rnd = random.Random(2)
    for k, (a, e) in enumerate(AXES[:12]):
        p, n = surface(a, e)
        if k % 2 == 0:
            for j in range(3): cristal_pointe(p - n * 3, n + Vector((rnd.uniform(-.5, .5), rnd.uniform(-.5, .5), rnd.uniform(0, .5))), rnd.uniform(9, 15), rnd.uniform(1.8, 2.8), spod, n=6)
        else:
            q_ = n.to_track_quat("Z", "Y").to_matrix().to_4x4()
            for j in range(4):
                b = boite(9 - j, 7.5 - j * .7, 0.9, mat=mica); b.data.transform(Matrix.Translation(p + n * (j * 0.95 - .5)) @ q_ @ Matrix.Rotation(j * 0.13 + k, 4, "Z"))

@design
def TerresRares():
    """Bastnäsite brun-rouge, grappes de monazite couleur miel."""
    roc = matiere("bastnasite", (138, 68, 42), met=0.15, rug=0.42, bruit=0.3, usure=0.55, salete=0.55, sombre=(52, 22, 15), relief=0.7, grain=1.0, reflets=0.15)
    ro2 = matiere("bastnasite2", (104, 58, 44), met=0.15, rug=0.5, bruit=0.3, usure=0.5, salete=0.55, sombre=(40, 20, 15), relief=0.7)
    miel = matiere("monazite", (240, 160, 62), met=0.2, rug=0.12, bruit=0.1, lum=0.35, lum_rgb=(255, 150, 60), reflets=0.6, usure=0.5)
    amas([roc, ro2], 11); rnd = random.Random(5)
    for k, (a, e) in enumerate(AXES[:11]):
        p, n = surface(a, e)
        for j in range(4 if k < 6 else 2): cristal_pointe(p - n * 2.5, n + Vector((rnd.uniform(-.8, .8), rnd.uniform(-.8, .8), rnd.uniform(0, .6))), rnd.uniform(7, 14), rnd.uniform(1.8, 3), miel, n=6)

@design
def Thorium():
    """Thorianite : gros cubes gris-noir brillants qui sortent d'une roche gris-vert, traces lumineuses vertes."""
    roc = matiere("roche_th", (112, 128, 104), met=0.15, rug=0.45, bruit=0.25, usure=0.5, salete=0.55, relief=0.7, grain=1.1, reflets=0.15)
    ro2 = matiere("roche_th2", (86, 102, 84), met=0.15, rug=0.5, bruit=0.25, usure=0.5, salete=0.55, relief=0.7, grain=1.1)
    cube = matiere("thorianite", (104, 112, 116), met=0.6, rug=0.34, usure=1.0, reflets=0.3, bruit=0.12, sombre=(18, 20, 22))
    vert = matiere("lueur_th", (140, 255, 120), lum=1.6, lum_rgb=(120, 255, 100))
    amas([roc, ro2], 21); rnd = random.Random(8)
    for k, (a, e) in enumerate(AXES):
        p, n = surface(a, e); c = rnd.uniform(6, 11) if k < 10 else 5
        b = boite(c, c, c, mat=cube, bevel=0.35); b.data.transform(Matrix.Translation(p + n * c * 0.12) @ Euler((rnd.uniform(0, 1), rnd.uniform(0, 1), rnd.uniform(0, 3))).to_matrix().to_4x4())
        if k % 3 == 0:
            p2, n2 = surface(a + 14, e - 8); s = boite(3.2, 1.6, 1.6, mat=vert); s.data.transform(Matrix.Translation(p2) @ n2.to_track_quat("Z", "Y").to_matrix().to_4x4())

def widman(W=768):
    """Figures de Widmanstätten : lamelles croisées à 60° dans le métal poli gravé."""
    rnd = random.Random(12); im = Image.new("RGB", (W, W), (150, 153, 160)); d = ImageDraw.Draw(im)
    for _ in range(420):
        a = math.radians(rnd.choice((8, 68, 128)) + rnd.uniform(-1.5, 1.5)); x, y = rnd.uniform(0, W), rnd.uniform(0, W); L_ = rnd.uniform(60, 330); v = rnd.choice((92, 120, 178, 205, 226))
        d.line((x, y, x + L_ * math.cos(a), y + L_ * math.sin(a)), fill=(v, v + 2, v + 8), width=rnd.choice((3, 5, 8, 11)))
    return im

@design
def Iridium():
    """Une seule grosse météorite ferreuse sciée : croûte de fusion noire à creux, coupe polie gravée (figures de Widmanstätten)."""
    croute = matiere("croute", (58, 48, 42), met=0.4, rug=0.62, bruit=0.25, usure=0.7, salete=0.5, sombre=(20, 16, 14), relief=0.9, grain=0.8)
    o = bloc(27, (0, 0, 20), croute, 33, aplati=0.86, irreg=0.36, allonge=(1.2, 0.95, 1), tris=520)
    n = Vector((0.42, -0.78, 0.5)).normalized(); c = Vector((0, 0, 20)) + n * 11
    bm = bmesh.new(); bm.from_mesh(o.data)
    res = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=c, plane_no=n, clear_outer=True)
    bord = [v.co.copy() for v in res["geom_cut"] if isinstance(v, bmesh.types.BMVert)]; bm.to_mesh(o.data); bm.free()
    q_ = n.to_track_quat("Z", "Y").to_matrix(); u, v = q_ @ Vector((1, 0, 0)), q_ @ Vector((0, 1, 0)); ctr = sum(bord, Vector()) / len(bord)
    bord.sort(key=lambda p: math.atan2((p - ctr).dot(v), (p - ctr).dot(u)))
    fp = os.path.join(TMP, "widman.png"); widman().save(fp)
    def coupe(contour, M=None):
        e = etiquette("", 60, 60, (0, 0, 0), met=1.0, rug=0.2, place_uv=1.3, sale=0); m = e.data.materials[0]
        next(x for x in m.node_tree.nodes if x.type == "TEX_IMAGE").image = bpy.data.images.load(fp, check_existing=True)
        me = bpy.data.meshes.new("coupe"); me.from_pydata(contour, [], [tuple(range(len(contour)))]); l = me.uv_layers.new(name="decal")
        for p in me.polygons:
            for li in p.loop_indices: w = Vector(contour[me.loops[li].vertex_index]) - ctr; l.data[li].uv = (w.dot(u) / 60 + .5, w.dot(v) / 60 + .5)
        me.materials.append(m); e.data = me
        if M is not None: me.transform(M)
        return e
    coupe([p + n * 0.05 for p in bord])

@design
def Bore():
    """Borax en prismes bleutés plantés dans l'ulexite crème fibreuse : deux minéraux bien séparés."""
    borax = matiere("borax", (150, 196, 232), met=0.05, rug=0.12, bruit=0.12, usure=0.8, salete=0.35, sombre=(70, 110, 160), relief=0.1, reflets=0.6)
    ulex = matiere("ulexite", (214, 190, 146), met=0.05, rug=0.5, bruit=0.3, usure=0.5, salete=0.55, sombre=(110, 84, 54), relief=0.7, grain=1.4)
    amas([ulex], 41, n=7); rnd = random.Random(4)
    for k, (a, e) in enumerate(AXES):
        p, n = surface(a, e); L_ = rnd.uniform(14, 24) if k < 9 else 10; w = rnd.uniform(5.5, 8)
        d = (n + Vector((rnd.uniform(-.4, .4), rnd.uniform(-.4, .4), .3))).normalized(); M = Matrix.Translation(p - d * 4) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4() @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z")
        o = prisme([(-w / 2, -w * .3), (w * .3, -w * .4), (w / 2, w * .25), (-w * .3, w * .4)], L_, loc=(0, 0, L_ / 2), mat=borax, bevel=0.5); o.data.transform(M)

@design
def Laitier():
    """Laitier vitreux : blocs sombres à reflets de verre, taches de rouille. Allégé (déchet produit en masse)."""
    lait = matiere("laitier", (66, 68, 76), met=0.35, rug=0.26, bruit=0.3, usure=0.6, salete=0.6, sombre=(18, 18, 22), relief=1.0, grain=1.6, reflets=0.4)
    vitre = matiere("laitier_vitreux", (44, 52, 74), met=0.5, rug=0.05, bruit=0.25, relief=0.25, reflets=0.9, usure=0.9)
    rouille = matiere("rouille", (128, 64, 34), met=0.2, rug=0.7, bruit=0.4, relief=0.8, sombre=(50, 26, 16))
    amas([lait, vitre, lait, rouille], 51, n=6)

@design
def BoueRouge():
    """Une boue ne tient pas seule sur un tapis : bac FICSIT rempli à ras bord, coulures sur les flancs, surface craquelée."""
    boue = matiere("boue", (176, 62, 34), met=0.0, rug=0.55, bruit=0.25, usure=0.2, salete=0.55, sombre=(80, 22, 10), relief=0.9, grain=0.9, reflets=0.35, fissures=0.8)
    X, Y, H = 74, 52, 30
    boite(X - 6, Y - 6, 4, loc=(0, 0, 8), mat=SOMBRE)
    for s in (-1, 1):
        g = boite(X, 3, H, loc=(0, 0, 0), mat=GRIS, bevel=0.5); g.data.transform(Matrix.Translation((0, s * Y / 2, 6 + H / 2)) @ Matrix.Rotation(-s * 0.12, 4, "X"))
        g = boite(3, Y + 2, H, loc=(0, 0, 0), mat=GRIS, bevel=0.5); g.data.transform(Matrix.Translation((s * X / 2, 0, 6 + H / 2)) @ Matrix.Rotation(s * 0.12, 4, "Y"))
        boite(X + 10, 5, 4.4, loc=(0, s * (Y / 2 + 2), 6 + H), mat=ORANGE, bevel=0.8); boite(5, Y - 1, 4, loc=(s * (X / 2 + 2.5), 0, 6 + H), mat=ORANGE, bevel=0.8)
        boite(X + 2, 8, 6, loc=(0, s * 16, 3), mat=SOMBRE, bevel=0.6)
        for x in (-24, 0, 24): boite(4, 3, H - 2, loc=(x, s * (Y / 2 + 1.5), 6 + H / 2), rot=(-s * 0.12, 0, 0), mat=GRIS)
        cyl(3.2, 5, loc=(s * (X / 2 + 3), 0, 6 + H - 9), rot=(0, math.pi / 2, 0), mat=ACIER, n=16)
    # boue : grille bosselée qui déborde
    nx, ny = 15, 11; vs = []; fs = []
    for j in range(ny):
        for i in range(nx):
            x, y = (i / (nx - 1) - .5) * (X + 1), (j / (ny - 1) - .5) * (Y + 1); b = (1 - (2 * i / (nx - 1) - 1) ** 4) * (1 - (2 * j / (ny - 1) - 1) ** 4)
            vs.append((x, y, H + 2 + 12 * b ** .7 + 6 * b * _noise.noise(Vector((x * .06, y * .06, 3)))))
    for j in range(ny - 1):
        for i in range(nx - 1): a = j * nx + i; fs.append((a, a + 1, a + nx + 1, a + nx))
    me = bpy.data.meshes.new("boue"); me.from_pydata(vs, [], fs); o = bpy.data.objects.new("boue", me); SC.collection.objects.link(o); fin(o, boue)
    rnd = random.Random(3)
    for k, (x, l) in enumerate(((-26, 15), (-13, 7), (14, 19), (29, 9))):      # coulures par-dessus le rebord
        w = rnd.uniform(7, 11); fin(profil_revolution([(0, -l), (w * .3, -l * .92), (w * .42, -l * .5), (w * .5, 0), (w * .4, 3), (0, 4)], 10), boue).data.transform(Matrix.Translation((x, -Y / 2 - 4.2, 6 + H + 1)) @ Matrix.Diagonal((1, .35, 1, 1)))
    etiquette("FICSIT", 20, 6, (-12, -Y / 2 - 2.4, 16), rot=(math.pi / 2 + .12, 0, 0), fond=(95, 102, 140), encre=(226, 228, 230)); danger(11, (12.5, -Y / 2 - 2.6, 15), rot=(math.pi / 2 + .12, 0, 0))

@design
def Gypse():
    """Roses des sables couchées dans leur sable : lames épaisses en rosace, centre ouvert."""
    beige = matiere("gypse", (226, 200, 160), met=0.0, rug=0.5, bruit=0.22, usure=0.9, salete=0.7, sombre=(128, 98, 64), relief=0.5, grain=1.5)
    sable = matiere("sable", (190, 158, 114), met=0.0, rug=0.9, bruit=0.25, usure=0.3, salete=0.6, sombre=(110, 84, 54), relief=0.8, grain=2.2)
    bloc(23, (0, 0, 1), sable, 71, aplati=0.35, irreg=0.2, allonge=(1.15, 1, 1), tris=140); rnd = random.Random(8)
    def lame(M, t):
        n = 9; p = [(math.cos(2 * math.pi * j / n) * t * rnd.uniform(.92, 1.06), math.sin(2 * math.pi * j / n) * t * .85) for j in range(n)]
        me = bpy.data.meshes.new("l"); me.from_pydata([(x, y, 0) for x, y in p] + [(0, 0, t * .13), (0, 0, -t * .13)], [], [(j, (j + 1) % n, n) for j in range(n)] + [((j + 1) % n, j, n + 1) for j in range(n)])
        o = bpy.data.objects.new("l", me); SC.collection.objects.link(o); fin(o, beige); o.data.transform(M)
    for (x, y, z, t, ix, iy) in ((-9, -5, 11, 13, .25, -.25), (13, 8, 9, 11, -.2, .35), (10, -15, 6, 8, .6, .3), (-14, 14, 7, 9, -.5, -.3)):
        T = Matrix.Translation((x, y, z)) @ Matrix.Rotation(ix, 4, "X") @ Matrix.Rotation(iy, 4, "Y")
        for c, (nb, inc, rr) in enumerate(((8, 28, .62), (6, 52, .42), (4, 74, .2))):
            for j in range(nb):
                a = 2 * math.pi * j / nb + c * .5 + rnd.uniform(-.12, .12)
                lame(T @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((t * rr, 0, t * .12 * c)) @ Matrix.Rotation(math.radians(-inc), 4, "Y") @ Matrix.Rotation(rnd.uniform(-.2, .2), 4, "X"), t * (.66 - c * .08))

@design
def Glace():
    """Blocs de glace taillés, fêlures blanches prises dans la masse."""
    k = dict(met=0.35, usure=0.9, salete=0.12, reflets=1.0, relief=0.03, grain=0.5)
    pile_blocs([matiere("glace", (142, 202, 240), rug=0.05, bruit=0.12, sombre=(60, 115, 170), fissures=0.75, **k), matiere("glace_claire", (180, 222, 248), rug=0.03, bruit=0.06, sombre=(90, 150, 200), fissures=0.6, **k),
                matiere("glace_profonde", (88, 160, 216), rug=0.04, bruit=0.15, sombre=(35, 85, 145), fissures=0.8, **k), matiere("glace_eclat", (244, 251, 255), rug=0.02, bruit=0.02, sombre=(140, 190, 225), **k)], 1)

@design
def GlaceCarbonique():
    """Mêmes blocs, blancs, avec leur fumée froide : dans l'icône et en jeu (emplacement M_PFFumee)."""
    k = dict(met=0.12, usure=0.6, salete=0.15, reflets=1.0, relief=0.04, grain=0.7)
    pile_blocs([matiere("carbo", (238, 242, 247), rug=0.07, bruit=0.05, sombre=(165, 178, 198), **k), matiere("carbo_clair", (252, 253, 255), rug=0.05, bruit=0.02, sombre=(190, 202, 218), **k),
                matiere("carbo_ombre", (204, 215, 229), rug=0.06, bruit=0.06, sombre=(130, 146, 172), **k), matiere("carbo_eclat", (255, 255, 255), rug=0.03, bruit=0.0, sombre=(200, 210, 225), **k)], 40)
    if PASSE == "icone": fumee((0, 2, 30), (58, 46, 22), densite=0.06); fumee((-6, -16, 6), (40, 14, 10), densite=0.05)
    fumee_jeu(34, 30, z=0)

@design
def CristalStellaire():
    """Un seul grand cristal né dans une étoile : prisme à deux pointes, éclats de lumière au cœur, planté dans sa gangue brûlée."""
    k = dict(met=0.45, rug=0.08, reflets=0.8, usure=1.0, bruit=0.2)
    corps = matiere("stellaire", (232, 168, 58), sombre=(120, 60, 14), lum=1.6, points=((255, 246, 214), 0.16, 0.16), **k)
    pointe = matiere("stellaire_pointe", (255, 226, 150), lum=1.7, lum_rgb=(255, 214, 120), **k)
    gangue = matiere("gangue", (52, 44, 52), met=0.4, rug=0.55, usure=0.7, bruit=0.3, relief=0.9, sombre=(20, 16, 22))
    bloc(19, (0, 0, 2), gangue, 81, aplati=0.5, irreg=0.35, tris=150); bloc(9, (15, -8, 3), gangue, 83, tris=70); bloc(8, (-14, 9, 3), gangue, 85, tris=70)
    def gemme(base, d, L_, r):
        d = Vector(d).normalized(); M = Matrix.Translation(base) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        o = fin(profil_revolution([(r * .72, 0), (r, L_ * .42), (r * .8, L_ * .72)], 6), corps); o.data.transform(M)
        o = fin(profil_revolution([(r * .8, L_ * .72), (r * .3, L_ * .93), (0, L_)], 6), pointe); o.data.transform(M)
    gemme((0, 0, 3), (.12, -.1, 1), 76, 13)
    for b, d, L_, r in (((9, -9, 3), (.7, -.6, .9), 34, 6), ((-9, -7, 3), (-.8, -.35, 1), 27, 5), ((5, 10, 3), (.4, .8, .9), 30, 5.5), ((-12, 6, 2), (-1, .5, .8), 20, 4)): gemme(b, d, L_, r)

# ================================================================== matériaux
@design
def BlocCompresse():
    """Matière compressée : cube parfait, couches écrasées visibles sur la tranche, dessus martelé, coins d'acier et sangles."""
    tons = [matiere("couche%d" % k, c, met=0.35, rug=0.5, bruit=0.25, usure=0.8, relief=0.9, grain=1.6, sombre=tuple(x // 4 for x in c)) for k, c in enumerate(((150, 122, 92), (62, 60, 64), (176, 116, 66), (100, 94, 94)))]
    rnd = random.Random(9); z = 3; k = 0
    while z < 51:
        h = min(rnd.uniform(3, 8), 52 - z); boite(50 + rnd.uniform(-1.2, 1.2), 50 + rnd.uniform(-1.2, 1.2), h, loc=(0, 0, z + h / 2), mat=tons[k % 4], bevel=0.7); z += h; k += 1
    for x in (-1, 1):
        for y in (-1, 1):
            boite(7, 7, 46, loc=(x * 23.4, y * 23.4, 27.5), mat=SOMBRE, bevel=0.8)
            for zz in (4, 51): boite(13, 13, 6, loc=(x * 21.6, y * 21.6, zz), mat=ACIER, bevel=0.8)
    for x in (-9, 9):
        boite(6, 54, 1.6, loc=(x, 0, 53), mat=ORANGE, bevel=0.3)
        for s in (-1, 1): boite(6, 1.6, 51, loc=(x, s * 26.2, 27.5), mat=ORANGE, bevel=0.3)
        boite(9, 3.4, 7, loc=(x, -27, 36), mat=ACIER, bevel=0.5)
    for s in (-1, 1): boite(8, 58, 4, loc=(s * 15, 0, 1), mat=SOMBRE, bevel=0.5)
    etiquette("25 t", 13, 7, (26.3, 0, 30), rot=(math.pi / 2, 0, math.pi / 2)); fic(16, (26.4, 0, 18), rot=(math.pi / 2, 0, math.pi / 2), fond=(42, 44, 50), encre=(250, 149, 73))

@design
def NitrureBore():
    """Nitrure de bore : poudre blanche en fûts à couvercle bleu, trois par palette, sanglés."""
    fut = matiere("fut_bn", (222, 232, 238), met=0.15, rug=0.4, usure=0.5, salete=0.5, rayures=0.5, sombre=(110, 130, 145)); bleu = matiere("couvercle_bn", (74, 158, 196), met=0.25, rug=0.4, usure=0.6, rayures=0.5)
    boite(60, 54, 3, loc=(0, 0, 7), mat=SOMBRE, bevel=0.5)
    for y in (-21, 0, 21): boite(60, 7, 5.5, loc=(0, y, 2.8), mat=SOMBRE, bevel=0.5)
    for i, (x, y) in enumerate(((-14.5, -11), (14.5, -11), (0, 14))):
        cyl(13.6, 38, loc=(x, y, 27.5), mat=fut, n=28)
        for z in (12, 22, 33, 44): cyl(14.3, 1.8, loc=(x, y, z), mat=fut, n=28)
        cyl(14.2, 5, loc=(x, y, 48.5), mat=bleu, n=28, bevel=0.8); cyl(4.5, 2, loc=(x, y, 51.6), mat=ACIER, n=14)
        if y < 0:
            a = math.radians(-60 if x > 0 else -90); p = (x + 14.6 * math.cos(a), y + 14.6 * math.sin(a), 27.5)
            etiquette("BN", 12, 8.5, p, rot=(math.pi / 2, 0, a + math.pi / 2), fond=(240, 190, 30))
    for z in (17, 38): prisme_sangle([(-14.5, -11), (14.5, -11), (0, 14)], 15.2, z)

def prisme_sangle(centres, r, z, h=2.6, mat=None):
    """Sangle tendue autour de cylindres (enveloppe convexe de cercles)."""
    pts = [(cx + r * math.cos(2 * math.pi * k / 24), cy + r * math.sin(2 * math.pi * k / 24)) for cx, cy in centres for k in range(24)]
    pts = sorted(set(pts)); 
    def demi(p):
        h_ = []
        for q in p:
            while len(h_) > 1 and (h_[-1][0] - h_[-2][0]) * (q[1] - h_[-2][1]) - (h_[-1][1] - h_[-2][1]) * (q[0] - h_[-2][0]) <= 0: h_.pop()
            h_.append(q)
        return h_[:-1]
    env = demi(pts) + demi(pts[::-1]); n = len(env); c = sum((Vector((*p, 0)) for p in env), Vector()) / n
    int_ = [tuple((Vector((*p, 0)) - c) * .94 + c)[:2] for p in env]
    vs = [(*p, zz) for zz in (z - h / 2, z + h / 2) for p in env] + [(*p, zz) for zz in (z - h / 2, z + h / 2) for p in int_]
    fs = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [(n + i, n + (i + 1) % n, 3 * n + (i + 1) % n, 3 * n + i) for i in range(n)] + [((i + 1) % n, i, 2 * n + i, 2 * n + (i + 1) % n) for i in range(n)]
    me = bpy.data.meshes.new("s"); me.from_pydata(vs, [], fs); o = bpy.data.objects.new("s", me); SC.collection.objects.link(o); return fin(o, mat or ORANGE)

@design
def PoussiereEtoile():
    """Poussière d'étoile en bocal scellé : la colonne de poussière scintille derrière quatre montants, capots vissés, sceau orange."""
    pous = matiere("poussiere", (34, 40, 96), met=0.2, rug=0.12, bruit=0.5, usure=0.0, salete=0.0, sombre=(12, 12, 40), lum=3.6, points=((214, 226, 255), 0.42, 0.24), reflets=0.6)
    cyl(16, 42, loc=(0, 0, 30), mat=pous, n=32)
    for z, m, r, h in ((4, SOMBRE, 21, 8), (10.5, ORANGE, 19.5, 4), (49, ORANGE, 19.5, 4), (55, SOMBRE, 21, 7), (60, ACIER, 12, 3)): cyl(r, h, loc=(0, 0, z), mat=m, n=32, bevel=0.8)
    for k in range(4):
        a = k * math.pi / 2 + math.radians(-4); boite(4, 4, 44, loc=(18.4 * math.cos(a), 18.4 * math.sin(a), 30), rot=(0, 0, a), mat=SOMBRE, bevel=0.6)
        for z in (4, 55): cyl(1.7, 1.6, loc=(21.3 * math.cos(a), 21.3 * math.sin(a), z), rot=(math.pi / 2, 0, a + math.pi / 2), mat=ACIER, n=6)
    poignee(24, 9, (0, 0, 58), mat=ORANGE, ep=3)
    a = math.radians(-49); etiquette("FICSIT", 15, 5, (21.2 * math.cos(a), 21.2 * math.sin(a), 4), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(42, 44, 50), encre=(250, 149, 73)); etiquette("", 20, 4, (21.2 * math.cos(a), 21.2 * math.sin(a), 55), rot=(math.pi / 2, 0, a + math.pi / 2), dessin=rayures_danger)

@design
def LingotLithium():
    """Lithium sous argon : métal tendre gris argent, plateau orange sanglé, cartouche d'argon, étiquettes de danger."""
    li = matiere("lithium", (196, 200, 206), met=0.85, rug=0.5, usure=0.3, salete=0.6, bruit=0.2, sombre=(50, 54, 60), relief=0.3); bleu = matiere("argon", (60, 110, 200), met=0.3, rug=0.35, usure=0.6, rayures=0.5)
    boite(78, 52, 5, loc=(0, 0, 2.5), mat=ORANGE, bevel=1.2)
    for x in (-37, 37): boite(4, 52, 9, loc=(x, 0, 6), mat=ORANGE, bevel=0.8)
    for x, y in ((-17, -12), (17, -12), (-17, 12), (17, 12)): prisme(trapeze(32, 26, 21, 11), 11, loc=(x, y, 10.5), mat=li, bevel=2.8, seg=3)
    prisme(trapeze(34, 28, 22, 11), 11, loc=(0, 0, 21.8), rot=(0, 0, math.pi / 2), mat=li, bevel=2.8, seg=3)
    for x in (-24, 24):
        boite(5, 54, 1.4, loc=(x, 0, 17), mat=CAOUTCHOUC)
        for s in (-1, 1): boite(5, 1.4, 15, loc=(x, s * 26.6, 10), mat=CAOUTCHOUC)
        boite(7, 5, 3, loc=(x, -14, 18.6), mat=ACIER, bevel=0.5)
    boite(5, 26, 1.2, loc=(0, 0, 27.8), mat=CAOUTCHOUC)
    cyl(5, 34, loc=(0, -32, 8), rot=(0, math.pi / 2, 0), mat=bleu, n=20, bevel=0.6); cyl(2.2, 5, loc=(19.5, -32, 8), rot=(0, math.pi / 2, 0), mat=ACIER, n=12); cyl(3.4, 2, loc=(23, -32, 8), rot=(0, math.pi / 2, 0), mat=NOIR, n=12)
    for x in (-9, 9): boite(3, 12, 3, loc=(x, -30, 8), mat=GRIS)
    etiquette("Ar", 9, 6, (0, -37.1, 8), fond=(226, 228, 230)); danger(8, (39.1, -14, 6), rot=(math.pi / 2, 0, math.pi / 2), signe="flamme"); fic(16, (39.1, 8, 5.6), rot=(math.pi / 2, 0, math.pi / 2))

@design
def LingotNeodyme():
    """Néodyme : gris argenté qui noircit à l'air. Lingots croisés sur trois rangs, taches d'oxyde, cerclage orange, poinçon Nd."""
    nd = matiere("neodyme", (178, 176, 170), met=0.95, rug=0.32, usure=0.7, salete=0.85, bruit=0.22, sombre=(30, 32, 42), relief=0.25, rayures=0.5)
    nd2 = matiere("neodyme_oxyde", (92, 94, 112), met=0.8, rug=0.45, usure=0.7, salete=0.8, bruit=0.35, sombre=(22, 22, 32), relief=0.35, rayures=0.4); rnd = random.Random(6)
    for r_ in range(3):
        for k in range(3):
            o = prisme(trapeze(18.6, 14.5, 11, 0), 58, mat=nd if rnd.random() < .62 else nd2, bevel=1.1)
            o.data.transform(Matrix.Rotation(math.pi / 2 * (r_ % 2), 4, "Z") @ Matrix.Translation(((k - 1) * 19.4, 0, 5.5 + 11.1 * r_)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
            if r_ == 2: etiquette("Nd", 8, 5.5, ((k - 1) * 19.4, -14, 33.35), rot=(0, 0, 0), fond=(150, 149, 146), encre=(44, 46, 58), met=.9, rug=.35)
    for x in (-1, 1):
        boite(3.6, 60, 1, loc=(x * 19.4, 0, 33.9), mat=ORANGE); boite(3.6, 1, 33, loc=(x * 19.4, -29.8, 17), mat=ORANGE); boite(3.6, 1, 33, loc=(x * 19.4, 29.8, 17), mat=ORANGE); boite(6, 3, 5, loc=(x * 19.4, -30.4, 22), mat=ACIER, bevel=0.5)

@design
def AlliageIrNeutronium():
    """Trois billettes hexagonales d'iridium poli, fenêtres sur le cœur bleu, colliers orange, berceau d'acier, poinçon de coulée."""
    ir = matiere("iridium", (214, 212, 204), met=1.0, rug=0.18, usure=0.3, salete=0.4, bruit=0.06, rayures=0.35); coeur = matiere("coeur_nt", (60, 120, 240), met=0.3, rug=0.2, lum=2.5, lum_rgb=(70, 140, 255), sombre=(10, 16, 40))
    L_ = 72; V = (0, math.pi / 2, 0)
    for y, z in ((-13, 13), (13, 13), (0, 35.5)):
        prisme(hexa(13), L_, loc=(0, y, z), rot=V, mat=ir, bevel=1.0)
        for x in (-14, 14): prisme(hexa(13.4), 8, loc=(x, y, z), rot=V, mat=coeur)
        for x in (-30, 30): prisme(hexa(15.2), 6, loc=(x, y, z), rot=V, mat=ORANGE, bevel=0.8)
        etiquette("Ir-Nt", 9, 4.6, (L_ / 2 + .1, y, z), rot=(math.pi / 2, 0, math.pi / 2), fond=(176, 175, 170), encre=(52, 54, 60), met=1, rug=.3); cyl(5, 1.4, loc=(-L_ / 2 - .5, y, z), rot=V, mat=coeur, n=6)
    for x in (-30, 30):
        boite(8, 56, 6, loc=(x, 0, 3), mat=SOMBRE, bevel=1.0)
        for s in (-1, 1): boite(8, 5, 34, loc=(x, s * 26, 18), mat=SOMBRE, bevel=1.0)
    for x in (-30, 30): etiquette("", 7, 30, (x, -28.7, 19), fond=(240, 190, 30), dessin=lambda d, W, H: [d.line((0, y, W, y + W), fill=(24, 24, 26), width=26) for y in range(-W, H, 88)])

@design
def BlindageEtrange():
    """Carreaux hexagonaux sur un lit de matière étrange ; deux carreaux portent les impacts d'un essai de tir."""
    tuile = matiere("tuile", (74, 78, 88), met=0.85, rug=0.34, usure=0.7, salete=0.5, rayures=0.5, relief=0.2); joint = matiere("etrange", (40, 255, 170), met=0.0, rug=0.3, lum=3.0, lum_rgb=(60, 255, 180)); couche = matiere("couche", (30, 46, 40), met=0.3, rug=0.5)
    def impact(d, W, H):
        rnd = random.Random(4); c = (W * .5, H * .5)
        for k in range(16): a = rnd.uniform(0, 6.28); l = rnd.uniform(.25, .5) * W; d.line((*c, c[0] + l * math.cos(a), c[1] + l * math.sin(a)), fill=(20, 21, 24), width=rnd.choice((4, 7, 10)))
        for r, col in ((.27, (150, 152, 158)), (.21, (52, 54, 60)), (.13, (14, 14, 16)), (.06, (70, 255, 185))): d.ellipse((c[0] - r * W, c[1] - r * H, c[0] + r * W, c[1] + r * H), fill=col)
    for k, (dx, dy, z0, a) in enumerate(((0, 0, 0, 0), (6, -5, 14, math.radians(-8)))):
        g = [boite(76, 56, 9, loc=(dx, dy, z0 + 4.5), mat=couche), boite(70, 50, 1.0, loc=(dx, dy, z0 + 9.5), mat=joint)] + [boite(77, 57, 1.6, loc=(dx, dy, z0 + q), mat=SOMBRE) for q in (2, 7)]
        r = 8.6; hx = r * math.sqrt(3); n = 0
        for j in range(-3, 4):
            for i in range(-4, 5):
                x = i * hx + (hx / 2 if j % 2 else 0); y = j * r * 1.5
                if abs(x) > 31 or abs(y) > 20: continue
                g.append(prisme(hexa(r - 1.0), 2.6, loc=(dx + x, dy + y, z0 + 11), mat=tuile, bevel=0.0 if Q < 1 else 0.5)); n += 1
                if k and (i, j) in ((-1, 0), (1, -1)): g.append(etiquette("", 9.5, 9.5, (dx + x, dy + y, z0 + 12.4), rot=(0, 0, i), fond=(74, 78, 88), dessin=impact, met=.7, rug=.4, sale=0))
        for s in (-1, 1): g += [boite(78, 4, 4, loc=(dx, dy + s * 26.5, z0 + 11), mat=ORANGE, bevel=0.6), boite(4, 57, 4, loc=(dx + s * 37, dy, z0 + 11), mat=ORANGE, bevel=0.6)] + [cyl(1.8, 1.4, loc=(dx + s * 37, dy + t * 26.5, z0 + 13.4), mat=ACIER, n=6) for t in (-1, 1)]
        if a: place(g, Matrix.Translation((dx, dy, z0)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((-dx, -dy, -z0)))

@design
def CarbureBore():
    """Carbure de bore : tuiles de céramique hexagonales noires mates (blindage), en piles sanglées sur palette."""
    noir = matiere("b4c", (46, 48, 54), met=0.15, rug=0.6, usure=0.9, salete=0.4, bruit=0.15, sombre=(14, 14, 16), relief=0.3, grain=2.0, rayures=0.3); cale = matiere("cale", (196, 170, 120), rug=0.8)
    boite(62, 50, 3, loc=(0, 0, 6.5), mat=SOMBRE, bevel=0.5)
    for y in (-19, 0, 19): boite(62, 6, 5, loc=(0, y, 2.5), mat=SOMBRE, bevel=0.5)
    r = 14; hx = r * math.sqrt(3); rnd = random.Random(2); P = [(-hx / 2, -r * .75 - .3, 6), (hx / 2, -r * .75 - .3, 5), (0, r * .75 + .3, 6)]
    for (x, y, n) in P:
        for k in range(n):
            prisme(hexa(r - .5), 5, loc=(x, y, 10.8 + k * 5.7), rot=(0, 0, rnd.uniform(-.04, .04)), mat=noir, bevel=0.7)
            if k: prisme(hexa(r - 2), .7, loc=(x, y, 8 + k * 5.7), mat=cale)
    etiquette("B₄C", 13, 8, (hx / 2, -r * .75 - .3, 8.4 + 5 * 5.7), rot=(0, 0, 0), fond=(46, 48, 54), encre=(226, 228, 230), rug=.6)
    prisme_sangle([(x, y) for x, y, _ in P], r * .93, 23, h=4); boite(8, 4, 6, loc=(0, -r * 1.68, 23), mat=ACIER, bevel=0.5)

@design
def Graphite():
    """Électrodes de graphite : cylindres gris foncé à reflet gras, embout fileté d'un côté, logement de l'autre, berceaux."""
    gr = matiere("graphite", (72, 74, 80), met=0.55, rug=0.34, usure=0.6, salete=0.5, bruit=0.15, sombre=(22, 22, 26), rayures=0.6, relief=0.15); fond = matiere("graphite_creux", (26, 26, 30), met=0.4, rug=0.6)
    L_ = 74; V = (0, math.pi / 2, 0)
    for y, z in ((-13.5, 16.5), (13.5, 16.5), (0, 39.8)):
        cyl(13, L_, loc=(0, y, z), rot=V, mat=gr, n=32, bevel=1.0)
        cyl(8.5, 1, loc=(L_ / 2 + .1, y, z), rot=V, mat=fond, n=24)
        for k in range(5): cyl(7.6 - k * .75, 2.2, loc=(L_ / 2 + 1.6 + k * 2.4, y, z), rot=V, mat=gr, n=20, r2=6.4 - k * .75)
        cyl(8.4, .8, loc=(-L_ / 2 - .2, y, z), rot=V, mat=fond, n=24)
        cyl(13.2, 3, loc=(-24, y, z), rot=V, mat=matiere("bague", (226, 228, 230), rug=.5) if "bague" not in MATS else bpy.data.materials["bague"], n=32)
    for x in (-22, 22):
        boite(9, 58, 5, loc=(x, 0, 2.5), mat=SOMBRE, bevel=0.6)
        for s in (-1, 1): boite(9, 5, 18, loc=(x, s * 28.5, 9), mat=ORANGE, bevel=0.8)
    etiquette("C 99,9", 16, 5, (0, -7.2, 51.05), rot=(math.radians(33.5), 0, 0), fond=(72, 74, 80), encre=(226, 228, 230), met=.4)

@design
def PlaqueNeutronium():
    """Neutronium laminé : plaque épaisse bleu nuit, tranche où affleure la matière qui luit, anneaux de levage, châssis qui plie."""
    nt = matiere("plaque_nt", (44, 58, 112), met=0.9, rug=0.26, usure=0.7, salete=0.4, bruit=0.12, sombre=(12, 16, 40), rayures=0.6); lu = matiere("tranche_nt", (120, 176, 255), lum=2.6, lum_rgb=(110, 170, 255))
    boite(74, 56, 5, loc=(0, 0, 14), mat=nt, bevel=1.0); boite(72.6, 54.6, 1.6, loc=(0, 0, 17.3), mat=lu); boite(74, 56, 5, loc=(0, 0, 20.6), mat=nt, bevel=1.0)
    for s in (-1, 1):
        for t in (-1, 1):
            boite(12, 12, 13, loc=(s * 33, t * 24, 17.3), mat=SOMBRE, bevel=0.8); cyl(2.2, 3, loc=(s * 33, t * 24, 24.8), mat=ACIER, n=6)
            tore(4.6, 1.2, loc=(s * 33, t * 24, 29.5), rot=(math.pi / 2, 0, 0.6 * s * t), mat=ORANGE, n=20, m=8)
        boite(78, 7, 9, loc=(0, s * 20, 6), mat=SOMBRE, bevel=0.8)
    for x in (-24, 0, 24): boite(6, 58, 4, loc=(x, 0, 9.4), mat=ORANGE, bevel=0.6)
    etiquette("10⁶ t", 26, 13, (0, 0, 23.2), rot=(0, 0, 0), fond=(44, 58, 112), encre=(240, 190, 30), met=.6, rug=.35); fic(20, (0, -23.6, 6), fond=(42, 44, 50), encre=(250, 149, 73))

@design
def VerreNucleaire():
    """Colis vitrifié réel : conteneur d'acier inox, fenêtre de contrôle sur le verre noir-vert qui luit, couvercle soudé, trèfle."""
    inox = matiere("inox", (186, 190, 196), met=1.0, rug=0.3, usure=0.4, salete=0.6, bruit=0.08, rayures=0.6, sombre=(70, 76, 80)); vn = matiere("verre_nuc", (18, 74, 46), met=0.2, rug=0.06, reflets=0.9, bruit=0.4, sombre=(4, 26, 16), lum=0.22, lum_rgb=(60, 220, 120), fissures=0.7)
    cyl(17.4, 42, loc=(0, 0, 31), mat=vn, n=32)
    ouv = math.radians(34)
    for k in range(3):
        a = -math.radians(50) + k * 2 * math.pi / 3; prisme(secteur(17.2, 19, a + ouv, a + 2 * math.pi / 3 - ouv, 10), 42, loc=(0, 0, 31), mat=inox)
    for z in (8, 54): cyl(19.6, 8, loc=(0, 0, z), mat=inox, n=36, bevel=1.0)
    for z in (13, 49): cyl(19.8, 2, loc=(0, 0, z), mat=SOMBRE, n=36)
    anneau_plat(17.3, 19.7, 2, (0, 0, 31), SOMBRE, n=36)
    cyl(21, 4, loc=(0, 0, 2), mat=ORANGE, n=36, bevel=0.8); cyl(15, 4, loc=(0, 0, 60), mat=inox, n=32, bevel=0.6); cyl(6, 7, loc=(0, 0, 65), mat=inox, n=20, bevel=0.5); cyl(9, 3, loc=(0, 0, 69.5), mat=SOMBRE, n=20, bevel=0.5)
    for a in (-math.radians(110), -math.radians(-10)): trefle(5.6, .5, (19.2 * math.cos(a), 19.2 * math.sin(a), 38), (math.pi / 2, 0, a + math.pi / 2)); etiquette("FICSIT", 13, 4, (19.35 * math.cos(a), 19.35 * math.sin(a), 24), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(186, 190, 196), encre=(42, 44, 50), met=.8)

def hohlraum(corps, lueur, texte, bout):
    """Cible de fusion réelle (NIF) : microbille au centre d'un cylindre de métal précieux percé, tenue par deux bras de refroidissement."""
    V = (0, math.pi / 2, 0); z = 25
    for x0, x1 in ((-29, -13), (13, 29)):
        o = prisme(secteur(12, 16, 0, 2 * math.pi, 40), x1 - x0, mat=corps, bevel=0.0); o.data.transform(Matrix.Translation(((x0 + x1) / 2, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    for k in range(6):
        a = k * math.pi / 3 + .26; boite(28, 5, 3.4, loc=(0, 14.2 * math.cos(a), z + 14.2 * math.sin(a)), rot=(math.pi / 2 + a, 0, 0), mat=corps, bevel=0.4)
    for s in (-1, 1):
        tore(14, 2.6, loc=(s * 29, 0, z), rot=V, mat=corps, n=36, m=10); prisme(hexa(18.5) if bout == "hexa" else [(18.5 * math.cos(2 * math.pi * k / 36), 18.5 * math.sin(2 * math.pi * k / 36)) for k in range(seg_(36))], 5, loc=(s * 19.5, 0, z), rot=V, mat=ORANGE if bout != "hexa" else GRIS, bevel=0.7)
        barre((s * 12, 0, z), (s * 5, 0, z), .7, ACIER, n=8)
        boite(6, 34, 5, loc=(s * 19.5, 0, 2.5), mat=SOMBRE, bevel=0.7); boite(6, 14, 8, loc=(s * 19.5, 0, 6), mat=SOMBRE, bevel=0.6)
    boite(50, 10, 3, loc=(0, 0, 2.5), mat=SOMBRE, bevel=0.5)
    sphere(7, loc=(0, 0, z), mat=lueur, n=32)
    etiquette(texte, 11, 5, (22.6, 0, 5.6), rot=(math.pi / 2, 0, math.pi / 2), fond=(240, 190, 30))

@design
def PastilleFusion():
    """Pastille D-T : microbille rose au cœur d'un hohlraum en or."""
    hohlraum(matiere("or_h", (232, 178, 72), met=1.0, rug=0.24, usure=0.5, bruit=0.08, salete=0.5, sombre=(110, 62, 16), rayures=0.4), matiere("bille_dt", (255, 90, 180), lum=2.2, lum_rgb=(255, 110, 190)), "D-T", "rond")

@design
def PastilleDHe3():
    """Pastille D-³He : même famille, hohlraum d'iridium poli à bagues hexagonales, bille turquoise."""
    hohlraum(matiere("ir_h", (206, 214, 222), met=1.0, rug=0.2, usure=0.5, bruit=0.06, salete=0.5, sombre=(70, 82, 96), rayures=0.4), matiere("bille_dhe", (50, 250, 210), lum=2.2, lum_rgb=(70, 255, 220)), "D-³He", "hexa")

@design
def BidonAzoteLiquide():
    """Vase Dewar réel pour l'azote liquide : cuve d'aluminium à double paroi, givre au col, manomètre, anneau de transport."""
    alu = matiere("alu_dewar", (188, 194, 202), met=0.95, rug=0.32, usure=0.4, salete=0.5, rayures=0.6, sombre=(80, 90, 100)); givre = matiere("givre_dewar", (232, 244, 255), met=0.0, rug=0.85, bruit=0.12, salete=0.15, relief=0.8, grain=2.5, sombre=(150, 190, 220))
    fin(profil_revolution([(0, 4), (18, 4), (20, 7), (20, 42), (18.5, 49), (13, 55), (8, 58)], 36), alu); fin(profil_revolution([(20.15, 40), (18.9, 49.3), (13.3, 55.4), (8.1, 58.5), (7.5, 66), (0, 66)], 30), givre)
    cyl(20.8, 4, loc=(0, 0, 3), mat=SOMBRE, n=36, bevel=0.6); cyl(20.6, 3, loc=(0, 0, 36), mat=ORANGE, n=36)
    cyl(10, 4, loc=(0, 0, 68), mat=SOMBRE, n=24, bevel=0.6); cyl(4, 7, loc=(0, 0, 73), mat=ACIER, n=16); tore(16, 1.4, loc=(0, 0, 70), mat=ACIER, n=32, m=8)
    for k in range(4): a = k * math.pi / 2 + .5; barre((15.5 * math.cos(a), 15.5 * math.sin(a), 70), (15 * math.cos(a), 15 * math.sin(a), 53), 1.2, ACIER, n=8)
    barre((0, 0, 73), (11, -8, 73), 1.3, ACIER, n=8); o = cyl(4.6, 3, mat=ORANGE, n=20); n = Vector((.6, -.7, .4)).normalized(); o.data.transform(Matrix.Translation((11, -8, 76)) @ n.to_track_quat("Z", "Y").to_matrix().to_4x4())
    etiquette("", 6.3, 6.3, (0, 0, 0), fond=(250, 149, 73), M=Matrix.Translation(Vector((11, -8, 76)) + n * 1.6) @ n.to_track_quat("Z", "Y").to_matrix().to_4x4(), sale=0, dessin=lambda d, W, H: [d.ellipse((6, 6, W - 6, H - 6), fill=(240, 242, 244)), d.arc((40, 40, W - 40, H - 40), 140, 400, fill=(24, 24, 26), width=22), d.line((W / 2, H / 2, W * .75, H * .3), fill=(200, 30, 20), width=22)])
    a = math.radians(-49); etiquette("N₂", 15, 11, (20.3 * math.cos(a), 20.3 * math.sin(a), 24), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(74, 158, 226), encre=(255, 255, 255)); etiquette("−196 °C", 15, 4.5, (20.3 * math.cos(a), 20.3 * math.sin(a), 14.5), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(226, 228, 230))
    if PASSE == "icone": fumee((0, 0, 60), (40, 40, 22), densite=0.05)
    fumee_jeu(22, 26, z=46)

# ================================================================== composants
def chassis(X, Y, Z, ep=5, mat=None, coins=None, z0=0.0):
    """Cadre de transport FICSIT ouvert : 12 arêtes, coins renforcés, patins."""
    m = mat or ORANGE
    for x in (-1, 1):
        for y in (-1, 1):
            boite(ep, ep, Z, loc=(x * (X - ep) / 2, y * (Y - ep) / 2, z0 + Z / 2), mat=m, bevel=0.8)
            for z in (ep * .7, Z - ep * .7): boite(ep * 1.6, ep * 1.6, ep * 1.5, loc=(x * (X - ep) / 2, y * (Y - ep) / 2, z0 + z), mat=coins or SOMBRE, bevel=0.8)
    for z in (ep / 2, Z - ep / 2):
        for y in (-1, 1): boite(X - ep, ep * .8, ep * .8, loc=(0, y * (Y - ep) / 2, z0 + z), mat=m, bevel=0.6)
        for x in (-1, 1): boite(ep * .8, Y - ep, ep * .8, loc=(x * (X - ep) / 2, 0, z0 + z), mat=m, bevel=0.6)

def rayures_danger(d, W, H, pas=88, ep=26):
    L_ = max(W, H)
    for y in range(-L_, L_ * 2, pas): d.line((0, y, W, y + W), fill=(24, 24, 26), width=ep) if H > W else d.line((y, 0, y + H, H), fill=(24, 24, 26), width=ep)

@design
def AimantPermanent():
    """Bloc d'aimant néodyme brut, nickelé, pôles peints N (rouge) et S (bleu) ; la limaille se dresse en pics aux deux pôles ;
    sangles orange et cales, comme on expédie un aimant dangereux."""
    nickel = matiere("nickel", (206, 200, 188), met=1.0, rug=0.24, usure=0.4, salete=0.5, rayures=0.5); ferro = matiere("limaille", (34, 32, 34), met=0.8, rug=0.25, usure=0.3)
    rouge = matiere("pole_n", (206, 44, 36), met=0.25, rug=0.4, usure=0.8, rayures=0.6); bleu = matiere("pole_s", (46, 92, 206), met=0.25, rug=0.4, usure=0.8, rayures=0.6)
    z = 19
    boite(20, 34, 26, loc=(0, 0, z), mat=nickel, bevel=0.8); boite(19, 34.4, 26.4, loc=(-19.5, 0, z), mat=bleu, bevel=1.0); boite(19, 34.4, 26.4, loc=(19.5, 0, z), mat=rouge, bevel=1.0)
    etiquette("N", 13, 15, (19.5, -17.3, z), fond=(206, 44, 36), encre=(240, 240, 240), met=.25); etiquette("S", 13, 15, (-19.5, -17.3, z), fond=(46, 92, 206), encre=(240, 240, 240), met=.25)
    rnd = random.Random(4)
    for s in (-1, 1):
        for i in range(7):
            for j in range(5):
                y, zz = (i - 3) * 4.7 + (j % 2) * 2.2, (j - 2) * 5.0; e = max(abs(y) / 17, abs(zz) / 13)
                if e > 1: continue
                d = Vector((s, y / 17 * .75, zz / 13 * .75)).normalized(); l = 5 + 9 * e + rnd.uniform(-1, 1)
                o = cyl(2.3, l, mat=ferro, n=5, r2=0.15); o.data.transform(Matrix.Translation(Vector((s * 28.6, y, z + zz)) + d * l / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4())
    for x in (-6, 6):
        boite(4, 36, 1.2, loc=(x, 0, z + 13.4), mat=ORANGE)
        for s in (-1, 1): boite(4, 1.2, 27, loc=(x, s * 17.6, z), mat=ORANGE)
        boite(6, 4, 5, loc=(x, -18, z + 6), mat=SOMBRE, bevel=0.5)
    for x in (-17, 17): boite(9, 42, 6, loc=(x, 0, 3), mat=SOMBRE, bevel=0.8)
    etiquette("", 9, 9, (0, 0, z + 13.2), rot=(0, 0, 0), fond=(240, 190, 30), dessin=lambda d, W, H: (d.arc((W * .22, H * .16, W * .78, H * .72), 180, 360, fill=(24, 24, 26), width=int(W * .15)), d.rectangle((W * .22, H * .44, W * .37, H * .8), fill=(24, 24, 26)), d.rectangle((W * .63, H * .44, W * .78, H * .8), fill=(24, 24, 26))))

@design
def AimantSupra():
    """Aimant supraconducteur façon IRM : cryostat blanc givré, bobine bleue, colliers, tour d'hélium, brume froide au pied."""
    blanc = matiere("cryostat", (222, 228, 236), met=0.2, rug=0.4, usure=0.4, rayures=0.4, salete=0.5); givre = matiere("givre", (232, 244, 255), met=0.0, rug=0.9, bruit=0.2, salete=0.1, relief=0.8, grain=2.5)
    lueur = matiere("bobine", (90, 190, 255), lum=3.0, lum_rgb=(90, 190, 255)); cuivre = matiere("cuivre", (190, 110, 60), met=1.0, rug=0.3, usure=0.5); vanne = matiere("vanne", (40, 110, 210), met=0.3, rug=0.4, usure=0.6)
    z = 30; g = [tore(21, 9, mat=blanc)]
    for m, r, garde in ((givre, 9.35, lambda v: v.co.y < -4 + 4 * math.sin(v.co.x * .55)), (lueur, 9.7, lambda v: abs(v.co.z) < 2.2)):
        o = tore(21, r, mat=m, n=48, m=16); bm = bmesh.new(); bm.from_mesh(o.data)
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not garde(v)], context="VERTS"); bm.to_mesh(o.data); bm.free(); g.append(o)
    for k in range(8):
        a = k * math.pi / 4 + math.pi / 8; c = tore(10.3, 1.5, mat=ORANGE if k % 2 else GRIS, n=28, m=8)
        c.data.transform(Matrix.Translation((21 * math.cos(a), 21 * math.sin(a), 0)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.pi / 2, 4, "X")); g.append(c)
    g += [cyl(11.5, 20, mat=SOMBRE, n=32), cyl(9.5, 20.6, mat=cuivre, n=32), cyl(4, 22, mat=ACIER, n=16)]
    place(g, Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    for s in (-1, 1): boite(10, 30, 6, loc=(s * 18, 0, 3), mat=ORANGE, bevel=1.0); boite(6, 8, 10, loc=(s * 18, 0, 9), mat=SOMBRE, bevel=0.6)
    boite(30, 8, 4, loc=(0, 0, 2.5), mat=SOMBRE, bevel=0.6)
    cyl(4, 12, loc=(0, 0, 64), mat=ACIER, n=20); cyl(5.5, 3, loc=(0, 0, 71), mat=vanne, n=20); cable([(4, 0, 64), (13, 0, 66), (17, 0, 58), (15, 0, 50)], 1.3, ACIER)
    etiquette("4 K", 9, 5, (18, -15.1, 3.2)); fic(9, (-18, -15.1, 3.2))
    if PASSE == "icone": fumee((0, -4, 6), (62, 40, 14), densite=0.06)
    fumee_jeu(34, 24, z=0)

@design
def StabilisateurPlasma():
    """Mini-tokamak couché : le plasma rose brille entre les spires de cuivre, flasques orange boulonnés, plaque signalétique."""
    cuivre = matiere("cuivre", (204, 112, 60), met=1.0, rug=0.28, usure=0.5, rayures=0.4, sombre=(80, 34, 14)); plasma = matiere("plasma", (255, 90, 230), lum=3.4, lum_rgb=(255, 90, 230))
    g = [cyl(13.4, 54, mat=plasma, n=36)]
    for k in range(6): g += [cyl(17.5, 4.6, loc=(0, 0, -21.5 + k * 8.6), mat=cuivre, n=36, bevel=0.6)]
    for k in range(4): a = k * math.pi / 2 + math.pi / 4; g.append(boite(3, 3, 54, loc=(16.6 * math.cos(a), 16.6 * math.sin(a), 0), rot=(0, 0, a), mat=SOMBRE, bevel=0.4))
    for s in (-1, 1):
        g += [cyl(19, 4.5, loc=(0, 0, s * 29), mat=ORANGE, n=36, bevel=0.9), cyl(9, 4, loc=(0, 0, s * 32.6), mat=SOMBRE, n=24, bevel=0.5)]
        g += [cyl(1.6, 2, loc=(15.6 * math.cos(a), 15.6 * math.sin(a), s * 31.8), mat=ACIER, n=6) for a in [k * math.pi / 3 for k in range(6)]]
    place(g, Matrix.Translation((0, 0, 22)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    for s in (-1, 1): boite(8, 36, 6, loc=(s * 24, 0, 3), mat=SOMBRE, bevel=0.8); boite(5, 18, 6, loc=(s * 29, 0, 7), mat=SOMBRE, bevel=0.5)
    boite(44, 12, 9, loc=(0, -14, 4.5), mat=GRIS, bevel=0.9); etiquette("FICSIT\nPLASMA 40 T", 24, 7, (-6, -20.1, 4.8), fond=(186, 190, 196), encre=(30, 30, 34), met=.8, rug=.35); etiquette("", 9, 5, (14, -20.1, 4.8), fond=(18, 20, 22), lum=2.5, sale=0, dessin=lambda d, W, H: [d.rectangle((W * x, H * .25, W * x + W * .15, H * .75), fill=c) for x, c in ((.1, (90, 255, 120)), (.32, (90, 255, 120)), (.54, (90, 255, 120)), (.76, (255, 180, 40)))])
    for y in (-8, 8): cable([(35, y, 20), (39, y, 14), (33, y - 3, 6)], 1.4, NOIR)

@design
def StabilisateurChamp():
    """Vraie bouteille magnétique : deux bobines-miroirs de cuivre serrent un fuseau de plasma bleu, dans un châssis de transport FICSIT."""
    cuivre = matiere("cuivre_sc", (204, 112, 60), met=1.0, rug=0.28, usure=0.5, rayures=0.4, sombre=(80, 34, 14)); champ = matiere("champ", (60, 180, 255), lum=2.6, lum_rgb=(50, 170, 255)); V = (0, math.pi / 2, 0); z = 25
    chassis(74, 46, 50, ep=4.4)
    o = fin(profil_revolution([(0, -27), (2.2, -24), (5, -14), (10.5, 0), (5, 14), (2.2, 24), (0, 27)], 28), champ); o.data.transform(Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    for s in (-1, 1):
        for x, r0, r1, l in ((23, 6, 14.5, 7),): prisme(secteur(r0, r1, 0, 2 * math.pi, 32), l, loc=(s * x, 0, z), rot=V, mat=cuivre, bevel=0.0); [prisme(secteur(r0 - .5, r1 + 1, 0, 2 * math.pi, 32), 2, loc=(s * (x + q), 0, z), rot=V, mat=SOMBRE) for q in (-4, 4)]
        boite(5, 40, 5, loc=(s * 29, 0, z), mat=GRIS, bevel=0.6); boite(5, 6, 42, loc=(s * 29, 0, z), mat=GRIS, bevel=0.6); cyl(5, 6, loc=(s * 31, 0, z), rot=V, mat=ACIER, n=20)
    for k in range(3): a = k * 2 * math.pi / 3 + .9; cyl(1.2, 44, loc=(0, 13 * math.cos(a), z + 13 * math.sin(a)), rot=V, mat=ACIER, n=8)
    boite(36, 18, 8, loc=(0, 0, 6), mat=GRIS, bevel=0.8)
    for s in (-1, 1): cable([(s * 10, -7, 10), (s * 15, -12, 13), (s * 22, -13, 17)], 1.3, NOIR)
    etiquette("", 26, 4, (0, -22.7, 47.4), fond=(240, 190, 30), dessin=rayures_danger); etiquette("FICSIT", 13, 3.8, (0, -22.65, 2.5), fond=(250, 149, 73), encre=(30, 30, 34))

@design
def BatteriePhotonique():
    """Batterie à lumière stockée : fût hexagonal blindé, jauge de charge en façade, bornes haute tension isolées, poignée."""
    lueur = matiere("photons", (255, 232, 160), lum=3.6, lum_rgb=(255, 226, 150)); rouge = matiere("borne_plus", (206, 44, 34), met=0.2, rug=0.4, usure=0.5); ceram = matiere("isolateur", (150, 70, 44), rug=0.25, usure=0.5)
    H6 = [(24 * math.cos(math.pi / 3 * i + math.radians(-49)), 24 * math.sin(math.pi / 3 * i + math.radians(-49))) for i in range(6)]; h_ = lambda k: [(x * k, y * k) for x, y in H6]
    prisme(H6, 46, loc=(0, 0, 25), mat=GRIS, bevel=1.4); prisme(h_(1.07), 7, loc=(0, 0, 4), mat=SOMBRE, bevel=1.0); prisme(h_(1.06), 5, loc=(0, 0, 44), mat=ORANGE, bevel=0.8); prisme(h_(1.03), 2, loc=(0, 0, 13), mat=ORANGE, bevel=0.0); prisme(h_(.86), 3, loc=(0, 0, 49), mat=SOMBRE, bevel=0.6)
    for k in range(6):
        a = math.radians(-49) + math.pi / 3 * (k + .5); n = Vector((math.cos(a), math.sin(a), 0)); p = n * 20.9; rz = a + math.pi / 2
        if k == 0:
            etiquette("", 9, 24, p + n * .3 + Vector((0, 0, 28)), rot=(math.pi / 2, 0, rz), fond=(18, 20, 22), lum=3.2, sale=0, place_uv=1.6, dessin=lambda d, W, H: [d.rectangle((W * .18, H * (.05 + .19 * i), W * .82, H * (.18 + .19 * i)), fill=(60, 56, 44) if i == 0 else (255, 226, 150)) for i in range(5)])
        elif k == 5:
            etiquette("FICSIT\n400 kV", 15, 12, p + n * .3 + Vector((0, 0, 31)), rot=(math.pi / 2, 0, rz), fond=(240, 190, 30)); danger(7, p + n * .3 + Vector((0, 0, 20)), rot=(math.pi / 2, 0, rz), signe="eclair")
        else:
            for i in range(4): boite(13, 1.6, 1.8, loc=p + Vector((0, 0, 20 + i * 5.4)), rot=(0, 0, rz), mat=lueur)
    for s, m in ((-1, rouge), (1, NOIR)):
        x, y = s * 11 * .75, s * 11 * .65
        for i in range(3): cyl(4.4 - i * .5, 1.8, loc=(x, y, 51.5 + i * 2.4), mat=ceram, n=18)
        cyl(3, 5, loc=(x, y, 59.5), mat=m, n=16, bevel=0.5)
    g = poignee(30, 13, (0, 0, 0), ep=3); place(g, Matrix.Translation((0, 0, 48)) @ Matrix.Rotation(math.radians(41), 4, "Z"))

@design
def ProcesseurQuarks():
    """Processeur à quarks : capot doré gravé de pistes, trois charges de couleur R / V / B autour d'un cœur blanc, contacts dorés."""
    dore = matiere("dore", (226, 176, 66), met=1.0, rug=0.24, usure=0.3, salete=0.6)
    boite(60, 60, 4, loc=(0, 0, 3), mat=ORANGE, bevel=1.0); boite(56, 56, 8, loc=(0, 0, 8.5), mat=GRIS, bevel=1.2); boite(42, 42, 6, loc=(0, 0, 15), mat=SOMBRE, bevel=1.2)
    for s in (-1, 1):
        for i in range(8): boite(3.4, 5, 2.6, loc=(-23.8 + i * 6.8, s * 31.5, 2.6), mat=dore); boite(5, 3.4, 2.6, loc=(s * 31.5, -23.8 + i * 6.8, 2.6), mat=dore)
        for t in (-1, 1): cyl(2.6, 2, loc=(s * 23.5, t * 23.5, 13), mat=ACIER, n=6)
    def pistes(d, W, H):
        rnd = random.Random(3); c = W / 2
        for k in range(44):
            a = 2 * math.pi * k / 44; r0 = W * .27; x, y = c + r0 * math.cos(a), c + r0 * math.sin(a); r1 = W * rnd.uniform(.36, .46); xm, ym = c + r1 * math.cos(a), c + r1 * math.sin(a)
            xf, yf = (W * .03 if xm < c else W * .97, ym) if abs(math.cos(a)) > .7 else (xm, H * .03 if ym < c else H * .97)
            d.line((x, y, xm, ym, xf, yf), fill=(226, 176, 66), width=5); d.ellipse((x - 7, y - 7, x + 7, y + 7), fill=(240, 200, 110))
        d.ellipse((c - W * .26, c - W * .26, c + W * .26, c + W * .26), outline=(226, 176, 66), width=8)
    etiquette("", 39, 39, (0, 0, 18.1), rot=(0, 0, 0), fond=(40, 44, 54), dessin=pistes, met=.75, rug=.3, place_uv=1.7, sale=.15)
    for k, c in enumerate(((255, 60, 50), (60, 255, 90), (70, 120, 255))):
        a = math.pi / 2 + k * 2 * math.pi / 3; m = matiere("quark%d" % k, c, lum=3.6, lum_rgb=c); x, y = 5.6 * math.cos(a), 5.6 * math.sin(a)
        prisme([(x + 5.2 * math.cos(a + t), y + 5.2 * math.sin(a + t)) for t in (0, 2 * math.pi / 3, 4 * math.pi / 3)], 1.8, loc=(0, 0, 18.8), mat=m)
    cyl(2.2, 2.4, loc=(0, 0, 18.9), mat=matiere("coeur_q", (250, 250, 255), lum=3.0), n=20); etiquette("FICSIT", 16, 5, (28.2, 0, 8.6), rot=(math.pi / 2, 0, math.pi / 2), fond=(95, 102, 140), encre=(226, 228, 230))

@design
def ChargeNeutrons():
    """Source de neutrons en fût plombé : usé, rayé, fentes Tcherenkov, trèfle, poignée orange."""
    plomb = matiere("plomb", (92, 96, 106), met=0.7, rug=0.5, usure=1.0, rayures=1.0, bruit=0.18, salete=0.6, relief=0.25); bleu = matiere("tcherenkov", (60, 150, 255), lum=4.0, lum_rgb=(60, 150, 255)); jaune = matiere("jaune_use", (236, 182, 34), rug=0.5, usure=1.0, rayures=1.0, salete=0.6)
    cyl(17, 44, loc=(0, 0, 22), mat=plomb, n=36, bevel=0.8)
    for z in (4, 16, 30, 41): cyl(18.4, 3.4, loc=(0, 0, z), mat=SOMBRE, n=36, bevel=0.5)
    for k in range(6):
        a = k * math.pi / 3 + math.radians(-19); boite(1.2, 4, 8.5, loc=(17 * math.cos(a), 17 * math.sin(a), 23), rot=(0, 0, a), mat=bleu)
    for k in range(4): a = k * math.pi / 2 + .35; boite(3, 5, 8, loc=(18.6 * math.cos(a), 18.6 * math.sin(a), 43), rot=(0, 0, a), mat=ACIER, bevel=0.5)
    cyl(15, 5, loc=(0, 0, 45.5), mat=jaune, n=36, bevel=0.8); cyl(9, 3, loc=(0, 0, 49), mat=SOMBRE, n=24, bevel=0.5)
    trefle(6, .5, (0, 0, 50.7), (0, 0, 0)); a = math.radians(-49); etiquette("²⁵²Cf", 11, 6.5, (17.4 * math.cos(a), 17.4 * math.sin(a), 35.5), rot=(math.pi / 2, 0, a + math.pi / 2)); trefle(4.4, .5, (17.3 * math.cos(a), 17.3 * math.sin(a), 10), (math.pi / 2, 0, a + math.pi / 2))
    for x in (-11, 11): boite(3.4, 5, 13, loc=(x, 0, 53), mat=ORANGE, bevel=0.8)
    boite(26, 5, 3.6, loc=(0, 0, 60), mat=ORANGE, bevel=1.0)

# ================================================================== matière exotique
@design
def Monopole():
    """Monopôle magnétique en caisse de transport : six aimants opposés, pôle rouge vers l'intérieur, tiennent le petit hérisson
    lumineux au centre. Seul le hérisson éclaire."""
    epine = matiere("lignes", (255, 150, 60), met=0.3, rug=0.3, lum=2.8, lum_rgb=(255, 140, 50)); perle = matiere("monopole", (255, 214, 150), lum=4.0, lum_rgb=(255, 200, 130)); rouge = matiere("pole_r", (200, 42, 34), met=0.25, rug=0.4, usure=0.7)
    cuivre = matiere("cuivre_m", (204, 112, 60), met=1.0, rug=0.28, usure=0.5); z = 26; C = Vector((0, 0, z)); VUE = math.radians(-49)
    sphere(3.6, loc=C, mat=perle, n=20); N = 26
    for k in range(N):
        yv = 1 - 2 * (k + .5) / N; rr = math.sqrt(1 - yv * yv); th = k * 2.39996; d = Vector((rr * math.cos(th), rr * math.sin(th), yv)); o = cyl(1.2, 7, mat=epine, n=6, r2=.12)
        o.data.transform(Matrix.Translation(C + d * 6) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4())
    for m, z0, h, r in ((SOMBRE, 3, 6, 27), (ORANGE, 7.5, 3, 24), (ORANGE, 45.5, 3, 24), (SOMBRE, 50, 6, 27)):
        prisme([(r * math.cos(VUE + math.pi / 4 * (i + .5)), r * math.sin(VUE + math.pi / 4 * (i + .5))) for i in range(8)], h, loc=(0, 0, z0), mat=m, bevel=0.9)
    lat = [Vector((math.cos(VUE + a), math.sin(VUE + a), 0)) for a in (math.pi / 4, -math.pi / 4, 3 * math.pi / 4, -3 * math.pi / 4)]
    for d in lat + [Vector((0, 0, 1)), Vector((0, 0, -1))]:
        M = d.to_track_quat("Z", "Y").to_matrix().to_4x4(); av = d in lat[:2]; r = .8 if av else 1.0
        for m, r_, h, p in ((rouge, 5.6 * r, 3, 13.5), (cuivre, 7 * r, 2.4, 16), (GRIS, 6 * r, 5, 18.5)): o = cyl(r_, h, mat=m, n=20, bevel=0.3); o.data.transform(Matrix.Translation(C + d * p) @ M)
        if abs(d.z) < .5: boite(3, 4.4, 36, loc=(d.x * 22.4, d.y * 22.4, z), rot=(0, 0, math.atan2(d.y, d.x)), mat=SOMBRE, bevel=0.6)
    n = Vector((math.cos(VUE), math.sin(VUE), 0)); r_f = 27 * math.cos(math.pi / 8) + .15
    for t, w, h, zz, dz in (("", 19, 4.4, 50, True), ("FICSIT", 14, 4.4, 3, False)): etiquette(t, w, h, n * r_f + Vector((0, 0, zz)), rot=(math.pi / 2, 0, VUE + math.pi / 2), fond=(240, 190, 30) if dz else (42, 44, 50), encre=(250, 149, 73), dessin=rayures_danger if dz else None)
    poignee(22, 7, (0, 0, 52), mat=ORANGE)

@design
def MatiereEtrange():
    """Goutte de matière étrange : sombre, veinée de vert, tenue sans contact entre deux capots. Elle a déjà commencé à convertir le capot du bas."""
    goutte = matiere("goutte", (20, 30, 30), met=0.6, rug=0.05, reflets=0.9, salete=0, usure=0, bruit=0.1, fissures=0.0, lum=3.6, points=((90, 255, 170), 0.5, 0.2)); liser = matiere("liser", (70, 255, 160), lum=3.4, lum_rgb=(70, 255, 160))
    conta = matiere("contamine", (58, 74, 68), met=0.7, rug=0.35, usure=0.6, lum=3.0, points=((70, 255, 160), 0.16, 0.2), relief=0.6)
    cyl(20, 7, loc=(0, 0, 3.5), mat=SOMBRE, n=32, bevel=1.0); cyl(18, 5, loc=(0, 0, 9), mat=conta, n=32, bevel=0.6); cyl(10, 4, loc=(0, 0, 13), mat=conta, n=24, r2=5)
    cyl(20, 7, loc=(0, 0, 60), mat=SOMBRE, n=32, bevel=1.0); cyl(18.6, 4, loc=(0, 0, 54.8), mat=ORANGE, n=32, bevel=0.6); cyl(5, 5, loc=(0, 0, 50.5), mat=ACIER, n=24, r2=10); cyl(12, 3, loc=(0, 0, 65), mat=GRIS, n=24, bevel=0.5)
    o = fin(profil_revolution([(0, 19), (5, 20.5), (9.5, 25), (11, 30.5), (9.6, 36), (6, 41), (2.4, 45), (0, 47)], 28), goutte)
    for v in o.data.vertices: v.co += (v.co - Vector((0, 0, 32))) * .16 * _noise.noise(v.co * .11)
    for k, (zz, r, inc) in enumerate(((31, 14.4, .35), (31, 16, -.3))): tore(r, .55, loc=(0, 0, zz), rot=(inc, inc * .6, 0), mat=liser, n=40, m=5)
    for k in range(3):
        a = math.radians(-49 + 60) + k * 2 * math.pi / 3; boite(4, 5, 46, loc=(19 * math.cos(a), 19 * math.sin(a), 32), rot=(0, 0, a), mat=SOMBRE, bevel=0.7); boite(5, 6.4, 5, loc=(19.4 * math.cos(a), 19.4 * math.sin(a), 32), rot=(0, 0, a), mat=ORANGE, bevel=0.6)
    for a in (math.radians(-49),): etiquette("", 22, 4.6, (20.2 * math.cos(a), 20.2 * math.sin(a), 60), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(240, 190, 30), dessin=rayures_danger); etiquette("FICSIT", 14, 4.4, (20.2 * math.cos(a), 20.2 * math.sin(a), 3.6), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(42, 44, 50), encre=(250, 149, 73))
    poignee(20, 6, (0, 0, 65), mat=ORANGE)

_Antimatiere, _Neutronium, _TrouNoir, _ArcheCoque = DESIGNS["Antimatiere"], DESIGNS["Neutronium"], DESIGNS["TrouNoir"], DESIGNS["ArcheCoque"]
def _reprend(nom, f, ajout):
    def g(): f(); ajout()
    DESIGNS[nom] = g

def _am():      # voyant de batterie : s'il s'éteint, ça explose
    boite(16, 5, 9, loc=(-14, -15.5, 9.5), mat=SOMBRE, bevel=0.7); etiquette("", 13, 5.5, (-14, -18.1, 10), fond=(18, 20, 22), lum=3.2, sale=0, dessin=lambda d, W, H: [d.rectangle((W * (.06 + .18 * i), H * .2, W * (.19 + .18 * i), H * .8), fill=(90, 255, 120) if i < 4 else (70, 30, 20)) for i in range(5)])
    etiquette("BAT", 7, 3, (-14, -18.1, 6), fond=(42, 44, 50), encre=(226, 228, 230)); cable([(-8, -17, 13), (-5, -18.5, 15), (-3, -17.5, 18)], 1.1, NOIR)
_reprend("Antimatiere", _Antimatiere, _am)
def _nt():
    for loc, rz in (((0, -28.2, 6), 0), ((28.2, 0, 6), math.pi / 2)): etiquette("1 000 000 t", 24, 5, loc, rot=(math.pi / 2, 0, rz), fond=(240, 190, 30)) if rz else etiquette("FICSIT", 17, 5, loc, rot=(math.pi / 2, 0, rz), fond=(250, 149, 73), encre=(30, 30, 34))
_reprend("Neutronium", _Neutronium, _nt)

@design
def TrouNoir():
    """Trou noir nu. Icône : dessin façon Interstellar. En jeu : une simple sphère, le trou noir est calculé par le matériau
    M_PFTrouNoir (rayons courbés par la gravité, disque qui tourne) : juste sous tous les angles."""
    if PASSE == "icone": return _TrouNoir()
    sphere(1.0, loc=(0, 0, 30), mat=matiere("horizon", (0, 0, 0), rug=1.0, usure=0, salete=0, bruit=0), n=8)      # point noir (modèle cuit réduit au minimum)
    special(sphere(36, loc=(0, 0, 30), mat=NOIR, n=32), materiau="trou_noir")

# ================================================================== Arche et spatial
@design
def CapsuleOrbitale():
    """Capsule de rentrée qui a servi : bouclier en tuiles brûlées, traînées de suie, petit hublot carré, sigle FICSIT."""
    blanc = matiere("peinture_cap", (214, 210, 202), met=0.15, rug=0.5, usure=0.9, salete=0.9, bruit=0.25, sombre=(70, 50, 38), rayures=0.8); suie = matiere("suie", (96, 78, 66), met=0.1, rug=0.7, usure=0.7, bruit=0.4, sombre=(30, 22, 18))
    tuile = matiere("tuile_th", (56, 42, 36), met=0.0, rug=0.85, bruit=0.4, usure=0.9, sombre=(16, 11, 9), relief=0.5); vitre = matiere("hublot_cap", (26, 40, 52), met=0.4, rug=0.05, reflets=0.8)
    r_ = lambda z: 24.5 - (z - 13) * (24.5 - 10.5) / 27
    fin(profil_revolution([(24.7, 11), (24.5, 13), (r_(19), 19)], 32), suie); fin(profil_revolution([(r_(19), 19), (10.5, 40), (9.6, 42.5), (0, 42.5)], 32), blanc)
    for j, (r0, z0, r1, z1, n) in enumerate(((24.9, 11.2, 21.6, 7.2, 20), (21.4, 7.0, 15.4, 4.9, 16), (15.2, 4.8, 7.5, 3.8, 10))):       # couronnes de tuiles
        for k in range(n):
            a0, a1 = 2 * math.pi * (k + .04) / n, 2 * math.pi * (k + .96) / n; P = [(r * math.cos(a), r * math.sin(a), z) for r, z, a in ((r0, z0, a0), (r0, z0, a1), (r1, z1, a1), (r1, z1, a0))]
            H_ = [(x * .93, y * .93, z + 1.8) for x, y, z in P]; me = bpy.data.meshes.new("t"); me.from_pydata(P + H_, [], [(3, 2, 1, 0), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]); o = bpy.data.objects.new("t", me); SC.collection.objects.link(o); fin(o, tuile)
    fin(profil_revolution([(0, 5.4), (15, 6.2), (22, 9), (24, 12)], 24), tuile)
    for zz, r in ((13.4, 25), (28.4, r_(28) + .5)): anneau_plat(r - 2, r + .3, 1.6, (0, 0, zz), ORANGE, n=32)
    cyl(10.4, 5, loc=(0, 0, 44.5), mat=ORANGE, n=24, bevel=0.8); cyl(7.4, 3, loc=(0, 0, 48), mat=SOMBRE, n=20, bevel=0.5)
    for k in range(3): a = k * 2 * math.pi / 3; barre((5 * math.cos(a), 5 * math.sin(a), 48), (2 * math.cos(a), 2 * math.sin(a), 53), .8, ACIER, n=6)
    pente = math.atan2(14, 27)
    def pose(o_, az, z, ec=0.0):
        a = math.radians(az); n = Vector((math.cos(a) * math.cos(pente), math.sin(a) * math.cos(pente), math.sin(pente))); t = Vector((-math.sin(a), math.cos(a), 0)); u = n.cross(t); R = Matrix((t, u, n)).transposed().to_4x4()
        return Matrix.Translation(Vector((r_(z) * math.cos(a), r_(z) * math.sin(a), z)) + n * ec) @ R
    for dims, m, e in (((9, 8, 1.6), ACIER, .4), ((6.4, 5.4, 2), vitre, .5)): o = boite(*dims, mat=m, bevel=0.8); o.data.transform(pose(o, -72, 32.6, e))
    etiquette("FICSIT", 15, 4.6, None, fond=(214, 210, 202), encre=(214, 110, 40), M=pose(None, -30, 23.6, .55)); etiquette("07", 7, 5.4, None, fond=(214, 210, 202), encre=(42, 44, 50), M=pose(None, -25, 34, .55))
    for k in range(4):
        a = k * math.pi / 2 + math.radians(-4); barre((20 * math.cos(a), 20 * math.sin(a), 8), (25 * math.cos(a), 25 * math.sin(a), 1.4), 1.2, ACIER, n=8); cyl(3.6, 1.4, loc=(25.5 * math.cos(a), 25.5 * math.sin(a), .7), mat=SOMBRE, n=12)

@design
def SondeExtraction():
    """Sonde de prélèvement : feuille d'or froissée, un panneau solaire déplié et un replié, bras à foreuse, parabole, capsule d'échantillons boulonnée."""
    or_ = matiere("mli", (232, 170, 56), met=1.0, rug=0.3, bruit=0.3, usure=0.3, salete=0.4, relief=1.0, grain=1.4, sombre=(110, 60, 12)); blanc = matiere("antenne", (226, 226, 222), met=0.1, rug=0.4, usure=0.4)
    def cellules(d, W, H):
        for i in range(1, 6): d.line((W * i / 6, 0, W * i / 6, H), fill=(190, 196, 206), width=4)
        for i in range(1, 5): d.line((0, H * i / 5, W, H * i / 5), fill=(190, 196, 206), width=4)
    # corps froissé
    bpy.ops.mesh.primitive_cube_add(size=1); o = bpy.context.object; o.scale = (28, 26, 26); bpy.ops.object.transform_apply(scale=True); s_ = o.modifiers.new("s", "SUBSURF"); s_.subdivision_type = "SIMPLE"; s_.levels = 3; bpy.ops.object.modifier_apply(modifier="s")
    for v in o.data.vertices: v.co += v.co.normalized() * 1.5 * _noise.noise(v.co * .32)
    o.location = (0, 0, 21); fin(o, or_); aretes_vives(o, 12)
    boite(31, 29, 3, loc=(0, 0, 7), mat=SOMBRE, bevel=0.6); boite(31, 29, 3, loc=(0, 0, 35), mat=SOMBRE, bevel=0.6)
    for x in (-1, 1):
        for y in (-1, 1): barre((x * 13, y * 12, 7), (x * 18, y * 17, 1), 1.1, ACIER, n=8); cyl(3, 1.2, loc=(x * 18, y * 17, .6), mat=SOMBRE, n=12)
    # panneau déplié (+X), incliné
    M = Matrix.Translation((15, 0, 27)) @ Matrix.Rotation(math.radians(-14), 4, "Y")
    for k in range(2):
        o = boite(21, 30, 1.2, loc=(14 + k * 22, 0, 0), mat=ACIER); o.data.transform(M)
        etiquette("", 19.6, 28.4, None, fond=(28, 48, 128), dessin=cellules, met=.5, rug=.16, place_uv=1.2, sale=.1, M=M @ Matrix.Translation((14 + k * 22, 0, .7)))
    o = barre((0, 0, 0), (6, 0, 0), 1.4, SOMBRE); o.data.transform(M)
    boite(1.4, 24, 20, loc=(-17, 0, 21), mat=ACIER); etiquette("", 22.6, 18.6, (-17.8, 0, 21), rot=(math.pi / 2, 0, -math.pi / 2), fond=(28, 48, 128), dessin=cellules, met=.5, rug=.16)
    fin(profil_revolution([(0, 0), (4, .5), (8, 1.9), (11, 4), (11.3, 4.6), (7.6, 2.4), (0, 1)], 28), blanc).data.transform(Matrix.Translation((-4, 4, 42)) @ Matrix.Rotation(math.radians(-24), 4, "X")); barre((-4, 4, 36), (-4, 4, 43), 1.4, ACIER); barre((-4, 4.6, 43), (-4, 1, 50), .5, ACIER, n=6)
    p = [Vector(q) for q in ((9, -14, 13), (15, -22, 24), (19, -25, 9))]
    boite(9, 5, 9, loc=(9, -14, 13), mat=SOMBRE, bevel=0.7)
    for a, b in zip(p, p[1:]): barre(a, b, 1.7, ORANGE); o = cyl(2.5, 4.4, loc=b, rot=(math.pi / 2, 0, .5), mat=SOMBRE, n=14)
    o = cyl(3.4, 6, mat=ACIER, n=14, r2=.6); o.data.transform(Matrix.Translation(p[2] + Vector((0, 0, -4))) @ Matrix.Rotation(math.pi, 4, "X"))
    fin(profil_revolution([(0, 0), (5.4, .4), (6.2, 2), (4.4, 5), (0, 5.6)], 20), blanc).data.transform(Matrix.Translation((-6, -13.4, 17)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    etiquette("FICSIT", 12, 3.6, (-5, -14.7, 28.6), fond=(226, 228, 230), encre=(42, 44, 50))

def _tn():
    a = math.radians(-24)
    for t, z in (("", 4), ("FICSIT", 51)): etiquette(t, 16, 3.8, (20.15 * math.cos(a), 20.15 * math.sin(a), z), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(240, 190, 30) if not t else (250, 149, 73), encre=(30, 30, 34), dessin=None if t else rayures_danger)
for _n in ("TrouNoirEncapsule", "CapsuleTrouNoir"): _reprend(_n, DESIGNS[_n], _tn)
def _exo():
    a = math.radians(-49)
    for t, z in (("", 48.5), ("FICSIT", 7.5)): etiquette(t, 14, 3, (20.3 * math.cos(a), 20.3 * math.sin(a), z), rot=(math.pi / 2, 0, a + math.pi / 2), fond=(240, 190, 30) if not t else (250, 149, 73), encre=(30, 30, 34), dessin=None if t else rayures_danger)
_reprend("MatiereExotique", DESIGNS["MatiereExotique"], _exo)

def _coque():
    """Marquage au pochoir : repère de panneau et sigle, posés sur la face bombée."""
    bpy.context.view_layer.update(); d = Vector((1.0, -1.15, .85)).normalized(); zs = [v.co for o in OBJS for v in o.data.vertices]; c = sum(zs, Vector()) / len(zs)
    for t, w, h, du, dz in (("A-07", 17, 7.4, -13, 9), ("FICSIT", 16, 4.9, 7, -10)):
        r_ = Vector((0, 0, 1)).cross(d).normalized(); ok, p, n, *_ = SC.ray_cast(bpy.context.evaluated_depsgraph_get(), c + r_ * du + Vector((0, 0, dz)) + d * 200, -d)
        if not ok: continue
        n = n if n.dot(d) > 0 else -n; x = Vector((0, 0, 1)).cross(n).normalized(); u = n.cross(x)
        etiquette(t, w, h, None, fond=(172, 171, 166), encre=(214, 110, 40) if t == "FICSIT" else (48, 50, 56), met=.8, rug=.3, M=Matrix.Translation(p + n * .85) @ Matrix((x, u, n)).transposed().to_4x4())
_reprend("ArcheCoque", _ArcheCoque, _coque)

@design
def ArchePropulseur():
    """Propulseur à antimatière façon LEAP 71 : une pièce de cuivre imprimée, canaux en spirale, collecteurs ramifiés. La tuyère a
    maintenant une vraie paroi : intérieur sombre qui rougeoie vers le col."""
    cuivre = matiere("cuivre_g", (218, 124, 66), met=1.0, rug=0.26, usure=0.5, bruit=0.1, sombre=(84, 34, 14), salete=0.7); chaud = matiere("col_bleui", (96, 76, 156), met=1.0, rug=0.24, bruit=0.25, sombre=(40, 30, 70))
    inter = matiere("int_tuyere", (92, 52, 40), met=0.8, rug=0.45, bruit=0.25, salete=0.6, sombre=(24, 12, 10)); rose = matiere("annihilation", (255, 120, 220), lum=3.6, lum_rgb=(255, 120, 225)); or_ = matiere("or_g", (230, 180, 80), met=1.0, rug=0.3, usure=0.4)
    def rayon(z): return 7 + 14 * ((26 - z) / 26) ** 1.6 if z < 26 else 7 + 4.5 * math.sin((z - 26) / 14 * math.pi) ** 1.2
    zs = [k * 2.0 for k in range(21)]
    fin(profil_revolution([(rayon(z), z) for z in zs if z <= 22], 40), cuivre); fin(profil_revolution([(rayon(z) + .15, z) for z in (22, 24, 26, 28)], 40), chaud); fin(profil_revolution([(rayon(z), z) for z in zs if z >= 28] + [(8.6, 41), (8.4, 44), (6, 48), (2.5, 50), (0, 50.4)], 40), cuivre)
    for o in OBJS[-3:]:          # paroi extérieure tournée vers le dehors (22/12 : la bague bleuie du col était à l'envers)
        bm = bmesh.new(); bm.from_mesh(o.data)
        for f in bm.faces:
            c = f.calc_center_median()
            if abs(f.normal.z) < .95 and f.normal.dot(Vector((c.x, c.y, 0))) < 0: f.normal_flip()
        bm.to_mesh(o.data); bm.free()
    fin(profil_revolution([(rayon(0), 0), (rayon(0) - 2.2, 0), (rayon(5) - 2, 5), (rayon(10) - 1.9, 10)], 40), inter); fin(profil_revolution([(rayon(10) - 1.9, 10), (rayon(16) - 1.8, 16), (rayon(22) - 1.8, 22), (0, 24)], 40), rose)
    for o in OBJS[-2:]:          # faces tournées vers l'intérieur de la tuyère
        bm = bmesh.new(); bm.from_mesh(o.data)
        for f in bm.faces:
            c = f.calc_center_median()
            if f.normal.dot(Vector((-c.x, -c.y, -8 if abs(f.normal.z) > .9 else 0))) < 0: f.normal_flip()
        bm.to_mesh(o.data); bm.free()
    tore(rayon(0) - 1, 1.5, loc=(0, 0, .4), mat=or_, n=40, m=8)
    for k in range(12):
        ph = k * math.pi / 6; tube_courbe([Vector((( rayon(z) + .6) * math.cos(ph + z * .11), (rayon(z) + .6) * math.sin(ph + z * .11), z)) for z in ([1 + j * 2.4 for j in range(16)] if Q >= 1 else [1, 7, 13, 19, 25, 31, 37])], .85, cuivre, res=3 if Q >= 1 else 4, bev=1 if Q >= 1 else 0)
    for k in range(5):
        a = k * 2 * math.pi / 5 + .3; f_ = lambda z, d: Vector((rayon(z) * math.cos(a + d), rayon(z) * math.sin(a + d), z)); t, m = Vector((4 * math.cos(a), 4 * math.sin(a), 46)), Vector((14 * math.cos(a + .25), 14 * math.sin(a + .25), 40))
        tube_courbe([t, m, f_(30, .5)], 2.2, cuivre, r_fin=1.3, res=8, bev=2)
        for d in (-.35, .35): e = f_(24, .5 + d); tube_courbe([m, (m + e) / 2 + Vector((0, 0, 1.5)), e], 1.2, cuivre, r_fin=.7, res=6, bev=1)
    tore(8.8, 1.1, loc=(0, 0, 41.5), mat=or_, n=36, m=8); tore(24, 1.7, loc=(0, 0, 38), mat=or_, n=48, m=8)
    for k in range(6): a = k * math.pi / 3; p, e = Vector((24 * math.cos(a), 24 * math.sin(a), 38)), Vector((rayon(34) * math.cos(a + .2), rayon(34) * math.sin(a + .2), 34)); tube_courbe([p, (p + e) / 2 + Vector((0, 0, 3)), e], 1.3, cuivre, r_fin=.9, res=6, bev=1)
    if PASSE == "brut": return            # debout, sans berceau : repris par Arche/arche_jeu.py (propulseurs de la phase 6)
    R = Matrix.Rotation(math.radians(-40), 4, "Z"); place(list(OBJS), R @ Matrix.Translation((0, 0, 28)) @ Matrix.Rotation(math.radians(-90), 4, "X") @ Matrix.Translation((0, 0, -25)))
    for s in (-1, 1): place([boite(7, 50, 5, loc=(s * 15, 0, 2.5), mat=SOMBRE, bevel=0.8)], R)
    place([boite(38, 6, 5, loc=(0, y, 5.5), mat=ORANGE, bevel=0.8) for y in (-13, 13)] + [boite(5, 6, 12, loc=(s * 16, y, 11), mat=ORANGE, bevel=0.8) for y in (-13, 13) for s in (-1, 1)], R)

@design
def ArcheMoteur():
    """Moteur à distorsion : trou noir captif dans une chambre à quatre vérins, anneau de distorsion en deux demi-coques, couché dans un
    berceau de moteur avec ses conduites et ses câbles."""
    lueur = matiere("champ_m", (60, 190, 255), lum=2.6, lum_rgb=(50, 180, 255)); cuivre = matiere("cuivre_mo", (204, 112, 60), met=1.0, rug=0.28, usure=0.5, sombre=(80, 34, 14)); V = (0, math.pi / 2, 0); z = 31; C = Vector((0, 0, z))
    # chambre : deux flasques reliés par six barres
    for s in (-1, 1):
        prisme(secteur(9, 22, 0, 2 * math.pi, 36), 5, loc=(s * 17, 0, z), rot=V, mat=GRIS, bevel=0.0); prisme(secteur(15, 20, 0, 2 * math.pi, 36), 3, loc=(s * 13.5, 0, z), rot=V, mat=cuivre)
        cyl(13, 15, loc=(s * 27, 0, z), rot=V, mat=SOMBRE, n=28, bevel=0.8)
        for k in range(3): cyl(14.4, 1.8, loc=(s * (22.5 + k * 4.4), 0, z), rot=V, mat=ACIER, n=28)
        cyl(9, 7, loc=(s * 37.5, 0, z), rot=V, mat=ORANGE, n=24, bevel=0.8); cyl(4.5, 4, loc=(s * 42.5, 0, z), rot=V, mat=ACIER, n=16)
    for k in range(6): a = k * math.pi / 3 + .2; cyl(1.7, 34, loc=(0, 20 * math.cos(a), z + 20 * math.sin(a)), rot=V, mat=ACIER, n=10)
    # vérins de champ
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4; d = Vector((0, math.cos(a), math.sin(a))); barre(C + d * 25, C + d * 17, 2.4, ORANGE); barre(C + d * 17, C + d * 13, 1.5, lueur)
    # anneau de distorsion : segments bridés, fente lumineuse
    for k in range(8):
        a = k * math.pi / 4; o = prisme(secteur(24.5, 29.5, a + .05, a + math.pi / 4 - .05, 6), 11, mat=GRIS if k % 2 else ORANGE, bevel=0.0); o.data.transform(Matrix.Translation(C) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
        b = boite(7, 4, 13, mat=SOMBRE, bevel=0.6); b.data.transform(Matrix.Translation(C) @ Matrix.Rotation(math.pi / 2, 4, "Y") @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((27, 0, 0)))
    o = prisme(secteur(25.5, 29.9, 0, 2 * math.pi, 48), 1.6, mat=lueur); o.data.transform(Matrix.Translation(C) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    # berceau
    for y in (-1, 1): boite(88, 6, 6, loc=(0, y * 17, 3), mat=SOMBRE, bevel=0.8); etiquette("FICSIT", 15, 4.6, (-26, -20.1, 3.1), fond=(42, 44, 50), encre=(250, 149, 73)) if y < 0 else None
    for s in (-1, 1):
        boite(8, 42, 5, loc=(s * 28, 0, 8), mat=ORANGE, bevel=0.8); prisme([(-19, 0), (19, 0), (13, 14), (8, 14), (0, 9), (-8, 14), (-13, 14)], 6, loc=(s * 28, 0, 10), rot=(math.pi / 2, 0, math.pi / 2), mat=ORANGE, bevel=0.0)
        etiquette("", 22, 4, (s * 28 + 4.1, 0, 8), rot=(math.pi / 2, 0, math.pi / 2), fond=(240, 190, 30), dessin=rayures_danger)
    for y, m in ((-12, cuivre), (12, NOIR)): cable([(41, y * .3, z + 3), (45, y, z - 6), (38, y * 1.4, 12), (12, y * 1.45, 9), (-12, y * 1.45, 9), (-38, y * 1.4, 12), (-45, y, z - 6), (-41, y * .3, z + 3)], 1.8, m, res=6)
    # trou noir captif
    noir = matiere("horizon_m", (0, 0, 0), rug=1.0, usure=0, salete=0, bruit=0)
    if PASSE == "icone":
        md = mat_disque("disque_m", C); sphere(4.6, loc=C, mat=noir, n=32); vue = Vector((1.0, -1.15, .85)).normalized(); q_ = vue.to_track_quat("Z", "Y").to_matrix().to_4x4()
        o = prisme(secteur(5.6, 12, 0, 2 * math.pi, 64), .4, mat=md); o.data.transform(Matrix.Translation(C) @ Matrix.Rotation(math.radians(14), 4, "X")); o = prisme(secteur(5, 7.2, math.radians(-4), math.radians(184), 48), .4, mat=md); o.data.transform(Matrix.Translation(C + vue) @ q_)
    else: special(sphere(12.6, loc=C, mat=noir, n=24), materiau="trou_noir")

@design
def ArcheCoeur():
    """Cœur d'IA chronique : baie de calcul blindée ; l'orbe ambrée couverte de puces est enchâssée derrière une couronne d'horloge ;
    lames de serveurs, voyants, câbles, poignées de levage."""
    ambre = matiere("ambre", (255, 170, 60), lum=3.4, lum_rgb=(255, 165, 60)); laiton = matiere("laiton_c", (220, 172, 86), met=1.0, rug=0.24, usure=0.6, salete=0.6, sombre=(100, 62, 20)); z = 33
    for x in (-1, 1): boite(6, 46, 62, loc=(x * 27, 0, 33), mat=GRIS, bevel=1.0)
    boite(50, 44, 6, loc=(0, 0, 5), mat=SOMBRE, bevel=0.8); boite(50, 44, 6, loc=(0, 0, 61), mat=SOMBRE, bevel=0.8); boite(48, 4, 52, loc=(0, 19, 33), mat=SOMBRE); boite(48, 30, 50, loc=(0, 4, 33), mat=NOIR)
    # façade percée
    f = brut_boite(49, 5, 51, loc=(0, -19, z)); fin(creuse(f, [brut_cyl(17.5, 12, loc=(0, -19, z), rot=(math.pi / 2, 0, 0), n=36)]), SOMBRE, bevel=0.0)
    def puces(d, W, H):
        for j in range(12):
            for i in range(24):
                x, y = W * (i + .5 * (j % 2)) / 24, H * j / 12; d.rectangle((x + W * .006, y + H * .012, x + W * .034, y + H * .068), fill=(34, 38, 44)); d.rectangle((x + W * .013, y + H * .028, x + W * .027, y + H * .052), fill=(150, 118, 62))
    e = etiquette("", 20, 10, (0, 0, 0), fond=(255, 170, 60), dessin=puces, lum=3.0, sale=0, place_uv=1.0, rug=.3); m = e.data.materials[0]; n = 20; k_ = 10; vs = []; fs = []; uv = []
    for j in range(k_ + 1):
        for i in range(n + 1): t, p = math.pi * j / k_, 2 * math.pi * i / n; vs.append((14 * math.sin(t) * math.cos(p), -13 + 14 * math.sin(t) * math.sin(p), z + 14 * math.cos(t))); uv.append((i / n, 1 - j / k_))
    for j in range(k_):
        for i in range(n): a = j * (n + 1) + i; fs.append((a, a + n + 1, a + n + 2, a + 1))
    me = bpy.data.meshes.new("orbe"); me.from_pydata(vs, [], fs); l = me.uv_layers.new(name="decal")
    for p in me.polygons:
        for li in p.loop_indices: l.data[li].uv = uv[me.loops[li].vertex_index]
    me.materials.append(m); e.data = me
    anneau_plat(17, 20.5, 3, (0, -22.4, z), laiton, n=48, rot=(math.pi / 2, 0, 0))
    for k in range(12): a = k * math.pi / 6; o = boite(1.6 if k % 3 else 2.8, 1.4, 3.2 if k % 3 else 5, loc=(0, 0, 0), mat=laiton if k % 3 else ambre); o.data.transform(Matrix.Translation((0, -23.8, z)) @ Matrix.Rotation(a, 4, "Y") @ Matrix.Translation((0, 0, 18.4)))
    for a, l_ in ((.9, 9), (-1.2, 12)): o = boite(1.3, .9, l_, mat=laiton); o.data.transform(Matrix.Translation((0, -28.2, z)) @ Matrix.Rotation(a, 4, "Y") @ Matrix.Translation((0, 0, l_ / 2)))
    cyl(1.6, 2.4, loc=(0, -28.2, z), rot=(math.pi / 2, 0, 0), mat=laiton, n=14)
    # lames de serveurs sur le flanc + voyants
    for s in (-1, 1):
        for k in range(7): boite(3, 36, 5.2, loc=(s * 30.6, 0, 13 + k * 6.6), mat=SOMBRE, bevel=0.4)
        etiquette("", 32, 44, (s * 32.2, 0, 33), rot=(math.pi / 2, 0, s * math.pi / 2), fond=(30, 32, 38), lum=2.4, sale=0, place_uv=1.3, dessin=lambda d, W, H: [(d.rectangle((W * .03, H * (j + .1) / 7, W * .97, H * (j + .9) / 7), fill=(44, 47, 56)), [d.rectangle((W * (.08 + .045 * i), H * (j + .35) / 7, W * (.105 + .045 * i), H * (j + .65) / 7), fill=((90, 255, 120), (255, 170, 60), (28, 30, 34), (28, 30, 34))[(i * 7 + j * 5) % 4]) for i in range(12)], [d.line((W * (.68 + .04 * i), H * (j + .25) / 7, W * (.68 + .04 * i), H * (j + .75) / 7), fill=(16, 17, 20), width=8) for i in range(7)]) for j in range(7)])
        boite(8, 50, 4, loc=(s * 20, 0, 1.5), mat=ORANGE, bevel=0.6); poignee(20, 7, (s * 17, 0, 63), mat=ORANGE, axe="y")
    for x in (-21, 21): boite(5, 2, 5, loc=(x, -22, 12), mat=ORANGE, bevel=0.5); boite(5, 2, 5, loc=(x, -22, 54), mat=ORANGE, bevel=0.5)
    etiquette("FICSIT", 14, 4.4, (0, -22.1, 5), fond=(42, 44, 50), encre=(250, 149, 73)); etiquette("t − 1", 9, 4, (0, -22.1, 61), fond=(18, 20, 22), encre=(255, 170, 60), lum=2.5, sale=0)
    for s in (-1, 1): cable([(s * 12, -21, 9), (s * 19, -24, 14), (s * 23, -23, 24), (s * 24, -20, 30)], 1.2, NOIR)

# ================================================================== pièces communes et bidon (2026-12-24, versatilité)
ECHELLE.update(ElectrodeGraphite=1.35, PlaqueComposite=1.4, BobineAimants=1.5, BidonCarburantOxygene=1.4)

@design
def ElectrodeGraphite():
    """Électrode de four à arc montée : charbon de graphite serré dans une pince de cuivre, porte-électrode orange, pointe encore rouge."""
    gr = matiere("graphite_e", (70, 72, 78), met=0.5, rug=0.36, usure=0.6, salete=0.5, bruit=0.15, sombre=(20, 20, 24), rayures=0.6, relief=0.15)
    cu = matiere("cuivre_e", (206, 118, 64), met=1.0, rug=0.26, usure=0.5, sombre=(90, 40, 18), rayures=0.4); chaud = matiere("pointe", (255, 120, 40), lum=3.2, lum_rgb=(255, 96, 24)); V = (0, math.pi / 2, 0)
    for y, dec in ((-14, 0), (14, 6)):
        z = 20
        cyl(9, 58, loc=(8 + dec, y, z), rot=V, mat=gr, n=30, bevel=0.8); cyl(8.6, 9, loc=(41 + dec, y, z), rot=V, mat=gr, n=30, r2=4.6); cyl(4.7, 3, loc=(46.6 + dec, y, z), rot=V, mat=chaud, n=24, r2=2.4)
        for x in (-19, -7): cyl(11.6, 8, loc=(x + dec, y, z), rot=V, mat=cu, n=30, bevel=0.8)
        for x in (-19, -7): boite(6, 5, 9, loc=(x + dec, y, z + 13), mat=cu, bevel=0.6); cyl(1.6, 8, loc=(x + dec, y, z + 14), rot=(math.pi / 2, 0, 0), mat=ACIER, n=8)
        cyl(6, 20, loc=(-31 + dec, y, z), rot=V, mat=ORANGE, n=24, bevel=0.8)
        for k in range(3): cyl(7.8, 2, loc=(-27 + dec - k * 5, y, z), rot=V, mat=NOIR, n=24, bevel=0.5)
        cable([(-41 + dec, y, z), (-48 + dec, y, z - 1), (-50, y * .8, z - 9), (-46, y * .4, 7)], 1.9, cu)
    for x in (-22, 24):
        boite(8, 56, 5, loc=(x, 0, 2.5), mat=SOMBRE, bevel=0.6)
        for y in (-14, 14): prisme([(-10, 0), (10, 0), (9, 11), (5, 8), (-5, 8), (-9, 11)], 6, loc=(x + (1 if x > 0 else -3), y, 5), rot=(math.pi / 2, 0, math.pi / 2), mat=GRIS)
    boite(70, 6, 5, loc=(0, 0, 3), mat=SOMBRE, bevel=0.6)

@design
def PlaqueComposite():
    """Plaque composite : peau Alclad claire, cœur de tuiles de carbure de bore visible par une découpe, empilées sur berceau."""
    alu = matiere("alclad", (206, 212, 220), met=0.95, rug=0.3, usure=0.4, salete=0.4, rayures=0.7, sombre=(96, 104, 116)); b4 = matiere("coeur_b4c", (50, 54, 66), met=0.2, rug=0.5, usure=0.9, sombre=(14, 14, 18), relief=0.2)
    colle = matiere("colle", (224, 130, 40), met=0.0, rug=0.6)
    for k in range(3):
        z = 12 + k * 9.5; dx = (k - 1) * 2.0
        boite(72, 52, 1.8, loc=(dx, 0, z - 3.1), mat=alu, bevel=0.4); boite(70.6, 50.6, .8, loc=(dx, 0, z - 2), mat=colle); boite(70, 50, 3.4, loc=(dx, 0, z), mat=b4)
        if k < 2: boite(72, 52, 1.8, loc=(dx, 0, z + 2.8), mat=alu, bevel=0.4)
    z = 31; dx = 2.0; r = 6.6; hx = r * math.sqrt(3)       # la plaque du dessus est ouverte : tuiles hexagonales
    prisme([(-36, -26), (4, -26), (-10, 26), (-36, 26)], 1.8, loc=(dx, 0, z + 2.8), mat=alu, bevel=0.3)
    for i in range(-3, 6):
        for j in range(-3, 4):
            x, y = (i + .5 * (j % 2)) * hx + 4, j * r * 1.5
            if x > 31 or abs(y) > 21 or x < 2 - y * .27 + 5: continue
            prisme(hexa(r - .5), 1.6, loc=(dx + x, y, z + 2.2), mat=b4, bevel=0.35)
    for s in (-1, 1):
        for x in (-26, 26): boite(8, 5, 34, loc=(x, s * 29, 17), mat=ORANGE, bevel=0.8); boite(9, 7, 5, loc=(x, s * 27.6, 35), mat=SOMBRE, bevel=0.6)
    for x in (-26, 26): boite(8, 60, 5, loc=(x, 0, 2.6), mat=SOMBRE, bevel=0.7)
    etiquette("Al + B₄C", 24, 8, (dx - 20, 0, z + 3.85), rot=(0, 0, 0), fond=(206, 212, 220), encre=(30, 32, 38), met=.7, rug=.35)

@design
def BobineAimants():
    """Couronne de moteur : dents bobinées de cuivre dehors, aimants alternés rouge et bleu dedans, connecteur orange."""
    cu = matiere("cuivre_b", (214, 122, 62), met=1.0, rug=0.24, usure=0.4, salete=0.6, sombre=(92, 40, 16)); tole = matiere("toles", (128, 134, 144), met=0.9, rug=0.42, usure=0.5, sombre=(50, 54, 60), rayures=0.4)
    rouge = matiere("aimant_n", (206, 44, 36), met=0.3, rug=0.38, usure=0.7); bleu = matiere("aimant_s", (46, 92, 206), met=0.3, rug=0.38, usure=0.7); C = Vector((0, 0, 34)); R0 = Matrix.Translation(C) @ Matrix.Rotation(math.pi / 2, 4, "X")
    g = [prisme(secteur(27, 32, 0, 2 * math.pi, 48), 16, mat=tole, bevel=0.0), prisme(secteur(11.5, 14.5, 0, 2 * math.pi, 36), 18, mat=SOMBRE, bevel=0.0)]
    for k in range(10):
        a = k * math.pi / 5; T = Matrix.Rotation(a, 4, "Z")
        d = boite(9, 7, 15, loc=(22.5, 0, 0), mat=tole); b = boite(7.4, 11.5, 20, loc=(23, 0, 0), mat=cu, bevel=2.2, seg=3); p = boite(2, 11, 16, loc=(18.6, 0, 0), mat=tole, bevel=0.3)
        m = prisme(secteur(14.4, 17, a - .27, a + .27, 6), 16.5, mat=rouge if k % 2 else bleu); g += [m]; place([d, b, p], T); g += [d, b, p]
        for e in (-1, 1): fil = [boite(7.8, 1.0, 20.4, loc=(23, e * j * 2.2, 0), mat=cu) for j in (1, 2)]; place(fil, T); g += fil
    for s in (-1, 1): g.append(tore(25, 1.3, loc=(0, 0, s * 11.5), mat=ORANGE if s > 0 else NOIR, n=40, m=8))
    place(g, R0)
    for s in (-1, 1): boite(9, 24, 14, loc=(s * 19, 0, 7), rot=(0, s * -.5, 0), mat=GRIS, bevel=0.8); boite(13, 34, 5, loc=(s * 22, 0, 2.5), mat=ORANGE, bevel=0.8)
    boite(36, 8, 5, loc=(0, 0, 2.5), mat=SOMBRE, bevel=0.6); boite(12, 10, 9, loc=(0, 0, 69), mat=ORANGE, bevel=1.0); boite(8, 11, 4, loc=(0, 0, 70), mat=NOIR)
    for x in (-3, 0, 3): cable([(x, -5, 70), (x * 1.6, -11, 68), (x * 2, -12, 60), (x * 3.4, -11.5, 57)], 1.0, cu)

@design
def BidonCarburantOxygene():
    """Bidon renforcé : jerrican rouge brûlé à nervures en croix, cartouche d'oxygène bleue à la ceinture, bouchon et poignée."""
    rouge = matiere("bidon_rouge", (206, 62, 36), met=0.25, rug=0.42, usure=0.7, salete=0.5, rayures=0.5, sombre=(80, 20, 12)); o2 = matiere("bouteille_o2", (74, 158, 226), met=0.4, rug=0.35, usure=0.5)
    prisme([(-21, 0), (21, 0), (21, 50), (14, 60), (-21, 60)], 24, loc=(0, 0, 4), rot=(math.pi / 2, 0, 0), mat=rouge, bevel=3.0, seg=3)
    for s in (-1, 1):
        for a in (.72, -.72): boite(50, 1.6, 4, loc=(-1, s * 12.4, 33), rot=(0, a + (.12 if a > 0 else -.12), 0), mat=rouge, bevel=0.6)
        boite(16, 2.4, 16, loc=(-1, s * 12.6, 33), mat=SOMBRE, bevel=0.8)
    etiquette("O₂+", 13, 9, (-1, -13.9, 33), fond=(240, 190, 30), encre=(24, 24, 26))
    boite(46, 28, 5, loc=(0, 0, 3), mat=SOMBRE, bevel=1.0)
    cyl(5.6, 7, loc=(15, 0, 63), rot=(0, .7, 0), mat=NOIR, n=20, bevel=0.6); cyl(6.6, 3, loc=(17.6, 0, 66.2), rot=(0, .7, 0), mat=ORANGE, n=12, bevel=0.5)
    for y in (-6, 6): boite(4, 4, 10, loc=(-16, y, 67), mat=ORANGE, bevel=0.6); boite(4, 4, 10, loc=(4, y, 67), mat=ORANGE, bevel=0.6); boite(24, 4, 4, loc=(-6, y, 73), mat=ORANGE, bevel=0.8)
    cyl(4.6, 34, loc=(-25.5, 0, 30), mat=o2, n=24, bevel=1.2); sphere(4.6, loc=(-25.5, 0, 47), mat=o2, n=20); cyl(1.7, 6, loc=(-25.5, 0, 53), mat=ACIER, n=12)
    for z in (18, 40): boite(13, 11, 3.4, loc=(-23.5, 0, z), mat=SOMBRE, bevel=0.6)
    cable([(-25.5, 0, 56), (-23, 0, 62), (-12, 0, 63.5), (-8, 0, 63)], 1.2, ACIER)

# ================================================================== Capsules de la catapulte (25/12, tktoma)
ECHELLE.update(Balise=1.9, CapsuleRessources=2.1, CapsuleDisque=2.1, CapsuleCassee=2.2)
PULSE.update(Balise=0.8)

def _cap_r(z): return 24.5 - (z - 13) * (24.5 - 10.5) / 27
def _cap_pose(az, z, ec=0.0):
    pente = math.atan2(14, 27); a = math.radians(az)
    n = Vector((math.cos(a) * math.cos(pente), math.sin(a) * math.cos(pente), math.sin(pente))); t = Vector((-math.sin(a), math.cos(a), 0)); u = n.cross(t)
    return Matrix.Translation(Vector((_cap_r(z) * math.cos(a), _cap_r(z) * math.sin(a), z)) + n * ec) @ Matrix((t, u, n)).transposed().to_4x4()
def _tuiles(mat, trous=()):
    k_ = 0
    for r0, z0, r1, z1, n in ((24.9, 11.2, 21.6, 7.2, 20), (21.4, 7.0, 15.4, 4.9, 16), (15.2, 4.8, 7.5, 3.8, 10)):
        for k in range(n):
            k_ += 1
            if k_ in trous: continue
            a0, a1 = 2 * math.pi * (k + .04) / n, 2 * math.pi * (k + .96) / n; P = [(r * math.cos(a), r * math.sin(a), z) for r, z, a in ((r0, z0, a0), (r0, z0, a1), (r1, z1, a1), (r1, z1, a0))]
            H_ = [(x * .93, y * .93, z + 1.8) for x, y, z in P]; me = bpy.data.meshes.new("t"); me.from_pydata(P + H_, [], [(3, 2, 1, 0), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]); o = bpy.data.objects.new("t", me); SC.collection.objects.link(o); fin(o, mat)

@design
def Balise():
    """Balise de repérage : trépied court, corps jaune à bandes, feu à éclats sous cage, fouet d'antenne, poignée."""
    feu = matiere("feu", (255, 120, 24), met=0.0, rug=0.15, lum=3.4, usure=0, salete=0)
    for k in range(3):
        a = k * 2 * math.pi / 3 + .5; barre((5 * math.cos(a), 5 * math.sin(a), 11), (17 * math.cos(a), 17 * math.sin(a), 1.2), 1.5, ACIER, n=8)
        cyl(4.2, 2, loc=(17 * math.cos(a), 17 * math.sin(a), 1), mat=CAOUTCHOUC, n=12, bevel=0.4); barre((6 * math.cos(a), 6 * math.sin(a), 5), (12.5 * math.cos(a), 12.5 * math.sin(a), 5.2), .8, SOMBRE, n=6)
    cyl(9.5, 5, loc=(0, 0, 10), mat=SOMBRE, n=24, bevel=0.8); cyl(8.6, 17, loc=(0, 0, 20.5), mat=JAUNE, n=24, bevel=0.6)
    for z in (15.6, 25.4): anneau_plat(7.6, 9.2, 1.8, (0, 0, z), SOMBRE, n=24)
    boite(9.5, 3.4, 12, loc=(0, -8.4, 20.5), mat=SOMBRE, bevel=0.7); etiquette("", 7.4, 4.6, (0, -10.2, 23), fond=(16, 22, 18), lum=2.6, sale=0, dessin=lambda d, W, H: [d.arc((W * .5 - r, H * 1.0 - r, W * .5 + r, H * 1.0 + r), 200, 340, fill=(110, 255, 130), width=9) for r in (H * .3, H * .58, H * .86)])
    etiquette("SOS", 7.4, 3.6, (0, -10.2, 17.6), fond=(250, 149, 73), encre=(30, 30, 34))
    cyl(9.4, 2.4, loc=(0, 0, 30), mat=SOMBRE, n=24, bevel=0.5); cyl(5.6, 8, loc=(0, 0, 35), mat=feu, n=20, bevel=1.6, r2=4.6)
    for k in range(4): a = k * math.pi / 2 + .4; barre((7.6 * math.cos(a), 7.6 * math.sin(a), 31), (6.4 * math.cos(a), 6.4 * math.sin(a), 40.4), .7, ACIER, n=6)
    cyl(7.6, 1.8, loc=(0, 0, 41), mat=ORANGE, n=20, bevel=0.5)
    boite(5, 5, 9, loc=(9.6, 3, 24), mat=GRIS, bevel=0.8); cyl(1.3, 5, loc=(9.6, 3, 31), mat=SOMBRE, n=10); barre((9.6, 3, 33), (10.6, 3, 60), .55, ACIER, n=6); sphere(1.3, loc=(10.6, 3, 60), mat=ORANGE, n=10)
    cable([(9.6, 5.6, 21), (8, 8.6, 17), (4, 8.8, 15)], .8, NOIR)

@design
def CapsuleRessources():
    """Capsule de prélèvement : même famille que la capsule orbitale, bandes bleu acier, trois fûts d'échantillons à hublot, couronne de forage."""
    blanc = matiere("peinture_cap", (208, 210, 212), met=0.15, rug=0.5, usure=0.6, salete=0.5, bruit=0.15, sombre=(70, 66, 62), rayures=0.6); bleu = matiere("bande_cap", (62, 116, 170), met=0.25, rug=0.45, usure=0.55, rayures=0.5)
    tuile = matiere("tuile_th", (56, 46, 42), met=0.0, rug=0.85, bruit=0.35, usure=0.7, sombre=(18, 14, 12), relief=0.4); lueur = matiere("echantillon", (120, 214, 255), rug=0.2, lum=2.4, usure=0, salete=0)
    fin(profil_revolution([(24.7, 11), (24.5, 13), (10.5, 40), (9.6, 42.5), (0, 42.5)], 32), blanc); fin(profil_revolution([(0, 5.4), (15, 6.2), (22, 9), (24, 12)], 24), tuile); _tuiles(tuile)
    for zz, r in ((13.4, 25), (36, _cap_r(36) + .5)): anneau_plat(r - 2, r + .3, 2.0, (0, 0, zz), bleu, n=32)
    # couronne de forage au sommet (la capsule se retourne pour forer), 6 dents
    cyl(10.2, 4, loc=(0, 0, 44), mat=SOMBRE, n=24, bevel=0.7); anneau_plat(5.6, 9.4, 5.5, (0, 0, 48.6), ACIER, n=24); cyl(5.4, 3, loc=(0, 0, 47), mat=NOIR, n=16)
    for k in range(6):
        a = k * math.pi / 3; o = boite(3.6, 4.4, 5, loc=(0, 0, 0), mat=ORANGE, bevel=0.6); o.data.transform(Matrix.Translation((7.6 * math.cos(a), 7.6 * math.sin(a), 53)) @ Matrix.Rotation(a + .35, 4, "Z"))
    # trois fûts d'échantillons
    for az in (-150, -30, 90):
        a = math.radians(az); c = Vector((21.5 * math.cos(a), 21.5 * math.sin(a), 24)); cyl(6.8, 19, loc=c, mat=GRIS, n=20, bevel=0.8)
        for dz in (-8.6, 8.6): cyl(7.5, 2.4, loc=c + Vector((0, 0, dz)), mat=bleu, n=20, bevel=0.5)
        o = boite(5.4, 1.6, 9, mat=SOMBRE, bevel=0.6); o.data.transform(Matrix.Translation(c + Vector((6.7 * math.cos(a), 6.7 * math.sin(a), 0))) @ Matrix.Rotation(a + math.pi / 2, 4, "Z"))
        o = boite(3.6, 1.6, 7, mat=lueur, bevel=0.4); o.data.transform(Matrix.Translation(c + Vector((7.2 * math.cos(a), 7.2 * math.sin(a), 0))) @ Matrix.Rotation(a + math.pi / 2, 4, "Z"))
        cable([c + Vector((0, 0, 9)), c + Vector((-3 * math.cos(a), -3 * math.sin(a), 13)), Vector((11.6 * math.cos(a), 11.6 * math.sin(a), 38.5))], 1.0, NOIR)
    etiquette("FICSIT", 14, 4.4, None, fond=(208, 210, 212), encre=(214, 110, 40), M=_cap_pose(-90, 21, .5)); etiquette("ORE", 9, 5, None, fond=(62, 116, 170), encre=(240, 242, 244), M=_cap_pose(-90, 28.6, .5))
    for k in range(4): a = k * math.pi / 2 + .5; barre((20 * math.cos(a), 20 * math.sin(a), 8), (25 * math.cos(a), 25 * math.sin(a), 1.4), 1.2, ACIER, n=8); cyl(3.6, 1.4, loc=(25.5 * math.cos(a), 25.5 * math.sin(a), .7), mat=SOMBRE, n=12)

@design
def CapsuleDisque():
    """Capsule de récupération : pince à trois doigts repliée sur un disque dur, batterie photonique dans la coque, bandes violettes."""
    blanc = matiere("peinture_cap", (74, 78, 90), met=0.35, rug=0.45, usure=0.7, salete=0.4, bruit=0.12, rayures=0.7); violet = matiere("bande_cap", (150, 96, 214), met=0.2, rug=0.4, usure=0.4)
    tuile = matiere("tuile_th", (56, 46, 42), met=0.0, rug=0.85, bruit=0.35, usure=0.7, sombre=(18, 14, 12), relief=0.4); lueur = matiere("photon", (190, 130, 255), rug=0.2, lum=3.0, usure=0, salete=0); vert = matiere("led", (110, 255, 130), lum=3.4, usure=0, salete=0)
    fin(profil_revolution([(24.7, 11), (24.5, 13), (12.6, 36), (12, 38), (0, 38)], 32), blanc); fin(profil_revolution([(0, 5.4), (15, 6.2), (22, 9), (24, 12)], 24), tuile); _tuiles(tuile)
    anneau_plat(23, 25.3, 2.0, (0, 0, 13.4), violet, n=32); cyl(12.4, 3, loc=(0, 0, 39), mat=SOMBRE, n=24, bevel=0.7)
    # batterie photonique visible : trois barres lumineuses dans une niche
    o = boite(15, 12, 2.2, mat=SOMBRE, bevel=0.8); o.data.transform(_cap_pose(-90, 25, .3))
    for x in (-4.4, 0, 4.4): o = boite(2.8, 9, 2.6, mat=lueur, bevel=0.7); o.data.transform(_cap_pose(-90, 25, .6) @ Matrix.Translation((x, 0, 0)))
    # disque dur, debout dans la pince
    boite(17, 6, 13, loc=(0, 0, 49), mat=ACIER, bevel=0.9); boite(14, 6.6, 9.6, loc=(0, 0, 49), mat=SOMBRE, bevel=0.6); cyl(3.8, 7, loc=(-2.4, 0, 49.4), rot=(math.pi / 2, 0, 0), mat=ACIER, n=20); boite(2, 7, 1.6, loc=(4.8, 0, 46.4), mat=vert, bevel=0.2); boite(2, 7, 1.6, loc=(4.8, 0, 52), mat=ORANGE, bevel=0.2)
    for k in range(3):
        a = k * 2 * math.pi / 3 + math.pi / 2; u = Vector((math.cos(a), math.sin(a), 0)); p = [u * 9.6 + Vector((0, 0, 39)), u * 15.4 + Vector((0, 0, 47)), u * 11.8 + Vector((0, 0, 56.5)), u * 7.4 + Vector((0, 0, 57.6))]
        for q0, q1 in zip(p, p[1:]): barre(q0, q1, 1.7, ORANGE, n=10)
        for q in p[1:3]: o = cyl(2.5, 4.2, mat=SOMBRE, n=14); o.data.transform(Matrix.Translation(q) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.pi / 2, 4, "X"))
    etiquette("FICSIT", 14, 4.4, None, fond=(74, 78, 90), encre=(250, 149, 73), M=_cap_pose(-28, 21, .5)); etiquette("DATA", 11, 5, None, fond=(150, 96, 214), encre=(240, 242, 244), M=_cap_pose(-28, 28, .5))
    for k in range(4): a = k * math.pi / 2 - .1; barre((20 * math.cos(a), 20 * math.sin(a), 8), (25 * math.cos(a), 25 * math.sin(a), 1.4), 1.2, ACIER, n=8); cyl(3.6, 1.4, loc=(25.5 * math.cos(a), 25.5 * math.sin(a), .7), mat=SOMBRE, n=12)

@design
def CapsuleCassee():
    """Capsule après la rentrée : penchée, noircie, un quart de la coque arraché sur les couples et l'électronique, tuiles manquantes, câbles qui pendent."""
    suie = matiere("suie", (88, 72, 62), met=0.15, rug=0.75, usure=0.9, salete=1.0, bruit=0.5, sombre=(16, 12, 10), rayures=1.0, relief=0.5); blanc = matiere("peinture_brulee", (168, 156, 142), met=0.15, rug=0.6, usure=1.0, salete=1.0, bruit=0.45, sombre=(40, 28, 20), rayures=1.0)
    tuile = matiere("tuile_th", (44, 34, 30), met=0.0, rug=0.9, bruit=0.5, usure=0.9, sombre=(10, 8, 7), relief=0.7); braise = matiere("braise", (255, 96, 20), rug=0.6, lum=1.8, usure=0, salete=0); dedans = matiere("dedans", (30, 30, 34), met=0.5, rug=0.7)
    debut = len(OBJS); n = 32; trou = range(21, 28)      # secteurs arrachés, face à l'icône
    rnd = random.Random(7)
    def coque(z0, z1, mat, bord=0.0):
        P, F = [], []
        for k in range(n):
            if k in trou: continue
            i = len(P); h = z1 - (rnd.uniform(0, 4.5) if (k + 1) in trou or (k - 1) in trou else 0)
            for z, e in ((z0, 0), (h, 0), (h, 1.5), (z0, 1.5)):
                for j in (k, k + 1): a = 2 * math.pi * j / n; r = _cap_r(z) - e + (bord * rnd.uniform(-1, 1) if (j in trou or j - 1 in trou) else 0); P.append((r * math.cos(a), r * math.sin(a), z))
            F += [(i, i + 1, i + 3, i + 2), (i + 2, i + 3, i + 5, i + 4), (i + 4, i + 5, i + 7, i + 6), (i, i + 2, i + 4, i + 6), (i + 1, i + 7, i + 5, i + 3)]
        me = bpy.data.meshes.new("c"); me.from_pydata(P, [], F); o = bpy.data.objects.new("c", me); SC.collection.objects.link(o); fin(o, mat)
    coque(12, 22, suie, 1.2); coque(22, 40, blanc, 1.2)
    fin(profil_revolution([(0, 5.4), (15, 6.2), (22, 9), (24, 12)], 24), tuile); _tuiles(tuile, (3, 4, 9, 14, 15, 16, 24, 25, 33))
    cyl(21, 2, loc=(0, 0, 13), mat=dedans, n=24); cyl(8, 24, loc=(0, 0, 26), mat=dedans, n=16, r2=5)
    for k in (21, 24, 28):                                   # couples mis à nu, le deuxième tordu
        a = 2 * math.pi * k / n; t = .16 if k == 24 else 0; barre((22.4 * math.cos(a), 22.4 * math.sin(a), 13), (15.4 * math.cos(a + t), 15.4 * math.sin(a + t), 28), 1.2, ACIER, n=8); barre((15.4 * math.cos(a + t), 15.4 * math.sin(a + t), 28), (9.8 * math.cos(a), 9.8 * math.sin(a), 40), 1.2, ACIER, n=8)
    for z in (20, 30): 
        for k in range(21, 28): a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n; r = _cap_r(z) - 1.6; barre((r * math.cos(a0), r * math.sin(a0), z), (r * math.cos(a1), r * math.sin(a1), z), .9, SOMBRE, n=6)
    am = 2 * math.pi * 24.5 / n; u = Vector((math.cos(am), math.sin(am), 0)); t_ = Vector((-u.y, u.x, 0))
    for dz, dt, m in ((16.5, -5, GRIS), (17, 4, SOMBRE), (24, 0, GRIS)): o = boite(7, 6, 6, mat=m, bevel=0.6); o.data.transform(Matrix.Translation(u * 11 + t_ * dt + Vector((0, 0, dz))) @ Matrix.Rotation(am + dt * .06, 4, "Z"))
    for dt, dz in ((-3, 20), (2.4, 27.4)): sphere(1.3, loc=u * 14 + t_ * dt + Vector((0, 0, dz)), mat=braise, n=8)
    cable([u * 12 + t_ * 3 + Vector((0, 0, 26)), u * 22 + t_ * 5 + Vector((0, 0, 22)), u * 25 + t_ * 4 + Vector((0, 0, 12)), u * 27 + t_ * 6 + Vector((0, 0, 6))], .8, NOIR); cable([u * 11 - t_ * 5 + Vector((0, 0, 28)), u * 19 - t_ * 7 + Vector((0, 0, 24)), u * 22 - t_ * 6 + Vector((0, 0, 17))], .7, ORANGE)
    anneau_plat(8, 10.6, 1.8, (0, 0, 40.4), ORANGE, n=24); cyl(8.6, 3.4, loc=(1, 0, 42), rot=(0, .14, 0), mat=SOMBRE, n=18, bevel=0.5)
    etiquette("FICSIT", 15, 4.6, None, fond=(168, 156, 142), encre=(150, 80, 34), M=_cap_pose(-30, 24, .5))
    R = Matrix.Translation((0, 0, 3.6)) @ Matrix.Rotation(math.radians(13), 4, u.cross(Vector((0, 0, 1))).normalized() * -1)      # posée de travers
    for o in OBJS[debut:]: o.data.transform(R)
    # le panneau arraché, à ses pieds
    o = boite(15, 11, 1.4, mat=blanc, bevel=0.4); o.data.transform(Matrix.Translation(u * 34 + t_ * -7 + Vector((0, 0, 2.4))) @ Matrix.Rotation(am + .5, 4, "Z") @ Matrix.Rotation(.2, 4, "X"))
