import bpy, json, math
from mathutils import Vector
from mathutils.kdtree import KDTree
src = open("cherche_ports.py").read(); exec(src[:src.index("results = {}")])
for cls in ["Build_SmelterMk1_C","Build_FoundryMk1_C","Build_OilRefinery_C","Build_Packager_C","Build_HadronCollider_C","Build_AssemblerMk1_C","Build_OilPump_C","Build_ConstructorMk1_C","Build_MinerMk1_C"]:
    bp,parts=MACHINES[cls]
    pts=[Vector(c[2]) for c in BP.get(bp,[]) if c[2] and any(k in c[0] for k in ("Ladder","Power","Indicator"))]
    p,pos,yaw=parts[0]
    res=[]
    for off in (pos,(0,0,0),(-pos[0],-pos[1],pos[2])):
        for y in (0,180):
            V,F=build([(p,off,y)])
            kd=KDTree(len(V))
            for i,v in enumerate(V): kd.insert(Vector(v), i)
            kd.balance()
            res.append((round(sum(kd.find(q)[2] for q in pts)/len(pts)), off, y))
    res.sort(); print(cls, res[:3])
