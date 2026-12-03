#include "IoAChestWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoAChest.h"
#include "IoAInventoryComponent.h"
#include "IoAUIStyle.h"

namespace
{
	constexpr int32 ChestColumns = 4;
	constexpr float ChestCell = 76.f;
}

void UIoAChestWidget::SetChest(AIoAChest* InChest)
{
	if (AIoAChest* Old = Chest.Get())
	{
		Old->OnChanged.Remove(ChestChanged);
	}
	Chest = InChest;
	if (InChest)
	{
		ChestChanged = InChest->OnChanged.AddWeakLambda(this, [this] { RequestRefresh(); });
	}
	RequestRefresh();
}

void UIoAChestWidget::NativeDestruct()
{
	if (AIoAChest* Old = Chest.Get())
	{
		Old->OnChanged.Remove(ChestChanged);
	}
	Super::NativeDestruct();
}

void UIoAChestWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(Screen);
	ScreenSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ScreenSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ScreenSlot->SetAutoSize(true);
	Screen->AddChildToVerticalBox(IoAUI::MakeHeader(WidgetTree, FText::FromString(TEXT("Baú")), FText::FromString(TEXT("E"))));

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	auto Column = [this, Row](const FText& Title, UTextBlock*& OutTitle, UUniformGridPanel*& OutGrid)
	{
		UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(18.f));
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Box);
		OutTitle = IoAUI::MakeText(WidgetTree, Title, 20, true);
		Box->AddChildToVerticalBox(OutTitle)->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
		OutGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
		OutGrid->SetSlotPadding(FMargin(4.f));
		Box->AddChildToVerticalBox(OutGrid);
		Row->AddChildToHorizontalBox(Panel)->SetPadding(FMargin(6.f, 0.f));
	};
	UTextBlock* BagTitle = nullptr;
	UTextBlock* ChestTitleBlock = nullptr;
	UUniformGridPanel* ChestGridPanel = nullptr;
	UUniformGridPanel* BagGridPanel = nullptr;
	Column(FText::FromString(TEXT("Baú")), ChestTitleBlock, ChestGridPanel);
	Column(FText::FromString(TEXT("Mochila")), BagTitle, BagGridPanel);
	ChestTitle = ChestTitleBlock;
	ChestGrid = ChestGridPanel;
	BagGrid = BagGridPanel;

	UTextBlock* Hint = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Clique num item para passar para o outro lado")), 14, false, IoAUI::TextDim);
	Hint->SetJustification(ETextJustify::Center);
	Screen->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
}

void UIoAChestWidget::FillGrid(UUniformGridPanel* Grid, const TArray<FIoAItemStack>& Items, int32 Slots, bool bFromChest)
{
	Grid->ClearChildren();
	for (int32 Index = 0; Index < Slots; ++Index)
	{
		UWidget* CellWidget = nullptr;
		if (Items.IsValidIndex(Index) && Items[Index].Item)
		{
			UIoAItemData* Item = Items[Index].Item;
			const int32 Count = Items[Index].Count;
			UButton* Button = IoAUI::MakeButton(WidgetTree);
			UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>();
			Button->SetContent(Content);
			Button->SetToolTipText(IoAUI::ItemName(Item));
			UOverlaySlot* IconSlot = Content->AddChildToOverlay(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Item), 54.f));
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			if (Count > 1)
			{
				UOverlaySlot* CountSlot = Content->AddChildToOverlay(IoAUI::MakeText(WidgetTree, FText::AsNumber(Count), 14, true));
				CountSlot->SetHorizontalAlignment(HAlign_Right);
				CountSlot->SetVerticalAlignment(VAlign_Bottom);
			}
			TWeakObjectPtr<UIoAItemData> WeakItem = Item;
			OnClick(Button, [this, WeakItem, Count, bFromChest]
			{
				UIoAInventoryComponent* Inv = Inventory.Get();
				if (Inv && Chest.IsValid() && WeakItem.IsValid())
				{
					Inv->RequestChestMove(Chest.Get(), WeakItem.Get(), Count, bFromChest);
				}
			});
			CellWidget = Button;
		}
		else
		{
			UBorder* Empty = WidgetTree->ConstructWidget<UBorder>();
			Empty->SetBrush(IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 10.f, 1.2f));
			CellWidget = Empty;
		}
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(ChestCell);
		Size->SetHeightOverride(ChestCell);
		Size->AddChild(CellWidget);
		Grid->AddChildToUniformGrid(Size, Index / ChestColumns, Index % ChestColumns);
	}
}

void UIoAChestWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	AIoAChest* Box = Chest.Get();
	if (!Inv || !ChestGrid || !BagGrid)
	{
		return;
	}
	Actions.Reset();
	if (Box)
	{
		ChestTitle->SetText(FText::Format(FText::FromString(TEXT("{0}  ({1}/{2})")), Box->GetDisplayName(), FText::AsNumber(Box->GetItems().Num()), FText::AsNumber(Box->GetCapacity())));
		FillGrid(ChestGrid, Box->GetItems(), Box->GetCapacity(), true);
	}
	FillGrid(BagGrid, Inv->GetItems(), Inv->MaxSlots, false);
}
