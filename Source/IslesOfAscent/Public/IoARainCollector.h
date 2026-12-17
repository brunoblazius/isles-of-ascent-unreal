#pragma once

#include "CoreMinimal.h"
#include "IoABuildPiece.h"
#include "IoARainCollector.generated.h"

/**
 * A rain collector: fills with water while it rains on it (nothing solid above it).
 * E next to it turns the player's empty gourds into full ones (one portion each).
 * The water is replicated and saved with the world (FIoASavedPiece::Amount).
 */
UCLASS()
class ISLESOFASCENT_API AIoARainCollector : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoARainCollector();

	/** Name for prompts (the item it was built from). */
	FText GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Rain Collector")
	int32 GetWater() const { return Water; }

	/** Server: water loaded from the save. */
	void SetWater(int32 Value);

	/** Server: takes up to Wanted portions and returns how many it gave. */
	int32 TakeWater(int32 Wanted);

	/** It is raining and nothing covers it. */
	bool IsCatchingRain() const;

	UPROPERTY(EditAnywhere, Category = "Rain Collector", meta = (ClampMin = 1))
	int32 MaxWater = 10;

	/** Seconds of full rain for one portion. */
	UPROPERTY(EditAnywhere, Category = "Rain Collector", meta = (ClampMin = 1))
	float SecondsPerPortion = 20.f;

	/** Height of the catching surface above the pivot (where the shelter test starts). */
	UPROPERTY(EditAnywhere, Category = "Rain Collector")
	float CatchHeight = 150.f;

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(Replicated)
	int32 Water = 0;

	float Progress = 0.f;
};
