"""Render a catalogue view in one orthographic studio. Different display scales."""
import bpy,math
from math import cos,sin,radians
from mathutils import Vector,Matrix
from pathlib import Path
root=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
angle=radians(18)
for name,x,y,width,height,az in [('Kei',-5,3.28,7.28,4.91,47),('Train',4.45,3.28,9.55,4.87,59),
                                 ('Ferry',-4.83,-2.94,9.23,5.19,53),('Jet',4.86,-2.94,8.98,5.64,42)]:
 with bpy.data.libraries.load(str(root/(name+'.blend')),link=False) as (src,dst):
  dst.collections=[name+' | assembly']
 collection=dst.collections[0];scene.collection.children.link(collection)
 bpy.context.scene.frame_set(1)
 for ob in collection.objects:
  ob.animation_data_clear()
  ob.data.transform(ob.matrix_world)
  ob.matrix_world=Matrix.Identity(4)
 rot=Matrix.Rotation(radians(az-90),3,'Z')
 points=[rot@v.co for ob in collection.objects for v in ob.data.vertices]
 minz=min(p.z for p in points)
 px=[p.x for p in points];py=[p.y*sin(angle)+(p.z-minz)*cos(angle) for p in points]
 scale=min(width/(max(px)-min(px)),height/(max(py)-min(py)))
 offset=Vector((x-scale*(max(px)+min(px))/2,(y-scale*(max(py)+min(py))/2)/sin(angle),-scale*minz))
 for ob in collection.objects:
  ob.data.transform(Matrix.Translation(offset)@rot.to_4x4()@Matrix.Scale(scale,4))
quick=False
exec((root/'studio.py').read_text(encoding='utf8'))
studio('Fleet',[ob for ob in scene.objects if ob.type=='MESH'])
