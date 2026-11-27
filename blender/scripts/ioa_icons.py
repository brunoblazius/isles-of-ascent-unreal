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


def setup_scene():
    """Eevee, transparent film, flat 'Standard' colours, soft sky light, a sun and an ortho camera."""
    sc = bpy.context.scene
    for engine in ('BLENDER_EEVEE_NEXT', 'BLENDER_EEVEE'):
        try:
            sc.render.engine = engine
            break
        except TypeError:
            continue
    sc.render.film_transparent = True
    sc.render.resolution_x = sc.render.resolution_y = 256
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA'
    sc.view_settings.view_transform = 'Standard'

    if not sc.world:
        sc.world = bpy.data.worlds.new('W')
    sc.world.use_nodes = True
    bg = next(n for n in sc.world.node_tree.nodes if n.type == 'BACKGROUND')
    bg.inputs[0].default_value = (0.9, 0.95, 1, 1)
    bg.inputs[1].default_value = 0.9

    if 'ICO_Sun' not in bpy.data.objects:
        light = bpy.data.lights.new('ICO_Sun', 'SUN')
        light.energy = 3.2
        sun = bpy.data.objects.new('ICO_Sun', light)
        sc.collection.objects.link(sun)
        sun.rotation_euler = Euler((math.radians(50), math.radians(10), math.radians(-35)))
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
