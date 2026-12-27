#pragma once

#include "CoreMinimal.h"
#include "IoAChest.h"
#include "IoABoat.generated.h"

class ACharacter;
class USplineMeshComponent;
class UStaticMeshComponent;
class UIoABoatData;
class UIoARecipeData;

/** Where a boat is on the sea: what the server sends to every machine (height and tilt come from the waves locally). */
USTRUCT()
struct FIoABoatState
{
	GENERATED_BODY()

	UPROPERTY()
	FVector2D Position = FVector2D::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	/** cm/s along the bow (negative = backing up). */
	UPROPERTY()
	float Speed = 0.f;

	/** deg/s. */
	UPROPERTY()
	float TurnRate = 0.f;
};

/**
 * A raft or boat placed on the sea with the hammer. It rides the ocean waves on every machine. E boards it as the
 * pilot (WASD paddles and steers, E again steps off onto the deck); anyone else can just walk on it and ride along.
 * The pilot's own machine moves it, so steering feels immediate, and sends the result to the server, which checks
 * it and passes it on. Saved like any built piece.
 */
UCLASS()
class ISLESOFASCENT_API AIoABoat : public AIoAChest
{
	GENERATED_BODY()

public:
	AIoABoat();

	/** Height of the sea surface at Location (with the waves if bWaves); false if there is no ocean. */
	static bool WaterSurfaceAt(const UWorld* World, const FVector& Location, bool bWaves, float& OutZ);

	/** Boat name for prompts (the item it was built from). */
	virtual FText GetDisplayName() const override;

	/** On-board hold: the placeable's StorageSlots (0 = none, the plain raft). */
	virtual int32 GetCapacity() const override;
	virtual FVector GetOpenLocation() const override;
	virtual float GetOpenReach() const override { return 170.f; }

	/** This kind of boat's numbers (from its placeable), or null for a boat placed by hand. */
	virtual const UIoABoatData* GetBoatData() const;

	/** The boat Actor is, or is a built piece of; null for anything else. */
	static AIoABoat* Under(const AActor* Actor);

	/** Whether it can be boarded and sailed. */
	virtual bool IsUsable() const { return IsPlayerBuilt(); }

	/** Deck spot (local) where Who climbs aboard. */
	virtual FVector GetBoardSpot(const ACharacter* Who) const;

	/** What this boat can be improved into on the water (hammer in hand), or null. */
	UIoARecipeData* GetUpgradeRecipe() const;

	/** Server: turns it into the boat of Upgrade in place; riders stay aboard. False if someone is at the paddle. */
	bool ApplyUpgrade(UIoARecipeData* Upgrade);

	ACharacter* GetPilot() const { return Pilot; }

	/** Server: Who takes the paddle (false if someone else already has it). */
	bool Board(ACharacter* Who);

	/** Distance over the water from Location to the hull's outline (0 = over or on the boat). */
	float DistanceTo(const FVector& Location) const;

	/** True if Who is off a boat whose deck is too high to jump on (boat data BoardSpot). */
	bool NeedsToClimb(const ACharacter* Who) const;

	/** True if the helm is within reach of Location, aboard (always on small boats). */
	virtual bool IsHelmNear(const FVector& Location) const;

	/** Held by an anchor: it brakes to a stop and does not answer the helm. */
	virtual bool IsAnchored() const { return false; }

	/** Server: puts Who on the deck of such a boat. */
	void ClimbAboard(ACharacter* Who);

	/** Share of the hull that is broken: 0 = sound, 1 = it sinks. */
	UFUNCTION(BlueprintPure, Category = "Boat")
	float GetHullDamage() const { return HullDamage; }

	UFUNCTION(BlueprintPure, Category = "Boat")
	bool IsSinking() const { return bSinking; }

	/** Server: breaks (or mends, below 0) this share of the hull; it sinks when nothing is left. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Boat")
	void DamageHull(float Share);

	/** Server (loading a world). */
	void SetHullDamage(float Share) { HullDamage = FMath::Clamp(Share, 0.f, 0.99f); }

	/** One hammer blow: how much of the hull it mends and how many materials it takes. */
	void GetRepairStep(float& OutShare, int32& OutCost) const;

	/** Hull squares of a built boat (0 = any other boat). */
	virtual int32 GetSquares() const { return 0; }

	/** Everyone: the hull knocked by a rock (which also shakes whoever is aboard) or by the hammer. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_HullSound(FVector_NetQuantize Where, bool bCrash);

	/** Whether Who stands on it or sails it. */
	bool IsAboard(const ACharacter* Who) const;

	/** Server: the pilot lets go and stands on the deck. */
	void Leave();

	/** Server: where the pilot's machine says the boat is (checked against how far it could have gone). */
	void ReceiveState(const FIoABoatState& InState);

	/** Makes the hull (and its size, waves sampling and deck spot) bigger or smaller. Applied once at BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float HullScale = 1.15f;

	/** Top speed paddling forward (cm/s). Backing up is slower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float MaxSpeed = 450.f;

	/** How fast it gets up to speed and slows down (cm/s²). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float Acceleration = 220.f;

	/** Turning speed (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float TurnSpeed = 45.f;

	/** How far the pivot (the bottom of the mesh) sits under the water surface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float Draft = 15.f;

	/** The boat stops before water shallower than this (it runs aground on the beach). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float MinDepth = 35.f;

	/** Half its length and width before HullScale (the boat data sets it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector2D BaseHalfSize = FVector2D(195.f, 118.f);

	/** Half its length and width as it floats (BaseHalfSize × HullScale), where the waves are sampled to tilt it. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Boat")
	FVector2D HalfSize = FVector2D(195.f, 118.f);

	/** Where the on-board chest is opened from (hull units, like PilotSpot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector CargoSpot = FVector::ZeroVector;

	/** Where the pilot stands, from the pivot (local; Z is the deck top): at the stern, by the rail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector PilotSpot = FVector(-145.f, 8.f, 34.f);

	/** The steering board (remo de governo) through the stern; it swings like a tiller when the pilot turns. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> Rudder;

	/** Where the board pivots (its rope lashing), from the pivot like PilotSpot: at the stern, by the pilot's right hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	FVector RudderSpot = FVector(-196.f, 35.f, 42.f);

	/** How far the handle leans forward, towards the pilot's hand (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float RudderTilt = 36.f;

	/** How far the handle swings to the side at a full turn (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float RudderSwing = 25.f;

	/** Bench height above PilotSpot, for a pilot who sits (0 = stands). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float SeatHeight = 0.f;

	/** How much the board strokes like a paddle while under way (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boat")
	float PaddleStroke = 0.f;

	/** The sail (boat data SailMesh), turned round the mast by the wind on every machine. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> Sail;

	/** Top speed with the wind right now (MaxSpeed and the sail's push or drag). */
	float GetWindSpeed() const;

	/** How well a triangular sail pulls (0-1) with the wind Angle degrees from right behind: best from the side. */
	static float SailPull(float Angle);

	/** True for a sailing boat (triangular sail), which the wind really drives. */
	bool IsSailboat() const { return HeadwindSpeed > 0.f; }

	/** Its name takes "o" instead of "a" in Portuguese. */
	bool HasMasculineName() const;

	/** Wind angle from the bow (0 = right behind) and strength 0-1, both 0 without weather. */
	void WindOnBoat(float& OutAngle, float& OutStrength) const;

	/** The rope from the sail's corner to the pilot's hand, and on to their waist. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<USplineMeshComponent> Sheet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<USplineMeshComponent> SheetTail;

	/** Cloth strip on the masthead, streaming with the wind. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> Pennant;

	/** Small sail before the mast (only some boats). */
	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> Jib;

	/** Steering wheel (only some boats), turned with the boat on every machine. */
	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<UStaticMeshComponent> Wheel;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRecipeApplied() override;

	/** Copies the boat data and applies the hull scale, deck spots and board (idempotent). */
	void ApplyBoatData();

	/** Moves the boat at once, without gliding there (its middle changed). */
	void Recentre(const FVector2D& Position, float Yaw);

	/** Ties the pilot to the boat (or frees them) on this machine. */
	void SeatPilot(ACharacter* Who, bool bSeat);

	float HeadwindSpeed = 0.f;
	float WindBoost = 0.f;

private:

	UFUNCTION()
	void OnRep_Pilot(ACharacter* OldPilot);

	UFUNCTION()
	void OnRep_Net();

	/** The pilot's machine: paddles with the pilot's movement keys. */
	void Steer(float DeltaSeconds);

	/** True if the water at this spot is deep enough to float; otherwise bOutRock says if rock is in the way. */
	bool IsDeepEnough(const FVector2D& At, bool* bOutRock = nullptr) const;

	/** Server: it ran into rock at this speed. */
	void HitRock(float Speed);

	/** Server: what a heavy storm does to the hull. */
	void WeatherHull(float DeltaSeconds);

	/** Server: it goes down for good; everything stored on board is left floating. */
	void Sink();
	void SpillCargo();

	/** Server: tells everyone aboard. */
	void NoticeAboard(const FText& Message) const;

	UFUNCTION()
	void OnRep_Sinking();

	UPROPERTY(Replicated)
	float HullDamage = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Sinking)
	bool bSinking = false;

	float SinkTime = 0.f;
	float LastRockTime = -10.f;
	float OpenSeaTimer = 0.f;
	bool bOpenSea = false;

	/** Turns and moves Local, stopping where the water gets too shallow. */
	void Advance(float DeltaSeconds);

	/** Puts the boat on the waves at its planar state. */
	void Float(float DeltaSeconds);

	/** True on the pilot's own machine. */
	bool IsLocallyPiloted() const;

	UPROPERTY(ReplicatedUsing = OnRep_Pilot)
	TObjectPtr<ACharacter> Pilot = nullptr;

	/** Authoritative state (server) as everyone sees it. */
	UPROPERTY(ReplicatedUsing = OnRep_Net)
	FIoABoatState Net;

	bool bNetReceived = false;
	/** Seconds since Net last changed. */
	float NetAge = 0.f;

	/** This machine's state: simulated by the pilot, smoothed towards Net by everyone else. */
	FIoABoatState Local;

	float SendTimer = 0.f;
	float FloatZ = 0.f;
	FRotator FloatTilt = FRotator::ZeroRotator;
	bool bFloatReady = false;

	/** Swings the steering board with the turn, on every machine. */
	void UpdateRudder(float DeltaSeconds);

	float RudderAngle = 0.f;
	/** Where the paddle is in its stroke (radians), and how hard it paddles (0-1). */
	float StrokePhase = 0.f;
	float StrokeAmount = 0.f;

	/** Turns the sail to the wind, and makes it flutter when the wind comes from ahead. */
	void UpdateSail(float DeltaSeconds);

	/** The same for a triangular sail: its boom swings to leeward round the leaning mast. */
	void UpdateBoom(float DeltaSeconds, float Angle, float Strength);

	/** Lays the rope between the sail's corner, the pilot's left hand and their waist. */
	void UpdateSheet();

	/** Which way the sail bellies, -1 to 1 (0 while it changes sides). */
	float SailSide = 1.f;

	float SailYaw = 0.f;
	float SailSwing = 50.f;
	float SailTime = 0.f;

	/** Every machine: keeps the pilot's hidden mesh in the helm pose (clothing changes set it back). */
	void UpdatePilotPose();

	/** What the pilot's mesh was playing before taking the board. */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> PilotAnimBefore;
};
