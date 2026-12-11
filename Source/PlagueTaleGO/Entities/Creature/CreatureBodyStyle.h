#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Math/Interval.h"
#include "CreatureBodyStyle.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;

// Un mesh de pique possible, et ce qui lui est propre
USTRUCT(BlueprintType)
struct FCreatureBodySpikeMesh
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spike", meta = (
		ToolTip = "Spike mesh. Expected: pivot at its base, tip along +Z (otherwise fix it with Mesh Rotation Offset)."))
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spike", meta = (
		ToolTip = "Material of this mesh, on all its slots. Empty = Spike Material of the style, or the mesh's own materials. Must have the Dissolve parameter to disintegrate smoothly."))
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spike", meta = (
		ClampMin = "0", ToolTip = "Relative chance to pick this mesh. 0 = never picked."))
	float Weight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spike", meta = (
		ToolTip = "Rotation applied to the mesh before anything else, so that its tip points along +Z."))
	FRotator MeshRotationOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spike", meta = (
		ClampMin = "0.01", ToolTip = "Multiplies the random scale, for this mesh only."))
	float ScaleMultiplier = 1.f;
};

/**
 * Aspect du corps de la Créature, lu par ACreatureBody : axe (spline à hauteur de la tête),
 * piques posés autour de cet axe avec des valeurs tirées au hasard, pousse et désagrégation.
 * Purement visuel : le blocage des cases reste géré par ACreaturePawn.
 */
UCLASS(BlueprintType, meta = (ToolTip = "Look of the creature body: spikes built around an axis that follows the head."))
class PLAGUETALEGO_API UCreatureBodyStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	// --- Axe ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Axis", meta = (
		Units = "Centimeters", ToolTip = "Height of the body axis above the cell center. Match it with the head."))
	float AxisHeight = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Axis", meta = (
		Units = "Centimeters", ToolTip = "Height of the first axis point, on the spawn hole. Lower than Axis Height: the body rises out of the hole."))
	float HoleAxisHeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Axis", meta = (
		ToolTip = "If checked, the axis is rounded at the corners. Otherwise it is made of straight lines."))
	bool bSmoothCorners = true;

	// --- Piques ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		TitleProperty = "Mesh", ToolTip = "Spike meshes, picked at random according to their weight."))
	TArray<FCreatureBodySpikeMesh> SpikeMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		ToolTip = "Material of every spike mesh, on all its slots, unless the mesh entry has its own Material. Empty = the meshes' own materials. Must have the Dissolve parameter to disintegrate smoothly."))
	TObjectPtr<UMaterialInterface> SpikeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		ClampMin = "1", Units = "Centimeters", ToolTip = "Distance along the axis between two rows of spikes."))
	float Spacing = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		ClampMin = "1", ToolTip = "Number of spikes in each row."))
	int32 SpikesPerRow = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "No spike is placed closer to the head than this distance along the axis."))
	float HeadClearance = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes", meta = (
		ToolTip = "Seed of the random values. Same seed = same body on the same path. 0 = different every time."))
	int32 Seed = 0;

	// --- Valeurs tirées au hasard pour chaque pique (min / max) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes|Random Ranges", meta = (
		ToolTip = "Angle around the axis, in degrees. 0 = above, 90 = right, 180 = below, 270 = left."))
	FFloatInterval AroundAxisAngle = FFloatInterval(0.f, 360.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes|Random Ranges", meta = (
		ToolTip = "Tilt in degrees. Positive = leans toward the tail, negative = toward the head."))
	FFloatInterval Tilt = FFloatInterval(10.f, 45.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes|Random Ranges", meta = (
		ToolTip = "Rotation of the spike around its own length, in degrees."))
	FFloatInterval Twist = FFloatInterval(0.f, 360.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes|Random Ranges", meta = (
		ToolTip = "Uniform scale of the spike."))
	FFloatInterval Scale = FFloatInterval(0.5f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Spikes|Random Ranges", meta = (
		ToolTip = "Distance between the axis and the base of the spike, in centimeters."))
	FFloatInterval AxisDistance = FFloatInterval(0.f, 15.f);

	// --- Pousse ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Growth", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time for a new spike to grow to its full size. 0 = appears at once."))
	float GrowDuration = 0.3f;

	// --- Désagrégation (retrait de la Créature) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Disintegration", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Duration of the disintegration when the creature is removed. 0 = disappears at once."))
	float DisintegrationDuration = 1.2f;

	// Contrat matériau : paramètre scalaire 0 (intact) → 1 (disparu), sur les piques et la tête
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Disintegration", meta = (
		ToolTip = "Scalar parameter of the spike and head materials, driven from 0 (intact) to 1 (gone). A material without it stays visible until the end."))
	FName DissolveParameter = TEXT("Dissolve");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Disintegration", meta = (
		ToolTip = "If checked, the head disintegrates with the body. Otherwise it vanishes at once."))
	bool bDisintegrateHead = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Disintegration", meta = (
		ToolTip = "Dust effect spawned along the body and on the head when the creature is removed. Empty = no particles."))
	TObjectPtr<UNiagaraSystem> DisintegrationParticles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body|Disintegration", meta = (
		ClampMin = "10", Units = "Centimeters", ToolTip = "Distance along the axis between two dust effects."))
	float ParticlesSpacing = 75.f;
};
