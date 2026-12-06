#include "MenuButtonWidget.h"
#include "MenuButtonStyle.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

UMenuButtonWidget::UMenuButtonWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ClickSound = AudioTags::Menu_ButtonClick;
}

void UMenuButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	// Aussi appelé dans le designer UMG : le texte, l'icône et le style de l'instance s'affichent dans l'aperçu du WBP parent
	if (Label)
	{
		Label->SetText(LabelText);
	}
	if (Icon && IconBrush.GetResourceObject())
	{
		Icon->SetBrush(IconBrush);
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

void UMenuButtonWidget::Press()
{
	if (!IsAvailable())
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

void UMenuButtonWidget::HandleButtonHovered()
{
	NotifyHovered();
}

void UMenuButtonWidget::HandleButtonUnhovered()
{
	NotifyUnhovered();
}

void UMenuButtonWidget::ApplyVisuals()
{
	const bool bIsHighlighted = IsHighlighted();
	SetRenderOpacity(UMenuButtonStyle::GetOpacity(Style, IsAvailable()));

	if (Label)
	{
		Label->SetColorAndOpacity(FSlateColor(UMenuButtonStyle::GetTextColor(Style, bIsHighlighted)));
	}
	if (Icon)
	{
		Icon->SetColorAndOpacity(UMenuButtonStyle::GetIconColor(Style, bIsHighlighted));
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

	if (Icon && Style->IconSize.X > 0.f && Style->IconSize.Y > 0.f)
	{
		Icon->SetDesiredSizeOverride(Style->IconSize);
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
		.SetNormal(bIsHighlighted ? Style->HighlightedBackground : Style->NormalBackground)
		.SetHovered(Style->HighlightedBackground)
		.SetPressed(Style->PressedBackground)
		.SetDisabled(Style->NormalBackground)
		.SetNormalPadding(Style->Padding)
		.SetPressedPadding(Style->Padding);
	Button->SetStyle(ButtonStyle);
}
