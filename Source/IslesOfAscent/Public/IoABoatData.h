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

	/**
	 * Above 0: a triangular sail trailing aft of the mast (a sailing boat) instead of a square one. This is the top
	 * speed straight into the wind; from the side or behind it reaches MaxSpeed, plus WindBoost in a strong wind.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail", meta = (ClampMin = 0))
	float HeadwindSpeed = 0.f;

	/** How far the mast leans aft (deg): the triangular sail swings round it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	float MastLean = 0.f;

	/** The sail's free corner, from its pivot: the sheet (the pilot's rope) is tied there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector SailClew = FVector::ZeroVector;

	/** Rope from the sail's corner to the pilot's left hand, 1 m along +X, bent like a spline (none: no rope). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	TObjectPtr<UStaticMesh> SheetMesh = nullptr;

	/** Where that rope is made fast while nobody sails (hull units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector SheetRest = FVector::ZeroVector;

	/** Block on the rail where the rope goes on to from the pilot's hand (zero: round the waist). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector SheetBlock = FVector::ZeroVector;

	/** Small sail before the mast; it only bellies to the wind's side (none: no such sail). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	TObjectPtr<UStaticMesh> JibMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector JibSpot = FVector::ZeroVector;

	/** Cloth strip on the masthead showing where the wind blows; it streams along +X. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	TObjectPtr<UStaticMesh> PennantMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sail")
	FVector PennantSpot = FVector::ZeroVector;

	/** A hinged rudder with a tiller instead of the loose steering board (its pivot on the hinge, at RudderSpot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UStaticMesh> RudderMesh = nullptr;

	/** Where the hand holds that tiller, from the hinge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector TillerGrip = FVector::ZeroVector;

	/** Steering wheel (its pivot on the hub, turning round X), held with both hands instead of the tiller (none: no wheel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel")
	TObjectPtr<UStaticMesh> WheelMesh = nullptr;

	/** Where its hub sits (hull units). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel")
	FVector WheelSpot = FVector::ZeroVector;

	/** Where the right hand holds it, from the hub; the left hand holds the mirrored place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel")
	FVector WheelGrip = FVector(0.f, 40.f, 15.f);

	/** How far it is turned at a full turn (deg): the hands go with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wheel", meta = (ClampMin = 0, ClampMax = 60))
	float WheelSwing = 40.f;

	/**
	 * Deck spot where whoever comes from the water or a pier climbs aboard (hull units), for a hull too high to jump on.
	 * Zero: boarding goes straight to the helm.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector BoardSpot = FVector::ZeroVector;

	/** How far the handle swings to the side at a full turn (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float RudderSwing = 25.f;

	/** Portuguese article for its name: "do Veleiro" instead of "da Canoa". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	bool bMasculineName = false;

	/** Seconds the hull lasts out at sea in a heavy storm, and how many more each hull square of a built boat adds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 1))
	float StormSeconds = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 0))
	float StormSecondsPerSquare = 0.f;

	/** Share of the hull lost by running into rock at top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 0, ClampMax = 1))
	float RockDamage = 0.25f;

	/** Running into rock slower than this does nothing (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 0))
	float SafeBumpSpeed = 150.f;

	/** What mends the hull with the hammer (any of them, the first one in the bag is used). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull")
	TArray<TObjectPtr<class UIoAItemData>> RepairMaterials;

	/** How many of them a whole repair takes, and how many more per hull square of a built boat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 1))
	int32 RepairUnits = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull", meta = (ClampMin = 0))
	int32 RepairUnitsPerSquare = 0;

	/** Heard when it runs into rock (low) and when it is hammered (one of them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hull")
	TArray<TObjectPtr<class USoundBase>> HullSounds;

	/** Recipe that turns this boat, on the water, into the next one (hammer in hand, E). Its placeable is the new boat. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UIoARecipeData> UpgradeTo = nullptr;
};
