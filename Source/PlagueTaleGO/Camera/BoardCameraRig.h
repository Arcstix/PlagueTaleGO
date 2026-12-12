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

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBoardCameraEntryFinished);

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

	// Vrai tant que la caméra n'a pas atteint sa cible ou que l'animation d'entrée joue
	bool IsMoving() const { return IsActorTickEnabled(); }

	// --- Animation d'entrée du niveau (lancée par UStartState) ---

	// Élargit le champ de vision puis le ramène à sa valeur de base. Faux si l'animation est désactivée (durée ou décalage à 0) :
	// OnEntryAnimationFinished ne sera alors pas diffusé.
	bool PlayEntryAnimation();

	UFUNCTION(BlueprintPure, Category = "Camera")
	bool IsPlayingEntryAnimation() const { return bPlayingEntryAnimation; }

	// Durée du fondu depuis le noir pendant l'animation d'entrée ; < 0 : Fade Duration des Project Settings
	float GetEntryFadeDurationOverride() const { return bOverrideEntryFadeDuration ? EntryFadeDuration : -1.f; }

	UPROPERTY(BlueprintAssignable, Category = "Camera")
	FOnBoardCameraEntryFinished OnEntryAnimationFinished;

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

	// --- Animation d'entrée du niveau ---

	UPROPERTY(EditAnywhere, Category = "Camera|Entry", meta = (
		ClampMin = "-90", ClampMax = "90", Units = "Degrees",
		ToolTip = "Field of view added at the start of the level entry animation: the camera starts wider and narrows back to its own field of view. 0 = no animation."))
	float EntryFOVOffset = 20.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Entry", meta = (
		ClampMin = "0", Units = "Seconds",
		ToolTip = "Duration of the level entry animation. The player can act once it is over. 0 = no animation."))
	float EntryDuration = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Camera|Entry", meta = (
		ClampMin = "1", ToolTip = "Ease out strength of the entry animation. 1 = constant speed, higher = faster start and softer landing."))
	float EntryEaseExponent = 3.f;

	UPROPERTY(EditAnywhere, Category = "Camera|Entry", meta = (InlineEditConditionToggle))
	bool bOverrideEntryFadeDuration = false;

	UPROPERTY(EditAnywhere, Category = "Camera|Entry", meta = (
		EditCondition = "bOverrideEntryFadeDuration", ClampMin = "0", Units = "Seconds",
		ToolTip = "Fade from black played with the level entry animation. 0 = no fade. Unchecked: Fade Duration of Project Settings > Board Levels. A restart keeps the regular fade."))
	float EntryFadeDuration = 1.f;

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

private:

	// Place l'acteur sur le pivot et oriente le bras
	void ApplyPose(const FBoardCameraPose& Pose);

	// Oriente le bras sans déplacer l'acteur (utilisable dans OnConstruction)
	void ApplyArm(const FBoardCameraPose& Pose);

	bool HasReachedTarget() const;

	void TickEntryAnimation(float DeltaTime);
	float GetEntryStartFieldOfView() const;

	// Le rig ne tick que pendant un mouvement ou l'animation d'entrée
	void UpdateTickEnabled();

	float BaseFieldOfView = 90.f;
	float EntryElapsed = 0.f;
	bool bPlayingEntryAnimation = false;

	// Visibles dans le Details du rig en PIE, pour le débogage
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Camera|Debug")
	FBoardCameraPose TargetPose;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Camera|Debug")
	FBoardCameraPose CurrentPose;
};
