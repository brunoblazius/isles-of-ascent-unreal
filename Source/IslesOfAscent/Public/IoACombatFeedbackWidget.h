#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "IoACombatFeedbackWidget.generated.h"

/**
 * Painted over the world, under the HUD: the health bar of every animal hit a moment ago, and the damage numbers
 * that float up from each hit (bigger and gold for a combo finisher). Everything is read from the animals each frame.
 */
UCLASS()
class ISLESOFASCENT_API UIoACombatFeedbackWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
