#pragma once

#include "CoreMinimal.h"
#include "IoAPlaceableData.h"
#include "IoAScreenWidget.h"
#include "IoABuildMenuWidget.generated.h"

class UHorizontalBox;
class UIoABuildComponent;
class UUniformGridPanel;

/**
 * Right click with the hammer: a tab per kit (Palha, Madeira, Outros), each with cards for its unlocked constructions
 * and the kit pieces in the bag, plus "Desmontar".
 */
UCLASS()
class ISLESOFASCENT_API UIoABuildMenuWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	void SetBuilder(UIoABuildComponent* InBuilder) { Builder = InBuilder; }

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	TWeakObjectPtr<UIoABuildComponent> Builder;

	/** The tab being shown; kept between openings. */
	EIoABuildKit Tab = EIoABuildKit::Thatch;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Tabs;

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> Cards;

	/** Under the cards: where the dim pieces are made. */
	UPROPERTY(Transient)
	TObjectPtr<class UTextBlock> Hint;
};
