"""Render close-ups from the animated blends into the project's Saved directory."""
import bpy,math,sys
from pathlib import Path
from mathutils import Vector
root=Path(__file__).resolve().parent
out=root.parents[1]/'Saved'/'TransportFrames'
out.mkdir(exist_ok=True)
test='--test' in sys.argv
prefs=bpy.context.preferences.addons['cycles'].preferences
prefs.compute_device_type='OPTIX';prefs.refresh_devices()
for d in prefs.devices:d.use=d.type=='OPTIX'
def cube(pos,size,col):
 bpy.ops.mesh.primitive_cube_add(size=1,location=pos);ob=bpy.context.object
 ob.scale=size;ob.data.materials.append(col)
 return ob
def paint(n,c,metal=0):
 m=bpy.data.materials.new(n);m.diffuse_color=(*c,1);m.roughness=.46;m.metallic=metal;return m
for seq,(name,aim,eye1,eye2,w1,w2) in enumerate([
 ('Kei',(.81,-.54,.417),(3.86,-5.24,1.553),(.89,-5.34,1.04),4.48,2.23),
 ('Train',(6.914,-1.031,.944),(10.62,-12.44,2.41),(6.18,-12.02,1.664),6.74,4.85),
 ('Ferry',(-22.891,-3.09,-1.78),(-27.21,-10.96,-1.609),(-29.45,-10.85,-2.238),4.71,4.06),
 ('Jet',(4.84,-5.68,1.788),(12.58,-11.69,2.93),(14.67,-7.16,2.01),6.51,4.956)]):
 bpy.ops.wm.open_mainfile(filepath=str(root/(name+'.blend')))
 scene=bpy.context.scene;cam=scene.camera
 scene.render.use_persistent_data=True
 scene.render.resolution_x=960;scene.render.resolution_y=540;scene.render.resolution_percentage=100
 scene.render.image_settings.file_format='PNG';scene.cycles.samples=6;scene.cycles.device='GPU'
 scene.render.use_motion_blur=True;scene.render.motion_blur_shutter=.19
 cam.data.type='PERSP'
 cam.data.clip_start=.025
 floor=bpy.data.objects['Backdrop'];floor.data.materials[0].diffuse_color=(.082,.094,.109,1)
 if name=='Ferry':
  floor.location.z=-1.11
  light=bpy.data.lights.new('Bounce','AREA');light.energy=358;light.size=2.6
  ob=bpy.data.objects.new('Bounce',light);scene.collection.objects.link(ob);ob.location=(-25,-6,-1.86)
  ob.rotation_euler=(Vector(aim)-ob.location).to_track_quat('-Z','Y').to_euler()
 if name in ('Train','Kei','Jet'):
  moving=[]
  if name=='Train':
   floor.location.z=-.323
   metal=paint('Polished track',(.254,.263,.279),.84);wood=paint('Sleepers',(.119,.095,.074))
   for s in [-1,1]:
    for z,w,h in [(-.045,.108,.09),(-.130,.048,.084),(-.182,.201,.032)]:
     cube((0,s*.86,z),(45,w,h),metal)
   for i in range(-9,36):moving.append(cube((i*.68,0,-.254),(.235,2.71,.133),wood))
   speed=2*math.pi*.424*.75
  else:
   color=paint('Lane markings',(.559,.569,.58))
   speed=2*math.pi*(.285 if name=='Kei' else .584)
   for i in range(-6,12):
    moving.append(cube((i*2.85,-1.389 if name=='Kei' else -8.593,.001), (1.327,.086,.002),color))
  for ob in moving:
   ob.keyframe_insert(data_path='location',frame=1)
   ob.location.x-=speed*2;ob.keyframe_insert(data_path='location',frame=61)
   for f in ob.animation_data.action.fcurves:
    for k in f.keyframe_points:k.interpolation='LINEAR'
 for frame,eye,width in [(1,eye1,w1),(60,eye2,w2)]:
  cam.location=eye;ray=Vector(aim)-Vector(eye)
  cam.rotation_euler=ray.to_track_quat('-Z','Y').to_euler()
  cam.data.lens=36*ray.length/width
  cam.data.keyframe_insert(data_path='lens',frame=frame)
  for prop in ['location','rotation_euler']:cam.keyframe_insert(data_path=prop,frame=frame)
 scene.frame_end=60;scene.render.filepath=str(out/(str(seq)+'_'))
 if test:
  scene.frame_set(31);scene.render.filepath=str(out/(name+'.png'));bpy.ops.render.render(write_still=True)
 else:bpy.ops.render.render(animation=True)
