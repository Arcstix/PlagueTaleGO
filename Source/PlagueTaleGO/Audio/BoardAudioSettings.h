#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "BoardAudioSettings.generated.h"

class UBoardAudioLibrary;
class USoundClass;

// Canal de volume réglable par le joueur (menu des paramètres) : une Sound Class et ses classes enfants
USTRUCT(BlueprintType)
struct FBoardVolumeChannel
{
	GENERATED_BODY()

	// Clé de sauvegarde dans GameUserSettings.ini : la renommer remet le volume du joueur à DefaultVolume
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ToolTip = "Save key of the channel. Renaming it resets the volume saved by the player."))
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ToolTip = "Name shown in the settings menu."))
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ToolTip = "Sound Class whose volume is set by this channel, child classes included."))
	TSoftObjectPtr<USoundClass> SoundClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio", meta = (ClampMin = "0", ClampMax = "1", ToolTip = "Volume until the player changes it."))
	float DefaultVolume = 1.f;
};

/**
 * Réglages audio du projet, affichés dans Project Settings > Game > Board Audio.
 *
 * UDeveloperSettings : une classe dont les propriétés « Config » apparaissent automatiquement
 * dans les Project Settings et sont enregistrées dans Config/DefaultGame.ini (DefaultConfig).
 * Équivalent Godot : déclarer un autoload dans Project Settings, sans écrire de code.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Board Audio"))
class PLAGUETALEGO_API UBoardAudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UBoardAudioSettings();

	// Bibliothèque de sons utilisée par UBoardAudioSubsystem.
	// Référence « soft » (un chemin) : obligatoire pour une propriété Config, l'asset est chargé au lancement du niveau.
	UPROPERTY(Config, EditAnywhere, Category = "Audio", meta = (ToolTip = "Sound library used by the game (DA_AudioLibrary)."))
	TSoftObjectPtr<UBoardAudioLibrary> Library;

	// Une ligne par canal dans le menu des paramètres, dans cet ordre. Ajouter un canal ne demande aucun code.
	UPROPERTY(Config, EditAnywhere, Category = "Audio|Volume", meta = (TitleProperty = "Id", ToolTip = "Volume channels shown in the settings menu, in this order."))
	TArray<FBoardVolumeChannel> VolumeChannels;
};
