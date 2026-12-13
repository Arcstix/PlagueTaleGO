// Fill out your copyright notice in the Description page of Project Settings.


#include "BoardItem.h"
#include "PlagueTaleGO/Board/BoardNode.h"

namespace
{
	// Colore toutes les cases d'une direction
	void SetOptionNodesHighlight(const FBoardDirectionOption& Option, const FLinearColor& Color)
	{
		for (ABoardNode* Node : Option.Nodes)
		{
			if (Node)
			{
				Node->SetHighlight(Color, 1.f);
			}
		}
	}
}

void UBoardItem::ShowDirectionPreview(const FBoardItemUseContext& Context, const TArray<FBoardDirectionOption>& Options)
{
	for (const FBoardDirectionOption& Option : Options)
	{
		SetOptionNodesHighlight(Option, SelectableColor);
	}
}

void UBoardItem::SetPreviewHoveredOption(const TArray<FBoardDirectionOption>& Options, int32 PreviousIndex, int32 NewIndex)
{
	// L'ancienne direction reprend la couleur sélectionnable, la nouvelle s'illumine
	if (Options.IsValidIndex(PreviousIndex))
	{
		SetOptionNodesHighlight(Options[PreviousIndex], SelectableColor);
	}
	if (Options.IsValidIndex(NewIndex))
	{
		SetOptionNodesHighlight(Options[NewIndex], HoverColor);
	}
}

void UBoardItem::HideDirectionPreview(const TArray<FBoardDirectionOption>& Options)
{
	for (const FBoardDirectionOption& Option : Options)
	{
		for (ABoardNode* Node : Option.Nodes)
		{
			if (Node)
			{
				Node->ClearHighlight();
			}
		}
	}
}

TArray<ABoardNode*> UBoardItem::Use(const FBoardItemUseContext& Context)
{
	// Base abstraite : aucun effet. Les objets concrets (ex. UDirectionalItem) surchargent cette fonction.
	return {};
}

TArray<FBoardDirectionOption> UBoardItem::GetDirectionOptions(const FBoardItemUseContext& BaseContext)
{
	TArray<FBoardDirectionOption> Options;
	if (Targeting != EBoardItemTargeting::Direction)
	{
		return Options;
	}

	static const EBoardDirection AllDirections[] =
	{
		EBoardDirection::North, EBoardDirection::East, EBoardDirection::South, EBoardDirection::West
	};

	for (const EBoardDirection Direction : AllDirections)
	{
		FBoardItemUseContext Context = BaseContext;
		Context.Direction = Direction;

		// Use() ne modifie rien : on peut l'appeler pour « essayer » chaque direction
		const TArray<ABoardNode*> Nodes = Use(Context);
		if (Nodes.Num() == 0)
		{
			continue;   // direction sans case dans la portée : pas un choix valide
		}

		FBoardDirectionOption& Option = Options.AddDefaulted_GetRef();
		Option.Direction = Direction;
		for (ABoardNode* Node : Nodes)
		{
			Option.Nodes.Add(Node);
		}
	}

	return Options;
}

bool UBoardItem::FindDirectionOfNode(const TArray<FBoardDirectionOption>& Options, const ABoardNode* Node,
	EBoardDirection& OutDirection)
{
	if (!Node)
	{
		return false;
	}

	for (const FBoardDirectionOption& Option : Options)
	{
		if (Option.Nodes.Contains(Node))
		{
			OutDirection = Option.Direction;
			return true;
		}
	}
	return false;
}
