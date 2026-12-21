"""Project Assembly du jeu avec son animation de lancement (SK_PA + PA_Launch01_0-1200 / _1200-3350).
Données : PFExtract « squelette » (pièces rigides os_<i>.obj, squelette.json, anim.bin), repère Unreal en cm.
charge(dossier, parent, echelle, materiaux) -> PA ; PA.pose(t) place chaque pièce à l'instant t (secondes,
0 à ~111,6 s), PA.os_monde(nom, t) donne la matrice (repère Blender, avant le parent) d'un os (les os « Effect »
servent de repères pour les effets).
"""
import os, json, struct
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

S = Matrix.Diagonal((1, -1, 1, 1))          # Unreal (main gauche) <-> Blender

def mat_ue(pos, quat, ech):
    q = Quaternion((quat[3], quat[0], quat[1], quat[2]))
    return Matrix.Translation(Vector(pos)) @ q.to_matrix().to_4x4() @ Matrix.Diagonal((*ech, 1))

class PA:
    def __init__(self, dossier, parent=None, echelle=1.0, materiaux=None):
        self.d = json.load(open(os.path.join(dossier, "squelette.json")))
        self.os = self.d["os"]; nb = len(self.os)
        raw = np.fromfile(os.path.join(dossier, "anim.bin"), dtype=np.float32)
        self.anim = raw.reshape(-1, nb, 10)
        self.nf = self.anim.shape[0]
        self.ips = self.d["animations"][0]["ips"]
        self.index = {o["nom"]: i for i, o in enumerate(self.os)}
        self.bind_inv = [(S @ mat_ue(o["pos"], o["quat"], o["echelle"]) @ S).inverted() for o in self.os]
        self.racine = bpy.data.objects.new("PA_jeu", None); bpy.context.scene.collection.objects.link(self.racine)
        self.racine.parent = parent; self.racine.scale = (echelle,) * 3
        self.pieces = {}
        for i, o in enumerate(self.os):
            p = os.path.join(dossier, "os_%d.obj" % i)
            if not os.path.exists(p): continue
            avant = set(bpy.data.objects)
            bpy.ops.wm.obj_import(filepath=p, forward_axis="Y", up_axis="Z")
            ob = [q for q in bpy.data.objects if q not in avant and q.type == "MESH"][0]
            me = ob.data
            garde = [(me.corner_normals[li].vector.x, -me.corner_normals[li].vector.y, me.corner_normals[li].vector.z)
                     for li in range(len(me.loops))]
            for v in me.vertices: v.co.y = -v.co.y
            me.normals_split_custom_set(garde)
            ob.name = "PA_" + o["nom"]; ob.parent = self.racine
            ob.matrix_parent_inverse = Matrix.Identity(4)
            if materiaux:
                for k, m in enumerate(me.materials):
                    me.materials[k] = materiaux(o["nom"], m.name if m else "")
            self.pieces[i] = ob

    def image(self, t):
        f = max(0.0, min(self.nf - 1.0, t * self.ips))
        i0 = int(f); i1 = min(i0 + 1, self.nf - 1); a = f - i0
        return i0, i1, a

    def comp(self, i, t):
        i0, i1, a = self.image(t)
        A = self.anim[i0, i]; B = self.anim[i1, i]
        pos = A[0:3] * (1 - a) + B[0:3] * a
        qa = Quaternion((A[6], A[3], A[4], A[5])); qb = Quaternion((B[6], B[3], B[4], B[5]))
        q = qa.slerp(qb, a)
        ech = A[7:10] * (1 - a) + B[7:10] * a
        return S @ (Matrix.Translation(Vector(pos)) @ q.to_matrix().to_4x4() @ Matrix.Diagonal((*ech, 1))) @ S

    def pose(self, t):
        for i, ob in self.pieces.items():
            ob.matrix_basis = self.comp(i, t) @ self.bind_inv[i]

    def cle(self, frame, t):
        self.pose(t)
        for ob in self.pieces.values():
            ob.keyframe_insert("location", frame=frame); ob.keyframe_insert("rotation_quaternion" if ob.rotation_mode == "QUATERNION" else "rotation_euler", frame=frame)
            ob.keyframe_insert("scale", frame=frame)

    def os_monde(self, nom, t):
        """matrice de l'os dans le repère du parent de la PA (échelle comprise)."""
        return self.racine.matrix_basis @ self.comp(self.index[nom], t)
