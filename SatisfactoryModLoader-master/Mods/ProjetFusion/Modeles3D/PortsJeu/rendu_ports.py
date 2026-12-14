import bpy, json, math, os, sys
sys.path.insert(0, "/home/claude/m3d/ports_jeu")
from mathutils import Vector, Matrix
import importlib.util
spec = importlib.util.spec_from_file_location("cp", "/home/claude/m3d/ports_jeu/cherche_ports.py")
src = open("/home/claude/m3d/ports_jeu/cherche_ports.py").read()
src = src[:src.index("results = {}")]          # seulement les définitions
exec(src)
RES = json.load(open(os.path.join(OUT, "ports_jeu.json")))
only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(MACHINES)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "OBJECT"
sc.display.shading.show_cavity = True
sc.render.resolution_x, sc.render.resolution_y = 520, 420
w = bpy.data.worlds.new("w"); sc.world = w
cam_data = bpy.data.cameras.new("c"); cam = bpy.data.objects.new("c", cam_data); sc.collection.objects.link(cam); sc.camera = cam; cam_data.clip_end = 100000; cam_data.lens = 30
for cls in only:
    for o in list(sc.objects):
        if o.type == "MESH": bpy.data.objects.remove(o)
    bp, parts = MACHINES[cls]
    V, F = build(parts)
    me = bpy.data.meshes.new(cls); me.from_pydata(V, [], F); me.update()
    ob = bpy.data.objects.new(cls, me); sc.collection.objects.link(ob); ob.color = (0.75, 0.75, 0.78, 1)
    r = RES.get(cls)
    if not r: continue
    # port : boîte simple (platine 72 x 72 sur 24 cm derrière le point) en rouge vif
    pv = Vector(r["pos"]); s = 1 if r["yaw"] == 0 else -1
    bpy.ops.mesh.primitive_cube_add(size=1, location=(pv.x - s * 12, pv.y, pv.z)); p = bpy.context.object; p.scale = (24, 72, 72); p.color = (1, 0.1, 0.05, 1)
    bpy.ops.mesh.primitive_cylinder_add(radius=40, depth=8, location=(pv.x, pv.y, pv.z), rotation=(0, math.pi / 2, 0)); p2 = bpy.context.object; p2.color = (1, 0.85, 0, 1)
    xs = [v[0] for v in V]; zs = [v[2] for v in V]; ys = [v[1] for v in V]
    size = max(max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs))
    for name, off in (("loin", Vector((s * size * 1.1, -size * 0.8, size * 0.6))), ("pres", Vector((s * 520, -260, 160)))):
        pos = (pv if name == "pres" else Vector(((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 3))) + off
        tgt = pv if name == "pres" else Vector(((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 3))
        cam.location = pos; cam.rotation_euler = (tgt - pos).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(OUT, f"{cls}_{name}.png"); bpy.ops.render.render(write_still=True)
print("FINI")
