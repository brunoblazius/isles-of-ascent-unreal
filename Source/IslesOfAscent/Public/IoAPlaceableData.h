#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoAPlaceableData.generated.h"

class AIoABuildPiece;
class UIoABoatData;
class UStaticMesh;

/** How a piece lines up when it is placed. Grid pieces use a 2 m world grid. */
UENUM(BlueprintType)
enum class EIoASnap : uint8
{
	/** Anywhere on the ground, any rotation (stations, furniture, campfire). */
	Free,
	/** Centred on a grid cell, on the ground (floors, foundations). */
	Floor,
	/** On a grid cell edge, standing on a floor or the ground (walls, doors). */
	Wall,
	/** Centred on a grid cell, on top of the walls (roofs). */
	Roof,
	/** On the edge of a floor, its top level with the floor and running down and away from it (pivot at the top, the steps go down local -Y). */
	Stairs,
	/** On a cell edge on top of the walls, closing the end of a roof (gables). */
	Gable,
	/** On a cell edge on the floor, in a doorway (door leaves). Shares the spot with the wall around it. */
	Door,
	/** On a grid corner, standing on a floor or the ground (pillars). Its Height is where an upper floor or roof sits. */
	Post,
	/** Centred on a grid cell on top of the walls or pillars around it, or level with an upper floor beside it (second floors, ceilings). */
	Ceiling,
	/** One cell of sloped roof (pivot at the cell centre, level with its low edge, which faces local +Y; it rises Height towards -Y).
	    Sits on the wall under its low edge, or one step up from the slope below it, so slopes stack like stairs. */
	Slope,
	/** Under one end of the sloped tile being aimed at, level with its low edge (half gables). */
	SlopeEnd,
	/** Along the high edge of the sloped tile being aimed at, on top of it (ridge caps). */
	SlopeRidge,
	/** Under the trapdoor being aimed at, from the floor below up to its opening, stretched to fit (hand ladders). */
	Ladder,
	/** Exactly over the piece being aimed at, which must be an OverlayOn piece (handrails on corner stairs). */
	Overlay,
	/** On the sea surface where the view meets it, in water deep enough to float (rafts, boats). */
	Water
};

/** Which tab of the hammer menu a piece is listed under. */
UENUM(BlueprintType)
enum class EIoABuildKit : uint8
{
	Other UMETA(DisplayName = "Outros"),
	Thatch UMETA(DisplayName = "Palha"),
	Wood UMETA(DisplayName = "Madeira")
};

/** What a construction recipe puts in the world and how it snaps. */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoAPlaceableData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Mesh for plain pieces (walls, floors). Pivot at the bottom centre; grid pieces are 2 m wide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Spawned instead of a plain piece when it needs behaviour (workbench, campfire). Its mesh is the preview. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	TSubclassOf<AIoABuildPiece> PieceClass;

	/** Containers (PieceClass = AIoAChest): how many item slots they hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable", meta = (ClampMin = 0))
	int32 StorageSlots = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	EIoASnap Snap = EIoASnap::Free;

	/** Hammer menu tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	EIoABuildKit Kit = EIoABuildKit::Other;

	/** Walls: their height (where a roof sits). Floors: how far above the ground they stand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	float Height = 250.f;

	/** Roofs: cells covered across the slope. Gables: cells covered along the edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable", meta = (ClampMin = 1, ClampMax = 4))
	int32 Span = 1;

	/** Turn added to the snapped direction, for meshes modelled along another axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	float YawOffset = 0.f;

	/** Shift from the snapped spot, in the snapped direction (a door leaf sits on its hinge, beside the middle of the edge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	FVector LocalOffset = FVector::ZeroVector;

	/** Built from the crafting screen (B) instead of the hammer menu, with no tool in hand (campfire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	bool bBuildFromCrafting = false;

	/** Overlay pieces: the piece they go on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable", meta = (EditCondition = "Snap == EIoASnap::Overlay"))
	TObjectPtr<UIoAPlaceableData> OverlayOn = nullptr;

	/** Share of the cost given back when it is taken down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable", meta = (ClampMin = 0, ClampMax = 1))
	float RefundFraction = 0.5f;

	/** Boats (PieceClass AIoABoat): speed, size and deck spots of this kind of boat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placeable")
	TObjectPtr<UIoABoatData> Boat = nullptr;
};
