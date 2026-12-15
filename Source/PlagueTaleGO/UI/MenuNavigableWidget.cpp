#include "MenuNavigableWidget.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/UI/Theme/BoardUIThemeSettings.h"
#include "Animation/WidgetAnimation.h"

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
	if (HighlightAnim)
	{
		// Forward / Reverse repartent du temps courant : une sortie rapide inverse l'animation au lieu de sauter
		if (bHighlighted)
		{
			PlayAnimationForward(HighlightAnim);
		}
		else
		{
			PlayAnimationReverse(HighlightAnim);
		}
	}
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

void UMenuNavigableWidget::ClearSounds()
{
	HoverSound = FGameplayTag();
	DeniedSound = FGameplayTag();
}

void UMenuNavigableWidget::SetNavigationManaged(bool bInManaged)
{
	bNavigationManaged = bInManaged;
}

// Appelé aussi dans le Designer UMG : les sous-classes appellent Super avant ApplyVisuals, l'état d'aperçu est donc déjà posé
void UMenuNavigableWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		bHighlighted = DesignPreviewState == EMenuPreviewState::Highlighted;
		bAvailable = DesignPreviewState != EMenuPreviewState::Unavailable;
	}
	if (!ThemeChangedHandle.IsValid())
	{
		ThemeChangedHandle = UBoardUIThemeSettings::OnThemeChanged().AddUObject(this, &UMenuNavigableWidget::HandleThemeChanged);
	}
#endif
}

void UMenuNavigableWidget::BeginDestroy()
{
#if WITH_EDITOR
	UBoardUIThemeSettings::OnThemeChanged().Remove(ThemeChangedHandle);
#endif
	Super::BeginDestroy();
}

#if WITH_EDITOR
void UMenuNavigableWidget::HandleThemeChanged()
{
	ApplyVisuals();
}
#endif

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

void UMenuNavigableWidget::PlayPressAnimation()
{
	if (PressAnim)
	{
		PlayAnimation(PressAnim);
	}
}
