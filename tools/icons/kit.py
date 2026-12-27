# Small modelling kit over Blender: every part of the car is built from solids and photographed with the same light
import bpy, bmesh, math, sys
from mathutils import Vector, Matrix
PI=math.pi
def reset(size=320,samples=48):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s=bpy.context.scene; s.render.engine='CYCLES'; s.cycles.device='CPU'; s.cycles.samples=samples; s.cycles.use_denoising=True
    s.render.film_transparent=True; s.render.resolution_x=s.render.resolution_y=size; s.render.image_settings.file_format='PNG'; s.render.image_settings.color_mode='RGBA'
    s.view_settings.view_transform='AgX'; s.view_settings.look='AgX - Medium High Contrast'; s.view_settings.exposure=0.35
    s.cycles.max_bounces=6
    w=bpy.data.worlds.new('w'); s.world=w; w.use_nodes=True; n=w.node_tree.nodes; l=w.node_tree.links
    bg=n['Background']; tc=n.new('ShaderNodeTexCoord'); sep=n.new('ShaderNodeSeparateXYZ'); r=n.new('ShaderNodeValToRGB')
    r.color_ramp.elements[0].position=0.30; r.color_ramp.elements[0].color=(0.02,0.03,0.05,1); r.color_ramp.elements[1].position=0.95; r.color_ramp.elements[1].color=(0.75,0.85,1.0,1)
    m=n.new('ShaderNodeMapRange'); m.inputs[1].default_value=-1; l.new(tc.outputs['Generated'],sep.inputs[0]); l.new(sep.outputs[2],m.inputs[0]); l.new(m.outputs[0],r.inputs[0]); l.new(r.outputs[0],bg.inputs[0]); bg.inputs[1].default_value=0.8
    def area(loc,size,power,col):
        d=bpy.data.lights.new('a','AREA'); d.energy=power; d.size=size; d.color=col; o=bpy.data.objects.new('a',d); s.collection.objects.link(o); o.location=loc; o.rotation_euler=(Vector((0,0,0))-Vector(loc)).to_track_quat('-Z','Y').to_euler()
    area((-3.5,-4,5),2.5,520,(1,0.96,0.9)); area((5,-1.5,2.5),1.6,300,(0.75,0.86,1)); area((1,5,3.5),3,420,(1,0.78,0.55)); area((0,-6,-1),4,60,(0.8,0.9,1))
def mat(name,col,metal=1.0,rough=0.3,coat=0.0,emit=None,aniso=0.0):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*col,1); b.inputs['Metallic'].default_value=metal; b.inputs['Roughness'].default_value=rough; b.inputs['Coat Weight'].default_value=coat; b.inputs['Anisotropic'].default_value=aniso
    if emit: b.inputs['Emission Color'].default_value=(*emit,1); b.inputs['Emission Strength'].default_value=2.0
    return m
class M:
    def __init__(s):
        s.alu=mat('alu',(0.78,0.80,0.83),1,0.28); s.cast=mat('cast',(0.55,0.57,0.60),1,0.52); s.steel=mat('steel',(0.62,0.64,0.68),1,0.18); s.dark=mat('dark',(0.10,0.105,0.12),1,0.38)
        s.iron=mat('iron',(0.30,0.27,0.25),1,0.55); s.red=mat('red',(0.75,0.02,0.02),0.25,0.28,0.8); s.blue=mat('blue',(0.02,0.16,0.80),0.35,0.26,0.8); s.gold=mat('gold',(0.95,0.60,0.16),1,0.25)
        s.rubber=mat('rub',(0.025,0.025,0.028),0,0.62); s.black=mat('blk',(0.03,0.03,0.035),0.1,0.3,0.6); s.white=mat('wht',(0.85,0.85,0.85),0,0.35); s.copper=mat('cop',(0.85,0.35,0.16),1,0.28); s.yellow=mat('yel',(0.95,0.55,0.02),0.1,0.3,0.7)
        s.green=mat('grn',(0.03,0.45,0.12),0.1,0.35,0.5); s.burnt=mat('brn',(0.42,0.30,0.45),1,0.24); s.led=mat('led',(0.1,0.9,1),0,0.4,0,(0.1,0.8,1.0)); s.screen=mat('scr',(0.01,0.02,0.03),0,0.12,1.0)
        s.carbon=mat('cfr',(0.045,0.047,0.055),0.4,0.25,1.0)
def fin(o,m,bevel=0.0,seg=3,smooth=True):
    o.data.materials.clear(); o.data.materials.append(m)
    if smooth:
        for p in o.data.polygons: p.use_smooth=True
    if bevel>0:
        b=o.modifiers.new('b','BEVEL'); b.width=bevel; b.segments=seg; b.limit_method='ANGLE'; b.angle_limit=math.radians(35); b.harden_normals=False
    e=o.modifiers.new('e','EDGE_SPLIT'); e.split_angle=math.radians(38) ; 
    if bevel>0: o.modifiers.remove(e); wn=o.modifiers.new('n','WEIGHTED_NORMAL')
    return o
def axis_rot(ax): return {'x':(0,PI/2,0),'y':(PI/2,0,0),'z':(0,0,0)}[ax]
def cyl(r,h,loc=(0,0,0),ax='z',m=None,bevel=0.02,v=64,r2=None,rot=None):
    if r2 is None: bpy.ops.mesh.primitive_cylinder_add(vertices=v,radius=r,depth=h,location=loc,rotation=rot or axis_rot(ax))
    else: bpy.ops.mesh.primitive_cone_add(vertices=v,radius1=r,radius2=r2,depth=h,location=loc,rotation=rot or axis_rot(ax))
    return fin(bpy.context.object,m,bevel)
def box(d,loc=(0,0,0),m=None,bevel=0.03,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc,rotation=rot); o=bpy.context.object; o.scale=d; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); return fin(o,m,bevel)
def tor(R,r,loc=(0,0,0),ax='z',m=None,rot=None):
    bpy.ops.mesh.primitive_torus_add(major_radius=R,minor_radius=r,major_segments=96,minor_segments=24,location=loc,rotation=rot or axis_rot(ax)); return fin(bpy.context.object,m)
def lathe(profile,loc=(0,0,0),ax='z',m=None,steps=96,rot=None):
    me=bpy.data.meshes.new('l'); bm=bmesh.new(); vs=[bm.verts.new((r,0,z)) for r,z in profile]; es=[bm.edges.new((vs[i],vs[i+1])) for i in range(len(vs)-1)]
    bmesh.ops.spin(bm,geom=vs+es,axis=(0,0,1),cent=(0,0,0),steps=steps,angle=2*PI); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me)
    o=bpy.data.objects.new('l',me); bpy.context.scene.collection.objects.link(o); o.location=loc; o.rotation_euler=rot or axis_rot(ax); bpy.context.view_layer.objects.active=o; return fin(o,m)
def tube(points,r,m=None,cyclic=False,res=16,radii=None):
    c=bpy.data.curves.new('t','CURVE'); c.dimensions='3D'; c.bevel_depth=r; c.bevel_resolution=8; c.use_fill_caps=True; s=c.splines.new('NURBS' if len(points)>3 else 'POLY'); s.points.add(len(points)-1)
    for i,p in enumerate(points): s.points[i].co=(*p,1); s.points[i].radius=radii[i] if radii else 1
    s.use_cyclic_u=cyclic; s.use_endpoint_u=True; s.order_u=4; s.resolution_u=res
    o=bpy.data.objects.new('t',c); bpy.context.scene.collection.objects.link(o); c.materials.append(m)
    return o
def extrude(poly,h,loc=(0,0,0),m=None,bevel=0.02,rot=(0,0,0),holes=()):
    c=bpy.data.curves.new('x','CURVE'); c.dimensions='2D'; c.fill_mode='BOTH'; c.extrude=h/2; c.bevel_depth=bevel; c.bevel_resolution=3
    for pl in [poly,*holes]:
        s=c.splines.new('POLY'); s.points.add(len(pl)-1)
        for i,p in enumerate(pl): s.points[i].co=(p[0],p[1],0,1)
        s.use_cyclic_u=True
    o=bpy.data.objects.new('x',c); bpy.context.scene.collection.objects.link(o); o.location=loc; o.rotation_euler=rot; c.materials.append(m); return o
def ring(r,n=48,phase=0,c=(0,0)): return [(c[0]+r*math.cos(phase+2*PI*i/n),c[1]+r*math.sin(phase+2*PI*i/n)) for i in range(n)]
def gear(teeth,r,depth=0.09):
    out=[]
    for i in range(teeth):
        a=2*PI*i/teeth; w=2*PI/teeth
        for f,rr in ((0.0,r-depth),(0.22,r-depth),(0.34,r),(0.66,r),(0.78,r-depth)): out.append((rr*math.cos(a+f*w),rr*math.sin(a+f*w)))
    return out
def shoot(path,az=-35,el=24,fill=0.90):
    """Orthographic-ish camera that frames everything"""
    s=bpy.context.scene; dg=bpy.context.evaluated_depsgraph_get(); pts=[]
    for o in s.objects:
        if o.type in('MESH','CURVE'):
            ev=o.evaluated_get(dg); me=ev.to_mesh(); pts+=[o.matrix_world@v.co for v in me.vertices]; ev.to_mesh_clear()
    a=math.radians(az); e=math.radians(el); d=Vector((math.sin(a)*math.cos(e),-math.cos(a)*math.cos(e),math.sin(e)))
    q=(-d).to_track_quat('-Z','Y'); R=q.to_matrix(); rt=R@Vector((1,0,0)); up=R@Vector((0,1,0))
    xs=[p.dot(rt) for p in pts]; ys=[p.dot(up) for p in pts]; cx=(min(xs)+max(xs))/2; cy=(min(ys)+max(ys))/2; span=max(max(xs)-min(xs),max(ys)-min(ys))/fill
    cam=bpy.data.cameras.new('c'); cam.type='ORTHO'; cam.ortho_scale=span; o=bpy.data.objects.new('c',cam); s.collection.objects.link(o); o.rotation_euler=q.to_euler(); zc=sum((p.dot(d) for p in pts))/len(pts)
    o.location=rt*cx+up*cy+d*(zc+12); s.camera=o; s.render.filepath=path; bpy.ops.render.render(write_still=True)
