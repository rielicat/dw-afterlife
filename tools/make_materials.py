"""Creates the game's materials. Run inside Unreal:
UnrealEditor-Cmd DWAfterlife.uproject -run=pythonscript -script=<full path to this file>"""
import unreal

lib, tools = unreal.MaterialEditingLibrary, unreal.AssetToolsHelpers.get_asset_tools()
P, E = unreal.MaterialProperty, unreal
WHITE = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")


def start(name, unlit=False, blend=None, two_sided=True):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path): unreal.EditorAssetLibrary.delete_asset(path)
    m = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", two_sided)
    if unlit: m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    if blend: m.set_editor_property("blend_mode", blend)
    return m


def node(m, kind, **props):
    n = lib.create_material_expression(m, getattr(unreal, "MaterialExpression" + kind), 0, 0)
    for k, v in props.items(): n.set_editor_property(k, v)
    return n


def op(m, kind, *inputs, **props):
    n = node(m, kind, **props)
    names = {"LinearInterpolate": ("A", "B", "Alpha"), "Power": ("Base", "Exp")}.get(kind, ("A", "B") if len(inputs) > 1 else ("",))
    for name, i in zip(names, inputs):
        src, out = i if isinstance(i, tuple) else (i, "")
        lib.connect_material_expressions(src, out, n, name)
    return n


def out(i, prop):
    src, pin = i if isinstance(i, tuple) else (i, "")
    lib.connect_material_property(src, pin, prop)


def scalar(m, name, v): return node(m, "ScalarParameter", parameter_name=name, default_value=v)
def texture(m, name): return node(m, "TextureSampleParameter2D", parameter_name=name, texture=WHITE)
def constant(m, v): return node(m, "Constant", r=v)


def save(m):
    lib.layout_material_expressions(m); lib.recompile_material(m); unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("DWMAT saved " + m.get_name())


# Part of the light is always there, the rest comes from the sun, so shadows stay soft and colourful.
def shared_light(m, colour, extra=None, always=.55):
    ambient = scalar(m, "Ambient", always)
    glow = op(m, "Multiply", colour, ambient)
    out(op(m, "Add", glow, extra) if extra else glow, P.MP_EMISSIVE_COLOR)
    out(op(m, "Multiply", colour, op(m, "OneMinus", ambient)), P.MP_BASE_COLOR)
    out(constant(m, 1), P.MP_ROUGHNESS); out(constant(m, 0), P.MP_SPECULAR)


# Characters: texture, or vertex colour where vertex alpha is 0.
m = start("M_Figure", blend=unreal.BlendMode.BLEND_MASKED)
t, v = texture(m, "Tex"), node(m, "VertexColor")
tint = node(m, "VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
flash = node(m, "VectorParameter", parameter_name="Flash", default_value=unreal.LinearColor(0, 0, 0, 1))
shared_light(m, op(m, "Multiply", op(m, "LinearInterpolate", v, t, (v, "A")), tint), flash)
out(op(m, "LinearInterpolate", constant(m, 1), (t, "A"), (v, "A")), P.MP_OPACITY_MASK)
save(m)

# The backdrop, fading between two times of day.
m = start("M_Backdrop")
shade = lambda m: node(m, "VectorParameter", parameter_name="Shade", default_value=unreal.LinearColor(1, 1, 1, 1))
shared_light(m, op(m, "Multiply", op(m, "LinearInterpolate", texture(m, "Tex"), texture(m, "Next"), scalar(m, "Mix", 0)), shade(m)), always=.35)
save(m)

# Foreground pieces carry colour already multiplied by coverage; item pictures have plain transparency.
for name, blend in (("M_Piece", unreal.BlendMode.BLEND_ALPHA_COMPOSITE), ("M_Icon", unreal.BlendMode.BLEND_TRANSLUCENT)):
    m = start(name, unlit=True, blend=blend)
    a, b, mix = texture(m, "Tex"), texture(m, "Next"), scalar(m, "Mix", 0)
    out(op(m, "Multiply", op(m, "LinearInterpolate", a, b, mix), shade(m)), P.MP_EMISSIVE_COLOR)
    out(op(m, "LinearInterpolate", (a, "A"), (b, "A"), mix), P.MP_OPACITY)
    save(m)

# Sparks: a soft round dot in the vertex colour. All corners at the centre of the texture space make a square instead.
m = start("M_Spark", unlit=True, blend=unreal.BlendMode.BLEND_ADDITIVE)
v = node(m, "VertexColor")
off = op(m, "Subtract", node(m, "TextureCoordinate"), node(m, "Constant2Vector", r=.5, g=.5))
fall = op(m, "Saturate", op(m, "Subtract", constant(m, 1), op(m, "Multiply", op(m, "DotProduct", off, off), constant(m, 4))))
out(op(m, "Multiply", v, op(m, "Multiply", op(m, "Multiply", fall, fall), (v, "A"))), P.MP_EMISSIVE_COLOR)
save(m)

# Soft dark patches under everything that stands on the ground.
m = start("M_Blot", unlit=True, blend=unreal.BlendMode.BLEND_TRANSLUCENT)
v = node(m, "VertexColor")
off = op(m, "Subtract", node(m, "TextureCoordinate"), node(m, "Constant2Vector", r=.5, g=.5))
fall = op(m, "Saturate", op(m, "Subtract", constant(m, 1), op(m, "Multiply", op(m, "DotProduct", off, off), constant(m, 4))))
out(v, P.MP_EMISSIVE_COLOR); out(op(m, "Multiply", fall, (v, "A")), P.MP_OPACITY)
save(m)

# An empty level: the game builds everything in it.
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level("/Game/Field")
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
unreal.log("DWMAT level")
