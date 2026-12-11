#include "BoardUIStyle.h"
#include "BoardUIThemeSettings.h"

#if WITH_EDITOR
void UBoardUIStyle::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UBoardUIThemeSettings::OnThemeChanged().Broadcast();
}
#endif
