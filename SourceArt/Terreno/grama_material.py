"""Grama que se abre quando alguem passa. Rodar no editor (fora do Play):
exec(open(r'<projeto>/SourceArt/Terreno/grama_material.py').read()); fazer()
Cria MPC_Grama (Pe0..Pe3: pe do personagem em xyz e raio em w, escritos por UIoAGrassBend) e a funcao MF_Grama_Abre,
e soma a funcao ao vento das tres gramas. A grama da floresta ganha uma copia do material do pacote, que fica intacto."""
import unreal
ML = unreal.MaterialEditingLibrary; E = unreal.EditorAssetLibrary; AT = unreal.AssetToolsHelpers.get_asset_tools()
M = '/Game/IoA/Materials'; WPO = unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET
HLSL = """float3 o = 0; float4 A[4] = {A0, A1, A2, A3};
float h = saturate(L.z / 35.0);
for (int i = 0; i < 4; i++)
{
    float2 d = P.xy - A[i].xy; float n = length(d);
    float f = saturate(1.0 - n / max(A[i].w, 0.001)) * step(1.0, A[i].w) * saturate(2.0 - abs(P.z - A[i].z) / 60.0);
    f = f * (2.0 - f);
    o += float3(d / max(n, 1.0) * 30.0, -0.55 * max(L.z, 0.0)) * f * h;
}
return o;"""

def colecao():
    p = M + '/MPC_Grama'
    c = unreal.load_asset(p) if E.does_asset_exist(p) else AT.create_asset('MPC_Grama', M, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if len(c.get_editor_property('vector_parameters')) != 4:
        v = []
        for i in range(4):
            x = unreal.CollectionVectorParameter(); x.set_editor_property('parameter_name', 'Pe%d' % i); x.set_editor_property('default_value', unreal.LinearColor(0, 0, 0, 0)); v.append(x)
        c.set_editor_property('vector_parameters', v)
    E.save_loaded_asset(c, False); return c

def funcao(c):
    p = M + '/MF_Grama_Abre'
    if E.does_asset_exist(p): f = unreal.load_asset(p); ML.delete_all_material_expressions_in_function(f)
    else: f = AT.create_asset('MF_Grama_Abre', M, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
    n = lambda k, x, y: ML.create_material_expression_in_function(f, getattr(unreal, 'MaterialExpression' + k), x, y)
    w = n('WorldPosition', -900, -200); w.set_editor_property('world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    t = n('TruncateLWC', -650, -200); ML.connect_material_expressions(w, '', t, '')
    l = n('PreSkinnedPosition', -900, 0); cu = n('Custom', -300, 0); I = []
    for k in ('P', 'L', 'A0', 'A1', 'A2', 'A3'):
        i = unreal.CustomInput(); i.set_editor_property('input_name', k); I.append(i)
    cu.set_editor_property('inputs', I); cu.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3); cu.set_editor_property('code', HLSL); cu.set_editor_property('description', 'Grama abre')
    r = [ML.connect_material_expressions(t, '', cu, 'P'), ML.connect_material_expressions(l, '', cu, 'L')]
    for i in range(4):
        a = n('CollectionParameter', -650, 150 + 120 * i); a.set_editor_property('collection', c); a.set_editor_property('parameter_name', 'Pe%d' % i); r.append(ML.connect_material_expressions(a, '', cu, 'A%d' % i))
    o = n('FunctionOutput', 0, 0); r.append(ML.connect_material_expressions(cu, '', o, '')); ML.update_material_function(f); E.save_loaded_asset(f, False); print('funcao ligada', r); return f

def soma(p, f):
    m = unreal.load_asset(p); a = ML.get_material_property_input_node(m, WPO); s = ML.get_material_property_input_node_output_name(m, WPO)
    if isinstance(a, unreal.MaterialExpressionAdd) and a.get_editor_property('desc') == 'Grama abre': print(p, 'ja tinha'); return
    x, y = a.get_editor_property('material_expression_editor_x'), a.get_editor_property('material_expression_editor_y')
    c = ML.create_material_expression(m, unreal.MaterialExpressionMaterialFunctionCall, x, y + 260); c.set_editor_property('material_function', f)
    d = ML.create_material_expression(m, unreal.MaterialExpressionAdd, x + 300, y + 80); d.set_editor_property('desc', 'Grama abre')
    r = [ML.connect_material_expressions(a, '' if s in ('Result', 'None') else s, d, 'A'), ML.connect_material_expressions(c, '', d, 'B'), ML.connect_material_property(d, '', WPO)]
    ML.recompile_material(m); print(p, r, E.save_loaded_asset(m, False), ML.get_statistics(m).num_vertex_shader_instructions)

def fazer():
    f = funcao(colecao()); soma(M + '/Master/M_GrassCard', f); soma(M + '/Master/M_Grass', f)
    S = '/Game/StyleHex_Studio/'; m = M + '/Master/M_ForestGrass'; b = M + '/Instances/MI_ForestGrass_Base'
    if not E.does_asset_exist(m): E.duplicate_asset(S + 'Shared_Resources/Free_Packs/Master_Materials/M_Foliage_Grass_Master_STARTER', m)
    if not E.does_asset_exist(b): E.duplicate_asset(S + 'Free_Packs/FREE_Stylized_Forest_Sample/Materials/Mat_Foliage/MI_Fol_Grass_Atlas', b)
    soma(m, f); i = unreal.load_asset(b); ML.set_material_instance_parent(i, unreal.load_asset(m)); ML.update_material_instance(i); E.save_loaded_asset(i, False)
    g = unreal.load_asset(M + '/Instances/MI_ForestGrass'); ML.set_material_instance_parent(g, i); ML.update_material_instance(g); print('floresta', E.save_loaded_asset(g, False), g.get_base_material().get_path_name())
