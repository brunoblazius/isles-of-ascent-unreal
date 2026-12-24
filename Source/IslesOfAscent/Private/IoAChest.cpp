#include "IoAChest.h"

#include "IoAPlaceableData.h"
#include "IoARecipeData.h"
#include "Net/UnrealNetwork.h"

int32 AIoAChest::GetCapacity() const
{
	const UIoARecipeData* Built = GetRecipe();
	const UIoAPlaceableData* Placeable = Built ? Built->Placeable.Get() : nullptr;
	return Placeable ? FMath::Max(1, Placeable->StorageSlots) : 12;
}

FText AIoAChest::GetDisplayName() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Result && !Built->Result->DisplayName.IsEmpty() ? Built->Result->DisplayName : FText::FromString(TEXT("Baú"));
}

int32 AIoAChest::AddItem(UIoAItemData* Item, int32 Count, float Wear)
{
	if (!HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}
	int32 Left = Count;
	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	for (FIoAItemStack& Stack : Items)
	{
		if (Stack.Item == Item && Stack.Count < MaxStack && Stack.Wear == Wear)
		{
			const int32 Moved = FMath::Min(Left, MaxStack - Stack.Count);
			Stack.Count += Moved;
			Left -= Moved;
			if (Left == 0)
			{
				break;
			}
		}
	}
	while (Left > 0 && Items.Num() < GetCapacity())
	{
		const int32 Moved = FMath::Min(Left, MaxStack);
		Items.Add({Item, Moved, Wear});
		Left -= Moved;
	}
	OnRep_Items();
	return Count - Left;
}

int32 AIoAChest::RemoveItem(const UIoAItemData* Item, int32 Count, int32 First)
{
	if (!HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}
	int32 Left = Count;
	if (Items.IsValidIndex(First) && Items[First].Item == Item)
	{
		const int32 Taken = FMath::Min(Left, Items[First].Count);
		Items[First].Count -= Taken;
		Left -= Taken;
		if (Items[First].Count == 0)
		{
			Items.RemoveAt(First);
		}
	}
	for (int32 Index = Items.Num() - 1; Index >= 0 && Left > 0; --Index)
	{
		if (Items[Index].Item == Item)
		{
			const int32 Taken = FMath::Min(Left, Items[Index].Count);
			Items[Index].Count -= Taken;
			Left -= Taken;
			if (Items[Index].Count == 0)
			{
				Items.RemoveAt(Index);
			}
		}
	}
	OnRep_Items();
	return Count - Left;
}

void AIoAChest::SetItems(const TArray<FIoAItemStack>& InItems)
{
	Items = InItems;
	OnRep_Items();
}

void AIoAChest::OnRep_Items()
{
	OnChanged.Broadcast();
}

void AIoAChest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAChest, Items);
}
