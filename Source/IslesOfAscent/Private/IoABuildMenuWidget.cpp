#include "IoABuildMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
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
	UVerticalBox* Screen = nullptr;
	UWidget* Frame = IoAUI::MakeFrame(WidgetTree, FText::FromString(TEXT("Construção")), TEXT("Ferramentas"), FText::FromString(TEXT("Botão direito")), Screen);
	SetScreenFrame(Frame);

	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Tabs);
	Screen->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.35f))->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	UVerticalBox* Panel = WidgetTree->ConstructWidget<UVerticalBox>();
	Screen->AddChildToVerticalBox(Panel);
	// The cards scroll (mouse wheel) once there are more than fit on screen.
	USizeBox* Limit = WidgetTree->ConstructWidget<USizeBox>();
	Limit->SetMaxDesiredHeight(MaxListHeight);
	Panel->AddChildToVerticalBox(Limit);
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

	// Unlocked constructions, then the kit pieces waiting in the bag, each under its kit's tab.
	TArray<UIoARecipeData*> Buildable;
	for (UIoARecipeData* Recipe : Inv->TechTree->Recipes)
	{
		if (Recipe && Recipe->Placeable && !Recipe->Placeable->bBuildFromCrafting && !Recipe->Placeable->Boat && Recipe->Result && Inv->IsRecipeUnlocked(Recipe))
		{
			Buildable.Add(Recipe);
		}
	}
	TArray<const UIoAItemData*> Carried;
	for (const FIoAItemStack& Stack : Inv->GetItems())
	{
		const UIoARecipeData* Place = Stack.Item ? Stack.Item->PlaceRecipe.Get() : nullptr;
		if (Place && Place->Placeable && !Place->Placeable->bBuildFromCrafting)
		{
			Carried.AddUnique(Stack.Item);
		}
	}

	// Only kits with something to place get a tab; an empty current tab falls back to the first one that has.
	struct FKitTab
	{
		EIoABuildKit Kit;
		const TCHAR* Label;
	};
	const FKitTab KitTabs[] = {{EIoABuildKit::Thatch, TEXT("Palha")}, {EIoABuildKit::Wood, TEXT("Madeira")}, {EIoABuildKit::Other, TEXT("Outros")}};
	auto HasPieces = [&Buildable, &Carried](EIoABuildKit Kit)
	{
		return Buildable.ContainsByPredicate([Kit](const UIoARecipeData* R) { return R->Placeable->Kit == Kit; })
			|| Carried.ContainsByPredicate([Kit](const UIoAItemData* I) { return I->PlaceRecipe->Placeable->Kit == Kit; });
	};
	if (!HasPieces(Tab))
	{
		for (const FKitTab& KitTab : KitTabs)
		{
			if (HasPieces(KitTab.Kit))
			{
				Tab = KitTab.Kit;
				break;
			}
		}
	}
	Tabs->ClearChildren();
	for (const FKitTab& KitTab : KitTabs)
	{
		if (!HasPieces(KitTab.Kit))
		{
			continue;
		}
		UButton* Button = IoAUI::MakeTab(WidgetTree, FText::FromString(KitTab.Label), KitTab.Kit == Tab);
		const EIoABuildKit Kit = KitTab.Kit;
		OnClick(Button, [this, Kit] { Tab = Kit; RequestRefresh(); });
		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetPadding(FMargin(6.f, 0.f));
	}

	int32 Index = 0;
	for (UIoARecipeData* Recipe : Buildable)
	{
		if (Recipe->Placeable->Kit != Tab)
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
	// Pieces made at a workbench (wood kit) wait in the bag: each card places one of them.
	for (const UIoAItemData* Item : Carried)
	{
		UIoARecipeData* Place = Item->PlaceRecipe.Get();
		if (Place->Placeable->Kit != Tab)
		{
			continue;
		}
		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Place;
		AddCard(Index++, IoAUI::ItemIcon(Item), IoAUI::ItemName(Item), FText::Format(FText::FromString(TEXT("Na mochila: {0}")), FText::AsNumber(Inv->CountItem(Item))), true,
			Build->GetSelected() == Place, [WeakBuild, WeakRecipe, Close] { if (WeakBuild.IsValid()) WeakBuild->Select(WeakRecipe.Get()); Close(); });
	}
	AddCard(Index, IoAUI::ItemIcon(Inv->GetEquipped(EIoAEquipSlot::Hand)), FText::FromString(TEXT("Desmontar")), FText::FromString(TEXT("Devolve metade\ndo material")), true,
		Build->IsDemolishing(), [WeakBuild, Close] { if (WeakBuild.IsValid()) WeakBuild->SelectDemolish(); Close(); });
}
