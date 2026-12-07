#include "EnemyTurnState.h"

#include "EngineUtils.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePawn.h"

void UEnemyTurnState::Enter()
{
	Creatures.Reset();
	PendingCreatures.Reset();

	for (TActorIterator<ACreaturePawn> It(GetWorld()); It; ++It)
	{
		Creatures.Add(*It);
	}

	if (Creatures.IsEmpty())
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[EnemyTurn] Aucune Créature : tour passé."));
		Finish();
		return;
	}

	// 1. Toutes attendues, toutes écoutées AVANT d'en lancer une seule
	for (ACreaturePawn* Creature : Creatures)
	{
		PendingCreatures.Add(Creature);
		Creature->OnTurnFinished.AddDynamic(this, &UEnemyTurnState::HandleCreatureTurnFinished);
	}

	// 2. Toutes lancées dans la même image : elles bougent en même temps
	bStarting = true;
	for (ACreaturePawn* Creature : Creatures)
	{
		Creature->StartTurn();
	}
	bStarting = false;

	// 3. Toutes ont fini immédiatement (retirées, bloquées…)
	if (PendingCreatures.IsEmpty())
	{
		Finish();
	}
}

void UEnemyTurnState::Exit()
{
	// Toujours se désabonner : l'ancien état ne doit plus recevoir d'événements
	for (ACreaturePawn* Creature : Creatures)
	{
		if (Creature)
		{
			Creature->OnTurnFinished.RemoveDynamic(this, &UEnemyTurnState::HandleCreatureTurnFinished);
		}
	}
	Creatures.Reset();
	PendingCreatures.Reset();
}

void UEnemyTurnState::HandleCreatureTurnFinished(ACreaturePawn* Creature)
{
	PendingCreatures.Remove(Creature);

	// Pendant le lancement, c'est Enter qui vérifie à la fin
	if (!bStarting && PendingCreatures.IsEmpty())
	{
		Finish();
	}
}
