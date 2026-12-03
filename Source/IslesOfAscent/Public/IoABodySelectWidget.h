#pragma once

#include "CoreMinimal.h"
#include "IoAScreenWidget.h"
#include "IoABodySelectWidget.generated.h"

class UHorizontalBox;

/** Shown once, when a player has no character yet: a card per playable body; clicking one picks it. */
UCLASS()
class ISLESOFASCENT_API UIoABodySelectWidget : public UIoAScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildTree() override;
	virtual void Refresh() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Cards;
};
