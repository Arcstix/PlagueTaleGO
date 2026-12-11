#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LightArtefactFlash.generated.h"

class USpotLightComponent;

/**
 * Réglages du flash de l'artefact de lumière (simili de flash photo), rangés dans BP_LightArtefact.
 */
USTRUCT(BlueprintType)
struct FLightArtefactFlashSettings
{
	GENERATED_BODY()

	// Couleur du flash (blanc légèrement chaud, comme un flash photo)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ToolTip = "Color of the flash (slightly warm white, like a camera flash)."))
	FLinearColor Color = FLinearColor(1.f, 0.95f, 0.85f);

	// Intensité au pic, en candelas (un spot par défaut d'UE vaut 5000 cd)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0", ToolTip = "Peak intensity in candelas (a default Unreal spot light is 5000 cd)."))
	float PeakIntensity = 80000.f;

	// Temps pour atteindre le pic : très court, c'est ce qui donne l'effet « flash »
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time to reach the peak. Keep it very short: this is what makes it feel like a flash."))
	float RiseTime = 0.03f;

	// Durée totale (montée + extinction). Le tour attend au moins cette durée
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0.05", Units = "Seconds", ToolTip = "Total duration (rise + fade). The turn waits at least this long."))
	float Duration = 0.45f;

	// Forme de l'extinction : 1 = linéaire, plus grand = chute brutale puis longue traîne (plus « photo »)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0.1", ToolTip = "Fade curve: 1 = linear, higher = sharp drop then a long tail (more like a camera flash)."))
	float FadeExponent = 3.f;

	// Ouverture maximale du cône (demi-angle extérieur, degrés). Avec Fit Cone To Lane, le cône est resserré
	// automatiquement pour rester dans la rangée de cases éclairées, sans jamais dépasser cette valeur
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "1", ClampMax = "80", Units = "Degrees", ToolTip = "Maximum outer cone half-angle. With Fit Cone To Lane, the cone is narrowed automatically to stay inside the lit row of cells, never wider than this."))
	float ConeAngle = 28.f;

	// Resserre le cône pour qu'il ne déborde pas sur les cases voisines de la rangée éclairée
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ToolTip = "Narrows the cone so the light stays inside the lit row of cells and does not spill onto the neighbouring cells."))
	bool bFitConeToLane = true;

	// Largeur éclairée au bout du faisceau, en part de la largeur d'une case (1 = toute la case, plus = déborde un peu
	// au bout, mais le faisceau est plus large près du joueur). 0,7 était trop serré (retour GP, 11/12/2026)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (EditCondition = "bFitConeToLane",
		ClampMin = "0.1", ClampMax = "3", ToolTip = "Lit width at the end of the beam, as a share of a cell's width (1 = the whole cell; above 1 it spills a little at the far end but the beam is wider near the player)."))
	float LaneWidthRatio = 1.1f;

	// Bord du cône : part du cône à pleine lumière (1 = bord net, plus bas = bord plus doux mais qui déborde plus)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Share of the cone at full light (1 = sharp edge, lower = softer edge that spills more)."))
	float InnerConeRatio = 0.75f;

	// Hauteur de la source au-dessus de la case du joueur (cm) : la lumière plonge vers les cases éclairées
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		Units = "Centimeters", ToolTip = "Height of the light source above the player's cell. The light dives toward the lit cells."))
	float SourceHeight = 90.f;

	// Portée ajoutée au-delà de la dernière case éclairée (en cases). Garder < 0.5 pour ne pas éclairer la case suivante
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ClampMin = "0", ToolTip = "Extra reach beyond the last lit cell, in cells. Keep it below 0.5 so the next cell is not lit."))
	float ExtraReachCells = 0.3f;

	// Ombres projetées par le flash (plus beau, un peu plus coûteux)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flash", meta = (
		ToolTip = "The flash casts shadows (nicer, a bit more expensive)."))
	bool bCastShadows = true;
};

/**
 * Flash de l'artefact de lumière : un spot posé au-dessus du joueur, orienté vers la direction choisie,
 * qui monte presque instantanément à son pic puis s'éteint (courbe d'un flash photo), et se détruit seul.
 * Purement visuel : les règles (cases éclairées, Créatures tuées) restent dans ULightArtefact.
 * Équivalent Unity : un GameObject avec une Spot Light dont un script anime l'intensité puis Destroy().
 */
UCLASS(NotPlaceable)
class PLAGUETALEGO_API ALightArtefactFlash : public AActor
{
	GENERATED_BODY()

public:
	ALightArtefactFlash();

	// Lance le flash depuis Source vers Target (monde). Reach = portée de la lumière (cm), ConeAngle = demi-angle du cône
	void Fire(const FLightArtefactFlashSettings& InSettings, const FVector& Source, const FVector& Target, float Reach, float ConeAngle);

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Flash")
	TObjectPtr<USpotLightComponent> Light;

private:
	FLightArtefactFlashSettings Settings;
	float Elapsed = 0.f;
};
