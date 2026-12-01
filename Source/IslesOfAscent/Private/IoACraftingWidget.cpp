#include "IoACraftingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoABuildComponent.h"
#include "IoACraftingStation.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoAUIStyle.h"
#include "Styling/CoreStyle.h"

namespace
{
	FSlateChildSize FillSize(float Weight)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Weight;
		return Size;
	}

	struct FCategoryTab
	{
		TOptional<EIoAItemCategory> Category;
		const TCHAR* Glyph;
		const TCHAR* Label;
	};

	const FCategoryTab CategoryTabs[] = {
		{{}, TEXT("Todos"), TEXT("Todos")},
		{EIoAItemCategory::Tool, TEXT("Ferramentas"), TEXT("Ferramentas")},
		{EIoAItemCategory::Clothing, TEXT("Roupas"), TEXT("Roupas")},
		{EIoAItemCategory::Material, TEXT("Materiais"), TEXT("Materiais")},
	};
}

void UIoACraftingWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>();
	Frame->SetWidthOverride(1120.f);
	Frame->SetHeightOverride(640.f);
	UCanvasPanelSlot* FrameSlot = Root->AddChildToCanvas(Frame);
	FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	FrameSlot->SetAutoSize(true);

	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->AddChild(Screen);
	Screen->AddChildToVerticalBox(IoAUI::MakeHeader(WidgetTree, FText::FromString(TEXT("Fabricação")), FText::FromString(TEXT("B"))));
	StationLabel = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 18, true, IoAUI::Gold);
	Screen->AddChildToVerticalBox(StationLabel)->SetPadding(FMargin(28.f, 8.f, 0.f, 0.f));

	UBorder* TabPanel = IoAUI::MakePanel(WidgetTree, FMargin(16.f, 8.f));
	Screen->AddChildToVerticalBox(TabPanel)->SetPadding(FMargin(0.f, 10.f));
	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	TabPanel->SetContent(Tabs);

	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UBorder* ListPanel = IoAUI::MakePanel(WidgetTree, FMargin(14.f));
	UHorizontalBoxSlot* ListSlot = Body->AddChildToHorizontalBox(ListPanel);
	ListSlot->SetSize(FillSize(0.45f));
	ListSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	RecipeList = WidgetTree->ConstructWidget<UScrollBox>();
	ListPanel->SetContent(RecipeList);

	UBorder* DetailPanel = IoAUI::MakePanel(WidgetTree, FMargin(40.f, 18.f));
	UHorizontalBoxSlot* DetailSlot = Body->AddChildToHorizontalBox(DetailPanel);
	DetailSlot->SetSize(FillSize(0.55f));
	DetailSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Detail = WidgetTree->ConstructWidget<UVerticalBox>();
	DetailPanel->SetContent(Detail);
}

TArray<UIoARecipeData*> UIoACraftingWidget::VisibleRecipes() const
{
	TArray<UIoARecipeData*> Out;
	if (const UIoAInventoryComponent* Inv = Inventory.Get())
	{
		for (UIoARecipeData* Recipe : Inv->GetCraftableRecipes())
		{
			if (Recipe && Recipe->Result && Recipe->RequiredStation == StationId && (!Recipe->Placeable || Recipe->Placeable->bBuildFromCrafting) && (!Category.IsSet() || Recipe->Result->ItemCategory == Category.GetValue()))
			{
				Out.Add(Recipe);
			}
		}
	}
	return Out;
}

void UIoACraftingWidget::BuildTabs()
{
	Tabs->ClearChildren();
	for (const FCategoryTab& Tab : CategoryTabs)
	{
		const bool bActive = Tab.Category == Category;
		UButton* Button = IoAUI::MakeButton(WidgetTree, bActive);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Button->SetContent(Row);
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(Tab.Glyph), 26.f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(Tab.Label), 17, true));
		LabelSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);

		const TOptional<EIoAItemCategory> TabCategory = Tab.Category;
		OnClick(Button, [this, TabCategory] { Category = TabCategory; RequestRefresh(); });

		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetPadding(FMargin(6.f, 0.f));
		TabSlot->SetHorizontalAlignment(HAlign_Fill);
	}
}

void UIoACraftingWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Tabs)
	{
		return;
	}
	Actions.Reset();
	BuildTabs();
	StationLabel->SetText(StationId.IsNone() ? FText::FromString(TEXT("Feito à mão")) : StationName);

	const TArray<UIoARecipeData*> Recipes = VisibleRecipes();
	if (!Selected.IsValid() || !Recipes.Contains(Selected.Get()))
	{
		Selected = Recipes.IsEmpty() ? nullptr : Recipes[0];
	}

	RecipeList->ClearChildren();
	for (UIoARecipeData* Recipe : Recipes)
	{
		UButton* Button = IoAUI::MakeButton(WidgetTree, Recipe == Selected.Get());
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Row))->SetHorizontalAlignment(HAlign_Left);
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 54.f))->SetVerticalAlignment(VAlign_Center);
		const bool bCan = Inv->CanCraft(Recipe);
		UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(
			IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Recipe->Result), 19, true, bCan ? IoAUI::Text : IoAUI::TextDim));
		NameSlot->SetPadding(FMargin(22.f, 0.f, 0.f, 0.f));
		NameSlot->SetVerticalAlignment(VAlign_Center);

		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
		OnClick(Button, [this, WeakRecipe] { Selected = WeakRecipe; RequestRefresh(); });
		UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(RecipeList->AddChild(Button));
		RowSlot->SetPadding(FMargin(0.f, 4.f));
	}
	if (Recipes.IsEmpty())
	{
		RecipeList->AddChild(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Nenhuma receita nesta categoria")), 15, false, IoAUI::TextDim));
	}

	BuildDetail(Selected.Get());
}

void UIoACraftingWidget::BuildDetail(UIoARecipeData* Recipe)
{
	Detail->ClearChildren();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Recipe || !Inv)
	{
		return;
	}

	UVerticalBoxSlot* TitleSlot = Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Recipe->Result), 28, true));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);

	UVerticalBoxSlot* IconSlot = Detail->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 150.f));
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 10.f));

	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		const int32 Have = Inv->CountItem(Ingredient.Item);
		const bool bEnough = Have >= Ingredient.Count;
		UBorder* Row = WidgetTree->ConstructWidget<UBorder>();
		Row->SetBrush(IoAUI::RoundedBrush(IoAUI::CellFill, bEnough ? IoAUI::GoldDim : IoAUI::Disabled, 10.f, 1.2f));
		Row->SetPadding(FMargin(30.f, 4.f));
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Line);
		Line->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Ingredient.Item), 38.f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* TextSlot = Line->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree,
			FText::Format(FText::FromString(TEXT("{0}  {1}/{2}")), IoAUI::ItemName(Ingredient.Item), FText::AsNumber(Have), FText::AsNumber(Ingredient.Count)),
			16, false, bEnough ? IoAUI::Text : IoAUI::TextDim));
		TextSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
		TextSlot->SetVerticalAlignment(VAlign_Center);
		Detail->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 4.f));
	}

	const bool bCan = Inv->CanCraft(Recipe);
	UButton* Craft = IoAUI::MakeButton(WidgetTree, bCan);
	Craft->SetIsEnabled(bCan);
	const bool bPlace = Recipe->Placeable != nullptr;
	UTextBlock* CraftLabel = IoAUI::MakeText(WidgetTree, FText::FromString(bPlace ? TEXT("Construir") : TEXT("Fabricar")), 24, true, bCan ? IoAUI::Text : IoAUI::TextDim);
	Craft->SetContent(CraftLabel);
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
	if (bPlace)
	{
		// Pieces built from here (campfire) are placed right away: close the screen and show the ghost, no hammer needed.
		OnClick(Craft, [this, WeakInv, WeakRecipe]
		{
			UIoABuildComponent* Build = WeakInv.IsValid() ? WeakInv->GetOwner()->FindComponentByClass<UIoABuildComponent>() : nullptr;
			if (Build)
			{
				WeakInv->ToggleScreen(this);
				Build->Select(WeakRecipe.Get());
			}
		});
	}
	else
	{
		OnClick(Craft, [WeakInv, WeakRecipe] { if (WeakInv.IsValid()) WeakInv->RequestCraft(WeakRecipe.Get()); });
	}
	UVerticalBoxSlot* CraftSlot = Detail->AddChildToVerticalBox(Craft);
	CraftSlot->SetPadding(FMargin(40.f, 18.f, 40.f, 4.f));

	const bool bAtStation = Inv->IsNearStation(Recipe->RequiredStation);
	const FText StatusText = bCan ? FText::FromString(TEXT("Pronto para fabricar"))
		: !bAtStation ? FText::Format(FText::FromString(TEXT("Requer {0} por perto")), AIoACraftingStation::NameOf(this, Recipe->RequiredStation))
		: FText::FromString(TEXT("Faltam materiais"));
	UTextBlock* Status = IoAUI::MakeText(WidgetTree, StatusText, 15, false, bCan ? IoAUI::Gold : IoAUI::TextDim);
	Status->SetFont(FCoreStyle::GetDefaultFontStyle("Italic", 15));
	Detail->AddChildToVerticalBox(Status)->SetHorizontalAlignment(HAlign_Center);
}

void UIoACraftingWidget::SetStation(FName InStationId, const FText& InStationName)
{
	if (StationId != InStationId)
	{
		Selected = nullptr;
		Category.Reset();
	}
	StationId = InStationId;
	StationName = InStationName;
	RequestRefresh();
}
