"""Run Blender 4.5 in background with -P build.py -- [Kei Train Ferry Jet] [--quick]. Dimensions are metres."""
import bpy, bmesh, math, os, sys, json, functools
from math import sin, cos, radians, pi, sqrt
from mathutils import Matrix, Vector
from pathlib import Path
from collections import defaultdict
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root))
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
names=['Kei','Train','Ferry','Jet']
quick='--quick' in args
for folder in ['FBX','Preview']: (root/folder).mkdir(exist_ok=True)
palette={
 'Pearl':('f3f6f5',.20,.26),'Cream':('ffefd1',.12,.27),'Teal':('35898a',.34,.22),
 'Glass':('173246',.48,.14),'BlueGlass':('28506a',.46,.15),'Seal':('101924',.05,.36),
 'Tyre':('232732',.02,.63),'Graphite':('343e4a',.48,.35),'Aluminium':('adb8c1',.70,.32),
 'Chrome':('d4e0e5',.87,.18),'Steel':('62717e',.62,.34),'Roof':('c6cfd2',.24,.42),
 'Red':('d92939',.20,.26),'Amber':('ffa329',.16,.26),'Plate':('ffd446',.11,.34),
 'Green':('278356',.26,.27),'Lime':('b7d443',.16,.30),'Headlight':('e5faff',.28,.16),
 'Navy':('173153',.25,.27),'Sea':('138cac',.21,.28),'Hull':('9c382e',.16,.43),
 'Deck':('558487',.13,.58),'Orange':('ff6228',.15,.34),'Gold':('eca744',.28,.26),
 'Vinyl':('5f4436',.11,.46),'Crimson':('ad1834',.27,.24),'Ice':('81bbcd',.30,.21)}
palette.update({
 'Teal':('206d71',.52,.22),'Cream':('ecdfc6',.08,.27),'Pearl':('e8eae8',.07,.295),
 'Seal':('101319',.02,.4),'Tyre':('1d1e20',.01,.69),'Graphite':('33373b',.56,.39),
 'Chrome':('d8dbdc',.96,.145),'Steel':('6a7076',.81,.345),'Aluminium':('bbbdbf',.83,.355),
 'Glass':('172834',.61,.095),'BlueGlass':('203b45',.57,.117),'Glazing':('7897a4',.03,.08),
 'Tread':('101112',0,.79),'Rubber':('282a2a',.01,.54),'Brake':('655d54',.76,.36),
 'Headlight':('c2dde7',.4,.12),'Lens':('435269',.86,.08),'Copper':('b88250',.78,.29),
 'Cloth':('463f3c',.02,.83),'Rivet':('838589',.77,.36),'Hull':('812e28',.1,.53),
 'Red':('b21c29',.25,.237),'Navy':('11263f',.25,.3),'Deck':('426262',.12,.57)})
def srgb(h):
 return [((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in [0,2,4]]+[1.]
def mat(name):
 if name in materials:return materials[name]
 h,met,rough=palette[name]
 m=bpy.data.materials.new('M_V_'+name);m.use_nodes=True;m.diffuse_color=srgb(h)
 m.metallic=met;m.roughness=rough
 bs=m.node_tree.nodes.get('Principled BSDF')
 for k,v in [('Base Color',srgb(h)),('Metallic',met),('Roughness',rough)]:bs.inputs[k].default_value=v
 if name in ('Glass','BlueGlass','Teal','Red','Cream','Pearl'):bs.inputs['Coat Weight'].default_value=.32
 if name=='Headlight':
  bs.inputs['Emission Color'].default_value=srgb(h);bs.inputs['Emission Strength'].default_value=.45
 finish(m,bs,name,rough)
 materials[name]=m
 return m

def group(n):
 global g
 g=n
def mesh(v,f,m):
 vv,ff,mm=parts[g];i=len(vv);vv.extend(v)
 ff.extend(tuple(i+x for x in face) for face in f)
 mm.extend(m if isinstance(m,list) else [m]*len(f))
def finalize():
 obs=[]
 for part,(v,f,mm) in parts.items():
  data=bpy.data.meshes.new(part);data.from_pydata(v,[],f);data.update()
  bm=bmesh.new();bm.from_mesh(data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(data);bm.free()
  slots=list(dict.fromkeys(mm))
  for n in slots:data.materials.append(mat(n))
  idx={n:i for i,n in enumerate(slots)}
  data.polygons.foreach_set('material_index',[idx[n] for n in mm])
  data.polygons.foreach_set('use_smooth',[True]*len(mm))
  data.set_sharp_from_angle(angle=radians(46))
  ob=bpy.data.objects.new(part,data);collection.objects.link(ob);obs.append(ob)
  bpy.context.view_layer.objects.active=ob
  w=ob.modifiers.new('Face weighted normals','WEIGHTED_NORMAL');w.keep_sharp=True;w.weight=45
  bpy.ops.object.modifier_apply(modifier=w.name)
 return obs
@functools.lru_cache(None)
def cubegeo(size,r,n):
 bm=bmesh.new();bmesh.ops.create_cube(bm,size=1)
 for v in bm.verts:v.co=Vector([a*b for a,b in zip(v.co,size)])
 bm.normal_update()
 if r:bmesh.ops.bevel(bm,geom=list(bm.edges),affect='EDGES',offset=min(r,min(size)*.49),segments=n,profile=.5)
 bm.verts.index_update();out=([tuple(v.co) for v in bm.verts],[tuple(v.index for v in p.verts) for p in bm.faces]);bm.free()
 return out
def box(p,d,m,r=0,rot=None,n=3):
 v,f=cubegeo(tuple(d),r,n)
 if rot:
  from mathutils import Euler
  R=Euler(tuple(radians(a) for a in rot)).to_matrix()
  v=[R@Vector(q) for q in v]
 mesh([(x+p[0],y+p[1],z+p[2]) for x,y,z in v],f,m)
def bridge(rings,m):
 n=len(rings[0]);v=sum(rings,[]);f=[tuple(reversed(range(n)))]
 for i in range(len(rings)-1):
  for k in range(n):
   a=i*n+k;b=i*n+(k+1)%n
   f.append((a,b,b+n,a+n))
 f.append(tuple(range(len(v)-n,len(v))));mesh(v,f,m)
def cyl(a,b,r,m,n=16,r2=None):
 axis=Vector(b)-Vector(a);axis.normalize()
 u=axis.orthogonal().normalized();w=axis.cross(u)
 disk=[u*cos(k*2*pi/n)+w*sin(k*2*pi/n) for k in range(n)]
 bridge([[tuple(Vector(pt)+v*rad) for v in disk] for pt,rad in [(a,r),(b,r if r2==None else r2)]],m)
def rod(points,r,m,n=10):
 for a,b in zip(points,points[1:]):cyl(a,b,r,m,n)
def torus(p,axis,r,t,m,n=32,steps=10):
 z=Vector(axis).normalized();u=z.orthogonal().normalized();w=z.cross(u);v=[];f=[]
 for i in range(n):
  a=i*2*pi/n;d=u*cos(a)+w*sin(a)
  for k in range(steps):
   b=k*2*pi/steps;v.append(tuple(Vector(p)+d*(r+t*cos(b))+z*t*sin(b)))
   a0=i*steps+k;a1=i*steps+(k+1)%steps
   f.append((a0,a1,(a1+steps)%(steps*n),(a0+steps)%(steps*n)))
 mesh(v,f,m)
def rr(w,h,r,n=4):
 r=min(r,w*.499,h*.499)
 return [(sx*(w/2-r)+r*cos((i+j/n)*pi/2),sz*(h/2-r)+r*sin((i+j/n)*pi/2)) for i,(sx,sz) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]) for j in range(n+1)]
def panel(p,w,h,r,t,m,axis='y',slope=0):
 def pt(x,z,d):
  if axis=='y':return (p[0]+x,p[1]+d+slope*z,p[2]+z)
  if axis=='x':return (p[0]+d+slope*z,p[1]+x,p[2]+z)
  return (p[0]+x,p[1]+z,p[2]+d)
 bridge([[pt(x,z,d) for x,z in rr(w,h,r)] for d in [-t/2,t/2]],m)
def extr(poly,a,b,m,axis='y'):
 def pt(x,z,d):
  return (x,d,z) if axis=='y' else (d,x,z) if axis=='x' else (x,z,d)
 bridge([[pt(x,z,d) for x,z in poly] for d in [a,b]],m)
def ell(p,d,m,n=24,k=12):
 rings=[]
 for i in range(k+1):
  a=(i/k-.5)*(pi-.002)
  rings.append([(p[0]+d[0]*cos(a)*cos(t*2*pi/n),p[1]+d[1]*cos(a)*sin(t*2*pi/n),p[2]+d[2]*sin(a)) for t in range(n)])
 bridge(rings,m)
def label(txt,p,w,h,m,side=-1,front=False,ja=False,wrap=None):
 file='BIZ-UDGothicB.ttc' if ja else 'arialbd.ttf'
 if file not in fonts:fonts[file]=bpy.data.fonts.load('C:/Windows/Fonts/'+file)
 data=bpy.data.curves.new('lettering','FONT');data.body=txt;data.align_x='CENTER';data.align_y='CENTER'
 data.font=fonts[file];data.resolution_u=4;data.fill_mode='BOTH'
 ob=bpy.data.objects.new('glyphs',data);collection.objects.link(ob);bpy.context.view_layer.update()
 geom=ob.to_mesh()
 if wrap:
  bm=bmesh.new();bm.from_mesh(geom)
  bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.00001)
  bmesh.ops.subdivide_edges(bm,edges=list(bm.edges),cuts=3,use_grid_fill=True)
  bm.to_mesh(geom);bm.free()
 vs=[a.co[:] for a in geom.vertices]
 if not vs:raise ValueError(txt)
 x,y,_=zip(*vs);mx=(max(x)+min(x))/2;my=(max(y)+min(y))/2
 def pos(x,y,z):
  a=(x-mx)*w/(maxx-minx);b=(y-my)*h/(maxy-miny)
  if wrap:return wrap(p[0]-side*a,p[2]+b)
  return (p[0],p[1]+side*a,p[2]+b) if front else (p[0]-side*a,p[1],p[2]+b)
 maxx,minx=max(x),min(x);maxy,miny=max(y),min(y)
 mesh([pos(*v) for v in vs],[tuple(f.vertices) for f in geom.polygons],m)
 ob.to_mesh_clear();bpy.data.objects.remove(ob,do_unlink=True);bpy.data.curves.remove(data)
S=(-1,1)
def wheel(x,y,z,r,width,side,hub='Chrome',detail=True):
 s=side
 rotor('Wheel%02d'%len(rotors),(x,y,z),'Y',4,2*pi*r)
 def disc(a,b,rad,m,n=32):cyl((x,y+s*a,z),(x,y+s*b,z),rad,m,n)
 tyre(x,y,z,r,width,s)
 disc(-width*.40,width*.4,r*.77,'Tyre')
 off=width*.44
 disc(-off,off,r*.63,hub)
 disc(off,off+r*.021,r*.52,'Seal')
 disc(off+r*.021,off+r*.024,r*.456,'Brake')
 for rr0 in [.327,.391,.441]:torus((x,y+s*(off+r*.025),z),(0,1,0),rr0*r,r*.005,'Steel',36,5)
 disc(off,off+r*.046,r*.225,hub)
 torus((x,y+s*off,z),(0,1,0),r*.59,r*.043,hub)
 if detail:
  for i in range(5):
   for k in S:
    a=i*2*pi/5+.134*k
    box((x+.389*r*sin(a),y+s*(off+r*.066),z+.389*r*cos(a)),(.081*r,.077*r,.43*r),hub,.023*r,(0,math.degrees(a)+k*5,0))
  disc(off+r*.046,off+r*.099,r*.19,'Graphite')
  disc(off+r*.099,off+r*.114,r*.083,'Chrome')
  for i in range(5):
   a=i*pi*.4;xx=x+.13*r*sin(a);zz=z+.13*r*cos(a)
   cyl((xx,y+s*(off+r*.098),zz),(xx,y+s*(off+r*.114),zz),r*.032,'Chrome',6)
def build(name):
 global materials,parts,fonts,collection,model,rotors
 rotors={}
 model=name
 bpy.ops.wm.read_factory_settings(use_empty=True)
 materials={};parts=defaultdict(lambda:([],[],[]));fonts={}
 collection=bpy.data.collections.new(name+' | assembly');bpy.context.scene.collection.children.link(collection)
 group('Body')
 exec((root/(name+'.py')).read_text(encoding='utf8'),globals(),{})
 obs=finalize()
 print('BUILT',name,len(obs),sum(len(o.data.polygons) for o in obs),flush=True)
 rig(name,obs)
 for f in fonts.values():
  if not f.users:bpy.data.fonts.remove(f)
 studio(name,obs)
for file in ['studio.py','motion.py','finish.py']:
 exec((root/file).read_text(encoding='utf8'),globals())
for name in names:
 if name in args or not set(names)&set(args): build(name)
