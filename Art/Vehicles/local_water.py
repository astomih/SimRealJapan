"""Build a local CustomWater surface with the same waves and hull wake as Tokyo."""
import unreal as u

assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
path = '/Game/Vehicles/FX/M_LocalWater'
mat = (u.load_asset(path) if assets.does_asset_exist(path) else
       assets.duplicate_asset('/Game/Water/Tokyo/M_CustomWater_Tokyo', path))
assert mat
# Outside the Tokyo mask the user identifies open water in the aerial view.
# Limit the simulated surface to the vicinity of the ferry.
pin = u.MaterialProperty.MP_OPACITY_MASK
mask = edit.get_material_property_input_node(mat, pin)
if not isinstance(mask, u.MaterialExpressionSphereMask):
    mask = edit.create_material_expression(mat, u.MaterialExpressionSphereMask, -650, 3760)
    pos = edit.create_material_expression(mat, u.MaterialExpressionWorldPosition, -1070, 3650)
    centre = edit.create_material_expression(mat, u.MaterialExpressionVectorParameter, -1070, 3840)
    centre.set_editor_property('parameter_name', 'LocalWaterCenter')
    assert edit.connect_material_expressions(pos, '', mask, 'A')
    assert edit.connect_material_expressions(centre, '', mask, 'B')
    assert edit.connect_material_property(mask, '', pin)
mask.set_editor_property('attenuation_radius', 45000.0)
mask.set_editor_property('hardness_percent', 95.0)
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)
u.log('Local water material saved')
