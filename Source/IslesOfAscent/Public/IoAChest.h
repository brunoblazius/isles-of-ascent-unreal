#pragma once

#include "CoreMinimal.h"
#include "IoABuildPiece.h"
#include "IoAItemData.h"
#include "IoAChest.generated.h"

DECLARE_MULTICAST_DELEGATE(FIoAChestChanged);

/**
 * A built container (straw or wooden chest). Its slots come from the placeable's StorageSlots; the contents
 * replicate to everyone and are saved with the world. Players move items in and out through their inventory
 * component (server RPCs), so the chest itself needs no owner.
 */
UCLASS()
class ISLESOFASCENT_API AIoAChest : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	const TArray<FIoAItemStack>& GetItems() const { return Items; }

	virtual int32 GetCapacity() const;

	/** Chest name for its screen (the item it was built from). */
	virtual FText GetDisplayName() const;

	/** Where it is opened from, and how close a player must be (0 = the usual interact range). */
	virtual FVector GetOpenLocation() const { return GetActorLocation(); }
	virtual float GetOpenReach() const { return 0.f; }

	/** Server only. Adds as many as fit; returns how many were added. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Chest")
	int32 AddItem(UIoAItemData* Item, int32 Count, float Wear = 0.f);

	/** Server only. Removes up to Count, from the stack at First before any other; returns how many were removed. */
	int32 RemoveItem(const UIoAItemData* Item, int32 Count, int32 First = INDEX_NONE);

	/** Server only (loading a world). */
	void SetItems(const TArray<FIoAItemStack>& InItems);

	/** Fires on every machine when the contents change. */
	FIoAChestChanged OnChanged;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Items();

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FIoAItemStack> Items;
};
