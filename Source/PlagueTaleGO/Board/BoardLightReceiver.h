// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BoardLightReceiver.generated.h"

class UBoardItem;
class ABoardNode;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UBoardLightReceiver : public UInterface
{
	GENERATED_BODY()
};

/**
 * Objet qui réagit quand un objet de lumière (LightArtefact) éclaire sa case.
 * Le Board les trouve sur une case : pions qui l'occupent (ex. tête de la Créature)
 * et récepteurs enregistrés (ex. point de spawn, voir UBoardSubsystem::RegisterLightReceiver).
 */
class PLAGUETALEGO_API IBoardLightReceiver
{
	GENERATED_BODY()

public:
	// Node vient d'être éclairée par Item
	virtual void OnLitByArtefact(UBoardItem* Item, ABoardNode* Node) = 0;
};
