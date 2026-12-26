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
	virtual bool IsHelmNear(const FVector& Location) const override;
	virtual FVector GetBoardSpot(const ACharacter* Who) const override;

	UPROPERTY(VisibleAnywhere, Category = "Boat")
	TObjectPtr<USceneComponent> Deck;

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Changes when a piece that shapes the boat comes, goes or loads its recipe. */
	uint32 LayoutKey() const;

	TSet<FIntPoint> Cells;
	uint32 BuiltKey = 0;
	float LayoutTimer = 0.f;
	bool bHasHelm = false;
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
