// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Level/Validation/BoardValidationRule.h"
#include "CreaturePathRule.generated.h"

class UCreaturePlacementSettings;

/**
 * Trajet de chaque Créature (réglages UCreaturePlacementSettings).
 * Erreurs : trajet vide, case inexistante, saut entre deux cases non voisines (le spawn compte comme
 * case de départ), case parcourue deux fois (le corps bloque les cases quittées), point de détection hors du trajet.
 * Avertissements : pas sans lien, case bloquée sur le trajet (règles pas encore tranchées par le GD).
 */
UCLASS()
class PLAGUETALEGO_API UCreaturePathRule : public UBoardValidationRule
{
	GENERATED_BODY()

public:
	UCreaturePathRule();

protected:
	virtual void Validate(const FBoardLayout& Layout, TArray<FBoardValidationMessage>& OutMessages) const override;

private:
	void ValidateCreature(const FBoardLayout& Layout, FIntPoint Spawn, const UCreaturePlacementSettings* Settings,
		TArray<FBoardValidationMessage>& OutMessages) const;

	// Comme Report, mais en avertissement : cette règle mélange erreurs et avertissements
	void ReportWarning(TArray<FBoardValidationMessage>& OutMessages, const FText& Text, const TArray<FIntPoint>& Cells) const;
};
