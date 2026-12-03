#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoAChestWidget.generated.h"

class AIoAChest;
class UTextBlock;
class UUniformGridPanel;
struct FIoAItemStack;

/** E on a chest: its slots beside the bag; clicking a stack moves it to the other side. */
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
	TObjectPtr<UUniformGridPanel> ChestGrid;

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> BagGrid;
};
