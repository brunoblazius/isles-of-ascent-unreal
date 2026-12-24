#include "IoAItemSlotWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "IoAUIStyle.h"
#include "InputCoreTypes.h"

void UIoAItemSlotWidget::Setup(float InWidth, float InHeight)
{
	Width = InWidth;
	Height = InHeight > 0.f ? InHeight : InWidth;
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(Width);
	Size->SetHeightOverride(Height);
	WidgetTree->RootWidget = Size;

	Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetPadding(FMargin(4.f));
	Size->AddChild(Frame);

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();
	Frame->SetContent(Layers);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UOverlaySlot* ColumnSlot = Layers->AddChildToOverlay(Column);
	ColumnSlot->SetHorizontalAlignment(HAlign_Center);
	ColumnSlot->SetVerticalAlignment(VAlign_Center);
	Icon = IoAUI::MakeImage(WidgetTree, nullptr, FMath::Min(Width, Height) * 0.66f);
	Column->AddChildToVerticalBox(Icon)->SetHorizontalAlignment(HAlign_Center);
	LabelText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 14, false, IoAUI::Text);
	LabelText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* LabelSlot = Column->AddChildToVerticalBox(LabelText);
	LabelSlot->SetHorizontalAlignment(HAlign_Center);
	LabelSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));

	CountText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 16, true, IoAUI::Text);
	CountText->SetShadowOffset(FVector2D(1.5f, 1.5f));
	CountText->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
	UOverlaySlot* CountSlot = Layers->AddChildToOverlay(CountText);
	CountSlot->SetHorizontalAlignment(HAlign_Right);
	CountSlot->SetVerticalAlignment(VAlign_Bottom);
	CountSlot->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));
	WearHolder = WidgetTree->ConstructWidget<UBorder>();
	WearHolder->SetBrushColor(FLinearColor::Transparent);
	WearHolder->SetPadding(FMargin(0.f));
	WearHolder->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* WearSlot = Layers->AddChildToOverlay(WearHolder);
	WearSlot->SetHorizontalAlignment(HAlign_Center);
	WearSlot->SetVerticalAlignment(VAlign_Bottom);
	UpdateLook();
}

void UIoAItemSlotWidget::SetItem(UIoAItemData* InItem, int32 InCount, float InWear)
{
	Wear = InWear;
	Item = InItem;
	Count = InCount;
	if (WearHolder)
	{
		WearHolder->SetContent(IoAUI::MakeWearBar(WidgetTree, Item, Wear, Width * 0.7f));
	}
	UpdateLook();
	UpdateTooltip();
}

void UIoAItemSlotWidget::SetPlaceholder(UTexture2D* Glyph, const FText& InLabel)
{
	PlaceholderGlyph = Glyph;
	PlaceholderLabel = InLabel;
	UpdateLook();
}

void UIoAItemSlotWidget::SetLabel(const FText& InLabel)
{
	Label = InLabel;
	UpdateLook();
}

void UIoAItemSlotWidget::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	UpdateLook();
}

void UIoAItemSlotWidget::SetSource(EIoASlotSource InSource, int32 InIndex, AActor* InActor, EIoAEquipSlot InEquipSlot)
{
	Source = InSource;
	SourceIndex = InIndex;
	SourceActor = InActor;
	EquipSlot = InEquipSlot;
}

void UIoAItemSlotWidget::UpdateLook()
{
	if (!Frame)
	{
		return;
	}
	const bool bLit = bHovered || bDragOver || bSelected;
	Frame->SetBrush(IoAUI::RoundedBrush(bLit ? IoAUI::CellHover : IoAUI::CellFill, bLit ? IoAUI::Gold : IoAUI::CellOutline, 10.f, bLit ? 2.f : 1.2f));

	const float IconSize = FMath::Min(Width, Height) * (Label.IsEmpty() && PlaceholderLabel.IsEmpty() ? 0.66f : 0.5f);
	FSlateBrush Brush;
	Brush.ImageSize = FVector2D(IconSize, IconSize);
	if (Item)
	{
		Brush.SetResourceObject(IoAUI::ItemIcon(Item));
		Icon->SetColorAndOpacity(FLinearColor::White);
	}
	else
	{
		Brush.SetResourceObject(PlaceholderGlyph.Get());
		Icon->SetColorAndOpacity(FLinearColor(IoAUI::Text.R, IoAUI::Text.G, IoAUI::Text.B, 0.35f));
	}
	Icon->SetBrush(Brush);
	Icon->SetVisibility(Brush.GetResourceObject() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const FText Caption = !Label.IsEmpty() ? Label : PlaceholderLabel;
	LabelText->SetText(Caption);
	LabelText->SetColorAndOpacity(FSlateColor(Item || Label.IsEmpty() ? IoAUI::Text : IoAUI::TextDim));
	LabelText->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	CountText->SetText(Item && Count > 1 ? FText::AsNumber(Count) : FText::GetEmpty());
}

void UIoAItemSlotWidget::UpdateTooltip()
{
	if (!Item)
	{
		SetToolTip(nullptr);
		return;
	}
	SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Item, Count, Hint, Wear));
}

void UIoAItemSlotWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = true;
	UpdateLook();
	if (OnHoverChanged)
	{
		OnHoverChanged();
	}
}

void UIoAItemSlotWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
	bPressed = false;
	UpdateLook();
	if (OnHoverChanged)
	{
		OnHoverChanged();
	}
}

FReply UIoAItemSlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		if (OnRightClick)
		{
			OnRightClick();
		}
		return FReply::Handled();
	}
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = true;
		if (Item && bDraggable)
		{
			return FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
		}
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UIoAItemSlotWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && bPressed)
	{
		bPressed = false;
		if (!bDragging && OnLeftClick)
		{
			OnLeftClick();
		}
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

void UIoAItemSlotWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	bPressed = false;
	if (!Item)
	{
		return;
	}
	UIoAItemDragOp* Op = NewObject<UIoAItemDragOp>(this);
	Op->Source = Source;
	Op->Index = SourceIndex;
	Op->Item = Item;
	Op->Count = Count;
	Op->EquipSlot = EquipSlot;
	Op->SourceActor = SourceActor;
	Op->Pivot = EDragPivot::CenterCenter;

	// The dragged picture: the icon on a lit cell, a little smaller than the slot.
	UIoAItemSlotWidget* Visual = CreateWidget<UIoAItemSlotWidget>(this, GetClass());
	Visual->Setup(Width * 0.9f, Height * 0.9f);
	Visual->SetItem(Item, Count, Wear);
	Visual->SetSelected(true);
	Visual->SetRenderOpacity(0.9f);
	Op->DefaultDragVisual = Visual;
	bDragging = true;
	SetRenderOpacity(0.45f);
	OutOperation = Op;
}

bool UIoAItemSlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bDragOver = false;
	UpdateLook();
	UIoAItemDragOp* Op = Cast<UIoAItemDragOp>(InOperation);
	if (Op && OnDropped)
	{
		OnDropped(Op);
		return true;
	}
	return false;
}

void UIoAItemSlotWidget::NativeOnDragEnter(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (OnDropped && Cast<UIoAItemDragOp>(InOperation))
	{
		bDragOver = true;
		UpdateLook();
	}
}

void UIoAItemSlotWidget::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bDragOver = false;
	UpdateLook();
}

void UIoAItemSlotWidget::NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	bDragging = false;
	SetRenderOpacity(1.f);
}
