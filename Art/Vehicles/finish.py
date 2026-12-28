def finish(m,bs,name,rough):
 nodes=m.node_tree.nodes
 link=m.node_tree.links.new
 if name=='Glazing':
  bs.inputs['Transmission Weight'].default_value=.92
  bs.inputs['IOR'].default_value=1.49
  bs.inputs['Base Color'].default_value=(.59,.77,.81,1)
  return
 if name in ('Teal','Cream','Pearl','Navy','Crimson','Green','Red','Hull'):
  bs.inputs['Coat Weight'].default_value=.58
  bs.inputs['Coat Roughness'].default_value=.14
 def node(kind,x,y):
  n=nodes.new(kind);n.location=(x,y);return n
 coord=node('ShaderNodeTexCoord',-1260,-180)
 scuff=node('ShaderNodeTexNoise',-820,-120)
 scuff.inputs['Scale'].default_value=12 if name not in ('Tyre','Cloth') else 110
 scuff.inputs['Detail'].default_value=4
 scuff.inputs['Roughness'].default_value=.68
 link(coord.outputs['Object'],scuff.inputs['Vector'])
 scale=node('ShaderNodeMapRange',-485,-110)
 amp=.035 if name in ('Glass','BlueGlass','Lens','Chrome') else .119
 scale.inputs['To Min'].default_value=rough-amp
 scale.inputs['To Max'].default_value=rough+amp
 link(scuff.outputs['Fac'],scale.inputs[0]);link(scale.outputs[0],bs.inputs['Roughness'])
 if name in ('Aluminium','Steel','Tyre','Rubber','Cloth','Deck','Hull','Graphite','Teal','Roof','Brake'):
  fine=node('ShaderNodeTexNoise',-808,-512)
  fine.inputs['Scale'].default_value=205 if name in ('Teal','Tyre','Cloth','Rubber') else 49
  fine.inputs['Detail'].default_value=2.5
  mul=node('ShaderNodeVectorMath',-1040,-550);mul.operation='MULTIPLY'
  mul.inputs[1].default_value=(1,1,26) if name in ('Aluminium','Steel') else (1,1,1)
  link(coord.outputs['Object'],mul.inputs[0]);link(mul.outputs[0],fine.inputs['Vector'])
  bump=node('ShaderNodeBump',-493,-496)
  bump.inputs['Strength'].default_value=.096 if name=='Teal' else .26
  bump.inputs['Distance'].default_value=.00038 if name!='Hull' else .002
  link(fine.outputs[0],bump.inputs['Height']);link(bump.outputs[0],bs.inputs['Normal'])

def tyre(x,y,z,r,width,s):
 # Radial section, rain channels and staggered sipes, around local Y.
 profile=[(-.31,.61),(-.476,.695),(-.5,.802),(-.443,.954),(-.362,.994)]
 for a in [-.22,-.074,.074,.22]:
  profile.extend([(a-.022,1),(a-.018,.979),(a+.018,.979),(a+.022,1)])
 profile+= [(.362,.994),(.443,.954),(.5,.802),(.482,.692),(.34,.61)]
 n=56
 v=[];f=[];m=[]
 for i,(d,h) in enumerate(profile):
  for j in range(n):
   a=2*pi*j/n;v.append((x+r*h*sin(a),y+width*d,z+r*h*cos(a)))
   b=(i+1)%len(profile);k=(j+1)%n
   f.append((i*n+j,i*n+k,b*n+k,b*n+j))
   m.append('Tread' if h==.979 else 'Tyre')
 mesh(v,f,m)
 for k in S:
  for i in range(52):
   a=2*pi*(i+.14*k)/52
   # Shoulder grooves.
   p=[]
   for dd,rr0,dt in [(.366,.995,0),(.366,.995,.013),(.438,.959,.036),(.438,.959,.021)]:
    p.append((x+rr0*r*sin(a+dt),y+width*k*dd,z+rr0*r*cos(a+dt)))
   mesh(p,[(0,1,2,3)],'Tread')
 for rr0,dd in [(.728,.499),(.844,.497),(.872,.487)]:
  torus((x,y+width*s*dd,z),(0,1,0),rr0*r,r*.005,'Rubber',48,6)
 # rubber balance mark and valve
 cyl((x+r*.778,y+s*.494*width,z),(x+r*.778,y+s*.51*width,z),.012*r,'Plate',10)
 cyl((x+.2*r,y+s*.43*width,z+.491*r),(x+.2*r,y+s*.545*width,z+.491*r),.016*r,'Seal',10)
