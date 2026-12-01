#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoATechTreeWidget.generated.h"

class UCanvasPanel;
class USizeBox;
class UHorizontalBox;
class UIoARecipeData;
class UTextBlock;
class UVerticalBox;

/**
 * K screen: tier tabs, the selected tier's recipes laid out by section (Ferramentas, Vestuário, Materiais)
 * and prerequisite depth with connector lines, and a detail panel to spend knowledge on an unlock.
 */
UCLASS()
class ISLESOFASCENT_API UIoATechTreeWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	void BuildTabs();
	void BuildGraph();
	void BuildLockedTier();
	void BuildDetail(UIoARecipeData* Recipe);

	int32 Tier = 1;
	TWeakObjectPtr<UIoARecipeData> Selected;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Points;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Graph;

	/** Gives the graph its height inside the scroll box (a canvas has no size of its own). */
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> GraphSize;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Detail;
};
