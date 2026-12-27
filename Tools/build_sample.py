"""Builds the sample inside Unreal: brings in the models, pictures, sounds and movements from the Import folder,
makes the surfaces and puts everything on the map. Started by "Build sample.bat"; it can be run again at any time."""
import ctypes, json, os, re, shutil, traceback
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..'))
IMPORT = os.path.join(ROOT, 'Import')
GAME = '/Game/Jade'
eas = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
problems = []
KEEP = os.environ.get('JADE_KEEP') == '1'   # models that are there already stay as they are; only surfaces and the map are made again


def ours(name):
    return unreal.load_class(None, '/Script/JadeSample.' + name)


def read(name):
    with open(os.path.join(IMPORT, name), encoding='utf8') as f:
        return json.load(f)


def note(text):
    problems.append(text)
    unreal.log_warning('Jade: ' + text)


def put(thing, **values):
    """Sets what this version of Unreal knows and says what it does not."""
    for name, value in values.items():
        try:
            thing.set_editor_property(name, value)
        except Exception as e:
            note('%s has no %s (%s)' % (type(thing).__name__, name, str(e)[:120]))


# ---------------------------------------------------------------- bringing files in
def task(path, folder, name):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=path, destination_path=folder, destination_name=name, automated=True, replace_existing=True, save=False).items():
        t.set_editor_property(k, v)
    return t


def pictures(wanted):
    """wanted: name -> (file, flat, turn green round). Gives name -> texture."""
    folder, out = GAME + '/Pictures', {}
    jobs = [task(os.path.join(IMPORT, 'textures', f), folder, n) for n, (f, _, _) in wanted.items() if not eas.does_asset_exist(folder + '/' + n)]
    if jobs:
        tools.import_asset_tasks(jobs)
    for n, (f, flat, green) in wanted.items():
        t = eas.load_asset(folder + '/' + n)
        if not t:
            note('picture is missing: ' + f)
            continue
        relief = n.endswith('_n') or flat == 'relief'
        put(t, srgb=not flat, compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP if relief else unreal.TextureCompressionSettings.TC_MASKS if flat else unreal.TextureCompressionSettings.TC_DEFAULT)
        if relief:
            put(t, flip_green_channel=bool(green), lod_group=unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        eas.save_loaded_asset(t, False)
        out[n] = t
    return out


PIPE = None


def pipeline(skeletal, nanite=True):
    """The settings for reading models: one shape for each file, no surfaces of its own."""
    path = '%s/_Work/%s' % (GAME, 'PipeSkeletal' if skeletal else 'PipeOnce' if nanite else 'PipeOncePlain')
    if eas.does_asset_exist(path):
        return path
    source = next((s for s in ('/Interchange/Pipelines/DefaultGLTFAssetsPipeline', '/Interchange/Pipelines/DefaultAssetsPipeline') if eas.does_asset_exist(s)), None)
    if not source or not eas.duplicate_asset(source, path):
        note('no import settings to copy')
        return None
    p = eas.load_asset(path)
    for part, values in {
        'material_pipeline': dict(import_materials=False),
        'mesh_pipeline': dict(import_static_meshes=not skeletal, import_skeletal_meshes=skeletal, combine_static_meshes_behavior=unreal.InterchangeCombineStaticMeshesBehavior.ALL, combine_skeletal_meshes_behavior=unreal.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON, import_morph_targets=True, generate_lightmap_u_vs=False, build_nanite=nanite and not skeletal, create_physics_asset=False),
        'animation_pipeline': dict(import_animations=skeletal),
        # everything a still shape needs is set before it is built, so that it is built once
        **({} if skeletal else {'common_meshes_properties': dict(use_full_precision_u_vs=True, recompute_normals=False, recompute_tangents=True)}),
    }.items():
        try:
            put(p.get_editor_property(part), **values)
        except Exception as e:
            note('import settings %s: %s' % (part, str(e)[:120]))
    try:
        put(p.get_editor_property('material_pipeline').get_editor_property('texture_pipeline'), import_textures=False)
    except Exception as e:
        note('import settings for pictures: ' + str(e)[:120])
    eas.save_loaded_asset(p, False)
    return path


def model(path, folder, skeletal=False, nanite=True):
    """Reads one .glb and gives everything that came out of it."""
    before = set(eas.list_assets(folder, True, False))
    done, pipe = False, pipeline(skeletal, nanite)
    try:
        source, how = unreal.InterchangeManager.create_source_data(path), unreal.ImportAssetParameters()
        put(how, is_automated=True, replace_existing=True)
        if pipe:
            how.set_editor_property('override_pipelines', [unreal.SoftObjectPath(pipe + '.' + pipe.rsplit('/', 1)[1])])
        done = unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(folder, source, how) is not False
    except Exception as e:
        note('new importer: ' + str(e)[:160])
    if not done or not (set(eas.list_assets(folder, True, False)) - before):
        tools.import_asset_tasks([task(path, folder, '')])
    return [eas.load_asset(a) for a in eas.list_assets(folder, True, False) if a not in before]


def move(asset, path):
    if asset.get_path_name().split('.')[0] == path:
        return asset
    if eas.does_asset_exist(path):
        eas.delete_asset(path)
    if not eas.rename_loaded_asset(asset, path):
        note('could not name ' + path)
    return eas.load_asset(path) or asset


# ---------------------------------------------------------------- surfaces
class Sheet:
    """A little help for drawing a material."""
    def __init__(self, name, **settings):
        path = GAME + '/Materials/' + name
        self.m = eas.load_asset(path) if eas.does_asset_exist(path) else tools.create_asset(name, GAME + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
        mel.delete_all_material_expressions(self.m)   # drawn anew, but whatever uses it keeps it
        put(self.m, **settings)
        self.y = 0

    def add(self, kind, x=-600, **values):
        self.y += 160
        e = mel.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + kind), x, self.y)
        put(e, **values)
        return e

    def scalar(self, name, value):
        return self.add('ScalarParameter', -1000, parameter_name=name, default_value=value)

    def vector(self, name, value):
        return self.add('VectorParameter', -1000, parameter_name=name, default_value=unreal.LinearColor(*value))

    def picture(self, name, default, relief=False, flat=False):
        kind = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if relief else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS if flat else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        return self.add('TextureSampleParameter2D', -1000, parameter_name=name, texture=eas.load_asset(PLAIN if flat else default), sampler_type=kind)

    def code(self, text, inputs, size=3):
        """A few lines of shader code. inputs: name -> (expression, output)."""
        kinds = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 2: unreal.CustomMaterialOutputType.CMOT_FLOAT2, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}
        slots = []
        for name in inputs:
            i = unreal.CustomInput()
            i.set_editor_property('input_name', name)
            slots.append(i)
        e = self.add('Custom', -400, code=text, output_type=kinds[size], inputs=slots)
        for name, (source, output) in inputs.items():
            if not mel.connect_material_expressions(source, output, e, name):
                note('%s: %s is not connected' % (self.m.get_name(), name))
        return e

    def out(self, e, output, prop):
        if not mel.connect_material_property(e, output, getattr(unreal.MaterialProperty, 'MP_' + prop)):
            note('%s: %s is not connected' % (self.m.get_name(), prop))

    def finish(self, *usage):
        for u in usage:
            try:
                mel.set_base_material_usage(self.m, getattr(unreal.MaterialUsage, 'MATUSAGE_' + u))
            except Exception as e:
                note('usage %s: %s' % (u, str(e)[:80]))
        mel.recompile_material(self.m)
        eas.save_loaded_asset(self.m, False)
        return self.m


WHITE, BUMP, PLAIN = '/Engine/EngineResources/WhiteSquareTexture', '/Engine/EngineMaterials/FlatNormal', GAME + '/Pictures/T_plain'
# Painted: 0 not at all, 1 on the corners in bytes, 2 on the corners in fine steps, which Unreal leaves as they are
PAINTED = 'float3 c = Color.rgb * Map.rgb; float3 v = Painted > 1.5 ? Vertex.rgb : pow(max(Vertex.rgb, 0.0), 2.2); return c * lerp(float3(1, 1, 1), v, saturate(Painted));'
# nothing real throws back more light than white paint: above half of the limit the color comes near to it slowly
LIMITED = PAINTED.replace('return c *', 'c = c *') + ' float top = max(c.r, max(c.g, c.b)), knee = Brightest * 0.6, room = Brightest - knee; return top > knee ? c * (knee + room * (1.0 - exp(-(top - knee) / room))) / top : c;'
RELIEF = 'return normalize(float3(N.xy * S, max(N.z, 0.05)));'


DYE = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dye.hlsl'), encoding='utf8').read()


def dyed(s, color, whole=None):
    """The clothes a person came in, in another color: desert, arctic or cherry. Which one is told by the body itself (number 1 of its own numbers)."""
    place = s.add('VertexInterpolator', -900)
    game = s.code('return float3(P.x, P.z, P.y) / 100.0 * Rest.x + float3(0.0, Rest.y, 0.0);', dict(P=(s.add('PreSkinnedPosition', -1400), ''), Rest=(s.vector('Rest', (1, 0, 0, 0)), 'RGB')))
    mel.connect_material_expressions(game, '', place, '')
    return s.code(DYE, dict(C=(color, ''), P=(place, ''), Dye=(s.add('ScalarParameter', -1000, parameter_name='Dye', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=1), ''), Whole=(whole or s.scalar('NeverDyed', 0.0), '')))


def text(name):
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), name), encoding='utf8') as f: return f.read()


def soiled(s, color, rough, more=()):
    """Mud and water on a body and its clothes (JadeDirt.cpp): sixteen numbers of the body's own, from the third on, then how its places are counted. color, rough: how it looks clean. Gives both back, dirty."""
    own = lambda n, name, kind='VectorParameter': s.add(kind, -1500, parameter_name=name, use_custom_primitive_data=True, primitive_data_index=n, default_value=unreal.LinearColor(0, 0, 0, 0) if kind[0] == 'V' else 0.0)
    place = s.code('return float3(P.x, P.z, P.y) / 100.0 * Size + float3(0.0, Lift, 0.0);', dict(P=(s.add('PreSkinnedPosition', -1500), ''), Size=(own(18, 'RestSize', 'ScalarParameter'), ''), Lift=(own(19, 'RestLift', 'ScalarParameter'), '')))
    grime = s.code(text('dirt_vertex.hlsl'), dict(P=(place, ''), **{k: (own(2 + 4 * i, 'Dirt' + k), 'RGBA') for i, k in enumerate('ABCD')}), 2)
    across = []
    for e in (place, grime):
        across.append(s.add('VertexInterpolator', -900))
        mel.connect_material_expressions(e, '', across[-1], '')
    both = s.code(text('dirt.hlsl'), dict(C=color, R=rough, G=(across[1], ''), P=(across[0], '')), 4)
    return s.code('return A.rgb;', dict(A=(both, ''))), s.code('return A.w;', dict(A=(both, '')), 1)


def mired(s, color, rough):
    """The same for vehicles (JadeCar.cpp): where the part sits, how muddy, and the measures of the vehicle, from the first number on."""
    own = lambda n, name: (s.add('VectorParameter', -1500, parameter_name=name, use_custom_primitive_data=True, primitive_data_index=n, default_value=unreal.LinearColor(0, 0, 0, 0)), 'RGBA')
    both = s.code(text('mire.hlsl'), dict(C=color, R=rough, L=(s.add('LocalPosition', -1500), ''), At=own(0, 'PartAt'), Mire=own(4, 'Mire'), Axle=own(8, 'Axle'), **{'Z%d' % i: own(12 + 4 * i, 'Washed%d' % i) for i in range(6)}), 4)
    return s.code('return A.rgb;', dict(A=(both, ''))), s.code('return A.w;', dict(A=(both, '')), 1)


def ending(s, always=False):
    """Skin and scraps of the old hair that end below a hairstyle: only in the twins whose names end in _cut."""
    place = s.add('VertexInterpolator', -900)
    mel.connect_material_expressions(s.add('PreSkinnedPosition', -1500), '', place, '')
    plan = s.add('TextureObjectParameter', -1500, parameter_name='CutMap', texture=eas.load_asset(PLAIN), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    both = s.code(text('cut.hlsl'), dict(P=(place, ''), Map=(plan, ''), From=(s.vector('CutFrom', (0, 0, 0, 0)), 'RGB'), Dim=(s.vector('CutDim', (1, 1, 1, 1)), 'RGBA'), Step=(s.scalar('CutStep', 1.0), ''), Rows=(s.scalar('CutRows', 1.0), '')), 2)
    # where the new skin runs out it leaves single dots empty, and exactly those are drawn here
    mask = s.code('return Both.x > 0.5 || Both.y > 0.01 + 0.98 * InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) ? 0.0 : 1.0;', dict(Both=(both, '')), 1)
    if not always:
        w = s.add('StaticSwitchParameter', -200, parameter_name='Cut', default_value=False)
        mel.connect_material_expressions(mask, '', w, 'True')
        mel.connect_material_expressions(s.add('Constant', -400, r=1.0), '', w, 'False')
        mask = w
    s.out(mask, '', 'OPACITY_MASK')


def masters():
    U, S = unreal, {}
    # white as a plain number, not as a color: the placeholder for pictures that hold measures
    if not eas.does_asset_exist(PLAIN):
        plain = eas.duplicate_asset(WHITE, PLAIN)
        put(plain, srgb=False, compression_settings=U.TextureCompressionSettings.TC_MASKS)
        eas.save_loaded_asset(plain, False)
    base = lambda s: (s.vector('Color', (1, 1, 1, 1)), s.picture('Map', WHITE), s.add('VertexColor', -1000), s.scalar('Painted', 0.0))

    def common(s, relief=True):
        c, m, v, p = base(s)
        s.out(s.code(LIMITED, dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), Brightest=(s.scalar('Brightest', .85), ''))), '', 'BASE_COLOR')
        s.out(s.scalar('Roughness', .8), '', 'ROUGHNESS')
        s.out(s.scalar('Metallic', 0.0), '', 'METALLIC')
        if relief:
            s.out(s.code(RELIEF, dict(N=(s.picture('Relief', BUMP, relief=True), 'RGB'), S=(s.scalar('ReliefStrength', 1.0), ''))), '', 'NORMAL')
        return c, m, v, p

    def shade(s, v, p):
        s.out(s.code('return lerp(1.0, saturate(0.35 + 0.65 * A), saturate(Painted));', dict(A=(v, 'A'), Painted=(p, '')), 1), '', 'AMBIENT_OCCLUSION')

    s = Sheet('M_Surface')
    c, m, v, p = common(s)
    shade(s, v, p)
    s.out(s.code('return Glow.rgb * Map.rgb * Power;', dict(Glow=(s.vector('Glow', (0, 0, 0, 1)), ''), Map=(s.picture('GlowMap', WHITE), 'RGB'), Power=(s.scalar('GlowPower', 1.0), ''))), '', 'EMISSIVE_COLOR')
    s.out(s.scalar('Shine', .5), '', 'SPECULAR')
    S['surface'] = s.finish('SKELETAL_MESH', 'INSTANCED_STATIC_MESHES', 'NANITE', 'MORPH_TARGETS')

    # the same on a vehicle, where mud can stick
    s = Sheet('M_Shell')
    c, m, v, p = common(s)
    shade(s, v, p)
    color, rough = mired(s, (s.code(LIMITED, dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), Brightest=(s.scalar('Brightest', .85), ''))), ''), (s.scalar('Roughness', .8), ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.code('return Glow.rgb * Map.rgb * Power;', dict(Glow=(s.vector('Glow', (0, 0, 0, 1)), ''), Map=(s.picture('GlowMap', WHITE), 'RGB'), Power=(s.scalar('GlowPower', 1.0), ''))), '', 'EMISSIVE_COLOR')
    S['shell'] = s.finish('NANITE')

    s = Sheet('M_Paint', shading_model=U.MaterialShadingModel.MSM_CLEAR_COAT)
    c, m, v, p = common(s)
    plain = s.scalar('Roughness', .8)
    color, rough = mired(s, (s.code(LIMITED, dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), Brightest=(s.scalar('Brightest', .85), ''))), ''), (plain, ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.code('return Coat * (1.0 - saturate((Now - R) * 4.0));', dict(Coat=(s.scalar('Coat', 1.0), ''), Now=(rough, ''), R=(plain, '')), 1), '', 'CUSTOM_DATA0')
    s.out(s.scalar('CoatRoughness', .04), '', 'CUSTOM_DATA1')
    S['paint'] = s.finish('NANITE')

    s = Sheet('M_Leaf', blend_mode=U.BlendMode.BLEND_MASKED, shading_model=U.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, two_sided=True)
    c, m, v, p = common(s)
    shade(s, v, p)
    s.out(s.scalar('Shine', .12), '', 'SPECULAR')   # leaves are not plastic
    s.out(s.code('float3 v = pow(max(Vertex.rgb, 0.0), 2.2); return Color.rgb * Map.rgb * lerp(float3(1, 1, 1), v, Painted) * float3(0.85, 1.0, 0.35) * 0.8;', dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''))), '', 'SUBSURFACE_COLOR')
    s.out(s.picture('Cut', WHITE, flat=True), 'G', 'OPACITY_MASK')
    s.out(s.code('float t = T; return float3(sin(t * 1.3 + P.x * 0.011 + P.z * 0.02) + 0.4 * sin(t * 3.1 + P.y * 0.03), cos(t * 1.1 + P.y * 0.012), 0.3 * sin(t * 2.3 + P.x * 0.02)) * Wind;', dict(T=(s.add('Time', -1000), ''), P=(s.add('WorldPosition', -1000), ''), Wind=(s.scalar('Wind', 1.1), ''))), '', 'WORLD_POSITION_OFFSET')
    S['leaf'] = s.finish('INSTANCED_STATIC_MESHES', 'NANITE')

    s = Sheet('M_Glass', blend_mode=U.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=U.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    c, m, v, p = common(s, relief=False)
    s.out(s.code('return Alpha * lerp(1.0, M, MapAlpha);', dict(Alpha=(s.scalar('Alpha', .3), ''), M=(m, 'A'), MapAlpha=(s.scalar('MapAlpha', 0.0), '')), 1), '', 'OPACITY')
    S['glass'] = s.finish('INSTANCED_STATIC_MESHES')

    s = Sheet('M_Skin', shading_model=U.MaterialShadingModel.MSM_SUBSURFACE_PROFILE, two_sided=True)
    c, m, v, p = common(s)
    clean = s.code(PAINTED.replace('return', 'return pow(max(').replace('saturate(Painted));', 'saturate(Painted)), 0.0), 1.0 + Depth);'), dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), Depth=(s.scalar('Depth', 0.0), '')))
    color, rough = soiled(s, (clean, ''), (s.scalar('Roughness', .8), ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.scalar('Soft', .8), '', 'OPACITY')   # how much light spreads under the skin
    ending(s)
    S['skin'] = s.finish('SKELETAL_MESH', 'MORPH_TARGETS')

    # her one picture holds skin and clothes: only what has the colour of skin lets light through
    s = Sheet('M_Body', shading_model=U.MaterialShadingModel.MSM_SUBSURFACE_PROFILE, two_sided=True)
    c, m, v, p = base(s)
    whole = s.scalar('Skin', 0.0)
    skin = s.code('float3 a = Map.rgb; return max(Skin, saturate((a.r - a.b) * 3.2 - 0.25) * saturate(a.r * 4.0 - 0.5));', dict(Map=(m, 'RGB'), Skin=(whole, '')), 1)
    plain = s.code(PAINTED, dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, '')))
    # light skin is painted nearly white; the sun here is bright enough to bleach it, so it gets back its depth
    mix = s.picture('Mix', WHITE, flat=True)
    clean = s.code('return lerp(C, pow(max(C, 0.0), 1.0 + Depth), Skin);', dict(C=(dyed(s, plain, whole), ''), Skin=(skin, ''), Depth=(s.scalar('Depth', 0.0), '')))
    color, rough = soiled(s, (clean, ''), (s.code('return clamp(M.g, 0.28, 1.0);', dict(M=(mix, 'RGB')), 1), ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.code('return M.b * 0.6 * Metal;', dict(M=(mix, 'RGB'), Metal=(s.scalar('Metal', 1.0), '')), 1), '', 'METALLIC')
    s.out(s.code(RELIEF, dict(N=(s.picture('Relief', BUMP, relief=True), 'RGB'), S=(s.scalar('ReliefStrength', 1.0), ''))), '', 'NORMAL')
    s.out(s.code('return 0.8 * Skin;', dict(Skin=(skin, '')), 1), '', 'OPACITY')
    ending(s)
    S['body'] = s.finish('SKELETAL_MESH', 'MORPH_TARGETS')

    # sleeves and gloves that go with the dyed clothes
    s = Sheet('M_Wear', two_sided=True)
    c, m, v, p = base(s)
    color, rough = soiled(s, (dyed(s, s.code(PAINTED, dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, '')))), ''), (s.scalar('Roughness', .8), ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.scalar('Metallic', 0.0), '', 'METALLIC')
    s.out(s.code(RELIEF, dict(N=(s.picture('Relief', BUMP, relief=True), 'RGB'), S=(s.scalar('ReliefStrength', 1.0), ''))), '', 'NORMAL')
    S['wear'] = s.finish('SKELETAL_MESH', 'MORPH_TARGETS')

    # what the wardrobe holds: woven, darker on the inside, and loose cloth stirs a little when its wearer moves (number 0 of the body's own numbers)
    s = Sheet('M_Cloth', two_sided=True)
    c, m, v, p = base(s)
    uv = s.add('TextureCoordinate', -1400)
    weave = s.code('float2 q = UV * Tile * 24.0; float near = saturate(1.7 - D / 75.0) * Weave; float w = 0.5 + 0.25 * (sin(6.2832 * (q.y + 0.7 * abs(frac(q.x) - 0.5))) + cos(6.2832 * q.x)); return 1.0 + near * (w - 0.5) * 0.7;', dict(UV=(uv, ''), Tile=(s.scalar('Tile', 0.0), ''), Weave=(s.scalar('Weave', 0.0), ''), D=(s.add('PixelDepth', -1400), '')), 1)
    clean = s.code(PAINTED.replace('return', 'return W * (Side > 0.0 ? 1.0 : 0.5) *'), dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), W=(weave, ''), Side=(s.add('TwoSidedSign', -1400), '')))
    color, rough = soiled(s, (clean, ''), (s.code('return clamp(Roughness * M.g, 0.1, 1.0);', dict(Roughness=(s.scalar('Roughness', .9), ''), M=(s.picture('Mix', WHITE, flat=True), 'RGB')), 1), ''))
    s.out(color, '', 'BASE_COLOR'); s.out(rough, '', 'ROUGHNESS')
    s.out(s.scalar('Metallic', 0.0), '', 'METALLIC')
    s.out(s.scalar('Sheen', .3), '', 'SPECULAR')
    s.out(s.code(RELIEF, dict(N=(s.picture('Relief', BUMP, relief=True), 'RGB'), S=(s.scalar('ReliefStrength', 1.0), ''))), '', 'NORMAL')
    flow = s.add('ScalarParameter', -1000, parameter_name='Flow', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=0)
    s.out(s.code('float3 q = P * 0.01; float w = sin(q.x * 19.0 + q.z * 15.0 - T * 9.0) + 0.6 * sin(q.y * 23.0 - q.z * 12.0 - T * 13.0); return N * Loose * Flow * (0.5 + 0.31 * w) * 0.6;', dict(P=(s.add('PreSkinnedPosition', -1400), ''), T=(s.add('Time', -1400), ''), N=(s.add('VertexNormalWS', -1400), ''), Loose=(s.scalar('Loose', 0.0), ''), Flow=(flow, ''))), '', 'WORLD_POSITION_OFFSET')
    S['cloth'] = s.finish('SKELETAL_MESH')

    # the zombies: a shirt and trousers in two colors, worn, dirty towards the ground and stained; every one brings its own twelve numbers
    s = Sheet('M_Dead', two_sided=True)
    own = lambda n, name, value=1.0: s.add('ScalarParameter', -1400, parameter_name=name, default_value=value, use_custom_primitive_data=True, primitive_data_index=n)
    m = s.picture('Map', WHITE)
    numbers = {n: (own(i, n, v), '') for i, (n, v) in enumerate((('Light', 1.0), ('Color', .7), ('Struck', 0.0), ('Dyed', .92), ('ShirtR', .1), ('ShirtG', .1), ('ShirtB', .1), ('LegsR', .05), ('LegsG', .05), ('LegsB', .05), ('Seed', .5)))}
    s.out(s.code(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dead.hlsl'), encoding='utf8').read(), dict(Map=(m, 'RGB'), A=(s.add('TextureCoordinate', -1400, coordinate_index=1), ''), B=(s.add('TextureCoordinate', -1400, coordinate_index=2), ''), **numbers)), '', 'BASE_COLOR')
    s.out(s.scalar('Roughness', .86), '', 'ROUGHNESS')
    s.out(s.scalar('Metallic', 0.0), '', 'METALLIC')
    s.out(s.scalar('Shine', .25), '', 'SPECULAR')
    s.out(s.code(RELIEF, dict(N=(s.picture('Relief', BUMP, relief=True), 'RGB'), S=(s.scalar('ReliefStrength', 1.0), ''))), '', 'NORMAL')
    S['dead'] = s.finish('SKELETAL_MESH')

    # a new head of hair (JadeHair.cpp): every strand is a ribbon that knows its own number, its place along the strand and how far it can swing.
    # The hair's own numbers: its color, how much of it shows on the skin, how it lags behind, the wind in it, the middle of the head and how that turns
    own = lambda s, n, name, kind='VectorParameter': s.add(kind, -1500, parameter_name=name, use_custom_primitive_data=True, primitive_data_index=n, default_value=U.LinearColor(0, 0, 0, 0) if kind[0] == 'V' else 0.0)
    s = Sheet('M_Strand', two_sided=True, blend_mode=U.BlendMode.BLEND_MASKED, shading_model=U.MaterialShadingModel.MSM_HAIR, tangent_space_normal=True)
    v = s.add('VertexColor', -1000)
    many, along = (s.add('TextureCoordinate', -1400, coordinate_index=1), ''), (s.add('TextureCoordinate', -1400), '')
    # every ribbon is three fine hairs side by side, each a little lighter or darker; far away they run together
    s.out(s.code('float lane = floor(UV.x * 2.999), tone = frac(sin(Own.x * 917.3 + lane * 37.7 + Own.y * 151.1) * 43758.5); return saturate(Hair.rgb * 1.5 * pow(max(Vertex.rgb, 0.0), 1.1) * lerp(0.55, 1.35, tone) * lerp(0.5, 1.0, smoothstep(0.0, 0.4, UV.y)));', dict(Hair=(own(s, 0, 'HairColor'), 'RGBA'), Vertex=(v, ''), UV=along, Own=many)), '', 'BASE_COLOR')
    s.out(s.code('float x = UV.x * 3.0, f = abs(frac(x) - 0.5) * 2.0, fine = fwidth(x); return max(smoothstep(0.35, 0.8, fine), f < lerp(0.86, 0.5, UV.y) ? 1.0 : 0.0);', dict(UV=along), 1), '', 'OPACITY_MASK')
    s.out(s.code('return clamp(R + (Own.x - 0.5) * 0.12, 0.2, 0.9);', dict(R=(own(s, 12, 'HairRough', 'ScalarParameter'), ''), Own=many), 1), '', 'ROUGHNESS')
    s.out(s.scalar('Shine', .2), '', 'SPECULAR')   # more makes black hair gray in the sun
    s.out(s.scalar('Scatter', .2), '', 'METALLIC')
    s.out(s.code('return normalize(float3((Own.x - 0.5) * 0.10, 1.0, 0.0));', dict(Own=many)), '', 'NORMAL')
    s.out(s.code('float r = Own.x; float3 d = Sway.xyz * (0.55 + 0.9 * r) + float3(0.7, 1.0, 0.4) * Sway.w * sin(T * (9.0 + 8.0 * r) + r * 40.0 + UV.y * 3.0) + cross(float3(0, 0, Crown.w), P - Crown.xyz) * (0.5 + r); return d * Flex;', dict(
        Own=many, UV=(s.add('TextureCoordinate', -1400), ''), T=(s.add('Time', -1400), ''), P=(s.add('WorldPosition', -1400, world_position_shader_offset=U.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS), ''), Sway=(own(s, 4, 'HairSway'), 'RGBA'), Crown=(own(s, 8, 'HairCrown'), 'RGBA'), Flex=(v, 'A'))), '', 'WORLD_POSITION_OFFSET')
    S['strand'] = s.finish('SKELETAL_MESH')

    # the skin that was missing below the old hair, tinted where the new hair grows; at its rim it runs out over the old skin
    s = Sheet('M_Scalp', two_sided=True, blend_mode=U.BlendMode.BLEND_MASKED, shading_model=U.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
    v = s.add('VertexColor', -1000)
    s.out(s.code('float3 c = pow(max(Vertex.rgb, 0.0), Power * (1.0 + Depth)); float t = UV.x * Hair.a; return pow(max(c, 1e-4), 1.0 - t) * pow(max(Hair.rgb * 0.62, 0.002), t);', dict(Vertex=(v, ''), Power=(s.scalar('Power', 0.91), ''), Depth=(s.scalar('Depth', 0.0), ''), UV=(s.add('TextureCoordinate', -1400), ''), Hair=(own(s, 0, 'HairColor'), 'RGBA'))), '', 'BASE_COLOR')
    s.out(s.scalar('Roughness', .62), '', 'ROUGHNESS')
    s.out(s.scalar('Soft', .8), '', 'OPACITY')
    s.out(s.code('float n = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8); return A > 0.01 + 0.98 * n ? 1.0 : 0.0;', dict(A=(v, 'A')), 1), '', 'OPACITY_MASK')
    S['scalp'] = s.finish('SKELETAL_MESH')

    # the fine edge of the old hair on the forehead and the brows beside it
    s = Sheet('M_Fringe', two_sided=True, blend_mode=U.BlendMode.BLEND_MASKED)
    common(s)
    ending(s, True)
    S['fringe'] = s.finish('SKELETAL_MESH')

    # smoke, dust, sparks and fire (JadeFx.cpp): each little sheet brings its own color, strength, glow and pattern
    s = Sheet('M_Puff', blend_mode=U.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=U.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    own = lambda n: (s.add('PerInstanceCustomData', -1400, data_index=n, const_default_value=0.0), '')
    numbers, uv = [own(n) for n in range(6)], (s.add('TextureCoordinate', -1400), '')
    s.out(s.code('return float3(R, G, B);', dict(R=numbers[0], G=numbers[1], B=numbers[2])), '', 'BASE_COLOR')
    s.out(s.code('return float3(R, G, B) * Glow * 6.0;', dict(R=numbers[0], G=numbers[1], B=numbers[2], Glow=numbers[4])), '', 'EMISSIVE_COLOR')
    s.out(s.scalar('Roughness', 1.0), '', 'ROUGHNESS')
    s.out(s.scalar('Shine', 0.0), '', 'SPECULAR')
    soft = s.code(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'puff.hlsl'), encoding='utf8').read(), dict(UV=uv, Strength=numbers[3], Glow=numbers[4], Seed=numbers[5]), 1)
    fade = s.add('DepthFade', -200, fade_distance_default=14.0)
    mel.connect_material_expressions(soft, '', fade, 'Opacity')
    s.out(fade, '', 'OPACITY')
    s.finish('INSTANCED_STATIC_MESHES')

    # the rings of the target on the range
    s = Sheet('M_Rings', blend_mode=U.BlendMode.BLEND_MASKED)
    uv = (s.add('TextureCoordinate', -1000), '')
    s.out(s.code('float r = length(UV - 0.5) * 2.0 * 512.0 / 500.0; int n = clamp((int)floor((1.0 - r) * 5.0), 0, 4); float3 tone[5] = { float3(0.86, 0.85, 0.80), float3(0.018, 0.020, 0.026), float3(0.03, 0.21, 0.60), float3(0.66, 0.036, 0.028), float3(0.88, 0.54, 0.016) }; float edge = abs(frac((1.0 - r) * 10.0 + 0.5) - 0.5); float3 c = tone[n]; return lerp(n == 1 ? float3(0.5, 0.5, 0.5) : c * 0.25, c, smoothstep(0.02, 0.06, edge));', dict(UV=uv)), '', 'BASE_COLOR')
    s.out(s.code('return step(length(UV - 0.5), 0.499);', dict(UV=uv), 1), '', 'OPACITY_MASK')
    s.out(s.scalar('Roughness', .9), '', 'ROUGHNESS')
    s.finish()

    # the cloth of the parachutes: in the pattern red, green and blue stand for the three colors somebody has chosen; light shines through
    s = Sheet('M_Sail', two_sided=True, shading_model=U.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    uv = (s.add('TextureCoordinate', -1300), '')
    cloth = s.code('float3 c = lerp(P.r * A.rgb + P.g * B.rgb + P.b * C.rgb, pow(max(P.rgb, 0.0), 2.2), Own); return c * Seam.r;', dict(P=(s.picture('Pattern', None, flat=True), 'RGB'), Seam=(s.picture('Seam', None, flat=True), 'RGB'), A=(s.vector('A', (1, .08, .32, 1)), ''), B=(s.vector('B', (.01, .01, .012, 1)), ''), C=(s.vector('C', (1, 1, 1, 1)), ''), Own=(s.scalar('Own', 0), '')))
    s.out(cloth, '', 'BASE_COLOR'); s.out(cloth, '', 'SUBSURFACE_COLOR')
    s.out(s.scalar('Roughness', .62), '', 'ROUGHNESS')
    s.out(s.code('return N * (sin(T * 7.1 + UV.x * 41.0 + UV.y * 9.0) + 0.6 * sin(T * 11.7 - UV.x * 23.0 + UV.y * 17.0)) * 1.4;', dict(N=(s.add('VertexNormalWS', -1000), ''), T=(s.add('Time', -1000), ''), UV=uv)), '', 'WORLD_POSITION_OFFSET')
    s.finish()

    # light over what lies about in the battle: three upright sheets, each with its color as its own numbers
    s = Sheet('M_Beam', shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_ADDITIVE, two_sided=True)
    own = [(s.add('PerInstanceCustomData', -1000, data_index=i, const_default_value=1.0), '') for i in range(3)]
    s.out(s.code('float h = 1.0 - UV.y, e = sin(UV.x * 3.14159); return float3(R, G, B) * (pow(1.0 - h, 1.7) * e * e * e * (0.75 + 0.25 * sin(h * 26.0 - T * 7.0)) * smoothstep(150.0, 900.0, D) * 0.55);', dict(UV=(s.add('TextureCoordinate', -1000), ''), T=(s.add('Time', -1000), ''), R=own[0], G=own[1], B=own[2], D=(s.add('PixelDepth', -1000), ''))), '', 'EMISSIVE_COLOR')
    s.finish('INSTANCED_STATIC_MESHES')

    # the wall of the zone in the battle: a net of light, strongest at the ground and where somebody stands close to it
    s = Sheet('M_Zone', shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_ADDITIVE, two_sided=True)
    s.out(s.code('float2 t = normalize(float2(-N.y, N.x) + 1e-5); float2 q = float2(dot(P.xy, t), P.z) / 100.0; float2 g = abs(frac(float2(q.x + q.y, q.x - q.y) / 3.4) - 0.5); float net = smoothstep(0.455, 0.495, max(g.x, g.y)); float up = exp(-max(P.z, 0.0) / 1300.0); float close = exp(-D / 1500.0); return Color.rgb * up * (0.10 + net * (0.35 + 1.4 * close) + 0.10 * (0.5 + 0.5 * sin(q.y * 1.4 - T * 2.2)));', dict(N=(s.add('VertexNormalWS', -1000), ''), P=(s.add('WorldPosition', -1000), ''), D=(s.add('PixelDepth', -1000), ''), T=(s.add('Time', -1000), ''), Color=(s.vector('Color', (.34, .20, 1.0, 1)), ''))), '', 'EMISSIVE_COLOR')
    s.finish('INSTANCED_STATIC_MESHES')

    # signs made of light in the game Last Stop: the ring in which points count twice, and what hangs over the boxes
    for name, color, text in (
            ('M_Ring', (.08, .75, .62), 'float r = length(UV - 0.5) * 2.0; float edge = smoothstep(0.955, 0.965, r) * (1.0 - smoothstep(0.992, 1.0, r)); return Color.rgb * (edge * (1.6 + 0.6 * sin(T * 3.0)) + 0.006 * step(r, 0.96));'),
            ('M_MarkAmmo', (1.0, .54, .05), 'float2 p = abs(UV - 0.5); float box = max(p.x, p.y), rim = smoothstep(0.40, 0.42, box) * (1.0 - smoothstep(0.45, 0.47, box)); float2 q = float2(frac((UV.x - 0.23) / 0.18) - 0.5, UV.y - 0.52); float shell = step(abs(q.x), 0.32) * step(abs(q.y), 0.19) * step(0.23, UV.x) * step(UV.x, 0.77); return Color.rgb * (rim + shell) * 1.6;'),
            ('M_MarkAid', (.20, .85, .36), 'float2 p = abs(UV - 0.5); float box = max(p.x, p.y), rim = smoothstep(0.40, 0.42, box) * (1.0 - smoothstep(0.45, 0.47, box)); float plus1 = max(step(p.x, 0.08) * step(p.y, 0.25), step(p.y, 0.08) * step(p.x, 0.25)); return Color.rgb * (rim + plus1) * 1.6;')):
        s = Sheet(name, shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_ADDITIVE, two_sided=True)
        s.out(s.code(text, dict(UV=(s.add('TextureCoordinate', -1000), ''), T=(s.add('Time', -1000), ''), Color=(s.vector('Color', (*color, 1)), ''))), '', 'EMISSIVE_COLOR')
        s.finish()

    s = Sheet('M_Glow', shading_model=U.MaterialShadingModel.MSM_UNLIT)
    c, m, v, p = base(s)
    s.out(s.code('float3 c = Color.rgb * Map.rgb; float3 v = pow(max(Vertex.rgb, 0.0), 2.2); return c * lerp(float3(1, 1, 1), v, Painted) * Power;', dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), Power=(s.scalar('GlowPower', 4.0), ''))), '', 'EMISSIVE_COLOR')
    S['glow'] = s.finish('INSTANCED_STATIC_MESHES', 'NANITE')

    # the ground: grass, soil, rock and sand, as much of each as is painted on the corners
    s = Sheet('M_Ground')
    names = ('grass', 'soil', 'rock', 'sand')
    vertex, P = s.add('VertexColor', -1400), s.add('WorldPosition', -1400)
    h1, h2 = s.add('TextureCoordinate', -1400, coordinate_index=1), s.add('TextureCoordinate', -1400, coordinate_index=2)
    near, far = (s.code('return P.xy / 100.0 * %s;' % k, dict(P=(P, '')), 2) for k in ('0.5', '0.115'))
    colours, reliefs = dict(V=(vertex, ''), A=(vertex, 'A'), H1=(h1, ''), H2=(h2, '')), dict(V=(vertex, ''), A=(vertex, 'A'))
    for i, t in enumerate(names):
        for tag, at in (('N', near), ('F', far)):
            e = s.picture('Map_%s_%s' % (t, tag), WHITE)
            mel.connect_material_expressions(at, '', e, 'Coordinates')
            colours['%s%d' % (tag, i)] = (e, 'RGB')
        e = s.picture('Relief_' + t, BUMP, relief=True)
        mel.connect_material_expressions(near, '', e, 'Coordinates')
        reliefs['R%d' % i] = (e, 'RGB')
    share = 'float4 k = float4(pow(max(V.rgb, 0.0), 2.2), A); k = k * k; k /= max(dot(k, 1.0), 0.0001);'
    s.out(s.code(share + ' float3 g = lerp(N0, F0, 0.45) * 1.45, e = lerp(N1, F1, 0.35) * float3(0.98, 1.06, 1.10), r = lerp(N2, F2, 0.5) * 1.35, d = lerp(N3, F3, 0.4) * 1.05; return (g * k.x + e * k.y + r * k.z + d * k.w) * float3(H1.x, H1.y, H2.x);', colours), '', 'BASE_COLOR')
    s.out(s.code(share + ' return normalize(R0 * k.x + R1 * k.y + R2 * k.z + R3 * k.w);', reliefs), '', 'NORMAL')
    s.out(s.scalar('Roughness', .97), '', 'ROUGHNESS')
    S['ground'] = s.finish('NANITE')

    # painted yards and roads with the grain of asphalt
    s = Sheet('M_Road')
    c, m, v, p = base(s)
    at = s.code('return P.xy / 100.0 / Size;', dict(P=(s.add('WorldPosition', -1400), ''), Size=(s.scalar('GrainSize', 2.0), '')), 2)
    grain, relief = s.picture('Grain', WHITE), s.picture('Relief', BUMP, relief=True)
    for e in (grain, relief):
        mel.connect_material_expressions(at, '', e, 'Coordinates')
    s.out(s.code('float g = dot(G, 0.3333) / Mean; float3 paint = lerp(float3(1, 1, 1), pow(max(Vertex.rgb, 0.0), 2.2), Painted); float3 a = Color.rgb * Map.rgb * paint * lerp(1.0, clamp(g, 0.35, 2.6), lerp(0.8, 0.3, Painted)); return a * lerp(float3(0.90, 1.0, 1.12), float3(1, 1, 1), Painted);', dict(Color=(c, ''), Map=(m, 'RGB'), Vertex=(v, ''), Painted=(p, ''), G=(grain, 'RGB'), Mean=(s.scalar('GrainMean', .0245), ''))), '', 'BASE_COLOR')
    s.out(relief, 'RGB', 'NORMAL')
    s.out(s.scalar('Roughness', .9), '', 'ROUGHNESS')
    S['road'] = s.finish('NANITE')

    s = Sheet('M_Water')
    s.out(s.vector('Color', (.010, .030, .036, 1)), '', 'BASE_COLOR')
    # far away the waves are smaller than a point of the picture: there they become a dull shine instead of flickering
    s.out(s.code('float2 p = P.xy / 100.0; float far = max(length(ddx(p)), length(ddy(p))); return 0.06 + 0.17 * saturate(far * 0.9);', dict(P=(s.add('WorldPosition', -1400), '')), 1), '', 'ROUGHNESS')
    s.out(s.code('float2 p = P.xy / 100.0; float far = max(length(ddx(p)), length(ddy(p))), a = 0, b = 0; for (int i = 0; i < 5; i++) { float2 d = float2(cos(i * 2.4 + 0.5), sin(i * 2.4 + 0.5)); float f = 0.7 * pow(1.75, i), w = cos(dot(p, d) * f + T * sqrt(f) * 1.6) * 0.030 * exp(-pow(far * f * 0.6, 2.0)); a += d.x * w; b += d.y * w; } return normalize(float3(a, b, 1.0));', dict(P=(s.add('WorldPosition', -1400), ''), T=(s.add('Time', -1400), ''))), '', 'NORMAL')
    S['water'] = s.finish()

    # rings and spots on the ground of the tennis court: Inner and Outer from the middle (0) to the edge of the sheet (1)
    s = Sheet('M_Mark', shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    uv = s.add('TextureCoordinate', -1000)
    s.out(s.code('return Color.rgb * Power;', dict(Color=(s.vector('Color', (1, 1, 1, 1)), ''), Power=(s.scalar('Power', 1.0), ''))), '', 'EMISSIVE_COLOR')
    s.out(s.code('float r = length(UV - 0.5) * 2.0, e = max(fwidth(r), 0.004) * 1.2 + Soft; return saturate(Alpha) * smoothstep(Inner - e, Inner + 0.0001, r) * (1.0 - smoothstep(Outer - e, Outer, r));', dict(UV=(uv, ''), Inner=(s.scalar('Inner', -1.0), ''), Outer=(s.scalar('Outer', .98), ''), Soft=(s.scalar('Soft', 0.0), ''), Alpha=(s.scalar('Alpha', 1.0), '')), 1), '', 'OPACITY')
    s.finish()

    # mud: a wet surface with every print and rut in it, and puddles that mirror the sky. The heights come from JadeMud.cpp, metres
    s = Sheet('M_Mud', blend_mode=U.BlendMode.BLEND_MASKED, tangent_space_normal=False)
    uv, box, heights = s.add('TextureCoordinate', -1400), s.vector('Box', (0, 0, 30, 30)), s.add('TextureObjectParameter', -1000, parameter_name='Heights', texture=eas.load_asset(PLAIN), sampler_type=U.MaterialSamplerType.SAMPLERTYPE_MASKS)
    shape = dict(UV=(uv, ''), Box=(box, 'RGBA'), H=(heights, ''))
    s.out(s.code('float4 q = H.SampleLevel(HSampler, UV + 0.0275 / Box.zw, 0); float y = max(q.r, q.g > 0.6 ? -0.107 : -1.0); return float3(0, 0, y * 100.0);', shape), '', 'WORLD_POSITION_OFFSET')
    one, two = (s.code(t, dict(UV=(uv, ''), Box=(box, 'RGBA')), 2) for t in ('return UV * Box.zw * 0.62;', 'float2 w = UV * Box.zw; return float2(w.x * 0.8 - w.y * 0.6, w.x * 0.6 + w.y * 0.8) * 0.17;'))
    s1, s2, relief = s.picture('Soil', WHITE), s.picture('Soil2', WHITE), s.picture('Relief', BUMP, relief=True)
    for e, at in ((s1, one), (s2, two), (relief, one)): mel.connect_material_expressions(at, '', e, 'Coordinates')
    seen = dict(shape, S1=(s1, 'RGB'), S2=(s2, 'RGB'), Far=(s.add('PixelDepth', -1400), ''))
    MIRE = '''struct Speck { float h(int2 p) { uint k = uint(p.x + 4096) * 374761393u + uint(p.y + 4096) * 668265263u; k = (k ^ (k >> 13)) * 1274126177u; return float((k ^ (k >> 16)) & 65535u) / 65535.0; }
  float n(float2 p) { float2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); int2 k = int2(i); return lerp(lerp(h(k), h(k + int2(1, 0)), f.x), lerp(h(k + int2(0, 1)), h(k + int2(1, 1)), f.x), f.y); } }; Speck K;
float2 mw = UV * Box.zw, px = 0.055 / Box.zw, mt = UV + 0.5 * px; float4 mq = H.SampleLevel(HSampler, mt, 0);
float ma = H.SampleLevel(HSampler, mt + float2(px.x, 0), 0).r, mb = H.SampleLevel(HSampler, mt - float2(px.x, 0), 0).r, mc = H.SampleLevel(HSampler, mt + float2(0, px.y), 0).r, md = H.SampleLevel(HSampler, mt - float2(0, px.y), 0).r, away = smoothstep(500.0, 3800.0, Far);
float2 slope = float2(ma - mb, mc - md) / 0.11; float curve = (ma + mb + mc + md) * 0.25 - mq.r, grit = dot(S1, 0.33) / 0.06, n1 = K.n(mw * 1.7), n2 = K.n(mw * 0.31 + 4.0), fine = K.n(mw * 21.0);
float deep = -0.105 - mq.r + (grit - 1.0) * 0.0035, pool = smoothstep(-0.003, 0.006, deep) * step(0.55, mq.g), above = max(0.0, -deep);
float wet = saturate(1.18 - above * 5.6 + (n1 - 0.5) * 0.55 + (n2 - 0.5) * 0.7 + mq.b * 0.62 - curve * -9.0) * smoothstep(0.15, 0.7, mq.g), film = smoothstep(0.30, 0.95, wet);
'''
    s.out(s.code(MIRE + '''float3 dry = lerp(float3(0.150, 0.105, 0.068), float3(0.205, 0.150, 0.102), n2), damp = lerp(float3(0.046, 0.029, 0.0175), float3(0.066, 0.042, 0.025), n1);
float3 mud = lerp(dry, damp, smoothstep(0.0, 0.62, wet)) * lerp(clamp(0.52 + 0.48 * grit, 0.4, 1.9), 1.0, 0.45 * wet) * (0.88 + 0.24 * fine); mud *= 1.0 - clamp(curve * 13.0, -0.25, 0.42);
float3 murk = lerp(float3(0.050, 0.033, 0.020), float3(0.082, 0.058, 0.037), n2); return lerp(mud, lerp(mud * 0.62, murk, 1.0 - exp(-max(deep, 0.0) * 34.0)), pool);''', seen), '', 'BASE_COLOR')
    s.out(s.code(MIRE + 'return min(1.0, lerp(lerp(0.93, 0.30, film) + (fine - 0.5) * 0.10 * film + (1.0 - film) * 0.04, 0.045, pool) + away * 0.10 * (1.0 - pool));', seen, 1), '', 'ROUGHNESS')
    s.out(s.code(MIRE + 'return smoothstep(0.06, 0.34, mq.g + (grit - 1.0) * 0.10 + (fine - 0.5) * 0.10) + (K.n(mw * 61.0) - 0.5) * 0.7;', seen, 1), '', 'OPACITY_MASK')
    rings = dict(('R%d' % i, (s.vector('Ring%d' % i, (0, 0, 0, 0)), 'RGBA')) for i in range(8))
    s.out(s.code(MIRE + '''float g = lerp(0.95, 0.40, film) * (1.0 - pool) * (1.0 - 0.6 * mq.b); float2 sl = slope * (1.0 - pool) * 1.15;
float w0 = K.n(mw * 9.0), wx = K.n((mw + float2(0.045, 0)) * 9.0) - w0, wz = K.n((mw + float2(0, 0.045)) * 9.0) - w0; sl += float2(wx, wz) * 0.30 * film * (1.0 - pool) * (1.0 - away);
if (pool > 0.0) { float2 t = float2(T * 0.11, -T * 0.07), q = mw * 5.0; float r0 = K.n(q + t), rx = K.n(q + t + float2(0.12, 0)) - r0, rz = K.n(q + t + float2(0, 0.12)) - r0; float2 w = float2(rx, rz) * 0.085; float4 R[8] = { R0, R1, R2, R3, R4, R5, R6, R7 };
  for (int i = 0; i < 8; i++) { float4 r = R[i]; if (r.w <= 0.0) continue; float2 d = mw - r.xy; float l = length(d) + 0.001, f = l - r.z * 0.62; w += d / l * sin(f * 46.0) * exp(-f * f * 34.0) * exp(-r.z * 1.7) * r.w * 0.30 / (0.5 + l); } sl += w * pool; }
return normalize(float3(-sl.x + N.x * g, -sl.y + N.y * g, 1.0));''', dict(seen, T=(s.add('Time', -1400), ''), N=(relief, 'RGB'), **rings)), '', 'NORMAL')
    S['mud'] = s.finish()

    # a lump of it that flies
    s = Sheet('M_Lump')
    s.out(s.vector('Color', (.115, .074, .045, 1)), '', 'BASE_COLOR'); s.out(s.scalar('Roughness', .32), '', 'ROUGHNESS')
    s.finish('INSTANCED_STATIC_MESHES')

    # the water hose: the hose itself, the stream, and the ground that gets wet (JadeHose.cpp)
    s = Sheet('M_Rubber', two_sided=True)
    s.out(s.vector('Color', (.70, .33, .016, 1)), '', 'BASE_COLOR'); s.out(s.scalar('Roughness', .46), '', 'ROUGHNESS')
    s.finish()
    NOISE = '''struct Rough1 { float h(float2 p) { float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
  float n(float2 p) { float2 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); return lerp(lerp(h(i), h(i + float2(1, 0)), f.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), f.x), f.y); } }; Rough1 K;
'''
    s = Sheet('M_Jet', blend_mode=U.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=U.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    uv, along = (s.add('TextureCoordinate', -1400), ''), dict(Flow=(s.scalar('Flow', 0.0), ''), Wide=(s.scalar('Wide', 0.0), ''))
    s.out(s.vector('Color', (.72, .80, .86, 1)), '', 'BASE_COLOR'); s.out(s.scalar('Roughness', .16), '', 'ROUGHNESS'); s.out(s.scalar('Shine', .5), '', 'SPECULAR')
    s.out(s.code(NOISE + '''float far = UV.y; float2 q = float2(UV.x * lerp(3.0, 7.0, Wide), far * 1.55 - Flow); float a = K.n(q * float2(1.0, 1.0) + 3.0), b = K.n(q * float2(2.3, 3.1) + 11.0), c = K.n(q * float2(4.7, 7.9) + 23.0), n = a * 0.45 + b * 0.33 + c * 0.22;
float tear = max(smoothstep(0.6, 9.0, far), Wide * smoothstep(0.0, 1.6, far)); float body = smoothstep(lerp(-0.1, 0.40, tear), lerp(0.55, 0.74, tear), n);
return saturate(body * lerp(0.62, 0.50, tear) * lerp(1.0, 0.42, Wide) * Fade * Much);''', dict(along, UV=uv, Fade=(s.add('VertexColor', -1400), 'A'), Much=(s.scalar('Much', 1.0), '')), 1), '', 'OPACITY')
    s.finish()
    s = Sheet('M_Wet', material_domain=U.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=U.BlendMode.BLEND_TRANSLUCENT)
    here = dict(UV=(s.add('TextureCoordinate', -1400), ''), Seed=(s.scalar('Seed', 0.0), ''), Much=(s.scalar('Much', 1.0), ''))
    EDGE = NOISE + 'float2 p = (UV - 0.5) * 2.0; float r = length(p), n = K.n(p * 2.6 + Seed) * 0.62 + K.n(p * 6.3 + Seed * 1.7) * 0.38, lies = smoothstep(0.0, 0.30, Much * 1.05 - r * 0.86 + (n - 0.5) * 0.75) * (1.0 - smoothstep(0.80, 1.0, r));'
    s.out(s.code('return lerp(float3(0.020, 0.021, 0.022), float3(0.060, 0.039, 0.024), Mud);', dict(Mud=(s.scalar('Mud', 0.0), ''))), '', 'BASE_COLOR')
    s.out(s.code(EDGE + 'return lerp(0.42, 0.07, smoothstep(0.35, 0.95, Much - r * 0.35 + (n - 0.5) * 0.5));', here, 1), '', 'ROUGHNESS')
    s.out(s.code(EDGE + 'return lies * 0.62 * saturate(Much * 2.2);', here, 1), '', 'OPACITY')
    s.finish()

    # the arcade: screens and boards that shine by themselves, neon words, lines on the cloth, and the things one plays with
    s = Sheet('M_Board', shading_model=U.MaterialShadingModel.MSM_UNLIT)
    s.out(s.code('return Map.rgb * Day;', dict(Map=(s.picture('Map', WHITE), 'RGB'), Day=(s.scalar('Day', 2.4), ''))), '', 'EMISSIVE_COLOR')
    S['board'] = s.finish('NANITE')
    s = Sheet('M_Neon', shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_ADDITIVE, two_sided=True)
    s.out(s.code('return Map.rgb * Map.a * Day;', dict(Map=(s.picture('Map', WHITE), 'RGBA'), Day=(s.scalar('Day', 2.4), ''))), '', 'EMISSIVE_COLOR')
    S['neon'] = s.finish()
    s = Sheet('M_Line', shading_model=U.MaterialShadingModel.MSM_UNLIT, blend_mode=U.BlendMode.BLEND_TRANSLUCENT, two_sided=True)
    s.out(s.code('return Color.rgb * Power;', dict(Color=(s.vector('Color', (1, 1, 1, 1)), ''), Power=(s.scalar('Power', 1.2), ''))), '', 'EMISSIVE_COLOR'); s.out(s.scalar('Alpha', .6), '', 'OPACITY')
    s.finish()
    s = Sheet('M_Toy')   # Cells: so many pictures side by side; the thing itself says which one is its own
    uv = s.code('return Cells > 1.5 ? (clamp(UV, 0.004, 0.996) + float2(fmod(Pick, Cells), Cells - 1.0 - floor(Pick / Cells + 0.01))) / Cells : UV;', dict(UV=(s.add('TextureCoordinate', -1400), ''), Cells=(s.scalar('Cells', 1.0), ''), Pick=(s.add('ScalarParameter', -1400, parameter_name='Pick', default_value=0.0, use_custom_primitive_data=True, primitive_data_index=0), '')), 2)
    m = s.picture('Map', WHITE); mel.connect_material_expressions(uv, '', m, 'Coordinates')
    s.out(s.code(PAINTED, dict(Color=(s.vector('Color', (1, 1, 1, 1)), ''), Map=(m, 'RGB'), Vertex=(s.add('VertexColor', -1000), ''), Painted=(s.scalar('Painted', 0.0), ''))), '', 'BASE_COLOR')
    s.out(s.scalar('Roughness', .3), '', 'ROUGHNESS')
    S['toy'] = s.finish('NANITE')

    # the mark of a bullet
    s = Sheet('M_Hole', material_domain=U.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=U.BlendMode.BLEND_TRANSLUCENT)
    uv = s.add('TextureCoordinate', -1000)
    s.out(s.code('float r = length(UV - 0.5) * 2.0; return lerp(float3(0.004, 0.004, 0.004), float3(0.16, 0.15, 0.14), smoothstep(0.35, 0.75, r));', dict(UV=(uv, ''))), '', 'BASE_COLOR')
    s.out(s.code('float2 q = UV - 0.5; float a = atan2(q.y, q.x), r = length(q) * 2.0; return 1.0 - smoothstep(0.55, 0.95, r + 0.08 * sin(a * 7.0) + 0.05 * sin(a * 13.0));', dict(UV=(uv, '')), 1), '', 'OPACITY')
    s.out(s.scalar('Roughness', .95), '', 'ROUGHNESS')
    s.finish()
    return S


def surfaces(looks, S, pics, pre):
    """One instance for every surface of the game. Gives name -> material."""
    out, folder = {}, GAME + '/Materials/' + pre
    for name, l in looks.items():
        color, alpha, glow = l.get('color') or [1, 1, 1], l.get('alpha', 1), l.get('glow') or [0, 0, 0]
        cut = l.get('cut') or l.get('alphaMap')
        kind = 'surface'
        if l.get('type') == 'board' and l['day'] <= .2: color = (.66, .66, .66)
        if name == 'ground': kind = 'ground'
        elif l.get('type') == 'cloth': kind = 'cloth'
        elif l.get('type') == 'toy': kind = 'toy'
        elif l.get('type') == 'board': kind = 'neon' if l['clear'] else 'board' if l['day'] > .2 else 'surface'   # the ice of the air hockey tables is no screen
        elif l.get('type') == 'dead': kind = 'dead'
        elif re.search('Jade_(sleeve_cloth|cloth_inside|glove_leather)$', name): kind = 'wear'
        elif l.get('type') == 'skin': kind = 'body' if l.get('mix') else 'skin'
        elif l.get('plain'): kind = 'glow'
        elif l.get('clear') or alpha < .99: kind = 'glass'
        elif cut or name == 'k_blade': kind = 'leaf'
        elif l.get('grain'): kind = 'road'
        elif l.get('coat', 0) > .3: kind = 'paint'
        elif pre == 'Models': kind = 'shell'   # vehicles, where mud can stick
        asset, path = 'MI_' + name, folder + '/MI_' + name
        i = eas.load_asset(path) if eas.does_asset_exist(path) else tools.create_asset(asset, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.clear_all_material_instance_parameters(i)   # nothing stays from a surface that had this name before
        mel.set_material_instance_parent(i, S[kind])
        scalar = lambda n, v: mel.set_material_instance_scalar_parameter_value(i, n, float(v))
        vector = lambda n, v: mel.set_material_instance_vector_parameter_value(i, n, unreal.LinearColor(v[0], v[1], v[2], 1.0))

        def picture(n, key):
            if key and pics.get(key):
                mel.set_material_instance_texture_parameter_value(i, n, pics[key])
        if kind == 'ground':
            for t in ('grass', 'soil', 'rock', 'sand'):
                picture('Map_%s_N' % t, 'T_' + t); picture('Map_%s_F' % t, 'T_' + t); picture('Relief_' + t, 'T_%s_n' % t)
        elif kind in ('board', 'neon'): picture('Map', l['map']); scalar('Day', l['day'] * (2.4 if kind == 'neon' else 1.1))
        elif kind == 'toy': picture('Map', l.get('map')); scalar('Painted', 1 if l.get('painted') else 0); scalar('Roughness', l['rough']); scalar('Cells', l.get('cells', 1))
        else:
            # nothing real is blacker than about 3 in 100; darker paint turns into a hole as soon as it is in the shade
            if pre in ('Land', 'Track') and kind == 'surface' and not l.get('map') and max(color) < .03: color = [max(.028, c) for c in color]
            if name in ('poly', 'polyrib'): color = (.045, .046, .050)
            if name == 'k_dark': color = (.060, .058, .055)
            if name == 'k_paving': color = [c * .40 for c in color]   # its model carries no paint that would make it darker
            if kind == 'glass' and not l.get('map') and not l.get('painted'):
                # clear glass has no color of its own, only what it mirrors; red and amber lenses keep theirs
                own = .05 + .95 * (max(color) - min(color)) / max(max(color), .001)
                color = [c * own for c in color]
            vector('Color', color)
            scalar('Painted', (2 if pre == 'Outfit' else 1) if l.get('painted') else 0)
            picture('Map', l.get('map'))
            if kind not in ('glow', 'body'): scalar('Roughness', max(.03, l.get('rough', .8)))
            if name in ('k_concrete', 'k_paving'): scalar('Brightest', .46)   # paving stones, not snow
            if kind == 'road': picture('Grain', 'T_asphalt'); picture('Relief', 'T_asphalt_n')
            elif kind not in ('glow', 'glass', 'body'): scalar('Metallic', l.get('metal', 0))
            if kind in ('surface', 'shell', 'paint', 'leaf', 'skin', 'body', 'cloth', 'wear', 'dead') and l.get('normal'): picture('Relief', l['normal']); scalar('ReliefStrength', l.get('normalScale', 1))
            if kind == 'surface' and 'shine' in l: scalar('Shine', l['shine'])
            if kind in ('surface', 'shell') and max(glow) > 0: vector('Glow', glow); scalar('GlowPower', 3.0); picture('GlowMap', l.get('glowMap'))
            if kind == 'paint': scalar('Coat', l.get('coat', 1)); scalar('CoatRoughness', l.get('coatRough', .04))
            if kind == 'skin' and name.startswith('o_robin'): scalar('Depth', .35)   # arms and legs like her hands
            if kind == 'body': picture('Mix', l['mix']); scalar('Metal', l.get('metal', 1) if l.get('face') else 1); scalar('Skin', 1 if l.get('face') else 0); scalar('Depth', 0 if pre == 'Jade' else .5)
            if kind == 'cloth': picture('Mix', l.get('mix')); scalar('Tile', l.get('tile', 0)); scalar('Weave', l.get('weave', 0) if l.get('map') else 0); scalar('Loose', l.get('loose', 0)); scalar('Sheen', .5 if l.get('rough', .9) < .6 else .3)
            if kind == 'leaf': picture('Cut', l.get('alphaMap')); scalar('Wind', 2.2 if name == 'k_blade' else 1.1)
            if kind == 'glass': scalar('Alpha', alpha if alpha < .99 else .92); scalar('MapAlpha', 1 if l.get('map') else 0)
        two = bool(l.get('two')) and kind in ('surface', 'shell', 'paint')
        if two or i.get_editor_property('base_property_overrides').get_editor_property('override_two_sided'):
            try:
                o = i.get_editor_property('base_property_overrides'); put(o, override_two_sided=two, two_sided=two); i.set_editor_property('base_property_overrides', o)
            except Exception as e:
                note('two sides of %s: %s' % (name, str(e)[:80]))
        mel.update_material_instance(i)
        eas.save_loaded_asset(i, False)
        out[name] = i
    return out


def dress(mesh, mats, skeletal=False):
    """Gives a model its surfaces, by the names that its parts carry."""
    kind, slots = 'materials' if skeletal else 'static_materials', []
    for old in mesh.get_editor_property(kind):
        s = old.copy()
        name = str(s.get_editor_property('material_slot_name'))
        if name not in mats: name = str(s.get_editor_property('imported_material_slot_name'))
        if name in mats: s.set_editor_property('material_interface', mats[name])
        else: note('no surface for %s in %s' % (name, mesh.get_name()))
        slots.append(s)
    mesh.set_editor_property(kind, slots)   # all at once: Unreal builds the model anew after every change
    bare = [str(s.get_editor_property('material_slot_name')) for s in mesh.get_editor_property(kind) if not s.get_editor_property('material_interface')]
    if bare: note('%s stayed without a surface on %s' % (mesh.get_name(), ', '.join(bare)))


def split(path, clear):
    """Takes a model apart into what light goes through and the rest, because Unreal's fast way of drawing (Nanite) has no glass. Gives two files."""
    with open(path, 'rb') as f:
        data = f.read()
    n = int.from_bytes(data[12:16], 'little')
    doc, rest, folder, out = data[20:20 + n], data[20 + n:], os.path.join(ROOT, 'Intermediate', 'Jade'), []
    os.makedirs(folder, exist_ok=True)
    for tag, glass in (('', False), ('_glass', True)):
        d = json.loads(doc)
        for m in d['meshes']:
            m['primitives'] = [p for p in m['primitives'] if (d['materials'][p['material']]['name'] in clear) == glass]
        left = [i for i, m in enumerate(d['meshes']) if m['primitives']]
        for node in d['nodes']:
            if 'mesh' in node:
                if node['mesh'] in left: node['mesh'] = left.index(node['mesh'])
                else: del node['mesh']
        d['meshes'] = [d['meshes'][i] for i in left]
        text = json.dumps(d).encode('utf8')
        text += b' ' * (-len(text) % 4)
        whole = b'glTF' + (2).to_bytes(4, 'little') + (20 + len(text) + len(rest)).to_bytes(4, 'little') + len(text).to_bytes(4, 'little') + b'JSON' + text + rest
        out.append(os.path.join(folder, os.path.basename(path)[:-4] + tag + '.glb'))
        with open(out[-1], 'wb') as f:
            f.write(whole)
    return out


def still(path, folder, name, mats, nanite=True, solid=True, leafy=False, exact=False):
    # exact: what one walks on is a second, simpler copy of the model, and here it may not be simpler: for the ground, which has fine holes in coarse land
    target = folder + '/' + name
    if KEEP and eas.does_asset_exist(target):
        return eas.load_asset(target)
    came = [a for a in model(path, '%s/_Work/%s' % (GAME, target[len(GAME) + 1:].replace('/', '_')), nanite=nanite) if isinstance(a, unreal.StaticMesh)]
    if not came:
        note('nothing came out of ' + path)
        return None
    mesh = move(came[0], target)
    dress(mesh, mats)
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    try:
        b = sms.get_lod_build_settings(mesh, 0)
        if not b.get_editor_property('use_full_precision_u_vs') or b.get_editor_property('generate_lightmap_u_vs') or b.get_editor_property('recompute_normals'): note(name + ' is built twice'); put(b, use_full_precision_u_vs=True, generate_lightmap_u_vs=False, recompute_normals=False, recompute_tangents=True); sms.set_lod_build_settings(mesh, 0, b)
    except Exception as e:
        note('%s: %s' % (name, str(e)[:100]))
    try:
        mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if solid else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    except Exception as e:
        note('%s: %s' % (name, str(e)[:100]))
    try:
        n = mesh.get_editor_property('nanite_settings'); was = n.get_editor_property('enabled')
        n.set_editor_property('enabled', nanite)
        if leafy: put(n, shape_preservation=unreal.NaniteShapePreservation.PRESERVE_AREA)
        if exact: put(n, fallback_target=unreal.NaniteFallbackTarget.PERCENT_TRIANGLES, fallback_percent_triangles=1.0)
        if leafy or exact or was != nanite: sms.set_nanite_settings(mesh, n, True)
    except Exception as e:
        note('%s: %s' % (name, str(e)[:100]))
    eas.save_loaded_asset(mesh, False)
    return mesh


# ---------------------------------------------------------------- the pieces
def resting(name, mats):
    """How the places on a body are counted, for the dyes: Jade's are stored around her middle, or as she stands."""
    b = eas.load_asset(GAME + '/Character/' + name).get_bounds()
    low = b.origin.z - b.box_extent.z
    unreal.log('Jade: %s goes from %.1f to %.1f' % (name, low, low + 2 * b.box_extent.z))
    rest = ((1.0, .951) if low < -40 else (1 / .952, 0.0)) if name == 'Jade' else (1.0, 0.0)
    for i in mats.values():
        if str(i.get_editor_property('parent').get_name()) in ('M_Body', 'M_Wear'):
            mel.set_material_instance_vector_parameter_value(i, 'Rest', unreal.LinearColor(rest[0], rest[1], 0, 0))
            mel.update_material_instance(i)
            eas.save_loaded_asset(i, False)


def whole(path):
    """Is the movement there, and does it know its bones?"""
    if not eas.does_asset_exist(path): return False
    try:
        bones = eas.load_asset(path).get_editor_property('skeleton')
        return bool(bones) and not bones.get_path_name().startswith(GAME + '/_Work')
    except Exception:   # it has lost them
        return False


def person(who, S, pics, home='/Character/'):
    """home: '/Character/' for people, '/Dead/' for those of the game Last Stop."""
    j = read(who + '.json')
    name = j.get('name', 'Jade')
    folder = GAME + home + 'Moves' + ('' if who == 'jade' else '_' + name)
    mats = surfaces(j['looks'], S, pics, name)
    if KEEP and eas.does_asset_exist(GAME + home + name) and all(whole(folder + '/' + c) for c in j['clips']):
        dress(eas.load_asset(GAME + home + name), mats, True)
        eas.save_asset(GAME + home + name, False)
        if home == '/Character/': resting(name, mats)
        return
    came = model(os.path.join(IMPORT, 'models', 'dead' if home == '/Dead/' else who, name + '.glb'), GAME + '/_Work/' + name, True)
    parts = [a for a in came if isinstance(a, unreal.SkeletalMesh)]
    if not parts:
        note('%s did not come out of the file' % name)
        return
    if len(parts) > 1: note('%s came in %d parts: %s' % (name, len(parts), ', '.join(a.get_name() for a in parts)))
    mesh = parts[0]
    # the bones first: whatever is saved before they are at their place looks for them where they were
    skeleton = mesh.get_editor_property('skeleton')
    if skeleton: eas.save_loaded_asset(move(skeleton, GAME + home + name + 'Bones'), False)
    for a in came:
        if isinstance(a, unreal.AnimSequence):
            clip = next((c for c in sorted(j['clips'], key=len, reverse=True) if a.get_name() == c or a.get_name().endswith('_' + c) or a.get_name().endswith(c)), None)
            if clip: eas.save_loaded_asset(move(a, folder + '/' + clip), False)
            else: note('unknown movement ' + a.get_name())
    mesh = move(mesh, GAME + home + name)
    dress(mesh, mats, True)
    eas.save_loaded_asset(mesh, False)
    if home == '/Character/': resting(name, mats)
    missing = [c for c in j['clips'] if not whole(folder + '/' + c)]
    if missing: note('movements of %s missing: %s' % (name, ', '.join(missing)))


def moves():
    """Only the movements that are missing, from the small files of few.mjs, onto the bones that are there already."""
    path = GAME + '/_Work/PipeMoves'
    if eas.does_asset_exist(path): eas.delete_asset(path)
    if not eas.duplicate_asset(pipeline(True), path): return note('no import settings to copy')
    for who, name in (('jade', 'Jade'), ('d', 'D'), ('pixels', 'Pixels'), ('robin', 'Robin')):
        folder, file = GAME + '/Character/Moves' + ('' if who == 'jade' else '_' + name), os.path.join(IMPORT, 'moves', 'few', name + '.glb')
        clips = read(who + '.json')['clips']
        if not os.path.exists(file) or all(whole(folder + '/' + c) for c in clips): continue
        p = eas.load_asset(path)
        bones = eas.load_asset(GAME + '/Character/' + name + 'Bones')
        put(p.get_editor_property('common_skeletal_meshes_and_animations_properties'), import_only_animations=True, skeleton=bones)
        put(p.get_editor_property('mesh_pipeline'), import_static_meshes=False, import_skeletal_meshes=False)
        eas.save_loaded_asset(p, False)
        work = GAME + '/_Work/Few' + name
        if eas.does_directory_exist(work): eas.delete_directory(work)
        how = unreal.ImportAssetParameters()
        put(how, is_automated=True, replace_existing=True)
        how.set_editor_property('override_pipelines', [unreal.SoftObjectPath(path + '.PipeMoves')])
        unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(work, unreal.InterchangeManager.create_source_data(file), how)
        for a in [eas.load_asset(n) for n in eas.list_assets(work, True, False)]:
            clip = next((c for c in sorted(clips, key=len, reverse=True) if isinstance(a, unreal.AnimSequence) and (a.get_name() == c or a.get_name().endswith(c))), None)
            left = [c for c in clips if not whole(folder + '/' + c)]
            if not clip and isinstance(a, unreal.AnimSequence) and len(left) == 1: clip = left[0]   # one alone is named after its file
            if clip: eas.save_loaded_asset(move(a, folder + '/' + clip), False)
            else: note('%s: %s is not a movement' % (name, a.get_name()))
        missing = [c for c in clips if not whole(folder + '/' + c)]
        note('%s: %s' % (name, 'missing ' + ', '.join(missing) if missing else 'all movements are there'))


def outfits(S, pics):
    """The wardrobe: every outfit is a model on the bones of its person, every skirt one on bones of its own."""
    j = read('outfits.json')
    own = {}
    for who, name in (('jade', 'Jade'), ('d', 'D'), ('pixels', 'Pixels'), ('robin', 'Robin')):
        own.update({n: eas.load_asset('%s/Materials/%s/MI_%s' % (GAME, name, n)) for n in read(who + '.json')['looks']})
    mats = dict(own, **(surfaces(j['looks'], S, pics, 'Outfit') if S else {n: eas.load_asset('%s/Materials/Outfit/MI_%s' % (GAME, n)) for n in j['looks']}))
    left = int(os.environ.get('JADE_BATCH', '999'))   # Unreal keeps what it has read in memory; in several goes it stays small
    folder, data = GAME + '/Outfit', os.path.join(ROOT, 'Content', 'Jade', 'Skirts')
    os.makedirs(data, exist_ok=True)
    for f in os.listdir(os.path.join(IMPORT, 'skirts')): shutil.copy2(os.path.join(IMPORT, 'skirts', f), data)
    for o in j['list']:
        if o['dye']: continue
        name = '%s_%s' % (o['person'], o['id'])
        for tail in [''] + ['_skirt'] * o['skirt']:
            path = '%s/%s%s' % (folder, name, tail)
            if KEEP and eas.does_asset_exist(path): continue
            if left < 1 or shutil.disk_usage(ROOT).free < 5e9:
                note('outfits are still missing from %s on, %.0f GB free' % (name, shutil.disk_usage(ROOT).free / 1e9))
                return
            left -= 1
            came = model(os.path.join(IMPORT, 'outfits', '%s-%s%s.glb' % (o['person'].lower(), o['id'], tail.replace('_', '-'))), '%s/_Work/%s%s' % (GAME, name, tail), True)
            mesh = next((a for a in came if isinstance(a, unreal.SkeletalMesh)), None)
            if not mesh:
                note('%s%s did not come out of the file' % (name, tail))
                continue
            skeleton = mesh.get_editor_property('skeleton')
            if skeleton: eas.save_loaded_asset(move(skeleton, path + 'Bones'), False)   # the game goes by the names of the bones
            mesh = move(mesh, path)
            dress(mesh, mats, True)
            eas.save_loaded_asset(mesh, False)
            came = mesh = skeleton = None
            unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), 'obj gc')


def hairs(S):
    """The hairstyles: one model for everybody and every style, and the twins of the skins that end below them."""
    if not os.path.isdir(os.path.join(IMPORT, 'hair')): return   # too big for the repository; Tools/from-game/hair.mjs makes them
    j = read('hair.json')
    pics = pictures({p['picture']: (p['picture'] + '.png', True, False) for p in j['people'].values()})
    looks = {'hair_band': dict(color=[.0052, .0052, .0060], rough=.8, two=True)}
    for who, p in j['people'].items():
        t = pics[p['picture']]
        put(t, filter=unreal.TextureFilter.TF_BILINEAR, address_x=unreal.TextureAddress.TA_CLAMP, address_y=unreal.TextureAddress.TA_CLAMP, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, never_stream=True)
        eas.save_loaded_asset(t, False)
        folder, known, box = GAME + '/Materials/' + p['name'], read(who + '.json')['looks'], p['box']
        for n in p['cut']:
            path, base = '%s/MI_%s_cut' % (folder, n), eas.load_asset('%s/MI_%s' % (folder, n))
            i = eas.load_asset(path) if eas.does_asset_exist(path) else tools.create_asset('MI_%s_cut' % n, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.clear_all_material_instance_parameters(i)
            l = known[n]
            if l['type'] == 'hair':
                mel.set_material_instance_parent(i, S['fringe'])
                mel.set_material_instance_vector_parameter_value(i, 'Color', unreal.LinearColor(*l['color'], 1))
                mel.set_material_instance_scalar_parameter_value(i, 'Painted', 1.0 if l.get('painted') else 0.0)
                mel.set_material_instance_scalar_parameter_value(i, 'Roughness', l.get('rough', .8))
                if l.get('map'): mel.set_material_instance_texture_parameter_value(i, 'Map', eas.load_asset(GAME + '/Pictures/' + l['map']))
            else:
                mel.set_material_instance_parent(i, base)
                o = i.get_editor_property('base_property_overrides'); put(o, override_blend_mode=True, blend_mode=unreal.BlendMode.BLEND_MASKED); i.set_editor_property('base_property_overrides', o)
                mel.set_material_instance_static_switch_parameter_value(i, 'Cut', True)
            mel.set_material_instance_texture_parameter_value(i, 'CutMap', t)
            mel.set_material_instance_vector_parameter_value(i, 'CutFrom', unreal.LinearColor(*box['from'], 0))
            mel.set_material_instance_vector_parameter_value(i, 'CutDim', unreal.LinearColor(*box['dim'], box['cols']))
            mel.set_material_instance_scalar_parameter_value(i, 'CutStep', box['step'])
            mel.set_material_instance_scalar_parameter_value(i, 'CutRows', box['rows'])
            mel.update_material_instance(i)
            eas.save_loaded_asset(i, False)
        if p['brows']: looks['hair_brows_' + who] = dict(color=[c * 1.6 for c in p['brows']], rough=.6, two=True)
        if p['lining']: looks['hair_lining_' + who] = dict(color=p['lining'], rough=1.0, two=True)
    mats, folder = surfaces(looks, S, {}, 'Hair'), GAME + '/Materials/Hair'
    for name, kind, depth in [('hair_strands', 'strand', None)] + [('hair_scalp_' + who, 'scalp', 0.0 if who == 'jade' else .5) for who in j['people']]:
        path = '%s/MI_%s' % (folder, name)
        i = eas.load_asset(path) if eas.does_asset_exist(path) else tools.create_asset('MI_' + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(i, S[kind])
        if depth is not None: mel.set_material_instance_scalar_parameter_value(i, 'Depth', depth)
        mel.update_material_instance(i)
        eas.save_loaded_asset(i, False)
        mats[name] = i
    data = os.path.join(ROOT, 'Content', 'Jade', 'Skirts')
    os.makedirs(data, exist_ok=True)
    for f in os.listdir(os.path.join(IMPORT, 'skirts')): shutil.copy2(os.path.join(IMPORT, 'skirts', f), data)
    left, some = int(os.environ.get('JADE_BATCH', '999')), os.environ.get('JADE_HAIR', '').split()   # JADE_HAIR: only these, like jade-waves
    for who, p in j['people'].items():
        for style in j['styles']:
            name = '%s_%s' % (p['name'], style)
            path = '%s/Hair/%s' % (GAME, name)
            if some and '%s-%s' % (who, style) not in some: continue
            if (KEEP and eas.does_asset_exist(path)) or not os.path.exists(os.path.join(IMPORT, 'hair', '%s-%s.glb' % (who, style))): continue
            if left < 1: return note('hairstyles are still missing from %s on' % name)
            left -= 1
            came = model(os.path.join(IMPORT, 'hair', '%s-%s.glb' % (who, style)), '%s/_Work/Hair_%s' % (GAME, name), True)
            mesh = next((a for a in came if isinstance(a, unreal.SkeletalMesh)), None)
            if not mesh:
                note('hair %s did not come out of the file' % name)
                continue
            skeleton = mesh.get_editor_property('skeleton')
            if skeleton: eas.save_loaded_asset(move(skeleton, path + 'Bones'), False)
            mesh = move(mesh, path)
            dress(mesh, mats, True)
            eas.save_loaded_asset(mesh, False)
            came = mesh = skeleton = None
            unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), 'obj gc')


def sounds():
    folder = os.path.join(IMPORT, 'sounds')
    names = [f[:-4] for f in os.listdir(folder) if f.endswith('.wav')]
    tools.import_asset_tasks([task(os.path.join(folder, n + '.wav'), GAME + '/Sound', n) for n in names])
    for n in names:
        s = eas.load_asset(GAME + '/Sound/' + n)
        if not s: note('sound missing: ' + n); continue
        if n.startswith('Engine'): put(s, looping=True)
        eas.save_loaded_asset(s, False)


# where the cars stand: Dandelion beside the start, the others backed into the stalls (3 m each, x -43.4 to -38 m)
CARS = {'muscle': (-1550, 300, 71.7)}
for i, c in enumerate(('convertible', 'coupe', 'fastback', 'fins', 'gt', 'hatch', 'shark', 'burgundy', 'midship', 'roadster', 'sedan')): CARS[c] = (-4030, 1950 - 300 * i, 0)
CARS.update(dirtbike=(-2250, -350, 60), quad=(-2050, -750, 60), pod=(-1300, -900, 71.7), copter=(-2900, -1750, 40))


def level(land, meshes):
    les, actors = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = GAME + '/Maps/Lot'
    if eas.does_asset_exist(path):
        les.load_level(path)
        actors.destroy_actors([a for a in actors.get_all_level_actors() if not isinstance(a, (unreal.WorldSettings, unreal.Brush))])
    elif not les.new_level(path):
        note('the map could not be made')
        return
    V, R = unreal.Vector, unreal.Rotator

    def spawn(kind, name, at=None, turn=None):
        a = actors.spawn_actor_from_class(kind, at or V(0, 0, 0), turn or R(0, 0, 0))
        a.set_actor_label(name)
        return a
    transform = lambda p: unreal.Transform(V(*p['at']), unreal.Quat(*p['turn']).rotator(), V(*p['size']))
    for t in land['things']:
        soft = t['kind'] == 'bush'
        if re.match('Grass|Small_plants', t['name']) and os.path.exists(os.path.join(IMPORT, 'world')): continue   # these grow by themselves, see JadeMeadow
        for mesh in meshes.get(t['name'], []):
            mesh = eas.load_asset(mesh)
            if not mesh: continue
            if len(t['places']) > 1 or soft or t['kind'] == 'tree':
                spawn(ours('JadeCrowd'), mesh.get_name()).fill(mesh, [transform(p) for p in t['places']], not soft)
            else:
                a = actors.spawn_actor_from_object(mesh, V(0, 0, 0)); a.set_actor_transform(transform(t['places'][0]), False, False); a.set_actor_label(mesh.get_name())
                # their thin walls are lost in the rough outline Unreal lights the world with, and then turn black in the shade
                if t['name'] in ('Tennis_court', 'arcade'): put(a.static_mesh_component, affect_distance_field_lighting=False)
    if os.path.exists(os.path.join(IMPORT, 'world')):
        shutil.copytree(os.path.join(IMPORT, 'world'), os.path.join(ROOT, 'Content', 'Jade', 'World'), dirs_exist_ok=True)
        spawn(ours('JadeMeadow'), 'Meadow')
    # the lake
    water = actors.spawn_actor_from_object(unreal.load_asset('/Engine/BasicShapes/Plane'), V(6600, 600, -150))
    water.set_actor_scale3d(V(156, 156, 1)); water.set_actor_label('Lake')
    water.static_mesh_component.set_material(0, eas.load_asset(GAME + '/Materials/M_Water'))
    # the sea in the west
    sea = actors.spawn_actor_from_object(unreal.load_asset('/Engine/BasicShapes/Plane'), V(-2065000, 0, -150))   # out to the horizon, also for whoever falls from a plane
    sea.set_actor_scale3d(V(40000, 60000, 1)); sea.set_actor_label('Sea')
    sea.static_mesh_component.set_material(0, eas.load_asset(GAME + '/Materials/M_Water'))
    for w in (water, sea):
        put(w.static_mesh_component, use_default_collision=False)   # else the plane is as solid as it was made, whatever is said here
        w.static_mesh_component.set_collision_profile_name('NoCollision')
        put(w.static_mesh_component, affect_distance_field_lighting=False, affect_dynamic_indirect_lighting=False, cast_shadow=False)   # else the water mirrors itself: a dark square around the camera
    # sun, sky, clouds and air
    sun = spawn(unreal.DirectionalLight, 'Sun', V(0, 0, 3000), R(0, -41, 128)).get_component_by_class(unreal.DirectionalLightComponent)
    put(sun, mobility=unreal.ComponentMobility.MOVABLE, intensity=9.0, light_source_angle=.6, atmosphere_sun_light=True, use_temperature=True, temperature=6900.0, cast_cloud_shadows=False)
    spawn(unreal.SkyAtmosphere, 'Sky')
    light = spawn(unreal.SkyLight, 'Sky light', V(0, 0, 2000)).get_component_by_class(unreal.SkyLightComponent)
    put(light, mobility=unreal.ComponentMobility.MOVABLE, real_time_capture=True, intensity=1.25)
    spawn(unreal.VolumetricCloud, 'Clouds')
    fog = spawn(unreal.ExponentialHeightFog, 'Air', V(0, 0, -200)).get_component_by_class(unreal.ExponentialHeightFogComponent)
    put(fog, fog_density=.006, fog_height_falloff=.12)
    look = spawn(unreal.PostProcessVolume, 'Picture')
    put(look, unbound=True)
    s = look.get_editor_property('settings')
    put(s, override_auto_exposure_bias=True, auto_exposure_bias=.35, override_film_toe=True, film_toe=.5, override_auto_exposure_speed_up=True, auto_exposure_speed_up=4.0, override_auto_exposure_speed_down=True, auto_exposure_speed_down=2.0, override_bloom_intensity=True, bloom_intensity=.45, override_vignette_intensity=True, vignette_intensity=.25, override_motion_blur_amount=True, motion_blur_amount=0.0)
    look.set_editor_property('settings', s)
    # the start: beside the car, looking at the paint shop
    spawn(unreal.PlayerStart, 'Start', V(-1950, 500, 110), R(0, 0, 60))
    for c in read('cars.json'):
        x, y, turn = CARS.get(c['id'], (None, 0, 0))
        if x is None: continue
        spawn(ours('JadeCar'), c['name'], V(x, y, 75), R(0, 0, turn)).set_editor_property('kind', c['id'])
    les.save_current_level()


def cramped():
    """Is there too little room to go on? Other programs need memory too."""
    class Memory(ctypes.Structure):
        _fields_ = [('size', ctypes.c_ulong), ('load', ctypes.c_ulong)] + [(n, ctypes.c_ulonglong) for n in ('all', 'free', 'promised', 'left', 'v', 'w', 'x')]
    m = Memory(); m.size = ctypes.sizeof(m)
    ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
    disk = shutil.disk_usage(ROOT).free   # Windows makes memory out of it when it has to
    return disk < 5e9 or m.left + max(0, disk - 9e9) < 2.5e9


def tidy_up():
    """Unreal keeps what it has read in memory until it is told to let go."""
    unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), 'obj gc')


def surroundings(land, mats):
    """What stands on the map, one model for each thing; gives their paths. Nothing if there was no room for all of them."""
    meshes, folder = {}, GAME + '/Land'
    for t in land['things']:
        name, path, clear = t['name'], os.path.join(IMPORT, 'models/land', t['name'] + '.glb'), [k for k in t['surfaces'] if land['looks'].get(k, {}).get('clear')]
        how, two = dict(solid=t['kind'] != 'bush', leafy=t['kind'] in ('tree', 'bush')), bool(clear) and len(clear) < len(t['surfaces'])
        meshes[name] = [folder + '/' + name] + [folder + '/' + name + '_glass'] * two
        if KEEP and all(eas.does_asset_exist(p) for p in meshes[name]): continue
        if cramped():
            note('no room for the surroundings from %s on' % name)
            return None
        if two:
            body, glass = split(path, clear)
            still(body, folder, name, mats, **how); still(glass, folder, name + '_glass', mats, nanite=False, **how)
        else: still(path, folder, name, mats, nanite=not clear, **how)
        tidy_up()
    return meshes


def vehicles(mats):
    """Everything that can be driven, in its parts."""
    for c in read('cars.json'):
        for p in c['parts']:
            for half in ['body'] * p['body'] + ['glass'] * p['glass']:
                name = p['name'] + ('_glass' if half == 'glass' else '')
                if KEEP and eas.does_asset_exist('%s/Car/%s/%s' % (GAME, c['id'], name)): continue
                if cramped(): return note('no room for the vehicles from %s %s on' % (c['id'], name))
                still(os.path.join(IMPORT, 'models/car', c['id'], name + '.glb'), GAME + '/Car/' + c['id'], name, mats, nanite=half == 'body', solid=False)
                tidy_up()


def guns():
    """The weapons in their parts, what lies about in the battle, and every sound."""
    all_guns = read('guns.json')
    mats = surfaces(all_guns['looks'], masters(), pictures({n: (n + '.png', False, False) for n in ('P_Strings', 'P_Tennis_ball')}), 'Guns')
    for name in all_guns['models']: still(os.path.join(IMPORT, 'models/gun', name + '.glb'), GAME + '/Gun', name, mats, nanite=False, solid=False)
    sounds()
    eas.save_directory(GAME + '/Materials', True, True)
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')


def sky():
    """The plane, the parachutes with their patterns, and the voice of the announcer."""
    S, air = masters(), read('sky.json')
    pics = pictures({n: (n + '.png', p['flat'], p['green']) for n, p in air['pictures'].items()})
    mats = surfaces(air['looks'], S, pics, 'Sky')
    mats['sky_cloth'] = eas.load_asset(GAME + '/Materials/M_Sail')
    for name in air['models']: still(os.path.join(IMPORT, 'models/sky', name + '.glb'), GAME + '/Sky', name, mats, nanite=False, solid=False)
    sounds()
    eas.save_directory(GAME + '/Materials', True, True)
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')


def mud():
    """The mud holes: how they look, what one stands on in there, and the ground around them, which is lower under the mud."""
    S, folder = masters(), GAME + '/Land'
    pics = pictures({'T_soil': ('T_soil.png', False, False), 'T_soil_n': ('T_soil_n.png', True, False)})
    path = GAME + '/Materials/MI_mud'
    i = eas.load_asset(path) if eas.does_asset_exist(path) else tools.create_asset('MI_mud', GAME + '/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(i, S['mud'])
    for n, k in (('Soil', 'T_soil'), ('Soil2', 'T_soil'), ('Relief', 'T_soil_n')): mel.set_material_instance_texture_parameter_value(i, n, pics[k])
    mel.update_material_instance(i); eas.save_loaded_asset(i, False)
    mats = {n: eas.load_asset('%s/Materials/Land/MI_%s' % (GAME, n)) for n in ('ground', 'k_dark')}
    with open(os.path.join(IMPORT, 'world/mud.txt')) as f: many = int(f.readline())
    for name in ['Ground_%d' % n for n in range(7)] + ['Mudfloor_%d' % n for n in range(many)] + ['Mud_net', 'Mud_lump']:
        still(os.path.join(IMPORT, 'models/land', name + '.glb'), folder, name, mats, nanite=name.startswith('Ground'), solid=name.startswith(('Ground', 'Mudfloor')), exact=name.startswith('Ground'))
        tidy_up()
    sounds()
    shutil.copyfile(os.path.join(IMPORT, 'world/mud.txt'), os.path.join(ROOT, 'Content/Jade/World/mud.txt'))
    eas.save_directory(GAME + '/Materials', True, True)
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')


def last_stop():
    """The game Last Stop: its station, those who come up into it, and their sounds."""
    S, station = masters(), read('station.json')
    mats = surfaces(station['looks'], S, pictures({n: (n + '.png', p['flat'], p['green']) for n, p in station['pictures'].items()}), 'Station')
    if surroundings(station, mats) is None: return
    for who in ('dead_d', 'dead_pixels', 'dead_robin'):
        person(who, S, pictures({n: (p['file'], 'relief' if p['flat'] else False, p['green']) for n, p in read(who + '.json')['pictures'].items()}), '/Dead/')
        tidy_up()
    sounds()
    os.makedirs(os.path.join(ROOT, 'Content/Jade/World'), exist_ok=True)
    shutil.copyfile(os.path.join(IMPORT, 'world/station.json'), os.path.join(ROOT, 'Content/Jade/World/station.json'))
    eas.save_directory(GAME + '/Materials', True, True)
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')


def rooms():
    """The insides of the houses one can walk into (Tools/from-game/rooms.mjs), and what their mirrors are made of."""
    s = Sheet('M_Mirror', shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    m = s.picture('Map', None, flat=True)   # a picture the game itself takes, in the light as it is
    s.out(s.code('return Map.rgb * float3(.92, .95, .94);', dict(Map=(m, 'RGB'))), '', 'EMISSIVE_COLOR')
    s.finish()
    inside, folder = read('rooms.json'), GAME + '/Room'
    looks = dict(read('land.json')['looks'], **inside.get('looks', {}))
    masters.made = masters()
    if inside.get('looks'): surfaces(inside['looks'], masters.made, pictures({n: (n + '.png', p['flat'], p['green']) for n, p in inside['pictures'].items()}), 'Land')
    mats = {n: eas.load_asset('%s/Materials/Land/MI_%s' % (GAME, n)) for n in looks}
    # dark paint, carpet and cloth in a hall full of neon: what they mirror would lie over them like a grey haze, so there they shine less
    more = dict(k_cloth=(1.0, 2.1, 1.9), k_plain=(2.0, 2.0, 2.4), k_arcvinyl=(1.8, 1.8, 1.9), k_wood=(4.2, 3.9, 4.0), k_gloss=(2.6, 2.3, 2.2))
    dull = {n: dict(looks[n], shine=.3 if n == 'k_gloss' else .12, color=more.get(n, looks[n]['color'])) for n in ('k_plain', 'k_cloth', 'k_wood', 'k_gloss', 'k_plaster', 'k_arccarpet', 'k_arcvinyl', 'k_plaincloth', 'k_dark') if n in looks}
    hall = dict(mats, **surfaces(dull, masters.made, {t.split('/')[-1]: eas.load_asset(t) for t in {'%s/Pictures/%s' % (GAME, l[k]) for l in dull.values() for k in ('map', 'normal') if l.get(k)}}, 'Hall'))
    for name, needs in inside['models'].items():
        if name in ('arcadein', 'arcwash'): mats, plain = hall, mats
        for n in needs:
            if not mats.get(n): note('%s: no surface %s' % (name, n))
        path, clear = os.path.join(IMPORT, 'models/room', name + '.glb'), [k for k in needs if looks.get(k, {}).get('clear')]
        if clear and len(clear) < len(needs):
            body, glass = split(path, clear)
            still(body, folder, name, mats); still(glass, folder, name + '_glass', mats, nanite=False)
        else: still(path, folder, name, mats, nanite=not clear)
        if name in ('arcadein', 'arcwash'):
            for part in (name, name + '_glass'):
                if eas.does_asset_exist(folder + '/' + part): m = eas.load_asset(folder + '/' + part); dress(m, mats); eas.save_loaded_asset(m, False)
            mats = plain
        tidy_up()
    world = os.path.join(ROOT, 'Content/Jade/World')
    os.makedirs(world, exist_ok=True)
    for n in os.listdir(os.path.join(IMPORT, 'world')):
        if n.startswith('house_'): shutil.copyfile(os.path.join(IMPORT, 'world', n), os.path.join(world, n))
    sounds()
    eas.save_directory(GAME + '/Materials', True, True)


def race_track():
    """The race circuit: its models, its sounds, and the list of what stands where, which the game reads by itself."""
    track, meshes = read('track.json'), {}
    mats = surfaces(track['looks'], masters(), pictures({n: (n + '.png', p['flat'], p['green']) for n, p in track['pictures'].items()}), 'Track')
    meshes = surroundings(dict(track, things=[t for t in track['things'] if not t.get('like')]), mats)
    if meshes is None: return
    sounds()
    things = []
    for t in track['things']:
        paths = meshes.get(t['name']) or [p for p in ('%s/Land/%s' % (GAME, t['like']), '%s/Land/%s_glass' % (GAME, t['like'])) if eas.does_asset_exist(p)]
        things.append(dict(name=t['name'], models=[p.split('/')[-1] for p in paths], places=t['places']))
    world = os.path.join(ROOT, 'Content/Jade/World')
    os.makedirs(world, exist_ok=True)
    with open(os.path.join(world, 'track.json'), 'w') as f: json.dump(dict(things=things), f)
    for name in ('course.txt', 'meadow2.bin'): shutil.copyfile(os.path.join(IMPORT, 'world', name), os.path.join(world, name))
    eas.save_directory(GAME + '/Materials', True, True)
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')


def run():
    if os.environ.get('JADE_ONLY') == 'guns': return guns()
    if os.environ.get('JADE_ONLY') == 'sky': return sky()
    if os.environ.get('JADE_ONLY') == 'hair':
        hairs(masters())
        if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
        return
    if os.environ.get('JADE_ONLY') == 'last': return last_stop()
    if os.environ.get('JADE_ONLY') == 'mud': return mud()
    if os.environ.get('JADE_ONLY') == 'moves': return moves()
    if os.environ.get('JADE_ONLY') == 'rooms':
        moves(); rooms()
        if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
        return
    if os.environ.get('JADE_ONLY') == 'track': return race_track()
    if os.environ.get('JADE_ONLY') == 'skin':   # one material after a change
        wardrobe = read('outfits.json')
        surfaces({n: l for n, l in wardrobe['looks'].items() if l['type'] == 'skin'}, masters(), {}, 'Outfit')
        eas.save_directory(GAME + '/Materials', True, True)
        return
    if os.environ.get('JADE_ONLY') in ('land', 'map'):   # the models of the surroundings and the map, with surfaces that are there already
        land = read('land.json')
        meshes = surroundings(land, {n: eas.load_asset('%s/Materials/Land/MI_%s' % (GAME, n)) for n in land['looks']})
        if meshes is not None: level(land, meshes)
        if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
        return
    if os.environ.get('JADE_ONLY') == 'outfits':
        outfits(None, None)
        if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
        return
    only = os.environ.get('JADE_ONLY', '').split()
    if 'landlooks' in only:   # how the surroundings look
        land = read('land.json')
        surfaces(land['looks'], masters(), pictures({n: (n + '.png', p['flat'], p['green']) for n, p in land['pictures'].items()}), 'Land')
        eas.save_directory(GAME + '/Materials', True, True)
        if not ('cars' in only or 'people' in only): return
    if 'cars' in only or 'people' in only:   # vehicles and their sounds, or people and their movements, that are new
        S, models = masters(), read('models.json')
        if 'cars' in only:
            vehicles(surfaces(models['looks'], S, pictures({n: (p['file'], 'relief' if p['flat'] and not n.endswith('_mr') else p['flat'], p['green']) for n, p in models['pictures'].items()}), 'Models'))
            sounds()
        for who in ('jade', 'd', 'pixels', 'robin') if 'people' in only else ():
            person(who, S, pictures({n: (p['file'], 'relief' if p['flat'] and not n.endswith('_mr') else p['flat'], p['green']) for n, p in read(who + '.json')['pictures'].items()}))
            tidy_up()
        if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
        return
    land, models = read('land.json'), read('models.json')
    wardrobe = read('outfits.json') if os.path.isdir(os.path.join(IMPORT, 'outfits')) else None   # too big for the repository; Tools/from-game/outfits.mjs makes them
    people = [who for who in ('jade', 'd', 'pixels', 'robin') if os.path.exists(os.path.join(IMPORT, who + '.json'))]
    with unreal.ScopedSlowTask(5, 'Building the Jade sample') as slow:
        slow.make_dialog(False)
        slow.enter_progress_frame(1, 'Pictures')
        wanted = {n: (n + '.png', p['flat'], p['green']) for n, p in land['pictures'].items()}
        for source in [models['pictures']] + [wardrobe['pictures']] * bool(wardrobe) + [read(who + '.json')['pictures'] for who in people]: wanted.update({n: (p['file'], 'relief' if p['flat'] and not n.endswith('_mr') else p['flat'], p['green']) for n, p in source.items()})
        pics = pictures(wanted)
        slow.enter_progress_frame(1, 'Surfaces')
        S = masters()
        slow.enter_progress_frame(1, 'Jade, car and rifle')
        for who in people: person(who, S, pics)
        if wardrobe: outfits(S, pics)
        hairs(S)
        mats = surfaces(models['looks'], S, pics, 'Models')
        if os.environ.get('JADE_ONLY') == 'surfaces':   # only how everything looks, no models and no map
            surfaces(land['looks'], S, pics, 'Land')
            eas.save_directory(GAME, True, True)
            return
        vehicles(mats)
        guns()
        last_stop()
        slow.enter_progress_frame(1, 'Surroundings')
        ground = surfaces(land['looks'], S, pics, 'Land')
        meshes = surroundings(land, ground)
        slow.enter_progress_frame(1, 'Map')
        if meshes is not None: level(land, meshes)
        race_track()
        rooms()
    if eas.does_directory_exist(GAME + '/_Work'): eas.delete_directory(GAME + '/_Work')
    eas.save_directory(GAME, False, True)


def main():
    try:
        run()
    except Exception:
        note('stopped: ' + traceback.format_exc())
    with open(os.path.join(ROOT, 'Build result.txt'), 'w', encoding='utf8') as f:
        f.write('Everything is in place.\n' if not problems else 'Done, with %d notes:\n%s\n' % (len(problems), '\n'.join(sorted(set(problems)))))
    if os.environ.get('JADE_QUIT') == '1':
        unreal.SystemLibrary.quit_editor()


if __name__ == '__main__':
    main()
