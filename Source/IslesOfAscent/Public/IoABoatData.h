#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoABoatData.generated.h"

class UIoARecipeData;
class UStaticMesh;

/**
 * How one kind of boat handles and where things sit on its deck (raft, improved raft, canoe...). Referenced by the
 * boat's placeable; every boat uses the same AIoABoat class with these numbers. Spots are in hull units (before
 * HullScale), from the hull pivot; Z is the deck top.
 */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoABoatData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Grows the hull mesh, its size, the deck spots and how far apart the waves are sampled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float HullScale = 1.15f;

	/** Top speed paddling forward (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float MaxSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float Acceleration = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float TurnSpeed = 45.f;

	/** How far the pivot (bottom of the mesh) sits under the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float Draft = 15.f;

	/** Water shallower than this stops it (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float MinDepth = 35.f;

	/** Half length and width of the hull. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector2D HalfSize = FVector2D(195.f, 118.f);

	/** Where the pilot stands, by the steering board. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector PilotSpot = FVector(-145.f, 8.f, 34.f);

	/** The steering board's lashing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector RudderSpot = FVector(-196.f, 35.f, 42.f);

	/** The pilot sits on a bench this high above PilotSpot instead of standing (0 = stands). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat", meta = (ClampMin = 0))
	float SeatHeight = 0.f;

	/** How far the board's handle leans forward, towards the pilot's hand (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float RudderTilt = 36.f;

	/** The board is a paddle: it strokes back and forth this much while under way (deg, 0 = only steers). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float PaddleStroke = 0.f;

	/** Where the on-board chest is opened from (only if the placeable has StorageSlots). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector CargoSpot = FVector::ZeroVector;

	/** Sail that turns on the mast with the wind (none: no sail). Its pivot is on the mast's axis, at SailSpot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	TObjectPtr<UStaticMesh> SailMesh = nullptr;

	/** Where the sail's pivot sits on the hull (hull units, like PilotSpot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector SailSpot = FVector::ZeroVector;

	/** How far the sail swings round the mast to face the wind (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	float SailSwing = 50.f;

	/** Extra top speed with a strong wind right behind (0.15 = +15%); a head wind takes half of it away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	float WindBoost = 0.f;

	/** Recipe that turns this boat, on the water, into the next one (hammer in hand, E). Its placeable is the new boat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UIoARecipeData> UpgradeTo = nullptr;
};
