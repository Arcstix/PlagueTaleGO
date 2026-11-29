#include "BoardLevelEndWidget.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "BoardLevelEndWidget"

void UBoardLevelEndWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RestartButton->OnClicked.AddDynamic(this, &UBoardLevelEndWidget::HandleRestartClicked);
	MenuButton->OnClicked.AddDynamic(this, &UBoardLevelEndWidget::HandleMenuClicked);
	NextButton->OnClicked.AddDynamic(this, &UBoardLevelEndWidget::HandleNextClicked);

	Refresh();
}

void UBoardLevelEndWidget::Refresh()
{
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);

	RestartButton->SetIsEnabled(LevelFlow != nullptr);
	MenuButton->SetIsEnabled(LevelFlow && LevelFlow->HasMenuLevel());
	NextButton->SetVisibility(LevelFlow && LevelFlow->HasNextLevel() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	if (!LevelInfoText || !LevelFlow)
	{
		return;
	}
	const int32 Index = LevelFlow->GetCurrentLevelIndex();
	LevelInfoText->SetText(Index == INDEX_NONE
		? LevelFlow->GetCurrentLevelDisplayName()
		: FText::Format(LOCTEXT("LevelInfo", "Level {0} / {1} - {2}"),
			FText::AsNumber(Index + 1), FText::AsNumber(LevelFlow->GetLevelCount()), LevelFlow->GetCurrentLevelDisplayName()));
}

void UBoardLevelEndWidget::DisableButtons()
{
	RestartButton->SetIsEnabled(false);
	MenuButton->SetIsEnabled(false);
	NextButton->SetIsEnabled(false);
}

void UBoardLevelEndWidget::HandleRestartClicked()
{
	DisableButtons();
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->RestartLevel();
	}
}

void UBoardLevelEndWidget::HandleMenuClicked()
{
	DisableButtons();
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->OpenMenu();
	}
}

void UBoardLevelEndWidget::HandleNextClicked()
{
	DisableButtons();
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->OpenNextLevel();
	}
}

#undef LOCTEXT_NAMESPACE
