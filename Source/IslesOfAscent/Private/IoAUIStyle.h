#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

class UBorder;
class UButton;
class UHorizontalBox;
class UPanelWidget;
class UVerticalBox;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;
class UWidgetTree;
class UIoAItemData;
enum class EIoAEquipSlot : uint8;

/**
 * Shared look of the in-game panels: one forest-green panel with a thin gold outline and botanical corners,
 * ivory text, warm gold for actions and selection. Every screen builds from these pieces.
 */
namespace IoAUI
{
	inline const FLinearColor PanelFill(0.018f, 0.04f, 0.022f, 0.97f);
	inline const FLinearColor CellFill(0.035f, 0.07f, 0.04f, 0.92f);
	inline const FLinearColor CellHover(0.075f, 0.12f, 0.06f, 0.96f);
	inline const FLinearColor CellOutline(0.3f, 0.3f, 0.18f, 0.75f);
	inline const FLinearColor Gold(0.86f, 0.66f, 0.3f, 1.f);
	inline const FLinearColor GoldBright(0.98f, 0.78f, 0.38f, 1.f);
	inline const FLinearColor GoldDim(0.45f, 0.38f, 0.22f, 0.9f);
	inline const FLinearColor Text(0.95f, 0.92f, 0.83f, 1.f);
	inline const FLinearColor TextDim(0.64f, 0.63f, 0.55f, 1.f);
	inline const FLinearColor TextOnGold(0.09f, 0.07f, 0.03f, 1.f);
	inline const FLinearColor Warning(0.92f, 0.45f, 0.34f, 1.f);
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

	/** Filled gold button for the main action of a panel (Fabricar, Recolher tudo). */
	UButton* MakeGoldButton(UWidgetTree* Tree);

	/** Text tab: gold with an underline when active. */
	UButton* MakeTab(UWidgetTree* Tree, const FText& Label, bool bActive);

	/** Thin gold line (horizontal or vertical). */
	UWidget* MakeDivider(UWidgetTree* Tree, bool bVertical, float Opacity = 0.45f);

	/**
	 * The unified panel every screen uses: rounded forest-green frame, gold outline and corner sprigs,
	 * a header row (glyph, title, line, extra widgets, key chip + "Fechar") and a body the screen fills.
	 * OutBody receives the vertical box below the header; OutHeaderExtra (optional) a box beside the title line.
	 */
	UWidget* MakeFrame(UWidgetTree* Tree, const FText& Title, const FString& GlyphName, const FText& Key,
		UVerticalBox*& OutBody, UHorizontalBox** OutHeaderExtra = nullptr, UTextBlock** OutTitle = nullptr);

	/** Section heading inside a frame: glyph + title, an optional text on the right (e.g. "13 / 16"), a line below. */
	UWidget* MakeSectionHeader(UWidgetTree* Tree, const FString& GlyphName, const FText& Title, UTextBlock** OutRight = nullptr);

	/** Footer of a frame: mouse hints separated by a bar ("Arrastar para mover | Clique direito para equipar"). */
	UWidget* MakeFooter(UWidgetTree* Tree, const TArray<FText>& Hints);

	/** Tooltip card for an item: name, kind, description, stats and an optional hint. */
	UWidget* MakeItemTooltip(UWidgetTree* Tree, const UIoAItemData* Item, int32 Count, const FText& Hint = FText::GetEmpty(), float Wear = 0.f);

	/** Durability left of Item, as a thin bar (null when it is new or never wears). */
	UWidget* MakeWearBar(UWidgetTree* Tree, const UIoAItemData* Item, float Wear, float Width);

	/** Sizes Content to Width x Height (<= 0 leaves that side free). */
	UWidget* Sized(UWidgetTree* Tree, UWidget* Content, float Width, float Height);

	UTexture2D* ItemIcon(const UIoAItemData* Item);
	FText ItemName(const UIoAItemData* Item);
	FText SlotName(EIoAEquipSlot Slot);
	FString SlotGlyph(EIoAEquipSlot Slot);
}
