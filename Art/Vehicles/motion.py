"""Shared pivot and motion definitions. FBX parts are exported at their local origin."""
def rotor(key, pivot, axis, turns, metres_per_turn=0):
 group(key)
 rotors[key]=dict(pivot=list(pivot),axis=axis,turns=turns,metres=metres_per_turn)
def export_meshes(path,objects):
 bpy.ops.object.select_all(action='DESELECT')
 for ob in objects:ob.select_set(True)
 bpy.context.view_layer.objects.active=objects[0]
 bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_NONE',object_types={'MESH'},axis_forward='-Y',axis_up='Z',
    mesh_smooth_type='FACE',bake_anim=False,add_leaf_bones=False,use_custom_props=False)
def rig(name,obs):
 scene=bpy.context.scene
 scene.render.fps=30;scene.frame_start=1;scene.frame_end=120
 path=root/'FBX'/'Parts'
 if not quick:
  path.mkdir(exist_ok=True)
  export_meshes(root/'FBX'/('SM_'+name+'.fbx'),obs)
  export_meshes(path/('SM_'+name+'_Body.fbx'),[o for o in obs if o.name not in rotors])
  (root/'FBX'/(name+'.json')).write_text(json.dumps({n:palette[n] for n in materials},indent=2))
  (path/(name+'.json')).write_text(json.dumps(rotors,indent=2))
 for ob in obs:
  if ob.name not in rotors:continue
  settings=rotors[ob.name]
  pivot=Vector(settings['pivot'])
  ob.data.transform(Matrix.Translation(-pivot))
  if not quick:export_meshes(path/('SM_'+name+'_'+ob.name+'.fbx'),[ob])
  ob.location=pivot
  idx='XYZ'.index(settings['axis'])
  for frame,factor in [(1,0),(121,1)]:
   ob.rotation_euler[idx]=settings['turns']*factor*2*pi
   ob.keyframe_insert(data_path='rotation_euler',index=idx,frame=frame)
  action=ob.animation_data.action
  action.name=ob.name+' | constant speed'
  for curve in action.fcurves:
   for pt in curve.keyframe_points:pt.interpolation='LINEAR'
   curve.modifiers.new('CYCLES')
 scene.frame_set(1)
 bpy.ops.object.select_all(action='DESELECT')
 bpy.context.view_layer.update()
