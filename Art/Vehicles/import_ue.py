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
def make_base():
 if lib.does_asset_exist(matdir+'M_Transport'):return u.load_asset(matdir+'M_Transport')
 base=get('M_Transport',u.Material,u.MaterialFactoryNew)
 base.set_editor_property('two_sided',True)
 for i,(key,pin,val) in enumerate([('Paint','BASE_COLOR',None),('Metallic','METALLIC',.1),('Roughness','ROUGHNESS',.35)]):
  cls=u.MaterialExpressionVectorParameter if i==0 else u.MaterialExpressionScalarParameter
  expr=edit.create_material_expression(base,cls,-380,190*i)
  expr.set_editor_property('parameter_name',key)
  expr.set_editor_property('default_value',u.LinearColor(1,1,1,1) if i==0 else val)
  assert edit.connect_material_property(expr,'',getattr(u.MaterialProperty,'MP_'+pin))
 edit.recompile_material(base)
 assert lib.save_loaded_asset(base,False)
 return base
def instance(n,info):
 if n in made:return made[n]
 if lib.does_asset_exist(matdir+'MI_'+n):
  made[n]=u.load_asset(matdir+'MI_'+n)
  return made[n]
 m=get('MI_'+n,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
 edit.set_material_instance_parent(m,base)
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
def vehicle(n):
 path=src/('SM_'+n+'.fbx')
 if not path.exists():return
 meshpath=dst+path.stem
 if lib.does_asset_exist(meshpath):
  log('Skipping existing '+meshpath);return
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
 t.filename=str(path);t.destination_path=dst.rstrip('/');t.automated=True;t.save=False;t.options=opt
 tools.import_asset_tasks([t])
 log(t.imported_object_paths)
 assert list(t.imported_object_paths)==[meshpath+'.'+path.stem]
 obj=u.load_asset(meshpath)
 slots=obj.get_editor_property('static_materials')
 log((n,len(slots),obj.get_bounding_box()))
 palette=json.loads((src/(n+'.json')).read_text())
 for i,slot in enumerate(slots):
  key=str(slot.get_editor_property('material_slot_name'))
  assert key.startswith('M_V_'),key
  obj.set_material(i,instance(key[4:],palette[key[4:]]))
 assert lib.save_loaded_asset(obj,False)
 log('Saved '+n)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
made={}
base=make_base()
for n in ['Kei','Train','Ferry','Jet']:vehicle(n)
log('Finished')
