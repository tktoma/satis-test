"""Rendu rapide (embree) d'un FBX pour comparer un modèle avant / après allègement : mêmes vues, même lumière, faces vues de dos non
affichées comme dans Unreal. compare() donne l'écart moyen de couleur (%), les pixels nettement différents (%) et l'écart de contour (%)."""
import bpy,numpy as np,math,os
from mathutils import Matrix
from embreex import rtcore_scene as rtcs
from embreex.mesh_construction import TriangleMesh
PAL=np.array([[(.93,.45,.12),(.72,.74,.78),(.1,.09,.1)],[(.42,.42,.8),(.5,.51,.5),(.8,.25,.22)],[(.75,.75,.75),(.12,.12,.12),(1,.95,.6)]])  # [ligne haut->bas][col]
class M: pass
def charge(p,tex=None,ech=100):
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=p)
    P=[];N=[];C=[];U=[]
    for o in [x for x in bpy.data.objects if x.type=='MESH' and not x.name.startswith('UCX')]:
        me=o.data; me.calc_loop_triangles(); mw=np.array(o.matrix_world)*ech; n=len(me.loop_triangles)
        V=np.empty(len(me.vertices)*3); me.vertices.foreach_get('co',V); V=V.reshape(-1,3)@mw[:3,:3].T+mw[:3,3]
        T=np.empty(n*3,int); me.loop_triangles.foreach_get('vertices',T); L=np.empty(n*3,int); me.loop_triangles.foreach_get('loops',L)
        cn=np.empty(len(me.loops)*3); me.corner_normals.foreach_get('vector',cn); cn=cn.reshape(-1,3)@np.linalg.inv(mw[:3,:3]); cn/=np.linalg.norm(cn,axis=1)[:,None]+1e-12
        uv=np.zeros((len(me.loops),2))
        if me.uv_layers: q=np.empty(len(me.loops)*2); me.uv_layers[0].data.foreach_get('uv',q); uv=q.reshape(-1,2)
        pi=np.empty(n,int); me.loop_triangles.foreach_get('polygon_index',pi); mi=np.empty(len(me.polygons),int); me.polygons.foreach_get('material_index',mi); mi=mi[pi]
        uvt=uv[L].reshape(-1,3,2); m=uvt.mean(1)%1; col=PAL[np.clip(((1-m[:,1])*3).astype(int),0,2),np.clip((m[:,0]*3).astype(int),0,2)].copy()
        noms=[x.name if x else '' for x in me.materials] or ['']
        for i,nm in enumerate(noms):
            if nm.startswith(('MI_Factory','MI_MyNew')): continue
            h=abs(hash(nm.split('.')[0]))if 0 else sum(ord(c)*(k+3) for k,c in enumerate(nm.split('.')[0]))
            col[mi==i]=np.array([(h*37%97)/97*.6+.2,(h*53%89)/89*.6+.2,(h*71%83)/83*.6+.2])
        P.append(V[T].reshape(-1,3,3)); N.append(cn[L].reshape(-1,3,3)); C.append(col); U.append(uvt)
    r=M(); r.P=np.concatenate(P); r.N=np.concatenate(N); r.C=np.concatenate(C); r.U=np.concatenate(U); r.tex=None
    if tex and os.path.exists(tex):
        im=bpy.data.images.load(tex); a=np.array(im.pixels[:],np.float32).reshape(im.size[1],im.size[0],-1)[:,:,:3]; r.tex=a
    r.sc=rtcs.EmbreeScene(); TriangleMesh(r.sc,r.P.astype(np.float32)); r.Ng=np.cross(r.P[:,1]-r.P[:,0],r.P[:,2]-r.P[:,0])
    r.mn=r.P.reshape(-1,3).min(0); r.mx=r.P.reshape(-1,3).max(0); return r
def image(r,oeil,cible,fov=50,res=(640,480)):
    oeil=np.array(oeil,float); f=np.array(cible,float)-oeil; f/=np.linalg.norm(f); dr=np.cross(f,[0,0,1.]); dr/=np.linalg.norm(dr); up=np.cross(dr,f)
    w,h=res; t=math.tan(math.radians(fov/2)); x,y=np.meshgrid((np.arange(w)+.5)/w*2-1,1-(np.arange(h)+.5)/h*2); D=(f+x[...,None]*t*dr+y[...,None]*t*h/w*up).reshape(-1,3); D/=np.linalg.norm(D,axis=1)[:,None]; D=D.astype(np.float32)
    O=np.broadcast_to(oeil,D.shape).astype(np.float32).copy(); act=np.arange(len(D)); prim=np.full(len(D),-1); uu=np.zeros(len(D)); vv=np.zeros(len(D)); dist=np.zeros(len(D))
    for _ in range(8):                                    # faces vues de dos : pas affichées, comme dans Unreal
        z=r.sc.run(O[act],D[act],query='INTERSECT',output=1); g=z['primID']; ok=g>=0; dos=np.zeros(len(act),bool); dos[ok]=np.einsum('ij,ij->i',r.Ng[g[ok]],D[act[ok]])>0
        a=act[ok&~dos]; prim[a]=g[ok&~dos]; uu[a]=z['u'][ok&~dos]; vv[a]=z['v'][ok&~dos]; dist[a]+=z['tfar'][ok&~dos]
        s=ok&dos
        if not s.any(): break
        O[act[s]]+=D[act[s]]*(z['tfar'][s][:,None]+.01); dist[act[s]]+=z['tfar'][s]+.01; act=act[s]
    im=np.full((len(D),3),(.42,.47,.55)); m=prim>=0; p=prim[m]; b=np.stack([1-uu[m]-vv[m],uu[m],vv[m]],1)[:,:,None]
    n=(r.N[p]*b).sum(1); n/=np.linalg.norm(n,axis=1)[:,None]+1e-9; c=r.C[p]
    if r.tex is not None:
        q=(r.U[p]*b).sum(1)%1; H,W=r.tex.shape[:2]; c=r.tex[(q[:,1]*H).astype(int)%H,(q[:,0]*W).astype(int)%W]
    l=np.array([.45,-.35,.82]); l/=np.linalg.norm(l); d=np.clip(n@l,0,1); hv=l-D[m]; hv/=np.linalg.norm(hv,axis=1)[:,None]; sp=np.clip((n*hv).sum(1),0,1)**30
    im[m]=c*(.35+.25*n[:,2:]*.5+.65*d[:,None])+.18*sp[:,None]; return np.clip(im,0,1).reshape(h,w,3),m.reshape(h,w)
def vues(r,res=(640,480),k=6,rel=1.55):
    c=(r.mn+r.mx)/2; R=np.linalg.norm(r.mx-r.mn)/2; L=[]
    for i in range(k):
        a=2*math.pi*i/k+.5; e=(.35,.75,.15,-.35)[i%4]; L.append((c+R*rel*1.35*np.array([math.cos(a)*math.cos(e),math.sin(a)*math.cos(e),math.sin(e)]),c))
    return L
def compare(a,b,V,res=(640,480),fov=50):
    out=[]
    for o,c in V:
        x,ma=image(a,o,c,fov,res); y,mb=image(b,o,c,fov,res); m=ma|mb; d=np.abs(x-y).max(2)
        out.append((d[m].mean()*100,(d[m]>.10).mean()*100,(ma^mb).sum()/m.sum()*100,x,y,d))
    return out
def ecart(A_,B_):
    x,ma=A_; y,mb=B_; m=ma|mb; d=np.abs(x-y).max(2); return (d[m].mean()*100,(d[m]>.10).mean()*100,(ma^mb).sum()/m.sum()*100)
def pire_carre(A_,B_,k=24):
    """Pire petit carré de l'image (contour %, couleur %) : attrape un détail abîmé (anneau, poignée) que les moyennes noient."""
    x,ma=A_; y,mb=B_; d=np.abs(x-y).max(2); h,w=d.shape; h=h//k*k; w=w//k*k; f=lambda a:a[:h,:w].astype(float).reshape(h//k,k,w//k,k).sum((1,3)); return f(ma^mb).max()/k/k*100,f(d>.2).max()/k/k*100
def planche(out,p):
    import cv2
    L=[np.hstack([o[3],o[4],np.repeat(np.clip(o[5]*3,0,1)[...,None],3,2)]) for o in out]; cv2.imwrite(p,(np.vstack(L)[:,:,::-1]*255).astype(np.uint8))
