"""Item icon studio for blender/UI_Icons.blend: transparent 256 px renders framed tightly on the item.

Usage inside Blender:
    import sys; sys.path.append(r"...\\IslesOfAscent\\blender\\scripts")
    import ioa_icons
    ioa_icons.setup_scene()
    ioa_icons.render_icon(['TOOL_Machado'], 'T_Icon_Machado_Pedra.png', (0.35, -1, 0.25))
"""
import math
import os

import bpy
import numpy as np
from mathutils import Euler, Vector

OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                       'SourceArt', 'UI', 'Icons')


def _area_light(name, energy, size, colour, location):
    """Large soft area light aimed at the origin (items are rendered around it)."""
    sc = bpy.context.scene
    obj = bpy.data.objects.get(name)
    if not obj:
        obj = bpy.data.objects.new(name, bpy.data.lights.new(name, 'AREA'))
        sc.collection.objects.link(obj)
    obj.data.energy = energy
    obj.data.size = size
    obj.data.color = colour
    obj.location = location
    obj.rotation_euler = (-Vector(location)).to_track_quat('-Z', 'Y').to_euler()
    return obj


def setup_scene(resolution=512):
    """Product-shot look: Cycles, AgX, warm key / cool fill / rim area lights, soft grey sky, ortho camera."""
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.samples = 96
    sc.cycles.use_denoising = True
    sc.render.film_transparent = True
    sc.render.resolution_x = sc.render.resolution_y = resolution
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'
    try:
        sc.view_settings.view_transform = 'AgX'
        sc.view_settings.look = 'AgX - Medium High Contrast'
    except TypeError:
        sc.view_settings.view_transform = 'Filmic'

    if not sc.world:
        sc.world = bpy.data.worlds.new('W')
    sc.world.use_nodes = True
    bg = next(n for n in sc.world.node_tree.nodes if n.type == 'BACKGROUND')
    bg.inputs[0].default_value = (0.55, 0.6, 0.65, 1)
    bg.inputs[1].default_value = 0.35

    old_sun = bpy.data.objects.get('ICO_Sun')
    if old_sun:
        bpy.data.objects.remove(old_sun)
    _area_light('ICO_Key', 900, 3.0, (1.0, 0.92, 0.8), (-3.0, -4.0, 4.5))
    _area_light('ICO_Fill', 250, 4.0, (0.75, 0.85, 1.0), (4.5, -3.0, 1.5))
    _area_light('ICO_Rim', 700, 2.0, (1.0, 0.95, 0.9), (1.5, 5.0, 3.5))
    if 'ICO_Cam' not in bpy.data.objects:
        cam_data = bpy.data.cameras.new('ICO_Cam')
        cam_data.type = 'ORTHO'
        cam = bpy.data.objects.new('ICO_Cam', cam_data)
        sc.collection.objects.link(cam)
    sc.camera = bpy.data.objects['ICO_Cam']


def render_icon(obj_names, file_name, direction=(0.35, -1, 0.35), margin=1.12):
    """Renders only obj_names, seen from `direction` (towards the eye), into OUT_DIR/file_name."""
    sc = bpy.context.scene
    cam = bpy.data.objects['ICO_Cam']
    objs = [bpy.data.objects[n] for n in obj_names]
    for o in sc.objects:
        if o.type == 'MESH':
            o.hide_render = o not in objs

    pts = []
    for o in objs:
        co = np.empty(len(o.data.vertices) * 3, 'f')
        o.data.vertices.foreach_get('co', co)
        co = co.reshape(-1, 3)
        m = np.array(o.matrix_world)
        co = co @ m[:3, :3].T + m[:3, 3]
        pts.append(co[::max(1, len(co) // 20000)])
    p = np.concatenate(pts)
    centre = (p.min(0) + p.max(0)) / 2

    view = Vector(direction).normalized()
    cam.rotation_euler = (-view).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.view_layer.update()
    axes = np.array(cam.matrix_world.to_3x3())
    local = (p - centre) @ axes
    extent = max(np.ptp(local[:, 0]), np.ptp(local[:, 1]))
    cx = (local[:, 0].max() + local[:, 0].min()) / 2
    cy = (local[:, 1].max() + local[:, 1].min()) / 2
    cam.location = Vector(centre) + view * 10 + Vector(axes[:, 0] * cx + axes[:, 1] * cy)
    cam.data.ortho_scale = extent * margin
    cam.data.clip_end = 100

    os.makedirs(OUT_DIR, exist_ok=True)
    sc.render.filepath = os.path.join(OUT_DIR, file_name)
    bpy.ops.render.render(write_still=True)
    return sc.render.filepath
