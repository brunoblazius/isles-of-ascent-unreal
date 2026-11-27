#include "IoAUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "IoAItemData.h"
#include "Styling/CoreStyle.h"

namespace IoAUI
{
	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Outline), OutlineWidth);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	UBorder* MakePanel(UWidgetTree* Tree, const FMargin& Padding, float Radius, const FLinearColor& Fill)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>();
		Border->SetBrush(RoundedBrush(Fill, GoldDim, Radius, 1.5f));
		Border->SetPadding(Padding);
		return Border;
	}

	UTextBlock* MakeText(UWidgetTree* Tree, const FText& Content, int32 Size, bool bBold, const FLinearColor& Color)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>();
		Block->SetText(Content);
		Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetShadowOffset(FVector2D(1.f, 1.f));
		Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f));
		return Block;
	}

	UImage* MakeImage(UWidgetTree* Tree, UTexture2D* Texture, float Size, const FLinearColor& Tint)
	{
		UImage* Image = Tree->ConstructWidget<UImage>();
		// The brush size is what the image asks for in layout; SetBrushFromTexture would leave it at 32x32.
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(Size, Size);
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(Tint);
		if (!Texture)
		{
			Image->SetVisibility(ESlateVisibility::Hidden);
		}
		return Image;
	}

	UButton* MakeButton(UWidgetTree* Tree, bool bSelected)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		const FLinearColor Outline = bSelected ? Gold : GoldDim;
		const float Width = bSelected ? 2.5f : 1.2f;
		FButtonStyle Style;
		Style.SetNormal(RoundedBrush(bSelected ? CellHover : CellFill, Outline, 10.f, Width));
		Style.SetHovered(RoundedBrush(CellHover, Gold, 10.f, 2.f));
		Style.SetPressed(RoundedBrush(CellFill, Gold, 10.f, 2.5f));
		Style.SetDisabled(RoundedBrush(CellFill * FLinearColor(1.f, 1.f, 1.f, 0.6f), GoldDim * 0.6f, 10.f, 1.f));
		Style.SetNormalPadding(FMargin(8.f, 6.f));
		Style.SetPressedPadding(FMargin(8.f, 7.f, 8.f, 5.f));
		Button->SetStyle(Style);
		return Button;
	}

	UWidget* MakeKeyHint(UWidgetTree* Tree, const FText& Key, const FText& Label)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		UBorder* Chip = Tree->ConstructWidget<UBorder>();
		Chip->SetBrush(RoundedBrush(CellHover, Gold, 6.f, 1.5f));
		Chip->SetPadding(FMargin(10.f, 3.f));
		Chip->SetContent(MakeText(Tree, Key, 13, true));
		Row->AddChildToHorizontalBox(Chip)->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Label, 15));
		LabelSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		return Row;
	}

	UWidget* MakeHeader(UWidgetTree* Tree, const FText& Title, const FText& Key)
	{
		UBorder* Bar = MakePanel(Tree, FMargin(28.f, 10.f), 14.f);
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Bar->SetContent(Row);
		UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Title, 26, true));
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(MakeKeyHint(Tree, Key, FText::FromString(TEXT("Fechar"))))->SetVerticalAlignment(VAlign_Center);
		return Bar;
	}

	UWidget* MakeSectionTitle(UWidgetTree* Tree, const FString& GlyphName, const FText& Title)
	{
		UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>();
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(MakeImage(Tree, Glyph(GlyphName), 28.f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Title, 20, true));
		TitleSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		Box->AddChildToVerticalBox(Row);

		UBorder* Divider = Tree->ConstructWidget<UBorder>();
		Divider->SetBrushColor(GoldDim * FLinearColor(1.f, 1.f, 1.f, 0.5f));
		Divider->SetPadding(FMargin(0.f, 0.5f));
		Box->AddChildToVerticalBox(Divider)->SetPadding(FMargin(0.f, 8.f, 0.f, 12.f));
		return Box;
	}

	UTexture2D* Glyph(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/IoA/UI/Glyphs/T_Glyph_%s.T_Glyph_%s"), *Name, *Name);
		return LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UTexture2D* ItemIcon(const UIoAItemData* Item)
	{
		return Item ? Item->Icon.LoadSynchronous() : nullptr;
	}

	FText ItemName(const UIoAItemData* Item)
	{
		return Item ? (Item->DisplayName.IsEmpty() ? FText::FromName(Item->GetFName()) : Item->DisplayName) : FText::GetEmpty();
	}

	FText SlotName(EIoAEquipSlot Slot)
	{
		switch (Slot)
		{
		case EIoAEquipSlot::Torso: return FText::FromString(TEXT("Torso"));
		case EIoAEquipSlot::Legs: return FText::FromString(TEXT("Pernas"));
		case EIoAEquipSlot::Feet: return FText::FromString(TEXT("Pés"));
		case EIoAEquipSlot::Head: return FText::FromString(TEXT("Cabeça"));
		case EIoAEquipSlot::Hands: return FText::FromString(TEXT("Luvas"));
		case EIoAEquipSlot::Belt: return FText::FromString(TEXT("Cinto"));
		case EIoAEquipSlot::Hand: return FText::FromString(TEXT("Mão"));
		default: return FText::GetEmpty();
		}
	}

	FString SlotGlyph(EIoAEquipSlot Slot)
	{
		switch (Slot)
		{
		case EIoAEquipSlot::Torso: return TEXT("Torso");
		case EIoAEquipSlot::Legs: return TEXT("Pernas");
		case EIoAEquipSlot::Feet: return TEXT("Pes");
		case EIoAEquipSlot::Head: return TEXT("Cabeca");
		case EIoAEquipSlot::Hands: return TEXT("Luvas");
		case EIoAEquipSlot::Belt: return TEXT("Cinto");
		case EIoAEquipSlot::Hand: return TEXT("Ferramentas");
		default: return FString();
		}
	}
}
