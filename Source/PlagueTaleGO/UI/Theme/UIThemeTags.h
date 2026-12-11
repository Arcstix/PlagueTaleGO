#pragma once

#include "NativeGameplayTags.h"

/**
 * Gameplay Tags « natifs » des tokens du thème : UI.Color.* (palette) et UI.Text.* (rôles de texte).
 * Leurs valeurs vivent dans Project Settings > Game > Board UI Theme (UBoardUIThemeSettings).
 * Ceux-ci servent de valeurs par défaut aux styles. D'autres tokens s'ajoutent sans code :
 * Project Settings > Gameplay Tags (enregistrés dans DefaultGameplayTags.ini), puis une valeur dans Board UI Theme.
 */
namespace UIThemeTags
{
	// --- Palette ---

	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Color_Text);
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Color_TextHighlighted);

	// --- Rôles de texte ---

	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Text_Title);
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Text_Heading);
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Text_Body);
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Text_Button);
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Text_Caption);
}
