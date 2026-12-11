#include "BoardLevelEndWidget.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "MenuButtonWidget.h"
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

	RestartButton->SetAvailable(LevelFlow != nullptr);
	MenuButton->SetAvailable(LevelFlow && LevelFlow->HasMenuLevel());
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

bool UBoardLevelEndWidget::TryConsumeChoice()
{
	if (bChoiceMade)
	{
		return false;
	}
	bChoiceMade = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return true;
}

void UBoardLevelEndWidget::HandleRestartClicked(UMenuButtonWidget* Button)
{
	if (!TryConsumeChoice())
	{
		return;
	}
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->RestartLevel();
	}
}

void UBoardLevelEndWidget::HandleMenuClicked(UMenuButtonWidget* Button)
{
	if (!TryConsumeChoice())
	{
		return;
	}
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->OpenMenu();
	}
}

void UBoardLevelEndWidget::HandleNextClicked(UMenuButtonWidget* Button)
{
	if (!TryConsumeChoice())
	{
		return;
	}
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->OpenNextLevel();
	}
}

#undef LOCTEXT_NAMESPACE
