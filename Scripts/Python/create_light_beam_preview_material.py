# Génère le matériau des rayons d'aperçu de l'artefact de lumière : M_LightBeamPreview (dans /Game/Materials).
# Le C++ (ALightArtefactBeam) le charge tout seul par son chemin : rien à assigner à la main.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Ne remplace jamais un asset existant : supprimer M_LightBeamPreview à la main pour régénérer.
#
# Façon lampe de Darkwood (12/12/2026) : un CERCLE doux autour du joueur, et un CÔNE par direction qui en sort,
# étroit au départ et large au bout (avant : rayon de largeur constante).
# Le même matériau dessine les deux formes : chaque acteur (un cône, ou le cercle) a sa copie dynamique.
#
# Le dessin est calculé dans le MONDE (pas avec les UV du plan), à partir de valeurs envoyées par le C++ :
#   Cône   : BeamStart (début, monde), BeamDir (direction), BeamRight (côté), BeamLength (0 = pas de cône),
#            BeamStartHalfWidth (demi-largeur au départ), BeamHalfWidth (demi-largeur au bout), en cm
#   Cercle : CircleCenter (monde), CircleRadius (cm, 0 = pas de cercle)
#   Commun : BeamColor, BeamIntensity (0 = éteint ; animé par le C++ : apparition, survol, disparition)
#
# Calcul (nœud Custom, code HLSL plus bas ; Unlit, Additive : il ajoute de la lumière, il ne masque rien) :
#   t      = dot(Rel, BeamDir) / BeamLength            (0 au départ, 1 au bout)
#   hw     = lerp(BeamStartHalfWidth, BeamHalfWidth, t) (le cône s'élargit)
#   Along  = saturate(t x StartFade) x saturate(1 - t) ^ FalloffPower
#   Across = saturate(1 - |dot(Rel, BeamRight)| / hw) ^ EdgeSoftness
#   Circle = saturate(1 - distance au centre / CircleRadius) ^ CircleSoftness
#   Emissive = BeamColor x BeamIntensity x max(Along x Across, Circle)

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_LightBeamPreview"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

SHAPE_HLSL = r"""
float Cone = 0.0;
if (Length > 1.0)
{
	float3 Rel = WorldPos - Start;
	float T = dot(Rel, Dir) / Length;
	// Le cône s'élargit du départ au bout
	float HalfWidth = max(lerp(StartHalfWidth, EndHalfWidth, saturate(T)), 1.0);
	float Along = saturate(T * StartFade) * pow(saturate(1.0 - T), FalloffPower);
	float Across = pow(saturate(1.0 - abs(dot(Rel, Right)) / HalfWidth), EdgeSoftness);
	Cone = Along * Across;
}
float Circle = 0.0;
if (CircleRadius > 1.0)
{
	// Distance au sol seulement (x, y) : le disque reste rond même si le plan est un peu plus haut
	float D = length((WorldPos - CircleCenter).xy) / CircleRadius;
	Circle = pow(saturate(1.0 - D), CircleSoftness);
}
return max(Cone, Circle);
"""


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input):
    """Relie la sortie principale de from_node à l'entrée to_input de to_node ("" = première entrée)."""
    if not mel.connect_material_expressions(from_node, "", to_node, to_input):
        unreal.log_error(f"[LightBeam] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def vector3(material, name, value, x, y):
    """Paramètre couleur/vecteur, réduit à ses 3 composantes (RGB) pour les calculs."""
    node = add_node(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    mask = add_node(material, unreal.MaterialExpressionComponentMask, x + 220, y)
    mask.set_editor_property("r", True)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", True)
    mask.set_editor_property("a", False)
    connect(node, mask, "")
    return mask


def binary(material, expression_class, a, b, x, y):
    node = add_node(material, expression_class, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[LightBeam] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("two_sided", True)

    # --- Entrées du nœud Custom : (nom dans le HLSL, nœud source) ---
    sources = [
        ("WorldPos", add_node(material, unreal.MaterialExpressionWorldPosition, -1100, -700)),
        # Valeurs envoyées par le C++ (une copie dynamique par acteur)
        ("Start", vector3(material, "BeamStart", unreal.LinearColor(0, 0, 0, 0), -1100, -550)),
        ("Dir", vector3(material, "BeamDir", unreal.LinearColor(1, 0, 0, 0), -1100, -400)),
        ("Right", vector3(material, "BeamRight", unreal.LinearColor(0, 1, 0, 0), -1100, -250)),
        ("Length", scalar(material, "BeamLength", 400.0, -1100, -100)),
        ("StartHalfWidth", scalar(material, "BeamStartHalfWidth", 20.0, -1100, 0)),
        ("EndHalfWidth", scalar(material, "BeamHalfWidth", 160.0, -1100, 100)),
        ("CircleCenter", vector3(material, "CircleCenter", unreal.LinearColor(0, 0, 0, 0), -1100, 200)),
        ("CircleRadius", scalar(material, "CircleRadius", 0.0, -1100, 350)),
        # Forme (réglable dans une instance de ce matériau)
        ("StartFade", scalar(material, "StartFade", 5.0, -1100, 450)),           # plus grand = départ plus net
        ("FalloffPower", scalar(material, "FalloffPower", 1.6, -1100, 550)),     # plus grand = s'éteint plus tôt vers le bout
        ("EdgeSoftness", scalar(material, "EdgeSoftness", 1.5, -1100, 650)),     # plus grand = bords du cône plus doux
        ("CircleSoftness", scalar(material, "CircleSoftness", 1.4, -1100, 750)), # plus grand = bord du cercle plus doux
    ]

    custom = add_node(material, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property("description", "Cone + circle")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property("code", SHAPE_HLSL)
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)
    for name, node in sources:
        connect(node, custom, name)

    # --- Emissive = BeamColor x BeamIntensity x forme ---
    color = vector3(material, "BeamColor", unreal.LinearColor(1.0, 0.9, 0.7, 1.0), -500, 300)
    intensity = scalar(material, "BeamIntensity", 1.0, -500, 450)
    lit = binary(material, unreal.MaterialExpressionMultiply, custom, intensity, -100, 100)
    emissive = binary(material, unreal.MaterialExpressionMultiply, color, lit, 100, 200)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[LightBeam] {material_path} créé : cônes et cercle d'aperçu de l'artefact de lumière.")


build_material()
