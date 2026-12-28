def studio(name,obs):
 scene=bpy.context.scene
 stage=bpy.data.collections.new('Studio | render only')
 scene.collection.children.link(stage)
 scene.render.engine='CYCLES';scene.cycles.samples=12 if quick else 48
 scene.cycles.use_denoising=True;scene.cycles.max_bounces=5
 prefs=bpy.context.preferences.addons['cycles'].preferences
 try:
  prefs.compute_device_type='OPTIX';prefs.refresh_devices()
  if any(d.type=='OPTIX' for d in prefs.devices):
   for d in prefs.devices:d.use=d.type=='OPTIX'
   scene.cycles.device='GPU'
 except Exception:pass
 scene.render.resolution_x=1680;scene.render.resolution_y=1080;scene.render.resolution_percentage=55 if quick else 100
 scene.view_settings.view_transform='AgX';scene.view_settings.look='AgX - Medium High Contrast'
 world=bpy.data.worlds.new('Cloudless');scene.world=world;world.use_nodes=True
 env=world.node_tree.nodes.new('ShaderNodeTexEnvironment')
 env.image=bpy.data.images.load(str(Path(bpy.utils.resource_path('LOCAL'))/'datafiles'/'studiolights'/'world'/'city.exr'))
 env.image.pack()
 env.location=(-620,240)
 world.node_tree.links.new(env.outputs[0],world.node_tree.nodes['Background'].inputs[0])
 world.node_tree.nodes['Background'].inputs[1].default_value=.75
 cam=bpy.data.objects.new('Hero',bpy.data.cameras.new('Orthographic'));stage.objects.link(cam);scene.camera=cam
 cam.data.type='ORTHO'
 az,el={'Kei':(43,16),'Train':(52,14),'Ferry':(53,16),'Jet':(40,22),'Fleet':(90,18)}[name]
 eye=Vector((cos(radians(az)), -sin(radians(az)),0))*cos(radians(el))+Vector((0,0,sin(radians(el))))
 rot=(-eye).to_track_quat('-Z','Y');cam.rotation_euler=rot.to_euler()
 bounds=[rot.inverted()@(ob.matrix_world@v.co) for ob in obs for v in ob.data.vertices]
 mid=Vector([(min(a)+max(a))*.5 for a in zip(*bounds)])
 size=[max(a)-min(a) for a in zip(*bounds)]
 scale=max(size[0],size[1]*1680/1080)*1.18
 if name=='Fleet':
  scale=20;mid=Vector((0,0,0))
  scene.render.resolution_x=2000;scene.render.resolution_y=1240
 cam.data.ortho_scale=scale;cam.location=rot@mid+eye*scale*3;cam.data.clip_end=scale*10
 def light(n,at,energy,w,h,color):
  data=bpy.data.lights.new(n,'AREA');data.energy=energy*scale**2
  data.shape='RECTANGLE';data.size=scale*w;data.size_y=scale*h;data.color=color
  obj=bpy.data.objects.new(n,data);stage.objects.link(obj);obj.location=Vector(at)*scale
  obj.rotation_euler=(-obj.location).to_track_quat('-Z','Y').to_euler()
 light('Softbox',(0.45,-.44,1.15),13,.64,.47,(1,.93,.85))
 light('Rim',(-.48,.55,.86),14,.86,.22,(.88,.94,1))
 light('Window',(-.6,-.75,.42),2,.72,.14,(.78,.9,1))
 light('Nose',(1,.42,.36),3,.45,.65,(1,.9,.78))
 z=min((o.matrix_world@v.co).z for o in obs for v in o.data.vertices)-.0001
 data=bpy.data.meshes.new('Backdrop')
 data.from_pydata([(x*scale*50,y*scale*50,z) for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]],[],[(0,1,2,3)])
 floor=bpy.data.objects.new('Backdrop',data);stage.objects.link(floor)
 mm=bpy.data.materials.new('Studio porcelain');mm.diffuse_color=(.24,.276,.31,1);mm.roughness=.71
 data.materials.append(mm)
 for o in stage.objects:o.hide_set(True)
 for area in bpy.context.screen.areas:
  if area.type=='VIEW_3D':
   sp=area.spaces.active;sp.shading.color_type='MATERIAL';sp.shading.light='STUDIO';sp.shading.show_cavity=True
   sp.region_3d.view_rotation=rot;sp.region_3d.view_perspective='ORTHO'
   sp.region_3d.view_location=rot@mid;sp.region_3d.view_distance=scale*.85;sp.overlay.show_overlays=False
 scene.render.filepath='//Preview/'+name+'.png'
 if not quick and name!='Fleet':
  bpy.context.preferences.filepaths.save_version=0
  bpy.ops.wm.save_as_mainfile(filepath=str(root/(name+'.blend')),compress=True)
 scene.render.filepath=str(root/'Preview'/(name+('_draft' if quick else '')+'.png'))
 bpy.ops.render.render(write_still=True)
