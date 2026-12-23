"""Modèles de la page d'écoute : python3 modeles_page.py <page>. Lit les FBX des machines, écrit <page>/modeles/<Machine>.bin
(positions en 1/16 cm, normales, couleurs simplifiées de la palette) et rend les pièces dans modeles.json. Repère Blender : Y inversé par rapport à Unreal."""
import bpy, numpy as np, json, sys, os
ICI = os.path.dirname(os.path.abspath(__file__)); MA = os.path.join(ICI, "..", "..", "Machines"); O = os.path.join(sys.argv[1], "modeles"); os.makedirs(O, exist_ok=True)
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
PAL = np.array([[(.93, .45, .12), (.60, .62, .66), (.16, .15, .17)], [(.36, .36, .72), (.42, .43, .45), (.70, .20, .18)], [(.70, .72, .75), (.13, .13, .14), (1, .93, .55)]])
def piece(p):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=p); o = [x for x in bpy.data.objects if x.type == "MESH" and not x.name.startswith("UCX")][0]
    me = o.data; me.calc_loop_triangles(); W = np.array(o.matrix_world) * 100; n = len(me.loop_triangles)
    V = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", V); V = V.reshape(-1, 3) @ W[:3, :3].T + W[:3, 3]
    T = np.empty(n * 3, int); me.loop_triangles.foreach_get("vertices", T); L = np.empty(n * 3, int); me.loop_triangles.foreach_get("loops", L)
    N = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get("vector", N); N = N.reshape(-1, 3) @ np.linalg.inv(W[:3, :3]); N /= np.linalg.norm(N, axis=1)[:, None] + 1e-12
    q = np.empty(len(me.loops) * 2); me.uv_layers[0].data.foreach_get("uv", q); m = q.reshape(-1, 2)[L].reshape(-1, 3, 2).mean(1) % 1
    C = PAL[np.clip(((1 - m[:, 1]) * 3).astype(int), 0, 2), np.clip((m[:, 0] * 3).astype(int), 0, 2)]
    pi = np.empty(n, int); me.loop_triangles.foreach_get("polygon_index", pi); mi = np.empty(len(me.polygons), int); me.polygons.foreach_get("material_index", mi); mi = mi[pi]
    noms = [x.name if x else "" for x in me.materials]; garde = np.array([not (noms[k] if k < len(noms) else "").startswith("Decal") for k in mi])   # sans les décalques
    A = np.zeros((n * 3, 11), np.int32); A[:, :3] = np.round(V[T] * 16); A[:, 3:6] = np.round(N[L] * 100); A[:, 6:9] = np.repeat(np.round(C * 255), 3, 0); A = A[np.repeat(garde, 3)]
    U, inv = np.unique(A, axis=0, return_inverse=True); return U, inv.astype("<u4").ravel()
R = {}
for nom in ("Accumulateur", "Refroidisseur", "ForeuseLaser"):
    b = bytearray(); P = []; an = os.path.join(MA, nom, "anim")
    for f in [os.path.join(MA, nom, "SM_%s.fbx" % nom)] + sorted(os.path.join(an, x) for x in os.listdir(an) if x.endswith(".fbx")):
        U, I = piece(f); P.append(dict(nom=os.path.basename(f)[3:-4].replace(nom + "_", ""), v=len(U), i=len(I), o=len(b)))
        b += U[:, :3].astype("<i2").tobytes(); b += b"\0" * (-len(b) % 4); b += U[:, 3:6].astype("i1").tobytes(); b += b"\0" * (-len(b) % 4); b += U[:, 6:9].astype("u1").tobytes(); b += b"\0" * (-len(b) % 4); b += I.tobytes()
    open(os.path.join(O, nom + ".bin"), "wb").write(b); R[nom] = P; print(nom, len(b) // 1024, "Ko", [(p["nom"], p["i"] // 3) for p in P])
json.dump(R, open(os.path.join(O, "modeles.json"), "w"))
