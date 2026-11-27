#include "IoAScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "IoAInventoryComponent.h"

void UIoAPanelAction::Run()
{
	if (OnRun)
	{
		OnRun();
	}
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
	if (bRefreshPending)
	{
		bRefreshPending = false;
		Refresh();
	}
}
