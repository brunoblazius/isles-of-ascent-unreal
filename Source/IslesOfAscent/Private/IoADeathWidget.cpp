#include "IoADeathWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoAUIStyle.h"
#include "IoAVitalsComponent.h"

void UIoADeathWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.05f, 0.f, 0.f, 0.55f));
	UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dim);
	DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	DimSlot->SetOffsets(FMargin(0.f));

	Box = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* BoxSlot = Root->AddChildToCanvas(Box);
	BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	BoxSlot->SetAutoSize(true);
}

void UIoADeathWidget::Refresh()
{
	if (!Box)
	{
		return;
	}
	Actions.Reset();
	Box->ClearChildren();
	UTextBlock* Title = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Você morreu")), 48, true, FLinearColor(1.f, 0.82f, 0.72f, 1.f));
	Title->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Title);
	const bool bBed = Vitals.IsValid() && Vitals->HasBed();
	UTextBlock* Where = IoAUI::MakeText(WidgetTree, FText::FromString(bBed ? TEXT("Você vai acordar na sua cama.") : TEXT("Sem cama: você volta ao ponto de início.")), 18, false, IoAUI::Text);
	Where->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Where)->SetPadding(FMargin(0.f, 8.f, 0.f, 26.f));

	UButton* Respawn = IoAUI::MakeButton(WidgetTree, true);
	UTextBlock* Label = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Renascer")), 26, true);
	Label->SetJustification(ETextJustify::Center);
	Respawn->SetContent(Label);
	OnClick(Respawn, [this] { if (Vitals.IsValid()) Vitals->RequestRespawn(); });
	Box->AddChildToVerticalBox(Respawn)->SetHorizontalAlignment(HAlign_Center);
}
