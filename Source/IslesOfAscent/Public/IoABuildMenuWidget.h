#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoABuildMenuWidget.generated.h"

class UIoABuildComponent;
class UUniformGridPanel;

/** Right click with the hammer: cards for every unlocked construction with its cost, plus "Desmontar". */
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

	UPROPERTY(Transient)
	TObjectPtr<UUniformGridPanel> Cards;
};
