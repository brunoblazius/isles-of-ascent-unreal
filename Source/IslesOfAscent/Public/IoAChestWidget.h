#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoAChestWidget.generated.h"

class AIoAChest;
class UTextBlock;
class UUniformGridPanel;
struct FIoAItemStack;

/**
 * E on a chest (or a boat's hold): its slots beside the bag. A click moves a stack to the other side; stacks can
 * also be dragged across, and within the bag to reorder it.
 */
UCLASS()
class ISLESOFASCENT_API UIoAChestWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	void SetChest(AIoAChest* InChest);

	AIoAChest* GetChest() const { return Chest.Get(); }

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;
	virtual void NativeDestruct() override;

private:
	void FillGrid(UUniformGridPanel* Grid, const TArray<FIoAItemStack>& Items, int32 Slots, bool bFromChest);

	TWeakObjectPtr<AIoAChest> Chest;
	FDelegateHandle ChestChanged;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChestTitle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ChestCount;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BagCount;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FrameTitle;

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> ChestGrid;

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> BagGrid;
};
