# Génère le matériau néon des traits du plateau : M_LinkNeon + son instance MI_LinkNeon (dans /Game/Materials).
#
# À lancer DANS l'éditeur Unreal (plugin Python Editor Script activé) :
#   Tools > Execute Python Script... > choisir ce fichier
#   ou, dans l'Output Log (menu déroulant Cmd → Python) : py "Scripts/Python/create_link_neon_material.py"
#
# Le matériau lit PerInstanceCustomData[0], envoyé par ABoard::SetLinkHighlighted (0 = trait normal, 1 = néon).
# Ne remplace jamais un asset existant : supprimer M_LinkNeon / MI_LinkNeon à la main pour régénérer.
#
# Graphe produit :
#   Base Color     = Lerp(LinkColor, NeonColor, Highlight)
#   Emissive Color = NeonColor x GlowIntensity x Highlight x (1 + PulseAmount x Sine(Time x PulseSpeed))

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_LinkNeon"
INSTANCE_NAME = "MI_LinkNeon"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def add_scalar_param(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def add_vector_param(material, name, color, x, y):
    node = add_node(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", color)
    return node


def connect(from_node, to_node, to_input):
    """Relie la sortie principale de from_node à l'entrée to_input de to_node ("" = première entrée)."""
    if not mel.connect_material_expressions(from_node, "", to_node, to_input):
        unreal.log_error(f"[LinkNeon] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def multiply(material, a, b, x, y):
    node = add_node(material, unreal.MaterialExpressionMultiply, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[LinkNeon] {material_path} existe déjà : rien n'est fait (le supprimer pour régénérer).")
        return None

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    # Obligatoire : sans ce drapeau, un InstancedStaticMeshComponent affiche le matériau par défaut (damier)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    # --- Paramètres (réglables dans MI_LinkNeon sans toucher au graphe) ---
    link_color = add_vector_param(material, "LinkColor", unreal.LinearColor(0.15, 0.15, 0.15, 1.0), -1100, -300)
    neon_color = add_vector_param(material, "NeonColor", unreal.LinearColor(1.0, 1.0, 1.0, 1.0), -1100, -100)
    glow = add_scalar_param(material, "GlowIntensity", 25.0, -1100, 100)
    pulse_speed = add_scalar_param(material, "PulseSpeed", 1.5, -1100, 300)
    pulse_amount = add_scalar_param(material, "PulseAmount", 0.2, -1100, 450)

    # --- Signal envoyé par le C++ : 0 ou 1 par trait ---
    highlight = add_node(material, unreal.MaterialExpressionPerInstanceCustomData, -1100, -500)
    highlight.set_editor_property("data_index", 0)
    highlight.set_editor_property("const_default_value", 0.0)

    # --- Base Color : gris → blanc selon Highlight ---
    lerp = add_node(material, unreal.MaterialExpressionLinearInterpolate, -500, -300)
    connect(link_color, lerp, "A")
    connect(neon_color, lerp, "B")
    connect(highlight, lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # --- Pulsation : 1 + PulseAmount x sin(Time x PulseSpeed), oscille entre 0.8 et 1.2 ---
    time = add_node(material, unreal.MaterialExpressionTime, -900, 250)
    time_scaled = multiply(material, time, pulse_speed, -750, 300)
    sine = add_node(material, unreal.MaterialExpressionSine, -600, 300)   # Period = 1 : une oscillation par unité
    connect(time_scaled, sine, "")
    sine_scaled = multiply(material, sine, pulse_amount, -450, 350)
    pulse = add_node(material, unreal.MaterialExpressionAdd, -300, 350)
    connect(sine_scaled, pulse, "A")
    pulse.set_editor_property("const_b", 1.0)   # entrée B non branchée = constante 1

    # --- Emissive : NeonColor x GlowIntensity x Highlight x Pulse (> 1 → bloom → halo néon) ---
    neon_glow = multiply(material, neon_color, glow, -750, 0)
    neon_on = multiply(material, neon_glow, highlight, -450, 0)
    emissive = multiply(material, neon_on, pulse, -150, 100)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[LinkNeon] {material_path} créé.")
    return material


def build_instance(material):
    instance_path = f"{MATERIAL_DIR}/{INSTANCE_NAME}"
    if eal.does_asset_exist(instance_path):
        unreal.log_warning(f"[LinkNeon] {instance_path} existe déjà : rien n'est fait.")
        return
    instance = asset_tools.create_asset(INSTANCE_NAME, MATERIAL_DIR, unreal.MaterialInstanceConstant,
                                        unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(instance, material)
    eal.save_asset(instance_path)
    unreal.log(f"[LinkNeon] {instance_path} créé. À assigner dans BP_Board > LinkMeshes > Materials > Element 0.")


created = build_material()
if created:
    build_instance(created)
