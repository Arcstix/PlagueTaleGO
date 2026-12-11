#include "MenuPanelStyle.h"
#include "BoardUIThemeSettings.h"

FSlateBrush UMenuPanelStyle::GetBackground() const
{
	return UBoardUIThemeSettings::TintBrush(Background, BackgroundTint, BackgroundOutline);
}
