#include "IoACombatFeedbackWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "IoAAnimal.h"
#include "IoAUIStyle.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr float PopupLife = 0.9f;
	constexpr float PopupRise = 70.f;
	constexpr float BarWidth = 90.f;
	constexpr float BarThickness = 9.f;
	/** Bars and numbers of animals farther than this are not drawn. */
	constexpr float MaxDrawDistance = 4000.f;

	const FLinearColor BarBack(0.02f, 0.03f, 0.015f, 0.75f);
	const FLinearColor BarFill(0.78f, 0.16f, 0.1f, 1.f);
	const FLinearColor NumberNormal(1.f, 0.97f, 0.9f, 1.f);
	const FLinearColor NumberHeavy(1.f, 0.78f, 0.25f, 1.f);
}

void UIoACombatFeedbackWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Painted every frame: the bars and numbers follow the animals.
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UIoACombatFeedbackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	APlayerController* PC = GetOwningPlayer();
	const UWorld* World = GetWorld();
	if (!PC || !World || !PC->PlayerCameraManager)
	{
		return LayerId;
	}
	const float Now = World->GetTimeSeconds();
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	// Viewport pixels to this widget's units.
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	static const FSlateColorBrush White(FLinearColor::White);

	auto ToLocal = [PC, Scale](const FVector& WorldPoint, FVector2D& Out)
	{
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(WorldPoint, Screen, true))
		{
			return false;
		}
		Out = Screen / Scale;
		return true;
	};

	for (TActorIterator<AIoAAnimal> It(World); It; ++It)
	{
		const AIoAAnimal* Animal = *It;
		if (FVector::Dist(Animal->GetActorLocation(), Eye) > MaxDrawDistance)
		{
			continue;
		}

		FVector2D BarCenter;
		if (Animal->IsBarShown() && ToLocal(Animal->GetActorLocation() + FVector(0.f, 0.f, Animal->BarHeight), BarCenter))
		{
			const FVector2D TopLeft = BarCenter - FVector2D(BarWidth * 0.5f, BarThickness * 0.5f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(BarWidth + 4.f, BarThickness + 4.f), FSlateLayoutTransform(FVector2f(TopLeft - FVector2D(2.f, 2.f)))),
				&White, ESlateDrawEffect::None, BarBack);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2f(BarWidth * Animal->GetHealthFraction(), BarThickness), FSlateLayoutTransform(FVector2f(TopLeft))),
				&White, ESlateDrawEffect::None, BarFill);
		}

		for (const AIoAAnimal::FDamagePopup& Popup : Animal->GetPopups())
		{
			const float Age = Now - Popup.Born;
			FVector2D At;
			if (Age < 0.f || Age > PopupLife || !ToLocal(Popup.Where, At))
			{
				continue;
			}
			const float T = Age / PopupLife;
			// Pops in a little big, settles, rises and fades over the last third.
			const float Pop = 1.f + 0.6f * FMath::Max(0.f, 1.f - Age / 0.12f);
			const float Size = (Popup.bHeavy ? 30.f : 21.f) * Pop;
			const float Alpha = T < 0.66f ? 1.f : 1.f - (T - 0.66f) / 0.34f;
			FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(Size));
			Font.OutlineSettings.OutlineSize = Popup.bHeavy ? 3 : 2;
			Font.OutlineSettings.OutlineColor = FLinearColor(0.05f, 0.03f, 0.02f, Alpha);
			const FString Text = FString::FromInt(FMath::RoundToInt(Popup.Damage));
			const FVector2D TextSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
			// Numbers drift sideways a little, so quick hits do not stack on top of each other.
			const float Drift = (FMath::Frac(Popup.Born * 7.31f) - 0.5f) * 40.f * T;
			const FVector2D Pos = At + FVector2D(Drift - TextSize.X * 0.5f, -PopupRise * FMath::Sqrt(T) - TextSize.Y * 0.5f);
			FLinearColor Color = Popup.bHeavy ? NumberHeavy : NumberNormal;
			Color.A = Alpha;
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3,
				AllottedGeometry.ToPaintGeometry(FVector2f(TextSize), FSlateLayoutTransform(FVector2f(Pos))),
				Text, Font, ESlateDrawEffect::None, Color);
		}
	}
	return LayerId + 3;
}
