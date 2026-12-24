#include "IoAStorageComponent.h"

#include "Net/UnrealNetwork.h"

UIoAStorageComponent::UIoAStorageComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UIoAStorageComponent::CountItem(const UIoAItemData* Item) const
{
	int32 Total = 0;
	for (const FIoAItemStack& Stack : Items)
	{
		Total += Stack.Item == Item ? Stack.Count : 0;
	}
	return Total;
}

int32 UIoAStorageComponent::SpaceFor(const UIoAItemData* Item) const
{
	if (!Item)
	{
		return 0;
	}
	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	int32 Space = FMath::Max(0, GetCapacity() - Items.Num()) * MaxStack;
	for (const FIoAItemStack& Stack : Items)
	{
		if (Stack.Item == Item)
		{
			Space += FMath::Max(0, MaxStack - Stack.Count);
		}
	}
	return Space;
}

int32 UIoAStorageComponent::AddItem(UIoAItemData* Item, int32 Count)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}
	const int32 MaxStack = FMath::Max(1, Item->MaxStack);
	int32 Left = FMath::Min(Count, SpaceFor(Item));
	const int32 Added = Left;
	for (FIoAItemStack& Stack : Items)
	{
		if (Left > 0 && Stack.Item == Item && Stack.Count < MaxStack)
		{
			const int32 Moved = FMath::Min(Left, MaxStack - Stack.Count);
			Stack.Count += Moved;
			Left -= Moved;
		}
	}
	while (Left > 0 && Items.Num() < GetCapacity())
	{
		const int32 Moved = FMath::Min(Left, MaxStack);
		Items.Add({Item, Moved});
		Left -= Moved;
	}
	if (Added > 0)
	{
		OnRep_Items();
		GetOwner()->ForceNetUpdate();
	}
	return Added;
}

int32 UIoAStorageComponent::RemoveItem(const UIoAItemData* Item, int32 Count)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}
	int32 Left = Count;
	for (int32 Index = Items.Num() - 1; Index >= 0 && Left > 0; --Index)
	{
		if (Items[Index].Item == Item)
		{
			const int32 Taken = FMath::Min(Left, Items[Index].Count);
			Items[Index].Count -= Taken;
			Left -= Taken;
			if (Items[Index].Count <= 0)
			{
				Items.RemoveAt(Index);
			}
		}
	}
	if (Left != Count)
	{
		OnRep_Items();
		GetOwner()->ForceNetUpdate();
	}
	return Count - Left;
}

void UIoAStorageComponent::SetItems(const TArray<FIoAItemStack>& InItems)
{
	Items.Reset();
	for (const FIoAItemStack& Stack : InItems)
	{
		// A stack bigger than the item's limit (the limit changed since the save) is split, not cut.
		int32 Left = Stack.Item ? Stack.Count : 0;
		while (Left > 0 && Items.Num() < GetCapacity())
		{
			const int32 Moved = FMath::Min(Left, FMath::Max(1, Stack.Item->MaxStack));
			Items.Add({Stack.Item, Moved, Stack.Wear});
			Left -= Moved;
		}
	}
	OnRep_Items();
}

void UIoAStorageComponent::OnRep_Items()
{
	OnChanged.Broadcast();
}

void UIoAStorageComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIoAStorageComponent, Items);
}
