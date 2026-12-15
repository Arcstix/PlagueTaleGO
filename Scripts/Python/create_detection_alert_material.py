# Génère le matériau du signe d'alerte des cases que la Créature va détecter : M_DetectionAlertMarks (dans /Game/Materials).
# Le C++ (ACreaturePathVisual) le charge tout seul par son chemin si DA_Entity_Creature > Detection Alert Material est vide.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Relançable : si M_DetectionAlertMarks existe déjà, son graphe est vidé puis reconstruit sur place (réglages par défaut).
#
# Signe (13/12/2026, demande GP) : un anneau rouge en pointillés autour de la case, pendant le tour où la zone de
# détection est affichée. Posé sur un plan à plat (UV du plan, centre = 0,5 ; 0,5).
# Retouché le même jour (retour GP : « pas très rond ») : un seul rayon pour tous les traits (avant : rayon et longueur
# au hasard par trait), traits réguliers, bords nets à l'échelle du pixel (fwidth) au lieu d'un flou fixe.
# Calcul (nœud Custom, code HLSL plus bas ; Unlit, Additive : il ajoute de la lumière rouge, il ne masque rien) :
#   - anneau de rayon Radius (1 = bord du plan) et d'épaisseur Thickness ;
#   - coupé en DashCount traits égaux, chacun couvrant DashFill de sa part du cercle (le reste = espace) ;
#   - les traits sont centrés sur les diagonales de la case (les espaces tombent sur les liens), par rapport aux axes
#     du MONDE (calculés dans le matériau), donc quelle que soit la rotation du plan ; DashRotation les décale (degrés) ;
#   - ils clignotent tous ensemble : BlinkRate clignotements par seconde, allumés BlinkDuty du temps,
#     BlinkAmount 1 = complètement éteints entre deux (0 = fixes) ;
#   - RotationSpeed (tours par seconde) les fait tourner si besoin (0 par défaut : immobiles).
#   Emissive = AlertColor x AlertIntensity x traits
# Retouché une deuxième fois le même jour (demande GP) : 4 gros traits fixes qui clignotent (avant : 12 traits fins
# qui tournaient, avec une pulsation et un léger clignotement au hasard par trait).

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_DetectionAlertMarks"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

MARKS_HLSL = r"""
// Position centrée : R = 0 au centre du plan, 1 au bord
float2 P = UV - 0.5;
float R = length(P) * 2.0;

// Direction de l'axe X du MONDE dans les UV du plan, tirée des dérivées écran (le plan est plat : UV et monde sont
// liés par une transformation linéaire). Les traits sont ainsi placés par rapport aux axes du plateau, quelle que
// soit la rotation donnée au plan par le code
float2 dWx = ddx(WorldPos.xy);
float2 dWy = ddy(WorldPos.xy);
float2 dUx = ddx(UV);
float2 dUy = ddy(UV);
float Det = dWx.x * dWy.y - dWy.x * dWx.y;
float AxisAngle = 0.0;
if (abs(Det) > 1e-10)
{
	float2 WorldXInUV = (dUx * dWy.y - dUy * dWx.y) / Det;
	AxisAngle = atan2(WorldXInUV.y, WorldXInUV.x);
}

// A = angle de 0 à 1 à partir de l'axe X du monde, plus la rotation réglable (DashRotation, en degrés) et la
// rotation animée (RotationSpeed, tours par seconde)
float A = frac((atan2(P.y, P.x) - AxisAngle) / 6.2831853 + DashRotation / 360.0 + Time * RotationSpeed);

// Largeur d'un pixel (en unités de R) : bords nets quelle que soit la distance de la caméra.
// Calculée sur R, sans saut (contrairement à l'angle, qui saute de 1 à 0 à la jointure du cercle)
float AAr = max(fwidth(R), 0.0005);

// Anneau : un seul rayon pour tous les traits, donc un cercle bien rond
float Ring = 1.0 - smoothstep(-AAr, AAr, abs(R - Radius) - Thickness * 0.5);

// Traits : DashCount périodes égales, un trait centré dans chacune (A = 0 sur l'axe X du monde, donc avec 4 traits
// et DashRotation = 0 : centrés sur les diagonales de la case). Largeur d'un pixel convertie en unités de période
float N = max(round(DashCount), 1.0);
float Local = frac(A * N);
float AAa = max(AAr / max(R, 0.001) / 6.2831853 * N, 0.0005);
float Dash = 1.0 - smoothstep(-AAa, AAa, abs(Local - 0.5) - DashFill * 0.5);

// Clignotement de tous les traits ensemble : allumés pendant BlinkDuty de chaque cycle, avec des transitions
// courtes (pas un simple on / off, qui ferait un effet « bug » à l'écran)
float Phase = frac(Time * BlinkRate);
float Lit = smoothstep(0.0, 0.06, Phase) * (1.0 - smoothstep(BlinkDuty, BlinkDuty + 0.06, Phase));
float Blink = lerp(1.0 - BlinkAmount, 1.0, Lit);

return Ring * Dash * Blink;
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
        # Graphe vidé puis reconstruit sur place : l'asset garde son chemin et ses références (supprimer un matériau
        # chargé par l'éditeur échoue souvent)
        material = eal.load_asset(material_path)
        # delete_all_material_expressions laisse parfois des nœuds (constaté le 13/12/2026 : d'anciens paramètres
        # gardaient leur valeur) : on supprime aussi les restants un par un
        mel.delete_all_material_expressions(material)
        for expression in mel.get_material_expressions(material):
            mel.delete_material_expression(material, expression)
        if mel.get_num_material_expressions(material) > 0:
            unreal.log_warning(f"[DetectionAlert] {mel.get_num_material_expressions(material)} nœud(s) restent dans le graphe.")
        unreal.log(f"[DetectionAlert] {material_path} existe déjà : graphe reconstruit sur place.")
    else:
        material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    # Affiché par un Instanced Static Mesh (un plan par case)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    # --- Entrées du nœud Custom : (nom dans le HLSL, nœud source) ---
    sources = [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -600)),
        ("Time", add_node(material, unreal.MaterialExpressionTime, -1100, -500)),
        ("WorldPos", add_node(material, unreal.MaterialExpressionWorldPosition, -1100, -700)),
        # Forme (réglable dans une instance de ce matériau)
        ("DashCount", scalar(material, "DashCount", 4.0, -1100, -400)),         # nombre de traits autour de la case
        ("DashFill", scalar(material, "DashFill", 0.6, -1100, -300)),           # part de chaque période couverte par le trait (0-1)
        ("Radius", scalar(material, "Radius", 0.8, -1100, -200)),               # rayon de l'anneau (1 = bord du plan)
        ("Thickness", scalar(material, "Thickness", 0.08, -1100, -100)),        # épaisseur des traits (même unité)
        ("RotationSpeed", scalar(material, "RotationSpeed", 0.0, -1100, 200)),  # tours par seconde (0 = immobile)
        ("DashRotation", scalar(material, "DashRotation", 0.0, -1100, 100)),    # degrés ; 0 = traits sur les diagonales de la case
        ("BlinkRate", scalar(material, "BlinkRate", 1.5, -1100, 300)),          # clignotements par seconde
        ("BlinkDuty", scalar(material, "BlinkDuty", 0.55, -1100, 400)),         # part du cycle où les traits sont allumés
        ("BlinkAmount", scalar(material, "BlinkAmount", 1.0, -1100, 500)),      # 1 = éteints entre deux, 0 = fixes
    ]

    custom = add_node(material, unreal.MaterialExpressionCustom, -500, 0)
    custom.set_editor_property("description", "Alert dashed ring")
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
    unreal.log(f"[DetectionAlert] {material_path} prêt : signe d'alerte des cases de la prochaine détection.")


build_material()
