#include "BoardPauseMenuWidget.h"
#include "BoardHUD.h"
#include "MenuButtonWidget.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "BoardPauseMenuWidget"

UBoardPauseMenuWidget::UBoardPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NavigationAxis = EMenuNavigationAxis::Horizontal;
}

void UBoardPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	ResumeButton->OnClicked.AddDynamic(this, &UBoardPauseMenuWidget::HandleResumeClicked);
	RestartButton->OnClicked.AddDynamic(this, &UBoardPauseMenuWidget::HandleRestartClicked);
	MenuButton->OnClicked.AddDynamic(this, &UBoardPauseMenuWidget::HandleMenuClicked);
	PreviousLevelButton->OnClicked.AddDynamic(this, &UBoardPauseMenuWidget::HandlePreviousLevelClicked);
	NextLevelButton->OnClicked.AddDynamic(this, &UBoardPauseMenuWidget::HandleNextLevelClicked);

	SetNavigableButtons({ ResumeButton.Get(), RestartButton.Get(), MenuButton.Get(), PreviousLevelButton.Get(), NextLevelButton.Get() });
}

void UBoardPauseMenuWidget::OnScreenShown()
{
	Super::OnScreenShown();
	Refresh();
}

void UBoardPauseMenuWidget::Refresh()
{
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	const int32 LevelIndex = LevelFlow ? LevelFlow->GetCurrentLevelIndex() : INDEX_NONE;
	const bool bInSequence = LevelIndex != INDEX_NONE;

	RestartButton->SetAvailable(LevelFlow != nullptr);
	MenuButton->SetAvailable(LevelFlow && LevelFlow->HasMenuLevel());
	PreviousLevelButton->SetAvailable(bInSequence && LevelFlow->IsLevelUnlocked(LevelIndex - 1));
	NextLevelButton->SetAvailable(bInSequence && LevelFlow->IsLevelUnlocked(LevelIndex + 1));

	if (LevelNumberText)
	{
		LevelNumberText->SetText(bInSequence
			? FText::Format(LOCTEXT("LevelNumber", "{0} / {1}"), FormatLevelNumber(LevelIndex + 1), FormatLevelNumber(LevelFlow->GetLevelCount()))
			: FText::GetEmpty());
	}
	if (LevelNameText)
	{
		LevelNameText->SetText(LevelFlow ? LevelFlow->GetCurrentLevelDisplayName() : FText::GetEmpty());
	}
}

void UBoardPauseMenuWidget::HandleResumeClicked(UMenuButtonWidget* Button)
{
	RequestBack();
}

void UBoardPauseMenuWidget::HandleRestartClicked(UMenuButtonWidget* Button)
{
	if (ABoardHUD* BoardHUD = GetBoardHUD())
	{
		BoardHUD->RequestRestartLevel();
	}
}

void UBoardPauseMenuWidget::HandleMenuClicked(UMenuButtonWidget* Button)
{
	if (ABoardHUD* BoardHUD = GetBoardHUD())
	{
		BoardHUD->RequestOpenMenu();
	}
}

void UBoardPauseMenuWidget::HandlePreviousLevelClicked(UMenuButtonWidget* Button)
{
	OpenRelativeLevel(-1);
}

void UBoardPauseMenuWidget::HandleNextLevelClicked(UMenuButtonWidget* Button)
{
	OpenRelativeLevel(1);
}

void UBoardPauseMenuWidget::OpenRelativeLevel(int32 Offset) const
{
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	ABoardHUD* BoardHUD = GetBoardHUD();
	if (LevelFlow && BoardHUD && LevelFlow->GetCurrentLevelIndex() != INDEX_NONE)
	{
		BoardHUD->RequestOpenLevel(LevelFlow->GetCurrentLevelIndex() + Offset);
	}
}

ABoardHUD* UBoardPauseMenuWidget::GetBoardHUD() const
{
	const APlayerController* PlayerController = GetOwningPlayer();
	return PlayerController ? PlayerController->GetHUD<ABoardHUD>() : nullptr;
}

#undef LOCTEXT_NAMESPACE
