"""Monta a ilha do ferro no mapa aberto (rode no Python do Unreal, com L_Island01_Blockout aberto): o terreno
SM_Ilha_Ferro, as rochas de ferro, falesias, pedras, coqueiros e arbustos. Refaz tudo do zero, sempre igual (semente fixa).
Quem ja quebrou uma rocha tem isso no save pelo numero dela: refazer so antes de publicar."""
import unreal, math, random
OX, OY, IL = -112000., 62000., '/Game/IoA/Ilhas/'
EA = unreal.get_editor_subsystem(unreal.EditorActorSubsystem); SD = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
HISM = unreal.HierarchicalInstancedStaticMeshComponent
WORLD = lambda: unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
paths = {}
for a in EA.get_all_level_actors():
    if a.get_actor_label().startswith('Ilha_Ferro'): EA.destroy_actor(a); continue
    for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        s = c.get_editor_property('static_mesh')
        if s: paths[s.get_name()] = s.get_path_name().split('.')[0]
isl = EA.spawn_actor_from_object(unreal.load_asset(IL + 'SM_Ilha_Ferro'), unreal.Vector(OX, OY, 0)); isl.set_actor_label('Ilha_Ferro'); isl.set_folder_path('Ilha_Ferro')
TR = [(x * 100, -y * 100) for x, y in ((66, -2), (52, -8), (43, -22), (30, -38), (10, -45), (-12, -42), (-31, -31), (-42, -12), (-41, 9), (-28, 24), (-14, 24))]

def hit(x, y):
    h = unreal.SystemLibrary.line_trace_single(WORLD(), unreal.Vector(OX + x, OY + y, 9000), unreal.Vector(OX + x, OY + y, -3000), unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    t = h.to_tuple() if h else None
    return (t[4], t[6]) if t and t[9] and t[9].get_actor_label() == 'Ilha_Ferro' else None

def dtrail(x, y):
    b = 1e9
    for (x0, y0), (x1, y1) in zip(TR, TR[1:]):
        dx, dy = x1 - x0, y1 - y0; t = max(0, min(1, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy))); b = min(b, math.hypot(x - x0 - t * dx, y - y0 - t * dy))
    return b

random.seed(7); used = []
def sample(n, ok, gap):
    out = []
    for _ in range(9000):
        if len(out) >= n: break
        x, y = random.uniform(-8500, 8500), random.uniform(-8500, 8500); h = hit(x, y)
        if h and ok(h[0].z, h[1].z, dtrail(x, y)) and all((x - u) ** 2 + (y - v) ** 2 >= max(gap, g) ** 2 for u, v, g in used):
            used.append((x, y, gap)); out.append((x, y, h[0].z))
    return out

def actor(label, meshes, prof, tags=()):
    a = EA.spawn_actor_from_class(unreal.Actor, unreal.Vector(OX, OY, 0)); a.set_actor_label(label); a.set_folder_path('Ilha_Ferro'); a.tags = list(tags); out = []
    for path in meshes:
        SD.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=SD.k2_gather_subobject_data_for_instance(a)[0], new_class=HISM))
        c = [q for q in a.get_components_by_class(HISM) if q.get_editor_property('static_mesh') is None][0]
        c.set_editor_property('static_mesh', unreal.load_asset(path)); c.set_editor_property('mobility', unreal.ComponentMobility.STATIC); c.set_collision_profile_name(prof); out.append(c)
    a.set_actor_location(unreal.Vector(OX, OY, 0), False, False); return out

def put(c, p, s, sink, tilt=0.):
    r = unreal.Rotator(roll=random.uniform(-tilt, tilt), pitch=random.uniform(-tilt, tilt), yaw=random.uniform(0, 360)); c.add_instance(unreal.Transform(unreal.Vector(p[0], p[1], p[2] - sink * s), r, unreal.Vector(s, s, s)), False)

# minerio: 4 na praia, 5 no primeiro patamar, 4 no alto, a poucos passos da trilha
ore = [p for lo, hi, n in ((250, 700, 4), (900, 1700, 5), (1900, 3200, 4)) for p in sample(n, lambda z, k, d: lo < z < hi and k > .88 and 380 < d < 1700, 650)]
cliff = sample(80, lambda z, k, d: z > 300 and k < .74 and d > 650, 420); rock = sample(60, lambda z, k, d: z > 120 and k > .8 and d > 420, 300)
palm = sample(14, lambda z, k, d: 130 < z < 420 and k > .93 and d > 450, 600); bush = sample(90, lambda z, k, d: z > 330 and k > .86 and d > 380, 170)
c = actor('Ilha_Ferro_Minerio', ['/Game/IoA/Items/Meshes/SM_Rocha_Ferro'], 'BlockAllDynamic')[0]
for p in ore: put(c, p, random.uniform(.95, 1.35), 12, 6)
cs = actor('Ilha_Ferro_Falesias', [paths['SM_Stone_3'], paths['SM_Stone_Boulder_1']], 'BlockAllDynamic', ['NoHarvest'])
for i, p in enumerate(cliff): put(cs[i % 3 > 0], p, random.uniform(1.4, 2.6), 30, 14)
cs = actor('Ilha_Ferro_Pedras', [paths[k] for k in ('SM_Stone_1', 'SM_Stone_2', 'SM_Stone_3')], 'BlockAllDynamic')
for i, p in enumerate(rock): put(cs[i % 3], p, random.uniform(.8, 1.3), 5, 5)
cs = actor('Ilha_Ferro_Coqueiros', [paths['SM_Coqueiro'], paths['SM_Coqueiro_Cocos']], 'BlockAllDynamic')
for p in palm:
    s = random.uniform(.85, 1.15); t = unreal.Transform(unreal.Vector(p[0], p[1], p[2] - 10), unreal.Rotator(roll=0, pitch=0, yaw=random.uniform(0, 360)), unreal.Vector(s, s, s))
    for c in cs: c.add_instance(t, False)
cs = actor('Ilha_Ferro_Arbustos', [paths['SM_Fol_Bush_1'], paths['SM_Fol_Bush_2']], 'NoCollision')
for i, p in enumerate(bush): put(cs[i % 2], p, random.uniform(.7, 1.2), 3)
print('minerio', [round(p[2]) for p in ore], 'falesias', len(cliff), 'pedras', len(rock), 'coqueiros', len(palm), 'arbustos', len(bush))
isl = a = c = cs = s = None
