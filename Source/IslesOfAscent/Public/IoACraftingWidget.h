#pragma once

#include "CoreMinimal.h"
#include "IoAItemData.h"
#include "IoAScreenWidget.h"
#include "IoACraftingWidget.generated.h"

class UHorizontalBox;
class UIoARecipeData;
class UScrollBox;
class UVerticalBox;

/** B screen: category tabs, recipe list and the selected recipe's ingredients with a craft button. */
UCLASS()
class ISLESOFASCENT_API UIoACraftingWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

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

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> RecipeList;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Detail;
};
