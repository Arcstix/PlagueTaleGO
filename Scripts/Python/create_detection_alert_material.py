# Génère le matériau du signe d'alerte des cases que la Créature va détecter : M_DetectionAlertMarks (dans /Game/Materials).
# Le C++ (ACreaturePathVisual) le charge tout seul par son chemin si DA_Entity_Creature > Detection Alert Material est vide.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Ne remplace jamais un asset existant : supprimer M_DetectionAlertMarks à la main pour régénérer.
#
# Signe (13/12/2026, demande GP) : une couronne de petits traits rouges en arc de cercle autour de la case, pendant le
# tour où la zone de détection est affichée. Posé sur un plan à plat (UV du plan, centre = 0,5 ; 0,5).
# Calcul (nœud Custom, code HLSL plus bas ; Unlit, Additive : il ajoute de la lumière rouge, il ne masque rien) :
#   - le cercle est coupé en ArcCount secteurs ; dans chacun, un trait d'arc de longueur et de position au hasard ;
#   - chaque trait est à son propre rayon (Radius ± RadiusJitter / 2), d'épaisseur Thickness, bouts adoucis ;
#   - la couronne tourne lentement (RotationSpeed, tours par seconde), chaque trait pulse et clignote au hasard
#     (FlickerRate changements par seconde, FlickerAmount 0 = jamais éteint).
#   Emissive = AlertColor x AlertIntensity x traits
# Le C++ donne à chaque case une rotation au hasard : les couronnes ne sont pas identiques.

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_DetectionAlertMarks"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

MARKS_HLSL = r"""
// Position centrée : R = 0 au centre du plan, 1 au bord ; A = angle de 0 à 1
float2 P = UV - 0.5;
float R = length(P) * 2.0;
float A = frac(atan2(P.y, P.x) / 6.2831853 + 0.5 + Time * RotationSpeed);

// Secteur du trait et ses valeurs au hasard (hash simple)
float N = max(ArcCount, 1.0);
float Seg = floor(A * N);
float H1 = frac(sin(Seg * 12.9898 + 1.3) * 43758.5453);
float H2 = frac(sin(Seg * 78.233 + 4.1) * 43758.5453);
float H3 = frac(sin(Seg * 39.425 + 7.7) * 43758.5453);

// Position dans le secteur et longueur du trait
float Local = frac(A * N);
float Len = lerp(MinArc, MaxArc, H1);
float Start = H2 * (1.0 - Len);
float T = (Local - Start) / max(Len, 0.001);
if (T < 0.0 || T > 1.0)
{
	return 0.0;
}
// Bouts adoucis
float Ends = smoothstep(0.0, 0.15, T) * smoothstep(0.0, 0.15, 1.0 - T);

// Trait fin à son propre rayon
float Rad = Radius + (H3 - 0.5) * RadiusJitter;
float D = abs(R - Rad);
float Stroke = 1.0 - smoothstep(Thickness * 0.5, Thickness * 0.5 + 0.012, D);

// Pulsation douce et clignotement au hasard, propres à chaque trait
float Pulse = 0.75 + 0.25 * sin(Time * PulseSpeed + H2 * 6.2831853);
float FlickStep = floor(Time * FlickerRate + H1 * 7.0);
float On = step(0.3, frac(sin(Seg * 91.7 + FlickStep * 17.13) * 43758.5453));
float Flicker = lerp(1.0, On, FlickerAmount);

return Stroke * Ends * Pulse * Flicker;
"""


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input):
    """Relie la sortie principale de from_node à l'entrée to_input de to_node ("" = première entrée)."""
    if not mel.connect_material_expressions(from_node, "", to_node, to_input):
        unreal.log_error(f"[DetectionAlert] Connexion impossible : {from_node.get_name()} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def binary(material, expression_class, a, b, x, y):
    node = add_node(material, expression_class, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[DetectionAlert] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    # Affiché par un Instanced Static Mesh (un plan par case)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    # --- Entrées du nœud Custom : (nom dans le HLSL, nœud source) ---
    sources = [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -600)),
        ("Time", add_node(material, unreal.MaterialExpressionTime, -1100, -500)),
        # Forme (réglable dans une instance de ce matériau)
        ("ArcCount", scalar(material, "ArcCount", 9.0, -1100, -400)),           # nombre de traits autour de la case
        ("MinArc", scalar(material, "MinArc", 0.25, -1100, -300)),              # longueur d'un trait, en part de son secteur
        ("MaxArc", scalar(material, "MaxArc", 0.55, -1100, -200)),
        ("Radius", scalar(material, "Radius", 0.78, -1100, -100)),              # rayon des traits (1 = bord du plan)
        ("RadiusJitter", scalar(material, "RadiusJitter", 0.14, -1100, 0)),     # écart de rayon entre les traits
        ("Thickness", scalar(material, "Thickness", 0.022, -1100, 100)),        # épaisseur d'un trait (même unité)
        ("RotationSpeed", scalar(material, "RotationSpeed", 0.04, -1100, 200)), # tours par seconde (0 = immobile)
        ("PulseSpeed", scalar(material, "PulseSpeed", 6.0, -1100, 300)),
        ("FlickerRate", scalar(material, "FlickerRate", 5.0, -1100, 400)),      # changements par seconde
        ("FlickerAmount", scalar(material, "FlickerAmount", 0.6, -1100, 500)),  # 0 = jamais éteint, 1 = s'éteint franchement
    ]

    custom = add_node(material, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property("description", "Alert arcs")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    custom.set_editor_property("code", MARKS_HLSL)
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)
    for name, node in sources:
        connect(node, custom, name)

    # --- Emissive = AlertColor x AlertIntensity x traits (> 1 → bloom → halo rouge) ---
    color_param = add_node(material, unreal.MaterialExpressionVectorParameter, -500, 300)
    color_param.set_editor_property("parameter_name", "AlertColor")
    color_param.set_editor_property("default_value", unreal.LinearColor(1.0, 0.04, 0.03, 1.0))
    color = add_node(material, unreal.MaterialExpressionComponentMask, -280, 300)
    for channel, on in (("r", True), ("g", True), ("b", True), ("a", False)):
        color.set_editor_property(channel, on)
    connect(color_param, color, "")
    intensity = scalar(material, "AlertIntensity", 6.0, -500, 450)
    lit = binary(material, unreal.MaterialExpressionMultiply, custom, intensity, -100, 100)
    emissive = binary(material, unreal.MaterialExpressionMultiply, color, lit, 100, 200)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[DetectionAlert] {material_path} créé : signe d'alerte des cases de la prochaine détection.")


build_material()
