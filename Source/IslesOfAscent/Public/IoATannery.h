#pragma once

#include "CoreMinimal.h"
#include "IoACraftingStation.h"
#include "IoATannery.generated.h"

class UIoAItemData;

/**
 * The tannery: a crafting station (leather clothes) that also cures raw hides into leather over time.
 * Hides go in from the player's bag (E, or the button on its screen); each one cures on its own clock, also while
 * nobody is near, and its leather lands in the station's output store, next to the clothes crafted here.
 * A hide whose leather does not fit waits, cured, until there is room. Clocks are server only and saved.
 * With other items and words it is any station that turns things into others over time (see AIoAForge).
 * Design: Docs/Roupas.md (Curtume e couro), Docs/Ferro.md.
 */
UCLASS()
class ISLESOFASCENT_API AIoATannery : public AIoACraftingStation
{
	GENERATED_BODY()

public:
	AIoATannery();

	/** Item that goes in (raw hide). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	TObjectPtr<UIoAItemData> RawHide;

	/** Item that comes out (leather), one per hide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	TObjectPtr<UIoAItemData> Leather;

	/** How many RawHide each Leather takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery", meta = (ClampMin = 1))
	int32 RawPerBatch = 1;

	/** Also used up by each Leather (the forge's wood), or none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	TObjectPtr<UIoAItemData> Fuel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery", meta = (ClampMin = 0))
	int32 FuelPerBatch = 0;

	/** Words on the screen: "Curtir 3 peles no Curtume", "Curtindo 1 pele", "o couro fica pronto em 4 min". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString Verb = TEXT("Curtir");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString Doing = TEXT("Curtindo");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString One = TEXT("pele");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString Many = TEXT("peles");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString Where = TEXT("no Curtume");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery")
	FString ReadyIn = TEXT("o couro fica pronto");

	/** "1 pele", "3 peles". */
	FString Counted(int32 Count) const { return FString::Printf(TEXT("%d %s"), Count, Count == 1 ? *One : *Many); }

	/** How many can be made from this much (not counting the room left). */
	int32 BatchesFrom(int32 Raw, int32 FuelCount) const;

	/** Seconds one hide takes to cure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery", meta = (ClampMin = 1))
	float CureSeconds = 240.f;

	/** Hides it cures at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tannery", meta = (ClampMin = 1))
	int32 Capacity = 10;

	UFUNCTION(BlueprintPure, Category = "Tannery")
	int32 GetCuring() const { return Curing; }

	/** Whole seconds until the next hide is ready (0 when none is curing). */
	UFUNCTION(BlueprintPure, Category = "Tannery")
	int32 GetSecondsToNext() const { return SecondsToNext; }

	/** Room left for more hides. */
	int32 GetFree() const { return FMath::Max(0, Capacity - Curing); }

	/** Server: puts up to Count hides in to cure; returns how many went in. */
	int32 AddHides(int32 Count);

	/** Server: takes every curing hide back out (the station is being taken down); returns how many. */
	int32 TakeHidesBack();

	/** Server: seconds left of each curing hide, for the save. */
	const TArray<float>& GetTimers() const { return Timers; }

	/** Server: clocks loaded from the save. */
	void SetTimers(const TArray<float>& InTimers);

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void Publish();

	/** Seconds left of each curing hide (server only). */
	TArray<float> Timers;

	UPROPERTY(Replicated)
	int32 Curing = 0;

	UPROPERTY(Replicated)
	int32 SecondsToNext = 0;
};
