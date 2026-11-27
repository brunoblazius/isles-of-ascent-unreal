#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

class UBorder;
class UButton;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;
class UWidgetTree;
class UIoAItemData;
enum class EIoAEquipSlot : uint8;

/** Shared look of the in-game panels: dark green glass, thin gold outline, rounded corners. */
namespace IoAUI
{
	inline const FLinearColor PanelFill(0.025f, 0.045f, 0.02f, 0.93f);
	inline const FLinearColor CellFill(0.045f, 0.07f, 0.035f, 0.9f);
	inline const FLinearColor CellHover(0.09f, 0.12f, 0.06f, 0.95f);
	inline const FLinearColor Gold(0.78f, 0.66f, 0.38f, 1.f);
	inline const FLinearColor GoldDim(0.42f, 0.37f, 0.24f, 0.9f);
	inline const FLinearColor Text(0.93f, 0.89f, 0.8f, 1.f);
	inline const FLinearColor TextDim(0.62f, 0.6f, 0.52f, 1.f);
	inline const FLinearColor Disabled(0.32f, 0.33f, 0.3f, 0.9f);

	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth);

	UBorder* MakePanel(UWidgetTree* Tree, const FMargin& Padding, float Radius = 14.f, const FLinearColor& Fill = PanelFill);
	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Content, int32 Size, bool bBold = false, const FLinearColor& Color = IoAUI::Text);
	UImage* MakeImage(UWidgetTree* Tree, UTexture2D* Texture, float Size, const FLinearColor& Tint = FLinearColor::White);

	/** Flat button: rounded cell, gold outline when hovered or bSelected. */
	UButton* MakeButton(UWidgetTree* Tree, bool bSelected = false);

	/** "[KEY] Fechar" chip used in panel headers. */
	UWidget* MakeKeyHint(UWidgetTree* Tree, const FText& Key, const FText& Label);

	/** Title bar of a panel with the close hint on the right. */
	UWidget* MakeHeader(UWidgetTree* Tree, const FText& Title, const FText& Key);

	/** Section title with a glyph, followed by a thin divider. */
	UWidget* MakeSectionTitle(UWidgetTree* Tree, const FString& Glyph, const FText& Title);

	/** Flat glyph from /Game/IoA/UI/Glyphs (T_Glyph_<Name>). */
	UTexture2D* Glyph(const FString& Name);

	UTexture2D* ItemIcon(const UIoAItemData* Item);
	FText ItemName(const UIoAItemData* Item);
	FText SlotName(EIoAEquipSlot Slot);
	FString SlotGlyph(EIoAEquipSlot Slot);
}
