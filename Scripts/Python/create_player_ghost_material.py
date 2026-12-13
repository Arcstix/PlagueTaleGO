# Génère le matériau du double du joueur aspiré par la Créature : M_PlayerGhost (dans /Game/Materials).
# Le C++ (APlayerAspirationGhost) le charge tout seul par son chemin : rien à assigner à la main.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Ne remplace jamais un asset existant : supprimer M_PlayerGhost à la main pour régénérer.
#
# Translucide, éclairé (Surface ForwardShading : ombrage par pixel, comme un objet opaque) pour que le double
# ressemble au personnage et puisse être confondu avec lui. Paramètres envoyés par le C++ :
#   GhostColor   (Vector) : couleur (par défaut : bleu de la poussière du joueur)
#   GhostOpacity (Scalar) : opacité, animée (apparition, effacement)
#   GhostEmissive (Scalar) : lueur, Emissive = GhostColor × GhostEmissive (Emissive Strength des réglages)
# Réglable dans une instance : GhostRoughness.

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_PlayerGhost"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input):
    """Relie la sortie principale de from_node à l'entrée to_input de to_node ("" = première entrée)."""
    if not mel.connect_material_expressions(from_node, "", to_node, to_input):
        unreal.log_error(f"[PlayerGhost] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[PlayerGhost] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    # Le double copie aussi un personnage en Skeletal Mesh (Poseable Mesh) : sinon le matériau y serait remplacé par défaut
    material.set_editor_property("used_with_skeletal_mesh", True)

    color = add_node(material, unreal.MaterialExpressionVectorParameter, -600, -100)
    color.set_editor_property("parameter_name", "GhostColor")
    color.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.82, 1.0))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)

    opacity = scalar(material, "GhostOpacity", 0.3, -600, 100)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    roughness = scalar(material, "GhostRoughness", 0.7, -600, 200)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)

    emissive_strength = scalar(material, "GhostEmissive", 0.1, -600, 300)
    emissive = add_node(material, unreal.MaterialExpressionMultiply, -300, 250)
    connect(color, emissive, "A")
    connect(emissive_strength, emissive, "B")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[PlayerGhost] {material_path} créé : double translucide du joueur aspiré par la Créature.")


build_material()
