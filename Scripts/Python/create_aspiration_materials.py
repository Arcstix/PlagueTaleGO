# Génère les matériaux des aspirations de la Créature (13/12/2026, demande GP : aspirations plus lisibles) :
#   - M_AspirationStream      : courants (rubans Niagara) qui tournent en spirale vers la gueule ;
#   - M_AspirationHaze        : distorsion de l'air (réfraction) devant la gueule pendant la vraie détection ;
#   - M_AspirationGroundStreak: traînées au sol (decal) tracées vers la Créature, qui s'effacent.
# Tous dans /Game/Materials. Le C++ et les Niagara les chargent par leur chemin.
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier. Puis redémarrer la PIE.
# Relançable : un matériau qui existe déjà voit son graphe vidé puis reconstruit sur place (réglages par défaut).

import unreal

MATERIAL_DIR = "/Game/Materials"

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def add_node(material, expression_class, x, y):
    """Crée un nœud dans le graphe du matériau, à la position (x, y)."""
    return mel.create_material_expression(material, expression_class, x, y)


def connect(from_node, to_node, to_input, from_output=""):
    """Relie la sortie from_output de from_node ("" = principale) à l'entrée to_input de to_node ("" = première)."""
    if not mel.connect_material_expressions(from_node, from_output, to_node, to_input):
        unreal.log_error(f"[Aspiration] Connexion impossible : {from_node.get_name()}.{from_output} -> {to_node.get_name()}.{to_input}")


def scalar(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def vector(material, name, value, x, y):
    node = add_node(material, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def mask(material, source, channels, x, y, from_output=""):
    """Garde seulement les canaux donnés ("rgb", "a"...)."""
    node = add_node(material, unreal.MaterialExpressionComponentMask, x, y)
    for channel in "rgba":
        node.set_editor_property(channel, channel in channels)
    connect(source, node, "", from_output)
    return node


def multiply(material, a, b, x, y):
    node = add_node(material, unreal.MaterialExpressionMultiply, x, y)
    connect(a, node, "A")
    connect(b, node, "B")
    return node


def custom(material, description, code, output_type, sources, x, y):
    """Nœud Custom (HLSL) ; sources = [(nom dans le code, nœud)]."""
    node = add_node(material, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("description", description)
    node.set_editor_property("output_type", output_type)
    node.set_editor_property("code", code)
    inputs = []
    for name, _ in sources:
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    node.set_editor_property("inputs", inputs)
    for name, source in sources:
        connect(source, node, name)
    return node


def begin_material(name):
    """Charge le matériau et vide son graphe, ou le crée."""
    path = f"{MATERIAL_DIR}/{name}"
    if eal.does_asset_exist(path):
        material = eal.load_asset(path)
        # delete_all_material_expressions laisse parfois des nœuds : on supprime aussi les restants un par un
        mel.delete_all_material_expressions(material)
        for expression in mel.get_material_expressions(material):
            mel.delete_material_expression(material, expression)
        unreal.log(f"[Aspiration] {path} existe déjà : graphe reconstruit sur place.")
    else:
        material = asset_tools.create_asset(name, MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    return material, path


def finish_material(material, path, what):
    mel.recompile_material(material)
    eal.save_asset(path)
    stats = mel.get_statistics(material)
    unreal.log(f"[Aspiration] {path} prêt ({what}), {stats.num_pixel_shader_instructions} instructions.")


# --- Courants : bande douce sur la largeur du ruban, stries qui glissent vers la gueule ---
# UV d'un ruban Niagara : U le long du ruban (0 = début), V sur sa largeur
STREAM_HLSL = r"""
// Profil sur la largeur : plein au centre, nul aux bords
float Across = 1.0 - abs(UV.y * 2.0 - 1.0);
float Profile = Across * Across;

// Stries le long du ruban, qui glissent (bruit 1D lissé)
float X = UV.x * Tiling - Time * Speed;
float I = floor(X);
float F = frac(X);
float H0 = frac(sin(I * 127.1) * 43758.5453);
float H1 = frac(sin((I + 1.0) * 127.1) * 43758.5453);
float Noise = lerp(H0, H1, F * F * (3.0 - 2.0 * F));
float Streak = lerp(1.0 - StreakAmount, 1.0, Noise);

// Bouts adoucis : pas de coupure nette à la queue ni à la tête
float Ends = saturate(UV.x * 6.0) * saturate((1.0 - UV.x) * 3.0);
return Profile * Streak * Ends;
"""


def build_stream():
    material, path = begin_material("M_AspirationStream")
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("used_with_niagara_ribbons", True)
    material.set_editor_property("used_with_niagara_sprites", True)

    shape = custom(material, "Aspiration stream", STREAM_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT1, [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -300)),
        ("Time", add_node(material, unreal.MaterialExpressionTime, -1100, -200)),
        ("Tiling", scalar(material, "Tiling", 6.0, -1100, -100)),            # nombre de stries le long du ruban
        ("Speed", scalar(material, "Speed", 3.0, -1100, 0)),                 # vitesse de glissement des stries
        ("StreakAmount", scalar(material, "StreakAmount", 0.7, -1100, 100)),  # 0 = ruban uni, 1 = stries marquées
    ], -600, -100)

    # Emissive = couleur de la particule (RVB) x son alpha x forme x Intensity
    particle = add_node(material, unreal.MaterialExpressionParticleColor, -600, 200)
    rgb = mask(material, particle, "rgb", -400, 200)
    alpha = mask(material, particle, "r", -400, 300, from_output="A")   # sortie A (float) du nœud Particle Color
    intensity = scalar(material, "Intensity", 6.0, -400, 400)   # 3 avant le 13/12/2026 (retour GP : pas assez visibles)
    lit = multiply(material, multiply(material, shape, alpha, -200, 0), intensity, 0, 100)
    emissive = multiply(material, rgb, lit, 200, 150)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish_material(material, path, "courants des aspirations")


# --- Distorsion : décalage de l'image (réfraction 2D) qui ondule, en disque doux ---
HAZE_HLSL = r"""
float2 P = UV * Scale;
float2 Offset = float2(
	sin(P.x * 6.2831853 + sin(P.y * 4.1 + Time * 1.3) * 2.0 + Time * Pan),
	cos(P.y * 6.2831853 + sin(P.x * 3.7 - Time * 1.1) * 2.0 - Time * Pan * 0.7));
float R = length(UV - 0.5) * 2.0;
float Disc = saturate(1.0 - R);
Disc *= Disc;
return Offset * Strength * Disc * Alpha;
"""


def build_haze():
    material, path = begin_material("M_AspirationHaze")
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("used_with_niagara_sprites", True)
    # Réfraction en décalage 2D de l'image (pas besoin d'indice ni de normale)
    refraction_mode = getattr(unreal.RefractionMode, "RM_2D_OFFSET", None)
    if refraction_mode is not None:
        material.set_editor_property("refraction_method", refraction_mode)
    else:
        unreal.log_warning("[Aspiration] Mode de réfraction « 2D Offset » introuvable : le régler à la main dans M_AspirationHaze.")

    particle = add_node(material, unreal.MaterialExpressionParticleColor, -1100, 200)
    offset = custom(material, "Aspiration haze", HAZE_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT2, [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -300)),
        ("Time", add_node(material, unreal.MaterialExpressionTime, -1100, -200)),
        ("Scale", scalar(material, "Scale", 1.5, -1100, -100)),        # taille des ondulations (plus grand = plus fines)
        ("Pan", scalar(material, "Pan", 2.5, -1100, 0)),               # vitesse des ondulations
        ("Strength", scalar(material, "Strength", 0.045, -1100, 100)),  # décalage max (part de l'écran) ; 0,015 avant le 13/12/2026 (peu visible)
        ("Alpha", mask(material, particle, "r", -900, 200, from_output="A")),   # sortie A du nœud Particle Color
    ], -600, -100)
    mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_REFRACTION)
    # Presque invisible en soi : seule la réfraction se voit
    mel.connect_material_property(scalar(material, "Opacity", 0.02, -400, 300), "", unreal.MaterialProperty.MP_OPACITY)
    finish_material(material, path, "distorsion de l'air")


# --- Traînées au sol : lignes le long de U (orientées vers la Créature par le code), qui s'effacent ---
STREAK_HLSL = r"""
// Lignes parallèles à U, largeur et longueur au hasard par ligne
float Y = UV.y * Lines;
float Id = floor(Y);
float Fy = frac(Y);
float H1 = frac(sin(Id * 91.7) * 43758.5453);
float H2 = frac(sin(Id * 37.3 + 11.0) * 24634.6345);
float Width = lerp(0.15, 0.45, H1);
float Line = 1.0 - smoothstep(Width * 0.6, Width, abs(Fy - 0.5) * 2.0);
float Start = H2 * 0.35;
float Along = smoothstep(Start, Start + 0.15, UV.x) * (1.0 - smoothstep(0.75, 1.0, UV.x));
// Bords du decal adoucis
float Edge = smoothstep(0.0, 0.12, UV.y) * smoothstep(0.0, 0.12, 1.0 - UV.y);
return Line * Along * Edge * lerp(0.5, 1.0, H2);
"""


def build_ground_streak():
    material, path = begin_material("M_AspirationGroundStreak")
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    shape = custom(material, "Ground streaks", STREAK_HLSL, unreal.CustomMaterialOutputType.CMOT_FLOAT1, [
        ("UV", add_node(material, unreal.MaterialExpressionTextureCoordinate, -1100, -300)),
        ("Lines", scalar(material, "Lines", 7.0, -1100, -200)),   # nombre de traînées sur la largeur
    ], -600, -200)
    # DecalLifetimeOpacity : 1 puis 0 pendant le fondu demandé par le code (SetFadeOut)
    lifetime = add_node(material, unreal.MaterialExpressionDecalLifetimeOpacity, -600, 100)
    opacity = multiply(material, multiply(material, shape, lifetime, -300, 0), scalar(material, "StreakOpacity", 0.55, -300, 150), -100, 50)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    # Poussière balayée : sol un peu plus sombre et froid
    mel.connect_material_property(vector(material, "StreakColor", unreal.LinearColor(0.02, 0.025, 0.035, 1.0), -300, 300), "",
                                  unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar(material, "StreakRoughness", 0.9, -300, 450), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish_material(material, path, "traînées au sol")


build_stream()
build_haze()
build_ground_streak()
