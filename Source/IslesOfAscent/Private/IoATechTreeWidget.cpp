#include "IoATechTreeWidget.h"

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
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoACraftingStation.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoATechTree.h"
#include "IoAUIStyle.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr float NodeWidth = 230.f;
	constexpr float NodeHeight = 84.f;
	constexpr float ColumnStep = 268.f;
	constexpr float RowStep = 100.f;
	constexpr float GraphLeft = 36.f;
	constexpr int32 MaxColumns = 4;
	constexpr float SectionGap = 46.f;

	const EIoAItemCategory Sections[] = {EIoAItemCategory::Tool, EIoAItemCategory::Clothing, EIoAItemCategory::Building, EIoAItemCategory::Material};

	const TCHAR* SectionName(EIoAItemCategory Section)
	{
		switch (Section)
		{
		case EIoAItemCategory::Tool: return TEXT("FERRAMENTAS");
		case EIoAItemCategory::Clothing: return TEXT("VESTUÁRIO");
		case EIoAItemCategory::Building: return TEXT("CONSTRUÇÃO");
		default: return TEXT("MATERIAIS");
		}
	}

	/** Longest chain of prerequisites inside the same tier. */
	int32 DepthOf(const UIoARecipeData* Recipe, TMap<const UIoARecipeData*, int32>& Memo)
	{
		if (const int32* Known = Memo.Find(Recipe))
		{
			return *Known;
		}
		Memo.Add(Recipe, 0);  // guards against cycles in hand-edited data
		int32 Depth = 0;
		for (const UIoARecipeData* Required : Recipe->Prerequisites)
		{
			if (Required && Required->Tier == Recipe->Tier)
			{
				Depth = FMath::Max(Depth, DepthOf(Required, Memo) + 1);
			}
		}
		Memo.Add(Recipe, Depth);
		return Depth;
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, FVector2D Position, FVector2D Size)
	{
		UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetSize(Size);
		return CanvasSlot;
	}

	void Line(UWidgetTree* Tree, UCanvasPanel* Canvas, FVector2D From, FVector2D To, const FLinearColor& Colour)
	{
		UBorder* Segment = Tree->ConstructWidget<UBorder>();
		Segment->SetBrushColor(Colour);
		const FVector2D TopLeft(FMath::Min(From.X, To.X) - 1.f, FMath::Min(From.Y, To.Y) - 1.f);
		const FVector2D Size(FMath::Max(FMath::Abs(To.X - From.X), 2.f) + 1.f, FMath::Max(FMath::Abs(To.Y - From.Y), 2.f) + 1.f);
		Place(Canvas, Segment, TopLeft, Size);
	}
}

void UIoATechTreeWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>();
	Frame->SetWidthOverride(1560.f);
	Frame->SetHeightOverride(860.f);
	UCanvasPanelSlot* FrameSlot = Root->AddChildToCanvas(Frame);
	FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	FrameSlot->SetAutoSize(true);

	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->AddChild(Screen);

	// Header: title, knowledge points, close hint.
	UBorder* HeaderPanel = IoAUI::MakePanel(WidgetTree, FMargin(28.f, 10.f), 14.f);
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	HeaderPanel->SetContent(Header);
	UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("Árvore de Evolução")), 28, true));
	TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TitleSlot->SetVerticalAlignment(VAlign_Center);
	Header->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Conhecimento")), 28.f, IoAUI::Gold))->SetVerticalAlignment(VAlign_Center);
	Points = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 18, true, IoAUI::Gold);
	UHorizontalBoxSlot* PointsSlot = Header->AddChildToHorizontalBox(Points);
	PointsSlot->SetPadding(FMargin(10.f, 0.f, 40.f, 0.f));
	PointsSlot->SetVerticalAlignment(VAlign_Center);
	Header->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("K")), FText::FromString(TEXT("Fechar"))))->SetVerticalAlignment(VAlign_Center);
	Screen->AddChildToVerticalBox(HeaderPanel);

	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Tabs)->SetPadding(FMargin(0.f, 10.f));

	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Screen->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UBorder* GraphPanel = IoAUI::MakePanel(WidgetTree, FMargin(10.f));
	UHorizontalBoxSlot* GraphSlot = Body->AddChildToHorizontalBox(GraphPanel);
	GraphSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	GraphSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	// The graph scrolls when a tier has more than fits.
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	GraphPanel->SetContent(Scroll);
	GraphSize = WidgetTree->ConstructWidget<USizeBox>();
	Scroll->AddChild(GraphSize);
	Graph = WidgetTree->ConstructWidget<UCanvasPanel>();
	GraphSize->AddChild(Graph);

	USizeBox* DetailBox = WidgetTree->ConstructWidget<USizeBox>();
	DetailBox->SetWidthOverride(430.f);
	UBorder* DetailPanel = IoAUI::MakePanel(WidgetTree, FMargin(28.f, 18.f));
	DetailBox->AddChild(DetailPanel);
	Body->AddChildToHorizontalBox(DetailBox)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	Detail = WidgetTree->ConstructWidget<UVerticalBox>();
	DetailPanel->SetContent(Detail);

	UHorizontalBox* Hints = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hints->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("B")), FText::FromString(TEXT("Fabricação"))));
	Hints->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("TAB")), FText::FromString(TEXT("Inventário"))))
		->SetPadding(FMargin(28.f, 0.f, 0.f, 0.f));
	Screen->AddChildToVerticalBox(Hints)->SetPadding(FMargin(8.f, 10.f, 0.f, 0.f));
}

void UIoATechTreeWidget::Refresh()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !Graph || !Inv->TechTree)
	{
		return;
	}
	Actions.Reset();
	Points->SetText(FText::Format(FText::FromString(TEXT("Conhecimento: {0}")), FText::AsNumber(Inv->GetKnowledgePoints())));
	BuildTabs();
	Graph->ClearChildren();
	if (Inv->IsTierUnlocked(Tier))
	{
		BuildGraph();
	}
	else
	{
		BuildLockedTier();
	}
	BuildDetail(Selected.Get());
}

void UIoATechTreeWidget::BuildTabs()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	Tabs->ClearChildren();
	const TArray<FIoATechTier>& Tiers = Inv->TechTree->Tiers;
	for (int32 Index = 0; Index < Tiers.Num(); ++Index)
	{
		const int32 TabTier = Index + 1;
		const bool bLocked = !Inv->IsTierUnlocked(TabTier);
		UButton* Button = IoAUI::MakeButton(WidgetTree, TabTier == Tier);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Row))->SetHorizontalAlignment(HAlign_Center);
		if (bLocked)
		{
			Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Cadeado")), 22.f, IoAUI::TextDim))
				->SetVerticalAlignment(VAlign_Center);
		}
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree,
			FText::Format(FText::FromString(TEXT("{0}   {1}")), Tiers[Index].Numeral, Tiers[Index].Name), 19, true,
			bLocked ? IoAUI::TextDim : IoAUI::Text));
		LabelSlot->SetPadding(FMargin(bLocked ? 10.f : 0.f, 0.f, 0.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		OnClick(Button, [this, TabTier] { Tier = TabTier; Selected = nullptr; RequestRefresh(); });
		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetPadding(FMargin(Index == 0 ? 0.f : 6.f, 0.f, 0.f, 0.f));
	}
}

void UIoATechTreeWidget::BuildGraph()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	TArray<UIoARecipeData*> Recipes;
	for (UIoARecipeData* Recipe : Inv->TechTree->Recipes)
	{
		if (Recipe && Recipe->Result && Recipe->Tier == Tier)
		{
			Recipes.Add(Recipe);
		}
	}
	if (!Selected.IsValid() || !Recipes.Contains(Selected.Get()))
	{
		Selected = Recipes.IsEmpty() ? nullptr : Recipes[0];
	}

	// Columns by prerequisite depth; each column is centred in its section so parents sit between their children.
	TMap<const UIoARecipeData*, int32> Depths;
	TMap<const UIoARecipeData*, FVector2D> NodePos;
	float SectionTop = 20.f;
	bool bFirstSection = true;
	for (EIoAItemCategory Section : Sections)
	{
		// Every section starts at the first column, however deep its first recipe sits (the workbench needs rope).
		int32 FirstDepth = MAX_int32;
		for (UIoARecipeData* Recipe : Recipes)
		{
			if (Recipe->TreeSection == Section)
			{
				FirstDepth = FMath::Min(FirstDepth, DepthOf(Recipe, Depths));
			}
		}
		TMap<int32, TArray<UIoARecipeData*>> Columns;
		for (UIoARecipeData* Recipe : Recipes)
		{
			if (Recipe->TreeSection == Section)
			{
				Columns.FindOrAdd(FMath::Min(DepthOf(Recipe, Depths) - FirstDepth, MaxColumns - 1)).Add(Recipe);
			}
		}
		if (Columns.IsEmpty())
		{
			continue;
		}
		// A faint rule between sections.
		if (!bFirstSection)
		{
			Line(WidgetTree, Graph, FVector2D(20.f, SectionTop - SectionGap / 2.f), FVector2D(GraphLeft + (MaxColumns - 1) * ColumnStep + NodeWidth + 10.f, SectionTop - SectionGap / 2.f),
				IoAUI::GoldDim * FLinearColor(1.f, 1.f, 1.f, 0.35f));
		}
		bFirstSection = false;
		int32 Rows = 1;
		for (const TPair<int32, TArray<UIoARecipeData*>>& Column : Columns)
		{
			Rows = FMath::Max(Rows, Column.Value.Num());
		}

		// Section label with a short gold dash, like the reference.
		Line(WidgetTree, Graph, FVector2D(20.f, SectionTop + 12.f), FVector2D(46.f, SectionTop + 12.f), IoAUI::Gold);
		Place(Graph, IoAUI::MakeText(WidgetTree, FText::FromString(SectionName(Section)), 14, true, IoAUI::TextDim),
			FVector2D(56.f, SectionTop), FVector2D(200.f, 24.f));

		const float Body = Rows * RowStep;
		for (const TPair<int32, TArray<UIoARecipeData*>>& Column : Columns)
		{
			const float ColumnTop = SectionTop + 36.f + (Body - Column.Value.Num() * RowStep) / 2.f;
			for (int32 Row = 0; Row < Column.Value.Num(); ++Row)
			{
				NodePos.Add(Column.Value[Row], FVector2D(GraphLeft + Column.Key * ColumnStep, ColumnTop + Row * RowStep));
			}
		}
		SectionTop += 36.f + Body + SectionGap;
	}

	// Connectors first so the nodes draw over them.
	for (UIoARecipeData* Recipe : Recipes)
	{
		for (const UIoARecipeData* Required : Recipe->Prerequisites)
		{
			const FVector2D* From = NodePos.Find(Required);
			const FVector2D* To = NodePos.Find(Recipe);
			if (!From || !To)
			{
				continue;
			}
			const FLinearColor Colour = Inv->IsRecipeUnlocked(Required) ? IoAUI::Gold : IoAUI::GoldDim;
			const FVector2D Start(From->X + NodeWidth, From->Y + NodeHeight / 2.f);
			const FVector2D End(To->X, To->Y + NodeHeight / 2.f);
			const float MidX = (Start.X + End.X) / 2.f;
			Line(WidgetTree, Graph, Start, FVector2D(MidX, Start.Y), Colour);
			Line(WidgetTree, Graph, FVector2D(MidX, Start.Y), FVector2D(MidX, End.Y), Colour);
			Line(WidgetTree, Graph, FVector2D(MidX, End.Y), End, Colour);
		}
	}

	for (UIoARecipeData* Recipe : Recipes)
	{
		const bool bUnlocked = Inv->IsRecipeUnlocked(Recipe);
		bool bReachable = true;
		for (const UIoARecipeData* Required : Recipe->Prerequisites)
		{
			bReachable &= Inv->IsRecipeUnlocked(Required);
		}

		UButton* Button = IoAUI::MakeButton(WidgetTree, Recipe == Selected.Get());
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Cast<UButtonSlot>(Button->SetContent(Row))->SetHorizontalAlignment(HAlign_Fill);
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 60.f))->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Name = IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Recipe->Result), 17, true, bUnlocked || bReachable ? IoAUI::Text : IoAUI::TextDim);
		Name->SetAutoWrapText(true);
		UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetPadding(FMargin(14.f, 0.f, 6.f, 0.f));
		NameSlot->SetVerticalAlignment(VAlign_Center);
		if (bUnlocked)
		{
			Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Check")), 24.f, IoAUI::Gold))->SetVerticalAlignment(VAlign_Center);
		}
		else if (!bReachable)
		{
			Button->SetRenderOpacity(0.6f);
		}
		TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
		OnClick(Button, [this, WeakRecipe] { Selected = WeakRecipe; RequestRefresh(); });
		Place(Graph, Button, NodePos[Recipe], FVector2D(NodeWidth, NodeHeight));
	}
	GraphSize->SetHeightOverride(SectionTop);
}

void UIoATechTreeWidget::BuildLockedTier()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	Selected = nullptr;
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* IconSlot = Box->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Cadeado")), 96.f, IoAUI::TextDim));
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	const FText Hint = Inv->TechTree->Tiers.IsValidIndex(Tier - 1) ? Inv->TechTree->Tiers[Tier - 1].LockedHint : FText::GetEmpty();
	UTextBlock* Text = IoAUI::MakeText(WidgetTree, Hint, 18, false, IoAUI::TextDim);
	Text->SetJustification(ETextJustify::Center);
	Text->SetAutoWrapText(true);
	Box->AddChildToVerticalBox(Text)->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
	UCanvasPanelSlot* BoxSlot = Graph->AddChildToCanvas(Box);
	BoxSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	BoxSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	BoxSlot->SetSize(FVector2D(560.f, 260.f));
	GraphSize->SetHeightOverride(620.f);
}

void UIoATechTreeWidget::BuildDetail(UIoARecipeData* Recipe)
{
	Detail->ClearChildren();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Recipe || !Inv)
	{
		return;
	}

	UVerticalBoxSlot* TitleSlot = Detail->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, IoAUI::ItemName(Recipe->Result), 28, true));
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>();
	Rule->SetBrushColor(IoAUI::Gold);
	Rule->SetPadding(FMargin(0.f, 1.f));
	Detail->AddChildToVerticalBox(Rule)->SetPadding(FMargin(0.f, 8.f, 0.f, 4.f));

	UVerticalBoxSlot* IconSlot = Detail->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Recipe->Result), 250.f));
	IconSlot->SetHorizontalAlignment(HAlign_Center);
	IconSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	IconSlot->SetVerticalAlignment(VAlign_Center);

	auto Info = [this](const FText& Text, const FLinearColor& Colour)
	{
		UTextBlock* Block = IoAUI::MakeText(WidgetTree, Text, 17, false, Colour);
		Block->SetAutoWrapText(true);
		Detail->AddChildToVerticalBox(Block)->SetPadding(FMargin(0.f, 4.f));
	};

	FString Requires;
	for (const UIoARecipeData* Required : Recipe->Prerequisites)
	{
		if (Required && Required->Result)
		{
			Requires += (Requires.IsEmpty() ? TEXT("") : TEXT(", ")) + IoAUI::ItemName(Required->Result).ToString();
		}
	}
	Info(FText::FromString(FString::Printf(TEXT("Requer: %s"), Requires.IsEmpty() ? TEXT("nada") : *Requires)), IoAUI::Text);
	if (!Recipe->RequiredStation.IsNone())
	{
		Info(FText::Format(FText::FromString(TEXT("Fabricada na {0}")), AIoACraftingStation::NameOf(this, Recipe->RequiredStation)), IoAUI::Text);
	}

	const bool bUnlocked = Inv->IsRecipeUnlocked(Recipe);
	if (!bUnlocked)
	{
		Info(FText::Format(FText::FromString(TEXT("Custo: {0} de conhecimento")), FText::AsNumber(Recipe->KnowledgeCost)), IoAUI::Gold);
	}

	FText WhyNot;
	const bool bCan = Inv->CanUnlock(Recipe, &WhyNot);
	UButton* Unlock = IoAUI::MakeButton(WidgetTree, bCan);
	Unlock->SetIsEnabled(bCan);
	Unlock->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(bUnlocked ? TEXT("Desbloqueada") : TEXT("Desbloquear receita")), 22, true,
		bCan ? IoAUI::Text : IoAUI::TextDim));
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	TWeakObjectPtr<UIoARecipeData> WeakRecipe = Recipe;
	OnClick(Unlock, [WeakInv, WeakRecipe] { if (WeakInv.IsValid()) WeakInv->RequestUnlock(WeakRecipe.Get()); });
	Detail->AddChildToVerticalBox(Unlock)->SetPadding(FMargin(0.f, 14.f, 0.f, 4.f));
	if (!bCan && !bUnlocked)
	{
		UTextBlock* Reason = IoAUI::MakeText(WidgetTree, WhyNot, 15, false, IoAUI::TextDim);
		Reason->SetFont(FCoreStyle::GetDefaultFontStyle("Italic", 15));
		Detail->AddChildToVerticalBox(Reason)->SetHorizontalAlignment(HAlign_Center);
	}
}
