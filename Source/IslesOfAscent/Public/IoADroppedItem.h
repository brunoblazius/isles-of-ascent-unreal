#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAItemData.h"
#include "IoADroppedItem.generated.h"

class UStaticMeshComponent;

/**
 * A stack a player threw out of the bag. It lies on the ground (tools and weapons as themselves, anything else in a
 * cloth bundle), rides on a boat's deck or floats on the sea, until someone picks it up with E. The server moves it
 * and it is saved with the world.
 */
UCLASS()
class ISLESOFASCENT_API AIoADroppedItem : public AActor
{
	GENERATED_BODY()

public:
	AIoADroppedItem();

	/** Server: throws Count of Item from Thrower's hands to just in front of it (joining an equal pile there). */
	static AIoADroppedItem* Throw(AActor* Thrower, UIoAItemData* Item, int32 Count, float Wear = 0.f);

	/** Server (loading a world): puts a stack back where it was. */
	static AIoADroppedItem* Place(UWorld* World, UIoAItemData* Item, int32 Count, const FTransform& Where, float Wear = 0.f);

	UIoAItemData* GetItem() const { return Stack.Item; }
	int32 GetCount() const { return Stack.Count; }
	float GetWear() const { return Stack.Wear; }

	/** Server: takes Count away; the pile goes when it is empty. */
	void Take(int32 Count);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Stack();

	/** Server, now and then: down to whatever is under it (a floor taken away, the sea, a boat's deck). */
	void Settle();

	void SettleTimer();

	/** Lays the mesh on the ground: flat for long things. */
	void UpdateLook();

	UPROPERTY(VisibleAnywhere, Category = "Item")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_Stack)
	FIoAItemStack Stack;

	/** Where it was thrown from, while the throw is fresh (every machine shows the arc); zero afterwards. */
	UPROPERTY(Replicated)
	FVector_NetQuantize ThrownFrom = FVector::ZeroVector;

	/** On the sea: every machine moves it with the waves. */
	UPROPERTY(Replicated)
	bool bFloating = false;

	/** Mesh offset that puts its lowest point on the ground. */
	FVector Rest = FVector::ZeroVector;

	float FlightTime = -1.f;
	FTimerHandle Timer;
};
