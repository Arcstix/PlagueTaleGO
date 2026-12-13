// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlagueTaleGO/Camera/BoardCameraTypes.h"
#include "BoardCameraRig.generated.h"

class USceneComponent;
class USpringArmComponent;
class UCameraComponent;
class UBoardCameraBehavior;
class ABoardNode;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * Caméra du plateau : un bras et une caméra au bout.
 * Le rig garde une pose cible et une pose actuelle ; l'actuelle rejoint la cible à chaque image.
 * Il ne décide jamais de la cible lui-même : ce sera le rôle du comportement (tâche 23).
 */
UCLASS()
class PLAGUETALEGO_API ABoardCameraRig : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ABoardCameraRig();
	virtual void Tick(float DeltaTime) override;

	// Nouvelle cible : la caméra la rejoint en douceur, ou immédiatement si bInstant
	void SetTargetPose(const FBoardCameraPose& NewTarget, bool bInstant = false);

	const FBoardCameraPose& GetTargetPose() const { return TargetPose; }
	const FBoardCameraPose& GetCurrentPose() const { return CurrentPose; }

	// Vrai tant que la caméra n'a pas atteint sa cible (une secousse en cours ne compte pas)
	bool IsMoving() const { return bPoseMoving; }

	// Effet maintenu (tremblement + zoom) par-dessus la pose, sans la changer, demandé par Source
	// (ex. une Créature pendant sa poursuite). Il dure tant qu'au moins une source le demande ;
	// la dernière demande donne les réglages. Une source détruite ne compte plus (pointeur faible)
	void StartImpact(UObject* Source, const FBoardCameraImpact& Impact);

	// Source ne demande plus l'effet : s'il ne reste personne, retour à la normale en BlendOutTime
	void StopImpact(UObject* Source);

	// Effet ponctuel (gros tremblement + petit zoom tourné vers FocusLocation), joué une fois par-dessus la pose
	// et par-dessus l'effet maintenu. Un nouvel appel remplace l'effet ponctuel en cours
	void PlayPulse(const FBoardCameraPulse& Pulse, const FVector& FocusLocation);

	// Vignette de poussière (post-process) demandée par Source, ex. pendant une poursuite.
	// Même principe que StartImpact : elle dure tant qu'au moins une source la demande, la dernière demande donne les réglages.
	// FlowFrom / FlowTo : les grains filent à l'écran de FlowFrom vers FlowTo (positions relues à chaque image, ex. le
	// joueur et la Créature qui aspire sa poussière). Sans eux : les grains restent sur place (zigzag compris)
	void StartVignette(UObject* Source, const FBoardCameraVignette& Vignette, AActor* FlowFrom = nullptr, AActor* FlowTo = nullptr);

	// Source ne la demande plus : s'il ne reste personne, elle s'efface en BlendOutTime
	void StopVignette(UObject* Source);

	// Vague de poussière ponctuelle (souffle de la Créature) : des grains traversent tout l'écran de FlowFrom vers FlowTo
	// pendant Wave.Duration, puis retombent. Se joue par-dessus la vignette (ou seule). Un nouvel appel remplace la vague en cours
	void PlayVignetteWave(const FBoardCameraVignetteWave& Wave, AActor* FlowFrom, AActor* FlowTo);

	// Pose de cadrage : pivot = position du rig, angle et distance de départ.
	// Les comportements gardent le pivot et appliquent leur propre point de vue.
	FBoardCameraPose GetFramingPose() const;

	// --- Entrées, transmises au comportement (appelées par le controller) ---
	void HandleViewStep(int32 Step);
	void HandleDragStart();
	void HandleDrag(const FVector2D& MouseDelta);
	void HandleDragEnd();
	void HandlePlayerArrived(ABoardNode* Node);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	// Fonctionnement de la caméra : choisi dans la liste déroulante, ses réglages s'affichent dessous
	UPROPERTY(EditAnywhere, Instanced, Category = "Camera|Behavior", meta = (
		ToolTip = "How the camera reacts to the player's inputs. Pick a behavior, its settings appear below. Empty = start pose, no input handled."))
	TObjectPtr<UBoardCameraBehavior> Behavior;
	
	// --- Pose de départ (le pivot est la position de l'acteur) ---
	// Remplacée plus tard par le comportement (tâche 23) et le cadrage automatique (tâche 24)

	UPROPERTY(EditAnywhere, Category = "Camera|Start", meta = (
		ClampMin = "-89.9", ClampMax = "89.9", Units = "Degrees",
		ToolTip = "Vertical angle used when no behavior is set. The pivot is the actor location."))
	float StartPitch = -45.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Start", meta = (
		Units = "Degrees", ToolTip = "Horizontal angle at start if no behavior set."))
	float StartYaw = 0.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Start", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Distance between the pivot and the camera at start."))
	float StartArmLength = 1500.f;

	// --- Lissage (vitesses d'interpolation, 0 = instantané) ---

	UPROPERTY(EditAnywhere, Category = "Camera|Smoothing", meta = (
		ClampMin = "0", ToolTip = "How fast the pivot reaches its target. 0 = instant."))
	float PivotSpeed = 6.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Smoothing", meta = (
		ClampMin = "0", ToolTip = "How fast the rotation reaches its target. 0 = instant."))
	float RotationSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Smoothing", meta = (
		ClampMin = "0", ToolTip = "How fast the arm length reaches its target. 0 = instant."))
	float ArmLengthSpeed = 6.f;

	// Matériau post-process de la vignette. Vide = M_PP_DustVignette (créé par Scripts/Python/create_dust_vignette_material.py)
	UPROPERTY(EditAnywhere, Category = "Camera|Effects", meta = (
		ToolTip = "Post-process material of the dust vignette. Empty = M_PP_DustVignette (generated by Scripts/Python/create_dust_vignette_material.py). Parameters: DustColorA, DustColorB, VignetteAmount, GrainDensity, GrainSize, GrainStretch, VignetteRadius, VignetteSoftness, EdgeCoverage, TowardSideBoost, ZigzagShare, ZigzagAmplitude, ZigzagRate, HazeColor, HazeOpacity, HazeRadius, HazeSoftness, DarkOpacity, DarkRadius, DarkSoftness, FlowOffset, FlowDirection, FlowDistance; wave: WaveAmount, WaveColorA, WaveColorB, WaveDirection, WaveDistance, WaveDensity, WaveSize, WaveStretch, WaveCoverage, WaveCenterCoverage, WaveSpeedSpread, WaveDark."))
	TObjectPtr<UMaterialInterface> VignetteMaterial;

private:

	// Place l'acteur sur le pivot et oriente le bras
	void ApplyPose(const FBoardCameraPose& Pose);

	// Oriente le bras sans déplacer l'acteur (utilisable dans OnConstruction)
	void ApplyArm(const FBoardCameraPose& Pose);

	bool HasReachedTarget() const;

	// Avance l'effet maintenu ; ajoute sa part (décalage relatif, zoom) à OutOffset / OutZoom
	void UpdateImpact(float DeltaTime, FVector& OutOffset, float& OutZoom);

	// Avance l'effet ponctuel ; ajoute sa part, et renvoie son poids de rotation vers la cible (0 = aucune)
	float UpdatePulse(float DeltaTime, FVector& OutOffset, float& OutZoom);

	// Applique à la caméra le total des effets (position, FOV, rotation vers la cible du coup)
	void ApplyCameraEffects(const FVector& Offset, float Zoom, float FocusWeight);

	// Tick utile tant que la pose bouge ou qu'un effet joue
	void RefreshTickEnabled();

	// Avance la vignette (fondu) et l'envoie au matériau
	void UpdateVignette(float DeltaTime);

	// Crée la copie dynamique du matériau de la vignette si besoin. Faux s'il n'y a pas de matériau
	bool EnsureVignetteMID();

	// Ajoute / enlève le matériau du post-process de la caméra : présent tant que la vignette ou la vague joue
	void RefreshVignetteBlendable();
	bool bVignetteBlendableOn = false;

	// Direction From → To vue par la caméra (écran : x vers la droite, y vers le bas, longueur 1 ; nulle si inconnue)
	FVector2D ComputeScreenFlow(const AActor* From, const AActor* To) const;

	// Obscurité appliquée (glisse vers ActiveVignette.DarkOpacity : pas de saut quand les réglages changent)
	float CurrentVignetteDark = 0.f;
	static constexpr float DarkBlendSpeed = 2.f;

	// --- Vague ponctuelle (PlayVignetteWave) ---
	void UpdateVignetteWave(float DeltaTime);
	bool bWaveActive = false;
	FBoardCameraVignetteWave ActiveWave;
	float WaveTime = 0.f;
	TWeakObjectPtr<AActor> WaveFlowFrom;
	TWeakObjectPtr<AActor> WaveFlowTo;
	// Direction de la vague (gardée si les acteurs disparaissent) et avancée cumulée des grains (hauteurs d'écran)
	FVector2D WaveDirection = FVector2D(1.f, 0.f);
	float WaveDistance = 0.f;

	// Vignette : sources qui la demandent, réglages, poids (0 = rien, 1 = complète), copie dynamique du matériau
	TArray<TWeakObjectPtr<UObject>> VignetteSources;
	bool bVignetteActive = false;
	FBoardCameraVignette ActiveVignette;
	float VignetteWeight = 0.f;

	// Direction de l'aspiration à l'écran : de FlowFrom vers FlowTo (projetés à chaque image)
	void UpdateVignetteFlow(float DeltaTime);
	TWeakObjectPtr<AActor> VignetteFlowFrom;
	TWeakObjectPtr<AActor> VignetteFlowTo;
	// Direction lissée (écran : x vers la droite, y vers le bas, longueur 1 ; nulle tant qu'aucune direction n'est connue)
	FVector2D VignetteFlowDirection = FVector2D::ZeroVector;
	// Décalage cumulé des grains (hauteurs d'écran). Cumulé ici plutôt que Time × direction dans le matériau :
	// quand la direction tourne, les grains changent de cap sans que toute l'image saute
	FVector2D VignetteFlowOffset = FVector2D::ZeroVector;
	// Distance parcourue le long de la direction (hauteurs d'écran) : fait avancer les grains qui zigzaguent
	float VignetteFlowDistance = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VignetteMID;

	// Effet ponctuel en cours
	bool bPulseActive = false;
	FBoardCameraPulse ActivePulse;
	FVector PulseFocus = FVector::ZeroVector;
	float PulseTime = 0.f;
	float PulseSeed = 0.f;

	// Rotation relative de la caméra hors effet (lue au BeginPlay)
	FRotator BaseCameraRotation = FRotator::ZeroRotator;

	bool bPoseMoving = false;

	// Effet caméra : sources qui le demandent, réglages, poids actuel (0 = rien, 1 = complet)
	TArray<TWeakObjectPtr<UObject>> ImpactSources;
	bool bImpactActive = false;
	FBoardCameraImpact ActiveImpact;
	float ImpactWeight = 0.f;
	float ImpactDelayLeft = 0.f;
	float ImpactTime = 0.f;
	float ImpactSeed = 0.f;

	// Zoom et amplitude appliqués : glissent vers ActiveImpact quand ses réglages changent en cours d'effet
	float CurrentImpactZoom = 0.f;
	float CurrentImpactShake = 0.f;
	static constexpr float ImpactSettingsBlendSpeed = 3.f;

	// FOV et position relative de la caméra hors secousse (lus au BeginPlay)
	float BaseFieldOfView = 90.f;
	FVector BaseCameraLocation = FVector::ZeroVector;

	// Visibles dans le Details du rig en PIE, pour le débogage
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Camera|Debug")
	FBoardCameraPose TargetPose;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Camera|Debug")
	FBoardCameraPose CurrentPose;
};
