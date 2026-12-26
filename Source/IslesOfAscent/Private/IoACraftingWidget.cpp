#include "IoACraftingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoABuildComponent.h"
#include "IoACraftingStation.h"
#include "IoAInventoryComponent.h"
#include "IoAItemSlotWidget.h"
#include "IoARecipeData.h"
#include "IoAStorageComponent.h"
#include "IoATannery.h"
#include "IoAUIStyle.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr int32 OutputColumns = 3;
	constexpr float OutputCell = 100.f;

	struct FCategoryTab
	{
		TOptional<EIoAItemCategory> Category;
		const TCHAR* Label;
	};

	const FCategoryTab CategoryTabs[] = {
		{{}, TEXT("Todas")},
		{EIoAItemCategory::Tool, TEXT("Ferramentas")},
		{EIoAItemCategory::Clothing, TEXT("Roupas")},
		{EIoAItemCategory::Material, TEXT("Materiais")},
	};

	/** Recipe row: soft cell, or warm gold when selected. */
	UButton* MakeRecipeButton(UWidgetTree* Tree, bool bSelected)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		const FLinearColor SelectedFill(0.36f, 0.29f, 0.11f, 0.95f);
		FButtonStyle Style;
		Style.SetNormal(IoAUI::RoundedBrush(bSelected ? SelectedFill : IoAUI::CellFill, bSelected ? IoAUI::GoldBright : IoAUI::CellOutline, 10.f, bSelected ? 2.f : 1.2f));
		Style.SetHovered(IoAUI::RoundedBrush(bSelected ? SelectedFill : IoAUI::CellHover, IoAUI::Gold, 10.f, 2.f));
		Style.SetPressed(IoAUI::RoundedBrush(SelectedFill, IoAUI::GoldBright, 10.f, 2.f));
		Style.SetNormalPadding(FMargin(14.f, 8.f));
		Style.SetPressedPadding(FMargin(14.f, 9.f, 14.f, 7.f));
		Button->SetStyle(Style);
		return Button;
	}

	/** Small square button with a symbol (quantity - / +). */
	UButton* MakeSmallButton(UWidgetTree* Tree, const FString& Label, bool bEnabled)
	{
		UButton* Button = IoAUI::MakeButton(Tree);
		Button->SetIsEnabled(bEnabled);
		Button->SetContent(IoAUI::MakeText(Tree, FText::FromString(Label), 20, true, bEnabled ? IoAUI::Text : IoAUI::TextDim));
		return Button;
	}
}

void UIoACraftingWidget::BuildTree()
{
	UVerticalBox* Body = nullptr;
	UTextBlock* TitleText = nullptr;
	UWidget* Frame = IoAUI::MakeFrame(WidgetTree, FText::FromString(TEXT("Fabricação")), TEXT("Bancada"), FText::FromString(TEXT("B")), Body, nullptr, &TitleText);
	Title = TitleText;
	SetScreenFrame(IoAUI::Sized(WidgetTree, Frame, 1340.f, 0.f));

	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	Body->AddChildToVerticalBox(Tabs)->SetHorizontalAlignment(HAlign_Fill);
	Body->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.35f))->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	Body->AddChildToVerticalBox(Columns);

	// Left: recipes
	UVerticalBox* ListBox = WidgetTree->ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, ListBox, 390.f, 0.f));
	ListTitle = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Receitas")), 26, true);
	ListBox->AddChildToVerticalBox(ListTitle)->SetPadding(FMargin(4.f, 0.f, 0.f, 14.f));
	// The list scrolls once there are more recipes than fit beside the detail.
	RecipeList = WidgetTree->ConstructWidget<UScrollBox>();
	ListBox->AddChildToVerticalBox(IoAUI::Sized(WidgetTree, RecipeList, 0.f, 600.f));

	Columns->AddChildToHorizontalBox(IoAUI::MakeDivider(WidgetTree, true, 0.35f))->SetPadding(FMargin(26.f, 0.f));

	// Middle: the selected recipe
	Detail = WidgetTree->ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(Detail)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Right: this station's output
	OutputDivider = IoAUI::MakeDivider(WidgetTree, true, 0.35f);
	Columns->AddChildToHorizontalBox(OutputDivider)->SetPadding(FMargin(26.f, 0.f));
	Output = WidgetTree->ConstructWidget<UVerticalBox>();
	OutputColumn = IoAUI::Sized(WidgetTree, Output, 360.f, 0.f);
	Columns->AddChildToHorizontalBox(OutputColumn);
}

FName UIoACraftingWidget::GetStation() const
{
	return Station.IsValid() ? Station->StationId : NAME_None;
}

TArray<UIoARecipeData*> UIoACraftingWidget::VisibleRecipes() const
{
	TArray<UIoARecipeData*> Out;
	const FName StationId = GetStation();
	if (const UIoAInventoryComponent* Inv = Inventory.Get())
	{
		for (UIoARecipeData* Recipe : Inv->GetCraftableRecipes())
		{
			if (Recipe && Recipe->Result && Recipe->RequiredStation == StationId && (!Recipe->Placeable || Recipe->Placeable->bBuildFromCrafting)
				&& (!Category.IsSet() || Recipe->Result->ItemCategory == Category.GetValue()))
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
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(CategoryTabs); ++Index)
	{
		const FCategoryTab& Tab = CategoryTabs[Index];
		if (Index > 0)
		{
			UHorizontalBoxSlot* BarSlot = Tabs->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, IoAUI::MakeDivider(WidgetTree, true, 0.5f), 0.f, 30.f));
			BarSlot->SetVerticalAlignment(VAlign_Center);
			BarSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		}
		UButton* Button = IoAUI::MakeTab(WidgetTree, FText::FromString(Tab.Label), !bRepairs && Tab.Category == Category);
		const TOptional<EIoAItemCategory> TabCategory = Tab.Category;
		OnClick(Button, [this, TabCategory] { Category = TabCategory; bRepairs = false; RequestRefresh(); });
		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	// Repairs, with how many pieces could use one here.
	UHorizontalBoxSlot* BarSlot = Tabs->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, IoAUI::MakeDivider(WidgetTree, true, 0.5f), 0.f, 30.f));
	BarSlot->SetVerticalAlignment(VAlign_Center);
	BarSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	const int32 Worn = Repairables().Num();
	UButton* Repair = IoAUI::MakeTab(WidgetTree, FText::FromString(Worn > 0 ? FString::Printf(TEXT("Consertar (%d)"), Worn) : FString(TEXT("Consertar"))), bRepairs);
	OnClick(Repair, [this] { bRepairs = true; RepairIndex = 0; RequestRefresh(); });
	UHorizontalBoxSlot* RepairSlot = Tabs->AddChildToHorizontalBox(Repair);
	RepairSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RepairSlot->SetHorizontalAlignment(HAlign_Fill);
}

TArray<UIoACraftingWidget::FRepairable> UIoACraftingWidget::Repairables() const
{
	TArray<FRepairable> Out;
	const UIoAInventoryComponent* Inv = Inventory.Get();
	const FName Here = GetStation();
	auto Add = [&Out, Inv, Here](UIoAItemData* Item, EIoAEquipSlot WornOn, int32 Index, float Wear)
	{
		const UIoARecipeData* Recipe = Wear > 0.f ? Inv->RepairRecipe(Item) : nullptr;
		if (Recipe && Recipe->RequiredStation == Here)
		{
			Out.Add({Item, WornOn, Index, Wear});
		}
	};
	if (Inv)
	{
		for (int32 Place = 0; Place < static_cast<int32>(EIoAEquipSlot::Count); ++Place)
		{
			const EIoAEquipSlot EquipSlot = static_cast<EIoAEquipSlot>(Place);
			Add(Inv->GetEquipped(EquipSlot), EquipSlot, INDEX_NONE, Inv->GetEquippedWear(EquipSlot));
		}
		for (int32 Index = 0; Index < Inv->GetItems().Num(); ++Index)
		{
			Add(Inv->GetItems()[Index].Item, EIoAEquipSlot::None, Index, Inv->GetItems()[Index].Wear);
		}
	}
	return Out;
}

void UIoACraftingWidget::BuildRepairs()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	const TArray<FRepairable> List = Repairables();
	RecipeList->ClearChildren();
	Detail->ClearChildren();
	if (List.IsEmpty())
	{
		UTextBlock* None = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Nada gasto para consertar aqui")), 17, false, IoAUI::TextDim);
		None->SetAutoWrapText(true);
		RecipeList->AddChild(None);
		UTextBlock* Tip = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Cada peça é consertada onde é fabricada")), 18, false, IoAUI::TextDim);
		Detail->AddChildToVerticalBox(Tip)->SetHorizontalAlignment(HAlign_Center);
		return;
	}
	RepairIndex = FMath::Clamp(RepairIndex, 0, List.Num() - 1);
	for (int32 Row = 0; Row < List.Num(); ++Row)
	{
		const FRepairable& Piece = List[Row];
		UButton* Button = MakeRecipeButton(WidgetTree, Row == RepairIndex);
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Line))->SetHorizontalAlignment(HAlign_Fill);
		Line->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Piece.Item.Get()), 64.f))->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>();
		UTextBlock* Name = IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Piece.Item.Get()), 20, true);
		Name->SetAutoWrapText(true);
		Words->AddChildToVerticalBox(Name);
		Words->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(Piece.Slot != EIoAEquipSlot::None ? TEXT("Em uso") : TEXT("Na mochila")), 14, false, IoAUI::TextDim));
		UVerticalBoxSlot* BarSlot = Words->AddChildToVerticalBox(IoAUI::MakeWearBar(WidgetTree, Piece.Item.Get(), Piece.Wear, 180.f));
		BarSlot->SetHorizontalAlignment(HAlign_Left);  // stretched, it would show the wrong share
		BarSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		UHorizontalBoxSlot* WordsSlot = Line->AddChildToHorizontalBox(Words);
		WordsSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
		WordsSlot->SetVerticalAlignment(VAlign_Center);
		WordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		OnClick(Button, [this, Row] { RepairIndex = Row; RequestRefresh(); });
		Cast<UScrollBoxSlot>(RecipeList->AddChild(Button))->SetPadding(FMargin(0.f, 0.f, 8.f, 10.f));
	}

	const FRepairable Piece = List[RepairIndex];
	UIoAItemData* Item = Piece.Item.Get();
	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Item), 32, true))->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* IconSlot = Detail->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Item), 176.f));
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetPadding(FMargin(0.f, 8.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeWearBar(WidgetTree, Item, Piece.Wear, 260.f))->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* LeftSlot = Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(FString::Printf(TEXT("Durabilidade: %d / %d"),
		FMath::CeilToInt(Item->MaxDurability - Piece.Wear), FMath::RoundToInt(Item->MaxDurability))), 18, false, IoAUI::Gold));
	LeftSlot->SetHorizontalAlignment(HAlign_Center);
	LeftSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.45f))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Materiais do conserto")), 22, true))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	bool bCan = true;
	for (const FIoAItemStack& Part : Inv->RepairCost(Item, Piece.Wear))
	{
		const int32 Have = Inv->CountItem(Part.Item);
		const bool bEnough = Have >= Part.Count;
		bCan &= bEnough;
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Line->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Part.Item), 42.f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Part.Item), 19, false, bEnough ? IoAUI::Text : IoAUI::Warning));
		NameSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Line->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(Have), FText::AsNumber(Part.Count)), 19, true,
			bEnough ? IoAUI::Text : IoAUI::Warning))->SetVerticalAlignment(VAlign_Center);
		Detail->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.f, 6.f));
	}
	UButton* Mend = IoAUI::MakeGoldButton(WidgetTree);
	Mend->SetIsEnabled(bCan);
	Mend->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Consertar")), 26, true, bCan ? IoAUI::TextOnGold : IoAUI::TextDim));
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<AIoACraftingStation> WeakStation = Station;
	OnClick(Mend, [WeakInv, WeakStation, Piece]
	{
		if (WeakInv.IsValid())
		{
			WeakInv->RequestRepair(Piece.Slot, Piece.Index, Piece.Item.Get(), WeakStation.Get());
		}
	});
	Detail->AddChildToVerticalBox(Mend)->SetPadding(FMargin(0.f, 18.f, 0.f, 8.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(bCan ? TEXT("Volta a ficar como novo") : TEXT("Faltam materiais")), 17, false,
		bCan ? IoAUI::Gold : IoAUI::Warning))->SetHorizontalAlignment(HAlign_Center);
}

void UIoACraftingWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Tabs)
	{
		return;
	}
	Actions.Reset();
	CuringText = nullptr;
	BuildTabs();
	Title->SetText(Station.IsValid() ? Station->DisplayName : FText::FromString(TEXT("Fabricação")));

	const TArray<UIoARecipeData*> Recipes = VisibleRecipes();
	if (!Selected.IsValid() || !Recipes.Contains(Selected.Get()))
	{
		Selected = Recipes.IsEmpty() ? nullptr : Recipes[0];
		Quantity = 1;
	}

	ListTitle->SetText(FText::FromString(bRepairs ? TEXT("Peças gastas") : TEXT("Receitas")));
	RecipeList->ClearChildren();
	if (bRepairs)
	{
		BuildRepairs();
	}
	// A forge or a tannery opens on what it makes over time.
	AIoATannery* Work = bRepairs ? nullptr : TimedWork();
	const bool bTimedSelected = Work && (bTimedWork || Recipes.IsEmpty());
	if (const AIoATannery* Timed = Cast<AIoATannery>(Station.Get()))
	{
		ShownCuring = Timed->GetCuring();
	}
	if (Work)
	{
		UButton* Button = MakeRecipeButton(WidgetTree, bTimedSelected);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Row))->SetHorizontalAlignment(HAlign_Fill);
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Work->Leather), 64.f))->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Name = IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Work->Leather), 20, true, bTimedSelected || Inv->CanUseTannery(Work) ? IoAUI::Text : IoAUI::TextDim);
		Name->SetAutoWrapText(true);
		UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
		NameSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Button->SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Work->Leather, 1));
		OnClick(Button, [this] { if (!bTimedWork) { bTimedWork = true; Quantity = 1; } RequestRefresh(); });
		Cast<UScrollBoxSlot>(RecipeList->AddChild(Button))->SetPadding(FMargin(0.f, 0.f, 8.f, 10.f));
	}
	for (UIoARecipeData* Recipe : bRepairs ? TArray<UIoARecipeData*>() : Recipes)
	{
		const bool bIsSelected = !bTimedSelected && Recipe == Selected.Get();
		UButton* Button = MakeRecipeButton(WidgetTree, bIsSelected);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Row))->SetHorizontalAlignment(HAlign_Fill);
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 64.f))->SetVerticalAlignment(VAlign_Center);
		const bool bHasAll = Inv->MaxCraftable(Recipe) > 0;
		UTextBlock* Name = IoAUI::MakeText(WidgetTree, Recipe->GetRecipeName(), 20, true, bHasAll || bIsSelected ? IoAUI::Text : IoAUI::TextDim);
		Name->SetAutoWrapText(true);
		UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
		NameSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Button->SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Recipe->Result, Recipe->ResultCount));

		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
		OnClick(Button, [this, WeakRecipe] { if (bTimedWork || Selected != WeakRecipe) { Selected = WeakRecipe; Quantity = 1; } bTimedWork = false; RequestRefresh(); });
		UScrollBoxSlot* RowSlot = Cast<UScrollBoxSlot>(RecipeList->AddChild(Button));
		RowSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 10.f));
	}
	if (Recipes.IsEmpty() && !Work && !bRepairs)
	{
		UTextBlock* None = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Nenhuma receita nesta categoria")), 17, false, IoAUI::TextDim);
		None->SetAutoWrapText(true);
		RecipeList->AddChild(None);
	}

	if (bTimedSelected)
	{
		BuildTimedWork(Work);
	}
	else if (!bRepairs)
	{
		BuildDetail(Selected.Get());
	}

	const bool bStation = Station.IsValid();
	OutputColumn->SetVisibility(bStation ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	OutputDivider->SetVisibility(bStation ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	BuildOutput();
}

void UIoACraftingWidget::BuildDetail(UIoARecipeData* Recipe)
{
	Detail->ClearChildren();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Recipe || !Inv)
	{
		UTextBlock* Empty = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Escolha uma receita à esquerda")), 18, false, IoAUI::TextDim);
		Detail->AddChildToVerticalBox(Empty)->SetHorizontalAlignment(HAlign_Center);
		return;
	}
	const bool bPlace = Recipe->Placeable != nullptr;
	const int32 Most = FMath::Clamp(Inv->MaxCraftable(Recipe), 1, 99);
	Quantity = bPlace ? 1 : FMath::Clamp(Quantity, 1, Most);

	FString TitleString = Recipe->GetRecipeName().ToString();
	if (Recipe->ResultCount > 1)
	{
		TitleString += FString::Printf(TEXT("  ×%d"), Recipe->ResultCount);
	}
	UVerticalBoxSlot* TitleSlot = Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TitleString), 32, true));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	UImage* Big = IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 176.f);
	Big->SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Recipe->Result, Recipe->ResultCount));
	UVerticalBoxSlot* IconSlot = Detail->AddChildToVerticalBox(Big);
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.45f))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Ingredientes")), 22, true))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		AddIngredient(Ingredient.Item, Inv->CountItem(Ingredient.Item), Ingredient.Count * Quantity);
	}

	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
	if (!bPlace)
	{
		AddQuantity(Most);
	}

	FText WhyNot;
	const bool bCan = bPlace ? Inv->CanCraft(Recipe) : Inv->CanCraftAt(Recipe, Quantity, Station.Get(), &WhyNot);
	if (bPlace && !bCan)
	{
		Inv->CanCraftAt(Recipe, 1, Station.Get(), &WhyNot);
	}
	UButton* Craft = IoAUI::MakeGoldButton(WidgetTree);
	Craft->SetIsEnabled(bCan);
	Craft->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(bPlace ? TEXT("Construir") : TEXT("Fabricar")), 26, true, bCan ? IoAUI::TextOnGold : IoAUI::TextDim));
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
		TWeakObjectPtr<AIoACraftingStation> WeakStation = Station;
		OnClick(Craft, [this, WeakInv, WeakRecipe, WeakStation]
		{
			if (WeakInv.IsValid())
			{
				WeakInv->RequestCraft(WeakRecipe.Get(), Quantity, WeakStation.Get());
				Quantity = 1;
			}
		});
	}
	UVerticalBoxSlot* CraftSlot = Detail->AddChildToVerticalBox(Craft);
	CraftSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 8.f));

	FText Status = WhyNot;
	if (bCan)
	{
		Status = bPlace ? FText::FromString(TEXT("Pronto para construir"))
			: Station.IsValid() ? FText::Format(FText::FromString(TEXT("Pronto: vai para a saída do {0}")), Station->DisplayName)
			: FText::FromString(TEXT("Pronto: vai para a mochila"));
	}
	UTextBlock* StatusText = IoAUI::MakeText(WidgetTree, Status, 17, false, bCan ? IoAUI::Gold : IoAUI::Warning);
	StatusText->SetFont(FCoreStyle::GetDefaultFontStyle("Italic", 17));
	StatusText->SetAutoWrapText(true);
	StatusText->SetJustification(ETextJustify::Center);
	Detail->AddChildToVerticalBox(StatusText)->SetHorizontalAlignment(HAlign_Center);
}

void UIoACraftingWidget::AddIngredient(UIoAItemData* Item, int32 Have, int32 Need)
{
	const bool bEnough = Have >= Need;
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
	UImage* IngredientIcon = IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Item), 42.f);
	IngredientIcon->SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Item, 0));
	Line->AddChildToHorizontalBox(IngredientIcon)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Item), 19, false, bEnough ? IoAUI::Text : IoAUI::Warning));
	NameSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
	NameSlot->SetVerticalAlignment(VAlign_Center);
	NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBoxSlot* CountSlot = Line->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree,
		FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(Have), FText::AsNumber(Need)), 19, true, bEnough ? IoAUI::Text : IoAUI::Warning));
	CountSlot->SetVerticalAlignment(VAlign_Center);
	Detail->AddChildToVerticalBox(Line)->SetPadding(FMargin(0.f, 6.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.2f));
}

void UIoACraftingWidget::AddQuantity(int32 Most)
{
	UHorizontalBox* Amount = WidgetTree->ConstructWidget<UHorizontalBox>();
	UHorizontalBoxSlot* AmountLabel = Amount->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Quantidade")), 19));
	AmountLabel->SetVerticalAlignment(VAlign_Center);
	AmountLabel->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UButton* Less = MakeSmallButton(WidgetTree, TEXT("−"), Quantity > 1);
	OnClick(Less, [this] { Quantity = FMath::Max(1, Quantity - 1); RequestRefresh(); });
	Amount->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, Less, 46.f, 42.f))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* NumberSlot = Amount->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, IoAUI::MakeText(WidgetTree, FText::AsNumber(Quantity), 22, true), 52.f, 0.f));
	NumberSlot->SetVerticalAlignment(VAlign_Center);
	NumberSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
	UButton* More = MakeSmallButton(WidgetTree, TEXT("+"), Quantity < Most);
	OnClick(More, [this, Most] { Quantity = FMath::Min(Most, Quantity + 1); RequestRefresh(); });
	Amount->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, More, 46.f, 42.f))->SetVerticalAlignment(VAlign_Center);
	UButton* Max = MakeSmallButton(WidgetTree, TEXT("Máx"), Quantity < Most);
	OnClick(Max, [this, Most] { Quantity = Most; RequestRefresh(); });
	UHorizontalBoxSlot* MaxSlot = Amount->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, Max, 70.f, 42.f));
	MaxSlot->SetVerticalAlignment(VAlign_Center);
	MaxSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Detail->AddChildToVerticalBox(Amount)->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
}

AIoATannery* UIoACraftingWidget::TimedWork() const
{
	AIoATannery* Work = Cast<AIoATannery>(Station.Get());
	return Work && Work->RawHide && Work->Leather && (!Category.IsSet() || Work->Leather->ItemCategory == Category.GetValue()) ? Work : nullptr;
}

void UIoACraftingWidget::BuildTimedWork(AIoATannery* Work)
{
	Detail->ClearChildren();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Work)
	{
		return;
	}
	const int32 Raw = Inv->CountItem(Work->RawHide);
	const int32 FuelCount = Work->Fuel ? Inv->CountItem(Work->Fuel) : 0;
	const int32 Batches = Work->BatchesFrom(Raw, FuelCount);
	const int32 Most = FMath::Max(1, FMath::Min(Batches, Work->GetFree()));
	Quantity = FMath::Clamp(Quantity, 1, Most);

	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Work->Leather), 32, true))->SetHorizontalAlignment(HAlign_Center);
	UImage* Big = IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Work->Leather), 176.f);
	Big->SetToolTip(IoAUI::MakeItemTooltip(WidgetTree, Work->Leather, 1));
	UVerticalBoxSlot* IconSlot = Detail->AddChildToVerticalBox(Big);
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeDivider(WidgetTree, false, 0.45f))->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Ingredientes")), 22, true))->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	AddIngredient(Work->RawHide, Raw, Work->RawPerBatch * Quantity);
	if (Work->Fuel && Work->FuelPerBatch > 0)
	{
		AddIngredient(Work->Fuel, FuelCount, Work->FuelPerBatch * Quantity);
	}
	AddQuantity(Most);

	const bool bCan = Batches > 0 && Work->GetFree() > 0;
	UButton* Start = IoAUI::MakeGoldButton(WidgetTree);
	Start->SetIsEnabled(bCan);
	Start->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(Work->Verb), 26, true, bCan ? IoAUI::TextOnGold : IoAUI::TextDim));
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<AIoATannery> WeakWork = Work;
	OnClick(Start, [this, WeakInv, WeakWork]
	{
		if (WeakInv.IsValid() && WeakWork.IsValid())
		{
			WeakInv->RequestTannerHides(WeakWork.Get(), Quantity);
			Quantity = 1;
		}
	});
	Detail->AddChildToVerticalBox(Start)->SetPadding(FMargin(0.f, 18.f, 0.f, 8.f));

	const FString Status = bCan ? FString::Printf(TEXT("Leva %d min, mesmo com você longe"), FMath::CeilToInt(Work->CureSeconds / 60.f))
		: Work->GetFree() > 0 ? FString(TEXT("Faltam materiais")) : FString::Printf(TEXT("Não cabem mais %s %s"), *Work->Many, *Work->Where);
	UTextBlock* StatusText = IoAUI::MakeText(WidgetTree, FText::FromString(Status), 17, false, bCan ? IoAUI::Gold : IoAUI::Warning);
	StatusText->SetFont(FCoreStyle::GetDefaultFontStyle("Italic", 17));
	StatusText->SetAutoWrapText(true);
	StatusText->SetJustification(ETextJustify::Center);
	Detail->AddChildToVerticalBox(StatusText)->SetHorizontalAlignment(HAlign_Center);
}

void UIoACraftingWidget::BuildOutput()
{
	Output->ClearChildren();
	AIoACraftingStation* Here = Station.Get();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Here || !Here->Storage || !Inv)
	{
		return;
	}
	UIoAStorageComponent* Store = Here->Storage;
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<AIoACraftingStation> WeakStation = Here;

	// "da Forja de Pedra", "do Curtume": the station names follow their first word's ending.
	FString FirstWord = Here->DisplayName.ToString(), Rest;
	FirstWord.Split(TEXT(" "), &FirstWord, &Rest);
	const bool bFeminine = FirstWord.EndsWith(TEXT("a"));
	UTextBlock* Heading = IoAUI::MakeText(WidgetTree, FText::Format(FText::FromString(bFeminine ? TEXT("Saída da {0}") : TEXT("Saída do {0}")), Here->DisplayName), 26, true);
	Heading->SetAutoWrapText(true);
	Heading->SetJustification(ETextJustify::Center);
	Output->AddChildToVerticalBox(Heading)->SetHorizontalAlignment(HAlign_Center);
	Output->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Itens prontos")), 19, false, IoAUI::Gold))->SetHorizontalAlignment(HAlign_Center);

	// Forge and tannery: what is being made and when the next one is ready.
	if (Cast<AIoATannery>(Here))
	{
		CuringText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 16, false, IoAUI::TextDim);
		CuringText->SetAutoWrapText(true);
		CuringText->SetJustification(ETextJustify::Center);
		Output->AddChildToVerticalBox(CuringText)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	}

	UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	Grid->SetSlotPadding(FMargin(7.f));
	const TArray<FIoAItemStack>& Items = Store->GetItems();
	for (int32 Index = 0; Index < Store->GetCapacity(); ++Index)
	{
		UIoAItemSlotWidget* Cell = MakeSlot(OutputCell);
		Cell->SetSource(EIoASlotSource::StationOutput, Index, Here);
		if (Items.IsValidIndex(Index) && Items[Index].Item)
		{
			UIoAItemData* Item = Items[Index].Item;
			const int32 Count = Items[Index].Count;
			Cell->Hint = FText::FromString(TEXT("Clique: guardar na mochila · arraste para a área da mochila"));
			Cell->SetItem(Item, Count);
			TWeakObjectPtr<UIoAItemData> WeakItem = Item;
			auto Take = [WeakInv, WeakStation, WeakItem, Count]
			{
				if (WeakInv.IsValid() && WeakStation.IsValid() && WeakItem.IsValid())
				{
					WeakInv->RequestStationTake(WeakStation.Get(), WeakItem.Get(), Count);
				}
			};
			Cell->OnLeftClick = Take;
			Cell->OnRightClick = Take;
		}
		else
		{
			Cell->SetItem(nullptr, 0);
		}
		Grid->AddChildToUniformGrid(Cell, Index / OutputColumns, Index % OutputColumns);
	}
	UVerticalBoxSlot* GridSlot = Output->AddChildToVerticalBox(Grid);
	GridSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 6.f));
	GridSlot->SetHorizontalAlignment(HAlign_Center);

	// "2 / 9 espaços" between two lines
	UHorizontalBox* Used = WidgetTree->ConstructWidget<UHorizontalBox>();
	UHorizontalBoxSlot* LeftLine = Used->AddChildToHorizontalBox(IoAUI::MakeDivider(WidgetTree, false, 0.45f));
	LeftLine->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LeftLine->SetVerticalAlignment(VAlign_Center);
	const bool bFull = Store->GetUsedSlots() >= Store->GetCapacity();
	UHorizontalBoxSlot* UsedSlot = Used->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree,
		FText::Format(FText::FromString(TEXT("{0} / {1} espaços")), FText::AsNumber(Store->GetUsedSlots()), FText::AsNumber(Store->GetCapacity())), 18, false,
		bFull ? IoAUI::Warning : IoAUI::Gold));
	UsedSlot->SetPadding(FMargin(14.f, 0.f));
	UHorizontalBoxSlot* RightLine = Used->AddChildToHorizontalBox(IoAUI::MakeDivider(WidgetTree, false, 0.45f));
	RightLine->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RightLine->SetVerticalAlignment(VAlign_Center);
	Output->AddChildToVerticalBox(Used)->SetPadding(FMargin(0.f, 8.f, 0.f, 14.f));

	UButton* TakeAll = IoAUI::MakeGoldButton(WidgetTree);
	TakeAll->SetIsEnabled(!Store->IsEmpty());
	TakeAll->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Recolher tudo")), 24, true, Store->IsEmpty() ? IoAUI::TextDim : IoAUI::TextOnGold));
	OnClick(TakeAll, [WeakInv, WeakStation] { if (WeakInv.IsValid() && WeakStation.IsValid()) WeakInv->RequestStationTakeAll(WeakStation.Get()); });
	Output->AddChildToVerticalBox(TakeAll);

	// Drop area: a stack dragged from the output lands in the bag.
	UIoAItemSlotWidget* BagDrop = MakeSlot(340.f, 58.f);
	BagDrop->bDraggable = false;
	BagDrop->SetPlaceholder(IoAUI::Glyph(TEXT("Mochila")), FText::Format(FText::FromString(TEXT("Solte aqui: mochila ({0} / {1})")),
		FText::AsNumber(Inv->GetItems().Num()), FText::AsNumber(Inv->MaxSlots)));
	BagDrop->SetItem(nullptr, 0);
	BagDrop->OnDropped = [this, WeakInv, WeakStation](UIoAItemDragOp* Op)
	{
		if (WeakInv.IsValid() && WeakStation.IsValid() && Op->Source == EIoASlotSource::StationOutput && Op->SourceActor == WeakStation)
		{
			WeakInv->RequestStationTake(WeakStation.Get(), Op->Item, Op->Count);
		}
		RequestRefresh();
	};
	Output->AddChildToVerticalBox(BagDrop)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
}

void UIoACraftingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AIoATannery* Tannery = Cast<AIoATannery>(Station.Get());
	if (bOpen && CuringText && Tannery)
	{
		if (Tannery->GetCuring() != ShownCuring)
		{
			ShownCuring = Tannery->GetCuring();
			RequestRefresh();  // the room left changed
		}
		const int32 Left = Tannery->GetSecondsToNext();
		CuringText->SetText(Tannery->GetCuring() > 0
			? FText::FromString(FString::Printf(TEXT("%s %s · próxima em %d:%02d"), *Tannery->Doing, *Tannery->Counted(Tannery->GetCuring()), Left / 60, Left % 60))
			: FText::FromString(FString::Printf(TEXT("Nenhuma %s %s"), *Tannery->One, *Tannery->Doing.ToLower())));
	}
}

void UIoACraftingWidget::UnbindStation()
{
	if (AIoACraftingStation* Old = Station.Get(); Old && Old->Storage)
	{
		Old->Storage->OnChanged.Remove(StationChanged);
	}
	StationChanged.Reset();
}

void UIoACraftingWidget::NativeDestruct()
{
	UnbindStation();
	Super::NativeDestruct();
}

void UIoACraftingWidget::SetStation(AIoACraftingStation* InStation)
{
	if (Station.Get() != InStation)
	{
		Selected = nullptr;
		Category.Reset();
		bRepairs = false;
		bTimedWork = true;
		Quantity = 1;
	}
	UnbindStation();
	Station = InStation;
	if (InStation && InStation->Storage)
	{
		StationChanged = InStation->Storage->OnChanged.AddWeakLambda(this, [this] { RequestRefresh(); });
	}
	RequestRefresh();
}
