// Fill out your copyright notice in the Description page of Project Settings.


#include "LightArtefact.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardLightReceiver.h"
#include "PlagueTaleGO/Level/Definitions/BoardItemType.h"

ULightArtefact::ULightArtefact()
{
	// Nature de l'objet : le joueur choisit une direction avant de l'utiliser
	Targeting = EBoardItemTargeting::Direction;
}

TArray<ABoardNode*> ULightArtefact::Use(const FBoardItemUseContext& Context)
{
	if (!Context.Board || !Context.OriginNode)
	{
		return {};
	}
	// Portée réglée dans le Data Asset (UBoardItemType) : illimitée = jusqu'à la dernière case du plateau
	// dans cette direction. Sans Data Asset (objet créé autrement), la portée du Blueprint sert de secours.
	int32 EffectiveRange = Range;
	if (const UBoardItemType* Type = GetItemType())
	{
		EffectiveRange = Type->bUnlimitedRange
			? Context.Board->GetDistanceToBoardEdge(Context.OriginNode, Context.Direction)
			: Type->Range;
	}

	// Le plateau fait le calcul : il est la seule autorité sur la grille
	return Context.Board->GetNodesInDirection(Context.OriginNode, Context.Direction, EffectiveRange, bStopAtGap);
}


void ULightArtefact::ApplyToNode(ABoardNode* Node)
{
	UWorld* World = Node ? Node->GetWorld() : nullptr;
	UBoardSubsystem* Board = World ? World->GetSubsystem<UBoardSubsystem>() : nullptr;
	if (!Board)
	{
		return;
	}

	// Liste copiée : un récepteur peut quitter la case pendant l'appel (Créature retirée)
	const TArray<UObject*> Receivers = Board->GetLightReceiversAt(Node);
	for (UObject* Receiver : Receivers)
	{
		if (IBoardLightReceiver* AsReceiver = Cast<IBoardLightReceiver>(Receiver))
		{
			AsReceiver->OnLitByArtefact(this, Node);
		}
	}
}

float ULightArtefact::PlayFeedback(const FBoardItemUseContext& Context, const TArray<ABoardNode*>& AffectedNodes)
{
	for (ABoardNode* Node : AffectedNodes)
	{
		if (Node)
		{
			Node->PlayHighlightFade(LightFade);
		}
	}
	return LightFade.Duration;
}

void ULightArtefact::StopFeedback(const TArray<ABoardNode*>& AffectedNodes)
{
	for (ABoardNode* Node : AffectedNodes)
	{
		if (Node)
		{
			Node->ClearHighlight();   // interrompt le fondu et rend la couleur normale
		}
	}
}
