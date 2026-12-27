#pragma once

#include "CoreMinimal.h"
#include "IoABoat.h"
#include "IoABuiltBoat.generated.h"

class UIoAPlaceableData;

/**
 * A boat the players put together piece by piece (hull squares, sides, bow, masts, and any house piece on deck).
 * This actor has no look of its own: it floats and sails like every boat, and carries the pieces, which stay ordinary
 * build pieces attached to Deck. Deck is the building grid (cells of Grid cm, z = 0 at the keel); the actor itself is
 * kept at the middle of the hull with +X where the helm looks, so the pieces decide its size and its bow.
 */
UCLASS()
class ISLESOFASCENT_API AIoABuiltBoat : public AIoABoat
{
	GENERATED_BODY()

public:
	AIoABuiltBoat();

	/** Most hull squares in one boat. */
	static constexpr int32 MaxBases = 30;

	/** Side of a hull square, the same as the wood kit's (cm). */
	static constexpr float Grid = 300.f;

	/** Server: an empty boat whose building grid sits at DeckTransform. */
	static AIoABuiltBoat* Start(UWorld* World, const FTransform& DeckTransform);

	/** The built boat this actor belongs to (as one of its pieces), or null. */
	static AIoABuiltBoat* Of(const AActor* Piece);

	/** The building grid in the world. */
	FTransform GetDeckTransform() const;

	/** Server: fixes a piece to the boat, at Relative on the building grid. */
	void Take(AIoABuildPiece* Piece, const FTransform& Relative);

	/** Every piece on board. */
	TArray<AIoABuildPiece*> GetPieces() const;

	/**
	 * Where a boat piece aimed at Aim (building grid) would go. False with the reason if it cannot.
	 */
	bool FindSpot(const UIoAPlaceableData* Placeable, const FVector& Aim, float InYaw, FTransform& OutRelative, FText& OutReason) const;

	/** Whether Piece can come off without leaving others hanging or splitting the hull. */
	bool CanRemove(const AIoABuildPiece* Piece, FText& OutReason) const;

	/** Works out the size, middle, bow and helm from the pieces; the pieces stay where they are in the world. */
	void RebuildLayout();

	virtual const UIoABoatData* GetBoatData() const override;
	virtual FText GetDisplayName() const override { return FText::FromString(TEXT("Barco")); }
	virtual int32 GetCapacity() const override { return 0; }
	virtual bool IsUsable() const override { return Cells.Num() > 0; }
	virtual int32 GetSquares() const override { return Cells.Num(); }
	virtual bool IsHelmNear(const FVector& Location) const override;
	virtual FVector GetBoardSpot(const ACharacter* Who) const override;
	virtual bool IsAnchored() const override { return bAnchored; }

	/** Looks again at the anchors on board (after one is dropped or raised). */
	void RefreshAnchored();

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<USceneComponent> Deck;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Changes when a piece that shapes the boat comes, goes or loads its recipe. */
	uint32 LayoutKey() const;

	TSet<FIntPoint> Cells;
	uint32 BuiltKey = 0;
	float LayoutTimer = 0.f;
	bool bHasHelm = false;
	bool bAnchored = false;
};

/** A mast on a built boat: its sail turns with the wind and its pennant streams, on every machine. */
UCLASS()
class ISLESOFASCENT_API AIoABoatMast : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoABoatMast();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnRecipeApplied() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Build")
	TObjectPtr<UStaticMeshComponent> Cloth;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TObjectPtr<UStaticMeshComponent> Pennant;

	float ClothYaw = 0.f;
	float Side = 1.f;
	float Time = 0.f;
};

/** The windlass on a built boat: E drops its anchor over the side or winds it up. Any anchor down holds the boat. Saved. */
UCLASS()
class ISLESOFASCENT_API AIoABoatAnchor : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoABoatAnchor();
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Boat")
	bool IsDown() const { return bDown; }

	/** Whether the anchor hangs clear of the hull; pointed inboard it has nowhere to go. */
	bool IsClear() const;

	/** Server: drops or raises it. bInstant skips the way down (loaded from a save). */
	void SetDown(bool bInDown, bool bInstant = false);

	/** Where the anchor hangs on the piece, and how far down it goes (cm) and how fast (cm/s). */
	UPROPERTY(EditAnywhere, Category = "Boat")
	FVector HangSpot = FVector(102.f, 0.f, 70.f);

	UPROPERTY(EditAnywhere, Category = "Boat")
	float RopeLength = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Boat")
	float RopeSpeed = 420.f;

protected:
	virtual void BeginPlay() override;
	virtual void OnRecipeApplied() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void ShowRope();

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TObjectPtr<UStaticMeshComponent> Anchor;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TObjectPtr<UStaticMeshComponent> Rope;

	UPROPERTY(Replicated)
	bool bDown = false;

	/** Rope let out now (cm), on each machine. */
	float Out = 0.f;
};

/** A lantern on a post: lights itself at dusk and goes out at dawn, on every machine. Works on land too. */
UCLASS()
class ISLESOFASCENT_API AIoABoatLantern : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoABoatLantern();

	/** Light at night (candelas) and how much of the night must have come before it is lit (0-1). */
	UPROPERTY(EditAnywhere, Category = "Boat")
	float Intensity = 16.f;

	UPROPERTY(EditAnywhere, Category = "Boat")
	float LitFrom = 0.3f;

protected:
	virtual void BeginPlay() override;
	virtual void OnRecipeApplied() override;

private:
	void UpdateLight();

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TObjectPtr<class UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> Glass;

	float GlassGlow = 1.f;
	/** 0 out, 1 lit. */
	float Lit = -1.f;
	FTimerHandle LightTimer;
};
