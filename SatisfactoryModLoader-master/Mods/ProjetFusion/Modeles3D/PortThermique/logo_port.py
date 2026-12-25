"""Logo lumineux des ports thermiques (2026-12-25, demande de tktoma) : demi-flocon bleu à gauche, demi-flamme orange à droite.
Dessin en cm, centré, dans un cercle de rayon 7,5. Matériaux « LogoFroid » et « LogoChaud » : instances de M_PFEffetCable (non éclairé,
additif) créées par Outils/pf_logo_port.py, visibles aussi la nuit."""
import math, numpy as np
from shapely.geometry import Polygon, LineString, box, Point
from shapely.ops import unary_union
from shapely import affinity
def bez(*P,n=24):
    P=np.array(P,float); t=np.linspace(0,1,n)[:,None]; return ((1-t)**3*P[0]+3*(1-t)**2*t*P[1]+3*(1-t)*t**2*P[2]+t**3*P[3])[:-1]
def flocon(R=7.0,e=.55):
    """Trois branches entières à gauche (120, 180 et 240°), une par une avec deux barbes."""
    L=[]
    for deg in (120,180,240):
        a=math.radians(deg); d=np.array((math.cos(a),math.sin(a))); o=np.array((-G-.2,0)); L.append(LineString([tuple(o),tuple(o+d*(R-.7))]))
        for s in(-1,1):
            b=a+s*math.radians(50); q=o+d*3.3; L.append(LineString([tuple(q+2.5*np.array((math.cos(b),math.sin(b)))),tuple(q)]))
    return unary_union([l.buffer(e,cap_style=2,join_style=1) for l in L]+[Point(-G,0).buffer(1.35)])
G=.55
def bicolore():
    g=box(-9,-9,-G,9); d=box(G,-9,9,9); return flocon().intersection(g), flamme_large().intersection(d)
def flamme_large():
    # demi-flamme de droite : même hauteur que le flocon, ventre plus large
    S=[((0,7.4),(1.6,5.6),(1.2,4.2),(2.6,2.7)),((2.6,2.7),(3.0,3.3),(3.1,3.9),(3.0,4.7)),((3.0,4.7),(5.2,3.0),(6.4,.8),(6.2,-1.6)),((6.2,-1.6),(6.0,-4.7),(3.4,-6.9),(0,-6.9))]
    ext=Polygon(list(np.vstack([bez(*s) for s in S]))+[(0,-6.9)]).buffer(0)
    I=[((0,.6),(1.4,-.6),(3.2,-1.6),(3.1,-3.3)),((3.1,-3.3),(3.0,-4.7),(1.6,-5.4),(0,-5.4))]
    return ext.difference(Polygon(list(np.vstack([bez(*s) for s in I]))+[(0,-5.4)]).buffer(0))


def triangles(geo, tol=.03):
    """[(points 2D, triangles)] d'une forme shapely."""
    import shapely
    T = shapely.constrained_delaunay_triangles(geo.simplify(tol)); S, F = {}, []
    for g in T.geoms:
        c = list(g.exterior.coords)[:3]
        if Polygon(c).exterior.is_ccw is False: c.reverse()
        F.append([S.setdefault((round(x, 4), round(y, 4)), len(S)) for x, y in c])
    return list(S), F


def pose(centre, parts):
    """Pose le logo face à +X (gauche vue de face = -Y de Blender)."""
    import bpy
    for nom, geo, rgb in zip(("LogoFroid", "LogoChaud"), bicolore(), ((.05, .8, 1), (1, .25, .02))):
        P2, F = triangles(geo)
        me = bpy.data.meshes.new(nom); me.from_pydata([(centre[0], centre[1] + x, centre[2] + y) for x, y in P2], [], F)
        uv = me.uv_layers.new(name="UVMap")
        for l in me.loops: uv.data[l.index].uv = [c / 16 + .5 for c in P2[l.vertex_index]]
        m = bpy.data.materials.new(nom); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]          # aperçu seulement
        b.inputs["Base Color"].default_value = (0, 0, 0, 1); b.inputs["Emission Color"].default_value = (*rgb, 1); b.inputs["Emission Strength"].default_value = 2
        me.materials.append(m); o = bpy.data.objects.new(nom, me); bpy.context.scene.collection.objects.link(o); parts.append(o)
