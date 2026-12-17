#include "IoAInventoryWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SizeBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/TextureRenderTarget2D.h"
#include "IoABuildComponent.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoAUIStyle.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr int32 BagColumns = 4;
	constexpr float BagCell = 76.f;
	constexpr float SlotCell = 96.f;

	USizeBox* Sized(UWidgetTree* Tree, UWidget* Content, float Width, float Height)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>();
		Box->SetWidthOverride(Width);
		Box->SetHeightOverride(Height);
		Box->AddChild(Content);
		return Box;
	}
}

void UIoAInventoryWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UVerticalBox* Screen = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(Sized(WidgetTree, Screen, 900.f, 640.f));
	ScreenSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ScreenSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ScreenSlot->SetAutoSize(true);

	Screen->AddChildToVerticalBox(IoAUI::MakeHeader(WidgetTree, FText::FromString(TEXT("Inventário")), FText::FromString(TEXT("TAB"))));

	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* BodySlot = Screen->AddChildToVerticalBox(Body);
	BodySlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// Backpack
	UBorder* BagPanel = IoAUI::MakePanel(WidgetTree, FMargin(22.f, 18.f));
	UHorizontalBoxSlot* BagSlot = Body->AddChildToHorizontalBox(BagPanel);
	BagSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	UVerticalBox* BagBox = WidgetTree->ConstructWidget<UVerticalBox>();
	BagPanel->SetContent(BagBox);
	BagBox->AddChildToVerticalBox(IoAUI::MakeSectionTitle(WidgetTree, TEXT("Mochila"), FText::FromString(TEXT("Mochila"))));
	BagGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	BagGrid->SetSlotPadding(FMargin(4.f));
	BagBox->AddChildToVerticalBox(BagGrid)->SetHorizontalAlignment(HAlign_Center);
	BagCaption = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 15, false, IoAUI::TextDim);
	UVerticalBoxSlot* CaptionSlot = BagBox->AddChildToVerticalBox(BagCaption);
	CaptionSlot->SetHorizontalAlignment(HAlign_Center);
	CaptionSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));

	// Equipment
	UBorder* GearPanel = IoAUI::MakePanel(WidgetTree, FMargin(22.f, 18.f));
	UHorizontalBoxSlot* GearSlot = Body->AddChildToHorizontalBox(GearPanel);
	GearSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	GearSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UVerticalBox* GearBox = WidgetTree->ConstructWidget<UVerticalBox>();
	GearPanel->SetContent(GearBox);
	GearBox->AddChildToVerticalBox(IoAUI::MakeSectionTitle(WidgetTree, TEXT("Equipamento"), FText::FromString(TEXT("Equipamento"))));

	UHorizontalBox* GearRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* GearRowSlot = GearBox->AddChildToVerticalBox(GearRow);
	GearRowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LeftSlots = WidgetTree->ConstructWidget<UVerticalBox>();
	GearRow->AddChildToHorizontalBox(LeftSlots)->SetVerticalAlignment(VAlign_Center);
	Preview = WidgetTree->ConstructWidget<UImage>();
	UHorizontalBoxSlot* PreviewSlot = GearRow->AddChildToHorizontalBox(Sized(WidgetTree, Preview, 200.f, 420.f));
	PreviewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PreviewSlot->SetHorizontalAlignment(HAlign_Center);
	PreviewSlot->SetVerticalAlignment(VAlign_Center);
	RightSlots = WidgetTree->ConstructWidget<UVerticalBox>();
	GearRow->AddChildToHorizontalBox(RightSlots)->SetVerticalAlignment(VAlign_Center);
	HandSlot = WidgetTree->ConstructWidget<UVerticalBox>();
	GearBox->AddChildToVerticalBox(HandSlot)->SetHorizontalAlignment(HAlign_Center);
}

void UIoAInventoryWidget::Refresh()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !BagGrid)
	{
		return;
	}
	Actions.Reset();
	BagGrid->ClearChildren();
	HoveredItem = nullptr;
	LeftSlots->ClearChildren();
	RightSlots->ClearChildren();
	HandSlot->ClearChildren();

	const TArray<FIoAItemStack>& Items = Inv->GetItems();
	for (int32 Index = 0; Index < Inv->MaxSlots; ++Index)
	{
		UOverlay* Cell = WidgetTree->ConstructWidget<UOverlay>();
		UWidget* CellWidget = nullptr;
		if (Items.IsValidIndex(Index) && Items[Index].Item)
		{
			UIoAItemData* Item = Items[Index].Item;
			UButton* Button = IoAUI::MakeButton(WidgetTree);
			Button->SetContent(Cell);
			const TCHAR* Hint = Item->IsFood() ? TEXT("{0}\n{1}\n(clique para comer)")
				: Item->IsDrink() ? TEXT("{0}\n{1}\n(clique para beber)")
				: Item->PlaceRecipe ? TEXT("{0}\n{1}\n(clique para posicionar)")
				: !Item->IsWearable() ? TEXT("{0}\n{1}")
				: Item->EquipSlot == EIoAEquipSlot::Hand ? TEXT("{0}\n{1}\n(clique para equipar, 1-7 para a barra)") : TEXT("{0}\n{1}\n(clique para vestir)");
			Button->SetToolTipText(FText::Format(FText::FromString(Hint), IoAUI::ItemName(Item), Item->Description));
			TWeakObjectPtr<UIoAItemData> HoverItem = Item;
			OnHover(Button, [this, HoverItem] { HoveredItem = HoverItem; }, [this, HoverItem] { if (HoveredItem == HoverItem) HoveredItem = nullptr; });
			if (Item->IsConsumable())
			{
				TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
				TWeakObjectPtr<UIoAItemData> WeakItem = Item;
				OnClick(Button, [WeakInv, WeakItem] { if (WeakInv.IsValid()) WeakInv->RequestDrink(WeakItem.Get()); });
			}
			else if (Item->PlaceRecipe)
			{
				// A station kit: close the bag and show it as a ghost to put down.
				TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
				TWeakObjectPtr<UIoARecipeData> WeakRecipe = Item->PlaceRecipe;
				OnClick(Button, [this, WeakInv, WeakRecipe]
				{
					UIoABuildComponent* Build = WeakInv.IsValid() ? WeakInv->GetOwner()->FindComponentByClass<UIoABuildComponent>() : nullptr;
					if (Build)
					{
						WeakInv->ToggleScreen(this);
						Build->Select(WeakRecipe.Get());
					}
				});
			}
			else 			if (Item->IsWearable())
			{
				TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
				TWeakObjectPtr<UIoAItemData> WeakItem = Item;
				OnClick(Button, [WeakInv, WeakItem] { if (WeakInv.IsValid()) WeakInv->RequestEquip(WeakItem.Get()); });
			}
			UOverlaySlot* IconSlot = Cell->AddChildToOverlay(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Item), 54.f));
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			if (Items[Index].Count > 1)
			{
				UOverlaySlot* CountSlot = Cell->AddChildToOverlay(IoAUI::MakeText(WidgetTree, FText::AsNumber(Items[Index].Count), 14, true));
				CountSlot->SetHorizontalAlignment(HAlign_Right);
				CountSlot->SetVerticalAlignment(VAlign_Bottom);
			}
			CellWidget = Button;
		}
		else
		{
			UBorder* Empty = WidgetTree->ConstructWidget<UBorder>();
			Empty->SetBrush(IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 10.f, 1.2f));
			CellWidget = Empty;
		}
		UUniformGridSlot* GridSlot = BagGrid->AddChildToUniformGrid(Sized(WidgetTree, CellWidget, BagCell, BagCell), Index / BagColumns, Index % BagColumns);
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	BagCaption->SetText(Items.IsEmpty() ? FText::FromString(TEXT("Mochila vazia"))
		: FText::Format(FText::FromString(TEXT("{0} / {1} espaços")), FText::AsNumber(Items.Num()), FText::AsNumber(Inv->MaxSlots)));
	BagCaption->SetFont(FCoreStyle::GetDefaultFontStyle(Items.IsEmpty() ? "Italic" : "Regular", 15));

	auto AddSlot = [this, Inv](UVerticalBox* Column, EIoAEquipSlot EquipSlot)
	{
		UIoAItemData* Worn = Inv->GetEquipped(EquipSlot);
		UButton* Button = IoAUI::MakeButton(WidgetTree, Worn != nullptr);
		UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
		Button->SetContent(Content);
		UTexture2D* Icon = Worn ? IoAUI::ItemIcon(Worn) : IoAUI::Glyph(IoAUI::SlotGlyph(EquipSlot));
		UVerticalBoxSlot* IconSlot = Content->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, Icon, Worn ? 54.f : 40.f,
			Worn ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.55f)));
		IconSlot->SetHorizontalAlignment(HAlign_Center);
		UVerticalBoxSlot* LabelSlot = Content->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, IoAUI::SlotName(EquipSlot), 13));
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
		LabelSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		if (Worn)
		{
			Button->SetToolTipText(FText::Format(FText::FromString(TEXT("{0}\n(clique para tirar)")), IoAUI::ItemName(Worn)));
			TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
			OnClick(Button, [WeakInv, EquipSlot] { if (WeakInv.IsValid()) WeakInv->RequestUnequip(EquipSlot); });
		}
		Column->AddChildToVerticalBox(Sized(WidgetTree, Button, SlotCell, SlotCell))->SetPadding(FMargin(0.f, 8.f));
	};
	AddSlot(LeftSlots, EIoAEquipSlot::Head);
	AddSlot(LeftSlots, EIoAEquipSlot::Hands);
	AddSlot(LeftSlots, EIoAEquipSlot::Legs);
	AddSlot(RightSlots, EIoAEquipSlot::Torso);
	AddSlot(RightSlots, EIoAEquipSlot::Belt);
	AddSlot(RightSlots, EIoAEquipSlot::Feet);
	AddSlot(HandSlot, EIoAEquipSlot::Hand);
}

void UIoAInventoryWidget::SetOpen(bool bInOpen)
{
	Super::SetOpen(bInOpen);
	if (bInOpen)
	{
		StartPreview();
	}
	else
	{
		StopPreview();
	}
}

void UIoAInventoryWidget::NativeDestruct()
{
	StopPreview();
	Super::NativeDestruct();
}

void UIoAInventoryWidget::StartPreview()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	AActor* Owner = Inv ? Inv->GetOwner() : nullptr;
	if (!Owner || PreviewCapture)
	{
		return;
	}

	if (!PreviewTarget)
	{
		PreviewTarget = UKismetRenderingLibrary::CreateRenderTarget2D(this, 400, 840, RTF_RGBA16f);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/IoA/UI/M_UI_CapturePreview.M_UI_CapturePreview")))
		{
			PreviewMaterial = UMaterialInstanceDynamic::Create(Base, this);
			PreviewMaterial->SetTextureParameterValue(TEXT("Capture"), PreviewTarget);
			Preview->SetBrushFromMaterial(PreviewMaterial);
		}
	}

	// Camera in front of the character looking back at it; only the visible body and gear are drawn.
	PreviewCapture = NewObject<USceneCaptureComponent2D>(Owner, TEXT("InventoryPreviewCapture"));
	PreviewCapture->SetupAttachment(Owner->GetRootComponent());
	PreviewCapture->SetRelativeLocationAndRotation(FVector(460.f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
	PreviewCapture->FOVAngle = 11.f;
	PreviewCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	PreviewCapture->CaptureSource = SCS_SceneColorHDR;
	PreviewCapture->TextureTarget = PreviewTarget;
	PreviewCapture->bCaptureEveryFrame = true;
	TArray<UMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh->bHiddenInGame && Mesh->IsVisible())
		{
			PreviewCapture->ShowOnlyComponents.Add(Mesh);
		}
	}
	PreviewCapture->RegisterComponent();
}

void UIoAInventoryWidget::StopPreview()
{
	if (PreviewCapture)
	{
		PreviewCapture->DestroyComponent();
		PreviewCapture = nullptr;
	}
}
