# Génère le matériau du signe de danger affiché au-dessus du trou de la Créature le tour avant sa réapparition :
# M_SpawnWarningSign (dans /Game/Materials). Le C++ (ACreaturePathVisual) le charge tout seul par son chemin si
# DA_Entity_Creature > Spawn Warning Material est vide.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Ne remplace jamais un asset existant : supprimer M_SpawnWarningSign à la main pour régénérer.
#
# Signe provisoire (13/12/2026, demande GP) : un panneau « danger », triangle rouge au contour lumineux, fond sombre
# translucide et point d'exclamation, qui pulse. Affiché par un Material Billboard (toujours face à la caméra).
# Dessin calculé dans un nœud Custom (code HLSL plus bas), à partir des UV du billboard (formes en distance signée) :
#   Glow    = contour du triangle + point d'exclamation, x pulsation
#   Opacity = max(Glow, FillOpacity à l'intérieur du triangle)
#   Emissive = WarningColor x WarningIntensity x Glow ; Translucent, Unlit

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_SpawnWarningSign"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

SIGN_HLSL = r"""
// P : centre du billboard = (0, 0), y vers le haut, de -0,5 à 0,5
float2 P = float2(UV.x - 0.5, 0.5 - UV.y);
const float K = 1.7320508;
const float AA = 0.012;

// Triangle équilatéral pointe en haut (distance signée, négative dedans), de y = -0,4 à y = +0,4
float2 Q = P + float2(0.0, 0.1333);
float Rt = 0.44;
Q.x = abs(Q.x) - Rt;
Q.y = Q.y + Rt / K;
if (Q.x + K * Q.y > 0.0)
{
	Q = float2(Q.x - K * Q.y, -K * Q.x - Q.y) / 2.0;
}
Q.x -= clamp(Q.x, -2.0 * Rt, 0.0);
float Tri = -length(Q) * sign(Q.y) - Corner;

// Contour du triangle
float Outline = 1.0 - smoothstep(0.0, AA, abs(Tri) - Thickness);

// Point d'exclamation : une barre (capsule) et un point
float2 A = float2(0.0, 0.13);
float2 B = float2(0.0, -0.13);
float2 PA = P - A;
float2 BA = B - A;
float H = saturate(dot(PA, BA) / dot(BA, BA));
float Bar = length(PA - BA * H) - lerp(0.05, 0.03, H);
float Dot = length(P - float2(0.0, -0.25)) - 0.045;
float Mark = 1.0 - smoothstep(0.0, AA, min(Bar, Dot));

// Pulsation (jamais complètement éteint)
float Pulse = 1.0 - PulseAmount * (0.5 + 0.5 * sin(Time * PulseSpeed));
float Glow = saturate(Outline + Mark) * Pulse;
float Fill = (Tri < 0.0) ? FillOpacity : 0.0;
return float2(Glow, saturate(max(Glow, Fill)));
"""


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input):
    """Relie la sortie principale de from_node à l'entrée to_input de to_node ("" = première entrée)."""
    if not mel.connect_material_expressions(from_node, "", to_node, to_input):
        unreal.log_error(f"[SpawnWarning] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def mask(material, source, channels, x, y):
    """Garde les canaux donnés ("r", "g"...) de la sortie de source."""
    node = add_node(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in ("r", "g", "b", "a"):
        node.set_editor_property(channel, channel in channels)
    connect(source, node, "")
    return node


def binary(material, expression_class, a, b, x, y):
    node = add_node(material, expression_class, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[SpawnWarning] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("two_sided", True)

    # --- Entrées du nœud Custom : (nom dans le HLSL, nœud source) ---
    sources = [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -500)),
        ("Time", add_node(material, unreal.MaterialExpressionTime, -1100, -400)),
        # Forme (réglable dans une instance de ce matériau)
        ("Thickness", scalar(material, "Thickness", 0.025, -1100, -300)),     # épaisseur du contour (UV)
        ("Corner", scalar(material, "Corner", 0.03, -1100, -200)),            # arrondi des coins du triangle
        ("FillOpacity", scalar(material, "FillOpacity", 0.45, -1100, -100)),  # fond sombre du panneau (0 = transparent)
        ("PulseSpeed", scalar(material, "PulseSpeed", 6.0, -1100, 0)),
        ("PulseAmount", scalar(material, "PulseAmount", 0.5, -1100, 100)),    # 0 = fixe, 1 = s'éteint presque
    ]

    custom = add_node(material, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property("description", "Warning sign")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    custom.set_editor_property("code", SIGN_HLSL)
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)
    for name, node in sources:
        connect(node, custom, name)

    glow = mask(material, custom, ("r",), -250, -50)
    opacity = mask(material, custom, ("g",), -250, 100)

    # --- Emissive = WarningColor x WarningIntensity x Glow ; Opacity = Glow ou fond ---
    color_param = add_node(material, unreal.MaterialExpressionVectorParameter, -500, 300)
    color_param.set_editor_property("parameter_name", "WarningColor")
    color_param.set_editor_property("default_value", unreal.LinearColor(1.0, 0.04, 0.03, 1.0))
    color = mask(material, color_param, ("r", "g", "b"), -280, 300)
    intensity = scalar(material, "WarningIntensity", 8.0, -500, 450)
    lit = binary(material, unreal.MaterialExpressionMultiply, glow, intensity, -50, 150)
    emissive = binary(material, unreal.MaterialExpressionMultiply, color, lit, 150, 200)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[SpawnWarning] {material_path} créé : signe de danger avant la réapparition de la Créature.")


build_material()
