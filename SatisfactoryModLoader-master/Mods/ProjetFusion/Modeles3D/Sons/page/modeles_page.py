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
    noms = [x.name if x else "" for x in me.materials]; garde = np.array([not (noms[k] if k < len(noms) else "").startswith(("Decal", "Verre", "ChampMagnetique")) for k in mi])   # sans les décalques
    A = np.zeros((n * 3, 11), np.int32); ech = 16 if np.abs(V).max() < 2000 else 7; A[:, :3] = np.round(V[T] * ech); A[:, 3:6] = np.round(N[L] * 100); A[:, 6:9] = np.repeat(np.round(C * 255), 3, 0); A = A[np.repeat(garde, 3)]
    U, inv = np.unique(A, axis=0, return_inverse=True); return U, inv.astype("<u4").ravel(), ech
def table():
    """pièces animées et effets de PFMachineFxTable.inl, en repère Blender (Y inversé)"""
    import re
    t = open(os.path.join(ICI, "..", "..", "..", "Source", "ProjetFusion", "Private", "MachineEffects", "PFMachineFxTable.inl"), encoding="utf-8").read(); R = {}
    nb = lambda x: [float(q) for q in re.findall(r"-?\d+\.?\d*", x)]; fl = lambda v: [v[0], -v[1], v[2]]
    for genre, nom, corps in re.findall(r"GPF(\w+?)_(\w+)\[\] = \{\n(.*?)\n\};", t, re.S):
        for li in corps.split("\n"):
            m = re.search(r'TEXT\("(?:SM_[A-Za-z]+(?:Mk\d)?_)?(\w+)"\)', li); v = nb(re.sub(r'TEXT\("[^"]*"\)', "", li)); o = R.setdefault(nom, {}).setdefault(genre, [])
            if genre == "Rotors": o.append([m[1], fl(v[:3]), fl(v[3:6]), v[6]])
            elif genre == "Pistons": o.append([m[1], fl(v[:3]), fl(v[3:6])] + v[6:9])
            elif genre == "Effects": o.append([m[1], fl(v[:3]), fl(v[3:6]), v[6]])
            elif genre == "ChaseLights": o.append([m[1], fl(v[:3]), -v[3], v[4], v[5:8], v[8]])
            elif genre == "Lights": o.append([fl(v[:3]), -v[3]])
            elif genre == "Blades": o.append([fl(v[:3]), -v[3], -v[4]])
    for nom, tps, queue in re.findall(r"GPFChase_(\w+) = \{ \w+, \d+, ([\d.]+)f, ([\d.]+)f \}", t): R[nom]["Chase"] = [float(tps), float(queue)]
    return R
if __name__ == "__main__":
    R = {}; AN = table()
    for nom in sorted(x for x in os.listdir(MA) if os.path.exists(os.path.join(MA, x, "SM_%s.fbx" % x))) + ["Radiateur", "ConvoyeurMagnetique"]:
        b = bytearray(); P = []; D3 = os.path.join(MA, ".."); an = os.path.join(MA, nom, "anim")
        F = {"Radiateur": [os.path.join(D3, "Radiateur", "v3", "SM_Radiateur%s.fbx" % q) for q in ("", "_Ventilateur")], "ConvoyeurMagnetique": [os.path.join(D3, "ConvoyeurMagnetique", "SM_ConvoyeurMagnetique.fbx")]}.get(nom) or \
            [os.path.join(MA, nom, "SM_%s.fbx" % nom)] + (sorted(os.path.join(an, x) for x in os.listdir(an) if x.endswith(".fbx")) if os.path.isdir(an) else [])
        for f in F:
            U, I, e = piece(f); P.append(dict(e=e, nom=os.path.basename(f)[3:-4].replace(nom + "_", ""), v=len(U), i=len(I), o=len(b)))
            b += U[:, :3].astype("<i2").tobytes(); b += b"\0" * (-len(b) % 4); b += U[:, 3:6].astype("i1").tobytes(); b += b"\0" * (-len(b) % 4); b += U[:, 6:9].astype("u1").tobytes(); b += b"\0" * (-len(b) % 4); b += I.tobytes()
        open(os.path.join(O, nom + ".bin"), "wb").write(b); R[nom] = P; print(nom, len(b) // 1024, "Ko", [(p["nom"], p["i"] // 3) for p in P])
    json.dump(R, open(os.path.join(O, "modeles.json"), "w")); json.dump(AN, open(os.path.join(O, "anim.json"), "w"))
