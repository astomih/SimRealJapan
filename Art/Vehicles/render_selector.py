"""Render the four HUD thumbnails in Blender without editing the vehicle scenes."""
from pathlib import Path

import bpy

root = Path(__file__).resolve().parent
out = root / "Selector"
out.mkdir(exist_ok=True)
for name in ("Kei", "Train", "Ferry", "Jet"):
    bpy.ops.wm.open_mainfile(filepath=str(root / (name + ".blend")))
    scene = bpy.context.scene
    scene.frame_set(1)
    scene.render.resolution_percentage = 50
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.cycles.samples = 32
    prefs = bpy.context.preferences.addons["cycles"].preferences
    if "OPTIX" in {d[0] for d in prefs.get_device_types(bpy.context)}:
        prefs.compute_device_type = "OPTIX"
        prefs.refresh_devices()
        if any(d.type == "OPTIX" for d in prefs.devices):
            for device in prefs.devices:
                device.use = device.type == "OPTIX"
            scene.cycles.device = "GPU"

    # The dark matte floor retains contact shadows without reflecting the HDR sky.
    floor = scene.objects["Backdrop"].active_material
    floor.use_nodes = True
    shader = floor.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (.006, .006, .006, 1)
    shader.inputs["Specular IOR Level"].default_value = 0
    scene.objects["Rim"].data.energy *= 1.5
    scene.render.filepath = str(out / (name + ".png"))
    bpy.ops.render.render(write_still=True)
