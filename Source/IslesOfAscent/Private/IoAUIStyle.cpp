#include "IoAUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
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

	UButton* MakeGoldButton(UWidgetTree* Tree)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		FButtonStyle Style;
		Style.SetNormal(RoundedBrush(Gold, GoldBright, 10.f, 1.f));
		Style.SetHovered(RoundedBrush(GoldBright, FLinearColor(1.f, 0.92f, 0.7f, 1.f), 10.f, 1.5f));
		Style.SetPressed(RoundedBrush(Gold * FLinearColor(0.85f, 0.85f, 0.85f, 1.f), GoldBright, 10.f, 1.5f));
		Style.SetDisabled(RoundedBrush(FLinearColor(0.25f, 0.24f, 0.18f, 0.9f), GoldDim * 0.7f, 10.f, 1.f));
		Style.SetNormalPadding(FMargin(16.f, 10.f));
		Style.SetPressedPadding(FMargin(16.f, 11.f, 16.f, 9.f));
		Button->SetStyle(Style);
		return Button;
	}

	UButton* MakeTab(UWidgetTree* Tree, const FText& Label, bool bActive)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		FButtonStyle Style;
		const FSlateBrush Clear = RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.f), 6.f, 0.f);
		Style.SetNormal(Clear);
		Style.SetHovered(RoundedBrush(FLinearColor(1.f, 1.f, 1.f, 0.04f), FLinearColor(0.f, 0.f, 0.f, 0.f), 6.f, 0.f));
		Style.SetPressed(Clear);
		Style.SetNormalPadding(FMargin(12.f, 6.f));
		Style.SetPressedPadding(FMargin(12.f, 6.f));
		Button->SetStyle(Style);
		UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Column);
		UTextBlock* TabText = MakeText(Tree, Label, 20, bActive, bActive ? GoldBright : IoAUI::Text);
		Column->AddChildToVerticalBox(TabText)->SetHorizontalAlignment(HAlign_Center);
		UBorder* Underline = Tree->ConstructWidget<UBorder>();
		Underline->SetBrush(RoundedBrush(bActive ? Gold : FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.f), 2.f, 0.f));
		Underline->SetPadding(FMargin(70.f, 1.5f));
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(Underline);
		LineSlot->SetHorizontalAlignment(HAlign_Center);
		LineSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
		return Button;
	}

	UWidget* MakeDivider(UWidgetTree* Tree, bool bVertical, float Opacity)
	{
		UBorder* Line = Tree->ConstructWidget<UBorder>();
		Line->SetBrushColor(FLinearColor(GoldDim.R, GoldDim.G, GoldDim.B, Opacity));
		Line->SetPadding(bVertical ? FMargin(0.5f, 0.f) : FMargin(0.f, 0.5f));
		return Line;
	}

	UWidget* Sized(UWidgetTree* Tree, UWidget* Content, float Width, float Height)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>();
		if (Width > 0.f)
		{
			Box->SetWidthOverride(Width);
		}
		if (Height > 0.f)
		{
			Box->SetHeightOverride(Height);
		}
		Box->AddChild(Content);
		return Box;
	}

	UWidget* MakeFrame(UWidgetTree* Tree, const FText& Title, const FString& GlyphName, const FText& Key,
		UVerticalBox*& OutBody, UHorizontalBox** OutHeaderExtra, UTextBlock** OutTitle)
	{
		UOverlay* Layers = Tree->ConstructWidget<UOverlay>();
		UBorder* Panel = Tree->ConstructWidget<UBorder>();
		Panel->SetBrush(RoundedBrush(PanelFill, Gold * FLinearColor(1.f, 1.f, 1.f, 0.85f), 20.f, 1.6f));
		Panel->SetPadding(FMargin(40.f, 22.f, 40.f, 18.f));
		UOverlaySlot* PanelSlot = Layers->AddChildToOverlay(Panel);
		PanelSlot->SetHorizontalAlignment(HAlign_Fill);
		PanelSlot->SetVerticalAlignment(VAlign_Fill);

		// Botanical sprigs in the four corners (one texture, mirrored).
		UTexture2D* Corner = LoadObject<UTexture2D>(nullptr, TEXT("/Game/IoA/UI/Glyphs/T_UI_Canto.T_UI_Canto"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const EHorizontalAlignment HAligns[] = {HAlign_Left, HAlign_Right, HAlign_Left, HAlign_Right};
		const EVerticalAlignment VAligns[] = {VAlign_Top, VAlign_Top, VAlign_Bottom, VAlign_Bottom};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			UImage* Sprig = MakeImage(Tree, Corner, 66.f, Gold * FLinearColor(1.f, 1.f, 1.f, 0.8f));
			Sprig->SetVisibility(Corner ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			const bool bRight = HAligns[Index] == HAlign_Right;
			const bool bBottom = VAligns[Index] == VAlign_Bottom;
			Sprig->SetRenderScale(FVector2D(bRight ? -1.f : 1.f, bBottom ? -1.f : 1.f));
			UOverlaySlot* SprigSlot = Layers->AddChildToOverlay(Sprig);
			SprigSlot->SetHorizontalAlignment(HAligns[Index]);
			SprigSlot->SetVerticalAlignment(VAligns[Index]);
			SprigSlot->SetPadding(FMargin(10.f));
		}

		UVerticalBox* Column = Tree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Column);

		UHorizontalBox* Header = Tree->ConstructWidget<UHorizontalBox>();
		Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(26.f, 0.f, 26.f, 0.f));
		Header->AddChildToHorizontalBox(MakeImage(Tree, Glyph(GlyphName), 40.f, Gold))->SetVerticalAlignment(VAlign_Center);
		UTextBlock* TitleText = MakeText(Tree, Title, 34, true, IoAUI::Text);
		UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(TitleText);
		TitleSlot->SetPadding(FMargin(16.f, 0.f, 24.f, 0.f));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LineSlot = Header->AddChildToHorizontalBox(MakeDivider(Tree, false, 0.6f));
		LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LineSlot->SetVerticalAlignment(VAlign_Center);
		LineSlot->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
		UHorizontalBox* Extra = Tree->ConstructWidget<UHorizontalBox>();
		Header->AddChildToHorizontalBox(Extra)->SetVerticalAlignment(VAlign_Center);

		UBorder* Chip = Tree->ConstructWidget<UBorder>();
		Chip->SetBrush(RoundedBrush(Gold, GoldBright, 8.f, 1.f));
		Chip->SetPadding(FMargin(14.f, 4.f));
		Chip->SetContent(MakeText(Tree, Key, 17, true, TextOnGold));
		UHorizontalBoxSlot* ChipSlot = Header->AddChildToHorizontalBox(Chip);
		ChipSlot->SetVerticalAlignment(VAlign_Center);
		ChipSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
		UHorizontalBoxSlot* CloseSlot = Header->AddChildToHorizontalBox(MakeText(Tree, FText::FromString(TEXT("Fechar")), 20));
		CloseSlot->SetVerticalAlignment(VAlign_Center);
		CloseSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));

		Column->AddChildToVerticalBox(MakeDivider(Tree, false, 0.35f))->SetPadding(FMargin(0.f, 14.f, 0.f, 16.f));

		OutBody = Tree->ConstructWidget<UVerticalBox>();
		UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(OutBody);
		BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		BodySlot->SetPadding(FMargin(12.f, 0.f));
		if (OutHeaderExtra)
		{
			*OutHeaderExtra = Extra;
		}
		if (OutTitle)
		{
			*OutTitle = TitleText;
		}
		return Layers;
	}

	UWidget* MakeSectionHeader(UWidgetTree* Tree, const FString& GlyphName, const FText& Title, UTextBlock** OutRight)
	{
		UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>();
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Box->AddChildToVerticalBox(Row);
		if (!GlyphName.IsEmpty())
		{
			Row->AddChildToHorizontalBox(MakeImage(Tree, Glyph(GlyphName), 32.f, IoAUI::Text))->SetVerticalAlignment(VAlign_Center);
		}
		UHorizontalBoxSlot* TitleSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Title, 26, true));
		TitleSlot->SetPadding(FMargin(GlyphName.IsEmpty() ? 0.f : 14.f, 0.f, 0.f, 0.f));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* Right = MakeText(Tree, FText::GetEmpty(), 20, true, TextDim);
		Row->AddChildToHorizontalBox(Right)->SetVerticalAlignment(VAlign_Center);
		if (OutRight)
		{
			*OutRight = Right;
		}
		Box->AddChildToVerticalBox(MakeDivider(Tree, false, 0.55f))->SetPadding(FMargin(0.f, 10.f, 0.f, 16.f));
		return Box;
	}

	UWidget* MakeFooter(UWidgetTree* Tree, const TArray<FText>& Hints)
	{
		UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>();
		Box->AddChildToVerticalBox(MakeDivider(Tree, false, 0.35f))->SetPadding(FMargin(0.f, 14.f, 0.f, 10.f));
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Box->AddChildToVerticalBox(Row)->SetHorizontalAlignment(HAlign_Center);
		for (int32 Index = 0; Index < Hints.Num(); ++Index)
		{
			if (Index > 0)
			{
				UHorizontalBoxSlot* BarSlot = Row->AddChildToHorizontalBox(Sized(Tree, MakeDivider(Tree, true, 0.6f), 0.f, 26.f));
				BarSlot->SetPadding(FMargin(26.f, 0.f));
				BarSlot->SetVerticalAlignment(VAlign_Center);
			}
			Row->AddChildToHorizontalBox(MakeImage(Tree, Glyph(TEXT("Mouse")), 28.f, IoAUI::Text))->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(MakeText(Tree, Hints[Index], 18));
			TextSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			TextSlot->SetVerticalAlignment(VAlign_Center);
		}
		return Box;
	}

	UWidget* MakeWearBar(UWidgetTree* Tree, const UIoAItemData* Item, float Wear, float Width)
	{
		if (!Item || !Item->WearsOut() || Wear <= 0.f)
		{
			return nullptr;
		}
		const float Left = FMath::Clamp(1.f - Wear / Item->MaxDurability, 0.f, 1.f);
		UBorder* Back = Tree->ConstructWidget<UBorder>();
		Back->SetBrush(RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.75f), FLinearColor::Transparent, 2.f, 0.f));
		Back->SetPadding(FMargin(1.f));
		Back->SetHorizontalAlignment(HAlign_Left);
		UBorder* Fill = Tree->ConstructWidget<UBorder>();
		Fill->SetBrush(RoundedBrush(Left <= 0.15f ? Warning : Left <= 0.5f ? Gold : FLinearColor(0.2f, 0.55f, 0.2f, 1.f), FLinearColor::Transparent, 2.f, 0.f));
		Back->SetContent(Sized(Tree, Fill, FMath::Max(2.f, (Width - 2.f) * Left), 4.f));
		UWidget* Bar = Sized(Tree, Back, Width, 6.f);
		Bar->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Bar;
	}

	UWidget* MakeItemTooltip(UWidgetTree* Tree, const UIoAItemData* Item, int32 Count, const FText& Hint, float Wear)
	{
		UBorder* Card = Tree->ConstructWidget<UBorder>();
		Card->SetBrush(RoundedBrush(FLinearColor(0.012f, 0.03f, 0.016f, 0.98f), Gold, 10.f, 1.4f));
		Card->SetPadding(FMargin(16.f, 12.f));
		UVerticalBox* Lines = Tree->ConstructWidget<UVerticalBox>();
		Card->SetContent(Lines);
		if (!Item)
		{
			return Card;
		}
		Lines->AddChildToVerticalBox(MakeText(Tree, ItemName(Item), 20, true, GoldBright));
		const TCHAR* Kind = Item->IsFood() ? TEXT("Comida") : Item->IsDrink() ? TEXT("Bebida")
			: Item->PlaceRecipe ? TEXT("Construção") : Item->EquipSlot == EIoAEquipSlot::Hand ? TEXT("Ferramenta / arma")
			: Item->IsWearable() ? TEXT("Roupa") : TEXT("Material");
		FString Header = Kind;
		if (Item->IsWearable() && Item->EquipSlot != EIoAEquipSlot::Hand)
		{
			Header += FString::Printf(TEXT(" · %s"), *SlotName(Item->EquipSlot).ToString());
		}
		Lines->AddChildToVerticalBox(MakeText(Tree, FText::FromString(Header), 15, false, TextDim))->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
		if (!Item->Description.IsEmpty())
		{
			UTextBlock* Description = MakeText(Tree, Item->Description, 16);
			Description->SetAutoWrapText(true);
			Lines->AddChildToVerticalBox(Sized(Tree, Description, 320.f, 0.f))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		}
		TArray<FString> Stats;
		if (Item->WearsOut())
		{
			Stats.Add(FString::Printf(TEXT("Durabilidade: %d / %d"), FMath::CeilToInt(FMath::Max(0.f, Item->MaxDurability - Wear)), FMath::RoundToInt(Item->MaxDurability)));
		}
		if (Item->AttackDamage > 0.f)
		{
			Stats.Add(FString::Printf(TEXT("Dano: %d"), FMath::RoundToInt(Item->AttackDamage)));
		}
		if (Item->AmmoItem)
		{
			Stats.Add(FString::Printf(TEXT("Dano à distância: %d"), FMath::RoundToInt(Item->RangedDamage)));
		}
		if (Item->BlowProtection > 0.f)
		{
			Stats.Add(FString::Printf(TEXT("Proteção contra golpes: %d%%"), FMath::RoundToInt(Item->BlowProtection * 100.f)));
		}
		if (Item->ColdProtection > 0.f)
		{
			Stats.Add(FString::Printf(TEXT("Proteção contra frio: %d%%"), FMath::RoundToInt(Item->ColdProtection * 100.f)));
		}
		if (Item->HungerRestore > 0.f)
		{
			Stats.Add(FString::Printf(TEXT("Fome: +%d"), FMath::RoundToInt(Item->HungerRestore)));
		}
		if (Item->ThirstRestore > 0.f)
		{
			Stats.Add(FString::Printf(TEXT("Sede: +%d"), FMath::RoundToInt(Item->ThirstRestore)));
		}
		Stats.Add(FString::Printf(TEXT("Pilha máx.: %d"), FMath::Max(1, Item->MaxStack)));
		if (Count > 1)
		{
			Stats.Add(FString::Printf(TEXT("Quantidade: %d"), Count));
		}
		for (const FString& Stat : Stats)
		{
			Lines->AddChildToVerticalBox(MakeText(Tree, FText::FromString(Stat), 15, false, IoAUI::Text));
		}
		if (!Hint.IsEmpty())
		{
			UTextBlock* HintText = MakeText(Tree, Hint, 14, false, Gold);
			Lines->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}
		return Card;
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
