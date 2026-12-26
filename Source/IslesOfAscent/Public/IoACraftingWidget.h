#pragma once

#include "CoreMinimal.h"
#include "IoAItemData.h"
#include "IoAScreenWidget.h"
#include "IoACraftingWidget.generated.h"

class AIoACraftingStation;
class UHorizontalBox;
class UIoARecipeData;
class UScrollBox;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;

/**
 * Crafting screen, three columns: recipes on the left, the selected recipe in the middle (ingredients with what
 * the bag has / what is needed, how many to make, Fabricar and why it cannot when it cannot) and, at a station,
 * that station's own output on the right (Recolher tudo, take one stack with a click, or drag it to the bag area).
 * Opened with B it lists what is made by hand (results go straight to the bag, no right column);
 * opened at a station (E) it lists that station's recipes and the results wait in that station.
 */
UCLASS()
class ISLESOFASCENT_API UIoACraftingWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	/** Null = crafting by hand. */
	void SetStation(AIoACraftingStation* InStation);

	FName GetStation() const;

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	TArray<UIoARecipeData*> VisibleRecipes() const;
	void BuildTabs();
	void BuildDetail(UIoARecipeData* Recipe);

	/** The thing this station makes over time (bars at the forge, leather at the tannery), or null. Listed before its recipes. */
	class AIoATannery* TimedWork() const;
	void BuildTimedWork(class AIoATannery* Work);

	/** One line of the middle column: icon, name and "have / need". */
	void AddIngredient(UIoAItemData* Item, int32 Have, int32 Need);

	/** "Quantidade  - N + Máx". */
	void AddQuantity(int32 Most);

	/** The timed work is the selected row (what a forge or tannery opens on). */
	bool bTimedWork = true;

	/** How many were being made when the screen was last built. */
	int32 ShownCuring = 0;
	void BuildOutput();

	/** The "Consertar" tab: worn pieces of the bag and the body that are made here. */
	struct FRepairable
	{
		TWeakObjectPtr<UIoAItemData> Item;
		EIoAEquipSlot Slot = EIoAEquipSlot::None;
		int32 Index = INDEX_NONE;
		float Wear = 0.f;
	};
	TArray<FRepairable> Repairables() const;
	void BuildRepairs();

	bool bRepairs = false;
	int32 RepairIndex = 0;
	void UnbindStation();

	/** Unset = "Todas". */
	TOptional<EIoAItemCategory> Category;
	TWeakObjectPtr<UIoARecipeData> Selected;
	int32 Quantity = 1;

	TWeakObjectPtr<AIoACraftingStation> Station;
	FDelegateHandle StationChanged;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	/** Over the list: recipes, or worn pieces on the repair tab. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ListTitle;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RecipeList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Detail;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> OutputColumn;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> OutputDivider;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Output;

	/** "Curtindo 4 peles · próxima em 3:12", updated every frame at a tannery. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CuringText;
};
