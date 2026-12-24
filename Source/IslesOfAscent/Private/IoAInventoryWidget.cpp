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
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SizeBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Framework/Application/SlateApplication.h"
#include "IoABuildComponent.h"
#include "IoADayCycle.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoAUIStyle.h"
#include "IoAItemSlotWidget.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"

namespace
{
	constexpr int32 BagColumns = 4;
	constexpr float BagCell = 112.f;
	constexpr float SlotCell = 128.f;
}

void UIoAInventoryWidget::BuildTree()
{
	UVerticalBox* Body = nullptr;
	UWidget* Frame = IoAUI::MakeFrame(WidgetTree, FText::FromString(TEXT("Inventário")), TEXT("Folha"), FText::FromString(TEXT("TAB")), Body);
	SetScreenFrame(IoAUI::Sized(WidgetTree, Frame, 1480.f, 0.f));

	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	Body->AddChildToVerticalBox(Columns);

	// Backpack
	UVerticalBox* BagBox = WidgetTree->ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(BagBox)->SetPadding(FMargin(0.f, 0.f, 34.f, 0.f));
	UTextBlock* BagCount = nullptr;
	BagBox->AddChildToVerticalBox(IoAUI::MakeSectionHeader(WidgetTree, TEXT("Mochila"), FText::FromString(TEXT("Mochila")), &BagCount));
	BagCaption = BagCount;
	BagGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	BagGrid->SetSlotPadding(FMargin(7.f));
	BagBox->AddChildToVerticalBox(BagGrid)->SetHorizontalAlignment(HAlign_Center);

	UHorizontalBoxSlot* DividerSlot = Columns->AddChildToHorizontalBox(IoAUI::MakeDivider(WidgetTree, true, 0.4f));
	DividerSlot->SetPadding(FMargin(0.f, 0.f, 34.f, 0.f));

	// Equipment around the character
	UVerticalBox* GearBox = WidgetTree->ConstructWidget<UVerticalBox>();
	Columns->AddChildToHorizontalBox(GearBox)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UTextBlock* GearCount = nullptr;
	GearBox->AddChildToVerticalBox(IoAUI::MakeSectionHeader(WidgetTree, TEXT("Equipamento"), FText::FromString(TEXT("Equipamento")), &GearCount));
	ProtectionCaption = GearCount;
	UHorizontalBox* GearRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* GearRowSlot = GearBox->AddChildToVerticalBox(GearRow);
	GearRowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LeftSlots = WidgetTree->ConstructWidget<UVerticalBox>();
	GearRow->AddChildToHorizontalBox(LeftSlots)->SetVerticalAlignment(VAlign_Center);
	Preview = WidgetTree->ConstructWidget<UImage>();
	UHorizontalBoxSlot* PreviewSlot = GearRow->AddChildToHorizontalBox(IoAUI::Sized(WidgetTree, Preview, 290.f, 600.f));
	PreviewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	PreviewSlot->SetHorizontalAlignment(HAlign_Center);
	PreviewSlot->SetVerticalAlignment(VAlign_Center);
	RightSlots = WidgetTree->ConstructWidget<UVerticalBox>();
	GearRow->AddChildToHorizontalBox(RightSlots)->SetVerticalAlignment(VAlign_Center);
	HandSlot = WidgetTree->ConstructWidget<UVerticalBox>();

	Body->AddChildToVerticalBox(IoAUI::MakeFooter(WidgetTree, {FText::FromString(TEXT("Arrastar para mover")), FText::FromString(TEXT("Clique direito para equipar")),
		FText::FromString(TEXT("Q ou arrastar para fora: jogar no chão"))}));
}

int32 UIoAInventoryWidget::GetBagSlotUnderMouse() const
{
	const FVector2D Mouse = FSlateApplication::Get().GetCursorPos();
	for (int32 Index = 0; BagGrid && Index < BagGrid->GetChildrenCount(); ++Index)
	{
		if (BagGrid->GetChildAt(Index)->GetCachedGeometry().IsUnderLocation(Mouse))
		{
			return Index;
		}
	}
	return INDEX_NONE;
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

	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	const TArray<FIoAItemStack>& Items = Inv->GetItems();
	for (int32 Index = 0; Index < Inv->MaxSlots; ++Index)
	{
		UIoAItemSlotWidget* Cell = MakeSlot(BagCell);
		Cell->SetSource(EIoASlotSource::Bag, Index);
		UIoAItemData* Item = Items.IsValidIndex(Index) ? Items[Index].Item.Get() : nullptr;
		if (Item)
		{
			Cell->Hint = FText::FromString(Item->IsConsumable() ? TEXT("Clique: consumir")
				: Item->PlaceRecipe ? TEXT("Clique: posicionar")
				: Item->EquipSlot == EIoAEquipSlot::Hand ? TEXT("Clique ou clique direito: equipar · 1-7: barra rápida")
				: Item->IsWearable() ? TEXT("Clique ou clique direito: vestir") : TEXT("Arraste para reorganizar"));
			Cell->SetItem(Item, Items[Index].Count, Items[Index].Wear);
			TWeakObjectPtr<UIoAItemData> WeakItem = Item;
			TWeakObjectPtr<UIoAItemSlotWidget> WeakCell = Cell;
			Cell->OnHoverChanged = [this, WeakItem, WeakCell]
			{
				if (WeakCell.IsValid() && WeakCell->IsHovered())
				{
					HoveredItem = WeakItem;
				}
				else if (HoveredItem == WeakItem)
				{
					HoveredItem = nullptr;
				}
			};
			auto Use = [this, WeakInv, WeakItem, Index]
			{
				UIoAItemData* Used = WeakItem.Get();
				if (!WeakInv.IsValid() || !Used)
				{
					return;
				}
				if (Used->IsConsumable())
				{
					WeakInv->RequestDrink(Used);
				}
				else if (Used->PlaceRecipe)
				{
					// A station kit: close the bag and show it as a ghost to put down.
					if (UIoABuildComponent* Build = WeakInv->GetOwner()->FindComponentByClass<UIoABuildComponent>())
					{
						WeakInv->ToggleScreen(this);
						Build->Select(Used->PlaceRecipe);
					}
				}
				else if (Used->IsWearable())
				{
					WeakInv->RequestEquip(Used, Index);
				}
			};
			Cell->OnLeftClick = Use;
			Cell->OnRightClick = [WeakInv, WeakItem, Use]
			{
				if (WeakItem.IsValid() && (WeakItem->IsWearable() || WeakItem->IsConsumable()))
				{
					Use();
				}
			};
		}
		else
		{
			Cell->SetItem(nullptr, 0);
		}
		// Dropping here: reorder within the bag, or take off what was worn.
		Cell->OnDropped = [this, WeakInv, Index](UIoAItemDragOp* Op)
		{
			if (!WeakInv.IsValid())
			{
				return;
			}
			if (Op->Source == EIoASlotSource::Bag)
			{
				WeakInv->RequestMoveBagSlot(Op->Index, Index);
			}
			else if (Op->Source == EIoASlotSource::Equip)
			{
				WeakInv->RequestUnequip(Op->EquipSlot);
			}
			RequestRefresh();
		};
		BagGrid->AddChildToUniformGrid(Cell, Index / BagColumns, Index % BagColumns);
	}
	BagCaption->SetText(FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(Items.Num()), FText::AsNumber(Inv->MaxSlots)));
	BagCaption->SetColorAndOpacity(FSlateColor(Items.Num() >= Inv->MaxSlots ? IoAUI::Warning : IoAUI::TextDim));

	if (ProtectionCaption)
	{
		ProtectionCaption->SetText(FText::FromString(FString::Printf(TEXT("Golpes %d%% · Frio %d%%"),
			FMath::RoundToInt(Inv->GetBlowProtection() * 100.f), FMath::RoundToInt(Inv->GetColdProtection() * 100.f))));
	}
	FillEquipColumn(LeftSlots, {EIoAEquipSlot::Head, EIoAEquipSlot::Hands, EIoAEquipSlot::Legs});
	FillEquipColumn(RightSlots, {EIoAEquipSlot::Torso, EIoAEquipSlot::Belt, EIoAEquipSlot::Feet, EIoAEquipSlot::Hand});
}

void UIoAInventoryWidget::FillEquipColumn(UVerticalBox* Column, const TArray<EIoAEquipSlot>& Slots)
{
	Column->ClearChildren();
	UIoAInventoryComponent* Inv = Inventory.Get();
	TWeakObjectPtr<UIoAInventoryComponent> WeakInv = Inv;
	for (const EIoAEquipSlot EquipSlot : Slots)
	{
		UIoAItemData* Worn = Inv->GetEquipped(EquipSlot);
		UIoAItemSlotWidget* Cell = MakeSlot(SlotCell, SlotCell * 0.92f);
		Cell->SetSource(EIoASlotSource::Equip, static_cast<int32>(EquipSlot), nullptr, EquipSlot);
		Cell->SetPlaceholder(IoAUI::Glyph(IoAUI::SlotGlyph(EquipSlot)), IoAUI::SlotName(EquipSlot));
		Cell->SetLabel(IoAUI::SlotName(EquipSlot));
		Cell->Hint = FText::FromString(TEXT("Clique ou clique direito: tirar · arraste para a mochila"));
		Cell->SetItem(Worn, 1, Inv->GetEquippedWear(EquipSlot));
		if (Worn)
		{
			auto TakeOff = [WeakInv, EquipSlot] { if (WeakInv.IsValid()) WeakInv->RequestUnequip(EquipSlot); };
			Cell->OnLeftClick = TakeOff;
			Cell->OnRightClick = TakeOff;
		}
		// Dropping a bag stack that goes here puts it on.
		Cell->OnDropped = [this, WeakInv, EquipSlot](UIoAItemDragOp* Op)
		{
			if (WeakInv.IsValid() && Op->Source == EIoASlotSource::Bag && Op->Item && Op->Item->EquipSlot == EquipSlot)
			{
				WeakInv->RequestEquip(Op->Item, Op->Index);
			}
			RequestRefresh();
		};
		Column->AddChildToVerticalBox(Cell)->SetPadding(FMargin(0.f, 9.f));
	}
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
	PreviewCapture->SetRelativeLocationAndRotation(FVector(505.f, 0.f, 5.f), FRotator(0.f, 180.f, 0.f)); // about 2 m tall: hair and boots fit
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

	const AIoADayCycle* Day = AIoADayCycle::Get(this);
	if (const float Night = Day ? Day->GetNightAmount() : 0.f; Night > 0.05f)
	{
		PreviewLight = NewObject<UPointLightComponent>(Owner, TEXT("InventoryPreviewLight"));
		PreviewLight->SetupAttachment(Owner->GetRootComponent());
		PreviewLight->SetRelativeLocation(FVector(230.f, -110.f, 90.f));
		PreviewLight->SetIntensityUnits(ELightUnits::Candelas);
		PreviewLight->SetIntensity(15.f * Night);
		PreviewLight->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
		PreviewLight->SetAttenuationRadius(500.f);
		PreviewLight->SetCastShadows(false);
		PreviewLight->RegisterComponent();
	}
}

void UIoAInventoryWidget::StopPreview()
{
	if (PreviewCapture)
	{
		PreviewCapture->DestroyComponent();
		PreviewCapture = nullptr;
	}
	if (PreviewLight)
	{
		PreviewLight->DestroyComponent();
		PreviewLight = nullptr;
	}
}
