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
