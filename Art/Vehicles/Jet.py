def make_Jet():
 # Hinode Air, fictional 37 m short-haul twin. Parametric fuselage stations.
 group('Pressure hull')
 stations=[(-18.82,.085,.121,4.618),(-18.32,.281,.307,4.58),(-17,.609,.572,4.55),
  (-15.24,1.044,.972,4.401),(-13.3,1.461,1.436,4.2),(-11.17,1.829,1.821,4.011),
  (-9.015,1.963,1.984,3.934),(11.44,1.963,1.984,3.934),(13.545,1.928,1.949,3.931),
  (14.791,1.841,1.847,3.894),(15.572,1.717,1.732,3.83),(16.341,1.535,1.459,3.689),
  (17.03,1.269,1.205,3.562),(17.73,.915,.872,3.491),(18.233,.567,.558,3.464),
  (18.462,.298,.327,3.452),(18.544,.063,.072,3.452)]
 def dims(x):
  for a,b in zip(stations,stations[1:]):
   if a[0]<=x<=b[0]:
    f=(x-a[0])/(b[0]-a[0]);return [a[i]*(1-f)+b[i]*f for i in [1,2,3]]
  raise ValueError(x)
 def section(x,a,s=1,add=0):
  w,h,z=dims(x)
  return (x,s*(w+add)*cos(a),z+(h+add)*sin(a))
 def surface(x,z,s,add=.019):
  w,h,cen=dims(x);return(x,s*(w*sqrt(max(0.,1-((z-cen)/h)**2))+add),z)
 bridge([[section(x,k*pi/36) for k in range(72)] for x,*_ in stations],'Pearl')
 cyl((-18.82,0,4.618),(-18.95,0,4.618),.12,'Steel',20,.105)
 cyl((-18.951,0,4.618),(-18.961,0,4.618),.086,'Seal')
 def patch(grid,m):
  cols=len(grid[0]);faces=[]
  for i in range(len(grid)-1):
   for j in range(cols-1):
    a=i*cols+j
    faces.append((a,a+1,a+cols+1,a+cols))
  mesh(sum(grid,[]),faces,m)
 def pane(x,z,w,h,r,s,d,m):
  # Break up the decal into strips to keep doors and glass flush with the round skin.
  rows=[]
  for i in range(15):
   v=(i/7-1)*h*.5;dx=w/2-r+sqrt(max(0,r*r-max(0,abs(v)-h/2+r)**2))
   rows.append([surface(x+j*dx,z+v,s,d) for j in [-1,0,1]])
  patch(rows,m)
 def stripe(x):
  return -.372+.846*max(0,(-x-5)/11)**1.76
 for s in S:
  group('Livery '+str(s))
  steps=[-16.124+i*.25 for i in range(133)]
  steps+= [x for x,*_ in stations if -16.124<x<16.875];steps.sort()
  for lo,hi,m in [(-.195,-.01,'Crimson'),(-.005,.064,'Red'),(.096,.139,'Gold')]:
   patch([[section(x,stripe(x)+lo+(hi-lo)*j/6,s,.018) for j in range(7)] for x in steps],m)
  label('HINODE',(7.72,0,4.998),6.197,.812,'Navy',s,wrap=lambda x,z:surface(x,z,s,.03))
  label('ひので航空',(2.441,0,5.032),3.431,.533,'Red',s,ja=True,wrap=lambda x,z:surface(x,z,s,.037))
  label('JA817H',(-8.921,0,4.891),2.083,.358,'Navy',s,wrap=lambda x,z:surface(x,z,s,.04))
  pane(-7.286,4.913,.654,.451,.028,s,.032,'Steel')
  pane(-7.286,4.913,.60,.406,.018,s,.04,'Pearl')
  pane(-7.286,4.913,.237,.237,.116,s,.048,'Red')
  for i in range(36):
   x=12.028-i*.679
   if -.15<x<2.38:continue
   pane(x,4.132,.423,.546,.183,s,.021,'Aluminium')
   pane(x,4.132,.341,.472,.162,s,.033,'Glass')
   pane(x,4.141,.276,.393,.132,s,.041,'BlueGlass')
  for x in [-12.881, .508,1.683,13.335]:
   emerg=abs(x)<3
   z,h,w=(4.079,1.238,.852) if emerg else (3.931,2.033,1.063)
   pane(x,z,w,h,.175,s,.051,'Steel')
   pane(x,z,w-.051,h-.058,.161,s,.059,'Pearl')
   pane(x,4.199,.36,.439,.157,s,.071,'Glass')
   pane(x,3.866,.244,.064,.031,s,.072,'Steel')
   pane(x,3.802,.18,.028,.011,s,.073,'Red')
   pane(x,4.578,.166,.046,.013,s,.073,'Red')
  # Cockpit frames, mapped on the nose.
  for a0,a1,t0,t1,b0,b1 in [(0,.481,16.445,15.767,17.497,16.317),(.503,.753,15.716,15.195,16.262,15.561),(.772,1,15.147,14.474,15.51,14.494)]:
   glass=[]
   for i in range(9):
    f=i/8;row=[]
    for j in range(9):
     u=j/8;t=t0*(1-u)+t1*u;b=b0*(1-u)+b1*u
     x=t*f+b*(1-f);progress=a0*(1-u)+a1*u
     angle=(1-progress)**1.43*(67-17*f)+17+19*f
     row.append(section(x,radians(angle),s,.026))
    glass.append(row)
   patch(glass,'Glass')
 group('Tail')
 # Fin with swept red cap and a white field carrying a rising sun.
 fin=[(-17.93,4.729),(-16.877,10.948),(-16.48,11.627),(-14.612,11.627),(-10.816,6.437),(-8.154,5.501)]
 extr(fin,-.194,.194,'Pearl')
 for s in S:
  extr([(-16.977,10.403),(-16.877,10.948),(-16.48,11.627),(-14.612,11.627),(-13.716,10.403)],s*.195,s*.211,'Crimson')
  cyl((-14.982,.205*s,8.397),(-14.982,.227*s,8.397),1.455,'Red',64)
  for k in [0,1,2]:
   z=7.057+k*.237
   extr([(-17.338,z),(-13.732,z+.324),(-12.17,z+.644),(-13.74,z+.483),(-17.326,z+.154)],s*.228,s*.242,'Pearl')
  rod([(-17.478,s*.219,5.316),(-16.423,s*.219,11.449)],.017,'Steel')
 def wing(s,rows,m):
  rings=[]
  for y,front,chord,z,t in rows:
   cross=[]
   for sign,steps1 in [(1,range(17)),(-1,range(15,0,-1))]:
    for j in steps1:
     f=(1-cos(j*pi/16))/2
     ht=t*5*(.2969*sqrt(f)-.126*f-.3516*f**2+.2843*f**3-.1036*f**4)
     cross.append((front-f*chord,s*y,z+ht*sign+(.11*t*sin(f*pi))))
   rings.append(cross)
  bridge(rings,m)
 for s in S:
  group('Flying surfaces '+str(s))
  wing(s,[(.034,-11.791,5.361,4.648,.552),(1.684,-12.69,4.469,4.901,.397),(6.851,-16.232,1.267,5.953,.142),(7.187,-16.549,.824,6.023,.104)],'Roof')
  wing(s,[(1.295,4.657,8.526,2.497,1.009),(3.476,3.409,7.493,2.711,.832),(6.215,1.896,6.012,2.978,.644),(12.621,-1.313,4.074,3.744,.417),(16.839,-3.732,2.446,4.371,.244),(17.12,-3.916,2.254,4.509,.199)],'Roof')
  wing(s,[(17.079,-3.91,2.28,4.491,.197),(17.436,-4.362,1.962,4.967,.147),(17.796,-5.527,1.256,6.639,.089),(17.806,-5.694,1.059,6.803,.077)],'Red')
  # wing fences, flap hinges, fairings and marker lamps
  for i in range(6):
   t=i/5;y=3.159+13.357*t
   x=3.298-7.101*t;ch=7.645-5.132*t;z=2.897+1.593*t
   rod([(x-ch*.72,y*s,z+.022),(x-ch*.995,y*s,z-.117)],.016,'Steel',6)
   if i<5:ell((x-ch*.925,y*s,z-.263),(.984-.3*t,.15,.17),'Pearl',14,8)
  rod([(-2.133,3.172*s,2.986),(-2.664,6.199*s,3.229),(-4.371,12.597*s,3.896),(-5.46,16.737*s,4.462)],.021,'Steel')
  ell((-3.931,s*17.116,4.575),(.139,.125,.095),'Green' if s<0 else 'Red',12,8)
  group('Turbofan '+str(s))
  cy=s*5.734;cz=1.862
  # Thick annular intake with recessed fan.
  def annulus(profiles,m):
   v=[];faces=[];n=48
   for i,(x,r) in enumerate(profiles):
    for k in range(n):
     a=k*2*pi/n;v.append((x,cy+r*cos(a),cz+r*sin(a)))
     j=(i+1)%len(profiles);kk=(k+1)%n
     faces.append((i*n+k,i*n+kk,j*n+kk,j*n+k))
   mesh(v,faces,m)
  annulus([(5.567,1.09),(5.387,1.229),(4.372,1.293),(3.14,1.198),(2.061,.976),(2.061,.824),(5.511,.94)],'Pearl')
  annulus([(5.375,1.234),(5.593,1.172),(5.66,1.07),(5.621,.982),(5.502,.926),(5.187,.928),(5.192,1.13)],'Chrome')
  annulus([(5.288,.941),(4.66,.928),(4.563,.842),(5.299,.906)],'Graphite')
  cyl((4.515,cy,cz),(4.826,cy,cz),.914,'Seal',48)
  for xx,rr0 in [(5.379,1.234),(4.352,1.296),(2.536,1.079)]:
   torus((xx,cy,cz),(1,0,0),rr0,.013,'Steel',64,6)
  for k in range(24):
   a=k*pi/12
   cyl((5.605,cy+1.131*sin(a),cz+1.131*cos(a)),(5.624,cy+1.131*sin(a),cz+1.131*cos(a)),.012,'Rivet',6)
  rotor('FanL' if s>0 else 'FanR',(4.85,cy,cz),'X',6)
  for j in range(22):
   v=[]
   for r,a in [(.17,0),(.592,.064),(.891,.228),(.89,.405),(.537,.226),(.174,.236)]:
    t=j*2*pi/22+a;v.append((4.857+.066*sin(a*10),cy+r*cos(t),cz+r*sin(t)))
   mesh(v,[(0,1,4,5),(1,2,3,4)],'Steel')
  cyl((4.863,cy,cz),(5.218,cy,cz),.227,'Graphite',32,.059)
  rod([(5.223-.313*i/39,cy+(.056+.151*i/39)*cos(i*.225),cz+(.056+.151*i/39)*sin(i*.225)) for i in range(40)],.014,'Pearl',7)
  group('Turbofan '+str(s))
  cyl((4.266,cy,cz),(1.491,cy,cz),.906,'Steel',32,.676)
  cyl((1.492,cy,cz),(.911,cy,cz),.466,'Graphite',24,.185)
  extr([(3.854,2.97),(2.066,3.142),(-.276,3.132),(1.914,2.04)],cy-.307,cy+.307,'Steel')
  cyl((3.735,cy+1.199*s,cz),(3.735,cy+1.296*s,cz),.342,'Red',36)
 group('Centre section')
 for x in [-9,-6,-3,0,3,6,9,11]:
  for s in S:
   patch([[section(x+d,-1.56+j*pi/48,s,.005) for j in range(49)] for d in [-.004,.004]],'Rivet')
 for x in [14.95,17.93]:
  for s in S:patch([[section(x+d,-1.571+j*pi/44,s,.007) for j in range(45)] for d in [-.009,.009]],'Steel')
 ell((.127,0,2.483),(5.155,2.356,.854),'Roof')
 for x in [6.658,9.452,-6.226]:
  box((x,0,6.006),(.383,.064,.327),'Pearl',.028,(0,-24,0))
 ell((-2.799,0,5.881),(1.341,.495,.25),'Pearl')
 ell((.653,0,5.954),(.158,.138,.101),'Red',14,8)
 for x,y,z,r,width in [(14.631,0,.362,.362,.212),(-1.812,-3.516,.584,.584,.358),(-1.812,3.516,.584,.584,.358)]:
  group('Landing gear '+str(y))
  high=2.713 if y else 2.234
  cyl((x,y,z),(x,y,high),.101 if y else .076,'Chrome')
  cyl((x,y,.986),(x,y,high),.142 if y else .117,'Steel')
  for i in range(3):cyl((x,y,1.087+i*.294),(x,y,1.133+i*.294),.17,'Chrome')
  rod([(x,y,z+.179),(x-1.068,y*.777,high-.195)],.075,'Steel')
  if y:rod([(x,y,1.021),(x,y*.441,2.37)],.092,'Chrome')
  cyl((x,y-.399,z),(x,y+.399,z),.132,'Steel')
  for s in S:wheel(x,y+s*width*.936,z,r,width,s,'Aluminium')
make_Jet()
