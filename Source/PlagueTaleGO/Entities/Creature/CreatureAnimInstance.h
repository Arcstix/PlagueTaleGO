// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "CreatureTypes.h"
#include "CreatureAnimInstance.generated.h"

class ACreaturePawn;

/**
 * Logique d'animation de la tête de la Créature, parent de son Animation Blueprint.
 * Lit l'état d'animation de la Créature (AnimState) et repère la fin de l'animation de détection pour la prévenir
 * (ACreaturePawn::NotifyDetectionAnimationFinished) : elle passe alors à Chase ou à Patrol dans le même tour.
 * L'Anim BP ne contient que la machine à états, avec des transitions « AnimState == X ».
 * Purement visuel : ne décide d'aucune règle.
 */
UCLASS(Transient, Blueprintable, meta = (ToolTip = "Parent class of the creature head Animation Blueprint: reads the creature's animation state."))
class PLAGUETALEGO_API UCreatureAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	// La Créature qui porte cette tête (nullptr dans l'aperçu de l'éditeur d'animation)
	UPROPERTY(BlueprintReadOnly, Category = "Creature")
	TObjectPtr<ACreaturePawn> Creature;

	// État à afficher, mis à jour à chaque image : les transitions de la machine à états le comparent
	UPROPERTY(BlueprintReadOnly, Category = "Creature")
	ECreatureAnimState AnimState = ECreatureAnimState::Patrol;

	// Nom de la machine à états dans l'AnimGraph
	UPROPERTY(EditDefaultsOnly, Category = "Creature", meta = (
		ToolTip = "Name of the state machine in the AnimGraph."))
	FName StateMachineName = TEXT("Creature");

	// Nom de l'état qui joue l'animation de détection
	UPROPERTY(EditDefaultsOnly, Category = "Creature", meta = (
		ToolTip = "Name of the state that plays the detection animation. Its end makes the creature switch to Chase or Patrol."))
	FName DetectionStateName = TEXT("Detection");

	// L'animation de détection est considérée finie quand il lui reste moins que ce temps
	UPROPERTY(EditDefaultsOnly, Category = "Creature", meta = (
		ClampMin = "0", Units = "Seconds",
		ToolTip = "The detection animation counts as finished when less than this time is left."))
	float DetectionEndTolerance = 0.05f;

private:
	// Vrai quand la machine à états est dans l'état de détection et que son animation est finie (ou absente)
	bool IsDetectionAnimationFinished();

	// Retrouve les index de la machine et de l'état à partir de leurs noms. Faux si l'un est introuvable.
	bool CacheStateIndices();

	int32 MachineIndex = INDEX_NONE;
	int32 DetectionStateIndex = INDEX_NONE;
	bool bWarnedMissingState = false;
};
