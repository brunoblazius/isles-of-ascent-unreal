#include "IoAHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "IoAInventoryComponent.h"
#include "IoAResourceNode.h"
#include "IoAUIStyle.h"

void UIoAHudWidget::Init(UIoAInventoryComponent* InInventory)
{
	Inventory = InInventory;
	InInventory->OnItemGained.AddDynamic(this, &UIoAHudWidget::ShowGain);
}

TSharedRef<SWidget> UIoAHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UIoAHudWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	auto Place = [Root](UWidget* Widget, FVector2D Anchor, FVector2D Offset)
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Anchor);
		CanvasSlot->SetPosition(Offset);
		CanvasSlot->SetAutoSize(true);
	};

	// Prompt: key chip + action, like the panel headers.
	UBorder* PromptPanel = IoAUI::MakePanel(WidgetTree, FMargin(14.f, 8.f), 10.f);
	UHorizontalBox* PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	PromptPanel->SetContent(PromptRow);
	UBorder* Chip = WidgetTree->ConstructWidget<UBorder>();
	Chip->SetBrush(IoAUI::RoundedBrush(IoAUI::CellHover, IoAUI::Gold, 6.f, 1.5f));
	Chip->SetPadding(FMargin(10.f, 2.f));
	Chip->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("E")), 15, true));
	PromptRow->AddChildToHorizontalBox(Chip)->SetVerticalAlignment(VAlign_Center);
	PromptText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 16, true);
	UHorizontalBoxSlot* PromptSlot = PromptRow->AddChildToHorizontalBox(PromptText);
	PromptSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	PromptSlot->SetVerticalAlignment(VAlign_Center);
	Prompt = PromptPanel;
	Prompt->SetVisibility(ESlateVisibility::Collapsed);
	Place(Prompt, FVector2D(0.5f, 1.f), FVector2D(0.f, -150.f));

	UBorder* ToastPanel = IoAUI::MakePanel(WidgetTree, FMargin(12.f, 6.f), 10.f);
	UHorizontalBox* ToastRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	ToastPanel->SetContent(ToastRow);
	ToastIcon = IoAUI::MakeImage(WidgetTree, nullptr, 36.f);
	ToastRow->AddChildToHorizontalBox(ToastIcon)->SetVerticalAlignment(VAlign_Center);
	ToastText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 17, true, IoAUI::Gold);
	UHorizontalBoxSlot* ToastSlot = ToastRow->AddChildToHorizontalBox(ToastText);
	ToastSlot->SetPadding(FMargin(8.f, 0.f, 4.f, 0.f));
	ToastSlot->SetVerticalAlignment(VAlign_Center);
	Toast = ToastPanel;
	Toast->SetVisibility(ESlateVisibility::Collapsed);
	Place(Toast, FVector2D(0.5f, 1.f), FVector2D(0.f, -210.f));

	UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	HintRow->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("TAB")), FText::FromString(TEXT("Inventário"))));
	HintRow->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("B")), FText::FromString(TEXT("Fabricação"))))
		->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	HintRow->SetRenderOpacity(0.8f);
	Hints = HintRow;
	Place(Hints, FVector2D(0.f, 1.f), FVector2D(28.f, -24.f));
}

void UIoAHudWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (Hints)
	{
		Hints->SetVisibility(bOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UIoAHudWidget::ShowGain(UIoAItemData* Item, int32 Count)
{
	if (!Toast)
	{
		return;
	}
	ToastText->SetText(FText::Format(FText::FromString(TEXT("+{0} {1}")), FText::AsNumber(Count), IoAUI::ItemName(Item)));
	if (UTexture2D* Icon = IoAUI::ItemIcon(Item))
	{
		ToastIcon->SetBrushFromTexture(Icon);
		ToastIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		ToastIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
	Toast->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastTimeLeft = 2.f;
}

void UIoAHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (ToastTimeLeft > 0.f)
	{
		ToastTimeLeft -= InDeltaTime;
		Toast->SetRenderOpacity(FMath::Clamp(ToastTimeLeft / 0.4f, 0.f, 1.f));
		if (ToastTimeLeft <= 0.f)
		{
			Toast->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const UIoAInventoryComponent* Inv = Inventory.Get();
	const AIoAResourceNode* Node = (Inv && !bPanelOpen) ? Inv->FindResourceInReach() : nullptr;
	if (Node && Node->Yield)
	{
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Coletar {0}")), IoAUI::ItemName(Node->Yield)));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Prompt->SetVisibility(ESlateVisibility::Collapsed);
	}
}
