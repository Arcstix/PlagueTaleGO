#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CreatureAspirationFX.generated.h"

class ABoardNode;
class UBlueDustTrailComponent;
class UCreatureEntityType;
class ULightComponent;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;

/**
 * Réglages des effets « lisibilité » des aspirations (13/12/2026, demande GP) : rythme en inspirations, trace qui se
 * décolle et pâlit, gueule qui avale (éclat + lumière), air qui se trouble, traînées au sol, lumières qui faiblissent,
 * fils blancs de la pré-aspiration. Feedback seul : aucune règle ne change.
 * Rangés dans DA_Entity_Creature > Creature|Aspiration > Aspiration FX.
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FCreatureAspirationFXSettings
{
	GENERATED_BODY()

	// --- Rythme ---

	// Durée d'une inspiration (s) : la détection aspire par à-coups à ce rythme (paramètre User « PulseInterval » du
	// Niagara de détection) et la gueule s'éclaire à chacun. Même valeur que BP_PlayerPawn > Aspiration Lean Resist
	// Interval, pour que les à-coups du joueur suivent ceux de l'aspiration
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rhythm", meta = (ClampMin = "0.2", Units = "Seconds",
		ToolTip = "Length of one inhale pulse of the detection aspiration (sent to the Niagara as User.PulseInterval); the mouth flashes once per pulse. Keep it equal to BP_PlayerPawn > Aspiration Lean Resist Interval so the player's jerks follow the pulses."))
	float PulseInterval = 0.7f;

	// --- Zone ---

	// Joueur plus proche que la portée max (13/12/2026, demande GP) : sur sa ligne, l'aspiration s'arrête à lui (aucun effet
	// sur les cases plus loin, ni trace décollée, pâlie ou traînée au sol au-delà). Visuel seul : la détection est inchangée
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (
		ToolTip = "When the player is inside the detection zone, the aspiration stops at the player on their line: no effect on the cells beyond (visual only, the detection itself is unchanged)."))
	bool bStopAtPlayer = true;

	// L'effet de la case du joueur part un peu devant lui, côté Créature (cm), pour que le trait ne le traverse pas
	// (13/12/2026, demande GP). Plafonné à 90 % de la distance joueur → Créature
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0", Units = "Centimeters",
		ToolTip = "When the player is caught, the effect of the player's cell starts this far in front of them, toward the creature, so the aspiration does not go through them."))
	float PlayerStopDistance = 60.f;

	// Taille de la zone d'apparition de cet effet (1 = celle d'une case) : resserrée pour ne pas déborder sur le joueur
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0.05", ClampMax = "1",
		ToolTip = "Spawn area size of the player's cell effect (1 = a whole cell), kept small so it does not spill onto the player."))
	float PlayerCellSpread = 0.4f;

	// Détection qui trouve quelque chose (13/12/2026, demande GP) : seules les lignes (devant, droite, gauche) où se
	// trouvent le joueur ou une trace aspirent ; les autres lignes de la zone n'ont aucun effet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (
		ToolTip = "When the detection finds something, only the lines (front, right, left) holding the player or a trace are aspirated; the other lines of the zone show nothing."))
	bool bOnlyFoundDirections = true;

	// Une seule direction (13/12/2026, demande GP) : celle du joueur s'il est attrapé, sinon celle de la trace la plus
	// récente. Décoché = toutes les directions où elle a trouvé quelque chose
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (EditCondition = "bOnlyFoundDirections",
		ToolTip = "Aspirate a single direction: the player's line if they are caught, otherwise the line of the most recent trace. Unchecked = every line where something was found."))
	bool bSingleDirection = true;

	// --- Détection ratée ---

	// Détection qui ne trouve rien (13/12/2026, demande GP) : pas d'aspiration, seulement quelques grains blancs qui
	// montent du sol sur chaque case de la zone. Décoché = ancienne aspiration grise (Detection Particles Empty)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Miss", meta = (
		ToolTip = "When the detection finds nothing: no aspiration, only a few white grains rising from the ground of each cell of the zone. Unchecked = the old grey aspiration (Detection Particles Empty)."))
	bool bMissGroundParticles = true;

	// Niagara (paramètre User ParticleColor ; doit finir seul). Vide = NS_CreatureDetectionMiss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Miss", meta = (EditCondition = "bMissGroundParticles",
		ToolTip = "Niagara of the missed detection (User ParticleColor; must finish by itself). Empty = NS_CreatureDetectionMiss."))
	TObjectPtr<UNiagaraSystem> MissParticles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Miss", meta = (EditCondition = "bMissGroundParticles",
		ToolTip = "Color of the missed detection grains."))
	FLinearColor MissColor = FLinearColor(1.f, 1.f, 1.f, 1.f);

	// Grains seulement sur les cases à au plus ce nombre de cases de la Créature (13/12/2026, demande GP). 0 = toute la zone
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Miss", meta = (EditCondition = "bMissGroundParticles", ClampMin = "0",
		ToolTip = "Grains only on the cells at most this many cells away from the creature. 0 = the whole zone."))
	int32 MissRange = 2;

	// --- Trace qui se décolle ---

	// Les grains partent de la poussière bleue elle-même : effets posés le long de chaque trace aspirée
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (
		ToolTip = "When the detection finds something, extra aspiration effects start along each aspirated blue dust trace: the trace seems to peel off toward the creature."))
	bool bTracePeel = true;

	// Nombre d'effets le long d'une trace
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (EditCondition = "bTracePeel", ClampMin = "1", ClampMax = "8",
		ToolTip = "Number of aspiration effects spread along one trace."))
	int32 TracePeelEffectsPerTrace = 3;

	// Force de ces effets, en part de Detection Particles Found Strength
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (EditCondition = "bTracePeel", ClampMin = "0",
		ToolTip = "Strength of the trace effects, as a share of Detection Particles Found Strength."))
	float TracePeelStrengthScale = 1.f;

	// Taille de leur zone d'apparition (échelle du composant : 1 = comme une case)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (EditCondition = "bTracePeel", ClampMin = "0.05", ClampMax = "1",
		ToolTip = "Spawn area of the trace effects (component scale, 1 = same as a cell): small = the grains really come from the dust line."))
	float TracePeelSpread = 0.3f;

	// Quand elle trouve quelque chose : force sur les cases SANS trace ni joueur, en part de la force normale
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = "0", ClampMax = "1",
		ToolTip = "When the detection finds something: strength on cells holding neither a trace nor the player, as a share of the normal strength (the color stays the same). 1 = as before."))
	float BareCellStrengthScale = 0.3f;

	// Pâlissement des traces aspirées pendant l'aspiration (0 = rien, 1 = invisibles), puis elles reviennent
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = "0", ClampMax = "1",
		ToolTip = "How much the aspirated traces fade while the aspiration lasts (0 = not at all, 1 = invisible). They come back afterwards. Display only."))
	float TraceDimAmount = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = "0", Units = "Seconds",
		ToolTip = "Time for the aspirated traces to fade."))
	float TraceDimBlendIn = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = "0", Units = "Seconds",
		ToolTip = "Time for the traces to come back after the aspiration."))
	float TraceDimBlendOut = 1.2f;

	// --- Gueule qui avale ---

	// Éclat à la gueule à chaque inspiration (détection) et après chaque bouffée (poursuite)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (
		ToolTip = "Flash at the mouth on each inhale pulse of the detection, and a small one after each chase puff."))
	bool bMouthFlash = true;

	// Niagara de l'éclat. Vide = NS_CreatureMouthFlash (/Game/FX). Paramètres User : FlashColor, FlashScale
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash",
		ToolTip = "Niagara of the flash (one-shot). Empty = /Game/FX/NS_CreatureMouthFlash. User parameters: FlashColor (Linear Color), FlashScale (Float)."))
	TObjectPtr<UNiagaraSystem> MouthFlashParticles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash",
		ToolTip = "Color of the flash and of its light."))
	FLinearColor MouthFlashColor = FLinearColor(0.6f, 0.8f, 1.f, 1.f);

	// Moment de l'éclat dans chaque inspiration (0 = début, 1 = fin) : quand les grains arrivent
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash", ClampMin = "0", ClampMax = "1",
		ToolTip = "When the flash happens within each inhale pulse (0 = start, 1 = end): when the grains reach the mouth."))
	float MouthFlashPhase = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash", ClampMin = "0",
		ToolTip = "Size of the flash during the detection (1 = full)."))
	float DetectionFlashScale = 1.f;

	// Petit scintillement à la gueule pendant la poursuite, après chaque bouffée
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash",
		ToolTip = "Small sparkle at the mouth during the chase, after each puff."))
	bool bChaseMouthFlash = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash && bChaseMouthFlash", ClampMin = "0",
		ToolTip = "Size of the chase sparkle (1 = like the detection flash)."))
	float ChaseFlashScale = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash && bChaseMouthFlash", ClampMin = "0", Units = "Seconds",
		ToolTip = "Delay between a chase puff and its sparkle (time for the grains to arrive)."))
	float ChaseFlashDelay = 0.9f;

	// Lumière de l'éclat (lumens) à l'échelle 1, sa portée et sa durée. 0 = pas de lumière (13/12/2026, retour GP :
	// « de trop » à 2500 ; coupée par défaut)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash", ClampMin = "0",
		ToolTip = "Intensity of the flash light at scale 1, in lumens. 0 = no light (default)."))
	float MouthFlashLightIntensity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash", ClampMin = "0", Units = "Centimeters",
		ToolTip = "Range of the flash light."))
	float MouthFlashLightRadius = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mouth", meta = (EditCondition = "bMouthFlash", ClampMin = "0.05", Units = "Seconds",
		ToolTip = "Fade time of the flash light."))
	float MouthFlashLightDuration = 0.3f;

	// --- L'air ---

	// Distorsion de l'air (réfraction) devant la gueule pendant la vraie détection
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (
		ToolTip = "Heat-haze distortion in front of the mouth during a detection that finds something."))
	bool bHaze = true;

	// Niagara de la distorsion. Vide = NS_CreatureAspirationHaze (/Game/FX). Paramètre User : TargetPosition
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bHaze",
		ToolTip = "Niagara of the distortion (looping, stopped by the code). Empty = /Game/FX/NS_CreatureAspirationHaze. User parameter: TargetPosition (Position)."))
	TObjectPtr<UNiagaraSystem> HazeParticles;

	// Position : entre la gueule (0) et chaque case de la direction aspirée (1), de la case de départ jusqu'à la cible
	// touchée (joueur : point d'arrêt devant lui ; trace : sa case), jamais au-delà (dernier retour GP du 13/12/2026).
	// 13/12/2026, demande GP : la distorsion se place au début de l'aspiration (avant : 0,35 entre la gueule et le centre
	// de la zone). Ses particules restent au départ et s'affaiblissent en dégradé (dans le Niagara : attraction vers la
	// gueule quasi nulle, retour GP : « la distorsion se fait autour du ver »). 1 (avant 0,9) : exactement au départ
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bHaze", ClampMin = "0", ClampMax = "1",
		ToolTip = "Where each distortion sits, between the mouth (0) and its cell of the aspirated direction (1), from the start cell up to the target that was hit, never beyond. It stays there and fades."))
	float HazeForward = 1.f;

	// Une distorsion par case de la direction aspirée, de la case de départ jusqu'à la cible touchée, au plus ce nombre
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bHaze", ClampMin = "1", ClampMax = "6",
		ToolTip = "One distortion per cell of the aspirated direction, from the start cell up to the target that was hit (player or trace), at most this many."))
	int32 HazeMaxSources = 4;

	// Traînées au sol (decal) tracées vers elle sur chaque case de la zone, qui s'effacent
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (
		ToolTip = "Swept-dust streaks (decals) drawn toward the creature on each cell of the zone, then fading out."))
	bool bGroundStreaks = true;

	// Matériau (domaine Deferred Decal, lignes le long de U). Vide = M_AspirationGroundStreak (/Game/Materials)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bGroundStreaks",
		ToolTip = "Decal material (lines along U, uses Decal Lifetime Opacity). Empty = /Game/Materials/M_AspirationGroundStreak."))
	TObjectPtr<UMaterialInterface> GroundStreakMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bGroundStreaks", ClampMin = "1", Units = "Centimeters",
		ToolTip = "Size of the streak decal on the ground (square)."))
	float GroundStreakSize = 90.f;

	// Les lignes doivent aller vers la Créature : si elles sont en travers, mettre 90
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bGroundStreaks", Units = "Degrees",
		ToolTip = "Extra rotation of the streaks. They must point toward the creature: if they run across, set 90."))
	float GroundStreakYawOffset = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bGroundStreaks", ClampMin = "0.1", Units = "Seconds",
		ToolTip = "Total time a streak stays on the ground."))
	float GroundStreakLifeSpan = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bGroundStreaks", ClampMin = "0", Units = "Seconds",
		ToolTip = "Fade-out time at the end of the streak's life."))
	float GroundStreakFadeDuration = 1.5f;

	// Lumières (Movable / Stationary) proches des cases aspirées qui faiblissent, puis reviennent
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (
		ToolTip = "Lights (Movable or Stationary) near the aspirated cells dim while the aspiration lasts, then come back. Static lights are not affected."))
	bool bDimLights = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bDimLights", ClampMin = "0", Units = "Centimeters",
		ToolTip = "A light is dimmed if it is this close to a cell of the zone."))
	float LightDimRadius = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bDimLights", ClampMin = "0", ClampMax = "1",
		ToolTip = "Share of the light intensity removed (0 = none, 1 = off)."))
	float LightDimAmount = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bDimLights", ClampMin = "0.01", Units = "Seconds",
		ToolTip = "Time for the lights to dim."))
	float LightDimBlendIn = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bDimLights", ClampMin = "0.01", Units = "Seconds",
		ToolTip = "Time for the lights to come back."))
	float LightDimBlendOut = 1.f;

	// --- Pré-aspiration ---

	// Niagara des fils blancs du tour d'alerte. Vide = NS_CreatureInhaleThreads (/Game/FX), sinon Mini Aspiration Particles
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pre-aspiration", meta = (
		ToolTip = "Niagara of the white threads of the warning turn (pre-aspiration). Empty = /Game/FX/NS_CreatureInhaleThreads, or Mini Aspiration Particles if missing. Same contract as the detection Niagara."))
	TObjectPtr<UNiagaraSystem> InhaleParticles;

	// --- Poursuite ---

	// Petite aspiration de la poursuite = version minimale de la vraie (13/12/2026, demande GP) : même Niagara que la
	// détection (inspirations, tourbillon, gueule qui avale), avec la force, la zone et l'échelle Chase Aspiration *, sans
	// courants. Vide = Detection Particles Found
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (
		ToolTip = "Niagara of the small chase aspiration: a minimal version of the detection one (same pulses, swirl and swallowing mouth, Chase Aspiration strength and size, no streams). Empty = Detection Particles Found."))
	TObjectPtr<UNiagaraSystem> ChaseParticles;

	// Petite aspiration de la poursuite (13/12/2026, demande GP) : une seule direction, le chemin vers le joueur. Elle part
	// des ce nombre de prochaines cases de ce chemin, et s'arrête devant le joueur s'il est l'une d'elles (Player Stop
	// Distance, Player Cell Spread). Avant : devant, droite et gauche, Chase Aspiration Range cases
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (ClampMin = "1", ClampMax = "6",
		ToolTip = "The small chase aspiration only follows the path toward the player: it starts from this many next cells of that path, and stops in front of the player if they are one of them."))
	int32 ChaseRange = 2;

	// Temps entre deux bouffées de la poursuite (s). Plus court que Chase Aspiration Interval (2 s), qui reste celui de
	// la mini-aspiration blanche du tour d'alerte. 0,7 = rythme des à-coups du joueur (Aspiration Lean Resist Interval).
	// 13/12/2026 : 0,4 avec des salves de 2 s qui se chevauchaient (flux continu, plus d'à-coups : retour GP)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (ClampMin = "0.1", Units = "Seconds",
		ToolTip = "Time between two chase aspiration puffs. Shorter than Chase Aspiration Interval, which still drives the white pre-aspiration."))
	float ChaseInterval = 0.7f;

	// Durée d'une bouffée (s) : une seule inspiration (le Niagara reçoit PulseInterval = cette durée), puis l'effet cesse
	// d'émettre. Plus court que Chase Interval : à-coups nets
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (ClampMin = "0.1", Units = "Seconds",
		ToolTip = "Length of one chase puff: a single inhale, then the effect stops emitting. Keep it shorter than Chase Interval for clear jerks."))
	float ChasePuffDuration = 0.4f;

	// Effets par case pendant la poursuite (Chase Aspiration Effects Per Cell reste celui du tour d'alerte)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (ClampMin = "1", ClampMax = "4",
		ToolTip = "Effects per cell during the chase (Chase Aspiration Effects Per Cell still drives the white pre-aspiration)."))
	int32 ChaseEffectsPerCell = 1;

	// --- Poussière autour de la tête ---

	// Quelques grains de poussière bleue qui flottent et tournent doucement autour de la tête (13/12/2026, demande GP)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (
		ToolTip = "A few blue dust grains floating and slowly swirling around the creature's head while it is active."))
	bool bHeadDust = true;

	// Seulement pendant la poursuite (la poussière qu'elle a avalée). Décoché = tant qu'elle est active
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (EditCondition = "bHeadDust",
		ToolTip = "Show the head dust only during the chase. Unchecked = whenever the creature is active."))
	bool bHeadDustOnlyInChase = false;

	// Niagara (contrat de NS_PlayerMarked : SparkleRate, SparkleColor, BodySize ; espace local). Vide = NS_CreatureHeadDust
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (EditCondition = "bHeadDust",
		ToolTip = "Head dust Niagara (User SparkleRate, SparkleColor, BodySize; local space). Empty = NS_CreatureHeadDust."))
	TObjectPtr<UNiagaraSystem> HeadDustParticles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (EditCondition = "bHeadDust",
		ToolTip = "Color of the head dust grains (HDR: above 1 = glow)."))
	FLinearColor HeadDustColor = FLinearColor(0.15f, 0.6f, 2.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (EditCondition = "bHeadDust", ClampMin = "0",
		ToolTip = "Grains spawned per second around the head."))
	float HeadDustRate = 20.f;

	// Taille de la zone des grains par rapport à la boîte de la tête (0,7 : plus près du mesh, retour GP du 13/12/2026 ; avant 1,4)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Head Dust", meta = (EditCondition = "bHeadDust", ClampMin = "0.1",
		ToolTip = "Size of the grain area relative to the head's bounding box."))
	float HeadDustBoxScale = 0.7f;
};

/**
 * Effets de lisibilité des aspirations de la Créature (13/12/2026, demande GP), autour des particules d'aspiration
 * qui restent dans ACreaturePawn : éclat de la gueule (Niagara + lumière), distorsion de l'air, traînées au sol,
 * lumières qui faiblissent, traces de poussière bleue qui pâlissent. Purement visuel : ne décide d'aucune règle.
 * Créé dans le constructeur de ACreaturePawn ; réglages : FCreatureAspirationFXSettings (DA_Entity_Creature).
 * ACreaturePawn l'appelle : StartDetectionFX (détection qui trouve quelque chose), StopDetectionFX (fin de
 * l'aspiration : UpdateDustShake), ScheduleChaseFlash (bouffée de la poursuite).
 */
UCLASS(ClassGroup = (Board))
class PLAGUETALEGO_API UCreatureAspirationFXComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCreatureAspirationFXComponent();

	// Détection qui trouve le joueur ou une trace : Zone = cases aspirées, AspiratedTraces = cases dont la trace est
	// aspirée, Mouth = point visé par les particules. Rappeler pendant une aspiration relance les effets
	// Sources = cases de départ de l'aspiration (première case de chaque direction aspirée, côté Créature), pour la distorsion
	void StartDetectionFX(const TArray<ABoardNode*>& Zone, const TArray<ABoardNode*>& AspiratedTraces, const FVector& Mouth,
		const TArray<FVector>& Sources);

	// Fin de l'aspiration (ou mort, fin du tour du joueur) : tout s'arrête ou revient en douceur. Sans effet si rien ne tourne
	void StopDetectionFX();

	// Poussière autour de la tête : bActive = la Créature est active, bChasing = elle poursuit. Rappelée à chaque
	// changement (sans effet si rien ne change)
	void UpdateHeadDust(bool bActive, bool bChasing);

	// Petit scintillement à la gueule après ChaseFlashDelay (bouffée de la poursuite)
	void ScheduleChaseFlash();

	// Éclat à la gueule tout de suite (Scale 1 = éclat de la détection)
	void PlayMouthFlash(float Scale);

	// Effet dont le paramètre Position TargetParameter suit la gueule à chaque image (petite aspiration de la poursuite),
	// jusqu'à sa fin
	void FollowMouth(UNiagaraComponent* Effect, FName TargetParameter);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	// Réglages du type de la Créature propriétaire (nullptr si absent)
	const FCreatureAspirationFXSettings* GetSettings() const;
	const UCreatureEntityType* GetCreatureType() const;

	// Gueule : position de la Créature + Detection Particles Target Height
	FVector GetMouthLocation() const;

	// Poussière bleue du joueur (pour le pâlissement)
	UBlueDustTrailComponent* GetPlayerTrail() const;

	void HandleDetectionFlashTimer();
	void HandleChaseFlashTimer();

	void SpawnGroundStreaks(const FCreatureAspirationFXSettings& Settings, const TArray<ABoardNode*>& Zone, const FVector& Mouth);

	// Lumières : relevé de celles proches de la zone (intensité de base gardée), puis glissement vers la cible
	void StartLightDim(const FCreatureAspirationFXSettings& Settings, const TArray<ABoardNode*>& Zone);
	void ApplyLightDim();
	void RestoreLightsNow();

	// Garde le Tick tant qu'une lumière (éclat ou lumières du niveau) est en transition
	void RefreshTick();

	FTimerHandle DetectionFlashTimer;
	FTimerHandle ChaseFlashTimer;
	bool bDetectionFXActive = false;

	TArray<TWeakObjectPtr<UNiagaraComponent>> Hazes;

	// Effets qui visent la gueule où qu'elle soit (FollowMouth)
	struct FFollowedEffect
	{
		TWeakObjectPtr<UNiagaraComponent> Effect;
		FName TargetParameter;
	};
	TArray<FFollowedEffect> FollowedEffects;

	// Poussière autour de la tête, créée la première fois qu'elle doit s'afficher, attachée à la tête
	TWeakObjectPtr<UNiagaraComponent> HeadDust;

	// Lumière de l'éclat, créée au premier éclat. FlashLightElapsed < 0 = éteinte
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> FlashLight;
	float FlashLightElapsed = -1.f;
	float FlashLightPeak = 0.f;
	float FlashLightDuration = 0.3f;

	// Lumières du niveau en cours de baisse : intensité d'origine remise exactement à la fin
	struct FDimmedLight
	{
		TWeakObjectPtr<ULightComponent> Light;
		float BaseIntensity = 0.f;
	};
	TArray<FDimmedLight> DimmedLights;
	float LightDimCurrent = 0.f;   // 0 = intensité d'origine, 1 = baisse complète (LightDimAmount)
	float LightDimTarget = 0.f;
	float LightDimAmount = 0.f;
	float LightDimBlendIn = 0.3f;
	float LightDimBlendOut = 1.f;
};
