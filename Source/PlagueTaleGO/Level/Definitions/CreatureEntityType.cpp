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

	// Inspiration (12/12/2026) : un simple liseré gris sur les bords, pas une vraie vignette (retour GP du 12/12/2026 :
	// « beaucoup moins grand radius, juste un détail, totalement gris »). Peu de grains, lents, pas de zigzag, montée lente
	// (elle prend son souffle). Valeurs par défaut d'une struct partagée avec la poursuite : réglées ici
	const FLinearColor InhaleGreyA(0.5f, 0.5f, 0.52f);
	const FLinearColor InhaleGreyB(0.33f, 0.33f, 0.35f);
	DetectionInhaleVignette.DustColorA = InhaleGreyA;
	DetectionInhaleVignette.DustColorB = InhaleGreyB;
	DetectionInhaleVignette.HazeColor = InhaleGreyB;
	DetectionInhaleVignette.Intensity = 1.f;
	DetectionInhaleVignette.GrainSize = 0.16f;
	DetectionInhaleVignette.AspirationSpeed = 0.1f;
	DetectionInhaleVignette.GrainStretch = 1.4f;
	DetectionInhaleVignette.TowardSideBoost = 0.6f;
	DetectionInhaleVignette.ZigzagShare = 0.f;
	DetectionInhaleVignette.Radius = 0.95f;
	DetectionInhaleVignette.Softness = 0.3f;
	DetectionInhaleVignette.EdgeCoverage = 0.15f;
	DetectionInhaleVignette.HazeOpacity = 0.08f;
	DetectionInhaleVignette.HazeRadius = 0.9f;
	DetectionInhaleVignette.HazeSoftness = 0.4f;
	DetectionInhaleVignette.DarkOpacity = 0.25f;
	DetectionInhaleVignette.DarkRadius = 0.85f;
	DetectionInhaleVignette.DarkSoftness = 0.5f;
	DetectionInhaleVignette.BlendInTime = 1.5f;
	DetectionInhaleVignette.BlendOutTime = 0.8f;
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