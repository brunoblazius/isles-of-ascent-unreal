#include "IoAHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "IoABuildComponent.h"
#include "IoACraftingStation.h"
#include "IoADoor.h"
#include "IoABed.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoABoat.h"
#include "IoABuiltBoat.h"
#include "IoAAnimal.h"
#include "IoAChest.h"
#include "IoAVitalsComponent.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "IoAInventoryComponent.h"
#include "IoAStaminaComponent.h"
#include "IoARecipeData.h"
#include "IoAResourceNode.h"
#include "IoASaveFiles.h"
#include "IoAUIStyle.h"
#include "IoAWeather.h"
#include "IoAFishingFloat.h"
#include "IoADayCycle.h"
#include "IoARainCollector.h"
#include "IoATannery.h"
#include "IoAStorageComponent.h"
#include "IoAArrow.h"
#include "IoADroppedItem.h"

void UIoAHudWidget::Init(UIoAInventoryComponent* InInventory)
{
	Inventory = InInventory;
	InInventory->OnItemGained.AddDynamic(this, &UIoAHudWidget::ShowGain);
	InInventory->OnNotice.AddDynamic(this, &UIoAHudWidget::ShowNotice);
	InInventory->OnInventoryChanged.AddDynamic(this, &UIoAHudWidget::RefreshHotbar);
}

TSharedRef<SWidget> UIoAHudWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

void UIoAHudWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	auto Place = [Root](UWidget* Widget, FVector2D Anchor, FVector2D Offset)
	{
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
		CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		CanvasSlot->SetAlignment(Anchor);
		CanvasSlot->SetPosition(Offset);
		CanvasSlot->SetAutoSize(true);
	};

	// Prompt: key chip + action, like the panel headers.
	UBorder* PromptPanel = IoAUI::MakePanel(WidgetTree, FMargin(14.f, 8.f), 10.f);
	UHorizontalBox* PromptRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	PromptPanel->SetContent(PromptRow);
	UBorder* Chip = WidgetTree->ConstructWidget<UBorder>();
	Chip->SetBrush(IoAUI::RoundedBrush(IoAUI::CellHover, IoAUI::Gold, 6.f, 1.5f));
	Chip->SetPadding(FMargin(10.f, 2.f));
	PromptKey = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("E")), 15, true);
	Chip->SetContent(PromptKey);
	PromptRow->AddChildToHorizontalBox(Chip)->SetVerticalAlignment(VAlign_Center);
	PromptText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 16, true);
	UHorizontalBoxSlot* PromptSlot = PromptRow->AddChildToHorizontalBox(PromptText);
	PromptSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	PromptSlot->SetVerticalAlignment(VAlign_Center);
	Prompt = PromptPanel;
	Prompt->SetVisibility(ESlateVisibility::Collapsed);
	Place(Prompt, FVector2D(0.5f, 1.f), FVector2D(0.f, -122.f));

	Crosshair = IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("+")), 26, true);
	Crosshair->SetJustification(ETextJustify::Center);
	Crosshair->SetVisibility(ESlateVisibility::Collapsed);
	Place(Crosshair, FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	AmmoText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 14, true, IoAUI::Gold);
	AmmoText->SetVisibility(ESlateVisibility::Collapsed);
	Place(AmmoText, FVector2D(0.5f, 0.5f), FVector2D(0.f, 34.f));

	UBorder* ToastPanel = IoAUI::MakePanel(WidgetTree, FMargin(12.f, 6.f), 10.f);
	UHorizontalBox* ToastRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	ToastPanel->SetContent(ToastRow);
	ToastIcon = IoAUI::MakeImage(WidgetTree, nullptr, 36.f);
	ToastRow->AddChildToHorizontalBox(ToastIcon)->SetVerticalAlignment(VAlign_Center);
	ToastText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 17, true, IoAUI::Gold);
	UHorizontalBoxSlot* ToastSlot = ToastRow->AddChildToHorizontalBox(ToastText);
	ToastSlot->SetPadding(FMargin(8.f, 0.f, 4.f, 0.f));
	ToastSlot->SetVerticalAlignment(VAlign_Center);
	Toast = ToastPanel;
	Toast->SetVisibility(ESlateVisibility::Collapsed);
	Place(Toast, FVector2D(0.5f, 1.f), FVector2D(0.f, -180.f));

	UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	HintRow->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("TAB")), FText::FromString(TEXT("Inventário"))));
	HintRow->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("B")), FText::FromString(TEXT("Fabricação"))))
		->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	HintRow->AddChildToHorizontalBox(IoAUI::MakeKeyHint(WidgetTree, FText::FromString(TEXT("K")), FText::FromString(TEXT("Evolução"))))
		->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	HintRow->SetRenderOpacity(0.8f);
	Hints = HintRow;
	Place(Hints, FVector2D(0.f, 1.f), FVector2D(28.f, -24.f));

	// Health always, breath while it is short (under water).
	UVerticalBox* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
	auto Bar = [this, Vitals](const TCHAR* Label, const FLinearColor& Color, UProgressBar*& Out) -> UWidget*
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>();
		LabelBox->SetWidthOverride(74.f);
		LabelBox->AddChild(IoAUI::MakeText(WidgetTree, FText::FromString(Label), 14, true));
		Row->AddChildToHorizontalBox(LabelBox)->SetVerticalAlignment(VAlign_Center);
		Out = WidgetTree->ConstructWidget<UProgressBar>();
		Out->SetFillColorAndOpacity(Color);
		Out->SetPercent(1.f);
		USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
		BarBox->SetWidthOverride(210.f);
		BarBox->SetHeightOverride(14.f);
		BarBox->AddChild(Out);
		Row->AddChildToHorizontalBox(BarBox)->SetVerticalAlignment(VAlign_Center);
		Vitals->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 3.f));
		return Row;
	};
	ClockText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 14, true, IoAUI::TextDim);
	Vitals->AddChildToVerticalBox(ClockText)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	ChillText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 14, true, IoAUI::Text);
	ChillText->SetVisibility(ESlateVisibility::Collapsed);
	Vitals->AddChildToVerticalBox(ChillText)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	WeatherText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 14, true, IoAUI::Text);
	WeatherText->SetVisibility(ESlateVisibility::Collapsed);
	Vitals->AddChildToVerticalBox(WeatherText)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	UProgressBar* HealthOut = nullptr;
	UProgressBar* BreathOut = nullptr;
	Bar(TEXT("Vida"), FLinearColor(0.75f, 0.12f, 0.08f, 1.f), HealthOut);
	UProgressBar* StaminaOut = nullptr;
	Bar(TEXT("Fôlego"), FLinearColor(0.35f, 0.7f, 0.2f, 1.f), StaminaOut);
	StaminaBar = StaminaOut;
	UProgressBar* HungerOut = nullptr;
	Bar(TEXT("Fome"), FLinearColor(0.85f, 0.45f, 0.1f, 1.f), HungerOut);
	HungerBar = HungerOut;
	UProgressBar* ThirstOut = nullptr;
	Bar(TEXT("Sede"), FLinearColor(0.2f, 0.72f, 0.8f, 1.f), ThirstOut);
	ThirstBar = ThirstOut;
	UProgressBar* WarmthOut = nullptr;
	Bar(TEXT("Calor"), FLinearColor(0.95f, 0.7f, 0.15f, 1.f), WarmthOut);
	WarmthBar = WarmthOut;
	BreathRow = Bar(TEXT("Ar"), FLinearColor(0.2f, 0.55f, 0.95f, 1.f), BreathOut);
	UProgressBar* HullOut = nullptr;
	HullRow = Bar(TEXT("Casco"), FLinearColor(0.5f, 0.3f, 0.14f, 1.f), HullOut);
	HullBar = HullOut;
	HullRow->SetVisibility(ESlateVisibility::Collapsed);
	HealthBar = HealthOut;
	BreathBar = BreathOut;
	BreathRow->SetVisibility(ESlateVisibility::Collapsed);
	Place(Vitals, FVector2D(0.f, 1.f), FVector2D(28.f, -64.f));

	// Sailing: where the wind blows on the screen (up = away from the camera) and what it does to the boat.
	UBorder* WindPanel = IoAUI::MakePanel(WidgetTree, FMargin(14.f, 6.f), 10.f);
	UHorizontalBox* WindRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	WindPanel->SetContent(WindRow);
	WindArrow = IoAUI::MakeImage(WidgetTree, IoAUI::Glyph(TEXT("Vento")), 34.f);
	WindArrow->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	WindRow->AddChildToHorizontalBox(WindArrow)->SetVerticalAlignment(VAlign_Center);
	WindText = IoAUI::MakeText(WidgetTree, FText::GetEmpty(), 15, true);
	UHorizontalBoxSlot* WindSlot = WindRow->AddChildToHorizontalBox(WindText);
	WindSlot->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
	WindSlot->SetVerticalAlignment(VAlign_Center);
	Wind = WindPanel;
	Wind->SetVisibility(ESlateVisibility::Collapsed);
	Place(Wind, FVector2D(0.5f, 0.f), FVector2D(0.f, 58.f));

	// Test saves: whatever is done here stays in the Teste_ copies, not in the player's world.
	if (IoASaveFiles::IsTestMode())
	{
		UBorder* TestPanel = IoAUI::MakePanel(WidgetTree, FMargin(14.f, 6.f), 8.f);
		TestPanel->SetContent(IoAUI::MakeText(WidgetTree, FText::FromString(TEXT("MODO TESTE: nada daqui é salvo no seu mundo")), 15, true, IoAUI::Gold));
		Place(TestPanel, FVector2D(0.5f, 0.f), FVector2D(0.f, 16.f));
	}

	HotbarRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Place(HotbarRow, FVector2D(0.5f, 1.f), FVector2D(0.f, -20.f));
	RefreshHotbar();
}

void UIoAHudWidget::RefreshWind(const AIoABoat* Boat)
{
	const AIoAWeather* Weather = Boat && Boat->IsSailboat() ? AIoAWeather::Get(this) : nullptr;
	if (!Wind || !Weather)
	{
		if (Wind)
		{
			Wind->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}
	const FVector Blowing = Weather->GetWind();
	const float Camera = GetOwningPlayer() ? GetOwningPlayer()->GetControlRotation().Yaw : 0.f;
	WindArrow->SetRenderTransformAngle(FMath::FindDeltaAngleDegrees(Camera, Blowing.Rotation().Yaw));
	float Angle, Strength;
	Boat->WindOnBoat(Angle, Strength);
	const float Pull = AIoABoat::SailPull(Angle);
	const TCHAR* Say = Pull < 0.35f ? TEXT("Contra o vento: vire o barco") : FMath::Abs(Angle) < 50.f ? TEXT("Vento a favor") : TEXT("Vento de lado");
	const FLinearColor Color = Pull < 0.35f ? IoAUI::Warning : Pull > 0.8f ? IoAUI::Gold : IoAUI::Text;
	const TCHAR* Force = Strength < 0.3f ? TEXT("fraco") : Strength < 0.6f ? TEXT("médio") : TEXT("forte");
	WindText->SetText(FText::FromString(FString::Printf(TEXT("%s  (%s)"), Say, Force)));
	WindText->SetColorAndOpacity(FSlateColor(Color));
	WindArrow->SetColorAndOpacity(Color);
	Wind->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UIoAHudWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (Hints)
	{
		Hints->SetVisibility(bOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UIoAHudWidget::ShowGain(UIoAItemData* Item, int32 Count)
{
	ShowToast(FText::Format(FText::FromString(TEXT("+{0} {1}")), FText::AsNumber(Count), IoAUI::ItemName(Item)), IoAUI::ItemIcon(Item), IoAUI::Gold);
}

void UIoAHudWidget::ShowNotice(const FText& Message)
{
	ShowToast(Message, nullptr, IoAUI::Text);
}

void UIoAHudWidget::ShowToast(const FText& Text, UTexture2D* Icon, const FLinearColor& Color)
{
	if (!Toast)
	{
		return;
	}
	ToastText->SetText(Text);
	ToastText->SetColorAndOpacity(FSlateColor(Color));
	if (Icon)
	{
		ToastIcon->SetBrushFromTexture(Icon);
		ToastIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		ToastIcon->SetVisibility(ESlateVisibility::Collapsed);
	}
	Toast->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastTimeLeft = 2.f;
}

void UIoAHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (ToastTimeLeft > 0.f)
	{
		ToastTimeLeft -= InDeltaTime;
		Toast->SetRenderOpacity(FMath::Clamp(ToastTimeLeft / 0.4f, 0.f, 1.f));
		if (ToastTimeLeft <= 0.f)
		{
			Toast->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (const UIoAVitalsComponent* Vitals = Inv ? Inv->GetOwner()->FindComponentByClass<UIoAVitalsComponent>() : nullptr; Vitals && HealthBar)
	{
		HealthBar->SetPercent(Vitals->GetHealth() / Vitals->MaxHealth);
		BreathBar->SetPercent(Vitals->GetBreath() / Vitals->MaxBreath);
		if (const UIoAStaminaComponent* Stamina = Inv->GetOwner()->FindComponentByClass<UIoAStaminaComponent>())
		{
			StaminaBar->SetPercent(Stamina->GetStamina() / Stamina->MaxStamina);
			// Out of breath: dim until sprint and guard are back.
			StaminaBar->SetRenderOpacity(Stamina->IsExhausted() ? 0.45f : 1.f);
		}
		ThirstBar->SetPercent(Vitals->GetThirst() / Vitals->MaxThirst);
		HungerBar->SetPercent(Vitals->GetHunger() / Vitals->MaxHunger);
		const float Warm = Vitals->GetWarmth() / Vitals->MaxWarmth;
		WarmthBar->SetPercent(Warm);
		const bool bWet = Vitals->GetWetness() > 0.3f;
		const TCHAR* Feel = nullptr;
		switch (Vitals->GetChill())
		{
		case EIoAChill::Fire: Feel = Warm < 0.99f || bWet ? TEXT("Aquecendo na fogueira") : nullptr; break;
		case EIoAChill::Cold: Feel = Warm <= 0.f ? TEXT("Congelando! Procure uma fogueira") : bWet ? TEXT("Molhado e com frio") : TEXT("Com frio"); break;
		case EIoAChill::Roof: Feel = Warm <= 0.f ? TEXT("Congelando! Procure uma fogueira") : TEXT("Abrigado, mas com frio"); break;
		default: Feel = bWet ? TEXT("Molhado") : nullptr; break;
		}
		if (Feel)
		{
			ChillText->SetText(FText::FromString(Feel));
			ChillText->SetColorAndOpacity(FSlateColor(Vitals->GetChill() == EIoAChill::Fire ? IoAUI::Gold
				: Warm <= 0.25f ? FLinearColor(1.f, 0.35f, 0.25f, 1.f) : FLinearColor(0.55f, 0.75f, 0.95f, 1.f)));
		}
		ChillText->SetVisibility(Feel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const bool bShowBreath = Vitals->IsUnderwater() || Vitals->GetBreath() < Vitals->MaxBreath - 0.05f;
		BreathRow->SetVisibility(bShowBreath ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (HullRow)
	{
		const UIoAInventoryComponent* Bag = Inventory.Get();
		const ACharacter* Character = Cast<ACharacter>(GetOwningPlayerPawn());
		const AIoABoat* Boat = Bag ? Bag->PilotedBoat() : nullptr;
		if (!Boat && Character && Character->GetCharacterMovement())
		{
			const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(Character->GetCharacterMovement()->GetMovementBaseObject());
			Boat = Base ? AIoABoat::Under(Base->GetOwner()) : nullptr;
		}
		if (!Boat && Bag)
		{
			Boat = Bag->BoatToRepair();
		}
		const bool bShow = Boat && Boat->GetHullDamage() > 0.f;
		if (bShow)
		{
			HullBar->SetPercent(1.f - Boat->GetHullDamage());
			HullBar->SetFillColorAndOpacity(Boat->GetHullDamage() >= 0.75f ? FLinearColor(0.9f, 0.15f, 0.08f, 1.f) : FLinearColor(0.5f, 0.3f, 0.14f, 1.f));
		}
		HullRow->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	RefreshWind(!bPanelOpen && Inventory.IsValid() ? Inventory->PilotedBoat() : nullptr);
	if (const AIoADayCycle* Day = ClockText ? AIoADayCycle::Get(this) : nullptr)
	{
		const int32 Minutes = FMath::FloorToInt32(Day->GetHour() * 60.f / 10.f) * 10;
		ClockText->SetText(FText::FromString(FString::Printf(TEXT("Dia %d · %02d:%02d"), Day->GetDay(), Minutes / 60, Minutes % 60)));
	}

	if (WeatherText)
	{
		const AIoAWeather* Weather = AIoAWeather::Get(this);
		const APawn* Pawn = GetOwningPlayerPawn();
		if (Weather && (Weather->IsStormComing() || Weather->IsStorming()))
		{
			WeatherText->SetText(FText::FromString(Weather->IsStorming() ? TEXT("Tempestade forte! Alto-mar quebra o casco") : TEXT("Tempestade forte chegando: leve o barco para perto da praia")));
			WeatherText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.35f, 0.25f, 1.f)));
			WeatherText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (Weather && Pawn && Weather->IsRaining() && Weather->GetRainAmount() > 0.2f)
		{
			const bool bCovered = Weather->IsSheltered(Pawn->GetActorLocation() + FVector(0.f, 0.f, 60.f), Pawn);
			WeatherText->SetText(FText::FromString(bCovered ? TEXT("Abrigado da chuva") : TEXT("Chovendo")));
			WeatherText->SetColorAndOpacity(FSlateColor(bCovered ? IoAUI::Gold : FLinearColor(0.55f, 0.75f, 0.95f, 1.f)));
			WeatherText->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			WeatherText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// Bow in hand: arrows left; drawing: the crosshair, solid once the string is all the way back.
	{
		const UIoAItemData* Held = Inv ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
		const bool bBow = Held && Held->IsRangedWeapon() && !bPanelOpen;
		if (bBow)
		{
			AmmoText->SetText(FText::Format(FText::FromString(TEXT("{0}: {1}")), IoAUI::ItemName(Held->AmmoItem), Inv->CountItem(Held->AmmoItem)));
		}
		AmmoText->SetVisibility(bBow && Inv->IsDrawingBow() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Crosshair->SetVisibility(bBow && Inv->IsDrawingBow() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		const float Draw = Inv ? Inv->GetDrawFraction() : 0.f;
		Crosshair->SetColorAndOpacity(FSlateColor(Draw >= 1.f ? IoAUI::Gold : FLinearColor(1.f, 1.f, 1.f, 0.35f + 0.5f * Draw)));
	}

	// Building takes over the prompt: what the click will build or take down, or why it cannot.
	const UIoABuildComponent* Build = Inv ? Inv->GetOwner()->FindComponentByClass<UIoABuildComponent>() : nullptr;
	if (Build && Build->IsBuilding() && !bPanelOpen)
	{
		FText Text;
		bool bOk = true;
		if (Build->IsDemolishing())
		{
			const FText Target = Build->GetDemolishTarget();
			bOk = !Target.IsEmpty();
			Text = bOk ? FText::Format(FText::FromString(TEXT("Desmontar {0}")), Target) : FText::FromString(TEXT("Mire numa construção"));
		}
		else
		{
			bOk = Build->IsPlacementValid();
			const FText Name = IoAUI::ItemName(Build->GetSelected() ? Build->GetSelected()->Result.Get() : nullptr);
			Text = bOk ? FText::Format(FText::FromString(TEXT("Construir {0}   (R ou roda: girar, botão direito: cancelar)")), Name)
				: FText::Format(FText::FromString(TEXT("{0}: {1}")), Name, Build->GetBlockReason());
		}
		PromptKey->SetText(FText::FromString(TEXT("Clique")));
		PromptText->SetText(Text);
		PromptText->SetColorAndOpacity(FSlateColor(bOk ? IoAUI::Text : IoAUI::TextDim));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoABoat* Broken = Inv && !bPanelOpen ? Inv->BoatToRepair() : nullptr)
	{
		float Share = 0.f;
		int32 Cost = 1;
		Broken->GetRepairStep(Share, Cost);
		const UIoAItemData* Material = Inv->RepairMaterialFor(Broken);
		PromptKey->SetText(FText::FromString(TEXT("Clique")));
		PromptText->SetText(Material
			? FText::Format(FText::FromString(TEXT("Consertar o casco: {0}%   (gasta {1} {2})")), FMath::RoundToInt((1.f - Broken->GetHullDamage()) * 100.f), Cost, IoAUI::ItemName(Material))
			: FText::Format(FText::FromString(TEXT("Casco: {0}%   (precisa de {1} Madeira ou Tábua)")), FMath::RoundToInt((1.f - Broken->GetHullDamage()) * 100.f), Cost));
		PromptText->SetColorAndOpacity(FSlateColor(Material ? IoAUI::Text : IoAUI::TextDim));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoABoat* Piloted = Inv && !bPanelOpen ? Inv->PilotedBoat() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(Piloted->IsAnchored() ? TEXT("Sair {0} {1}   (âncora solta: recolha para navegar)")
			: Piloted->IsSailboat() ? TEXT("Sair {0} {1}   (W: velejar, S: ré, A/D: leme)")
			: TEXT("Sair {0} {1}   (W/S: remar, A/D: virar)")), FText::FromString(Piloted->HasMasculineName() ? TEXT("do") : TEXT("da")), Piloted->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	// A rod in the hand: the line comes before what E would do.
	const UIoAItemData* InHand = Inv && !bPanelOpen ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
	if (InHand && InHand->bIsFishingRod)
	{
		const AIoAFishingFloat* Float = Inv->GetFishingFloat();
		const bool bLine = IsValid(Float) && !Float->IsReeling();
		if (bLine || (!IsValid(Float) && Inv->CanCastLine()))
		{
			const bool bBite = bLine && Float->IsBiting();
			PromptKey->SetText(FText::FromString(TEXT("Clique")));
			PromptText->SetText(FText::FromString(bBite ? TEXT("Fisgou! Puxe agora!") : bLine ? TEXT("Esperando o peixe... (recolher a linha)") : TEXT("Lançar a linha")));
			PromptText->SetColorAndOpacity(FSlateColor(bBite ? IoAUI::Gold : bLine ? IoAUI::TextDim : IoAUI::Text));
			Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
			return;
		}
	}

	if (const AIoADoor* Door = Build && !bPanelOpen ? Build->DoorInView() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(Door->IsOpen() ? TEXT("Fechar {0}") : TEXT("Abrir {0}")), Door->Noun));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoADroppedItem* Drop = Inv && !bPanelOpen ? Inv->DropInReach() : nullptr; Drop && Inv->GetSpaceFor(Drop->GetItem()) > 0)
	{
		const FText Name = Drop->GetCount() > 1
			? FText::Format(FText::FromString(TEXT("{0} {1}")), FText::AsNumber(Drop->GetCount()), IoAUI::ItemName(Drop->GetItem())) : IoAUI::ItemName(Drop->GetItem());
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Pegar {0}")), Name));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoABoatAnchor* Anchor = Inv && !bPanelOpen ? Inv->AnchorInReach() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::FromString(Anchor->IsDown() ? TEXT("Recolher a âncora") : TEXT("Soltar a âncora")));
		PromptText->SetColorAndOpacity(FSlateColor(Anchor->IsDown() || Anchor->IsClear() ? IoAUI::Text : IoAUI::TextDim));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoACraftingStation* Station = Inv && !bPanelOpen ? Inv->StationInReach() : nullptr)
	{
		// What E does here and what waits in the station: "Usar Bancada (2 prontos)", "Usar Forja de Pedra (fundindo 4, próxima em 0:56)".
		FString State;
		const AIoATannery* Tannery = Cast<AIoATannery>(Station);
		if (Tannery && Tannery->GetCuring() > 0)
		{
			const int32 Left = Tannery->GetSecondsToNext();
			State = FString::Printf(TEXT("%s %d, próxima em %d:%02d"), *Tannery->Doing.ToLower(), Tannery->GetCuring(), Left / 60, Left % 60);
		}
		int32 Ready = 0;
		for (const FIoAItemStack& Stack : Station->Storage ? Station->Storage->GetItems() : TArray<FIoAItemStack>())
		{
			Ready += Stack.Count;
		}
		if (Ready > 0)
		{
			State += FString::Printf(TEXT("%s%d %s"), State.IsEmpty() ? TEXT("") : TEXT(", "), Ready, Ready == 1 ? TEXT("pronto") : TEXT("prontos"));
		}
		if (Tannery && State.IsEmpty() && Inv->CanUseTannery(Tannery))
		{
			const int32 Batches = Tannery->BatchesFrom(Inv->CountItem(Tannery->RawHide), Tannery->Fuel ? Inv->CountItem(Tannery->Fuel) : 0);
			State = FString::Printf(TEXT("dá para %s %s"), *Tannery->Verb.ToLower(), *Tannery->Counted(FMath::Min(Batches, Tannery->GetFree())));
		}
		const FString Action = FString::Printf(TEXT("Usar %s"), *Station->DisplayName.ToString());
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::FromString(State.IsEmpty() ? Action : FString::Printf(TEXT("%s  (%s)"), *Action, *State)));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	// Same order as E: a chest (or a boat's hold) comes before the bed and the paddle.
	if (const AIoAChest* Chest = Inv && !bPanelOpen ? Inv->ChestInReach() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		const AIoABoat* Hold = Cast<AIoABoat>(Chest);
		PromptText->SetText(FText::Format(FText::FromString(!Hold ? TEXT("Abrir {0}") : Hold->HasMasculineName() ? TEXT("Abrir baú do {0}") : TEXT("Abrir baú da {0}")), Chest->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoABed* Bed = Inv && !bPanelOpen ? Inv->BedInReach() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Dormir na {0} (renascer aqui e salvar)")), Bed->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoARainCollector* Collector = Inv && !bPanelOpen ? Inv->CollectorInReach() : nullptr)
	{
		const int32 Empty = Inv->CountFillable();
		const bool bOk = Empty > 0 && Collector->GetWater() > 0;
		const FText Water = FText::Format(FText::FromString(TEXT("água {0}/{1}{2}")), Collector->GetWater(), Collector->MaxWater,
			FText::FromString(Collector->GetWater() < Collector->MaxWater && Collector->IsCatchingRain() ? TEXT(", enchendo") : TEXT("")));
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(Empty > 0
			? FText::Format(FText::FromString(TEXT("Encher cuias no {0}  ({1})")), Collector->GetDisplayName(), Water)
			: FText::Format(FText::FromString(TEXT("{0}  ({1}): sem cuias vazias")), Collector->GetDisplayName(), Water));
		PromptText->SetColorAndOpacity(FSlateColor(bOk ? IoAUI::Text : IoAUI::TextDim));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoABoat* Boat = Inv && !bPanelOpen ? Inv->BoatInReach() : nullptr)
	{
		if (const UIoARecipeData* Upgrade = Inv->BoatUpgradeFor(Boat))
		{
			// Hammer in hand: E improves it. Lists the cost, dim while something is missing.
			FString Cost;
			for (const FIoAItemStack& Ingredient : Upgrade->Ingredients)
			{
				Cost += FString::Printf(TEXT("%s%d %s"), Cost.IsEmpty() ? TEXT("") : TEXT(", "), Ingredient.Count, *IoAUI::ItemName(Ingredient.Item).ToString());
			}
			const FText Into = Upgrade->Result ? Upgrade->Result->DisplayName : FText::FromString(TEXT("barco melhor"));
			PromptKey->SetText(FText::FromString(TEXT("E")));
			PromptText->SetText(FText::Format(FText::FromString(TEXT("Melhorar para {0}  ({1})")), Into, FText::FromString(Cost)));
			PromptText->SetColorAndOpacity(FSlateColor(Inv->HasIngredients(Upgrade) && Inv->IsRecipeUnlocked(Upgrade) ? IoAUI::Text : IoAUI::TextDim));
			Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
			return;
		}
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(Boat->NeedsToClimb(Cast<ACharacter>(GetOwningPlayerPawn())) ? TEXT("Subir {0} {1}") : Boat->IsSailboat() ? TEXT("Velejar {0} {1}") : TEXT("Remar {0} {1}")),
			FText::FromString(Boat->HasMasculineName() ? TEXT("no") : TEXT("na")), Boat->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoADroppedItem* Drop = Inv && !bPanelOpen ? Inv->DropInReach() : nullptr; Drop && Inv->GetSpaceFor(Drop->GetItem()) <= 0)
	{
		const FText Name = Drop->GetCount() > 1
			? FText::Format(FText::FromString(TEXT("{0} {1}")), FText::AsNumber(Drop->GetCount()), IoAUI::ItemName(Drop->GetItem())) : IoAUI::ItemName(Drop->GetItem());
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Pegar {0}: mochila cheia")), Name));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Warning));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoAArrow* Arrow = Inv && !bPanelOpen ? Inv->ArrowInReach() : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Pegar {0}")), IoAUI::ItemName(Arrow->GetAmmo())));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	if (const AIoAAnimal* Carcass = Inv && !bPanelOpen ? Inv->AnimalInReach(true, Inv->InteractRange + 80.f) : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("E")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("{0} {1}")), Carcass->ButcherVerb, Carcass->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	const UIoAItemData* Weapon = Inv ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
	if (const AIoAAnimal* Prey = Weapon && Weapon->AttackDamage > 0.f && !bPanelOpen ? Inv->AnimalInReach(false, Weapon->AttackReach) : nullptr)
	{
		PromptKey->SetText(FText::FromString(TEXT("Clique")));
		PromptText->SetText(FText::Format(FText::FromString(TEXT("Atacar {0}")), Prey->GetDisplayName()));
		PromptText->SetColorAndOpacity(FSlateColor(IoAUI::Text));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		return;
	}

	FIoAHarvestTarget Target;
	if (Inv && !bPanelOpen && Inv->FindAnyTarget(Target) && Target.Yield())
	{
		const FText Action = FText::Format(FText::FromString(TEXT("{0} {1}")), Target.ActionName(), IoAUI::ItemName(Target.Yield()));
		const bool bHasTool = Inv->HasToolFor(Target);
		PromptKey->SetText(FText::FromString(Target.NeedsTool() ? TEXT("Clique") : TEXT("E")));
		PromptText->SetText(bHasTool ? Action
			: FText::Format(FText::FromString(TEXT("{0}  (precisa de {1})")), Action, IoAUI::ItemName(Target.RequiredTool())));
		PromptText->SetColorAndOpacity(FSlateColor(bHasTool ? IoAUI::Text : IoAUI::TextDim));
		Prompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Prompt->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UIoAHudWidget::RefreshHotbar()
{
	const UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Inv || !HotbarRow)
	{
		return;
	}
	HotbarRow->ClearChildren();
	const UIoAItemData* InHand = Inv->GetEquipped(EIoAEquipSlot::Hand);
	const TArray<TObjectPtr<UIoAItemData>>& Bar = Inv->GetHotbar();
	for (int32 Index = 0; Index < Bar.Num(); ++Index)
	{
		const UIoAItemData* Item = Bar[Index];
		const bool bSelected = Item && Item == InHand;
		const int32 Count = Item ? Inv->CountItem(Item) + (bSelected ? 1 : 0) : 0;

		UBorder* Cell = WidgetTree->ConstructWidget<UBorder>();
		Cell->SetBrush(IoAUI::RoundedBrush(bSelected ? IoAUI::CellHover : IoAUI::PanelFill, bSelected ? IoAUI::Gold : IoAUI::GoldDim,
			10.f, bSelected ? 2.5f : 1.2f));
		Cell->SetPadding(FMargin(4.f));
		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>();
		Cell->SetContent(Stack);

		if (Item)
		{
			// A tool you no longer have stays filed in its slot, greyed out.
			UOverlaySlot* IconSlot = Stack->AddChildToOverlay(IoAUI::MakeImage(WidgetTree, IoAUI::ItemIcon(Item), 46.f,
				Count > 0 ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.3f)));
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			if (Count > 1)
			{
				UOverlaySlot* CountSlot = Stack->AddChildToOverlay(IoAUI::MakeText(WidgetTree, FText::AsNumber(Count), 12, true));
				CountSlot->SetHorizontalAlignment(HAlign_Right);
				CountSlot->SetVerticalAlignment(VAlign_Bottom);
			}
		}
		// The one in the hand, or the one the key would take out.
		const int32 InBag = bSelected ? INDEX_NONE : Inv->MostWorn(Item);
		const float Wear = bSelected ? Inv->GetEquippedWear(EIoAEquipSlot::Hand) : Inv->GetItems().IsValidIndex(InBag) ? Inv->GetItems()[InBag].Wear : 0.f;
		if (UWidget* WearBar = IoAUI::MakeWearBar(WidgetTree, Item, Wear, 46.f))
		{
			UOverlaySlot* BarSlot = Stack->AddChildToOverlay(WearBar);
			BarSlot->SetHorizontalAlignment(HAlign_Center);
			BarSlot->SetVerticalAlignment(VAlign_Bottom);
		}
		UOverlaySlot* KeySlot = Stack->AddChildToOverlay(IoAUI::MakeText(WidgetTree, FText::AsNumber(Index + 1), 12, true,
			bSelected ? IoAUI::Gold : IoAUI::TextDim));
		KeySlot->SetHorizontalAlignment(HAlign_Left);
		KeySlot->SetVerticalAlignment(VAlign_Top);

		USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
		Box->SetWidthOverride(64.f);
		Box->SetHeightOverride(64.f);
		Box->AddChild(Cell);
		HotbarRow->AddChildToHorizontalBox(Box)->SetPadding(FMargin(3.f, 0.f));
	}
}
