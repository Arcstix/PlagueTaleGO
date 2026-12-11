# Génère le matériau des objets posés autour des points de détection (ex. les Boolean de L_09) :
# M_DetectionPointGlow + son instance MI_DetectionPointGlow (dans /Game/Materials),
# puis l'assigne à DA_Entity_Creature > Detection Point Glow Material.
#
# Prérequis : le C++ a été recompilé (la propriété DetectionPointGlowMaterial doit exister sur UCreatureEntityType).
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
# Ne remplace jamais un asset existant : supprimer M_DetectionPointGlow / MI_DetectionPointGlow à la main pour régénérer.
#
# Utilisation : appliquer MI_DetectionPointGlow (ou une autre instance de M_DetectionPointGlow) sur les objets du niveau.
# En jeu, à la fin du premier tour de la Créature, le C++ (ACreaturePathVisual::LightDetectionPointObjects) met
# DetectionActive = 1 sur tous les objets dont le matériau descend de M_DetectionPointGlow : ils s'allument en rouge.
#
# Graphe produit :
#   Base Color     = Lerp(BaseColor, GlowColor, DetectionActive)
#   Roughness      = Roughness
#   Emissive Color = GlowColor x GlowIntensity x DetectionActive x (1 + PulseAmount x Sine(Time x PulseSpeed))

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_DetectionPointGlow"
INSTANCE_NAME = "MI_DetectionPointGlow"
CREATURE_TYPE_PATH = "/Game/Data/Entities/DA_Entity_Creature"
# Néon rouge du trajet du Ver : MI_DetectionPointGlow reprend sa couleur et sa lueur (même rouge à l'écran)
CREATURE_PATH_NEON_PATH = "/Game/Materials/MI_LinkNeonCreature"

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
        unreal.log_error(f"[DetectionGlow] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def multiply(material, a, b, x, y):
    node = add_node(material, unreal.MaterialExpressionMultiply, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[DetectionGlow] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return eal.load_asset(material_path)

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    # --- Paramètres (réglables dans MI_DetectionPointGlow sans toucher au graphe) ---
    base_color = add_vector_param(material, "BaseColor", unreal.LinearColor(0.12, 0.11, 0.10, 1.0), -1100, -400)
    glow_color = add_vector_param(material, "GlowColor", unreal.LinearColor(1.0, 0.03, 0.02, 1.0), -1100, -200)
    glow = add_scalar_param(material, "GlowIntensity", 4.0, -1100, 0)
    roughness = add_scalar_param(material, "Roughness", 0.7, -1100, -550)
    pulse_speed = add_scalar_param(material, "PulseSpeed", 2.0, -1100, 300)
    pulse_amount = add_scalar_param(material, "PulseAmount", 0.15, -1100, 450)

    # --- Signal envoyé par le C++ : 0 = éteint (avant le 1er tour du Ver), 1 = allumé ---
    active = add_scalar_param(material, "DetectionActive", 0.0, -1100, -700)

    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # --- Base Color : couleur de l'objet → rouge quand allumé ---
    lerp = add_node(material, unreal.MaterialExpressionLinearInterpolate, -500, -400)
    connect(base_color, lerp, "A")
    connect(glow_color, lerp, "B")
    connect(active, lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # --- Pulsation légère : 1 + PulseAmount x sin(Time x PulseSpeed) ---
    time = add_node(material, unreal.MaterialExpressionTime, -900, 250)
    time_scaled = multiply(material, time, pulse_speed, -750, 300)
    sine = add_node(material, unreal.MaterialExpressionSine, -600, 300)
    connect(time_scaled, sine, "")
    sine_scaled = multiply(material, sine, pulse_amount, -450, 350)
    pulse = add_node(material, unreal.MaterialExpressionAdd, -300, 350)
    connect(sine_scaled, pulse, "A")
    pulse.set_editor_property("const_b", 1.0)   # entrée B non branchée = constante 1

    # --- Emissive : GlowColor x GlowIntensity x DetectionActive x Pulse (> 1 → bloom → halo) ---
    glow_rgb = multiply(material, glow_color, glow, -750, -50)
    glow_on = multiply(material, glow_rgb, active, -450, -50)
    emissive = multiply(material, glow_on, pulse, -150, 50)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[DetectionGlow] {material_path} créé.")
    return material


def build_instance(material):
    instance_path = f"{MATERIAL_DIR}/{INSTANCE_NAME}"
    if eal.does_asset_exist(instance_path):
        unreal.log(f"[DetectionGlow] {instance_path} existe déjà : réutilisé (seules ses couleurs sont mises à jour).")
        return eal.load_asset(instance_path)
    instance = asset_tools.create_asset(INSTANCE_NAME, MATERIAL_DIR, unreal.MaterialInstanceConstant,
                                        unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(instance, material)
    mel.update_material_instance(instance)
    eal.save_asset(instance_path)
    unreal.log(f"[DetectionGlow] {instance_path} créé : à appliquer sur les objets autour des points de détection.")
    return instance


def match_creature_path_color(instance):
    """Copie la couleur et la lueur du néon du trajet du Ver (MI_LinkNeonCreature) dans MI_DetectionPointGlow.
    Les valeurs lues sont les valeurs effectives (héritées de MI_LinkNeon si l'instance ne les surcharge pas).
    Relancer le script après avoir retouché le néon du trajet pour garder les deux identiques."""
    path_neon = eal.load_asset(CREATURE_PATH_NEON_PATH)
    if not path_neon:
        unreal.log_warning(f"[DetectionGlow] {CREATURE_PATH_NEON_PATH} introuvable : couleurs par défaut gardées.")
        return
    color = mel.get_material_instance_vector_parameter_value(path_neon, "NeonColor")
    glow = mel.get_material_instance_scalar_parameter_value(path_neon, "GlowIntensity")
    mel.set_material_instance_vector_parameter_value(instance, "GlowColor", color)
    mel.set_material_instance_scalar_parameter_value(instance, "GlowIntensity", glow)
    mel.update_material_instance(instance)
    eal.save_asset(instance.get_path_name().split(".")[0])
    unreal.log(f"[DetectionGlow] {INSTANCE_NAME} : GlowColor = {color}, GlowIntensity = {glow} (copiés de {CREATURE_PATH_NEON_PATH}).")


def assign_to_creature_type(material):
    creature_type = eal.load_asset(CREATURE_TYPE_PATH)
    if not creature_type:
        unreal.log_error(f"[DetectionGlow] {CREATURE_TYPE_PATH} introuvable : assigner le matériau à la main.")
        return
    try:
        creature_type.set_editor_property("detection_point_glow_material", material)
    except Exception as error:   # propriété absente = C++ pas encore recompilé
        unreal.log_error(f"[DetectionGlow] Impossible de régler Detection Point Glow Material ({error}). Recompiler le C++ puis relancer.")
        return
    eal.save_asset(CREATURE_TYPE_PATH)
    unreal.log(f"[DetectionGlow] {CREATURE_TYPE_PATH} > Detection Point Glow Material = {material.get_name()}.")


created = build_material()
if created:
    glow_instance = build_instance(created)
    if glow_instance:
        match_creature_path_color(glow_instance)
    assign_to_creature_type(created)
