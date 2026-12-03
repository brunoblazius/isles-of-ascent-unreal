#include "IoABodySelectWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoABodyData.h"
#include "IoAInventoryComponent.h"
#include "IoAUIStyle.h"

namespace
{
	constexpr float PortraitSize = 300.f;
}

void UIoABodySelectWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(28.f, 22.f));
	UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Box);
	UTextBlock* Title = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Escolha seu personagem")), 26, true, IoAUI::Gold);
	Title->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Title);
	UTextBlock* Hint = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Você começa só com a roupa do corpo. A escolha fica salva.")), 14, false, IoAUI::TextDim);
	Hint->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Hint)->SetPadding(FMargin(0.f, 4.f, 0.f, 18.f));
	Cards = WidgetTree->ConstructWidget<UHorizontalBox>();
	Box->AddChildToVerticalBox(Cards)->SetHorizontalAlignment(HAlign_Center);
}

void UIoABodySelectWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Cards)
	{
		return;
	}
	Actions.Reset();
	Cards->ClearChildren();

	for (UIoABodyData* Body : Inv->Bodies)
	{
		if (!Body)
		{
			continue;
		}
		UButton* Button = IoAUI::MakeButton(WidgetTree, Inv->GetBodyType() == Body);
		UVerticalBox* Card = WidgetTree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Card);
		Card->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, Body->Portrait.LoadSynchronous(), PortraitSize))->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Name = IoAUI::MakeText(WidgetTree, Body->DisplayName.IsEmpty() ? FText::FromName(Body->GetFName()) : Body->DisplayName, 20, true);
		Name->SetJustification(ETextJustify::Center);
		Card->AddChildToVerticalBox(Name)->SetPadding(FMargin(0.f, 10.f, 0.f, 4.f));

		TWeakObjectPtr<UIoABodyData> WeakBody = Body;
		OnClick(Button, [this, WeakBody]
		{
			if (UIoAInventoryComponent* Owner = Inventory.Get(); Owner && WeakBody.IsValid())
			{
				Owner->RequestChooseBody(WeakBody.Get());
				Owner->ToggleScreen(this);
			}
		});
		Cards->AddChildToHorizontalBox(Button)->SetPadding(FMargin(10.f, 0.f));
	}
}
