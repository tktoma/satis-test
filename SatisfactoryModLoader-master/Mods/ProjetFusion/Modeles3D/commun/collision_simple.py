"""python3 collision_simple.py <Machine> … : Machines/<Nom>/SM_<Nom>.fbx -> Machines/<Nom>/collision/SM_<Nom>_Collision.fbx (24/12).

Forme de collision des grosses machines : la même surface que le modèle, à 9 cm près (99 % des points, 20 cm au pire), sans les pièces de moins
de 25 cm, avec 5 à 6 fois moins de triangles. Outils/pf_optimise.py la donne à SM_<Nom> (« Complex Collision Mesh ») : jusque-là, ces neuf
machines utilisaient leur modèle entier, jusqu'à 67 000 triangles à tester pour chaque pas du joueur.
À relancer après chaque changement du modèle."""
import bpy,bmesh,sys,os,numpy as np,time
from mathutils.bvhtree import BVHTree
from mathutils import Matrix
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','Machines')+os.sep
def samples(bm,n,rng):
    bmesh.ops.triangulate(bm,faces=bm.faces[:]); V=np.array([[v.co[:] for v in f.verts] for f in bm.faces]); A=np.linalg.norm(np.cross(V[:,1]-V[:,0],V[:,2]-V[:,0]),axis=1)/2
    i=rng.choice(len(V),n,p=A/A.sum()); r=rng.random((n,2)); m=r.sum(1)>1; r[m]=1-r[m]; return V[i,0]+(V[i,1]-V[i,0])*r[:,:1]+(V[i,2]-V[i,0])*r[:,1:]
def dist(P,tree): return np.array([ (lambda q:9. if q[3] is None else q[3])(tree.find_nearest(p)) for p in P])
def run(nom,lim=.09,angle=.09):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=next(f for f in (R+nom+'/SM_'+nom+'.fbx',R+'../'+nom+'/SM_'+nom+'.fbx') if os.path.exists(f)))
    o=[x for x in bpy.data.objects if x.type=='MESH' and not x.name.startswith('UCX')]; assert len(o)==1; o=o[0]
    for x in list(bpy.data.objects):
        if x is not o: bpy.data.objects.remove(x)
    ech=o.matrix_world.to_scale().x  # unités -> m
    bm=bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world)
    bmesh.ops.remove_doubles(bm,verts=bm.verts[:],dist=.003)
    n0=sum(len(f.verts)-2 for f in bm.faces)
    # pièces détachées de moins de 25 cm : boulons, voyants, petits détails
    seen=set(); kill=[]
    for v in bm.verts:
        if v in seen: continue
        st=[v]; seen.add(v); comp=[]
        while st:
            q=st.pop(); comp.append(q)
            for e in q.link_edges:
                w=e.other_vert(q)
                if w not in seen: seen.add(w); st.append(w)
        c=np.array([x.co[:] for x in comp]); d=np.sort(c.max(0)-c.min(0))
        if d[2]<.25 or (d[1]<.06): kill+=comp
    bmesh.ops.delete(bm,geom=kill,context='VERTS'); n1=sum(len(f.verts)-2 for f in bm.faces)
    ref=bm.copy(); rng=np.random.default_rng(1); PR=samples(ref,6000,rng); TR=BVHTree.FromBMesh(ref)
    bmesh.ops.dissolve_limit(bm,angle_limit=angle,verts=bm.verts[:],edges=bm.edges[:]); bmesh.ops.triangulate(bm,faces=bm.faces[:])
    base=bpy.data.meshes.new('b'); bm.to_mesh(base); n2=len(bm.faces)
    lo,hi=.02,1.; best=None
    for _ in range(9):
        r=(lo+hi)/2; ob=bpy.data.objects.new('t',base.copy()); bpy.context.collection.objects.link(ob); m=ob.modifiers.new('d','DECIMATE'); m.ratio=r
        e=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); b=bmesh.new(); b.from_mesh(e); nt=len(b.faces); T=BVHTree.FromBMesh(b)
        d1=dist(PR,T); d2=dist(samples(b,4000,rng),TR); w=max(np.percentile(d1,99),np.percentile(d2,99)); mx=max(d1.max(),d2.max())
        ok=w<lim and mx<.25
        if "-v" in sys.argv: print("  ",round(r,3),nt,round(w,3),round(mx,3))
        if ok: hi=r; best=(nt,w,mx,b)
        else: lo=r; b.free()
        bpy.data.objects.remove(ob)
    if best is None and angle>.02: return run(nom,lim,.02)          # surface courbe (tour) : fusion des faces plus prudente
    print(nom,n0,'->',n1,n2,best[:3] if best else None,flush=True)
    me=bpy.data.meshes.new('UPFCol'); best[3].to_mesh(me); me.materials.clear()
    for x in list(bpy.data.objects): bpy.data.objects.remove(x)
    ob=bpy.data.objects.new('SM_'+nom+'_Collision',me); bpy.context.collection.objects.link(ob); me.transform(Matrix.Scale(100,4))
    bpy.context.scene.unit_settings.system='METRIC'; bpy.context.scene.unit_settings.scale_length=.01
    ob.select_set(True); out=R+nom+'/collision'; os.makedirs(out,exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=out+'/SM_'+nom+'_Collision.fbx',use_selection=True,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',axis_forward='-Z',axis_up='Y',mesh_smooth_type='FACE',add_leaf_bones=False,bake_anim=False)
# 25/12 : le réservoir de froid, rangé hors de Machines/ (sa boîte pleine empêchait de prendre l'échelle), va dans Machines/ReservoirFroid/collision/.
for n in sys.argv[1:]:
    if n!="-v": run(n)
