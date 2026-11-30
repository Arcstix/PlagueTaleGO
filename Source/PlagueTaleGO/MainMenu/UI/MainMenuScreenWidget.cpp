#include "MainMenuScreenWidget.h"
#include "PlagueTaleGO/MainMenu/MainMenuSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"

void UMainMenuScreenWidget::SetNavigableButtons(const TArray<UMenuButtonWidget*>& InButtons)
{
	for (UMenuButtonWidget* Button : NavigableButtons)
	{
		if (Button)
		{
			Button->OnHovered.RemoveDynamic(this, &UMainMenuScreenWidget::HandleButtonHovered);
			Button->SetNavigationManaged(false);
		}
	}

	NavigableButtons.Reset();
	for (UMenuButtonWidget* Button : InButtons)
	{
		if (Button)
		{
			NavigableButtons.Add(Button);
			Button->SetNavigationManaged(true);
			Button->OnHovered.AddDynamic(this, &UMainMenuScreenWidget::HandleButtonHovered);
		}
	}
	HighlightedIndex = INDEX_NONE;
}

UMainMenuSubsystem* UMainMenuScreenWidget::GetMenu() const
{
	return UMainMenuSubsystem::Get(this);
}

FText UMainMenuScreenWidget::FormatLevelNumber(int32 LevelNumber)
{
	FNumberFormattingOptions Options;
	Options.MinimumIntegralDigits = 2;
	return FText::AsNumber(LevelNumber, &Options);
}

void UMainMenuScreenWidget::OnScreenShown()
{
	for (UMenuButtonWidget* Button : NavigableButtons)
	{
		Button->SetHighlighted(false, false);
	}
	HighlightedIndex = INDEX_NONE;

	if (IsNavigable(DefaultButtonIndex))
	{
		HighlightIndex(DefaultButtonIndex, false);
	}
}

void UMainMenuScreenWidget::NotifyShown()
{
	OnShown();
}

bool UMainMenuScreenWidget::HandleNavigate(FIntPoint Direction)
{
	// Haut = +Y sur l'axe, mais la liste va de haut en bas : on inverse
	const int32 Step = NavigationAxis == EMenuNavigationAxis::Vertical ? -Direction.Y : Direction.X;
	if (Step == 0 || NavigableButtons.IsEmpty())
	{
		return false;
	}

	if (HighlightedIndex == INDEX_NONE)
	{
		HighlightIndex(FMath::Clamp(DefaultButtonIndex, 0, NavigableButtons.Num() - 1), true);
		return true;
	}

	// Saute les boutons cachés ; s'arrête aux extrémités (pas de bouclage)
	for (int32 Index = HighlightedIndex + Step; NavigableButtons.IsValidIndex(Index); Index += Step)
	{
		if (IsNavigable(Index))
		{
			HighlightIndex(Index, true);
			break;
		}
	}
	return true;
}

bool UMainMenuScreenWidget::HandleConfirm()
{
	if (!IsNavigable(HighlightedIndex))
	{
		return false;
	}
	NavigableButtons[HighlightedIndex]->Press();
	return true;
}

bool UMainMenuScreenWidget::HandleBack()
{
	return false;
}

void UMainMenuScreenWidget::HandleButtonHovered(UMenuButtonWidget* Button)
{
	HighlightIndex(NavigableButtons.IndexOfByKey(Button), true);
}

void UMainMenuScreenWidget::HighlightIndex(int32 NewIndex, bool bPlaySound)
{
	if (!IsNavigable(NewIndex) || NewIndex == HighlightedIndex)
	{
		return;
	}
	if (NavigableButtons.IsValidIndex(HighlightedIndex))
	{
		NavigableButtons[HighlightedIndex]->SetHighlighted(false, false);
	}
	HighlightedIndex = NewIndex;
	NavigableButtons[HighlightedIndex]->SetHighlighted(true, bPlaySound);
}

bool UMainMenuScreenWidget::IsNavigable(int32 Index) const
{
	return NavigableButtons.IsValidIndex(Index) && NavigableButtons[Index] && NavigableButtons[Index]->IsVisible();
}
