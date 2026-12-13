# Génère le matériau post-process de la vignette de poussière : M_PP_DustVignette (dans /Game/Materials).
# Utilisé par ABoardCameraRig pendant la poursuite de la Créature. Le C++ le charge tout seul par son chemin.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis relancer la PIE.
# Ne remplace jamais un asset existant : supprimer M_PP_DustVignette à la main pour régénérer.
#
# Rendu (12/12/2026) : la vignette est l'image de la poussière du joueur aspirée par la Créature.
# - Des grains très petits, bleus et gris comme la trace du joueur, posés sur une grille à l'écran, plus nombreux vers les
#   bords, aucun au centre. Plus nombreux encore sur le bord vers lequel la poussière part (TowardSideBoost).
# - Toute la grille glisse dans la direction joueur → Créature vue à l'écran (FlowDirection / FlowOffset, calculés par le
#   C++ à chaque image) : Créature à droite du joueur = grains qui filent vers la droite. Grains étirés dans ce sens.
# - Une deuxième couche, plus rare et plus rapide (ZigzagShare), avance en zigzag saccadé : chaque grain fait des écarts
#   brusques sur le côté, puis s'arrête un instant, puis repart de l'autre côté.
# - Sous les grains, un voile bleu très léger (dégradé vers les bords, HazeOpacity 0,15), plus marqué côté aspiration.
# - Sous le voile, une obscurité (DarkOpacity, 0 par défaut) : les bords foncent vers le noir. Utilisée pendant
#   l'inspiration de la Créature (tour d'alerte avant sa détection).
# - Une couche « vague » ponctuelle (ABoardCameraRig::PlayVignetteWave, souffle de la détection) : des grains étirés
#   filent sur les bords (à partir de WaveRadius, fondu WaveSoftness) dans WaveDirection, chaque voie à sa vitesse,
#   et les bords foncent.
#   Indépendante de VignetteAmount : elle se joue aussi quand la vignette est éteinte.
# Avant le 12/12/2026 : grille polaire, grains aspirés vers l'extérieur de l'écran, sans direction.
#
# Les grains sont calculés dans UN nœud Custom (code HLSL, en bas de ce fichier) : bien plus lisible qu'un graphe de
# 100 nœuds, surtout pour la couche zigzag qui doit regarder plusieurs voies voisines (boucle).
#
# Paramètres envoyés par le C++ : DustColorA, DustColorB, VignetteAmount (opacité × fondu), GrainDensity, GrainSize,
# GrainStretch, VignetteRadius, VignetteSoftness, EdgeCoverage, TowardSideBoost, ZigzagShare, ZigzagAmplitude, ZigzagRate,
# HazeColor, HazeOpacity, HazeRadius, HazeSoftness, DarkOpacity, DarkRadius, DarkSoftness,
# FlowDirection (x, y), FlowOffset (x, y), FlowDistance,
# vague : WaveAmount, WaveDark, WaveColorA, WaveColorB, WaveDirection (x, y), WaveDistance, WaveDensity, WaveSize,
# WaveStretch, WaveCoverage, WaveCenterCoverage, WaveRadius, WaveSoftness, WaveSpeedSpread.
#
# Graphe produit (Post Process, après le tonemapper) :
#   Custom(UV, ViewSize, Time, paramètres) → (couleur, alpha) : obscurité, voile et grains × VignetteAmount, puis vague
#   Sortie = Lerp(Scene, couleur, alpha)

import unreal

MATERIAL_DIR = "/Game/Materials"
MATERIAL_NAME = "M_PP_DustVignette"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

# Code HLSL du nœud Custom. Coordonnées : C = position centrée, en hauteurs d'écran (x vers la droite, y vers le bas).
# Hash = « hash33 » de Dave Hoskins (sans sin : stable même pour de grands numéros de cellule).
GRAIN_HLSL = r"""
// --- Masque : rien au centre, de plus en plus de grains vers les bords ---
float2 C = (UV - 0.5) * float2(ViewSize.x / ViewSize.y, 1.0);
float Mask = saturate((length((UV - 0.5) * 2.0) - Radius) / Softness);
Mask *= Mask;

// --- Direction de l'aspiration (nulle = pas encore connue : grains immobiles, ronds) ---
float HasDir = step(0.0001, dot(FlowDir, FlowDir));
float2 Dir = HasDir > 0.5 ? normalize(FlowDir) : float2(1.0, 0.0);
float2 Perp = float2(-Dir.y, Dir.x);
float St = lerp(1.0, Stretch, HasDir);
// Bord vers lequel la poussière part : 1 ; bord opposé : -1
float Side = HasDir * dot(C / max(length(C), 0.0001), Dir);
Mask *= 1.0 - TowardSideBoost * 0.5 * (1.0 - Side);

// --- Couche 1 : grains qui filent (la grille entière glisse de FlowOffset) ---
float2 P = (C - FlowOffset) * Density;
float2 Cell = floor(P);
float3 R = frac(float3(Cell.xyx) * float3(0.1031, 0.1030, 0.0973));
R += dot(R, R.yxz + 33.33);
R = frac((R.xxy + R.yzz) * R.zyx);
float2 D = frac(P) - (0.25 + R.xy * 0.5);
float2 DS = float2(dot(D, Dir) / St, dot(D, Perp));
float Grain = saturate((Size - length(DS)) / (Size * 0.6));
float Keep = saturate((Mask * Coverage - R.z) * 20.0);
float Alpha = Grain * Keep;
float3 Color = lerp(ColorA, ColorB, round(frac(R.z * 17.3)));

// --- Couche 2 : grains en zigzag saccadé ---
// Grille deux fois plus large, tournée dans le sens de l'aspiration : voies parallèles à la direction.
// Chaque grain avance 1,6 fois plus vite et s'écarte de sa voie de ±Amp cellules : on teste donc les voies voisines.
float ZD = Density * 0.5;
float2 Q = float2(dot(C, Dir) - FlowDistance * 1.6, dot(C, Perp)) * ZD;
float AlongCell = floor(Q.x);
float LaneBase = floor(Q.y);
float Amp = clamp(ZigzagAmplitude, 0.0, 4.0);
float ZSize = Size * 0.6;
[unroll]
for (int k = -5; k <= 5; k++)
{
	float Lane = LaneBase + k;
	float3 H = frac(float3(float2(AlongCell, Lane).xyx + 57.0) * float3(0.1031, 0.1030, 0.0973));
	H += dot(H, H.yxz + 33.33);
	H = frac((H.xxy + H.yzz) * H.zyx);
	// Onde en triangle écrêtée : écart rapide d'un côté, court arrêt, écart rapide de l'autre (zigzag brusque).
	// Rythme et départ propres à chaque grain
	float T = Time * ZigzagRate * 0.5 * (0.7 + 0.6 * H.y) + H.x * 8.0;
	float Z = clamp((abs(frac(T) - 0.5) * 4.0 - 1.0) * 2.5, -1.0, 1.0) * Amp;
	float2 DZ = Q - float2(AlongCell + 0.25 + 0.5 * H.x, Lane + 0.5 + Z);
	DZ.x /= St;
	float A = saturate((ZSize - length(DZ)) / (ZSize * 0.6)) * saturate((Mask * Coverage * ZigzagShare - H.z) * 20.0);
	if (A > Alpha)
	{
		Alpha = A;
		Color = lerp(ColorA, ColorB, round(frac(H.z * 17.3)));
	}
}

// --- Voile bleu SOUS les grains : dégradé doux vers les bords, à peine visible, plus marqué côté aspiration ---
float EdgeR = length((UV - 0.5) * 2.0);
float SideWeight = 1.0 - TowardSideBoost * 0.5 * (1.0 - Side);
float Haze = saturate((EdgeR - HazeRadius) / HazeSoftness);
Haze = Haze * Haze * HazeOpacity * SideWeight;

// --- Obscurité SOUS le voile (souffle de la Créature) : les bords foncent vers le noir, plus côté aspiration ---
float Dark = saturate((EdgeR - DarkRadius) / DarkSoftness);
Dark = Dark * Dark * DarkOpacity * SideWeight;

// --- Couche 3 : vague (souffle ponctuel, PlayVignetteWave) : grains sur les bords de l'écran ---
// Grille tournée dans le sens de la vague ; chaque voie a sa propre vitesse (WaveSpeedSpread) : de la profondeur.
// Grains à partir de WaveRadius (fondu WaveSoftness), WaveCenterCoverage en deçà : le plateau reste lisible.
float WaveAlpha = 0.0;
float3 WaveColor = WaveColorA;
float WaveDarkA = 0.0;
if (WaveAmount > 0.0001 || WaveDark > 0.0001)
{
	float HasWaveDir = step(0.0001, dot(WaveDir, WaveDir));
	float2 WD = HasWaveDir > 0.5 ? normalize(WaveDir) : float2(1.0, 0.0);
	float2 WP = float2(-WD.y, WD.x);
	float WSt = max(WaveStretch, 1.0);
	float2 WQ = float2(dot(C, WD), dot(C, WP)) * WaveDensity;
	float WLane = floor(WQ.y);
	float3 L = frac(float3(WLane, WLane * 1.7, WLane * 2.3) * float3(0.1031, 0.1030, 0.0973) + 11.0);
	L += dot(L, L.yzx + 33.33);
	L = frac((L.xxy + L.yzz) * L.zyx);
	float Along = WQ.x - WaveDistance * WaveDensity * (1.0 + WaveSpeedSpread * L.x);
	float WCellX = floor(Along);
	float3 WH = frac(float3(WCellX, WLane, WCellX + WLane) * float3(0.1031, 0.1030, 0.0973) + 5.0);
	WH += dot(WH, WH.yxz + 33.33);
	WH = frac((WH.xxy + WH.yzz) * WH.zyx);
	float2 WDiff = float2(frac(Along) - (0.25 + 0.5 * WH.x), frac(WQ.y) - (0.25 + 0.5 * WH.y));
	WDiff.x /= WSt;
	float WGrain = saturate((WaveSize - length(WDiff)) / (WaveSize * 0.6));
	float WCov = WaveCoverage * lerp(WaveCenterCoverage, 1.0, saturate((EdgeR - WaveRadius) / max(WaveSoftness, 0.01)));
	WaveAlpha = WGrain * saturate((WCov - WH.z) * 20.0) * WaveAmount;
	WaveColor = lerp(WaveColorA, WaveColorB, round(frac(WH.z * 17.3)));
	WaveDarkA = saturate((EdgeR - 0.35) / 0.9);
	WaveDarkA = WaveDarkA * WaveDarkA * WaveDark;
}

// --- Composition de bas en haut (« over », couleurs prémultipliées) : obscurité, voile, grains des bords, vague.
// Amount (VignetteAmount : opacité × fondu de la vignette) ne touche que les couches de la vignette, pas la vague ---
// (noms Prem / OutA : P et A sont déjà pris plus haut)
float OutA = saturate(Dark * Amount + WaveDarkA);
float3 Prem = float3(0.0, 0.0, 0.0);
float HA = Haze * Amount;
Prem = HazeColor * HA + Prem * (1.0 - HA);
OutA = HA + OutA * (1.0 - HA);
float GA = Alpha * Amount;
Prem = Color * GA + Prem * (1.0 - GA);
OutA = GA + OutA * (1.0 - GA);
Prem = WaveColor * WaveAlpha + Prem * (1.0 - WaveAlpha);
OutA = WaveAlpha + OutA * (1.0 - WaveAlpha);
return float4(Prem / max(OutA, 0.0001), OutA);
"""


def add_node(material, expression_class, x, y):
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input, from_output=""):
    if not mel.connect_material_expressions(from_node, from_output, to_node, to_input):
        unreal.log_error(f"[DustVignette] Connexion impossible : {from_node.get_name()}.{from_output} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def mask(material, source, channels, x, y, from_output=""):
    """Garde les composantes voulues ("rgb", "rg", "r", "a"…)."""
    node = add_node(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in "rgba":
        node.set_editor_property(channel, channel in channels)
    connect(source, node, "", from_output)
    return node


def vector_param(material, name, value, channels, x, y):
    node = add_node(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return mask(material, node, channels, x + 220, y)


def build_material():
    material_path = f"{MATERIAL_DIR}/{MATERIAL_NAME}"
    if eal.does_asset_exist(material_path):
        unreal.log_warning(f"[DustVignette] {material_path} existe déjà : réutilisé tel quel (le supprimer pour régénérer).")
        return

    material = asset_tools.create_asset(MATERIAL_NAME, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    try:
        material.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    except Exception as error:   # nom de l'enum différent selon la version : la valeur par défaut convient aussi
        unreal.log_warning(f"[DustVignette] Blendable Location non réglée ({error}) : valeur par défaut gardée.")

    # --- Nœud Custom : une entrée par nom (les noms sont ceux utilisés dans GRAIN_HLSL) ---
    custom = add_node(material, unreal.MaterialExpressionCustom, -200, 0)
    custom.set_editor_property("description", "Dust grains (flow + zigzag)")
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    custom.set_editor_property("code", GRAIN_HLSL)

    y = -900
    sources = []   # (nom de l'entrée, nœud source)

    def add_source(name, node):
        sources.append((name, node))

    # Coordonnées de l'écran (0 → 1), taille de l'écran, temps
    screen = add_node(material, unreal.MaterialExpressionScreenPosition, -1100, y)
    add_source("UV", mask(material, screen, "rg", -850, y, "ViewportUV"))
    view_size = add_node(material, unreal.MaterialExpressionViewSize, -1100, y + 150)
    add_source("ViewSize", view_size)
    add_source("Time", add_node(material, unreal.MaterialExpressionTime, -1100, y + 250))

    # Direction et avancée (envoyées par le C++ à chaque image)
    add_source("FlowDir", vector_param(material, "FlowDirection", unreal.LinearColor(0.0, 0.0, 0.0, 0.0), "rg", -1100, y + 350))
    add_source("FlowOffset", vector_param(material, "FlowOffset", unreal.LinearColor(0.0, 0.0, 0.0, 0.0), "rg", -1100, y + 500))
    add_source("FlowDistance", scalar(material, "FlowDistance", 0.0, -1100, y + 650))

    # Réglages (FBoardCameraVignette)
    row = y + 750
    for input_name, param_name, value in [
        ("Density", "GrainDensity", 115.0),
        ("Size", "GrainSize", 0.2),
        ("Stretch", "GrainStretch", 1.8),
        ("Radius", "VignetteRadius", 0.75),
        ("Softness", "VignetteSoftness", 0.5),
        ("Coverage", "EdgeCoverage", 0.2),
        ("TowardSideBoost", "TowardSideBoost", 0.5),
        ("ZigzagShare", "ZigzagShare", 0.35),
        ("ZigzagAmplitude", "ZigzagAmplitude", 3.0),
        ("ZigzagRate", "ZigzagRate", 7.0),
        ("HazeOpacity", "HazeOpacity", 0.15),
        ("HazeRadius", "HazeRadius", 0.6),
        ("HazeSoftness", "HazeSoftness", 0.8),
        ("Amount", "VignetteAmount", 0.0),
        # Obscurité (souffle de la Créature, 12/12/2026)
        ("DarkOpacity", "DarkOpacity", 0.0),
        ("DarkRadius", "DarkRadius", 0.5),
        ("DarkSoftness", "DarkSoftness", 0.9),
        # Vague ponctuelle (ABoardCameraRig::PlayVignetteWave)
        ("WaveAmount", "WaveAmount", 0.0),
        ("WaveDark", "WaveDark", 0.0),
        ("WaveDistance", "WaveDistance", 0.0),
        ("WaveDensity", "WaveDensity", 80.0),
        ("WaveSize", "WaveSize", 0.18),
        ("WaveStretch", "WaveStretch", 2.5),
        ("WaveCoverage", "WaveCoverage", 0.2),
        ("WaveCenterCoverage", "WaveCenterCoverage", 0.0),
        ("WaveRadius", "WaveRadius", 0.6),
        ("WaveSoftness", "WaveSoftness", 0.4),
        ("WaveSpeedSpread", "WaveSpeedSpread", 0.8),
    ]:
        add_source(input_name, scalar(material, param_name, value, -1100, row))
        row += 110
    add_source("ColorA", vector_param(material, "DustColorA", unreal.LinearColor(0.15, 0.5, 1.0, 1.0), "rgb", -1100, row))
    add_source("ColorB", vector_param(material, "DustColorB", unreal.LinearColor(0.55, 0.57, 0.6, 1.0), "rgb", -1100, row + 150))
    add_source("HazeColor", vector_param(material, "HazeColor", unreal.LinearColor(0.08, 0.3, 1.0, 1.0), "rgb", -1100, row + 300))
    add_source("WaveColorA", vector_param(material, "WaveColorA", unreal.LinearColor(0.15, 0.5, 1.0, 1.0), "rgb", -1100, row + 450))
    add_source("WaveColorB", vector_param(material, "WaveColorB", unreal.LinearColor(0.55, 0.57, 0.6, 1.0), "rgb", -1100, row + 600))
    add_source("WaveDir", vector_param(material, "WaveDirection", unreal.LinearColor(1.0, 0.0, 0.0, 0.0), "rg", -1100, row + 750))

    # Déclarer les entrées du nœud, puis les brancher par leur nom
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    custom.set_editor_property("inputs", inputs)
    for name, node in sources:
        connect(node, custom, name)

    # --- Sortie = Lerp(Scene, couleur, alpha). VignetteAmount est appliqué DANS le nœud Custom (couches de la
    # vignette seulement) : la vague garde sa propre force (WaveAmount) même quand la vignette est éteinte ---
    grain_color = mask(material, custom, "rgb", 100, -50)
    alpha = mask(material, custom, "a", 100, 100)

    scene = add_node(material, unreal.MaterialExpressionSceneTexture, 100, -300)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    scene_rgb = mask(material, scene, "rgb", 350, -300, "Color")

    result = add_node(material, unreal.MaterialExpressionLinearInterpolate, 600, 0)
    connect(scene_rgb, result, "A")
    connect(grain_color, result, "B")
    connect(alpha, result, "Alpha")
    mel.connect_material_property(result, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(material_path)
    unreal.log(f"[DustVignette] {material_path} créé : la caméra du plateau l'utilise pendant la poursuite.")


build_material()
