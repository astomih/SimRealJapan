"""Rebuild the in-game selector artwork from the four Blender renders in UE 5.5."""
import unreal as u
from pathlib import Path

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Art' / 'Vehicles'
for name in ('Kei', 'Train', 'Ferry', 'Jet'):
    task = u.AssetImportTask()
    task.filename = str(root / 'Selector' / (name + '.png'))
    task.destination_path = '/Game/Vehicles/Selector'
    task.destination_name = 'T_' + name
    task.automated = True
    task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = u.load_asset(task.destination_path + '/' + task.destination_name)
    assert texture
    texture.set_editor_property('max_texture_size', 512)
    texture.set_editor_property('never_stream', True)
    texture.set_editor_property('compression_no_alpha', True)
    assert u.EditorAssetLibrary.save_loaded_asset(texture, False)
    u.log('SELECTOR saved ' + name)
