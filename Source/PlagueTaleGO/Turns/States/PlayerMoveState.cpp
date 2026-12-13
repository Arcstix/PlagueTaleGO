// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerMoveState.h"

#include "Engine/Engine.h"

#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"

void UPlayerMoveState::Enter()
{
	if (APlayerPawn* Player = GetOwner()->GetPlayerPawn())
	{
		Player->OnMoveFinished.AddDynamic(this, &UPlayerMoveState::HandleMoveFinished);
	}

	// Feedback : montre au joueur vers quelles cases il peut aller ce tour-ci
	ShowReachableLinks();
}

void UPlayerMoveState::Exit()
{
	HideReachableLinks();

	// Toujours se désabonner : l'ancien état ne doit plus recevoir d'événements
	if (APlayerPawn* Player = GetOwner()->GetPlayerPawn())
	{
		Player->OnMoveFinished.RemoveDynamic(this, &UPlayerMoveState::HandleMoveFinished);
	}
}

bool UPlayerMoveState::HandleIntent(const FPlayerIntent& Intent)
{
	if (bMoveInProgress || Intent.Type != EPlayerIntentType::SelectNode)
	{
		return false;
	}

	APlayerPawn* Player = GetOwner()->GetPlayerPawn();
	if (!Player)
	{
		return false;
	}

	// Le pion doit être exactement sur sa case avant de partir (BeginMove part de la position actuelle)
	Player->StopRefusedShake();

	const EMoveResult Result = Player->RequestMove(Intent.TargetNode);
	UE_LOG(LogPlagueTaleGO, Verbose, TEXT("[PlayerMove] %s -> %s"),
		*GetNameSafe(Intent.TargetNode), *UEnum::GetValueAsString(Result));

	if (Result != EMoveResult::Accepted)
	{
		// Case non voisine, sans lien, occupée, bloquée… : le pion fait un va-et-vient vers elle (demande GP, 11/12/2026)
		if (Intent.TargetNode && Result != EMoveResult::AlreadyMoving)
		{
			Player->PlayRefusedShake(Intent.TargetNode->GetActorLocation());
		}
		return false;
	}

	bMoveInProgress = true;   // on attend la fin de l'animation
	HideReachableLinks();     // le choix est fait : on éteint les liens pendant le déplacement
	return true;
}

void UPlayerMoveState::ShowReachableLinks() const
{
	UBoardSubsystem* BoardSubsystem = GetOwner()->GetBoard();
	APlayerPawn* Player = GetOwner()->GetPlayerPawn();
	ABoard* Board = BoardSubsystem ? BoardSubsystem->GetBoard() : nullptr;
	const ABoardNode* PlayerNode = Player ? Player->GetCurrentNode() : nullptr;
	if (!Board || !PlayerNode)
	{
		return;
	}

	Board->ClearLinkHighlights();

	// Néon blanc désactivé pour le moment (BP_Board > Show Reachable Links)
	if (!Board->ShouldShowReachableLinks())
	{
		return;
	}

	// Les 4 voisines orthogonales. On réutilise CanMovePawn : un lien s'allume exactement
	// quand la case est cliquable (même règle que IsNodeSelectable), sans dupliquer la logique.
	const FIntPoint From = PlayerNode->GetGridCoord();
	int32 LitCount = 0;
	for (uint8 Index = 0; Index < 4; ++Index)
	{
		const FIntPoint To = From + BoardDirection::ToGridOffset(static_cast<EBoardDirection>(Index));
		ABoardNode* Neighbor = BoardSubsystem->GetNodeAt(To);
		if (Neighbor && BoardSubsystem->CanMovePawn(Player, Neighbor) == EMoveResult::Accepted)
		{
			Board->SetLinkHighlighted(From, To, true);
			++LitCount;
		}
	}

	// DEBUG (feedback liens néon) : à repasser en Verbose une fois la feature validée
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[PlayerMove] %d lien(s) accessible(s) allumé(s) depuis (%d, %d)"),
		LitCount, From.X, From.Y);
}

void UPlayerMoveState::HideReachableLinks() const
{
	UBoardSubsystem* BoardSubsystem = GetOwner()->GetBoard();
	if (ABoard* Board = BoardSubsystem ? BoardSubsystem->GetBoard() : nullptr)
	{
		Board->ClearLinkHighlights();
	}
}

bool UPlayerMoveState::IsNodeSelectable(ABoardNode* Node) const
{
	if (bMoveInProgress)
	{
		return false;
	}

	UBoardSubsystem* Board = GetOwner()->GetBoard();
	APlayerPawn* Player = GetOwner()->GetPlayerPawn();
	return Board && Player && Board->CanMovePawn(Player, Node) == EMoveResult::Accepted;
}

void UPlayerMoveState::HandleMoveFinished(ABoardPawn* MovedPawn)
{
	if (bMoveInProgress)
	{
		// DEBUG : position logique du joueur (lue dans le BoardSubsystem)
		if (const ABoardNode* Node = MovedPawn ? MovedPawn->GetCurrentNode() : nullptr)
		{
			const FIntPoint Coord = Node->GetGridCoord();
			UE_LOG(LogPlagueTaleGO, Log, TEXT("[PlayerMove] Joueur sur %s (%d, %d)"),
				*GetNameSafe(Node), Coord.X, Coord.Y);
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
					FString::Printf(TEXT("Joueur sur %s (%d, %d)"), *GetNameSafe(Node), Coord.X, Coord.Y));
			}
		}

		Finish();   // le chef d'orchestre décide de la suite (Victory ou EnemyTurn)
	}
}
