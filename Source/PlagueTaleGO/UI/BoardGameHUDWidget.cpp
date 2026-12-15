#include "BoardGameHUDWidget.h"
#include "BoardHUD.h"
#include "MenuButtonWidget.h"
#include "GameFramework/PlayerController.h"

void UBoardGameHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	PauseButton->OnClicked.AddDynamic(this, &UBoardGameHUDWidget::HandlePauseClicked);
	RestartButton->OnClicked.AddDynamic(this, &UBoardGameHUDWidget::HandleRestartClicked);
}

void UBoardGameHUDWidget::SetPauseButtonVisible(bool bVisible)
{
	PauseButton->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
}

void UBoardGameHUDWidget::HandlePauseClicked(UMenuButtonWidget* Button)
{
	if (ABoardHUD* BoardHUD = GetBoardHUD())
	{
		BoardHUD->OpenPauseMenu();
	}
}

void UBoardGameHUDWidget::HandleRestartClicked(UMenuButtonWidget* Button)
{
	if (ABoardHUD* BoardHUD = GetBoardHUD())
	{
		BoardHUD->RequestRestartLevel();
	}
}

ABoardHUD* UBoardGameHUDWidget::GetBoardHUD() const
{
	const APlayerController* PlayerController = GetOwningPlayer();
	return PlayerController ? PlayerController->GetHUD<ABoardHUD>() : nullptr;
}
