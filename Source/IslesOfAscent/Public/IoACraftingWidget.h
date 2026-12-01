#pragma once

#include "CoreMinimal.h"
#include "IoAItemData.h"
#include "IoAScreenWidget.h"
#include "IoACraftingWidget.generated.h"

class UHorizontalBox;
class UIoARecipeData;
class UScrollBox;
class UVerticalBox;

/** Crafting screen: category tabs, recipe list and the selected recipe's ingredients with a craft button.
 *  Opened with B it lists what is made by hand; opened at a station (E) it lists that station's recipes. */
UCLASS()
class ISLESOFASCENT_API UIoACraftingWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	/** None = crafting by hand. */
	void SetStation(FName InStationId, const FText& InStationName);

	FName GetStation() const { return StationId; }

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	TArray<UIoARecipeData*> VisibleRecipes() const;
	void BuildTabs();
	void BuildDetail(UIoARecipeData* Recipe);

	/** Unset = "Todos". */
	TOptional<EIoAItemCategory> Category;
	TWeakObjectPtr<UIoARecipeData> Selected;

	FName StationId;
	FText StationName;

	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> StationLabel;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RecipeList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Detail;
};
