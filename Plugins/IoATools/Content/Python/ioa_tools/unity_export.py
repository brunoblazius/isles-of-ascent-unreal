"""Exports the project's own assets for the Unity test port (meshes, textures, skeletons, animations, sounds)
plus JSON with material setups and game data (items, recipes, placeables, tech tree).

Only content we may take out of Unreal: our Blender/Meshy work under /Game/IoA, the Quaternius UAL animations
(CC0) and our Mixamo swim. Epic content (mannequin, its animations, the Manny-based modular body) and Marketplace
packs stay behind. Run inside the editor:  from ioa_tools import unity_export; unity_export.run()
"""
import json
import os

import unreal

UNITY_ASSETS = r"C:/Users/Bruno Blazius/Isles of Ascent/Assets"
OUT = os.path.join(UNITY_ASSETS, "IoA")
DATA = os.path.join(OUT, "Data")

# Folders whose meshes and textures are ours.
STATIC_ROOTS = ["/Game/IoA/Construcao", "/Game/IoA/Items", "/Game/IoA/Environment", "/Game/IoA/VFX"]
UI_ROOT = "/Game/IoA/UI"
# Skeletal meshes with their own (non-Epic) skeletons, and the animation folders that go with them.
SKELETAL = [
    "/Game/IoA/Animais/Javali/SKM_Javali",
    "/Game/IoA/Characters/Kai/SK_Kai",
    "/Game/IoA/Characters/Tiao/SK_Tiao",
    "/Game/IoA/Characters/Nala/SK_Nala",
    "/Game/IoA/Characters/Marina/V4/SK_Marina",
    "/Game/IoA/Animations/UAL/UAL1_Standard/SkeletalMeshes/UAL1_Standard",
    "/Game/IoA/Animations/Swim/Mixamo/Swimming",
]
ANIM_ROOTS = [
    "/Game/IoA/Animais/Javali/Anims",
    "/Game/IoA/Animations/UAL/UAL1_Standard/SkeletalMeshes",
    "/Game/IoA/Animations/Swim/Mixamo",
]
AUDIO_ROOT = "/Game/IoA/Audio"

_registry = unreal.AssetRegistryHelpers.get_asset_registry()


def _assets(root, cls):
    return [a for a in _registry.get_assets_by_path(root, recursive=True) if str(a.asset_class_path.asset_name) == cls]


def _target(package, ext):
    rel = str(package).replace("/Game/IoA/", "").replace("/Game/", "")
    path = os.path.join(OUT, rel + ext)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    return path


def _export(obj, filename, options=None):
    task = unreal.AssetExportTask()
    task.object = obj
    task.filename = filename
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    if options:
        task.options = options
    return unreal.Exporter.run_asset_export_task(task)


def _fbx_options(anim=False):
    o = unreal.FbxExportOption()
    o.ascii = False
    o.collision = False
    o.level_of_detail = False
    o.vertex_color = True
    o.export_morph_targets = True
    if anim:
        o.export_preview_mesh = False
    return o


def _material_info(mat):
    """Texture and colour parameters of a material instance, so Unity can rebuild it."""
    info = {"name": mat.get_name() if mat else None, "textures": {}, "vectors": {}, "scalars": {}}
    if isinstance(mat, unreal.MaterialInstance):
        parent = mat.get_editor_property("parent")
        info["parent"] = parent.get_name() if parent else None
        for p in mat.get_editor_property("texture_parameter_values"):
            tex = p.parameter_value
            info["textures"][str(p.parameter_info.name)] = _rel(tex)
        for p in mat.get_editor_property("vector_parameter_values"):
            c = p.parameter_value
            info["vectors"][str(p.parameter_info.name)] = [c.r, c.g, c.b, c.a]
        for p in mat.get_editor_property("scalar_parameter_values"):
            info["scalars"][str(p.parameter_info.name)] = p.parameter_value
    return info


def _rel(obj):
    if not obj:
        return None
    return obj.get_path_name().split(".")[0].replace("/Game/IoA/", "").replace("/Game/", "")


def _plain(value):
    """Turns an editor property value into JSON-friendly data."""
    if value is None or isinstance(value, (bool, int, float, str)):
        return value
    if isinstance(value, unreal.Text) or isinstance(value, unreal.Name):
        return str(value)
    if isinstance(value, unreal.Object):
        return _rel(value)
    if isinstance(value, (list, tuple, unreal.Array)):
        return [_plain(v) for v in value]
    if isinstance(value, unreal.EnumBase):
        return value.name
    if isinstance(value, unreal.StructBase):
        out = {}
        for name in dir(value):
            if name.startswith("_"):
                continue
            try:
                v = value.get_editor_property(name)
            except Exception:
                continue
            if callable(v):
                continue
            out[name] = _plain(v)
        return out
    return str(value)


def _dump_data_asset(asset):
    out = {"_class": asset.get_class().get_name(), "_path": _rel(asset)}
    cdo = unreal.get_default_object(asset.get_class())
    for name in dir(asset):
        if name.startswith("_"):
            continue
        try:
            v = asset.get_editor_property(name)
        except Exception:
            continue
        if callable(v):
            continue
        out[name] = _plain(v)
    return out


def export_static(log):
    materials = {}
    for root in STATIC_ROOTS:
        for a in _assets(root, "StaticMesh"):
            mesh = unreal.load_asset(str(a.package_name))
            ok = _export(mesh, _target(a.package_name, ".fbx"), _fbx_options())
            log.append(("mesh", str(a.package_name), ok))
            materials[_rel(mesh)] = [_material_info(s.get_editor_property("material_interface")) for s in mesh.get_editor_property("static_materials")]
    for root in STATIC_ROOTS + [UI_ROOT, "/Game/IoA/Animais", "/Game/IoA/Characters/Kai", "/Game/IoA/Characters/Tiao",
                                "/Game/IoA/Characters/Nala", "/Game/IoA/Characters/Marina/V4"]:
        for a in _assets(root, "Texture2D"):
            tex = unreal.load_asset(str(a.package_name))
            ok = _export(tex, _target(a.package_name, ".png"))
            log.append(("texture", str(a.package_name), ok))
    return materials


def export_skeletal(log):
    materials = {}
    for path in SKELETAL:
        mesh = unreal.load_asset(path)
        if not mesh:
            log.append(("skeletal", path, "missing"))
            continue
        ok = _export(mesh, _target(path, ".fbx"), _fbx_options())
        log.append(("skeletal", path, ok))
        materials[_rel(mesh)] = [_material_info(m.get_editor_property("material_interface")) for m in mesh.get_editor_property("materials")]
    for root in ANIM_ROOTS:
        for a in _assets(root, "AnimSequence"):
            anim = unreal.load_asset(str(a.package_name))
            ok = _export(anim, _target(a.package_name, ".fbx"), _fbx_options(anim=True))
            log.append(("anim", str(a.package_name), ok))
    return materials


def export_audio(log):
    for a in _assets(AUDIO_ROOT, "SoundWave"):
        wave = unreal.load_asset(str(a.package_name))
        ok = _export(wave, _target(a.package_name, ".wav"))
        log.append(("audio", str(a.package_name), ok))


def export_data(log):
    os.makedirs(DATA, exist_ok=True)
    groups = {"items": "IoAItemData", "recipes": "IoARecipeData", "placeables": "IoAPlaceableData", "techtree": "IoATechTree"}
    for name, cls in groups.items():
        rows = [_dump_data_asset(unreal.load_asset(str(a.package_name))) for a in _assets("/Game/IoA", cls)]
        with open(os.path.join(DATA, name + ".json"), "w", encoding="utf-8") as f:
            json.dump(rows, f, ensure_ascii=False, indent=2)
        log.append(("data", name, len(rows)))
    # Stations: their Blueprint defaults (id, name, radius).
    stations = []
    for a in _registry.get_assets_by_path("/Game/IoA/Blueprints/Stations", recursive=True):
        bp = unreal.load_asset(str(a.package_name))
        gen = bp.generated_class() if hasattr(bp, "generated_class") else None
        cdo = unreal.get_default_object(gen) if gen else None
        if isinstance(cdo, unreal.IoACraftingStation):
            stations.append({"blueprint": _rel(bp), "station_id": str(cdo.get_editor_property("station_id")),
                             "display_name": str(cdo.get_editor_property("display_name")),
                             "radius": cdo.get_editor_property("radius"), "unlocks_tier": cdo.get_editor_property("unlocks_tier"),
                             "mesh": _rel(cdo.get_editor_property("mesh").get_editor_property("static_mesh"))})
    with open(os.path.join(DATA, "stations.json"), "w", encoding="utf-8") as f:
        json.dump(stations, f, ensure_ascii=False, indent=2)
    log.append(("data", "stations", len(stations)))


def _editor_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def export_terrain(resolution=1025):
    """Heights of the landscape on a resolution x resolution grid (float32 metres, row-major [ue_x][ue_y]).
    Measured with vertical traces that ignore every actor but the landscape; the render-target export
    returns nothing in this engine version."""
    import struct
    world = _editor_world()
    land = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy)[0]
    ignore = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor) if a != land]
    origin, extent = land.get_actor_bounds(False)
    x0, y0 = origin.x - extent.x, origin.y - extent.y
    size = extent.x * 2
    step = size / (resolution - 1)
    values = []
    for i in range(resolution):
        for j in range(resolution):
            x, y = x0 + i * step, y0 + j * step
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 40000), unreal.Vector(x, y, -40000),
                                                         unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore,
                                                         unreal.DrawDebugTrace.NONE, True).to_tuple()
            values.append(hit[4].z / 100.0 if hit[0] and hit[9] == land else None)
    real = [v for v in values if v is not None]
    lo, hi = min(real), max(real)
    with open(os.path.join(DATA, "terrain_heights.bin"), "wb") as f:
        for v in values:
            f.write(struct.pack("<f", lo if v is None else v))
    with open(os.path.join(DATA, "terrain.json"), "w", encoding="utf-8") as f:
        json.dump({"resolution": resolution, "size_m": size / 100, "origin_ue_cm": [x0, y0], "row_axis": "ue_x", "col_axis": "ue_y",
                   "format": "float32 little-endian meters, row-major [ue_x][ue_y]", "min_m": lo, "max_m": hi, "sea_level_m": 0.0,
                   "unity_mapping": "unity = (-ue.x, ue.z, ue.y)/100"}, f, indent=2)
    return resolution, lo, hi


def export_terrain_layers(resolution=513, layers=("Grass", "Sand", "Rock", "Mud")):
    """Hand-painted landscape layer weights as uint8, row-major [ue_x][ue_y][layer]. Slow (about 6-8 minutes at
    513: one editor query per point and layer), so run it from the editor's Python console rather than over MCP."""
    world = _editor_world()
    land = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy)[0]
    comps = land.get_components_by_class(unreal.LandscapeComponent)
    origin, extent = land.get_actor_bounds(False)
    x0, y0, size = origin.x - extent.x, origin.y - extent.y, extent.x * 2
    count = round(len(comps) ** 0.5)
    cs = size / count
    grid = {(round((c.get_world_location().x - x0) / cs), round((c.get_world_location().y - y0) / cs)): c for c in comps}
    step = size / (resolution - 1)
    buf = bytearray()
    for i in range(resolution):
        x = min(x0 + i * step, x0 + size - 1)
        for j in range(resolution):
            y = min(y0 + j * step, y0 + size - 1)
            comp = grid[(min(int((x - x0) // cs), count - 1), min(int((y - y0) // cs), count - 1))]
            loc = unreal.Vector(x, y, 0)
            for name in layers:
                buf.append(max(0, min(255, round(comp.editor_get_paint_layer_weight_by_name_at_location(loc, name) * 255))))
    with open(os.path.join(DATA, "terrain_layers.bin"), "wb") as f:
        f.write(buf)
    with open(os.path.join(DATA, "terrain_layers.json"), "w", encoding="utf-8") as f:
        json.dump({"resolution": resolution, "layers": list(layers), "format": "uint8 weights, row-major [ue_x][ue_y][layer]"}, f, indent=2)
    return resolution


def export_level_actors():
    """World transforms of the hand-placed meshes that are ours (/Game/IoA), plus the player start."""
    world = _editor_world()
    rows = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            if isinstance(comp, unreal.InstancedStaticMeshComponent):
                continue
            mesh = comp.get_editor_property("static_mesh")
            path = mesh.get_path_name().split(".")[0] if mesh else ""
            if not path.startswith("/Game/IoA/") or not isinstance(mesh, unreal.StaticMesh):
                continue
            t = comp.get_world_transform()
            r = t.rotation.rotator()
            rows.append({"actor": actor.get_actor_label(), "mesh": path.replace("/Game/IoA/", ""),
                         "loc": [t.translation.x, t.translation.y, t.translation.z], "rot": [r.roll, r.pitch, r.yaw],
                         "scale": [t.scale3d.x, t.scale3d.y, t.scale3d.z]})
    starts = [[p.get_actor_location().x, p.get_actor_location().y, p.get_actor_location().z, p.get_actor_rotation().yaw]
              for p in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PlayerStart)]
    with open(os.path.join(DATA, "level_actors.json"), "w", encoding="utf-8") as f:
        json.dump({"actors": rows, "player_start": starts}, f, indent=1)
    return len(rows)


def run():
    log = []
    materials = export_static(log)
    materials.update(export_skeletal(log))
    export_audio(log)
    os.makedirs(DATA, exist_ok=True)
    with open(os.path.join(DATA, "materials.json"), "w", encoding="utf-8") as f:
        json.dump(materials, f, ensure_ascii=False, indent=2)
    export_data(log)
    failed = [l for l in log if l[2] is False or l[2] == "missing"]
    with open(os.path.join(DATA, "export_log.json"), "w", encoding="utf-8") as f:
        json.dump({"exported": len(log) - len(failed), "failed": failed}, f, ensure_ascii=False, indent=2)
    return len(log), failed
