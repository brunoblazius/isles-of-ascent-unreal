#include "IoABuildMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoABuildComponent.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoATechTree.h"
#include "IoAUIStyle.h"

namespace
{
	constexpr int32 CardColumns = 5;
	constexpr float CardWidth = 190.f;
	constexpr float CardHeight = 250.f;
	constexpr float MaxListHeight = 640.f;
}

void UIoABuildMenuWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(Screen);
	ScreenSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ScreenSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ScreenSlot->SetAutoSize(true);

	Screen->AddChildToVerticalBox(IoAUI::MakeHeader(WidgetTree, FText::FromString(TEXT("Construção")), FText::FromString(TEXT("Botão direito"))));
	UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(18.f));
	Screen->AddChildToVerticalBox(Panel)->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	// The cards scroll (mouse wheel) once there are more than fit on screen.
	USizeBox* Limit = WidgetTree->ConstructWidget<USizeBox>();
	Limit->SetMaxDesiredHeight(MaxListHeight);
	Panel->SetContent(Limit);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Limit->AddChild(Scroll);
	Cards = WidgetTree->ConstructWidget<UUniformGridPanel>();
	Cards->SetSlotPadding(FMargin(6.f));
	Scroll->AddChild(Cards);
}

void UIoABuildMenuWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	UIoABuildComponent* Build = Builder.Get();
	if (!Inv || !Build || !Cards || !Inv->TechTree)
	{
		return;
	}
	Actions.Reset();
	Cards->ClearChildren();

	auto AddCard = [this](int32 Index, UTexture2D* Icon, const FText& Name, const FText& Cost, bool bAffordable, bool bSelected, TFunction<void()> OnPick)
	{
		UButton* Button = IoAUI::MakeButton(WidgetTree, bSelected);
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Box);
		Box->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, Icon, 96.f, bAffordable ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.45f)))
			->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Title = IoAUI::MakeText(WidgetTree, Name, 16, true, bAffordable ? IoAUI::Text : IoAUI::TextDim);
		Title->SetJustification(ETextJustify::Center);
		Title->SetAutoWrapText(true);
		Box->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 6.f, 0.f, 2.f));
		UTextBlock* CostText = IoAUI::MakeText(WidgetTree, Cost, 12, false, bAffordable ? IoAUI::Gold : IoAUI::TextDim);
		CostText->SetJustification(ETextJustify::Center);
		CostText->SetAutoWrapText(true);
		Box->AddChildToVerticalBox(CostText);
		OnClick(Button, MoveTemp(OnPick));

		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(CardWidth);
		Size->SetHeightOverride(CardHeight);
		Size->AddChild(Button);
		Cards->AddChildToUniformGrid(Size, Index / CardColumns, Index % CardColumns);
	};

	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<UIoABuildComponent> WeakBuild = Build;
	auto Close = [this, WeakInv] { if (WeakInv.IsValid()) WeakInv->ToggleScreen(this); };

	int32 Index = 0;
	for (UIoARecipeData* Recipe : Inv->TechTree->Recipes)
	{
		if (!Recipe || !Recipe->Placeable || Recipe->Placeable->bBuildFromCrafting || !Recipe->Result || !Inv->IsRecipeUnlocked(Recipe))
		{
			continue;
		}
		FString Cost;
		bool bAffordable = true;
		for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
		{
			const int32 Have = Inv->CountItem(Ingredient.Item);
			bAffordable &= Have >= Ingredient.Count;
			Cost += FString::Printf(TEXT("%s%s %d/%d"), Cost.IsEmpty() ? TEXT("") : TEXT("\n"), *IoAUI::ItemName(Ingredient.Item).ToString(), Have, Ingredient.Count);
		}
		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
		AddCard(Index++, IoAUI::ItemIcon(Recipe->Result), IoAUI::ItemName(Recipe->Result), FText::FromString(Cost), bAffordable,
			Build->GetSelected() == Recipe, [WeakBuild, WeakRecipe, Close] { if (WeakBuild.IsValid()) WeakBuild->Select(WeakRecipe.Get()); Close(); });
	}
	AddCard(Index, IoAUI::ItemIcon(Inv->GetEquipped(EIoAEquipSlot::Hand)), FText::FromString(TEXT("Desmontar")), FText::FromString(TEXT("Devolve metade\ndo material")), true,
		Build->IsDemolishing(), [WeakBuild, Close] { if (WeakBuild.IsValid()) WeakBuild->SelectDemolish(); Close(); });
}
