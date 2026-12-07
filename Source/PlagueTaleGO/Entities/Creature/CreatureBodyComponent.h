#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CreatureTypes.h"
#include "CreatureBodyComponent.generated.h"

class ACreatureBody;
class ACreaturePawn;
class ABoardPawn;
class ABoardNode;
class UCreatureBodyStyle;

/**
 * Relie une Créature à son corps visible : crée l'ACreatureBody au BeginPlay, lui transmet chaque pas
 * (UBoardSubsystem::OnPawnMoved) et les changements d'état de vie (désagrégation au retrait, corps vidé à la réapparition).
 * N'agit que sur le visuel : ne lit ni ne modifie aucune règle de la Créature.
 */
UCLASS(ClassGroup = (Creature), meta = (BlueprintSpawnableComponent))
class PLAGUETALEGO_API UCreatureBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCreatureBodyComponent();

	UFUNCTION(BlueprintPure, Category = "Creature|Body")
	ACreatureBody* GetBody() const { return Body; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Creature|Body", meta = (
		ToolTip = "Look of the body (Creature Body Style data asset). Empty = no body is shown, the cells are still blocked."))
	TObjectPtr<UCreatureBodyStyle> Style;

	UPROPERTY(EditDefaultsOnly, Category = "Creature|Body", meta = (
		ToolTip = "Actor that builds the body. Change it only to use a child class."))
	TSubclassOf<ACreatureBody> BodyClass;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature|Body")
	TObjectPtr<ACreatureBody> Body;

private:
	UFUNCTION()
	void HandlePawnMoved(ABoardPawn* MovedPawn, ABoardNode* FromNode, ABoardNode* ToNode);

	UFUNCTION()
	void HandleLifeStateChanged(ACreaturePawn* Creature, ECreatureLifeState NewState);

	ACreaturePawn* GetCreature() const;

	// Seul le passage Active → retirée désagrège : Waiting → Gone (spawn neutralisé pendant l'attente) ne rejoue rien
	ECreatureLifeState PreviousLifeState = ECreatureLifeState::Active;
};
