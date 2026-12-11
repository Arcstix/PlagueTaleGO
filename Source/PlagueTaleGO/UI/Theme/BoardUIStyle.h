#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BoardUIStyle.generated.h"

/**
 * Base des Data Assets de style du thème (boutons, lignes d'option, slider, selectbox, panneaux).
 * Un asset par famille, partagé par toutes les instances qui le choisissent : deux personnes peuvent travailler
 * sur deux familles en même temps sans conflit Git. Les couleurs et polices viennent des tokens (UBoardUIThemeSettings).
 * Équivalent Godot : une « type variation » d'une ressource Theme.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UBoardUIStyle : public UDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
