#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoABoatData.generated.h"

class UIoARecipeData;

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

	/** Where the on-board chest is opened from (only if the placeable has StorageSlots). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector CargoSpot = FVector::ZeroVector;

	/** Recipe that turns this boat, on the water, into the next one (hammer in hand, E). Its placeable is the new boat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UIoARecipeData> UpgradeTo = nullptr;
};
