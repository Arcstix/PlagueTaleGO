#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BoardGameUserSettings.generated.h"

/**
 * Réglages du joueur, sauvegardés dans Saved/Config/<Plateforme>/GameUserSettings.ini (hors du dépôt).
 * UGameUserSettings (moteur) gère déjà la résolution et le mode d'affichage ; cette sous-classe ajoute les volumes par canal.
 * Classe choisie dans DefaultEngine.ini ([/Script/Engine.Engine] GameUserSettingsClassName). Équivalent Godot : un ConfigFile dans user://.
 * Elle ne fait que stocker : UBoardAudioSubsystem applique les volumes, UBoardSettingsWidget la résolution.
 */
UCLASS()
class PLAGUETALEGO_API UBoardGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	// nullptr si GameUserSettingsClassName n'est pas réglé dans DefaultEngine.ini (erreur dans le log)
	static UBoardGameUserSettings* Get();

	virtual void SetToDefaults() override;

	float GetChannelVolume(FName ChannelId, float DefaultVolume) const;

	// Ne sauvegarde pas : appeler SaveSettings()
	void SetChannelVolume(FName ChannelId, float Volume);

private:
	// Canal (FBoardVolumeChannel::Id) → volume 0..1. Un canal absent garde son DefaultVolume
	UPROPERTY(Config)
	TMap<FName, float> ChannelVolumes;
};
