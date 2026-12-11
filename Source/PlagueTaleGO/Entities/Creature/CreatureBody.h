#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CreatureBody.generated.h"

class UCreatureBodyStyle;
class ABoardPawn;
class USplineComponent;
class UStaticMeshComponent;
class UMeshComponent;
class UPoseableMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Corps visible de la Créature, créé par UCreatureBodyComponent.
 * Une spline (l'axe) suit la tête pendant chaque pas ; des piques sont posés autour d'elle au fur et à mesure,
 * poussent, puis ne bougent plus. Au retrait de la Créature, le corps et une copie de la tête se désagrègent.
 * Acteur séparé de la Créature : ACreaturePawn::Remove cache la Créature, le corps doit rester visible pendant la désagrégation.
 * Purement visuel, sans collision : le blocage des cases reste géré par ACreaturePawn.
 */
UCLASS()
class PLAGUETALEGO_API ACreatureBody : public AActor
{
	GENERATED_BODY()

public:
	ACreatureBody();

	virtual void Tick(float DeltaSeconds) override;

	// Appelé une fois, juste après la création
	void Setup(UCreatureBodyStyle* InStyle, const ABoardPawn* InHead);

	// Un pas de la tête commence (From et To : centres des cases). bFromHole : premier pas, depuis le trou.
	void AddStep(const FVector& From, const FVector& To, bool bFromHole);

	// Retrait de la Créature : désagrégation du corps et de la tête (HeadMesh : Static ou Skeletal Mesh), puis corps vidé
	void Disintegrate(const UMeshComponent* HeadMesh);

	// Vide le corps tout de suite (réapparition de la Créature)
	void ResetBody();

	UFUNCTION(BlueprintPure, Category = "Creature|Body")
	bool IsDisintegrating() const { return bDisintegrating; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Creature|Body")
	TObjectPtr<USplineComponent> Axis;

	// Remplace la tête, cachée par ACreaturePawn::Remove, le temps de la désagrégation (tête en Static Mesh)
	UPROPERTY(VisibleAnywhere, Category = "Creature|Body")
	TObjectPtr<UStaticMeshComponent> HeadCopy;

	// Même rôle pour une tête en Skeletal Mesh : copie figée dans la pose de l'animation au moment du retrait
	UPROPERTY(VisibleAnywhere, Category = "Creature|Body")
	TObjectPtr<UPoseableMeshComponent> HeadPoseCopy;

	// Un composant par entrée de UCreatureBodyStyle::SpikeMeshes (même index)
	UPROPERTY(VisibleInstanceOnly, Category = "Creature|Body")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SpikeComponents;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature|Body")
	TObjectPtr<UCreatureBodyStyle> Style;

private:
	struct FGrowingSpike
	{
		int32 ComponentIndex = INDEX_NONE;
		int32 InstanceIndex = INDEX_NONE;
		FTransform Target;
		float Age = 0.f;
	};

	void AddAxisPoint(const FVector& Location);
	void SetLastAxisPoint(const FVector& Location);
	void PlaceSpikes();
	void AddSpike(float Distance);
	int32 PickSpikeMesh();
	void UpdateGrowth(float DeltaSeconds);
	void UpdateDisintegration(float DeltaSeconds);
	void SetDissolve(float Value);
	void SpawnDisintegrationParticles(const UMeshComponent* HeadMesh) const;

	// Place Copy sur Source avec de nouveaux matériaux dynamiques (copies de ceux de Source), puis l'affiche
	void ShowHeadCopy(UMeshComponent* Copy, const UMeshComponent* Source);
	void UpdateTickState();

	// Vrai : l'ombre des piques et de la tête est recalculée à chaque image, pour suivre le dissolve
	void SetShadowFollowsDissolve(bool bEnabled);

	TWeakObjectPtr<const ABoardPawn> Head;
	FRandomStream Random;

	// Vrai pendant un pas : le dernier point de l'axe suit la tête jusqu'à StepTarget
	bool bTrackingHead = false;
	FVector StepTarget = FVector::ZeroVector;

	float NextSpikeDistance = 0.f;
	TArray<FGrowingSpike> GrowingSpikes;

	bool bDisintegrating = false;
	float DisintegrationAge = 0.f;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SpikeMaterials;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HeadMaterials;
};
