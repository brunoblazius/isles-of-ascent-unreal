"""Cria M_Mar_Arrebentacao, importa a faixa da costa (blender/scripts/praia_faixa.py) e a coloca no mapa aberto.
Rodar no Python do editor do Unreal, com o L_Island01_Blockout aberto e o Play fechado: exec(open(r'...').read()).
O mapa fica alterado, sem salvar."""
import unreal
E, L, A = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.AssetToolsHelpers.get_asset_tools()
RAIZ, PASTA = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), '/Game/IoA/Environment/Water'
# D: metros ate a linha da agua (+ mar). W: posicao no mundo em metros. T: segundos. F: forca do mar 0-1. Z: altura do ponto em cm.
# Devolve x: subida da onda (cm), y: espuma 0-1, z: corpo da onda 0-1.
ONDA = """
float n = sin(W.x*0.031+1.3)+sin(W.y*0.037+W.x*0.013+0.7)+0.5*sin(W.x*0.09-W.y*0.075);
float along = W.x*0.11+W.y*0.09;
float3 o = float3(0,0,0);
for (int i=0;i<2;i++)
{
  float ph = T/9.0+0.5*i+0.16*n+50.0;
  float k = floor(ph), p = ph-k;
  float amp = lerp(0.45,1.0,smoothstep(-0.7,0.8,sin(along+k*2.4+i*1.7)+0.4*sin(along*2.7+k)));
  float far0 = lerp(8.0,13.0,F), H = lerp(12.0,46.0,F)*amp, R = lerp(1.6,4.6,F)*amp;
  if (p<0.62)
  {
    float x = p/0.62, front = lerp(far0,0.2,pow(x,0.85)), e = D-front;
    float h = H*smoothstep(0.0,0.4,x)*(1.0-smoothstep(0.78,1.0,x));
    float g = exp(-e*e/(e<0 ? 0.8 : 2.6));
    o.x += h*g; o.z = max(o.z,g*smoothstep(0.05,0.4,x)*(1.0-smoothstep(0.85,1.0,x)));
    float crest = smoothstep(-0.9,-0.25,e)*exp(-max(e,0.0)/lerp(0.5,3.2,x));
    o.y = max(o.y,crest*smoothstep(lerp(0.4,0.15,F),lerp(0.75,0.45,F),x)*lerp(0.75,1.0,amp));
  }
  else
  {
    float q = (p-0.62)/0.38, front = 0.2-R*sin(3.14159*pow(q,0.62)), e = D-front;
    float sheet = smoothstep(-0.12,0.12,e)*(1.0-smoothstep(0.8,3.6,D));
    float lace = max(exp(-max(e,0.0)*1.3),0.55*(1.0-q));
    o.y = max(o.y,sheet*lace*(1.0-smoothstep(0.55,1.0,q)));
    o.z = max(o.z,0.5*sheet*(1.0-q));
  }
}
o.y = max(o.y,0.22*exp(-D*D*1.2));
float alto = 1.0-smoothstep(45.0+70.0*F,80.0+90.0*F,Z);
float longe = 1.0-smoothstep(11.0,14.5,D);
return o*alto*longe;
"""
def material():
    p = PASTA + '/M_Mar_Arrebentacao'
    m = unreal.load_asset(p) if E.does_asset_exist(p) else A.create_asset('M_Mar_Arrebentacao', PASTA, unreal.Material, unreal.MaterialFactoryNew())
    L.delete_all_material_expressions(m)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    X = lambda c, x, y: L.create_material_expression(m, getattr(unreal, 'MaterialExpression' + c), x, y); P = L.connect_material_expressions
    MP = unreal.MaterialProperty
    uv = X('TextureCoordinate', -1700, 0); d = X('ComponentMask', -1500, 0); d.set_editor_property('r', False); d.set_editor_property('g', True); P(uv, '', d, '')
    wp = X('WorldPosition', -1900, 200); wp.set_editor_property('world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    xy = X('ComponentMask', -1650, 150); xy.set_editor_property('r', True); xy.set_editor_property('g', True); P(wp, '', xy, '')
    z = X('ComponentMask', -1650, 300); z.set_editor_property('r', False); z.set_editor_property('g', False); z.set_editor_property('b', True); P(wp, '', z, '')
    mt = X('Divide', -1480, 150); mt.set_editor_property('const_b', 100.); P(xy, '', mt, 'A'); t = X('Time', -1500, 420)
    f = X('CollectionParameter', -1500, 520); f.set_editor_property('collection', unreal.load_asset(PASTA + '/MPC_Mar')); f.set_editor_property('parameter_name', 'Forca')
    def custom(nome, codigo, entradas, tipo, x, y):
        c = X('Custom', x, y); c.set_editor_property('code', codigo); c.set_editor_property('description', nome); c.set_editor_property('output_type', tipo); L_ = []
        for k, _ in entradas:
            q = unreal.CustomInput(); q.set_editor_property('input_name', k); L_.append(q)
        c.set_editor_property('inputs', L_)
        for k, src in entradas: P(src, '', c, k)
        return c
    F3, F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    onda = custom('Onda', ONDA, (('D', d), ('W', mt), ('T', t), ('F', f), ('Z', z)), F3, -1150, 150)
    tex = []
    for i, (esc, vx) in enumerate(((3.1, .035), (1.27, -.05))):
        u = custom(f'UV{i}', f'return W/{esc}+T*float2({vx},{-vx*.6});', (('W', mt), ('T', t)), unreal.CustomMaterialOutputType.CMOT_FLOAT2, -1150, 500 + 250 * i)
        s = X('TextureSample', -900, 500 + 250 * i); s.set_editor_property('texture', unreal.load_asset('/Water/Textures/Foam/T_WaterFlow_01_Foam_Tiled')); P(u, '', s, 'UVs'); tex.append(s)
    # Espuma: a textura aparece aos poucos conforme a quantidade; perto de 1 fica quase cheia.
    esp = custom('Espuma', 'float t=saturate(A.r*0.65+B.r*0.5); float c=saturate(O.y); return smoothstep(1.0-c,1.0-c*0.55,t+0.35*c)*smoothstep(0.0,0.15,c);', (('O', onda), ('A', tex[0]), ('B', tex[1])), F1, -500, 350)
    cor = custom('Cor', 'return lerp(float3(0.03,0.13,0.17),float3(0.82,0.88,0.88),E);', (('E', esp),), F3, -250, 50)
    op = custom('Opacidade', 'return saturate(max(E*0.92,O.z*0.26));', (('E', esp), ('O', onda)), F1, -250, 300)
    wpo = custom('Subida', 'return float3(0,0,O.x);', (('O', onda),), F3, -250, 600)
    L.connect_material_property(cor, '', MP.MP_BASE_COLOR); L.connect_material_property(op, '', MP.MP_OPACITY); L.connect_material_property(wpo, '', MP.MP_WORLD_POSITION_OFFSET)
    r = X('Constant', -250, 180); r.set_editor_property('r', .45); L.connect_material_property(r, '', MP.MP_ROUGHNESS)
    L.recompile_material(m); E.save_loaded_asset(m, False); return m
def malhas(m):
    t = unreal.AssetImportTask(); t.filename = RAIZ + 'blender/Itens/Export/SM_Praia_Ondas.fbx'; t.destination_path = PASTA + '/Praia'; t.automated = True; t.replace_existing = True; t.save = False
    o = unreal.FbxImportUI(); o.set_editor_property('import_mesh', True); o.set_editor_property('import_as_skeletal', False); o.set_editor_property('import_materials', False); o.set_editor_property('import_textures', False); o.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    s = o.static_mesh_import_data; s.set_editor_property('combine_meshes', False); s.set_editor_property('auto_generate_collision', False); s.set_editor_property('generate_lightmap_u_vs', False); t.options = o; A.import_asset_tasks([t]); M = []
    for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path(PASTA + '/Praia', True):
        s = a.get_asset()
        if isinstance(s, unreal.StaticMesh):
            s.set_material(0, m); s.set_editor_property('positive_bounds_extension', unreal.Vector(0, 0, 80)); b = s.get_editor_property('nanite_settings'); b.set_editor_property('enabled', False); s.set_editor_property('nanite_settings', b); E.save_loaded_asset(s, False); M.append(s)
    return M
def mapa(M):
    S = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in S.get_all_level_actors():
        if a.get_actor_label().startswith('Praia_Ondas_'): S.destroy_actor(a)
    for s in M:
        a = S.spawn_actor_from_object(s, unreal.Vector(0, 0, 0)); a.set_actor_label('Praia_Ondas_' + s.get_name().replace('SM_Praia_', '')); a.set_folder_path('Agua/Praia'); c = a.static_mesh_component
        c.set_collision_profile_name('NoCollision'); c.set_editor_property('cast_shadow', False); c.set_editor_property('ld_max_draw_distance', 26000.); c.set_editor_property('can_ever_affect_navigation', False); c.set_editor_property('translucency_sort_priority', 1)
