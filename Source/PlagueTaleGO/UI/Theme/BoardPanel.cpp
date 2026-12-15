#include "BoardPanel.h"
#include "BoardUIThemeSettings.h"
#include "MenuPanelStyle.h"

#define LOCTEXT_NAMESPACE "BoardPanel"

void UBoardPanel::SetPanelStyle(UMenuPanelStyle* InStyle)
{
	Style = InStyle;
	ApplyTheme();
}

void UBoardPanel::SynchronizeProperties()
{
	ApplyTheme();
	Super::SynchronizeProperties();

#if WITH_EDITOR
	if (!ThemeChangedHandle.IsValid())
	{
		ThemeChangedHandle = UBoardUIThemeSettings::OnThemeChanged().AddUObject(this, &UBoardPanel::ApplyTheme);
	}
#endif
}

void UBoardPanel::BeginDestroy()
{
#if WITH_EDITOR
	UBoardUIThemeSettings::OnThemeChanged().Remove(ThemeChangedHandle);
#endif
	Super::BeginDestroy();
}

void UBoardPanel::ApplyTheme()
{
	if (!Style)
	{
		return;
	}
	SetBrush(Style->GetBackground());
	SetPadding(Style->Padding);
}

#if WITH_EDITOR
const FText UBoardPanel::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Board");
}
#endif

#undef LOCTEXT_NAMESPACE
