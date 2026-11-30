#include "MenuButtonWidget.h"
#include "MenuButtonStyle.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

UMenuButtonWidget::UMenuButtonWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	HoverSound = AudioTags::Menu_ButtonHover;
	ClickSound = AudioTags::Menu_ButtonClick;
	DeniedSound = AudioTags::Menu_Denied;
}

void UMenuButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	// Aussi appelé dans le designer UMG : le texte et le style de l'instance s'affichent dans l'aperçu du WBP parent
	if (Label)
	{
		Label->SetText(LabelText);
	}
	ApplyVisuals();
}

void UMenuButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Un bouton focusable garde le focus clavier après un clic : les flèches et Entrée n'atteindraient plus Enhanced Input
	if (Button->GetIsFocusable())
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[UI] %s : décocher « Is Focusable » sur le Button du WBP, sinon le clavier ne fonctionne plus après un clic."), *GetNameSafe(GetClass()));
	}
	Button->OnClicked.AddDynamic(this, &UMenuButtonWidget::HandleButtonClicked);
	Button->OnHovered.AddDynamic(this, &UMenuButtonWidget::HandleButtonHovered);
	Button->OnUnhovered.AddDynamic(this, &UMenuButtonWidget::HandleButtonUnhovered);
}

void UMenuButtonWidget::SetHighlighted(bool bInHighlighted, bool bPlaySound)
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

void UMenuButtonWidget::SetAvailable(bool bInAvailable)
{
	bAvailable = bInAvailable;
	ApplyVisuals();
}

void UMenuButtonWidget::Press()
{
	if (!bAvailable)
	{
		PlaySound(DeniedSound);
		return;
	}
	PlaySound(ClickSound);
	OnClicked.Broadcast(this);
}

void UMenuButtonWidget::HandleButtonClicked()
{
	Press();
}

void UMenuButtonWidget::SetNavigationManaged(bool bInManaged)
{
	bNavigationManaged = bInManaged;
}

void UMenuButtonWidget::HandleButtonHovered()
{
	if (!bNavigationManaged)
	{
		SetHighlighted(true);
	}
	OnHovered.Broadcast(this);
}

void UMenuButtonWidget::HandleButtonUnhovered()
{
	if (!bNavigationManaged)
	{
		SetHighlighted(false, false);
	}
}

void UMenuButtonWidget::ApplyVisuals()
{
	constexpr float FallbackUnavailableOpacity = 0.4f;
	SetRenderOpacity(bAvailable ? 1.f : (Style ? Style->UnavailableOpacity : FallbackUnavailableOpacity));

	if (Label)
	{
		const FLinearColor TextColor = Style
			? (bHighlighted ? Style->HighlightedTextColor : Style->NormalTextColor)
			: (bHighlighted ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f, 1.f));
		Label->SetColorAndOpacity(FSlateColor(TextColor));
	}

	if (!Style)
	{
		return;
	}

	if (Label)
	{
		Label->SetFont(Style->Font);
		Label->SetJustification(Style->Justification);
	}

	if (SizeBox)
	{
		if (Style->MinWidth > 0.f)
		{
			SizeBox->SetMinDesiredWidth(Style->MinWidth);
		}
		else
		{
			SizeBox->ClearMinDesiredWidth();
		}
		if (Style->MinHeight > 0.f)
		{
			SizeBox->SetMinDesiredHeight(Style->MinHeight);
		}
		else
		{
			SizeBox->ClearMinDesiredHeight();
		}
	}

	// Surligné au clavier = même fond qu'au survol : l'état « Normal » de Slate prend le fond surligné
	FButtonStyle ButtonStyle = Button->GetStyle();
	ButtonStyle
		.SetNormal(bHighlighted ? Style->HighlightedBackground : Style->NormalBackground)
		.SetHovered(Style->HighlightedBackground)
		.SetPressed(Style->PressedBackground)
		.SetDisabled(Style->NormalBackground)
		.SetNormalPadding(Style->Padding)
		.SetPressedPadding(Style->Padding);
	Button->SetStyle(ButtonStyle);
}

void UMenuButtonWidget::PlaySound(const FGameplayTag& Event) const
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
