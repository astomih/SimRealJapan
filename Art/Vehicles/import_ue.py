"""UE 5.5. Run via -run=pythonscript -script=.../Art/Vehicles/import_ue.py."""
import unreal as u, json
from pathlib import Path
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Art'/'Vehicles'/'FBX'
dst='/Game/Vehicles/'
matdir=dst+'Materials/'
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def log(t):u.log('VEHICLES '+str(t))
def get(name,kind,factory):
 return u.load_asset(matdir+name) if lib.does_asset_exist(matdir+name) else tools.create_asset(name,matdir.rstrip('/'),kind,factory())
def make_base(glass=False):
 base=get('M_CabinGlass' if glass else 'M_Transport',u.Material,u.MaterialFactoryNew)
 edit.delete_all_material_expressions(base)
 base.set_editor_property('two_sided',not glass)
 if not glass:
  base.set_editor_property('used_with_instanced_static_meshes',True)
 if glass:
  base.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
  base.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
  opacity=edit.create_material_expression(base,u.MaterialExpressionConstant,-290,710)
  opacity.set_editor_property('r',.42)
  assert edit.connect_material_property(opacity,'',u.MaterialProperty.MP_OPACITY)
 for i,(key,pin,val) in enumerate([('Paint','BASE_COLOR',None),('Metallic','METALLIC',.1),('Roughness','ROUGHNESS',.35)]):
  cls=u.MaterialExpressionVectorParameter if i==0 else u.MaterialExpressionScalarParameter
  expr=edit.create_material_expression(base,cls,-380,190*i)
  expr.set_editor_property('parameter_name',key)
  expr.set_editor_property('default_value',u.LinearColor(1,1,1,1) if i==0 else val)
  if key=='Roughness' and not glass:
   # Object-space roughness variation follows rotating and moving meshes.
   wp=edit.create_material_expression(base,u.MaterialExpressionWorldPosition,-1440,775)
   local=edit.create_material_expression(base,u.MaterialExpressionTransformPosition,-1150,775)
   enum=u.MaterialPositionTransformSource
   local.set_editor_property('transform_source_type',enum.TRANSFORMPOSSOURCE_WORLD)
   local.set_editor_property('transform_type',enum.TRANSFORMPOSSOURCE_LOCAL)
   noise=edit.create_material_expression(base,u.MaterialExpressionNoise,-863,775)
   for prop,value in dict(levels=2,scale=.23,quality=1,output_min=-.054,output_max=.054).items():
    noise.set_editor_property(prop,value)
   add=edit.create_material_expression(base,u.MaterialExpressionAdd,-160,495)
   for a,b,p in [(wp,local,''),(local,noise,''),(noise,add,'B'),(expr,add,'A')]:
    assert edit.connect_material_expressions(a,'',b,p)
   expr=add
  assert edit.connect_material_property(expr,'',getattr(u.MaterialProperty,'MP_'+pin))
 edit.recompile_material(base)
 assert lib.save_loaded_asset(base,False)
 return base
def instance(n,info):
 if n in made:return made[n]
 m=get('MI_'+n,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
 edit.set_material_instance_parent(m,glass if n=='Glazing' else base)
 h,met,rough=info
 color=[((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in [0,2,4]]
 # UE 5.5's setters return false even after a successful assignment. Check the stored values.
 edit.set_material_instance_vector_parameter_value(m,'Paint',u.LinearColor(*color,1.0))
 edit.set_material_instance_scalar_parameter_value(m,'Metallic',met)
 edit.set_material_instance_scalar_parameter_value(m,'Roughness',rough)
 edit.update_material_instance(m)
 assert abs(edit.get_material_instance_vector_parameter_value(m,'Paint').r-color[0])<.0001
 assert abs(edit.get_material_instance_scalar_parameter_value(m,'Metallic')-met)<.0001
 assert abs(edit.get_material_instance_scalar_parameter_value(m,'Roughness')-rough)<.0001
 assert lib.save_loaded_asset(m,False)
 made[n]=m
 return m
def vehicle(n,part=None):
 path=src/('Parts/SM_'+n+'_'+part+'.fbx' if part else 'SM_'+n+'.fbx')
 assert path.exists()
 folder=dst+('Parts/' if part else '')
 meshpath=folder+path.stem
 reimport=lib.does_asset_exist(meshpath)
 opt=u.FbxImportUI()
 opt.automated_import_should_detect_type=False
 opt.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
 opt.import_mesh=True
 opt.import_as_skeletal=False
 opt.import_materials=False
 opt.import_textures=False
 opt.import_animations=False
 d=opt.static_mesh_import_data
 for k,v in dict(combine_meshes=True,convert_scene=True,convert_scene_unit=True,force_front_x_axis=False,
                 normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,auto_generate_collision=False,
                 generate_lightmap_u_vs=False,transform_vertex_to_absolute=True).items():
  d.set_editor_property(k,v)
 t=u.AssetImportTask()
 t.filename=str(path);t.destination_path=folder.rstrip('/');t.automated=True;t.save=False;t.options=opt
 t.replace_existing=True;t.replace_existing_settings=True
 tools.import_asset_tasks([t])
 log(t.imported_object_paths)
 assert meshpath+'.'+path.stem in list(t.imported_object_paths)
 obj=u.load_asset(meshpath)
 slots=obj.get_editor_property('static_materials')
 log((n,len(slots),obj.get_bounding_box()))
 palette=json.loads((src/(n+'.json')).read_text())
 for i,slot in enumerate(slots):
  key=str(slot.get_editor_property('material_slot_name'))
  if key.startswith('MI_'):key='M_V_'+key[3:]
  assert key.startswith('M_V_'),key
  # UE retains unused slots when an earlier FBX used a different palette.
  if reimport and key[4:] not in palette:
   log('Keeping old material slot '+meshpath+' '+key)
   continue
  obj.set_material(i,instance(key[4:],palette[key[4:]]))
 assert lib.save_loaded_asset(obj,False)
 log('Saved '+n)
 return obj
def blueprint(n,body,parts):
 key='BP_'+n
 if lib.does_asset_exist(dst+key):
  bp=u.load_asset(dst+key)
 else:
  factory=u.BlueprintFactory()
  factory.set_editor_property('parent_class',u.MovingVehicle)
  bp=tools.create_asset(key,dst.rstrip('/'),u.Blueprint,factory)
 default=u.get_default_object(bp.generated_class())
 default.set_editor_property('body_mesh',body)
 default.set_editor_property('rotors',parts)
 u.BlueprintEditorLibrary.compile_blueprint(bp)
 assert lib.save_loaded_asset(bp,False)
 log('Blueprint '+n+' '+str(len(parts)))
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
made={}
base=make_base()
glass=make_base(True)
for n in ['Kei','Train','Ferry','Jet']:
 vehicle(n)
 body=vehicle(n,'Body')
 parts=[]
 for key,data in json.loads((src/'Parts'/(n+'.json')).read_text()).items():
  part=u.TransportRotor()
  x,y,z=data['pivot']
  part.set_editor_property('mesh',vehicle(n,key))
  part.set_editor_property('pivot_cm',u.Vector(x*100,-y*100,z*100))
  axis={'X':(-1,0,0),'Y':(0,1,0),'Z':(0,0,-1)}[data['axis']]
  part.set_editor_property('axis',u.Vector(*axis))
  if data['metres']:
   part.set_editor_property('turns_per_metre',1/data['metres'])
  else:
   part.set_editor_property('idle_rpm',15*data['turns'])
  parts.append(part)
 blueprint(n,body,parts)
log('Finished')
