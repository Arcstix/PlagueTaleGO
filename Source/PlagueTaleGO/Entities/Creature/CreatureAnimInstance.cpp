// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAnimInstance.h"

#include "CreaturePawn.h"
#include "Animation/AnimStateMachineTypes.h"
#include "PlagueTaleGO/PlagueTaleGO.h"

void UCreatureAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	// La Créature n'est pas un APawn (ABoardPawn hérite de AActor) : TryGetPawnOwner ne la trouverait pas
	Creature = Cast<ACreaturePawn>(GetOwningActor());
}

void UCreatureAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!Creature)
	{
		Creature = Cast<ACreaturePawn>(GetOwningActor());
		if (!Creature)
		{
			return;   // aperçu dans l'éditeur d'animation : pas de Créature, on reste en Patrol
		}
	}

	AnimState = Creature->GetAnimState();

	// Fin de l'animation de détection : la Créature passe à Chase ou à Patrol selon ce qu'elle a trouvé
	if (AnimState == ECreatureAnimState::Detection && IsDetectionAnimationFinished())
	{
		Creature->NotifyDetectionAnimationFinished();
		AnimState = Creature->GetAnimState();
	}
}

bool UCreatureAnimInstance::CacheStateIndices()
{
	if (MachineIndex != INDEX_NONE && DetectionStateIndex != INDEX_NONE)
	{
		return true;
	}

	MachineIndex = GetStateMachineIndex(StateMachineName);
	const FBakedAnimationStateMachine* Machine = GetStateMachineInstanceDesc(StateMachineName);
	DetectionStateIndex = Machine ? Machine->FindStateIndex(DetectionStateName) : INDEX_NONE;

	if (MachineIndex == INDEX_NONE || DetectionStateIndex == INDEX_NONE)
	{
		if (!bWarnedMissingState)
		{
			// Sans ces noms, la Créature passera quand même à Chase / Patrol, mais seulement à son tour suivant
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[CreatureAnim] %s : machine à états \"%s\" ou état \"%s\" introuvable. Vérifie les noms dans l'Anim BP (Class Defaults)."),
				*GetNameSafe(this), *StateMachineName.ToString(), *DetectionStateName.ToString());
			bWarnedMissingState = true;
		}
		MachineIndex = INDEX_NONE;
		DetectionStateIndex = INDEX_NONE;
		return false;
	}
	return true;
}

bool UCreatureAnimInstance::IsDetectionAnimationFinished()
{
	if (!CacheStateIndices())
	{
		return false;
	}

	// La machine doit être entrée dans l'état de détection (la transition peut prendre une image)
	if (GetCurrentStateName(MachineIndex) != DetectionStateName)
	{
		return false;
	}

	// Pas encore d'animation dans l'état (Sequence Player vide) : rien à attendre
	const float Length = GetRelevantAnimLength(MachineIndex, DetectionStateIndex);
	if (Length <= UE_KINDA_SMALL_NUMBER)
	{
		return true;
	}

	return GetRelevantAnimTimeRemaining(MachineIndex, DetectionStateIndex) <= DetectionEndTolerance;
}
