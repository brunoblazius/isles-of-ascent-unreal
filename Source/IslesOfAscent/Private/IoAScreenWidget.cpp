#include "IoAScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "IoAInventoryComponent.h"
#include "IoAItemSlotWidget.h"

void UIoAPanelAction::Run()
{
	if (OnRun)
	{
		OnRun();
	}
}

void UIoAPanelAction::RunValue(float Value)
{
	if (OnValue)
	{
		OnValue(Value);
	}
}

void UIoAScreenWidget::OnSlide(USlider* Slider, TFunction<void(float)> Change, TFunction<void()> Done)
{
	UIoAPanelAction* Action = NewObject<UIoAPanelAction>(this);
	Action->OnValue = MoveTemp(Change);
	Action->OnRun = MoveTemp(Done);
	Actions.Add(Action);
	Slider->OnValueChanged.AddDynamic(Action, &UIoAPanelAction::RunValue);
	Slider->OnMouseCaptureEnd.AddDynamic(Action, &UIoAPanelAction::Run);
	Slider->OnControllerCaptureEnd.AddDynamic(Action, &UIoAPanelAction::Run);
}

void UIoAScreenWidget::Init(UIoAInventoryComponent* InInventory)
{
	Inventory = InInventory;
	InInventory->OnInventoryChanged.AddDynamic(this, &UIoAScreenWidget::HandleInventoryChanged);
	SetVisibility(ESlateVisibility::Collapsed);
}

TSharedRef<SWidget> UIoAScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UIoAScreenWidget::SetOpen(bool bInOpen)
{
	bOpen = bInOpen;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bOpen)
	{
		OpenTime = 0.f;
		if (AnimatedFrame)
		{
			AnimatedFrame->SetRenderOpacity(0.f);
		}
		Refresh();
	}
}

void UIoAScreenWidget::OnClick(UButton* Button, TFunction<void()> Callback)
{
	UIoAPanelAction* Action = NewObject<UIoAPanelAction>(this);
	Action->OnRun = MoveTemp(Callback);
	Actions.Add(Action);
	Button->OnClicked.AddDynamic(Action, &UIoAPanelAction::Run);
}

void UIoAScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bOpen)
	{
		OpenTime += InDeltaTime;
		// Opening: fade in and grow from 96% with an ease-out over a fifth of a second.
		const float T = FMath::Clamp(OpenTime / 0.2f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Pow(1.f - T, 3.f);
		if (AnimatedFrame)
		{
			AnimatedFrame->SetRenderOpacity(Ease);
			AnimatedFrame->SetRenderScale(FVector2D(FMath::Lerp(0.96f, 1.f, Ease)));
		}
		if (Blur)
		{
			Blur->SetBlurStrength(6.f * Ease);
		}
	}
	if (bRefreshPending)
	{
		bRefreshPending = false;
		Refresh();
	}
}

void UIoAScreenWidget::OnHover(UButton* Button, TFunction<void()> Enter, TFunction<void()> Leave)
{
	UIoAPanelAction* EnterAction = NewObject<UIoAPanelAction>(this);
	EnterAction->OnRun = MoveTemp(Enter);
	UIoAPanelAction* LeaveAction = NewObject<UIoAPanelAction>(this);
	LeaveAction->OnRun = MoveTemp(Leave);
	Actions.Add(EnterAction);
	Actions.Add(LeaveAction);
	Button->OnHovered.AddDynamic(EnterAction, &UIoAPanelAction::Run);
	Button->OnUnhovered.AddDynamic(LeaveAction, &UIoAPanelAction::Run);
}

void UIoAScreenWidget::SetScreenFrame(UWidget* Frame, bool bFillScreen)
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;

	Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
	Blur->SetBlurStrength(6.f);
	UOverlaySlot* BlurSlot = Root->AddChildToOverlay(Blur);
	BlurSlot->SetHorizontalAlignment(HAlign_Fill);
	BlurSlot->SetVerticalAlignment(VAlign_Fill);

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.01f, 0.f, 0.5f));
	UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
	DimSlot->SetHorizontalAlignment(HAlign_Fill);
	DimSlot->SetVerticalAlignment(VAlign_Fill);

	if (bFillScreen)
	{
		// Takes most of the view at any resolution or aspect (about 96% of a 1080-unit-high view).
		UOverlaySlot* FillSlot = Root->AddChildToOverlay(Frame);
		FillSlot->SetHorizontalAlignment(HAlign_Fill);
		FillSlot->SetVerticalAlignment(VAlign_Fill);
		FillSlot->SetPadding(FMargin(40.f, 22.f));
		Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		AnimatedFrame = Frame;
		return;
	}
	// Fits any resolution: the frame keeps its layout and only shrinks when the view is too small for it.
	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	UOverlaySlot* FitSlot = Root->AddChildToOverlay(Fit);
	FitSlot->SetHorizontalAlignment(HAlign_Fill);
	FitSlot->SetVerticalAlignment(VAlign_Fill);
	FitSlot->SetPadding(FMargin(24.f));
	Fit->AddChild(Frame);
	Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	AnimatedFrame = Frame;
}

bool UIoAScreenWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const UIoAItemDragOp* Op = Cast<UIoAItemDragOp>(InOperation);
	UIoAInventoryComponent* Inv = Inventory.Get();
	const bool bOutside = AnimatedFrame && !AnimatedFrame->GetCachedGeometry().IsUnderLocation(InDragDropEvent.GetScreenSpacePosition());
	if (!Op || !Inv || !bOutside || (Op->Source != EIoASlotSource::Bag && Op->Source != EIoASlotSource::Equip))
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}
	if (Op->Source == EIoASlotSource::Bag)
	{
		Inv->RequestDropBagSlot(Op->Index);
	}
	else
	{
		Inv->RequestDropEquipped(Op->EquipSlot);
	}
	RequestRefresh();
	return true;
}

UIoAItemSlotWidget* UIoAScreenWidget::MakeSlot(float Width, float Height)
{
	UIoAItemSlotWidget* Cell = CreateWidget<UIoAItemSlotWidget>(this, UIoAItemSlotWidget::StaticClass());
	Cell->Setup(Width, Height);
	return Cell;
}
