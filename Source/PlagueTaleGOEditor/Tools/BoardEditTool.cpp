#include "BoardEditTool.h"
#include "BoardDraftChange.h"
#include "PlagueTaleGOEditor/PlagueTaleGOEditor.h"
#include "PlagueTaleGO/Entities/Creature/CreaturePlacementSettings.h"
#include "PlagueTaleGOEditor/Definitions/BoardDefinitionRegistry.h"
#include "PlagueTaleGOEditor/Mode/BoardEditorMode.h"
#include "PlagueTaleGOEditor/Mode/BoardLayoutDraft.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Board/ExitDoor.h"
#include "PlagueTaleGO/Level/BoardPlacementSettings.h"
#include "PlagueTaleGO/Level/Definitions/BoardNodeType.h"
#include "PlagueTaleGO/Level/Definitions/BoardEntityType.h"
#include "PlagueTaleGO/Level/Definitions/BoardItemType.h"
#include "InteractiveToolManager.h"
#include "ToolContextInterfaces.h"            // IToolsContextRenderAPI, EToolMessageLevel
#include "BaseBehaviors/ClickDragBehavior.h"
#include "BaseBehaviors/MouseHoverBehavior.h"
#include "SceneManagement.h"                  // FPrimitiveDrawInterface, DrawCircle
#include "Misc/MessageDialog.h"

// Textes affichés à l'utilisateur : en anglais, en LOCTEXT (convention UE pour tout FText affiché)
#define LOCTEXT_NAMESPACE "BoardEditTool"

namespace
{
	// Hauteur de l'aperçu au-dessus du plan du Board (cm), pour ne pas disparaître dans les meshes
	constexpr float PreviewZOffset = 5.f;

	// Zones de visée, en fraction de CellSize autour du centre d'une case :
	// en dessous de CellZone on vise la case ; au-delà, on vise le lien vers la voisine
	// si l'écart perpendiculaire reste sous LinkHalfWidth.
	constexpr double CellZone = 0.3;
	constexpr double LinkHalfWidth = 0.2;

	// Garde-fou : au-delà de cet écart entre deux positions de souris (rayon presque horizontal…),
	// on ignore le déplacement au lieu de créer une longue ligne de cases.
	constexpr int32 MaxStrokeJump = 32;

	// Couleurs de l'aperçu (légende reprise dans l'aide du panneau)
	const FLinearColor ValidColor(0.2f, 0.9f, 0.3f);          // vert : case valide
	const FLinearColor WarningColor(1.f, 0.55f, 0.f);         // orange : avertissement
	const FLinearColor ErrorColor(1.f, 0.1f, 0.1f);           // rouge : erreur (bloque le Submit)
	const FLinearColor RemovedColor(0.45f, 0.45f, 0.45f);     // gris : supprimé au Submit
	const FLinearColor HoverColor(1.f, 0.85f, 0.f);           // jaune : case ou lien visé
	const FLinearColor SelectionColor(0.f, 0.9f, 1.f);        // cyan : case sélectionnée
	const FLinearColor LinkColor(0.9f, 0.9f, 0.9f);           // blanc : lien
	const FLinearColor MissingTypeColor(1.f, 0.f, 1.f);       // magenta : type manquant
	const FLinearColor DetectionPointColor(0.65f, 0.25f, 1.f);   // violet : point de détection d'une Créature
	const FLinearColor DoorColor(1.f, 0.55f, 0.f);              // orange : porte d'une sortie

	// Barre d'une porte : distance au centre de la sortie (hors du cercle d'état, distincte de la porte
	// d'une sortie voisine sur le même lien) et demi-longueur, en fraction de CellSize
	constexpr float DoorOffset = 0.4f;
	constexpr float DoorHalfLength = 0.2f;

	// Rayon du disque central à la couleur du type, en fraction de CellSize (suit le zoom comme le reste de l'aperçu)
	constexpr float TypeDotRadius = 0.07f;

	FText NodeTypeLabel(const UBoardNodeType* Type)
	{
		return Type ? Type->GetDisplayText() : LOCTEXT("NoTypeChosen", "(no type chosen)");
	}

	FText CoordText(FIntPoint Coord)
	{
		return FText::Format(INVTEXT("({0}, {1})"), FText::AsNumber(Coord.X), FText::AsNumber(Coord.Y));
	}

	// Une ligne des listes « Problems » et « Cell Problems » : gravité + message
	FString ProblemLine(const FBoardValidationMessage& Message)
	{
		const FText Line = Message.Severity == EBoardValidationSeverity::Error
			? FText::Format(LOCTEXT("ProblemLine_Error", "Error: {0}"), Message.Text)
			: FText::Format(LOCTEXT("ProblemLine_Warning", "Warning: {0}"), Message.Text);
		return Line.ToString();
	}

	// Copie d'un objet de réglages appartenant à NewOuter (nullptr reste nullptr)
	UBoardPlacementSettings* DuplicateSettings(const UBoardPlacementSettings* Settings, UObject* NewOuter)
	{
		return Settings ? DuplicateObject<UBoardPlacementSettings>(Settings, NewOuter) : nullptr;
	}

	// Une croix au centre d'une case
	void DrawCellCross(FPrimitiveDrawInterface* PDI, const FVector& Center, float HalfSize, const FLinearColor& Color, float Thickness)
	{
		PDI->DrawLine(Center + FVector(-HalfSize, -HalfSize, 0.f), Center + FVector(HalfSize, HalfSize, 0.f), Color, SDPG_Foreground, Thickness);
		PDI->DrawLine(Center + FVector(-HalfSize, HalfSize, 0.f), Center + FVector(HalfSize, -HalfSize, 0.f), Color, SDPG_Foreground, Thickness);
	}

	// Un disque plein à plat. Le PDI ne sait pas remplir une forme sans matériau : on empile des cercles
	// concentriques dont l'épaisseur (en unités monde) recouvre l'espace entre eux.
	void DrawFilledDisc(FPrimitiveDrawInterface* PDI, const FVector& Center, float Radius, const FLinearColor& Color)
	{
		constexpr int32 Rings = 4;
		const float Step = Radius / Rings;
		for (int32 Ring = 0; Ring < Rings; ++Ring)
		{
			DrawCircle(PDI, Center, FVector::ForwardVector, FVector::RightVector, Color, Step * (Ring + 0.5f), 16, SDPG_Foreground, Step * 1.2f);
		}
	}

	// Le contour carré d'une case
	void DrawCellSquare(FPrimitiveDrawInterface* PDI, const FVector& Center, float HalfSize, const FLinearColor& Color, float Thickness)
	{
		const FVector Corners[] = {
			Center + FVector(-HalfSize, -HalfSize, 0.f), Center + FVector(HalfSize, -HalfSize, 0.f),
			Center + FVector(HalfSize, HalfSize, 0.f), Center + FVector(-HalfSize, HalfSize, 0.f) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			PDI->DrawLine(Corners[Index], Corners[(Index + 1) % 4], Color, SDPG_Foreground, Thickness);
		}
	}

	// Une flèche à plat, de Start vers End
	void DrawFlatArrow(FPrimitiveDrawInterface* PDI, const FVector& Start, const FVector& End, const FLinearColor& Color, float HeadSize, float Thickness)
	{
		PDI->DrawLine(Start, End, Color, SDPG_Foreground, Thickness);
		const FVector Dir = (End - Start).GetSafeNormal();
		const FVector Side(-Dir.Y, Dir.X, 0.f);
		PDI->DrawLine(End, End - Dir * HeadSize + Side * HeadSize * 0.6f, Color, SDPG_Foreground, Thickness);
		PDI->DrawLine(End, End - Dir * HeadSize - Side * HeadSize * 0.6f, Color, SDPG_Foreground, Thickness);
	}

	// Un petit losange (objet posé sur une case)
	void DrawDiamond(FPrimitiveDrawInterface* PDI, const FVector& Center, float HalfSize, const FLinearColor& Color, float Thickness)
	{
		const FVector Points[] = {
			Center + FVector(HalfSize, 0.f, 0.f), Center + FVector(0.f, HalfSize, 0.f),
			Center + FVector(-HalfSize, 0.f, 0.f), Center + FVector(0.f, -HalfSize, 0.f) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			PDI->DrawLine(Points[Index], Points[(Index + 1) % 4], Color, SDPG_Foreground, Thickness);
		}
	}
}

// =====================================================================================
// Builder
// =====================================================================================

bool UBoardEditToolBuilder::CanBuildTool(const FToolBuilderState& SceneState) const
{
	return Mode.IsValid() && Mode->GetDraft() && Mode->GetDraft()->GetBoard();
}

UInteractiveTool* UBoardEditToolBuilder::BuildTool(const FToolBuilderState& SceneState) const
{
	UBoardEditTool* Tool = NewObject<UBoardEditTool>(SceneState.ToolManager);
	Tool->Init(Mode.Get());
	return Tool;
}

// =====================================================================================
// Panneaux (boutons)
// =====================================================================================

void UBoardEditToolProperties::Submit()
{
	if (ParentTool.IsValid())
	{
		ParentTool->RequestSubmit();
	}
}

void UBoardEditToolProperties::Revert()
{
	if (ParentTool.IsValid())
	{
		ParentTool->RequestRevert();
	}
}

void UBoardEditToolProperties::NextError()
{
	if (ParentTool.IsValid())
	{
		ParentTool->RequestNextError();
	}
}

void UBoardEditToolProperties::FrameBoard()
{
	if (ParentTool.IsValid())
	{
		ParentTool->RequestFrameBoard();
	}
}

void UBoardCellDetailsProperties::Deselect()
{
	if (ParentTool.IsValid())
	{
		ParentTool->ClearSelection();
	}
}

void UBoardCellDetailsProperties::ToggleCreaturePathEditing()
{
	if (ParentTool.IsValid())
	{
		ParentTool->ToggleCreaturePathEditing();
	}
}

// =====================================================================================
// Outil : mise en place
// =====================================================================================

void UBoardEditTool::Init(UBoardEditorMode* InMode)
{
	Mode = InMode;
}

void UBoardEditTool::Setup()
{
	Super::Setup();

	// Bouton gauche : clic ou glisser. Shift et Ctrl sont suivis pour choisir l'action du tracé.
	UClickDragInputBehavior* DragBehavior = NewObject<UClickDragInputBehavior>(this);
	DragBehavior->Initialize(this);
	DragBehavior->Modifiers.RegisterModifier(ShiftModifierId, FInputDeviceState::IsShiftKeyDown);
	DragBehavior->Modifiers.RegisterModifier(CtrlModifierId, FInputDeviceState::IsCtrlKeyDown);
	AddInputBehavior(DragBehavior);

	// Survol : surbrillance et aide contextuelle
	UMouseHoverBehavior* HoverBehavior = NewObject<UMouseHoverBehavior>(this);
	HoverBehavior->Initialize(this);
	AddInputBehavior(HoverBehavior);

	// Panneau 1/3 : pinceau, brouillon, vue. RestoreProperties reprend les réglages de la dernière
	// utilisation de l'outil (il est relancé après un Échap : le type du pinceau ne doit pas être perdu).
	Properties = NewObject<UBoardEditToolProperties>(this);
	Properties->RestoreProperties(this);
	Properties->ParentTool = this;
	if (!Properties->PaintType)
	{
		Properties->PaintType = FBoardDefinitionRegistry::GetDefaultNodeType();
	}
	AddToolPropertySource(Properties);

	// Panneau 2/3 : case sélectionnée (lignes cachées tant qu'aucune case n'est sélectionnée)
	Details = NewObject<UBoardCellDetailsProperties>(this);
	Details->ParentTool = this;
	Details->NoSelectionHint = LOCTEXT("NoSelectionHint", "No cell selected: click a cell of the board.");
	AddToolPropertySource(Details);

	// Panneau 3/3 : aide
	Help = NewObject<UBoardEditToolHelpProperties>(this);
	Help->HelpText = LOCTEXT("HelpText",
		"Left click on an empty cell: place a cell of the chosen type (it gets selected).\n"
		"Left click on a cell: select it (Selected Cell section: type, entities, items).\n"
		"Left click + drag: draw a path (creates the cells and links them; passing over an existing cell links it).\n"
		"Ctrl + left click (or drag): apply the chosen type to the cells.\n"
		"Shift + left click on a link or a cell: erase it (a cell goes with its links).\n"
		"Shift + left click + drag: erase the hovered cells and their links.\n"
		"Escape: cancel the current stroke, otherwise deselect.\n"
		"Ctrl+Z / Ctrl+Y: undo / redo in the draft.\n"
		"Hold right click + ZQSD (WASD on QWERTY): navigate (usual camera).\n"
		"\n"
		"Player start, enemies: select the cell, then + in Entities.\n"
		"\n"
		"Creature path: select the creature's cell, then Edit Creature Path.\n"
		"  Click a neighbor of the last cell: extend · click the last cell: remove it.\n"
		"  Ctrl + click a path cell: toggle a detection point · Shift + click a path cell: cut the path from there.\n"
		"  Escape (or the button again): stop editing.\n"
		"\n"
		"Preview: green circle = valid cell, orange = warning, red = error (blocks Submit).\n"
		"Center dot = color of the cell type. Arrow = entity (its direction), diamond = item.\n"
		"Arrows in the entity color = creature path, purple ring = detection point.\n"
		"Blue bar across a link of an exit = exit door (levels with a creature only, one per link).\n"
		"Thin square in the type color = modified, not submitted yet.\n"
		"Grey cross or line = removed on Submit. Cyan square = selection, yellow = under the mouse.\n"
		"Nothing is changed in the level before Submit.");
	AddToolPropertySource(Help);

	if (UBoardLayoutDraft* Draft = GetDraft())
	{
		DraftChangedHandle = Draft->OnChanged.AddUObject(this, &UBoardEditTool::HandleDraftChanged);
	}
	UpdatePaintTypeInfo();
	HandleDraftChanged();
	UpdateHoverMessage();
}

void UBoardEditTool::Shutdown(EToolShutdownType ShutdownType)
{
	// Un tracé interrompu par la sortie du mode ne doit pas rester à moitié appliqué
	CancelStroke();

	StopPathEditing();

	// Mémorise les réglages du pinceau pour la prochaine fois (voir RestoreProperties dans Setup)
	if (Properties)
	{
		Properties->SaveProperties(this);
	}

	if (UBoardLayoutDraft* Draft = GetDraft())
	{
		Draft->OnChanged.Remove(DraftChangedHandle);
	}
	GetToolManager()->DisplayMessage(FText::GetEmpty(), EToolMessageLevel::UserNotification);

	Super::Shutdown(ShutdownType);
}

UBoardLayoutDraft* UBoardEditTool::GetDraft() const
{
	return Mode.IsValid() ? Mode->GetDraft() : nullptr;
}

ABoard* UBoardEditTool::GetBoard() const
{
	const UBoardLayoutDraft* Draft = GetDraft();
	return Draft ? Draft->GetBoard() : nullptr;
}

void UBoardEditTool::OnPropertyModified(UObject* PropertySet, FProperty* Property)
{
	// Modification dans « Selected Cell » : l'appliquer au brouillon
	if (PropertySet == Details)
	{
		ApplyDetailsToDraft();
		return;
	}

	// Pinceau : sa description et l'aide contextuelle affichent son type
	UpdatePaintTypeInfo();
	UpdateHoverMessage();
}

// =====================================================================================
// Géométrie
// =====================================================================================

bool UBoardEditTool::RayToPoint(const FVector& Origin, const FVector& Direction, FVector& OutPoint, double& OutDepth) const
{
	const ABoard* Board = GetBoard();
	if (!Board)
	{
		return false;
	}

	// Rayon parallèle au plateau : pas d'intersection
	if (FMath::IsNearlyZero(FVector::DotProduct(Direction, FVector::UpVector)))
	{
		return false;
	}

	const FPlane BoardPlane(Board->GetActorLocation(), FVector::UpVector);
	const FVector Hit = FMath::RayPlaneIntersection(Origin, Direction, BoardPlane);
	if (FVector::DotProduct(Hit - Origin, Direction) < 0.0)
	{
		return false;   // le plan est derrière la caméra
	}

	OutPoint = Hit;
	OutDepth = FVector::Distance(Origin, Hit);
	return true;
}

bool UBoardEditTool::RayToCell(const FInputDeviceRay& Ray, FIntPoint& OutCell, double& OutDepth) const
{
	FVector Point;
	if (!RayToPoint(Ray.WorldRay.Origin, Ray.WorldRay.Direction, Point, OutDepth))
	{
		return false;
	}
	OutCell = GetBoard()->WorldToGrid(Point);
	return true;
}

void UBoardEditTool::HitTest(const FVector& Point, FIntPoint& OutCell, TOptional<FBoardLink>& OutLink) const
{
	OutLink.Reset();
	const ABoard* Board = GetBoard();
	const UBoardLayoutDraft* Draft = GetDraft();
	if (!Board || !Draft)
	{
		return;
	}

	OutCell = Board->WorldToGrid(Point);

	// Position du point par rapport au centre de sa case, en fraction de case (entre -0.5 et 0.5)
	const double Size = FMath::Max(Board->CellSize, 1.f);
	const FVector Local = (Point - Board->GridToWorld(OutCell)) / Size;
	const double AbsX = FMath::Abs(Local.X);
	const double AbsY = FMath::Abs(Local.Y);
	if (FMath::Max(AbsX, AbsY) <= CellZone)
	{
		return;   // près du centre : on vise la case
	}

	// Vers le bord : la voisine dans la direction dominante, si l'on reste dans la largeur du lien
	const bool bAlongX = AbsX >= AbsY;
	const double Perpendicular = bAlongX ? AbsY : AbsX;
	if (Perpendicular > LinkHalfWidth)
	{
		return;
	}
	const FIntPoint Neighbor = OutCell + (bAlongX
		? FIntPoint(Local.X > 0.0 ? 1 : -1, 0)
		: FIntPoint(0, Local.Y > 0.0 ? 1 : -1));

	if (Draft->GetLayout().HasLink(OutCell, Neighbor))
	{
		OutLink = FBoardLink::Make(OutCell, Neighbor);
	}
}

// =====================================================================================
// Modifications ponctuelles
// =====================================================================================

void UBoardEditTool::ApplyDraftEdit(const FText& Description, TFunctionRef<bool(FBoardLayout&)> Edit)
{
	UBoardLayoutDraft* Draft = GetDraft();
	if (!Draft)
	{
		return;
	}

	const FBoardLayout Before = Draft->GetLayout();
	FBoardLayout After = Before;
	if (!Edit(After))
	{
		return;   // rien n'a changé : pas d'étape d'historique
	}

	Draft->SetLayout(After);

	// L'éditeur rejouera Revert (Ctrl+Z) / Apply (Ctrl+Y) sur le brouillon
	GetToolManager()->EmitObjectChange(Draft, MakeUnique<FBoardDraftChange>(Before, After, Description.ToString()), Description);
}

// =====================================================================================
// Tracé (bouton gauche)
// =====================================================================================

FInputRayHit UBoardEditTool::CanBeginClickDragSequence(const FInputDeviceRay& PressPos)
{
	FIntPoint Cell = FIntPoint::ZeroValue;
	double Depth = 0.0;
	return RayToCell(PressPos, Cell, Depth) ? FInputRayHit(static_cast<float>(Depth)) : FInputRayHit();
}

void UBoardEditTool::OnClickPress(const FInputDeviceRay& PressPos)
{
	ResetStroke();

	UBoardLayoutDraft* Draft = GetDraft();
	FVector Point;
	double Depth = 0.0;
	if (!Draft || !RayToPoint(PressPos.WorldRay.Origin, PressPos.WorldRay.Direction, Point, Depth))
	{
		return;
	}

	FIntPoint Cell = FIntPoint::ZeroValue;
	TOptional<FBoardLink> Link;
	HitTest(Point, Cell, Link);

	// Édition du trajet d'une Créature : le clic modifie le trajet, aucun tracé ne démarre
	if (PathEditCell.IsSet())
	{
		HandlePathClick(Cell);
		return;
	}

	// La nature du tracé est fixée à l'appui : Shift = effacer, Ctrl = appliquer le type, sinon tracer
	const EStrokeKind Kind = bShiftDown ? EStrokeKind::Erase : (bCtrlDown ? EStrokeKind::ApplyType : EStrokeKind::Paint);
	const bool bCellExists = Draft->GetLayout().HasCell(Cell);

	// Sans type de pinceau, on peut encore sélectionner une case existante, mais pas en créer
	if (Kind != EStrokeKind::Erase && !(Properties && Properties->PaintType) && !(Kind == EStrokeKind::Paint && bCellExists))
	{
		GetToolManager()->DisplayMessage(LOCTEXT("ChooseType", "Choose a cell type in the panel (Brush > Cell Type)."), EToolMessageLevel::UserWarning);
		return;
	}

	StrokeKind = Kind;
	StrokeStartLayout = Draft->GetLayout();
	StrokeLayout = StrokeStartLayout;
	bStrokeWasDirty = Draft->IsDirty();
	LastStrokeCell = Cell;
	HoveredCell = Cell;
	HoveredLink = Link;

	// Shift : on attend de savoir si c'est un clic (lien ou case visé) ou un glisser (cases survolées)
	if (StrokeKind == EStrokeKind::Erase)
	{
		StrokeStartLink = Link;
		return;
	}

	if (StrokeVisit(Cell))
	{
		PushStrokeToDraft();
	}
}

void UBoardEditTool::OnClickDrag(const FInputDeviceRay& DragPos)
{
	if (!IsStrokeActive())
	{
		return;
	}

	FIntPoint Cell = FIntPoint::ZeroValue;
	double Depth = 0.0;
	if (!RayToCell(DragPos, Cell, Depth) || Cell == LastStrokeCell)
	{
		return;
	}

	const FIntPoint Delta = Cell - LastStrokeCell;
	if (FMath::Abs(Delta.X) + FMath::Abs(Delta.Y) > MaxStrokeJump)
	{
		return;   // saut aberrant (rayon presque horizontal) : ignoré
	}

	// Tracer sans type de pinceau est impossible (on avait seulement le droit de sélectionner)
	if (StrokeKind == EStrokeKind::Paint && !(Properties && Properties->PaintType))
	{
		return;
	}

	bool bChanged = false;

	// Shift + glisser : la case de départ fait partie des cases survolées
	if (StrokeKind == EStrokeKind::Erase && !bStrokeMoved)
	{
		bChanged |= StrokeVisit(LastStrokeCell);
	}

	bStrokeMoved = true;
	HoveredCell = Cell;
	HoveredLink.Reset();

	if (StrokeKind == EStrokeKind::Paint)
	{
		// Chemin de case en case, sans diagonale : on avance d'abord sur l'axe le plus long
		FIntPoint Current = LastStrokeCell;
		while (Current != Cell)
		{
			const FIntPoint Remaining = Cell - Current;
			const FIntPoint Step = FMath::Abs(Remaining.X) >= FMath::Abs(Remaining.Y)
				? FIntPoint(FMath::Sign(Remaining.X), 0)
				: FIntPoint(0, FMath::Sign(Remaining.Y));
			const FIntPoint Next = Current + Step;
			bChanged |= PaintStep(Current, Next);
			Current = Next;
		}
	}
	else
	{
		// Effacer / appliquer le type : seulement les cases réellement survolées
		bChanged |= StrokeVisit(Cell);
	}

	LastStrokeCell = Cell;
	if (bChanged)
	{
		PushStrokeToDraft();
	}
}

void UBoardEditTool::OnClickRelease(const FInputDeviceRay& ReleasePos)
{
	UBoardLayoutDraft* Draft = GetDraft();
	if (StrokeKind == EStrokeKind::None || bStrokeCancelled || !Draft)
	{
		ResetStroke();
		return;
	}

	const EStrokeKind Kind = StrokeKind;
	const bool bWasClick = !bStrokeMoved;
	const FIntPoint ClickedCell = LastStrokeCell;

	// Shift + clic sans bouger : le lien visé est prioritaire, sinon la case
	if (Kind == EStrokeKind::Erase && bWasClick)
	{
		const bool bErased = StrokeStartLink.IsSet()
			? StrokeLayout.RemoveLink(StrokeStartLink->A, StrokeStartLink->B)
			: StrokeLayout.RemoveCell(ClickedCell);
		if (bErased)
		{
			bStrokeChanged = true;
			PushStrokeToDraft();
		}
	}

	// Le tracé complet forme UNE étape d'historique
	if (bStrokeChanged)
	{
		FText Description;
		switch (Kind)
		{
		case EStrokeKind::Erase:
			Description = !bWasClick ? LOCTEXT("Tx_EraseCells", "Board: erase cells")
				: (StrokeStartLink.IsSet() ? LOCTEXT("Tx_EraseLink", "Board: erase a link") : LOCTEXT("Tx_EraseCell", "Board: erase a cell"));
			break;
		case EStrokeKind::ApplyType:
			Description = LOCTEXT("Tx_ApplyType", "Board: apply a type");
			break;
		default:
			Description = !bWasClick ? LOCTEXT("Tx_DrawPath", "Board: draw a path") : LOCTEXT("Tx_PlaceCell", "Board: place a cell");
			break;
		}
		GetToolManager()->EmitObjectChange(Draft, MakeUnique<FBoardDraftChange>(StrokeStartLayout, StrokeLayout, Description.ToString()), Description);
	}

	ResetStroke();

	// Clic simple (sans touche) : sélectionner la case cliquée, qu'elle existait ou vienne d'être posée
	if (Kind == EStrokeKind::Paint && bWasClick)
	{
		SelectCell(ClickedCell);
	}

	UpdateHoverMessage();
}

void UBoardEditTool::OnTerminateDragSequence()
{
	// L'éditeur a interrompu le tracé (perte de focus…) : on l'annule proprement
	CancelStroke();
	ResetStroke();
}

bool UBoardEditTool::ExecuteNestedCancelCommand()
{
	// Échap : d'abord l'édition du trajet
	if (PathEditCell.IsSet())
	{
		StopPathEditing();
		return true;
	}
	
	// Échap : ensuite le tracé en cours, sinon la sélection
	if (IsStrokeActive())
	{
		CancelStroke();
		return true;
	}
	if (SelectedCell.IsSet())
	{
		ClearSelection();
		return true;
	}
	return false;
}

void UBoardEditTool::CancelStroke()
{
	if (!IsStrokeActive())
	{
		return;
	}

	if (bStrokeChanged)
	{
		if (UBoardLayoutDraft* Draft = GetDraft())
		{
			Draft->CancelTo(StrokeStartLayout, bStrokeWasDirty);
		}
	}

	// Les déplacements suivants sont ignorés jusqu'au relâchement du bouton
	bStrokeCancelled = true;
	GetToolManager()->DisplayMessage(LOCTEXT("StrokeCancelled", "Stroke cancelled."), EToolMessageLevel::UserNotification);
}

bool UBoardEditTool::StrokeVisit(FIntPoint Cell)
{
	UBoardNodeType* PaintType = Properties ? Properties->PaintType.Get() : nullptr;
	bool bChanged = false;

	switch (StrokeKind)
	{
	case EStrokeKind::Paint:
		// Départ du tracé : poser la case si elle n'existe pas
		if (PaintType && !StrokeLayout.HasCell(Cell))
		{
			FBoardCell& NewCell = StrokeLayout.AddCell(Cell, PaintType);
			NewCell.NodeSettings = PaintType->CreateSettings(GetDraft());
			bChanged = true;
		}
		break;

	case EStrokeKind::ApplyType:
		if (FBoardCell* Target = StrokeLayout.FindCell(Cell))
		{
			StrokeTouchedCells.Add(Cell);   // retour visuel, même si la case avait déjà ce type
			if (PaintType && Target->NodeType != PaintType)
			{
				Target->NodeType = PaintType;
				// Nouveaux réglages pour le nouveau type (vides si le type n'en a pas)
				Target->NodeSettings = PaintType->CreateSettings(GetDraft());
				bChanged = true;
			}
		}
		break;

	case EStrokeKind::Erase:
		bChanged = StrokeLayout.RemoveCell(Cell);
		break;

	default:
		break;
	}

	bStrokeChanged |= bChanged;
	return bChanged;
}

bool UBoardEditTool::PaintStep(FIntPoint From, FIntPoint To)
{
	UBoardNodeType* PaintType = Properties ? Properties->PaintType.Get() : nullptr;
	bool bChanged = false;

	// Case d'arrivée : créée si besoin (une case existante est simplement reliée)
	if (PaintType && !StrokeLayout.HasCell(To))
	{
		FBoardCell& NewCell = StrokeLayout.AddCell(To, PaintType);
		NewCell.NodeSettings = PaintType->CreateSettings(GetDraft());
		bChanged = true;
	}

	// Lien avec la case précédente (AddLink refuse un lien déjà existant ou invalide)
	bChanged |= StrokeLayout.AddLink(From, To);

	bStrokeChanged |= bChanged;
	return bChanged;
}

void UBoardEditTool::PushStrokeToDraft()
{
	if (UBoardLayoutDraft* Draft = GetDraft())
	{
		Draft->SetLayout(StrokeLayout);
	}
}

void UBoardEditTool::ResetStroke()
{
	StrokeKind = EStrokeKind::None;
	bStrokeChanged = false;
	bStrokeMoved = false;
	bStrokeCancelled = false;
	StrokeStartLink.Reset();
	StrokeTouchedCells.Reset();
}

// =====================================================================================
// Sélection et détails
// =====================================================================================

void UBoardEditTool::SelectCell(FIntPoint Coord)
{
	const UBoardLayoutDraft* Draft = GetDraft();
	if (!Draft || !Draft->GetLayout().HasCell(Coord))
	{
		ClearSelection();
		return;
	}
	SelectedCell = Coord;
	RefreshDetails();
}

void UBoardEditTool::ClearSelection()
{
	StopPathEditing();
	SelectedCell.Reset();
	RefreshDetails();
}

void UBoardEditTool::RefreshDetails(bool bCopyCellData)
{
	const UBoardLayoutDraft* Draft = GetDraft();
	const FBoardCell* Cell = (Draft && SelectedCell.IsSet()) ? Draft->GetLayout().FindCell(SelectedCell.GetValue()) : nullptr;
	if (!Details)
	{
		return;
	}
	if (!Cell)
	{
		// Case effacée, annulée (Ctrl+Z) ou rien de sélectionné : les lignes de la section se cachent
		SelectedCell.Reset();
		Details->bHasSelection = false;
		NotifyOfPropertyChangeByTool(Details);
		return;
	}

	// Copies des réglages : le panneau ne modifie jamais directement le brouillon (tout passe par l'historique)
	if (bCopyCellData)
	{
		Details->Coord = Cell->Coord;
		Details->NodeType = Cell->NodeType;
		Details->TypeDescription = Cell->NodeType ? Cell->NodeType->Description : FText::GetEmpty();
		Details->NodeSettings = DuplicateSettings(Cell->NodeSettings, Details);
		Details->Entities = Cell->Entities;
		for (FBoardEntityPlacement& Entity : Details->Entities)
		{
			Entity.Settings = DuplicateSettings(Entity.Settings, Details);
		}
		Details->Items = Cell->Items;
		for (FBoardItemPlacement& Item : Details->Items)
		{
			Item.Settings = DuplicateSettings(Item.Settings, Details);
		}
		Details->CameraView = Cell->CameraView;
	}

	Details->CellProblems.Reset();
	for (const FBoardValidationMessage& Message : Draft->GetValidation().Messages)
	{
		if (Message.Cells.Contains(Cell->Coord))
		{
			Details->CellProblems.Add(ProblemLine(Message));
		}
	}

	Details->bHasSelection = true;
	NotifyOfPropertyChangeByTool(Details);
}

void UBoardEditTool::FixupDetailsSettings()
{
	// Chaque élément doit avoir exactement un objet de réglages de la classe demandée par son type (ou aucun)
	auto Fix = [this](const UBoardDefinition* Definition, TObjectPtr<UBoardPlacementSettings>& Settings)
	{
		UClass* Wanted = nullptr;
		if (Definition && Definition->SettingsClass && !Definition->SettingsClass->HasAnyClassFlags(CLASS_Abstract))
		{
			Wanted = Definition->SettingsClass.Get();
		}
		if (!Wanted)
		{
			Settings = nullptr;
		}
		else if (!Settings || Settings->GetClass() != Wanted)
		{
			Settings = Definition->CreateSettings(Details);
		}
	};

	Fix(Details->NodeType, Details->NodeSettings);
	for (FBoardEntityPlacement& Entity : Details->Entities)
	{
		Fix(Entity.Type, Entity.Settings);
	}
	for (FBoardItemPlacement& Item : Details->Items)
	{
		Fix(Item.Type, Item.Settings);
	}
}

void UBoardEditTool::ApplyDetailsToDraft()
{
	if (!Details || !SelectedCell.IsSet())
	{
		return;
	}

	FixupDetailsSettings();
	Details->TypeDescription = Details->NodeType ? Details->NodeType->Description : FText::GetEmpty();

	// Pendant l'application, ne pas recharger le panneau depuis le brouillon (l'édition en cours serait perturbée)
	{
		TGuardValue<bool> Guard(bApplyingDetails, true);

		const FIntPoint Coord = SelectedCell.GetValue();
		ApplyDraftEdit(LOCTEXT("Tx_EditCell", "Board: edit a cell"), [this, Coord](FBoardLayout& Layout)
		{
			FBoardCell* Cell = Layout.FindCell(Coord);
			UBoardLayoutDraft* Draft = GetDraft();
			if (!Cell || !Draft)
			{
				return false;
			}

			// Le brouillon garde ses propres copies des réglages
			Cell->NodeType = Details->NodeType;
			Cell->NodeSettings = DuplicateSettings(Details->NodeSettings, Draft);
			Cell->Entities = Details->Entities;
			for (FBoardEntityPlacement& Entity : Cell->Entities)
			{
				Entity.Settings = DuplicateSettings(Entity.Settings, Draft);
			}
			Cell->Items = Details->Items;
			for (FBoardItemPlacement& Item : Cell->Items)
			{
				Item.Settings = DuplicateSettings(Item.Settings, Draft);
			}
			Cell->CameraView = Details->CameraView;
			return true;
		});
	}

	// Problèmes de la case, description du type, réglages créés : le panneau doit les afficher
	// (sans recopier la case : l'utilisateur est en train d'éditer ces valeurs)
	RefreshDetails(/*bCopyCellData*/ false);
}

// =====================================================================================
// Trajet de la Créature
// =====================================================================================

const UCreaturePlacementSettings* UBoardEditTool::FindCreatureSettings(const FBoardLayout& Layout, FIntPoint Coord)
{
	const FBoardCell* Cell = Layout.FindCell(Coord);
	if (!Cell)
	{
		return nullptr;
	}
	for (const FBoardEntityPlacement& Entity : Cell->Entities)
	{
		if (const UCreaturePlacementSettings* Settings = Cast<UCreaturePlacementSettings>(Entity.Settings.Get()))
		{
			return Settings;
		}
	}
	return nullptr;
}

void UBoardEditTool::ToggleCreaturePathEditing()
{
	if (PathEditCell.IsSet())
	{
		StopPathEditing();
		return;
	}

	const UBoardLayoutDraft* Draft = GetDraft();
	if (!Draft || !SelectedCell.IsSet())
	{
		GetToolManager()->DisplayMessage(LOCTEXT("PathNoSelection", "Select the cell of a creature first."), EToolMessageLevel::UserWarning);
		return;
	}
	if (!FindCreatureSettings(Draft->GetLayout(), SelectedCell.GetValue()))
	{
		GetToolManager()->DisplayMessage(LOCTEXT("PathNoCreature",
			"No creature with path settings on this cell (DA_Entity_Creature > Settings Class must be Creature Placement Settings)."),
			EToolMessageLevel::UserWarning);
		return;
	}
	StartPathEditing(SelectedCell.GetValue());
}

void UBoardEditTool::StartPathEditing(FIntPoint SpawnCoord)
{
	PathEditCell = SpawnCoord;
	if (Details)
	{
		Details->bEditingCreaturePath = true;
		Details->PathEditingHint = LOCTEXT("PathEditingHint",
			"Click a neighbor of the last cell: extend the path.\n"
			"Click the last cell: remove it.\n"
			"Ctrl + click a path cell: toggle a detection point.\n"
			"Shift + click a path cell: cut the path from there.\n"
			"Escape or Edit Creature Path: stop.");
		NotifyOfPropertyChangeByTool(Details);
	}
	UpdateHoverMessage();
}

void UBoardEditTool::StopPathEditing()
{
	if (!PathEditCell.IsSet())
	{
		return;
	}
	PathEditCell.Reset();
	if (Details)
	{
		Details->bEditingCreaturePath = false;
		NotifyOfPropertyChangeByTool(Details);
	}
	UpdateHoverMessage();
}

void UBoardEditTool::EditCreaturePath(const FText& Description, TFunctionRef<bool(UCreaturePlacementSettings&)> Edit)
{
	UBoardLayoutDraft* Draft = GetDraft();
	if (!Draft || !PathEditCell.IsSet())
	{
		return;
	}
	const FIntPoint Spawn = PathEditCell.GetValue();

	ApplyDraftEdit(Description, [Draft, Spawn, &Edit](FBoardLayout& Layout)
	{
		FBoardCell* Cell = Layout.FindCell(Spawn);
		if (!Cell)
		{
			return false;
		}
		for (FBoardEntityPlacement& Entity : Cell->Entities)
		{
			const UCreaturePlacementSettings* Old = Cast<UCreaturePlacementSettings>(Entity.Settings.Get());
			if (!Old)
			{
				continue;
			}
			// Copie : l'ancien objet reste intact dans l'état « avant » de l'historique (Ctrl+Z)
			UCreaturePlacementSettings* New = DuplicateObject<UCreaturePlacementSettings>(Old, Draft);
			if (!Edit(*New))
			{
				return false;
			}
			Entity.Settings = New;
			return true;
		}
		return false;
	});
}

void UBoardEditTool::HandlePathClick(FIntPoint Cell)
{
	const UBoardLayoutDraft* Draft = GetDraft();
	const UCreaturePlacementSettings* Settings = (Draft && PathEditCell.IsSet())
		? FindCreatureSettings(Draft->GetLayout(), PathEditCell.GetValue()) : nullptr;
	if (!Settings)
	{
		StopPathEditing();
		return;
	}

	const FIntPoint Spawn = PathEditCell.GetValue();
	const TArray<FIntPoint>& Path = Settings->Path;
	const int32 IndexInPath = Path.IndexOfByKey(Cell);

	auto Warn = [this](const FText& Text)
	{
		GetToolManager()->DisplayMessage(Text, EToolMessageLevel::UserWarning);
	};

	// Ctrl + clic : ajouter / retirer un point de détection
	if (bCtrlDown)
	{
		if (IndexInPath == INDEX_NONE)
		{
			Warn(LOCTEXT("PathDetectionOff", "Ctrl + click a cell of the path to toggle a detection point."));
			return;
		}
		EditCreaturePath(LOCTEXT("Tx_ToggleDetection", "Board: toggle a detection point"), [Cell](UCreaturePlacementSettings& S)
		{
			if (S.DetectionPoints.Remove(Cell) == 0)
			{
				S.DetectionPoints.Add(Cell);
			}
			return true;
		});
		return;
	}

	// Shift + clic : couper le trajet à partir de cette case (comprise)
	if (bShiftDown)
	{
		if (IndexInPath == INDEX_NONE)
		{
			Warn(LOCTEXT("PathCutOff", "Shift + click a cell of the path to cut the path from there."));
			return;
		}
		EditCreaturePath(LOCTEXT("Tx_CutPath", "Board: cut the creature path"), [IndexInPath](UCreaturePlacementSettings& S)
		{
			for (int32 Index = IndexInPath; Index < S.Path.Num(); ++Index)
			{
				S.DetectionPoints.Remove(S.Path[Index]);   // un point de détection ne survit pas à sa case
			}
			S.Path.SetNum(IndexInPath);
			return true;
		});
		return;
	}

	// Clic sur la dernière case : la retirer
	if (Path.Num() > 0 && Cell == Path.Last())
	{
		EditCreaturePath(LOCTEXT("Tx_ShortenPath", "Board: remove the last path cell"), [Cell](UCreaturePlacementSettings& S)
		{
			S.Path.Pop();
			S.DetectionPoints.Remove(Cell);
			return true;
		});
		return;
	}

	// Clic : prolonger le trajet
	const FIntPoint Last = Path.Num() > 0 ? Path.Last() : Spawn;
	if (Cell == Spawn || IndexInPath != INDEX_NONE)
	{
		Warn(LOCTEXT("PathAlreadyUsed", "This cell is already on the path: its body would block it."));
		return;
	}
	if (!FBoardLink::AreAdjacent(Last, Cell))
	{
		Warn(LOCTEXT("PathNotNeighbor", "Click a neighbor of the last cell of the path (4 directions, no diagonal)."));
		return;
	}
	if (!Draft->GetLayout().HasCell(Cell))
	{
		Warn(LOCTEXT("PathNoCell", "There is no cell here: place one first (stop editing the path with Escape)."));
		return;
	}
	EditCreaturePath(LOCTEXT("Tx_ExtendPath", "Board: extend the creature path"), [Cell](UCreaturePlacementSettings& S)
	{
		S.Path.Add(Cell);
		return true;
	});
}

// =====================================================================================
// Survol
// =====================================================================================

FInputRayHit UBoardEditTool::BeginHoverSequenceHitTest(const FInputDeviceRay& PressPos)
{
	FIntPoint Cell = FIntPoint::ZeroValue;
	double Depth = 0.0;
	return RayToCell(PressPos, Cell, Depth) ? FInputRayHit(static_cast<float>(Depth)) : FInputRayHit();
}

void UBoardEditTool::OnBeginHover(const FInputDeviceRay& DevicePos)
{
	OnUpdateHover(DevicePos);
}

bool UBoardEditTool::OnUpdateHover(const FInputDeviceRay& DevicePos)
{
	TOptional<FIntPoint> NewCell;
	TOptional<FBoardLink> NewLink;

	FVector Point;
	double Depth = 0.0;
	if (RayToPoint(DevicePos.WorldRay.Origin, DevicePos.WorldRay.Direction, Point, Depth))
	{
		FIntPoint Cell = FIntPoint::ZeroValue;
		HitTest(Point, Cell, NewLink);
		NewCell = Cell;
	}

	// Ne réécrire l'aide que si la cible change
	if (NewCell != HoveredCell || NewLink != HoveredLink)
	{
		HoveredCell = NewCell;
		HoveredLink = NewLink;
		UpdateHoverMessage();
	}
	return true;   // continuer à suivre le survol
}

void UBoardEditTool::OnEndHover()
{
	HoveredCell.Reset();
	HoveredLink.Reset();
	UpdateHoverMessage();
}

void UBoardEditTool::OnUpdateModifierState(int ModifierID, bool bIsOn)
{
	if (ModifierID == ShiftModifierId)
	{
		bShiftDown = bIsOn;
	}
	else if (ModifierID == CtrlModifierId)
	{
		bCtrlDown = bIsOn;
	}
}

void UBoardEditTool::UpdateHoverMessage()
{
	const UBoardLayoutDraft* Draft = GetDraft();
	const FText PaintName = NodeTypeLabel(Properties ? Properties->PaintType.Get() : nullptr);
	if (PathEditCell.IsSet())
	{
		GetToolManager()->DisplayMessage(LOCTEXT("HoverPath",
			"Editing the creature path — Click a neighbor of the last cell: extend · Click the last cell: remove it · Ctrl + click: detection point · Shift + click: cut · Escape: stop"),
			EToolMessageLevel::UserNotification);
		return;
	}

	FText Message;
	if (!Draft || !HoveredCell.IsSet())
	{
		Message = LOCTEXT("HoverNothing", "Hover the board to see the available actions. Nothing is changed before Submit.");
	}
	else if (HoveredLink.IsSet())
	{
		Message = FText::Format(LOCTEXT("HoverLink", "Link {0} – {1} — Shift + click: erase the link"),
			CoordText(HoveredLink->A), CoordText(HoveredLink->B));
	}
	else if (const FBoardCell* Cell = Draft->GetLayout().FindCell(HoveredCell.GetValue()))
	{
		Message = FText::Format(LOCTEXT("HoverCell", "Cell {0} \"{1}\" — Click: select · Drag: draw from this cell · Ctrl + click: apply \"{2}\" · Shift + click: erase"),
			CoordText(Cell->Coord), NodeTypeLabel(Cell->NodeType), PaintName);
	}
	else
	{
		Message = FText::Format(LOCTEXT("HoverEmpty", "Empty cell {0} — Click: place \"{1}\" · Drag: draw a path"),
			CoordText(HoveredCell.GetValue()), PaintName);
	}

	GetToolManager()->DisplayMessage(Message, EToolMessageLevel::UserNotification);
}

// =====================================================================================
// Panneau
// =====================================================================================

void UBoardEditTool::UpdatePaintTypeInfo()
{
	if (!Properties)
	{
		return;
	}
	const UBoardNodeType* Type = Properties->PaintType;
	Properties->PaintTypeDescription = Type ? Type->Description : LOCTEXT("NoTypeDescription", "No type chosen: cells cannot be placed.");
	Properties->PaintTypeColor = Type ? Type->EditorColor : MissingTypeColor;
	NotifyOfPropertyChangeByTool(Properties);
}

void UBoardEditTool::HandleDraftChanged()
{
	const UBoardLayoutDraft* Draft = GetDraft();
	if (!Properties || !Draft)
	{
		return;
	}

	const FBoardLayout& Layout = Draft->GetLayout();
	const FBoardValidationResult& Validation = Draft->GetValidation();

	Properties->Status = FText::Format(LOCTEXT("DraftStatus", "{0} — {1} cell(s), {2} link(s) — {3} error(s), {4} warning(s)"),
		Draft->IsDirty() ? LOCTEXT("DraftModified", "Modified, not submitted") : LOCTEXT("DraftUpToDate", "Up to date"),
		FText::AsNumber(Layout.Cells.Num()), FText::AsNumber(Layout.Links.Num()),
		FText::AsNumber(Validation.CountErrors()), FText::AsNumber(Validation.CountWarnings())).ToString();

	Properties->Problems.Reset();
	for (const FBoardValidationMessage& Message : Validation.Messages)
	{
		Properties->Problems.Add(ProblemLine(Message));
	}

	// Le panneau ne se rafraîchit pas tout seul quand le code modifie des propriétés : on le prévient
	NotifyOfPropertyChangeByTool(Properties);

	// La case sélectionnée a pu changer (Ctrl+Z, effacement…) : sauf si le changement vient du panneau lui-même
	if (!bApplyingDetails)
	{
		RefreshDetails();
	}

	// La Créature éditée a disparu (case effacée, Ctrl+Z…) : fin de l'édition
	if (PathEditCell.IsSet() && !FindCreatureSettings(Layout, PathEditCell.GetValue()))
	{
		StopPathEditing();
	}
	
	UpdateHoverMessage();
}

void UBoardEditTool::RequestSubmit()
{
	UBoardLayoutDraft* Draft = GetDraft();
	if (!Mode.IsValid() || !Draft)
	{
		return;
	}

	const bool bIgnoreErrors = Properties && Properties->bIgnoreErrors;
	if (Mode->SubmitDraft(bIgnoreErrors))
	{
		GetToolManager()->DisplayMessage(LOCTEXT("Submitted", "Draft submitted: the level is up to date (save the level to keep it)."), EToolMessageLevel::UserNotification);
		return;
	}

	FMessageDialog::Open(EAppMsgType::Ok, FText::Format(
		LOCTEXT("SubmitRefused", "Submit refused: the draft contains {0} error(s):\n\n{1}\n\nUse the \"Next Error\" button to go to the affected cells."),
		FText::AsNumber(Draft->GetValidation().CountErrors()), Draft->GetErrorSummary()));
}

void UBoardEditTool::RequestRevert()
{
	UBoardLayoutDraft* Draft = GetDraft();
	if (!Mode.IsValid() || !Draft || !Draft->IsDirty())
	{
		return;
	}

	const EAppReturnType::Type Answer = FMessageDialog::Open(EAppMsgType::YesNo,
		LOCTEXT("ConfirmRevert", "Discard all unsubmitted changes of the draft?"));
	if (Answer == EAppReturnType::Yes)
	{
		Mode->RevertDraft();
	}
}

void UBoardEditTool::RequestFrameBoard()
{
	if (Mode.IsValid())
	{
		Mode->FrameBoardFromTop();
	}
}

void UBoardEditTool::RequestNextError()
{
	const UBoardLayoutDraft* Draft = GetDraft();
	if (!Mode.IsValid() || !Draft)
	{
		return;
	}

	// Une entrée par (case, message) : erreurs d'abord, puis avertissements. Les messages sans case
	// (ex. « aucune sortie ») ne peuvent pas être montrés sur le plateau : ils restent dans « Problems ».
	struct FProblemSpot
	{
		FIntPoint Coord;
		FText Text;
		bool bIsError;
	};
	TArray<FProblemSpot> Spots;
	for (const EBoardValidationSeverity Severity : { EBoardValidationSeverity::Error, EBoardValidationSeverity::Warning })
	{
		for (const FBoardValidationMessage& Message : Draft->GetValidation().Messages)
		{
			if (Message.Severity != Severity)
			{
				continue;
			}
			for (const FIntPoint& Coord : Message.Cells)
			{
				Spots.Add({ Coord, Message.Text, Severity == EBoardValidationSeverity::Error });
			}
		}
	}

	if (Spots.Num() == 0)
	{
		GetToolManager()->DisplayMessage(LOCTEXT("NoCellProblem", "No problem tied to a cell (see also the \"Problems\" list)."), EToolMessageLevel::UserNotification);
		return;
	}

	const FProblemSpot& Spot = Spots[NextErrorIndex % Spots.Num()];
	NextErrorIndex = (NextErrorIndex + 1) % Spots.Num();

	SelectCell(Spot.Coord);
	Mode->FocusCell(Spot.Coord);
	GetToolManager()->DisplayMessage(FText::Format(
		Spot.bIsError ? LOCTEXT("SpotError", "Error {0}: {1}") : LOCTEXT("SpotWarning", "Warning {0}: {1}"),
		CoordText(Spot.Coord), Spot.Text),
		EToolMessageLevel::UserWarning);
}

// =====================================================================================
// Aperçu
// =====================================================================================

void UBoardEditTool::Render(IToolsContextRenderAPI* RenderAPI)
{
	const UBoardLayoutDraft* Draft = GetDraft();
	const ABoard* Board = GetBoard();
	FPrimitiveDrawInterface* PDI = RenderAPI ? RenderAPI->GetPrimitiveDrawInterface() : nullptr;
	if (!Draft || !Board || !PDI)
	{
		return;
	}

	// Légende (aussi dans l'aide du panneau) :
	// cercle = état de la case (vert valide, orange avertissement, rouge erreur) ; point = couleur du type ;
	// carré fin couleur du type = modifié, pas encore soumis ;
	// croix / trait gris = supprimé au Submit ; carré cyan = sélection ; jaune = sous la souris.
	const FBoardLayout& Layout = Draft->GetLayout();     // ce qu'on édite
	const FBoardLayout& Current = Board->GetLayout();    // ce qui est dans le niveau
	const float Size = Board->CellSize;
	const FVector Lift(0.f, 0.f, PreviewZOffset);

	auto CellCenter = [Board, &Lift](FIntPoint Coord)
	{
		return Board->GridToWorld(Coord) + Lift;
	};

	// 1. Liens du brouillon (jaune si visé)
	for (const FBoardLink& Link : Layout.Links)
	{
		const bool bHovered = HoveredLink.IsSet() && HoveredLink.GetValue() == Link;
		PDI->DrawLine(CellCenter(Link.A), CellCenter(Link.B), bHovered ? HoverColor : LinkColor, SDPG_Foreground, bHovered ? 6.f : 3.f);
	}

	// 2. Liens qui seront supprimés au Submit : gris fin
	for (const FBoardLink& Link : Current.Links)
	{
		if (!Layout.HasLink(Link.A, Link.B))
		{
			PDI->DrawLine(CellCenter(Link.A), CellCenter(Link.B), RemovedColor, SDPG_Foreground, 1.5f);
		}
	}

	// 3. Cases du brouillon : UN cercle d'état + un point de la couleur du type ;
	//    entités : une flèche dans la direction où elles regardent ; objets : un petit losange
	for (const FBoardCell& Cell : Layout.Cells)
	{
		const FVector Center = CellCenter(Cell.Coord);

		const FLinearColor StateColor = Draft->GetErrorCells().Contains(Cell.Coord) ? ErrorColor
			: (Draft->GetWarningCells().Contains(Cell.Coord) ? WarningColor : ValidColor);
		DrawCircle(PDI, Center, FVector::ForwardVector, FVector::RightVector, StateColor, Size * 0.3f, 32, SDPG_Foreground, 4.f);

		const FLinearColor TypeColor = Cell.NodeType ? Cell.NodeType->EditorColor : MissingTypeColor;
		DrawFilledDisc(PDI, Center, Size * TypeDotRadius, TypeColor);

		// Modifiée et pas encore soumise : carré fin à la couleur du type (reste visible après le relâchement)
		if (Draft->GetModifiedCells().Contains(Cell.Coord))
		{
			DrawCellSquare(PDI, Center, Size * 0.38f, TypeColor, 1.5f);
		}

		for (int32 Index = 0; Index < Cell.Entities.Num(); ++Index)
		{
			const FBoardEntityPlacement& Entity = Cell.Entities[Index];
			const FIntPoint Offset = BoardDirection::ToGridOffset(Entity.Facing);
			const FVector Dir(Offset.X, Offset.Y, 0.f);
			// Plusieurs entités : légèrement décalées pour rester lisibles
			const FVector Start = Center + FVector(0.f, 0.f, 2.f * Index);
			const FLinearColor Color = (Entity.Type && Entity.Type->PawnClass) ? Entity.Type->EditorColor : MissingTypeColor;
			DrawFlatArrow(PDI, Start, Start + Dir * Size * 0.22f, Color, Size * 0.08f, 3.f);
		}

		for (int32 Index = 0; Index < Cell.Items.Num(); ++Index)
		{
			const FBoardItemPlacement& Item = Cell.Items[Index];
			const FVector ItemCenter = Center + FVector(-Size * 0.15f, -Size * 0.15f + Index * Size * 0.08f, 0.f);
			const FLinearColor Color = Item.Type ? Item.Type->EditorColor : MissingTypeColor;
			DrawDiamond(PDI, ItemCenter, Size * 0.04f, Color, 2.f);
		}
	}

	// 4. Cases qui seront supprimées au Submit : croix grise
	for (const FBoardCell& Cell : Current.Cells)
	{
		if (!Layout.HasCell(Cell.Coord))
		{
			DrawCellCross(PDI, CellCenter(Cell.Coord), Size * 0.25f, RemovedColor, 3.f);
		}
	}

	// 4 bis. Trajets des Créatures : flèches à la couleur de l'entité, anneau violet = point de détection.
	//        Pendant l'édition, le trajet édité est plus épais et ses prolongements possibles sont encadrés.
	for (const FBoardCell& Cell : Layout.Cells)
	{
		for (const FBoardEntityPlacement& Entity : Cell.Entities)
		{
			const UCreaturePlacementSettings* Settings = Cast<UCreaturePlacementSettings>(Entity.Settings.Get());
			if (!Settings)
			{
				continue;
			}

			const bool bEdited = PathEditCell.IsSet() && PathEditCell.GetValue() == Cell.Coord;
			const FLinearColor Color = Entity.Type ? Entity.Type->EditorColor : MissingTypeColor;
			const FVector PathLift(0.f, 0.f, 3.f);

			FIntPoint Previous = Cell.Coord;
			for (const FIntPoint& Coord : Settings->Path)
			{
				const FVector From = CellCenter(Previous) + PathLift;
				const FVector To = CellCenter(Coord) + PathLift;
				const FVector Dir = (To - From).GetSafeNormal();
				// Raccourcie aux deux bouts pour ne pas cacher les cercles d'état
				DrawFlatArrow(PDI, From + Dir * Size * 0.12f, To - Dir * Size * 0.12f, Color, Size * 0.08f, bEdited ? 4.f : 2.f);
				Previous = Coord;
			}

			for (const FIntPoint& Point : Settings->DetectionPoints)
			{
				DrawCircle(PDI, CellCenter(Point) + PathLift, FVector::ForwardVector, FVector::RightVector,
					DetectionPointColor, Size * 0.4f, 32, SDPG_Foreground, bEdited ? 5.f : 3.f);
			}

			// Prolongements possibles : voisines existantes de la dernière case, pas encore sur le trajet
			if (bEdited)
			{
				const FIntPoint Last = Settings->Path.Num() > 0 ? Settings->Path.Last() : Cell.Coord;
				for (const FIntPoint& Offset : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
				{
					const FIntPoint Next = Last + Offset;
					if (Layout.HasCell(Next) && Next != Cell.Coord && !Settings->Path.Contains(Next))
					{
						DrawCellSquare(PDI, CellCenter(Next), Size * 0.42f, Color, 2.f);
					}
				}
			}
		}
	}

	// 4 ter. Portes des sorties : même règle et même condition qu'en jeu (AExitDoor)
	if (AExitDoor::LayoutHasCreature(Layout))
	{
		for (const FExitDoorPlacement& Door : AExitDoor::ComputePlacements(Layout))
		{
			const FIntPoint Offset = BoardDirection::ToGridOffset(Door.Side);
			const FVector Dir(Offset.X, Offset.Y, 0.f);
			const FVector Across(-Dir.Y, Dir.X, 0.f);
			const FVector DoorCenter = CellCenter(Door.ExitCoord) + Dir * Size * DoorOffset;
			PDI->DrawLine(DoorCenter - Across * Size * DoorHalfLength, DoorCenter + Across * Size * DoorHalfLength,
				DoorColor, SDPG_Foreground, 6.f);
		}
	}

	// 5. Ctrl + glisser : les cases déjà touchées, encadrées de la couleur du type appliqué
	const UBoardNodeType* PaintType = Properties ? Properties->PaintType.Get() : nullptr;
	const FLinearColor PaintColor = PaintType ? PaintType->EditorColor : MissingTypeColor;
	if (StrokeKind == EStrokeKind::ApplyType && !bStrokeCancelled)
	{
		for (const FIntPoint& Coord : StrokeTouchedCells)
		{
			DrawCellSquare(PDI, CellCenter(Coord), Size * 0.4f, PaintColor, 3.f);
		}
	}

	// 6. Case sélectionnée, puis case survolée (sauf si c'est un lien qui est visé).
	//    Pendant Ctrl + glisser, le curseur prend la couleur du type appliqué.
	if (SelectedCell.IsSet())
	{
		DrawCellSquare(PDI, CellCenter(SelectedCell.GetValue()), Size * 0.45f, SelectionColor, 4.f);
	}
	if (HoveredCell.IsSet() && !HoveredLink.IsSet())
	{
		const bool bApplying = StrokeKind == EStrokeKind::ApplyType && !bStrokeCancelled;
		DrawCellSquare(PDI, CellCenter(HoveredCell.GetValue()), Size * 0.5f, bApplying ? PaintColor : HoverColor, bApplying ? 4.f : 2.f);
	}
}

#undef LOCTEXT_NAMESPACE
