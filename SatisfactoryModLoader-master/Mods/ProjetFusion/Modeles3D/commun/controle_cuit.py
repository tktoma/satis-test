"""Contrôle des modèles tels qu'ils partent dans le jeu (après import, réduction et cuisson par Alpakit).
1. PC : Mods/ProjetFusion/Saved/Cooked/Windows/FactoryGame/Mods/ProjetFusion/Content/Buildings/<Nom> ; 2. PFExtract avec PF_LIBRE=1 (fichiers cuits
hors archive) et PF_LODS=1 : maillages <filtre> /tmp/cuitobj (un dossier par niveau de détail) ; 3. python3 controle_cuit.py <mode> <sortie>
mode : loco0-2 (locomotive en pièces), loin0-2 (modèle d'une pièce), <Nom>:<niveau>. Faces vues de dos invisibles comme en jeu ; ENVERS doit rester sous 0,1 %."""
import sys, os, json, math, random
ICI=os.path.dirname(os.path.abspath(__file__))
import bpy; from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
O='/tmp/cuitobj'; MODE=sys.argv[1]; OUT=sys.argv[2]; os.makedirs(OUT,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene
COUL={}
def mat(nom,jeu):
    k=(nom,jeu)
    if k in COUL: return COUL[k]
    m=bpy.data.materials.new(nom); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; so=nt.nodes['Material Output']
    if 'Glass' in nom: b.inputs['Base Color'].default_value=(.02,.03,.045,1); b.inputs['Roughness'].default_value=.1
    elif 'Decal' in nom: b.inputs['Base Color'].default_value=(.15,.12,.02,1)
    else:
        a=nt.nodes.new('ShaderNodeVertexColor'); a.layer_name='c'; nt.links.new(a.outputs[0],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.6
    g=nt.nodes.new('ShaderNodeNewGeometry'); t=nt.nodes.new('ShaderNodeBsdfTransparent'); x=nt.nodes.new('ShaderNodeMixShader')
    nt.links.new(g.outputs['Backfacing'],x.inputs[0]); nt.links.new(b.outputs[0],x.inputs[1]); nt.links.new(t.outputs[0],x.inputs[2]); nt.links.new(x.outputs[0],so.inputs[0]); COUL[k]=m; return m
import colorsys
def lit(nom,lod):
    V,N,T,F,M=[],[],[],[],[]; cur=''
    for l in open('%s/LOD%d/%s.obj'%(O,lod,nom)):
        p=l.split()
        if not p: continue
        if p[0]=='v': V.append((float(p[1]),-float(p[2]),float(p[3])))
        elif p[0]=='vn': N.append(Vector((float(p[1]),-float(p[2]),float(p[3]))))
        elif p[0]=='vt': T.append((float(p[1]),float(p[2])))
        elif p[0]=='usemtl': cur=p[1]
        elif p[0]=='f': F.append([int(q.split('/')[0])-1 for q in p[1:4]]); M.append(cur)
    # sens : normale géométrique accordée aux normales de sommet en majorité → sens du jeu
    s=0
    for f in F:
        a,b,c=(Vector(V[i]) for i in f); s+=1 if (b-a).cross(c-a).dot(N[f[0]])>0 else -1
    if s<0: F=[f[::-1] for f in F]
    acc=sum(1 for f in F if (Vector(V[f[1]])-Vector(V[f[0]])).cross(Vector(V[f[2]])-Vector(V[f[0]])).dot(N[f[0]]+N[f[1]]+N[f[2]])<0)
    print(nom,'LOD',lod,'triangles',len(F),'normales contraires au sens de la face',acc)
    me=bpy.data.meshes.new(nom); me.from_pydata(V,[],F); ms=sorted(set(M))
    for m in ms: me.materials.append(mat(m,1))
    me.polygons.foreach_set('material_index',[ms.index(m) for m in M])
    c=me.color_attributes.new('c','FLOAT_COLOR','POINT'); q=[]
    for u,v in T:
        k=(round(u*16)*7+round(v*16)*3)%23/23; r=colorsys.hsv_to_rgb(k,.45,.75); q+=[*r,1]
    c.data.foreach_set('color',q); me.update(); return me
def pose(me,M): o=bpy.data.objects.new(me.name,me); sc.collection.objects.link(o); o.matrix_world=M; return o
objs=[]
if MODE.startswith('loco'):
    lod=int(MODE[4:] or 0); objs.append(pose(lit('SM_LocomotiveMk2_Caisse',lod),Matrix()))
    P=json.load(open(os.path.join(ICI,'..','Machines','LocomotiveMk2','pieces.json'))); C={}
    for p in P:
        n='SM_LocomotiveMk2_'+p['piece']
        if n not in C: C[n]=lit(n,0)
        f=lambda v: Vector((v[0],-v[1],v[2])); z=f(p['z']).normalized(); x=f(p['x']); x=(x-z*x.dot(z)).normalized(); y=z.cross(x)   # miroir : mêmes axes que matrice() du modèle
        M=Matrix((x,y,z)).transposed().to_4x4(); M.translation=f(p['pos']); objs.append(pose(C[n],M))
elif MODE.startswith('loin'): objs.append(pose(lit('SM_LocomotiveMk2',int(MODE[4:] or 0)),Matrix()))
else:
    n,lod=MODE.split(':'); objs.append(pose(lit('SM_'+n,int(lod)),Matrix()))
bpy.context.view_layer.update()
V,F,NO=[],[],[]
for o in objs:
    n0=len(V); V+=[o.matrix_world@v.co for v in o.data.vertices]
    for q in o.data.polygons:
        if 'Decal' in o.data.materials[q.material_index].name: continue
        F.append(tuple(n0+i for i in q.vertices)); NO.append(o.name)
T=BVHTree.FromPolygons(V,F); mn=Vector([min(v[i] for v in V) for i in range(3)]); mx=Vector([max(v[i] for v in V) for i in range(3)]); c0=(mn+mx)/2; R=(mx-mn).length
random.seed(1); tot=0; vus={}
for _ in range(200000):
    a=random.uniform(0,2*math.pi); h=random.uniform(-.3,.95); q=math.sqrt(1-h*h); d=Vector((q*math.cos(a),q*math.sin(a),h)); c=Vector([random.uniform(mn[i],mx[i]) for i in range(3)])
    l,nn,i,_d=T.ray_cast(c+d*R*1.5,-d)
    if l is None: continue
    tot+=1
    if nn.dot(-d)>.02: k=(NO[i],)+tuple(int(round(v/100)*100) for v in l); vus[k]=vus.get(k,0)+1
print('ENVERS',MODE,sum(vus.values()),'sur',tot,'(%.2f %%)'%(100*sum(vus.values())/tot)); [print('   ',k,v) for k,v in sorted(vus.items(),key=lambda e:-e[1])[:6]]
w=bpy.data.worlds.new('w'); sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(1,.1,.9,1); w.node_tree.nodes['Background'].inputs[1].default_value=.8
L=bpy.data.lights.new('s','SUN'); L.energy=3; so=bpy.data.objects.new('s',L); so.rotation_euler=(.9,.2,.6); sc.collection.objects.link(so)
sc.render.engine='CYCLES'; sc.cycles.samples=8; sc.cycles.transparent_max_bounces=32; sc.cycles.use_denoising=False; sc.render.resolution_x,sc.render.resolution_y=800,500; sc.view_settings.view_transform='Standard'
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera=cam; cam.data.lens=35; cam.data.clip_end=1e6
VV=[('face',(1040,0,330),(0,0,330)),('avant',(1500,-1250,720),(0,0,330)),('arriere',(-1700,-1150,900),(0,0,330))] if MODE[:4] in('loco','loin') else [('a',c0+Vector((.75,-.85,.35))*R*.8,c0),('b',c0+Vector((-.75,.85,.35))*R*.8,c0)]
for n,p,t in VV:
    cam.location=p; cam.rotation_euler=(Vector(t)-Vector(p)).to_track_quat('-Z','Y').to_euler(); sc.render.filepath='%s/%s_%s.png'%(OUT,MODE.replace(':','_'),n); bpy.ops.render.render(write_still=True)
