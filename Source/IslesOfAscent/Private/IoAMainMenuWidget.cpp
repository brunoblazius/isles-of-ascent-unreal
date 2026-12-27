#include "IoAMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameUserSettings.h"
#include "IoAAudioSettings.h"
#include "IoABodyData.h"
#include "IoAInventoryComponent.h"
#include "IoAProfileSave.h"
#include "IoAProfileSubsystem.h"
#include "IoAUIStyle.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor Cream(0.98f, 0.91f, 0.74f, 1.f);
	const FLinearColor DarkText(0.06f, 0.08f, 0.04f, 1.f);
	const FLinearColor ButtonGold(0.96f, 0.69f, 0.2f, 1.f);
	constexpr float ColumnWidth = 660.f;

	FText Txt(const FString& S) { return FText::FromString(S); }

	/** Menu entry: plain text that gains a gold outline and an arrow when hovered or chosen. */
	UButton* MenuEntry(UWidgetTree* Tree, bool bSelected)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		const FSlateBrush Clear = IoAUI::RoundedBrush(FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.f), 10.f, 0.f);
		const FSlateBrush Marked = IoAUI::RoundedBrush(IoAUI::PanelFill, IoAUI::Gold, 10.f, 2.f);
		FButtonStyle Style;
		Style.SetNormal(bSelected ? Marked : Clear);
		Style.SetHovered(Marked);
		Style.SetPressed(Marked);
		Style.SetDisabled(Clear);
		Style.SetNormalPadding(FMargin(18.f, 8.f));
		Style.SetPressedPadding(FMargin(18.f, 9.f, 18.f, 7.f));
		Button->SetStyle(Style);
		return Button;
	}

	/** The main action of a page: filled gold, dark text. */
	UButton* PrimaryButton(UWidgetTree* Tree)
	{
		UButton* Button = Tree->ConstructWidget<UButton>();
		FButtonStyle Style;
		Style.SetNormal(IoAUI::RoundedBrush(ButtonGold, FLinearColor(1.f, 0.85f, 0.5f, 1.f), 10.f, 1.5f));
		Style.SetHovered(IoAUI::RoundedBrush(ButtonGold * 1.12f, FLinearColor::White, 10.f, 2.f));
		Style.SetPressed(IoAUI::RoundedBrush(ButtonGold * 0.9f, FLinearColor::White, 10.f, 2.f));
		Style.SetDisabled(IoAUI::RoundedBrush(IoAUI::Disabled, IoAUI::GoldDim, 10.f, 1.f));
		Style.SetNormalPadding(FMargin(26.f, 12.f));
		Style.SetPressedPadding(FMargin(26.f, 13.f, 26.f, 11.f));
		Button->SetStyle(Style);
		return Button;
	}

	UButton* SecondaryButton(UWidgetTree* Tree)
	{
		UButton* Button = IoAUI::MakeButton(Tree, false);
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormalPadding(FMargin(30.f, 12.f));
		Style.SetPressedPadding(FMargin(30.f, 13.f, 30.f, 11.f));
		Button->SetStyle(Style);
		return Button;
	}

	UWidget* Centered(UWidgetTree* Tree, UWidget* Inner)
	{
		UHorizontalBox* Row = Tree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(Inner)->SetVerticalAlignment(VAlign_Center);
		return Row;
	}

	/** Small "ISLES OF / ASCENT" mark in the corner of the inner pages. */
	UWidget* Logo(UWidgetTree* Tree, int32 Size)
	{
		UVerticalBox* Box = Tree->ConstructWidget<UVerticalBox>();
		Box->AddChildToVerticalBox(IoAUI::MakeText(Tree, Txt(TEXT("ISLES OF")), Size, true, Cream));
		Box->AddChildToVerticalBox(IoAUI::MakeText(Tree, Txt(TEXT("ASCENT")), FMath::RoundToInt(Size * 1.45f), true, Cream))->SetPadding(FMargin(0.f, -Size * 0.35f, 0.f, 0.f));
		return Box;
	}

	UTexture2D* Shade()
	{
		return LoadObject<UTexture2D>(nullptr, TEXT("/Game/IoA/UI/Menu/T_MenuShade.T_MenuShade"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void UIoAMainMenuWidget::BuildTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	Content = WidgetTree->ConstructWidget<UCanvasPanel>();
	UCanvasPanelSlot* ContentSlot = Root->AddChildToCanvas(Content);
	ContentSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	ContentSlot->SetOffsets(FMargin(0.f));

	// First launch on this machine: measure it once and pick the graphics quality (a MacBook Air lands on Baixa).
	// The player can change it later in Configurações; the result is saved, so this never runs again.
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (Settings && !bPauseMode && !GIsEditor && Settings->GetLastGPUBenchmarkResult() < 0.f)
	{
		Settings->RunHardwareBenchmark();
		Settings->ApplyHardwareBenchmarkResults();
	}
}

void UIoAMainMenuWidget::Go(EPage Next)
{
	if (NameBox)
	{
		TypedName = NameBox->GetText();
	}
	if (AddressBox)
	{
		TypedAddress = AddressBox->GetText();
	}
	if (Next != Page && (Next == EPage::NewCharacter || Next == EPage::NewWorld))
	{
		TypedName = FText::GetEmpty();
	}
	Page = Next;
	RequestRefresh();
}

void UIoAMainMenuWidget::UpdatePreview()
{
	UIoAInventoryComponent* Inv = Inventory.Get();
	UIoAProfileSubsystem* Profiles = GetGameInstance() ? GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>() : nullptr;
	if (!Inv || !Profiles || bPauseMode)
	{
		return;
	}
	if (Page == EPage::NewCharacter)
	{
		Inv->PreviewCharacter(nullptr, NewBody.Get());
	}
	else if (UIoACharacterSave* Character = SelectedCharacter.IsEmpty() ? Profiles->GetLastCharacter() : Profiles->FindCharacter(SelectedCharacter))
	{
		Inv->PreviewCharacter(Character, nullptr);
	}
}

void UIoAMainMenuWidget::Refresh()
{
	if (!Content)
	{
		return;
	}
	Actions.Reset();
	Content->ClearChildren();
	NameBox = nullptr;
	AddressBox = nullptr;

	// Dark green fading to the right behind the column, like the panels in game.
	UImage* Backdrop = WidgetTree->ConstructWidget<UImage>();
	FSlateBrush Brush;
	Brush.SetResourceObject(Shade());
	Backdrop->SetBrush(Brush);
	if (!Shade())
	{
		Backdrop->SetColorAndOpacity(FLinearColor(0.02f, 0.05f, 0.03f, 0.75f));
	}
	UCanvasPanelSlot* BackSlot = Content->AddChildToCanvas(Backdrop);
	BackSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
	BackSlot->SetOffsets(FMargin(0.f, 0.f, (Page == EPage::Main || Page == EPage::Pause) ? 900.f : 1100.f, 0.f));

	switch (Page)
	{
	case EPage::Main: BuildMain(); break;
	case EPage::Characters: BuildCharacters(); break;
	case EPage::NewCharacter: BuildNewCharacter(); break;
	case EPage::NewWorld: BuildNewWorld(); break;
	case EPage::Settings: BuildSettings(); break;
	case EPage::Pause: BuildPause(); break;
	}
	UpdatePreview();
}

void UIoAMainMenuWidget::BuildMain()
{
	UIoAProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>();
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ColumnSlot = Content->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.f, 0.f));
	ColumnSlot->SetPosition(FVector2D(90.f, 90.f));
	ColumnSlot->SetAutoSize(true);

	Column->AddChildToVerticalBox(Logo(WidgetTree, bPauseMode ? 40 : 64))->SetPadding(FMargin(10.f, 0.f, 0.f, bPauseMode ? 40.f : 60.f));

	struct FEntry
	{
		const TCHAR* Label;
		bool bEnabled;
		TFunction<void()> Run;
	};
	const bool bHasWorld = Profiles && !Profiles->GetWorlds().IsEmpty();
	TArray<FEntry> Entries;
	if (bPauseMode)
	{
		Entries.Add({TEXT("Continuar"), true, [this] { if (UIoAInventoryComponent* Inv = Inventory.Get()) Inv->ToggleScreen(this); }});
		Entries.Add({TEXT("Configurações"), true, [this] { Go(EPage::Settings); }});
		Entries.Add({TEXT("Sair"), true, [this] { if (UIoAInventoryComponent* Inv = Inventory.Get()) Inv->ReturnToMenu(); }});
	}
	else
	{
		Entries.Add({TEXT("Continuar jogo salvo"), bHasWorld, [this, Profiles] { World = Profiles->GetLastWorld(); bJoinMode = false; Go(EPage::Characters); }});
		Entries.Add({TEXT("Novo mundo"), true, [this] { bJoinMode = false; Go(EPage::NewWorld); }});
		Entries.Add({TEXT("Entrar em jogo"), true, [this] { bJoinMode = true; Go(EPage::Characters); }});
		Entries.Add({TEXT("Configurações"), true, [this] { Go(EPage::Settings); }});
		Entries.Add({TEXT("Sair"), true, [this] { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }});
	}
	bool bFirst = true;
	for (FEntry& Entry : Entries)
	{
		const bool bMarked = bFirst && Entry.bEnabled;
		UButton* Button = MenuEntry(WidgetTree, bMarked);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Button->SetContent(Row);
		Cast<UButtonSlot>(Button->GetContentSlot())->SetHorizontalAlignment(HAlign_Left);
		UTextBlock* Arrow = IoAUI::MakeText(WidgetTree, Txt(TEXT("▶")), 22, true, ButtonGold);
		Arrow->SetVisibility(bMarked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		Row->AddChildToHorizontalBox(Arrow)->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Txt(Entry.Label), 32, false, Entry.bEnabled ? Cream : IoAUI::TextDim));
		LabelSlot->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		Button->SetIsEnabled(Entry.bEnabled);
		OnClick(Button, MoveTemp(Entry.Run));
		OnHover(Button, [Arrow] { Arrow->SetVisibility(ESlateVisibility::HitTestInvisible); }, [Arrow, bMarked] { if (!bMarked) Arrow->SetVisibility(ESlateVisibility::Hidden); });
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(520.f);
		Size->AddChild(Button);
		Column->AddChildToVerticalBox(Size)->SetPadding(FMargin(0.f, 6.f));
		bFirst &= !Entry.bEnabled;
	}

	// Why the last game ended (lost connection, host not found).
	if (Profiles && !bPauseMode)
	{
		const FString Latest = Profiles->TakeLastError();
		Error = Latest.IsEmpty() ? Error : Latest;
	}
	if (!Error.IsEmpty() && !bPauseMode)
	{
		UTextBlock* Notice = IoAUI::MakeText(WidgetTree, Txt(Error), 20, true, FLinearColor(1.f, 0.55f, 0.45f, 1.f));
		Notice->SetAutoWrapText(true);
		Column->AddChildToVerticalBox(Notice)->SetPadding(FMargin(18.f, 24.f, 0.f, 0.f));
	}
}

void UIoAMainMenuWidget::BuildPause()
{
	BuildMain();
}

void UIoAMainMenuWidget::BuildCharacters()
{
	UIoAProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Profiles || !Inv)
	{
		return;
	}
	if (Profiles->GetCharacters().IsEmpty())
	{
		Go(EPage::NewCharacter);
		return;
	}
	if (World.IsEmpty() || !Profiles->GetWorlds().Contains(World))
	{
		World = Profiles->GetLastWorld();
	}
	if (!Profiles->FindCharacter(SelectedCharacter))
	{
		SelectedCharacter = Profiles->GetLastCharacter() ? Profiles->GetLastCharacter()->Id : FString();
	}
	UIoACharacterSave* Selected = Profiles->FindCharacter(SelectedCharacter);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* ColumnSlot = Content->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
	ColumnSlot->SetOffsets(FMargin(60.f, 40.f, ColumnWidth, 40.f));

	Column->AddChildToVerticalBox(Logo(WidgetTree, 30))->SetPadding(FMargin(0.f, 0.f, 0.f, 50.f));
	Column->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Selecionar personagem")), 40, true, Cream))->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	// World these characters will play in (cycles when there are several), or the host to join.
	UHorizontalBox* WorldRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	if (bJoinMode)
	{
		WorldRow->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Endereço do anfitrião")), 20, false, IoAUI::Text))->SetVerticalAlignment(VAlign_Center);
		AddressBox = WidgetTree->ConstructWidget<UEditableTextBox>();
		FEditableTextBoxStyle Style = AddressBox->GetWidgetStyle();
		const FSlateBrush Field = IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 8.f, 1.5f);
		const FSlateBrush FieldActive = IoAUI::RoundedBrush(IoAUI::CellHover, IoAUI::Gold, 8.f, 2.f);
		Style.SetBackgroundImageNormal(Field).SetBackgroundImageHovered(FieldActive).SetBackgroundImageFocused(FieldActive);
		Style.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 20)).SetForegroundColor(FSlateColor(Cream)).SetPadding(FMargin(12.f, 6.f));
		AddressBox->SetWidgetStyle(Style);
		AddressBox->SetHintText(Txt(TEXT("ex.: 192.168.0.10")));
		AddressBox->SetText(TypedAddress.IsEmpty() ? Txt(Profiles->GetLastAddress()) : TypedAddress);
		UHorizontalBoxSlot* FieldSlot = WorldRow->AddChildToHorizontalBox(AddressBox);
		FieldSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		FieldSlot->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	}
	else
	{
		WorldRow->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, FText::Format(Txt(TEXT("Mundo: {0}")), Txt(World)), 20, false, IoAUI::TextDim))->SetVerticalAlignment(VAlign_Center);
	}
	const TArray<FString>& Worlds = Profiles->GetWorlds();
	if (!bJoinMode && Worlds.Num() > 1)
	{
		for (const int32 Step : {-1, 1})
		{
			UButton* Arrow = IoAUI::MakeButton(WidgetTree);
			Arrow->SetContent(IoAUI::MakeText(WidgetTree, Txt(Step < 0 ? TEXT("◀") : TEXT("▶")), 16, true));
			OnClick(Arrow, [this, Step, Worlds] { World = Worlds[(Worlds.IndexOfByKey(World) + Step + Worlds.Num()) % Worlds.Num()]; RequestRefresh(); });
			WorldRow->AddChildToHorizontalBox(Arrow)->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
		}
	}
	Column->AddChildToVerticalBox(WorldRow)->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	UScrollBox* List = WidgetTree->ConstructWidget<UScrollBox>();
	UVerticalBoxSlot* ListSlot = Column->AddChildToVerticalBox(List);
	ListSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	for (UIoACharacterSave* Character : Profiles->GetCharacters())
	{
		const bool bSelected = Character == Selected;
		UButton* Card = IoAUI::MakeButton(WidgetTree, bSelected);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Card->SetContent(Row);
		Cast<UButtonSlot>(Card->GetContentSlot())->SetHorizontalAlignment(HAlign_Left);
		UTextBlock* Arrow = IoAUI::MakeText(WidgetTree, Txt(TEXT("▶")), 26, true, ButtonGold);
		Arrow->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		Row->AddChildToHorizontalBox(Arrow)->SetVerticalAlignment(VAlign_Center);
		const UIoABodyData* Body = Cast<UIoABodyData>(Character->Data.Body.TryLoad());
		UTexture2D* Portrait = Body ? Body->Portrait.LoadSynchronous() : nullptr;
		Row->AddChildToHorizontalBox(IoAUI::MakeImage(WidgetTree, Portrait, 104.f))->SetPadding(FMargin(14.f, 4.f, 22.f, 4.f));
		UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>();
		Info->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(Character->Name), 32, true, Cream));
		const FString Where = Character->LastWorld.IsEmpty() ? TEXT("Novo") : Character->LastWorld;
		Info->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, FText::Format(Txt(TEXT("Estágio {0} · {1}")), FText::AsNumber(UIoAProfileSubsystem::Stage(Character)), Txt(Where)), 20, false, IoAUI::Text));
		Row->AddChildToHorizontalBox(Info)->SetVerticalAlignment(VAlign_Center);
		const FString Id = Character->Id;
		OnClick(Card, [this, Id] { SelectedCharacter = Id; RequestRefresh(); });
		Cast<UScrollBoxSlot>(List->AddChild(Card))->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}
	UButton* Create = SecondaryButton(WidgetTree);
	UHorizontalBox* CreateRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Create->SetContent(CreateRow);
	Cast<UButtonSlot>(Create->GetContentSlot())->SetHorizontalAlignment(HAlign_Left);
	CreateRow->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("+")), 30, true, Cream))->SetVerticalAlignment(VAlign_Center);
	CreateRow->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Criar novo personagem")), 26, false, Cream))->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
	OnClick(Create, [this] { NewBody = nullptr; Go(EPage::NewCharacter); });
	List->AddChild(Create);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	UButton* Back = SecondaryButton(WidgetTree);
	Back->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("Voltar")), 24, true, Cream));
	OnClick(Back, [this] { Go(EPage::Main); });
	Buttons->AddChildToHorizontalBox(Back);
	UButton* Play = PrimaryButton(WidgetTree);
	Play->SetContent(IoAUI::MakeText(WidgetTree, FText::Format(Txt(bJoinMode ? TEXT("▶  Entrar com {0}") : TEXT("▶  Jogar com {0}")), Txt(Selected ? Selected->Name : FString())), 26, true, DarkText));
	Play->SetIsEnabled(Selected != nullptr && (bJoinMode || !World.IsEmpty()));
	OnClick(Play, [this, Profiles]
	{
		if (bJoinMode)
		{
			Profiles->Join(Profiles->FindCharacter(SelectedCharacter), AddressBox ? AddressBox->GetText().ToString() : FString());
		}
		else
		{
			Profiles->Play(Profiles->FindCharacter(SelectedCharacter), World);
		}
	});
	Buttons->AddChildToHorizontalBox(Play)->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	Column->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0.f, 24.f, 0.f, 0.f));
}

void UIoAMainMenuWidget::BuildNewCharacter()
{
	UIoAProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>();
	UIoAInventoryComponent* Inv = Inventory.Get();
	if (!Profiles || !Inv)
	{
		return;
	}
	if (!NewBody.IsValid() && !Inv->Bodies.IsEmpty())
	{
		NewBody = Inv->Bodies[0];
	}
	UCanvasPanelSlot* LogoSlot = Content->AddChildToCanvas(Logo(WidgetTree, 30));
	LogoSlot->SetPosition(FVector2D(60.f, 40.f));
	LogoSlot->SetAutoSize(true);

	UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(48.f, 30.f), 18.f);
	UCanvasPanelSlot* PanelSlot = Content->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	PanelSlot->SetAutoSize(true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Box);
	UTextBlock* Title = IoAUI::MakeText(WidgetTree, Txt(TEXT("Novo personagem")), 44, true, Cream);
	Title->SetJustification(ETextJustify::Center);
	Box->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>();
	for (UIoABodyData* Body : Inv->Bodies)
	{
		if (!Body)
		{
			continue;
		}
		const bool bSelected = Body == NewBody.Get();
		UButton* Card = IoAUI::MakeButton(WidgetTree, bSelected);
		UVerticalBox* Inner = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetContent(Inner);
		UTextBlock* Check = IoAUI::MakeText(WidgetTree, Txt(TEXT("✔")), 22, true, ButtonGold);
		Check->SetJustification(ETextJustify::Right);
		Check->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		Inner->AddChildToVerticalBox(Check);
		Inner->AddChildToVerticalBox(IoAUI::MakeImage(WidgetTree, Body->Portrait.LoadSynchronous(), 280.f))->SetHorizontalAlignment(HAlign_Center);
		UTextBlock* Label = IoAUI::MakeText(WidgetTree, Body->DisplayName, 30, true, Cream);
		Label->SetJustification(ETextJustify::Center);
		Inner->AddChildToVerticalBox(Label)->SetPadding(FMargin(0.f, 12.f, 0.f, 6.f));
		TWeakObjectPtr<UIoABodyData> WeakBody = Body;
		OnClick(Card, [this, WeakBody] { NewBody = WeakBody; Go(EPage::NewCharacter); });
		Cards->AddChildToHorizontalBox(Card)->SetPadding(FMargin(14.f, 0.f));
	}
	Box->AddChildToVerticalBox(Cards)->SetHorizontalAlignment(HAlign_Center);

	UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	NameRow->AddChildToHorizontalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Nome")), 24, true, Cream))->SetVerticalAlignment(VAlign_Center);
	NameBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle Style = NameBox->GetWidgetStyle();
	const FSlateBrush Field = IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 8.f, 1.5f);
	const FSlateBrush FieldActive = IoAUI::RoundedBrush(IoAUI::CellHover, IoAUI::Gold, 8.f, 2.f);
	Style.SetBackgroundImageNormal(Field).SetBackgroundImageHovered(FieldActive).SetBackgroundImageFocused(FieldActive);
	Style.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 24)).SetForegroundColor(FSlateColor(Cream)).SetPadding(FMargin(14.f, 8.f));
	NameBox->SetWidgetStyle(Style);
	NameBox->SetHintText(Txt(TEXT("Como seu personagem se chama?")));
	NameBox->SetText(TypedName);
	UHorizontalBoxSlot* FieldSlot = NameRow->AddChildToHorizontalBox(NameBox);
	FieldSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	FieldSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
	Box->AddChildToVerticalBox(NameRow)->SetPadding(FMargin(14.f, 26.f, 14.f, 0.f));

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	UButton* Back = SecondaryButton(WidgetTree);
	Back->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("Voltar")), 24, true, Cream));
	OnClick(Back, [this, Profiles] { Go(Profiles->GetCharacters().IsEmpty() ? EPage::Main : EPage::Characters); });
	Buttons->AddChildToHorizontalBox(Back);
	UButton* Create = PrimaryButton(WidgetTree);
	Create->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("▶  Criar personagem")), 26, true, DarkText));
	OnClick(Create, [this, Profiles]
	{
		const FString Name = NameBox ? NameBox->GetText().ToString().TrimStartAndEnd() : FString();
		if (Name.IsEmpty())
		{
			NameBox->SetHintText(Txt(TEXT("Digite um nome primeiro")));
			return;
		}
		SelectedCharacter = Profiles->CreateCharacter(Name, NewBody.Get())->Id;
		Go(EPage::Characters);
	});
	UHorizontalBoxSlot* CreateSlot = Buttons->AddChildToHorizontalBox(Create);
	CreateSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CreateSlot->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	Box->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(14.f, 28.f, 14.f, 0.f));
}

void UIoAMainMenuWidget::BuildNewWorld()
{
	UIoAProfileSubsystem* Profiles = GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>();
	UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(48.f, 30.f), 18.f);
	UCanvasPanelSlot* PanelSlot = Content->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.f, 0.5f));
	PanelSlot->SetPosition(FVector2D(80.f, 0.f));
	PanelSlot->SetAutoSize(true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Box);
	Box->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Novo mundo")), 40, true, Cream));
	Box->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Uma ilha nova, sem construções. Seus personagens podem entrar nela.")), 18, false, IoAUI::TextDim))->SetPadding(FMargin(0.f, 6.f, 0.f, 22.f));

	NameBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle Style = NameBox->GetWidgetStyle();
	const FSlateBrush Field = IoAUI::RoundedBrush(IoAUI::CellFill, IoAUI::GoldDim, 8.f, 1.5f);
	const FSlateBrush FieldActive = IoAUI::RoundedBrush(IoAUI::CellHover, IoAUI::Gold, 8.f, 2.f);
	Style.SetBackgroundImageNormal(Field).SetBackgroundImageHovered(FieldActive).SetBackgroundImageFocused(FieldActive);
	Style.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 24)).SetForegroundColor(FSlateColor(Cream)).SetPadding(FMargin(14.f, 8.f));
	NameBox->SetWidgetStyle(Style);
	NameBox->SetHintText(Txt(TEXT("Nome do mundo")));
	NameBox->SetText(TypedName);
	USizeBox* FieldSize = WidgetTree->ConstructWidget<USizeBox>();
	FieldSize->SetWidthOverride(520.f);
	FieldSize->AddChild(NameBox);
	Box->AddChildToVerticalBox(FieldSize);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	UButton* Back = SecondaryButton(WidgetTree);
	Back->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("Voltar")), 24, true, Cream));
	OnClick(Back, [this] { Go(EPage::Main); });
	Buttons->AddChildToHorizontalBox(Back);
	UButton* Create = PrimaryButton(WidgetTree);
	Create->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("▶  Criar mundo")), 26, true, DarkText));
	OnClick(Create, [this, Profiles]
	{
		World = Profiles->CreateWorld(NameBox ? NameBox->GetText().ToString() : FString());
		Go(EPage::Characters);
	});
	UHorizontalBoxSlot* CreateSlot = Buttons->AddChildToHorizontalBox(Create);
	CreateSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CreateSlot->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	Box->AddChildToVerticalBox(Buttons)->SetPadding(FMargin(0.f, 28.f, 0.f, 0.f));
}

void UIoAMainMenuWidget::BuildSettings()
{
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	UBorder* Panel = IoAUI::MakePanel(WidgetTree, FMargin(48.f, 30.f), 18.f);
	UCanvasPanelSlot* PanelSlot = Content->AddChildToCanvas(Panel);
	PanelSlot->SetAnchors(FAnchors(0.f, 0.5f));
	PanelSlot->SetAlignment(FVector2D(0.f, 0.5f));
	PanelSlot->SetPosition(FVector2D(80.f, 0.f));
	PanelSlot->SetAutoSize(true);
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Box);
	Box->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Configurações")), 40, true, Cream))->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	auto AddChoices = [this, Box](const TCHAR* Title, const TArray<FString>& Labels, int32 Current, TFunction<void(int32)> Apply)
	{
		Box->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(Title), 22, true, IoAUI::Text))->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		for (int32 Index = 0; Index < Labels.Num(); ++Index)
		{
			UButton* Button = IoAUI::MakeButton(WidgetTree, Index == Current);
			Button->SetContent(IoAUI::MakeText(WidgetTree, Txt(Labels[Index]), 20, Index == Current, Cream));
			OnClick(Button, [this, Apply, Index] { Apply(Index); RequestRefresh(); });
			Row->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
		}
		Box->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));
	};
	if (Settings)
	{
		AddChoices(TEXT("Qualidade gráfica"), {TEXT("Baixa"), TEXT("Média"), TEXT("Alta"), TEXT("Épica")}, Settings->GetOverallScalabilityLevel(), [Settings](int32 Level)
		{
			Settings->SetOverallScalabilityLevel(Level);
			Settings->ApplySettings(false);
		});
		const int32 Mode = Settings->GetFullscreenMode() == EWindowMode::Windowed ? 0 : 1;
		AddChoices(TEXT("Tela"), {TEXT("Janela"), TEXT("Tela cheia")}, Mode, [Settings](int32 Choice)
		{
			Settings->SetFullscreenMode(Choice == 0 ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
			Settings->ApplySettings(false);
		});
	}
	Box->AddChildToVerticalBox(IoAUI::MakeText(WidgetTree, Txt(TEXT("Som")), 22, true, IoAUI::Text))->SetPadding(FMargin(0.f, 6.f, 0.f, 8.f));
	auto AddVolume = [this, Box](const TCHAR* Title, EIoAVolume Volume)
	{
		auto Percent = [](float Value) { return Txt(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Value * 100.f))); };
		const float Current = UIoAAudioSettings::Get(Volume);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* NameSize = WidgetTree->ConstructWidget<USizeBox>();
		NameSize->SetWidthOverride(190.f);
		NameSize->AddChild(IoAUI::MakeText(WidgetTree, Txt(Title), 20, false, Cream));
		Row->AddChildToHorizontalBox(NameSize)->SetVerticalAlignment(VAlign_Center);

		USlider* Slider = WidgetTree->ConstructWidget<USlider>();
		FSliderStyle Style;
		Style.SetNormalBarImage(IoAUI::RoundedBrush(IoAUI::GoldDim, IoAUI::GoldDim, 3.f, 0.f));
		Style.SetHoveredBarImage(IoAUI::RoundedBrush(IoAUI::Gold, IoAUI::Gold, 3.f, 0.f));
		Style.SetBarThickness(6.f);
		FSlateBrush Knob = IoAUI::RoundedBrush(IoAUI::GoldBright, IoAUI::GoldBright, 11.f, 0.f);
		Knob.ImageSize = FVector2D(22.f, 22.f);
		Style.SetNormalThumbImage(Knob);
		Style.SetHoveredThumbImage(Knob);
		Slider->SetWidgetStyle(Style);
		Slider->SetStepSize(0.05f);
		Slider->SetValue(Current);
		USizeBox* SliderSize = WidgetTree->ConstructWidget<USizeBox>();
		SliderSize->SetWidthOverride(300.f);
		SliderSize->SetHeightOverride(30.f);
		SliderSize->AddChild(Slider);
		Row->AddChildToHorizontalBox(SliderSize)->SetVerticalAlignment(VAlign_Center);

		UTextBlock* Value = IoAUI::MakeText(WidgetTree, Percent(Current), 20, true, Cream);
		UHorizontalBoxSlot* ValueSlot = Row->AddChildToHorizontalBox(Value);
		ValueSlot->SetPadding(FMargin(18.f, 0.f, 0.f, 0.f));
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		OnSlide(Slider, [this, Volume, Value, Percent](float New)
		{
			UIoAAudioSettings::Set(this, Volume, New);
			Value->SetText(Percent(New));
		}, [] { UIoAAudioSettings::Save(); });
		Box->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	};
	AddVolume(TEXT("Geral"), EIoAVolume::General);
	AddVolume(TEXT("Vento"), EIoAVolume::Wind);
	AddVolume(TEXT("Mar"), EIoAVolume::Sea);
	AddVolume(TEXT("Chuva e trovões"), EIoAVolume::Rain);
	UButton* Back = SecondaryButton(WidgetTree);
	Back->SetContent(IoAUI::MakeText(WidgetTree, Txt(TEXT("Voltar")), 24, true, Cream));
	OnClick(Back, [this]
	{
		UIoAAudioSettings::Save();
		Go(bPauseMode ? EPage::Pause : EPage::Main);
	});
	UVerticalBoxSlot* BackSlot = Box->AddChildToVerticalBox(Back);
	BackSlot->SetHorizontalAlignment(HAlign_Left);
	BackSlot->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
}
