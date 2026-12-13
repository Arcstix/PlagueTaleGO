#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BoardLevelSettings.generated.h"

class UBoardLevelSequence;
class UWorld;

/**
 * Réglages de l'enchaînement des niveaux : Project Settings > Game > Board Levels (enregistrés dans DefaultGame.ini).
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Board Levels"))
class PLAGUETALEGO_API UBoardLevelSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBoardLevelSettings();

	UPROPERTY(Config, EditAnywhere, Category = "Progression", meta = (ToolTip = "Play order of the levels (DA_LevelSequence)."))
	TSoftObjectPtr<UBoardLevelSequence> LevelSequence;

	UPROPERTY(Config, EditAnywhere, Category = "Progression", meta = (ToolTip = "Main menu map. Empty: the Menu button of the level end screen is disabled."))
	TSoftObjectPtr<UWorld> MenuLevel;

	UPROPERTY(Config, EditAnywhere, Category = "Transition", meta = (ClampMin = "0", Units = "Seconds", ToolTip = "Fade to black before a level is loaded, and from black when a level starts. 0 = no fade."))
	float FadeDuration = 0.5f;

	UPROPERTY(Config, EditAnywhere, Category = "Transition", meta = (ClampMin = "0", Units = "Seconds", ToolTip = "Delay between the defeat and the automatic restart of the level. The fade to black starts once it has elapsed. 0 = immediate restart."))
	float DefeatRestartDelay = 1.5f;
};
