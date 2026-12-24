#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAFishingFloat.generated.h"

class UIoAItemData;
class UStaticMeshComponent;

UENUM()
enum class EIoAFishing : uint8
{
	/** On its way to the water, or floating with nothing on the hook. */
	Waiting,
	/** A fish pulls: the next click lands it. */
	Bite,
	/** Coming back to the angler (with Caught on the hook, if any). */
	Reeling
};

/**
 * The float at the end of a cast fishing line. The server decides when a fish bites and what it is; every machine
 * draws the flight, the bobbing on its own waves and the line up to the rod's tip. It goes away when the angler
 * puts the rod down, walks off, swims, takes the helm or dies. Never saved.
 */
UCLASS()
class ISLESOFASCENT_API AIoAFishingFloat : public AActor
{
	GENERATED_BODY()

public:
	AIoAFishingFloat();

	/**
	 * Where a line cast towards Aim lands: on open sea, within the rod's reach (a farther aim is brought closer).
	 * False when that spot is not water. OutDepth is how deep the sea is there (cm).
	 */
	static bool FindSpot(const AActor* Angler, const UIoAItemData* Rod, const FVector& Aim, FVector& OutSpot, float& OutDepth);

	/** Server: casts Angler's line to Spot. */
	static AIoAFishingFloat* CastLine(APawn* Angler, UIoAItemData* Rod, const FVector& Spot, float Depth);

	/** Server: the angler clicked. Lands the fish if one is biting, otherwise just brings the line in. */
	void Reel();

	bool IsBiting() const { return State == EIoAFishing::Bite; }
	bool IsReeling() const { return State == EIoAFishing::Reeling; }
	/** Still in the air on its way out. */
	bool IsFlying() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_State();

	void SetState(EIoAFishing NewState);
	/** Server: is the angler still able to fish? */
	bool StillFishing() const;
	/** Server: when the next fish bites. */
	void WaitForBite();
	FVector RodTip() const;
	void DrawLine(const FVector& From, const FVector& To);
	void PlayWaterSound(class USoundBase* Sound, float Volume) const;

	UPROPERTY(VisibleAnywhere, Category = "Fishing")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** The catch, hanging from the line while it is reeled in. */
	UPROPERTY(VisibleAnywhere, Category = "Fishing")
	TObjectPtr<UStaticMeshComponent> Fish;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Line;

	UPROPERTY(Replicated)
	TObjectPtr<UIoAItemData> Rod = nullptr;

	UPROPERTY(Replicated)
	TObjectPtr<UIoAItemData> Caught = nullptr;

	UPROPERTY(Replicated)
	FVector_NetQuantize Spot = FVector::ZeroVector;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EIoAFishing State = EIoAFishing::Waiting;

	float Depth = 0.f;
	/** Server: world time of the next change (bite, or the fish getting away). */
	float NextTime = 0.f;
	/** This machine: seconds since the cast and since State changed. */
	float Age = 0.f;
	float StateAge = 0.f;
	bool bLanded = false;
	FVector ReelFrom = FVector::ZeroVector;
};
