"""Allègement des maillages à aspect identique + suppression du scintillement (22/12, demande de tktoma).

anti_scintille(pieces)   deux faces de matières différentes exactement au même endroit scintillent en jeu : la plus petite est
                         avancée de quelques millimètres (les sommets sont partagés avec le reste de la pièce : aucun jour).
retire_cachees(obj)      supprime les faces qu'aucune caméra ne peut voir : enfouies dans une autre pièce, plaquées contre elle,
                         ou au fond d'un interstice de moins de JEU cm. Tout ce qui peut être vu est gardé (vérifié par lancer de rayons
                         depuis de nombreux points de chaque face, sommets et arêtes compris).
dissout(obj)             fusionne les faces voisines d'un même plan et de même matière.
Demande le module embreex (pip install embreex) ; sans lui, retire_cachees ne fait rien et le dit.
"""
import math, collections, re
import numpy as np
import bpy, bmesh
from mathutils import Vector, Matrix

try:
    from embreex import rtcore_scene as _rtcs
    from embreex.mesh_construction import TriangleMesh as _TM
except ImportError:
    _rtcs = None

def _transparent(nom):
    """Vitre, décalque, ou deuxième emplacement d'un objet (fumée, trou noir : PF_<Nom>_1) : on voit à travers, jamais simplifié."""
    return nom.startswith(TRANSPARENTS) or re.fullmatch(r"PF_.*_1", nom.split(".")[0]) is not None


JEU = 25.0                       # cm : une caméra ne passe pas dans un espace plus étroit
TRANSPARENTS = ("Verre", "Decal", "decal", "M_PFFumee", "MI_PFFumee", "fumee", "Fumee")      # vitres et décalques : on voit à travers ou autour


def _case(me, uvl, f):
    """Matière d'une face : case de la planche 3 × 3 (MI_Factory_Base_01), ou numéro d'emplacement."""
    m = me.materials[f.material_index].name if me.materials and me.materials[f.material_index] else ""
    if uvl is None: return (m, 0)
    u = sum(uvl[i].uv.x for i in f.loop_indices) / len(f.loop_indices); v = sum(uvl[i].uv.y for i in f.loop_indices) / len(f.loop_indices)
    return (m, int((u % 1) * 3) + 3 * int((v % 1) * 3))


def anti_scintille(pieces, ecart=0.5, aire_min=8.0):
    """pieces = objets séparés (avant l'assemblage). Avance la face de la plus petite des deux pièces de `ecart` cm."""
    from shapely.geometry import Polygon
    from shapely.strtree import STRtree
    bpy.context.view_layer.update()
    plans = collections.defaultdict(list)
    for ip, o in enumerate(pieces):
        if o.type != "MESH" or o.name.startswith(("Decal", "decal")): continue
        me = o.data; mw = o.matrix_world; R = mw.to_3x3(); uvl = me.uv_layers[0].data if me.uv_layers else None
        for f in me.polygons:
            if me.materials and me.materials[f.material_index] and _transparent(me.materials[f.material_index].name): continue
            n = (R @ f.normal); n.normalize(); P = [mw @ me.vertices[i].co for i in f.vertices]
            d = n.dot(P[0]); plans[(round(n.x, 2), round(n.y, 2), round(n.z, 2), round(d * 4))].append((ip, f.index, n, P, _case(me, uvl, f)))
    decale = collections.defaultdict(dict); nb = 0; total = 0.0
    for k in list(plans):
        L = plans[k] + plans.get(k[:3] + (k[3] + 1,), [])
        if len({t[0] for t in L}) < 2 or len({t[4] for t in L}) < 2: continue
        n0 = L[0][2]; u = n0.orthogonal().normalized(); v = n0.cross(u)
        G = []
        for t in L:
            q = Polygon([(a.dot(u), a.dot(v)) for a in t[3]])
            if not q.is_valid: q = q.buffer(0)
            if q.area > .5: G.append((t, q))
        if len(G) < 2: continue
        arbre = STRtree([q for _, q in G])
        for i, (t, q) in enumerate(G):
            for j in arbre.query(q):
                if j <= i: continue
                t2, q2 = G[j]
                if t2[0] == t[0] or t2[4] == t[4]: continue
                a = q.intersection(q2).area
                if a < aire_min: continue
                petit = t if q.area <= q2.area else t2
                if petit[1] not in decale[petit[0]]:
                    decale[petit[0]][petit[1]] = petit[2]; nb += 1
                total += a
    for ip, F in decale.items():
        o = pieces[ip]; me = o.data; inv = o.matrix_world.inverted().to_3x3(); vus = {}
        for fi, n in F.items():
            for vi in me.polygons[fi].vertices: vus.setdefault((vi, tuple(round(c, 1) for c in n)), n)
        for (vi, _), n in vus.items(): me.vertices[vi].co += inv @ (n * ecart)
        me.update()
    if nb: print("ANTI-SCINTILLEMENT", nb, "faces avancées de", ecart, "cm,", round(total / 1e4, 2), "m² confondus")
    return nb, total


def _triangles(me, mw):
    me.calc_loop_triangles()
    V = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", V); V = V.reshape(-1, 3)
    M = np.array(mw, np.float64); V = (V @ M[:3, :3].T + M[:3, 3]).astype(np.float32)
    n = len(me.loop_triangles); T = np.empty(n * 3, np.int32); me.loop_triangles.foreach_get("vertices", T); T = T.reshape(-1, 3)
    P = np.empty(n, np.int32); me.loop_triangles.foreach_get("polygon_index", P)
    mi = np.empty(len(me.polygons), np.int32); me.polygons.foreach_get("material_index", mi)
    return V, T, P, mi


def _directions(n, graine=0):
    i = np.arange(n) + .5; z = 1 - 2 * i / n; a = math.pi * (1 + 5 ** .5) * i + graine; r = np.sqrt(1 - z * z)
    return np.stack([r * np.cos(a), r * np.sin(a), z], 1).astype(np.float32)


def _vus(scene, Ng, S, N, dirs, jeu, extra=None):
    """S (k, 3) points de surface, N normales. Vrai si au moins une direction de la demi-sphère est libre."""
    k = len(S); vu = np.zeros(k, bool)
    for bloc in np.array_split(np.arange(len(dirs)), max(1, len(dirs) // 8)):
        reste = np.flatnonzero(~vu)
        if not len(reste): break
        for d in dirs[bloc]:
            r = reste[~vu[reste]]
            if not len(r): break
            c = N[r] @ d; r = r[c > .04]
            if not len(r): continue
            D = np.broadcast_to(d, (len(r), 3)).astype(np.float32).copy(); O = S[r].copy(); act = np.arange(len(r)); parc = np.zeros(len(r), np.float32)
            for _ in range(6):
                res = scene.run(O[act], D[act], query="INTERSECT", output=1); g = res["primID"]; t = res["tfar"]
                libre = g < 0
                vu[r[act[libre]]] = True
                h = ~libre
                if not h.any(): break
                a2 = act[h]; devant = (Ng[g[h]] @ d)             # > 0 : on sort d'un solide (la face nous cache la caméra)
                parc[a2] += t[h]
                # face vue de face après un espace assez large : une caméra tient entre les deux
                ok = (devant < 0) & (parc[a2] > jeu)
                vu[r[a2[ok]]] = True
                suite = (devant < 0) & ~ok
                act = a2[suite]
                if not len(act): break
                O[act] += D[act] * (t[h][suite][:, None] + .02)
    return vu


_SONDES = np.array([(.31, .22, .92), (-.53, .41, .74), (.17, -.86, .48), (.77, .55, -.32), (-.68, -.29, -.67), (.05, .13, -.99), (.93, -.21, .3)], np.float32)
_SONDES /= np.linalg.norm(_SONDES, axis=1)[:, None]


def _enfoui(scene, Ng, S):
    """Vrai si le point est à l'intérieur d'un solide : en s'éloignant on sort une fois de plus qu'on n'entre (6 sondes sur 7)."""
    votes = np.zeros(len(S), np.int32)
    for d in _SONDES:
        O = S.copy(); D = np.broadcast_to(d, O.shape).astype(np.float32).copy(); act = np.arange(len(S)); net = np.zeros(len(S), np.int32)
        for _ in range(60):
            res = scene.run(O[act], D[act], query="INTERSECT", output=1); g = res["primID"]; h = g >= 0
            if not h.any(): break
            act = act[h]; net[act] += np.where(Ng[g[h]] @ d > 0, 1, -1); O[act] += D[act] * (res["tfar"][h][:, None] + .01)
        votes += net > 0
    return votes >= 6


def faces_cachees(me, mw, jeu=JEU, pas=9.0, autres=()):
    """Indices des faces invisibles. autres = [(V, T)] : occulteurs en plus."""
    V, T, P, mi = _triangles(me, mw)
    noms = [m.name if m else "" for m in me.materials] or [""]
    transp = np.array([_transparent(n) for n in noms])
    occ = ~transp[np.minimum(mi, len(noms) - 1)][P]
    Tv = V[T]; Ng = np.cross(Tv[:, 1] - Tv[:, 0], Tv[:, 2] - Tv[:, 0]); A2 = np.linalg.norm(Ng, axis=1); Ng = Ng / np.maximum(A2, 1e-9)[:, None]
    ref = np.flatnonzero(occ); sc = _rtcs.EmbreeScene(); _TM(sc, Tv[ref].astype(np.float32)); NgO = Ng[ref].astype(np.float32)
    sc.run(np.zeros((1, 3), np.float32), np.array([[0, 0, 1]], np.float32), query="INTERSECT", output=1)
    vuP = transp[np.minimum(mi, len(noms) - 1)].copy(); eps = .06
    def tour(S, N, Pi, dirs):
        Q = (S + N * eps).astype(np.float32); air = np.flatnonzero(~_enfoui(sc, NgO, Q))
        if not len(air): return
        ok = _vus(sc, NgO, Q[air], N[air].astype(np.float32), dirs, jeu); vuP[Pi[air[ok]]] = True
    ct = Tv.mean(1); tour(ct, Ng, P, _directions(96))
    def reste(): return np.flatnonzero(~vuP[P] & (A2 > 1e-6))
    # coins et milieux d'arêtes, un peu rentrés
    for w in ((.94, .03, .03), (.03, .94, .03), (.03, .03, .94), (.48, .48, .04), (.04, .48, .48), (.48, .04, .48)):
        r = reste()
        if len(r): tour((Tv[r] * np.array(w)[None, :, None]).sum(1), Ng[r], P[r], _directions(128, 1.0))
    rng = np.random.default_rng(1)
    for passe in range(3):                      # semis serré proportionnel à la surface
        r = reste()
        if not len(r): break
        nb = np.clip((A2[r] / 2 / (pas * pas)).astype(int), 2, 1500); q = np.repeat(r, nb)
        if passe % 2 == 0: b = rng.random((len(q), 2)); f = b.sum(1) > 1; b[f] = 1 - b[f]
        else:                                   # le long des arêtes : les dépassements sont au bord
            e = rng.integers(0, 3, len(q)); t = rng.random(len(q)); b = np.where((e == 0)[:, None], np.stack([t, 0 * t + .01], 1), np.where((e == 1)[:, None], np.stack([0 * t + .01, t], 1), np.stack([t * .99, .99 - t * .99], 1)))
        for bloc in np.array_split(np.arange(len(q)), max(1, len(q) // 200000)):
            qq, bb = q[bloc], b[bloc]; S = Tv[qq, 0] + (Tv[qq, 1] - Tv[qq, 0]) * bb[:, :1] + (Tv[qq, 2] - Tv[qq, 0]) * bb[:, 1:]
            m = ~vuP[P[qq]]; tour(S[m], Ng[qq][m], P[qq][m], _directions(64, 2.0 + passe))
    return np.flatnonzero(~vuP)


def tris(me): return sum(len(p.vertices) - 2 for p in me.polygons)


def retire_cachees(o, jeu=JEU, pas=9.0, ech=1.0):
    """ech = cm par unité de la scène (100 pour un FBX relu en mètres) ; jeu et pas en cm."""
    if _rtcs is None: print("ALLEGE : module embreex absent, faces cachées gardées"); return 0
    bpy.context.view_layer.update(); av = tris(o.data); F = faces_cachees(o.data, Matrix.Scale(ech, 4) @ o.matrix_world, jeu, pas)
    if len(F):
        bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.faces[i] for i in F], context="FACES"); bm.to_mesh(o.data); bm.free()
    ap = tris(o.data); print("ALLEGE", o.name, av, "->", ap, "(faces cachées)"); return av - ap


def dissout(o, angle=0.3):
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(angle), use_dissolve_boundaries=False, verts=bm.verts[:], edges=bm.edges[:], delimit={"MATERIAL", "UV", "SHARP", "SEAM"})
    bm.to_mesh(o.data); bm.free()


def simplifie(o, erreur, rad=1.5, uv=0.0, cible=0.0):
    """Simplification contrôlée (meshoptimizer) : ne garde que des sommets d'origine, avec leurs normales et leurs UV.
    erreur = écart maximal en unités du maillage (échelle de l'objet comprise) ; rad = écart équivalent à 1 radian de normale ;
    uv = écart équivalent à un glissement de toute la planche (0 : planche à cases unies, ignoré)."""
    try:
        import ctypes, meshoptimizer as mo
        from meshoptimizer._loader import lib
        p_, z_, f_ = ctypes.c_void_p, ctypes.c_size_t, ctypes.c_float
        lib.meshopt_simplifyWithAttributes.argtypes = [p_, p_, z_, p_, z_, z_, p_, z_, p_, z_, p_, z_, f_, ctypes.c_uint, p_]; lib.meshopt_simplifyWithAttributes.restype = z_
    except ImportError: print("ALLEGE : module meshoptimizer absent"); return 0
    me = o.data; av = tris(me); me.calc_loop_triangles(); n = len(me.loop_triangles); ech = o.matrix_world.to_scale().x
    if not n: return 0
    L = np.empty(n * 3, np.int64); me.loop_triangles.foreach_get("loops", L); mi = np.empty(n, np.int64); me.loop_triangles.foreach_get("material_index", mi)
    lv = np.empty(len(me.loops), np.int64); me.loops.foreach_get("vertex_index", lv); V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", V); V = V.reshape(-1, 3) * ech
    N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get("vector", N); N = N.reshape(-1, 3)
    U = np.zeros((len(me.loops), 2)); nomuv = me.uv_layers[0].name if me.uv_layers else None
    if nomuv: q = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get("uv", q); U = q.reshape(-1, 2)
    P = V[lv]; cle = np.concatenate([np.round(P, 4), np.round(N, 2), np.round(U, 5)], 1)
    ext = float((V.max(0) - V.min(0)).max()); poids = np.array([rad / ext] * 3 + [uv / ext] * 2, np.float32)
    F, Fm = [], []
    _, prem, inv = np.unique(cle, axis=0, return_index=True, return_inverse=True); inv = inv.reshape(-1); vp = P[prem].astype(np.float32); at = np.concatenate([N[prem], U[prem]], 1).astype(np.float32)
    for m in np.unique(mi):
        idx = inv[L.reshape(-1, 3)[mi == m].ravel()].astype(np.uint32); dest = np.zeros(len(idx), np.uint32)
        nm = me.materials[m].name if m < len(me.materials) and me.materials[m] else ""
        if _transparent(nm): F.append(idx.reshape(-1, 3).astype(np.int64)); Fm.append(np.full(len(idx) // 3, m)); continue      # décalques, vitres : intacts
        k = mo.simplify_with_attributes(dest, idx, np.ascontiguousarray(vp), np.ascontiguousarray(at), poids, target_index_count=int(len(idx) * cible) // 3 * 3, target_error=float(erreur), options=mo.SIMPLIFY_ERROR_ABSOLUTE)
        t = dest[:k].reshape(-1, 3).astype(np.int64); F.append(t); Fm.append(np.full(len(t), m))
    F = np.concatenate(F); Fm = np.concatenate(Fm); utiles, inv2 = np.unique(F.ravel(), return_inverse=True)
    pos, i3 = np.unique(np.round(vp[utiles], 4), axis=0, return_inverse=True); i3 = i3.reshape(-1); T = i3[inv2].reshape(-1, 3)
    bon = (T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2]); T, F, Fm = T[bon], F[bon], Fm[bon]
    nv = bpy.data.meshes.new(me.name + "_s"); nv.from_pydata((pos / ech).tolist(), [], T.tolist()); 
    for m in me.materials: nv.materials.append(m)
    if len(nv.polygons) != len(T): print("ALLEGE : faces perdues", o.name); return 0
    nv.polygons.foreach_set("material_index", Fm.astype(np.int32)); nv.polygons.foreach_set("use_smooth", np.ones(len(T), bool))
    if nomuv: nv.uv_layers.new(name=nomuv).data.foreach_set("uv", at[F.ravel(), 3:].astype(np.float32).ravel())
    nn = at[F.ravel(), :3].astype(float); nv.normals_split_custom_set(nn.tolist()); nv.update(); o.data = nv
    return av - tris(nv)


def decime(o, ratio):
    """Fusion d'arêtes de Blender (franchit les coutures UV, contrairement à simplifie), puis normales reprises sur la surface d'origine."""
    from mathutils.bvhtree import BVHTree
    from mathutils.interpolate import poly_3d_calc
    me = o.data; me.calc_loop_triangles(); T = [tuple(t.vertices) for t in me.loop_triangles]; L = [tuple(t.loops) for t in me.loop_triangles]
    V = [v.co.copy() for v in me.vertices]; cn = [Vector(c.vector) for c in me.corner_normals]; bvh = BVHTree.FromPolygons(V, T); fn = [t.normal.copy() for t in me.loop_triangles]
    m = o.modifiers.new("D", "DECIMATE"); m.ratio = ratio; m.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="D"); me = o.data; N = [None] * len(me.loops); diag = (Vector(o.bound_box[6]) - Vector(o.bound_box[0])).length
    for f in me.polygons:
        c = f.center
        for li in f.loop_indices:
            p = me.vertices[me.loops[li].vertex_index].co.lerp(c, .12); mieux = None
            for q, n, i, d in bvh.find_nearest_range(p, diag * .03) or []:
                s = d + (1 - fn[i].dot(f.normal)) * diag * .01
                if mieux is None or s < mieux[0]: mieux = (s, q, i)
            if mieux is None or fn[mieux[2]].dot(f.normal) < .2: N[li] = f.normal.copy(); continue
            q, i = mieux[1], mieux[2]; w = poly_3d_calc([V[k] for k in T[i]], q); n = sum((cn[l] * a for l, a in zip(L[i], w)), Vector()); N[li] = n.normalized() if n.length > 1e-6 else f.normal.copy()
    for f in me.polygons: f.use_smooth = True
    me.normals_split_custom_set([tuple(n) for n in N]); me.update()
