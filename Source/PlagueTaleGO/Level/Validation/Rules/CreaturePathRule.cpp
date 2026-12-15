// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePathRule.h"
#include "PlagueTaleGO/Board/BoardTags.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePlacementSettings.h"
#include "PlagueTaleGO/Level/BoardLayout.h"
#include "PlagueTaleGO/Level/Definitions/BoardNodeType.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"

// Textes affichés à l'utilisateur : en anglais, en LOCTEXT (convention UE pour tout FText affiché)
#define LOCTEXT_NAMESPACE "BoardValidation"

UCreaturePathRule::UCreaturePathRule()
{
	Severity = EBoardValidationSeverity::Error;
	Description = LOCTEXT("CreaturePath_Desc", "Each creature has a valid path: existing neighboring cells, no cell visited twice, detection points on the path.");
}

void UCreaturePathRule::Validate(const FBoardLayout& Layout, TArray<FBoardValidationMessage>& OutMessages) const
{
	for (const FBoardCell& Cell : Layout.Cells)
	{
		for (const FBoardEntityPlacement& Entity : Cell.Entities)
		{
			if (Cast<UCreatureEntityType>(Entity.Type.Get()))
			{
				ValidateCreature(Layout, Cell.Coord, Cast<UCreaturePlacementSettings>(Entity.Settings.Get()), OutMessages);
			}
		}
	}
}

void UCreaturePathRule::ValidateCreature(const FBoardLayout& Layout, FIntPoint Spawn, const UCreaturePlacementSettings* Settings,
	TArray<FBoardValidationMessage>& OutMessages) const
{
	const FText Where = FText::FromString(CoordToString(Spawn));

	// 0. Pas de trajet : rien d'autre à vérifier
	if (!Settings || Settings->Path.IsEmpty())
	{
		Report(OutMessages, FText::Format(LOCTEXT("CreaturePath_Empty",
			"Creature at {0} has no path: fill Path in its settings (DA_Entity_Creature > Settings Class must be Creature Placement Settings)."),
			Where), { Spawn });
		return;
	}
	const TArray<FIntPoint>& Path = Settings->Path;

	// 1. Coordonnées sans case
	TArray<FIntPoint> Missing;
	for (const FIntPoint& Coord : Path)
	{
		if (!Layout.HasCell(Coord))
		{
			Missing.AddUnique(Coord);
		}
	}
	if (Missing.Num() > 0)
	{
		Report(OutMessages, FText::Format(LOCTEXT("CreaturePath_Missing",
			"Creature at {0}: its path goes through grid positions without a cell: {1}."),
			Where, FText::FromString(CoordsToString(Missing))), Missing);
	}

	// 2. Case parcourue deux fois (le spawn compte : il ne fait pas partie du trajet)
	TSet<FIntPoint> Visited;
	Visited.Add(Spawn);
	TArray<FIntPoint> Repeated;
	for (const FIntPoint& Coord : Path)
	{
		if (Visited.Contains(Coord))
		{
			Repeated.AddUnique(Coord);
		}
		Visited.Add(Coord);
	}
	if (Repeated.Num() > 0)
	{
		Report(OutMessages, FText::Format(LOCTEXT("CreaturePath_Repeated",
			"Creature at {0}: its path goes twice through {1}. Its body blocks every cell it leaves, so it cannot come back."),
			Where, FText::FromString(CoordsToString(Repeated))), Repeated);
	}

	// 3. Pas à pas, depuis le spawn : voisines obligatoires, lien conseillé
	TArray<FIntPoint> Jumps;
	TArray<FIntPoint> Unlinked;
	FIntPoint Previous = Spawn;
	for (const FIntPoint& Coord : Path)
	{
		if (!FBoardLink::AreAdjacent(Previous, Coord))
		{
			Jumps.AddUnique(Previous);
			Jumps.AddUnique(Coord);
		}
		else if (!Layout.HasLink(Previous, Coord))
		{
			Unlinked.AddUnique(Previous);
			Unlinked.AddUnique(Coord);
		}
		Previous = Coord;
	}
	if (Jumps.Num() > 0)
	{
		Report(OutMessages, FText::Format(LOCTEXT("CreaturePath_Jump",
			"Creature at {0}: its path jumps between cells that are not neighbors (4 directions, no diagonal, starting from the spawn): {1}."),
			Where, FText::FromString(CoordsToString(Jumps))), Jumps);
	}
	if (Unlinked.Num() > 0)
	{
		ReportWarning(OutMessages, FText::Format(LOCTEXT("CreaturePath_Unlinked",
			"Creature at {0}: its path crosses neighbors without a link: {1}."),
			Where, FText::FromString(CoordsToString(Unlinked))), Unlinked);
	}

	// 4. Cases bloquées sur le trajet
	TArray<FIntPoint> Blocked;
	for (const FIntPoint& Coord : Path)
	{
		const FBoardCell* Cell = Layout.FindCell(Coord);
		if (Cell && Cell->NodeType && Cell->NodeType->HasBehavior(BoardTags::Node_Blocked))
		{
			Blocked.AddUnique(Coord);
		}
	}
	if (Blocked.Num() > 0)
	{
		ReportWarning(OutMessages, FText::Format(LOCTEXT("CreaturePath_Blocked",
			"Creature at {0}: its path goes through blocked cells: {1}."),
			Where, FText::FromString(CoordsToString(Blocked))), Blocked);
	}

	// 5. Points de détection hors du trajet
	TArray<FIntPoint> OffPath;
	for (const FIntPoint& Point : Settings->DetectionPoints)
	{
		if (!Path.Contains(Point))
		{
			OffPath.AddUnique(Point);
		}
	}
	if (OffPath.Num() > 0)
	{
		Report(OutMessages, FText::Format(LOCTEXT("CreaturePath_DetectionOffPath",
			"Creature at {0}: these detection points are not on its path: {1}."),
			Where, FText::FromString(CoordsToString(OffPath))), OffPath);
	}
}

void UCreaturePathRule::ReportWarning(TArray<FBoardValidationMessage>& OutMessages, const FText& Text, const TArray<FIntPoint>& Cells) const
{
	Report(OutMessages, Text, Cells);
	OutMessages.Last().Severity = EBoardValidationSeverity::Warning;
}

#undef LOCTEXT_NAMESPACE
