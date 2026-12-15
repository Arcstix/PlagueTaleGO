#include "BoardGameUserSettings.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "Engine/Engine.h"

UBoardGameUserSettings* UBoardGameUserSettings::Get()
{
	UBoardGameUserSettings* Settings = GEngine ? Cast<UBoardGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
	static bool bReported = false;
	if (!Settings && GEngine && !bReported)
	{
		bReported = true;
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[Settings] GameUserSettingsClassName n'est pas réglé sur BoardGameUserSettings dans DefaultEngine.ini : les volumes ne seront pas sauvegardés."));
	}
	return Settings;
}

void UBoardGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	ChannelVolumes.Reset();
}

float UBoardGameUserSettings::GetChannelVolume(FName ChannelId, float DefaultVolume) const
{
	const float* Volume = ChannelVolumes.Find(ChannelId);
	return Volume ? *Volume : DefaultVolume;
}

void UBoardGameUserSettings::SetChannelVolume(FName ChannelId, float Volume)
{
	ChannelVolumes.Add(ChannelId, FMath::Clamp(Volume, 0.f, 1.f));
}
