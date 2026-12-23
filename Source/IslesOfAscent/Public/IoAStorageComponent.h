#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAItemData.h"
#include "IoAStorageComponent.generated.h"

DECLARE_MULTICAST_DELEGATE(FIoAStorageChanged);

/**
 * A small replicated item store owned by a world actor (the output of a crafting station).
 * The server changes it; every machine gets the contents and OnChanged. Stacks respect each item's MaxStack,
 * and nothing is ever added in part unless the caller asks for it (CanFit first, then AddItem).
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoAStorageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAStorageComponent();

	UFUNCTION(BlueprintPure, Category = "Storage")
	const TArray<FIoAItemStack>& GetItems() const { return Items; }

	UFUNCTION(BlueprintPure, Category = "Storage")
	int32 GetCapacity() const { return FMath::Max(1, Capacity); }

	/** Slots in use. */
	UFUNCTION(BlueprintPure, Category = "Storage")
	int32 GetUsedSlots() const { return Items.Num(); }

	UFUNCTION(BlueprintPure, Category = "Storage")
	bool IsEmpty() const { return Items.IsEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Storage")
	int32 CountItem(const UIoAItemData* Item) const;

	/** How many of Item would still fit (filling partial stacks, then empty slots). */
	int32 SpaceFor(const UIoAItemData* Item) const;

	bool CanFit(const UIoAItemData* Item, int32 Count) const { return Item && Count > 0 && SpaceFor(Item) >= Count; }

	/** Server only. Adds as many as fit; returns how many were added. */
	int32 AddItem(UIoAItemData* Item, int32 Count);

	/** Server only. Removes up to Count; returns how many were removed. */
	int32 RemoveItem(const UIoAItemData* Item, int32 Count);

	/** Server only (loading a world). Stacks that no longer fit are dropped from the end. */
	void SetItems(const TArray<FIoAItemStack>& InItems);

	/** Slots it holds. Set before play (the owner's defaults); stations use 9 (3x3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Storage", meta = (ClampMin = 1))
	int32 Capacity = 9;

	/** Fires on every machine when the contents change. */
	FIoAStorageChanged OnChanged;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Items();

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FIoAItemStack> Items;
};
