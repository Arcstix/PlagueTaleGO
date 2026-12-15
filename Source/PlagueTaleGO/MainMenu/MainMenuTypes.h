#pragma once

#include "CoreMinimal.h"
#include "MainMenuTypes.generated.h"

// Écran courant du menu principal : un seul à la fois, changé uniquement par UMainMenuSubsystem
UENUM(BlueprintType)
enum class EMainMenuScreen : uint8
{
	None,
	Title,
	LevelSelect,
	LevelFocus,
	Launching,
	// Paramètres, ouverts depuis le titre (même caméra)
	Settings
};

// État d'un niveau dans la sélection, déduit de la progression sauvegardée (UBoardLevelFlowSubsystem)
UENUM(BlueprintType)
enum class EMenuLevelState : uint8
{
	Locked,
	Unlocked,
	Completed
};

// Durées du menu, réglées dans BP_MainMenuGameMode
USTRUCT(BlueprintType)
struct FMainMenuTimings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = "0", Units = "Seconds",
		ToolTip = "Fade to black, then from black, between the title screen and the level select. 0 = instant cut."))
	float ScreenFadeDuration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = "0", Units = "Seconds",
		ToolTip = "Camera blend from the rail to the focus camera of a level, and back."))
	float FocusBlendDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (ClampMin = "1",
		ToolTip = "Ease in / ease out strength of the focus blend. 1 = linear."))
	float FocusBlendExponent = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (InlineEditConditionToggle))
	bool bOverrideLaunchFadeDuration = false;

	// Case décochée : Fade Duration de Project Settings > Board Levels, comme les autres changements de niveau
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (EditCondition = "bOverrideLaunchFadeDuration", ClampMin = "0", Units = "Seconds",
		ToolTip = "Fade to black when a level is launched from the menu (Start button). Unchecked: Fade Duration of Project Settings > Board Levels."))
	float LaunchFadeDuration = 1.5f;
};
