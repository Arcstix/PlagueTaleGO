#include "MenuNavigableWidget.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"

UMenuNavigableWidget::UMenuNavigableWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	HoverSound = AudioTags::Menu_ButtonHover;
	DeniedSound = AudioTags::Menu_Denied;
}

void UMenuNavigableWidget::SetHighlighted(bool bInHighlighted, bool bPlaySound)
{
	if (bHighlighted == bInHighlighted)
	{
		return;
	}
	bHighlighted = bInHighlighted;
	ApplyVisuals();
	if (bHighlighted && bPlaySound)
	{
		PlaySound(HoverSound);
	}
	OnHighlightChanged(bHighlighted);
}

void UMenuNavigableWidget::SetAvailable(bool bInAvailable)
{
	bAvailable = bInAvailable;
	ApplyVisuals();
}

void UMenuNavigableWidget::SetNavigationManaged(bool bInManaged)
{
	bNavigationManaged = bInManaged;
}

void UMenuNavigableWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	if (!bNavigationManaged)
	{
		SetHighlighted(true);
	}
	OnHovered.Broadcast(this);
}

void UMenuNavigableWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	if (!bNavigationManaged)
	{
		SetHighlighted(false, false);
	}
}

void UMenuNavigableWidget::PlaySound(const FGameplayTag& Event) const
{
	if (!Event.IsValid())
	{
		return;
	}
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(Event);
	}
}
