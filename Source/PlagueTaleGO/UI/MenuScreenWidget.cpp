#include "MenuScreenWidget.h"
#include "MenuNavigableWidget.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/WidgetAnimationState.h"

void UMenuScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Délégué natif plutôt que l'événement On Animation Finished : un WBP qui surcharge ce dernier sans appeler Parent
	// empêcherait l'écran de se cacher
	OnAnimationFinishedPlaying().AddUObject(this, &UMenuScreenWidget::HandleAnimationFinished);
}

void UMenuScreenWidget::ShowScreen(ESlateVisibility InVisibility)
{
	bHiding = false;
	SetVisibility(InVisibility);
	OnScreenShown();
	OnShown();
	if (!ShowAnim)
	{
		return;
	}
	// Fermeture en cours : repartir en avant depuis le point atteint plutôt que de sauter au début
	if (IsAnimationPlaying(ShowAnim))
	{
		PlayAnimationForward(ShowAnim);
	}
	else
	{
		PlayAnimation(ShowAnim);
	}
}

void UMenuScreenWidget::HideScreen(bool bImmediate)
{
	if (bImmediate || !ShowAnim || GetVisibility() == ESlateVisibility::Collapsed)
	{
		bHiding = false;
		if (ShowAnim)
		{
			StopAnimation(ShowAnim);
		}
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	bHiding = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	PlayAnimationReverse(ShowAnim);
}

void UMenuScreenWidget::HandleAnimationFinished(FWidgetAnimationState& State)
{
	if (!bHiding || State.GetAnimation() != ShowAnim)
	{
		return;
	}
	bHiding = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UMenuScreenWidget::SetNavigableButtons(const TArray<UMenuNavigableWidget*>& InButtons)
{
	for (UMenuNavigableWidget* Button : NavigableButtons)
	{
		if (Button)
		{
			Button->OnHovered.RemoveDynamic(this, &UMenuScreenWidget::HandleButtonHovered);
			Button->SetNavigationManaged(false);
		}
	}

	NavigableButtons.Reset();
	for (UMenuNavigableWidget* Button : InButtons)
	{
		if (Button)
		{
			NavigableButtons.Add(Button);
			Button->SetNavigationManaged(true);
			Button->OnHovered.AddDynamic(this, &UMenuScreenWidget::HandleButtonHovered);
		}
	}
	HighlightedIndex = INDEX_NONE;
}

void UMenuScreenWidget::RequestBack()
{
	OnBackRequested.Broadcast(this);
}

FText UMenuScreenWidget::FormatLevelNumber(int32 LevelNumber)
{
	FNumberFormattingOptions Options;
	Options.MinimumIntegralDigits = 2;
	return FText::AsNumber(LevelNumber, &Options);
}

void UMenuScreenWidget::OnScreenShown()
{
	for (UMenuNavigableWidget* Button : NavigableButtons)
	{
		Button->SetHighlighted(false, false);
	}
	HighlightedIndex = INDEX_NONE;

	if (IsNavigable(DefaultButtonIndex))
	{
		HighlightIndex(DefaultButtonIndex, false);
	}
}

bool UMenuScreenWidget::HandleNavigate(FIntPoint Direction)
{
	const bool bVertical = NavigationAxis == EMenuNavigationAxis::Vertical;
	// Haut = +Y sur l'axe, mais la liste va de haut en bas : on inverse
	const int32 Step = bVertical ? -Direction.Y : Direction.X;
	if (Step == 0)
	{
		const int32 AdjustStep = bVertical ? Direction.X : Direction.Y;
		return AdjustStep != 0 && IsNavigable(HighlightedIndex) && NavigableButtons[HighlightedIndex]->Adjust(AdjustStep);
	}
	if (NavigableButtons.IsEmpty())
	{
		return false;
	}

	if (HighlightedIndex == INDEX_NONE)
	{
		HighlightIndex(FMath::Clamp(DefaultButtonIndex, 0, NavigableButtons.Num() - 1), true);
		return true;
	}

	// Saute les éléments cachés ; s'arrête aux extrémités (pas de bouclage)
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

bool UMenuScreenWidget::HandleConfirm()
{
	if (!IsNavigable(HighlightedIndex))
	{
		return false;
	}
	NavigableButtons[HighlightedIndex]->Press();
	return true;
}

bool UMenuScreenWidget::HandleBack()
{
	return false;
}

void UMenuScreenWidget::HandleButtonHovered(UMenuNavigableWidget* Button)
{
	HighlightIndex(NavigableButtons.IndexOfByKey(Button), true);
}

void UMenuScreenWidget::HighlightIndex(int32 NewIndex, bool bPlaySound)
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

bool UMenuScreenWidget::IsNavigable(int32 Index) const
{
	return NavigableButtons.IsValidIndex(Index) && NavigableButtons[Index] && NavigableButtons[Index]->IsVisible();
}
