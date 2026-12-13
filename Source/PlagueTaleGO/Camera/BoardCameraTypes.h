// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BoardCameraTypes.generated.h"

/**
 * Pose complète de la caméra du plateau.
 * C'est tout ce qu'un comportement peut demander au rig : le rig se charge de l'atteindre en douceur.
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FBoardCameraPose
{
	GENERATED_BODY()

	// Point autour duquel la caméra tourne, et qu'elle regarde
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "World point the camera turns around and looks at."))
	FVector Pivot = FVector::ZeroVector;

	// Angle vertical : -90 = face au sol, 0 = parallèle au sol
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "-89.9", ClampMax = "-10", Units = "Degrees",
		ToolTip = "Vertical angle. -90 looks straight down, 0 is parallel to the ground."))
	float Pitch = -45.f;

	// Angle horizontal autour du pivot, non borné (370 = 10)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		Units = "Degrees",
		ToolTip = "Horizontal angle around the pivot. Not limited: 370 is the same as 10."))
	float Yaw = 0.f;

	// Distance entre le pivot et la caméra
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Centimeters",
		ToolTip = "Distance between the pivot and the camera."))
	float ArmLength = 1500.f;

	FRotator GetRotation() const { return FRotator(Pitch, Yaw, 0.f); }
};

/**
 * Effet caméra maintenu : léger tremblement + zoom, joués PAR-DESSUS la pose (ABoardCameraRig::StartImpact / StopImpact).
 * Il monte en BlendInTime, reste tant qu'il est demandé, puis revient à zéro en BlendOutTime.
 * La pose (donc le comportement) n'est pas modifiée : seuls le décalage de la caméra et son FOV bougent.
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FBoardCameraImpact
{
	GENERATED_BODY()

	// Attente avant le début de l'effet
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Wait before the effect starts."))
	float Delay = 0.f;

	// Montée : temps pour arriver au zoom et au tremblement complets (court = effet « coup »)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to reach the full zoom and shake. Short = punchy."))
	float BlendInTime = 0.25f;

	// Retour : temps pour revenir à la normale quand l'effet n'est plus demandé
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to go back to normal once the effect is no longer requested."))
	float BlendOutTime = 0.6f;

	// Amplitude du tremblement (décalage de la caméra, cm), gardée tant que l'effet dure
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Shake amplitude (camera offset), kept while the effect lasts. 0 = no shake."))
	float ShakeAmplitude = 3.f;

	// Vitesse du tremblement (oscillations par seconde)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.1", ToolTip = "Shake speed, in oscillations per second."))
	float ShakeFrequency = 10.f;

	// Zoom : degrés de champ de vision retirés (positif = rapprochement), gardés tant que l'effet dure
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		Units = "Degrees", ToolTip = "Zoom: field of view removed while the effect lasts (positive = zoom in). 0 = no zoom."))
	float ZoomFOV = 4.f;
};

/**
 * Effet caméra ponctuel (« coup ») : gros tremblement + petit zoom tourné vers un point, joué une fois par-dessus la pose
 * (ABoardCameraRig::PlayPulse). Monte en RiseTime, puis s'éteint jusqu'à Duration. S'ajoute à un effet maintenu en cours.
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FBoardCameraPulse
{
	GENERATED_BODY()

	// Durée totale de l'effet
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.05", Units = "Seconds", ToolTip = "Total duration of the pulse."))
	float Duration = 0.9f;

	// Montée : temps pour arriver au maximum (court = coup sec)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to reach the peak. Short = punchy."))
	float RiseTime = 0.06f;

	// Amplitude du tremblement au maximum (cm), décroît ensuite jusqu'à 0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Shake amplitude at the peak, fading to 0. 0 = no shake."))
	float ShakeAmplitude = 10.f;

	// Vitesse du tremblement (oscillations par seconde)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.1", ToolTip = "Shake speed, in oscillations per second."))
	float ShakeFrequency = 22.f;

	// Zoom au maximum : degrés de champ de vision retirés
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		Units = "Degrees", ToolTip = "Zoom at the peak: field of view removed (positive = zoom in). 0 = no zoom."))
	float ZoomFOV = 3.f;

	// Le zoom et la rotation vers la cible ont leur propre rythme, plus lent que le tremblement (demande GP, 11/12/2026) :
	// montée en ZoomRiseTime, retour à la normale à ZoomDuration
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time for the zoom and the turn toward the target to reach their peak. Higher = slower zoom."))
	float ZoomRiseTime = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.05", Units = "Seconds", ToolTip = "Total duration of the zoom and the turn toward the target (the shake uses Duration)."))
	float ZoomDuration = 2.2f;

	// Part du chemin vers la cible dont la caméra tourne (0 = ne tourne pas, 1 = la cible au centre de l'écran)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "How much the camera turns toward the target at the peak: 0 = not at all, 1 = target centered."))
	float FocusStrength = 0.3f;

	// Rotation maximale vers la cible (évite un grand coup de caméra si la cible est au bord de l'écran)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Degrees", ToolTip = "Maximum turn toward the target."))
	float MaxFocusAngle = 6.f;
};

/**
 * Vignette de poussière sur les bords de l'écran, maintenue tant qu'une source la demande
 * (ex. pendant la poursuite de la Créature). Appliquée par ABoardCameraRig en post-process : des grains très petits,
 * bleus et gris comme la trace du joueur, de plus en plus nombreux vers les bords, aucun au centre.
 * Les grains filent à l'écran dans la direction FlowFrom → FlowTo donnée à StartVignette (ex. joueur → Créature :
 * la poussière du joueur aspirée par la Créature), et une partie d'entre eux part en zigzag saccadé.
 */
USTRUCT(BlueprintType)
struct FBoardCameraVignette
{
	GENERATED_BODY()

	// Les deux couleurs des grains, mélangées au hasard (bleu de la poussière du joueur, gris)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "First dust color (blue, like the player's trail). Grains pick this one or the second at random."))
	FLinearColor DustColorA = FLinearColor(0.15f, 0.5f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "Second dust color (grey)."))
	FLinearColor DustColorB = FLinearColor(0.55f, 0.57f, 0.6f);

	// Opacité des grains (0 = invisibles, 1 = couleur pleine)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the grains (0 = invisible, 1 = solid color)."))
	float Intensity = 0.85f;

	// Finesse de la grille de grains (à peu près le nombre de cellules sur la hauteur de l'écran, au bord) :
	// plus grand = grains plus petits et plus nombreux. 115 (avant 140) : grains un peu plus gros (demande GP, 11/12/2026)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "10", ClampMax = "600", ToolTip = "Fineness of the grain grid (about the number of cells over the screen height, at the edge): higher = smaller, more numerous grains."))
	float GrainDensity = 115.f;

	// Taille d'un grain dans sa cellule (0,5 = la moitié de la cellule)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.02", ClampMax = "0.5", ToolTip = "Size of a grain inside its cell (0.5 = half of the cell)."))
	float GrainSize = 0.2f;

	// Vitesse des grains dans la direction de l'aspiration (FlowFrom → FlowTo à l'écran), en hauteurs d'écran par
	// seconde (0 = immobiles). Depuis le 12/12/2026 (avant : doublements de distance par seconde, vers l'extérieur)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "2", ToolTip = "Speed of the grains in the suction direction (from FlowFrom toward FlowTo on screen), in screen heights per second. 0 = still."))
	float AspirationSpeed = 0.3f;

	// Étirement des grains dans le sens du mouvement (1 = ronds) : aide à lire la direction.
	// 2,5 au plus : au-delà, les grains sont coupés par le bord de leur cellule
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "1", ClampMax = "2.5", ToolTip = "Stretch of the grains along their motion (1 = round). Helps reading the direction."))
	float GrainStretch = 1.8f;

	// Plus de grains sur le bord vers lequel la poussière part (0 = autant partout, 1 = presque rien du côté opposé)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "More grains on the screen edge the dust is heading to (0 = same everywhere, 1 = almost none on the opposite edge)."))
	float TowardSideBoost = 0.5f;

	// Vitesse à laquelle la direction suit le déplacement relatif joueur / Créature (plus grand = plus vif)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.1", ClampMax = "20", ToolTip = "How fast the suction direction follows the player / Creature positions (higher = snappier)."))
	float DirectionBlendSpeed = 3.f;

	// Part des grains qui zigzaguent (couche à part, plus rapide), tout au bord. 0 = aucun
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Share of zigzagging grains (separate, faster layer), at the very edge. 0 = none."))
	float ZigzagShare = 0.35f;

	// Écart du zigzag de part et d'autre du trajet, en tailles de cellule de grain (4 au plus)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "4", ToolTip = "Zigzag width on each side of the path, in grain cells (4 max)."))
	float ZigzagAmplitude = 3.f;

	// Changements de sens du zigzag par seconde (plus grand = plus brusque, plus nerveux)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "30", ToolTip = "Zigzag turns per second (higher = more abrupt, more nervous)."))
	float ZigzagRate = 7.f;

	// Distance au centre où les grains commencent (0 = centre, 1 = milieu des bords) : rien en dessous
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1.5", ToolTip = "Distance from the center where the grains start (0 = center, 1 = middle of the screen edges). No grain closer to the center."))
	float Radius = 0.75f;

	// Largeur du dégradé : plus grand = les grains se raréfient plus progressivement vers le centre
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.01", ClampMax = "2", ToolTip = "Width of the gradient: higher = grains thin out more gradually toward the center."))
	float Softness = 0.5f;

	// Part des cellules qui ont un grain tout au bord (1 = toutes)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Share of the cells holding a grain at the very edge (1 = all of them)."))
	float EdgeCoverage = 0.2f;   // 0,6 avant le 12/12/2026 : trois fois moins de grains (demande GP)

	// --- Voile sous les grains (12/12/2026, demande GP) : léger dégradé bleu sur les bords, à peine visible ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "Color of the soft haze drawn under the grains, on the screen edges."))
	FLinearColor HazeColor = FLinearColor(0.08f, 0.3f, 1.f);

	// Opacité du voile tout au bord (0 = pas de voile). Faible : il doit rester discret
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the haze at the very edge (0 = no haze). Keep it low: it must stay subtle."))
	float HazeOpacity = 0.15f;

	// Distance au centre où le voile commence (même échelle que Radius) : plus petit que Radius, il déborde sous les grains
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1.5", ToolTip = "Distance from the center where the haze starts (same scale as Radius)."))
	float HazeRadius = 0.6f;

	// Largeur du dégradé du voile (plus grand = plus progressif)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.01", ClampMax = "2", ToolTip = "Width of the haze gradient: higher = softer."))
	float HazeSoftness = 0.8f;

	// --- Obscurité sous le voile (12/12/2026, demande GP : souffle de la Créature) : les bords foncent vers le noir,
	// un peu plus du côté de l'aspiration. 0 = aucune (valeur de la poursuite). Un changement de réglage en cours de
	// vignette glisse en douceur (le rig ne fait pas sauter l'obscurité) ---

	// Opacité du noir tout au bord (0 = pas d'obscurité)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the darkness at the very edge (0 = none). The screen edges darken toward black, a bit more on the suction side."))
	float DarkOpacity = 0.f;

	// Distance au centre où l'obscurité commence (même échelle que Radius)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1.5", ToolTip = "Distance from the center where the darkness starts (same scale as Radius)."))
	float DarkRadius = 0.5f;

	// Largeur du dégradé de l'obscurité (plus grand = plus progressif)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.01", ClampMax = "2", ToolTip = "Width of the darkness gradient: higher = softer."))
	float DarkSoftness = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to fade in."))
	float BlendInTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to fade out once no one asks for it anymore."))
	float BlendOutTime = 1.f;
};

/**
 * Vague de poussière ponctuelle (ABoardCameraRig::PlayVignetteWave) : le « souffle » de la Créature, inspiré de
 * A Plague Tale: Resonance (12/12/2026, demande GP). Pendant Duration, des grains filent sur les BORDS de l'écran
 * (à partir de EdgeRadius, rien au centre depuis le retour GP du 12/12/2026 : « ne doit pas prendre tout l'écran »)
 * dans la direction FlowFrom → FlowTo, de plus en plus vite, et les bords foncent ; puis tout retombe.
 * Même matériau que la vignette (M_PP_DustVignette, couche « vague ») : se joue avec ou sans vignette en cours.
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FBoardCameraVignetteWave
{
	GENERATED_BODY()

	// Les deux couleurs des grains, mélangées au hasard
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "First grain color. Grains pick this one or the second at random."))
	FLinearColor ColorA = FLinearColor(0.15f, 0.5f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ToolTip = "Second grain color."))
	FLinearColor ColorB = FLinearColor(0.55f, 0.57f, 0.6f);

	// Opacité des grains au plus fort de la vague
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the grains at the peak of the wave."))
	float Opacity = 0.45f;

	// Durée totale de la vague
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.1", Units = "Seconds", ToolTip = "Total duration of the wave."))
	float Duration = 2.6f;

	// Montée : temps pour arriver au plus fort (ensuite la vague retombe jusqu'à Duration)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to reach the peak. The wave then fades until Duration."))
	float RiseTime = 0.4f;

	// Vitesse des grains au plus fort, en hauteurs d'écran par seconde. Elle suit la force de la vague : lents au début,
	// happés au plus fort
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "5", ToolTip = "Grain speed at the peak, in screen heights per second. It follows the wave strength: slow at first, sucked in at the peak."))
	float Speed = 1.4f;

	// Écart de vitesse entre les voies de grains (0 = tous à la même vitesse, 1 = de 1x à 2x) : donne de la profondeur
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Speed spread between grain lanes (0 = all at the same speed, 1 = from 1x to 2x). Gives depth."))
	float SpeedSpread = 0.8f;

	// Finesse de la grille de grains (plus grand = plus petits, plus nombreux)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "10", ClampMax = "600", ToolTip = "Fineness of the grain grid: higher = smaller, more numerous grains."))
	float GrainDensity = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.02", ClampMax = "0.5", ToolTip = "Size of a grain inside its cell (0.5 = half of the cell)."))
	float GrainSize = 0.18f;

	// Étirement dans le sens du mouvement (traits plutôt que points, comme dans la référence)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "1", ClampMax = "2.5", ToolTip = "Stretch of the grains along their motion (1 = round)."))
	float GrainStretch = 2.5f;

	// Part des cellules qui ont un grain au bord de l'écran (1 = toutes)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Share of the cells holding a grain at the screen edge (1 = all of them)."))
	float Coverage = 0.2f;

	// Part de Coverage gardée au centre de l'écran (0 = rien au centre, 1 = autant qu'au bord). Moins au centre :
	// le plateau reste lisible
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Share of Coverage kept at the screen center (0 = nothing at the center, 1 = as much as at the edge). Lower keeps the board readable."))
	float CenterCoverage = 0.f;

	// Distance au centre où les grains commencent (0 = centre, 1 = bord de l'écran, coins vers 1,4), puis largeur du
	// fondu jusqu'à la pleine densité. Garde la vague sur les bords, comme la vignette
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1.4", ToolTip = "Distance from the screen center where the grains start (0 = center, 1 = screen edge, corners about 1.4). Keeps the wave on the edges."))
	float EdgeRadius = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0.05", ClampMax = "1", ToolTip = "Width of the fade from Edge Radius to full grain density."))
	float EdgeSoftness = 0.4f;

	// Obscurité des bords au plus fort de la vague (0 = aucune)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Darkness of the screen edges at the peak of the wave (0 = none)."))
	float DarkOpacity = 0.2f;
};
