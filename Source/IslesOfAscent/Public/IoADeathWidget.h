#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoADeathWidget.generated.h"

class UIoAVitalsComponent;

/** "Você morreu": dims the screen and offers to respawn at the bed (or the start). */
UCLASS()
class ISLESOFASCENT_API UIoADeathWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

public:
	void SetVitals(UIoAVitalsComponent* InVitals) { Vitals = InVitals; }

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	TWeakObjectPtr<UIoAVitalsComponent> Vitals;

	UPROPERTY(Transient)
	TObjectPtr<class UVerticalBox> Box;
};
