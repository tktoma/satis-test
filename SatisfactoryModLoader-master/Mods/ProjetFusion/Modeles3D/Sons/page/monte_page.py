"""Monte la page d'écoute : python3 monte_page.py <sons> <page>. Un mp3 par machine (ses 12 sons à la suite) + une planche d'icônes."""
import json,shutil,os,glob,wave,subprocess,numpy as np
from PIL import Image
import sys
ICI=os.path.dirname(os.path.abspath(__file__)); R=os.path.join(ICI,'..','..','Icones','')
SON,O=sys.argv[1:3]   # dossier de fabrique_sons.py, dossier de la page
L=json.load(open(SON+'/liste.json')); shutil.rmtree(O,ignore_errors=True); os.makedirs(O)
sp=Image.new('RGBA',(160*len(L),160))
for i,m in enumerate(L):
    p=R+'T_%s.png'%m['nom']; print(m['nom'],os.path.exists(p),end=' ')
    if os.path.exists(p): sp.paste(Image.open(p).convert('RGBA').resize((160,160),Image.LANCZOS),(i*160,0))
    P=[np.zeros(9600,'<i2')]; n=9600
    for x in m['sons']:
        w=wave.open('%s/%s/%02d.wav'%(SON,m['nom'],x['n'])); q=np.frombuffer(w.readframes(w.getnframes()),'<i2'); g=9600
        if x['genre']=='boucle': q2=np.concatenate([q[-g:],q,q[:g]]); x['d']=round((n+g)/48000,4)
        else: q2=np.concatenate([q,np.zeros(g,'<i2')]); x['d']=round(n/48000,4)
        P+=[q2,np.zeros(g,'<i2')]; n+=len(q2)+g
    os.makedirs(O+'/sons',exist_ok=True); subprocess.run(['ffmpeg','-y','-loglevel','error','-f','s16le','-ar','48000','-ac','1','-i','-','-c:a','libmp3lame','-b:a','112k',O+'/sons/%s.mp3'%m['nom']],input=np.concatenate(P).tobytes(),check=True)
    for s in m['sons']: [s.pop(k,None) for k in('sonie','crete','bandes','raccord')]
sp.save(O+'/icones.webp',quality=88); print(sp.size)
open(O+'/index.html','w').write(open(ICI+'/gabarit.html').read().replace('/*DATA*/',json.dumps(L,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')))
print(sum(len(f) for _,_,f in os.walk(O)),'fichiers')
