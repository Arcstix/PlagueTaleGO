// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureEntityType.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "CreatureEntityType"

UCreatureEntityType::UCreatureEntityType()
{
	// Un nouvel asset crée directement une Créature ; le GD choisit ensuite le Blueprint
	PawnClass = ACreaturePawn::StaticClass();
}

#if WITH_EDITOR
EDataValidationResult UCreatureEntityType::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!PawnClass || !PawnClass->IsChildOf(ACreaturePawn::StaticClass()))
	{
		Context.AddError(LOCTEXT("NotACreature", "Pawn Class must be a child of CreaturePawn (e.g. BP_WormPawn)."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE