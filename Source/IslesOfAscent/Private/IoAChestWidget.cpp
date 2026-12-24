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
#include "IoAItemSlotWidget.h"

namespace
{
	constexpr int32 GridColumns = 4;
	constexpr float CellSize = 92.f;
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
	UVerticalBox* Body = nullptr;
	UTextBlock* TitleText = nullptr;
	UWidget* Frame = IoAUI::MakeFrame(WidgetTree, FText::FromString(TEXT("Baú")), TEXT("Mochila"), FText::FromString(TEXT("E")), Body, nullptr, &TitleText);
	FrameTitle = TitleText;
	SetScreenFrame(Frame);

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	Body->AddChildToVerticalBox(Columns);
	auto Column = [this, Columns](const FString& Glyph, const FText& Title, UTextBlock*& OutTitle, UTextBlock*& OutCount, UUniformGridPanel*& OutGrid)
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		UTextBlock* Count = nullptr;
		UWidget* Header = IoAUI::MakeSectionHeader(WidgetTree, Glyph, Title, &Count);
		Box->AddChildToVerticalBox(IoAUI::Sized(WidgetTree, Header, GridColumns * (CellSize + 14.f), 0.f));
		OutCount = Count;
		OutTitle = nullptr;
		OutGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
		OutGrid->SetSlotPadding(FMargin(7.f));
		Box->AddChildToVerticalBox(OutGrid)->SetHorizontalAlignment(HAlign_Center);
		Columns->AddChildToHorizontalBox(Box)->SetVerticalAlignment(VAlign_Top);
	};
	UTextBlock* Unused = nullptr;
	UUniformGridPanel* ChestGridPanel = nullptr;
	UUniformGridPanel* BagGridPanel = nullptr;
	UTextBlock* ChestCountText = nullptr;
	UTextBlock* BagCountText = nullptr;
	Column(TEXT("Materiais"), FText::FromString(TEXT("Baú")), Unused, ChestCountText, ChestGridPanel);
	Columns->AddChildToHorizontalBox(IoAUI::MakeDivider(WidgetTree, true, 0.4f))->SetPadding(FMargin(34.f, 0.f));
	Column(TEXT("Mochila"), FText::FromString(TEXT("Mochila")), Unused, BagCountText, BagGridPanel);
	ChestGrid = ChestGridPanel;
	BagGrid = BagGridPanel;
	ChestCount = ChestCountText;
	BagCount = BagCountText;

	Body->AddChildToVerticalBox(IoAUI::MakeFooter(WidgetTree, {FText::FromString(TEXT("Arrastar para mover")), FText::FromString(TEXT("Clique para passar para o outro lado"))}));
}

void UIoAChestWidget::FillGrid(UUniformGridPanel* Grid, const TArray<FIoAItemStack>& Items, int32 Slots, bool bFromChest)
{
	Grid->ClearChildren();
	for (int32 Index = 0; Index < Slots; ++Index)
	{
		UIoAItemSlotWidget* Cell = MakeSlot(CellSize);
		Cell->SetSource(bFromChest ? EIoASlotSource::Chest : EIoASlotSource::Bag, Index, bFromChest ? Chest.Get() : nullptr);
		if (Items.IsValidIndex(Index) && Items[Index].Item)
		{
			UIoAItemData* Item = Items[Index].Item;
			const int32 Count = Items[Index].Count;
			Cell->Hint = FText::FromString(bFromChest ? TEXT("Clique: passar para a mochila") : TEXT("Clique: guardar no baú"));
			Cell->SetItem(Item, Count, Items[Index].Wear);
			TWeakObjectPtr<UIoAItemData> WeakItem = Item;
			auto Move = [this, WeakItem, Count, bFromChest, Index]
			{
				UIoAInventoryComponent* Inv = Inventory.Get();
				if (Inv && Chest.IsValid() && WeakItem.IsValid())
				{
					Inv->RequestChestMove(Chest.Get(), WeakItem.Get(), Count, bFromChest, Index);
				}
			};
			Cell->OnLeftClick = Move;
			Cell->OnRightClick = Move;
		}
		else
		{
			Cell->SetItem(nullptr, 0);
		}
		// Dropped here: from the other side it moves across; within the bag it reorders.
		Cell->OnDropped = [this, Index, bFromChest](UIoAItemDragOp* Op)
		{
			UIoAInventoryComponent* Inv = Inventory.Get();
			if (Inv && Chest.IsValid() && Op->Item)
			{
				if (bFromChest && Op->Source == EIoASlotSource::Bag)
				{
					Inv->RequestChestMove(Chest.Get(), Op->Item, Op->Count, false, Op->Index);
				}
				else if (!bFromChest && Op->Source == EIoASlotSource::Chest && Op->SourceActor == Chest)
				{
					Inv->RequestChestMove(Chest.Get(), Op->Item, Op->Count, true, Op->Index);
				}
				else if (!bFromChest && Op->Source == EIoASlotSource::Bag)
				{
					Inv->RequestMoveBagSlot(Op->Index, Index);
				}
			}
			RequestRefresh();
		};
		Grid->AddChildToUniformGrid(Cell, Index / GridColumns, Index % GridColumns);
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
		FrameTitle->SetText(Box->GetDisplayName());
		ChestCount->SetText(FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(Box->GetItems().Num()), FText::AsNumber(Box->GetCapacity())));
		FillGrid(ChestGrid, Box->GetItems(), Box->GetCapacity(), true);
	}
	BagCount->SetText(FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(Inv->GetItems().Num()), FText::AsNumber(Inv->MaxSlots)));
	BagCount->SetColorAndOpacity(FSlateColor(Inv->GetItems().Num() >= Inv->MaxSlots ? IoAUI::Warning : IoAUI::TextDim));
	FillGrid(BagGrid, Inv->GetItems(), Inv->MaxSlots, false);
}
