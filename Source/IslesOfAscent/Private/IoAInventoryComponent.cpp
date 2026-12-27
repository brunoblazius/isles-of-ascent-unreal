#include "IoAInventoryComponent.h"

#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EnhancedInputComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "IoABodySelectWidget.h"
#include "IoABuildComponent.h"
#include "IoACombatFeedbackWidget.h"
#include "IoACraftingWidget.h"
#include "IoAHudWidget.h"
#include "IoAHarvestManager.h"
#include "IoAInventoryWidget.h"
#include "IoACraftingStation.h"
#include "IoABed.h"
#include "IoAAnimal.h"
#include "IoAChest.h"
#include "IoAChestWidget.h"
#include "IoAMainMenuWidget.h"
#include "IoAProfileSave.h"
#include "IoAProfileSubsystem.h"
#include "IoATechTree.h"
#include "IoAVitalsComponent.h"
#include "IoATechTreeWidget.h"
#include "IoARecipeData.h"
#include "IoAResourceNode.h"
#include "IoASaveGame.h"
#include "IoASaveSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "IoARainCollector.h"
#include "IoATannery.h"
#include "IoAStaminaComponent.h"
#include "IoAStorageComponent.h"
#include "TimerManager.h"
#include "IoAArrow.h"
#include "IoADroppedItem.h"
#include "IoAFishingFloat.h"
#include "IoAFootstepComponent.h"
#include "IoABoat.h"
#include "IoABoatData.h"
#include "IoABuiltBoat.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAutoPlay(TEXT("IoA.AutoPlay"), 0, TEXT("1: skip the main menu and play the last character in the last world (tests)."));

	/** While a piece (or "Desmontar") is chosen, the number keys must not swap the hammer away. */
	bool IsBuilding(const AActor* Owner)
	{
		const UIoABuildComponent* Build = Owner ? Owner->FindComponentByClass<UIoABuildComponent>() : nullptr;
		return Build && Build->IsBuilding();
	}
}

UIoAInventoryComponent::UIoAInventoryComponent()
{
	// Ticks only while a bow is drawn (and the camera eases back after).
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// After the bodies are posed: what the hands hold (nocked arrow, spear) follows this frame's hands, not the last's.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);

	Hotbar.SetNum(HotbarSize);
	Equipped.SetNum(static_cast<int32>(EIoAEquipSlot::Count));
	EquippedWear.SetNumZeroed(static_cast<int32>(EIoAEquipSlot::Count));
	GearComponentNames.Add(EIoAEquipSlot::Torso, TEXT("Gear_Torso"));
	GearComponentNames.Add(EIoAEquipSlot::Legs, TEXT("Gear_Legs"));
	GearComponentNames.Add(EIoAEquipSlot::Feet, TEXT("Gear_Feet"));
	GearComponentNames.Add(EIoAEquipSlot::Head, TEXT("Gear_Head"));
	GearComponentNames.Add(EIoAEquipSlot::Hands, TEXT("Gear_Hands"));
	GearComponentNames.Add(EIoAEquipSlot::Belt, TEXT("Gear_Belt"));
	HudClass = UIoAHudWidget::StaticClass();
	InventoryScreenClass = UIoAInventoryWidget::StaticClass();
	CraftingScreenClass = UIoACraftingWidget::StaticClass();
	TechTreeScreenClass = UIoATechTreeWidget::StaticClass();
	BodySelectScreenClass = UIoABodySelectWidget::StaticClass();
	MainMenuClass = UIoAMainMenuWidget::StaticClass();
	ChestScreenClass = UIoAChestWidget::StaticClass();
}

void UIoAInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	Equipped.SetNum(static_cast<int32>(EIoAEquipSlot::Count));
	EquippedWear.SetNumZeroed(static_cast<int32>(EIoAEquipSlot::Count));
	Hotbar.SetNum(HotbarSize);
	if (USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName))
	{
		TorsoSkinMaterial = Body->GetMaterial(TorsoSkinMaterialIndex);
		// Heard on every machine: each one adds its own to every character.
		if (GetNetMode() != NM_DedicatedServer)
		{
			UIoAFootstepComponent* Steps = GetOwner()->FindComponentByClass<UIoAFootstepComponent>();
			const bool bNew = !Steps;
			if (bNew)
			{
				Steps = NewObject<UIoAFootstepComponent>(GetOwner());
			}
			Steps->Body = Body;
			if (bNew)
			{
				Steps->RegisterComponent();
			}
		}
	}
	ApplyClothing();
	if (GetOwner()->HasAuthority())
	{
		InitProgress();
	}

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &UIoAInventoryComponent::OnControllerChanged);
		// The host's pawn is usually possessed before BeginPlay, so the delegate above never fires for it.
		if (Pawn->GetController())
		{
			RestoreSave();
		}
	}
	SetupLocalPlayer();
}

void UIoAInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Only the pawn holding this machine's character saves it (checked by id: the controller may already be gone).
	SaveLocalCharacter();
	TeardownLocalPlayer();
	Super::EndPlay(EndPlayReason);
}

void UIoAInventoryComponent::OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	TeardownLocalPlayer();
	SetupLocalPlayer();

	if (NewController)
	{
		RestoreSave();
	}
}

UIoAProfileSubsystem* UIoAInventoryComponent::Profiles() const
{
	const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UIoAProfileSubsystem>() : nullptr;
}

void UIoAInventoryComponent::RestoreSave()
{
	// Only once a controller is known is it known which player this pawn belongs to.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!GetOwner()->HasAuthority() || bRestoredSave || !PC)
	{
		return;
	}
	bRestoredSave = true;
	// Other players bring their own character from their machine (Server_UploadCharacter).
	const UIoAProfileSubsystem* Profile = Profiles();
	if (PC->IsLocalController() && Profile && !Profile->IsInMenu())
	{
		if (const UIoACharacterSave* Character = Profile->GetActiveCharacter())
		{
			ApplyCharacter(Character->Id, Character->Data);
		}
	}
}

void UIoAInventoryComponent::UploadLocalCharacter()
{
	UIoAProfileSubsystem* Profile = Profiles();
	if (!Profile)
	{
		return;
	}
	UIoACharacterSave* Character = Profile->GetActiveCharacter();
	if (!Character)
	{
		Character = Profile->GetLastCharacter();
		Profile->SetActiveCharacter(Character);
	}
	if (Character)
	{
		Server_UploadCharacter(Character->Id, Character->Data);
	}
	else if (!Bodies.IsEmpty())
	{
		// Nobody made on this machine yet: picking a body makes the character (RequestChooseBody).
		Client_AskBody_Implementation();
	}
}

void UIoAInventoryComponent::Server_UploadCharacter_Implementation(const FString& Id, const FIoAPlayerSave& Data)
{
	if (CharacterId.IsEmpty() && !Id.IsEmpty())
	{
		ApplyCharacter(Id, Data);
	}
}

void UIoAInventoryComponent::ApplyCharacter(const FString& Id, const FIoAPlayerSave& Data)
{
	CharacterId = Id;
	ReadSave(Data);
	// Where this character stood in this world (new arrivals start at the player start).
	const UIoASaveSubsystem* Saves = GetWorld()->GetSubsystem<UIoASaveSubsystem>();
	if (const FIoAPlayerSave* Here = Saves ? Saves->FindPlayer(Id) : nullptr)
	{
		GetOwner()->SetActorTransform(Here->Transform, false, nullptr, ETeleportType::TeleportPhysics);
		if (UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>())
		{
			Vitals->RestoreBed(Here->bHasBed, Here->BedLocation);
			Vitals->RestoreThirst(Here->Thirst);
			Vitals->RestoreHunger(Here->Hunger);
			Vitals->RestoreWarmth(Here->Warmth);
		}
	}
	else
	{
		// First time in this world: beside the player start, on the ground, a step away from whoever is there
		// (the game mode may have placed a guest at the world origin, under the island, when the start looked occupied).
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			int32 Others = 0;
			for (TActorIterator<APawn> Pawn(GetWorld()); Pawn; ++Pawn)
			{
				Others += *Pawn != GetOwner() ? 1 : 0;
			}
			const FVector Spot = It->GetActorLocation() + FRotator(0.f, 70.f * Others, 0.f).RotateVector(FVector(Others > 0 ? 220.f : 0.f, 0.f, 0.f));
			FHitResult Ground;
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(GetOwner());
			float HalfHeight = 96.f;
			if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
			{
				HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			}
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 2000.f), Spot - FVector(0.f, 0.f, 2000.f), ECC_Visibility, Params);
			const FVector Where = bHit ? Ground.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f) : It->GetActorLocation();
			GetOwner()->SetActorLocationAndRotation(Where, FRotator(0.f, It->GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			break;
		}
	}
	if (!BodyType && !Bodies.IsEmpty())
	{
		Client_AskBody();
	}
}

void UIoAInventoryComponent::SaveLocalCharacter()
{
	// Only once the server has applied this machine's character, so an empty pawn never overwrites it.
	UIoAProfileSubsystem* Profile = Profiles();
	const UIoACharacterSave* Character = Profile ? Profile->GetActiveCharacter() : nullptr;
	if (Character && !CharacterId.IsEmpty() && CharacterId == Character->Id)
	{
		Profile->SaveActiveCharacter(this);
	}
}

void UIoAInventoryComponent::RequestChooseBody(UIoABodyData* Body)
{
	UIoAProfileSubsystem* Profile = Profiles();
	if (Profile && !Profile->GetActiveCharacter() && !GetOwner()->HasAuthority())
	{
		UIoACharacterSave* Character = Profile->CreateCharacter(Body ? Body->DisplayName.ToString() : FString(), Body);
		Profile->SetActiveCharacter(Character);
		Server_UploadCharacter(Character->Id, Character->Data);
		return;
	}
	Server_ChooseBody(Body);
}

void UIoAInventoryComponent::Server_ChooseBody_Implementation(UIoABodyData* Body)
{
	if (Body && Bodies.Contains(Body))
	{
		BodyType = Body;
		OnRep_BodyType();
	}
}

void UIoAInventoryComponent::PreviewCharacter(const UIoACharacterSave* Character, UIoABodyData* Body)
{
	// Main menu only (standalone): dress the stand-in pawn like the chosen character.
	UIoABodyData* Wanted = Body;
	if (Character)
	{
		Wanted = Cast<UIoABodyData>(Character->Data.Body.TryLoad());
	}
	for (int32 Index = 0; Index < Equipped.Num(); ++Index)
	{
		Equipped[Index] = Character && Character->Data.Equipped.IsValidIndex(Index) ? Cast<UIoAItemData>(Character->Data.Equipped[Index].TryLoad()) : nullptr;
	}
	if (Equipped.IsValidIndex(static_cast<int32>(EIoAEquipSlot::Hand)))
	{
		Equipped[static_cast<int32>(EIoAEquipSlot::Hand)] = nullptr;
	}
	BodyType = Wanted ? Wanted : (Bodies.IsEmpty() ? nullptr : Bodies[0].Get());
	ApplyBody();
	ApplyClothing();
}

void UIoAInventoryComponent::EnterMenu(APlayerController* PC)
{
	if (MainMenu || !MainMenuClass)
	{
		return;
	}
	// The stage: the player's pawn stands on the menu spot as the character preview, seen from the menu camera.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("MenuPreview")))
		{
			GetOwner()->SetActorLocationAndRotation(It->GetActorLocation(), It->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		else if (It->ActorHasTag(TEXT("MenuCamera")))
		{
			PC->SetViewTarget(*It);
		}
	}
	MainMenu = CreateWidget<UIoAMainMenuWidget>(PC, MainMenuClass);
	MainMenu->Init(this);
	MainMenu->AddToViewport(40);
	MainMenu->SetOpen(true);
	PC->SetShowMouseCursor(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(MainMenu->TakeWidget());
	PC->SetInputMode(Mode);

	// Tests skip the menu: IoA.AutoPlay 1 (or -IoAAutoPlay) plays the last character in the last world;
	// -IoAJoin=<address> joins that host with a guest character (a second window on the same machine).
	UIoAProfileSubsystem* Profile = Profiles();
	FString JoinAddress;
	static bool bCommandLineUsed = false;
	const bool bFirstMenu = !bCommandLineUsed;
	bCommandLineUsed = true;
	if (Profile && bFirstMenu && FParse::Value(FCommandLine::Get(), TEXT("IoAJoin="), JoinAddress))
	{
		const TObjectPtr<UIoACharacterSave>* Guest = Profile->GetCharacters().FindByPredicate([](const UIoACharacterSave* C) { return C->Name == TEXT("Convidado"); });
		UIoACharacterSave* Character = Guest ? Guest->Get() : Profile->CreateCharacter(TEXT("Convidado"), Bodies.IsEmpty() ? nullptr : Bodies.Last().Get());
		GetWorld()->GetTimerManager().SetTimerForNextTick([Profile, Character, JoinAddress] { Profile->Join(Character, JoinAddress); });
	}
	else if (Profile && (CVarAutoPlay.GetValueOnGameThread() > 0 || (bFirstMenu && FParse::Param(FCommandLine::Get(), TEXT("IoAAutoPlay")))))
	{
		if (Profile->GetLastCharacter() && !Profile->GetLastWorld().IsEmpty())
		{
			GetWorld()->GetTimerManager().SetTimerForNextTick([Profile] { Profile->Play(Profile->GetLastCharacter(), Profile->GetLastWorld()); });
		}
	}
}

void UIoAInventoryComponent::OnEscapePressed()
{
	if (const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>(); Vitals && Vitals->IsDead())
	{
		return;
	}
	if (OpenScreen.IsValid() && OpenScreen->IsOpen())
	{
		if (!OpenScreen->HandleEscape())
		{
			ToggleScreen(OpenScreen.Get());
		}
		return;
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !MainMenuClass)
	{
		return;
	}
	if (!MainMenu)
	{
		MainMenu = CreateWidget<UIoAMainMenuWidget>(PC, MainMenuClass);
		MainMenu->SetPauseMode();
		MainMenu->Init(this);
		MainMenu->AddToViewport(40);
	}
	MainMenu->SetPauseMode();
	ToggleScreen(MainMenu);
}

void UIoAInventoryComponent::OnTechTreeClosePressed()
{
	if (TechTreeScreen && TechTreeScreen->IsOpen())
	{
		ToggleScreen(TechTreeScreen);
	}
}

void UIoAInventoryComponent::ReturnToMenu()
{
	// Save while this world and character are still the active ones.
	if (GetOwner()->HasAuthority())
	{
		if (UIoASaveSubsystem* Saves = GetWorld()->GetSubsystem<UIoASaveSubsystem>())
		{
			Saves->SaveNow();
		}
	}
	else
	{
		SaveLocalCharacter();
	}
	if (UIoAProfileSubsystem* Profile = Profiles())
	{
		Profile->ReturnToMenu();
	}
}

void UIoAInventoryComponent::Client_AskBody_Implementation()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || !BodySelectScreenClass)
	{
		return;
	}
	if (!BodySelectScreen)
	{
		BodySelectScreen = CreateWidget<UIoABodySelectWidget>(PC, BodySelectScreenClass);
		BodySelectScreen->Init(this);
		BodySelectScreen->AddToViewport(30);
	}
	if (!BodySelectScreen->IsOpen())
	{
		ToggleScreen(BodySelectScreen);
	}
}

void UIoAInventoryComponent::OnRep_BodyType()
{
	ApplyBody();
	ApplyClothing();
	OnInventoryChanged.Broadcast();
}

void UIoAInventoryComponent::ApplyBody()
{
	USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	if (!Body || !BodyType || !BodyType->Mesh)
	{
		return;
	}
	// Garments of the previous body are on its skeleton: clear them before the anim classes change.
	for (const TPair<EIoAEquipSlot, FName>& Pair : GearComponentNames)
	{
		if (USkeletalMeshComponent* Gear = FindMeshComponent(Pair.Value))
		{
			Gear->SetSkeletalMeshAsset(nullptr);
			if (BodyType->GearAnimClass)
			{
				Gear->SetAnimInstanceClass(BodyType->GearAnimClass);
			}
		}
	}
	Body->SetSkeletalMeshAsset(BodyType->Mesh);
	if (BodyType->AnimClass)
	{
		Body->SetAnimInstanceClass(BodyType->AnimClass);
	}
	Body->EmptyOverrideMaterials();
	const TArray<FSkeletalMaterial>& Materials = BodyType->Mesh->GetMaterials();
	TorsoSkinMaterial = Materials.IsValidIndex(TorsoSkinMaterialIndex) ? Materials[TorsoSkinMaterialIndex].MaterialInterface.Get() : nullptr;
	AppliedMorphs.Reset();
}

void UIoAInventoryComponent::SetupLocalPlayer()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || LocalInput || MainMenu)
	{
		return;
	}
	// No world chosen yet on this (standalone or host) machine: the island is the main menu's backdrop.
	UIoAProfileSubsystem* Profile = Profiles();
	if (Profile && Profile->IsInMenu() && GetOwner()->HasAuthority())
	{
		EnterMenu(PC);
		return;
	}
	// The menu's UI-only input mode lives on the game viewport and survives the level reload: hand input back to the game.
	PC->SetInputMode(FInputModeGameOnly());
	PC->SetShowMouseCursor(false);
	if (!GetOwner()->HasAuthority())
	{
		UploadLocalCharacter();
	}
	GetWorld()->GetTimerManager().SetTimer(LocalSaveTimer, this, &UIoAInventoryComponent::SaveLocalCharacter, LocalSaveSeconds, true);

	// Our own input component on top of the stack, so the character Blueprint's bindings stay untouched.
	LocalInput = NewObject<UEnhancedInputComponent>(this, TEXT("IoAInventoryInput"));
	LocalInput->RegisterComponent();
	if (InteractAction)
	{
		LocalInput->BindAction(InteractAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::OnInteractPressed);
	}
	if (UseToolAction)
	{
		LocalInput->BindAction(UseToolAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::OnUseToolPressed);
		LocalInput->BindAction(UseToolAction, ETriggerEvent::Completed, this, &UIoAInventoryComponent::OnUseToolReleased);
	}
	for (int32 Index = 0; Index < HotbarActions.Num() && Index < HotbarSize; ++Index)
	{
		if (HotbarActions[Index])
		{
			LocalInput->BindAction(HotbarActions[Index], ETriggerEvent::Started, this, &UIoAInventoryComponent::OnHotbarPressed, Index);
		}
	}
	if (InventoryAction)
	{
		LocalInput->BindAction(InventoryAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::ToggleInventoryScreen);
	}
	if (TechTreeAction)
	{
		LocalInput->BindAction(TechTreeAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::ToggleTechTreeScreen);
	}
	if (CraftingAction)
	{
		LocalInput->BindAction(CraftingAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::ToggleCraftingScreen);
	}
	if (UIoAStaminaComponent* Stamina = GetOwner()->FindComponentByClass<UIoAStaminaComponent>())
	{
		Stamina->BindInput(LocalInput);
	}
	PC->PushInputComponent(LocalInput);
	// ESC: closes the screen in front, or opens the pause menu (a plain key binding; Enhanced Input components refuse those).
	EscapeInput = NewObject<UInputComponent>(this, TEXT("IoAEscapeInput"));
	EscapeInput->RegisterComponent();
	EscapeInput->BindKey(EKeys::Escape, IE_Pressed, this, &UIoAInventoryComponent::OnEscapePressed);
	// F closes the tech tree (K opens and closes it too).
	EscapeInput->BindKey(EKeys::F, IE_Pressed, this, &UIoAInventoryComponent::OnTechTreeClosePressed);
	EscapeInput->BindKey(EKeys::Q, IE_Pressed, this, &UIoAInventoryComponent::OnDropPressed);
	PC->PushInputComponent(EscapeInput);

	if (HudClass)
	{
		Hud = CreateWidget<UIoAHudWidget>(PC, HudClass);
		Hud->Init(this);
		Hud->AddToViewport(10);
	}
	// Health bars and damage numbers over the world, under the HUD.
	CombatFeedback = CreateWidget<UIoACombatFeedbackWidget>(PC, UIoACombatFeedbackWidget::StaticClass());
	CombatFeedback->SetVisibility(ESlateVisibility::HitTestInvisible);
	CombatFeedback->AddToViewport(5);
	if (InventoryScreenClass)
	{
		InventoryScreen = CreateWidget<UIoAInventoryWidget>(PC, InventoryScreenClass);
		InventoryScreen->Init(this);
		InventoryScreen->AddToViewport(20);
	}
	if (TechTreeScreenClass)
	{
		TechTreeScreen = CreateWidget<UIoATechTreeWidget>(PC, TechTreeScreenClass);
		TechTreeScreen->Init(this);
		TechTreeScreen->AddToViewport(20);
	}
	if (CraftingScreenClass)
	{
		CraftingScreen = CreateWidget<UIoACraftingWidget>(PC, CraftingScreenClass);
		CraftingScreen->Init(this);
		CraftingScreen->AddToViewport(20);
	}
}

void UIoAInventoryComponent::TeardownLocalPlayer()
{
	if (LocalInput)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				PC->PopInputComponent(LocalInput);
			}
		}
		LocalInput->DestroyComponent();
		LocalInput = nullptr;
	}
	if (EscapeInput)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				PC->PopInputComponent(EscapeInput);
			}
		}
		EscapeInput->DestroyComponent();
		EscapeInput = nullptr;
	}
	GetWorld()->GetTimerManager().ClearTimer(LocalSaveTimer);
	for (UUserWidget* Screen : TArray<UUserWidget*>{Hud, CombatFeedback, InventoryScreen, CraftingScreen, TechTreeScreen, BodySelectScreen, MainMenu, ChestScreen})
	{
		if (Screen)
		{
			Screen->RemoveFromParent();
		}
	}
	Hud = nullptr;
	CombatFeedback = nullptr;
	InventoryScreen = nullptr;
	CraftingScreen = nullptr;
	TechTreeScreen = nullptr;
	BodySelectScreen = nullptr;
	MainMenu = nullptr;
	ChestScreen = nullptr;
}

void UIoAInventoryComponent::OnInteractPressed()
{
	// At the paddle, E only steps off.
	if (PilotedBoat())
	{
		Server_LeaveBoat();
		return;
	}
	// A door in view takes E before anything to gather.
	UIoABuildComponent* Build = GetOwner()->FindComponentByClass<UIoABuildComponent>();
	if (!IsAnyScreenOpen() && Build && Build->ToggleDoorInView())
	{
		return;
	}
	if (!IsAnyScreenOpen())
	{
		// Something on the ground comes before what it lies next to, unless it would not fit.
		if (AIoADroppedItem* Drop = DropInReach(); Drop && GetSpaceFor(Drop->GetItem()) > 0)
		{
			Server_PickUpDrop(Drop);
			return;
		}
		if (AIoABoatAnchor* Anchor = AnchorInReach())
		{
			Server_UseAnchor(Anchor);
			return;
		}
		if (AIoACraftingStation* Station = StationInReach())
		{
			OpenStation(Station);
			return;
		}
		if (AIoAChest* Chest = ChestInReach())
		{
			OpenChest(Chest);
			return;
		}
		if (AIoABed* Bed = BedInReach())
		{
			Server_UseBed(Bed);
			return;
		}
		if (AIoARainCollector* Collector = CollectorInReach())
		{
			Server_FillFromCollector(Collector);
			return;
		}
		if (AIoABoat* Boat = BoatInReach())
		{
			// Hammer in hand: improve the boat instead of boarding it.
			if (BoatUpgradeFor(Boat))
			{
				Server_UpgradeBoat(Boat);
			}
			else
			{
				Server_Board(Boat);
			}
			return;
		}
		if (AIoAArrow* Arrow = ArrowInReach())
		{
			Server_PickUpArrow(Arrow);
			return;
		}
		if (AIoAAnimal* Carcass = AnimalInReach(true, InteractRange + 80.f))
		{
			Server_Skin(Carcass);
			return;
		}
	}
	RequestInteract();
}

void UIoAInventoryComponent::OnUseToolPressed()
{
	// Both hands on the paddle.
	if (PilotedBoat())
	{
		return;
	}
	// Food or a drink picked on the hotbar: the click uses it.
	if (UIoAItemData* Held = GetEquipped(EIoAEquipSlot::Hand); Held && Held->IsConsumable())
	{
		RequestDrink(Held);
		return;
	}
	// A bow: holding the click draws it, letting go shoots.
	if (const UIoAItemData* Held = GetEquipped(EIoAEquipSlot::Hand); Held && Held->IsRangedWeapon())
	{
		StartDraw();
		return;
	}
	if (const UIoAItemData* Held = GetEquipped(EIoAEquipSlot::Hand); Held && Held->bIsFishingRod)
	{
		UseFishingRod();
		return;
	}
	// In build mode the click places (or takes down) a piece instead of swinging at resources.
	UIoABuildComponent* Build = GetOwner()->FindComponentByClass<UIoABuildComponent>();
	if (Build && Build->HandlePrimary())
	{
		return;
	}
	RequestUseTool();
}

void UIoAInventoryComponent::OnUseToolReleased()
{
	ReleaseDraw();
}

void UIoAInventoryComponent::ToggleInventoryScreen()
{
	ToggleScreen(InventoryScreen);
}

void UIoAInventoryComponent::ToggleCraftingScreen()
{
	if (CraftingScreen && !CraftingScreen->IsOpen())
	{
		CraftingScreen->SetStation(nullptr);
	}
	ToggleScreen(CraftingScreen);
}

void UIoAInventoryComponent::ToggleTechTreeScreen()
{
	ToggleScreen(TechTreeScreen);
}

void UIoAInventoryComponent::ToggleScreen(UIoAScreenWidget* Screen)
{
	if (!Screen)
	{
		return;
	}
	const bool bOpen = !Screen->IsOpen();
	for (UIoAScreenWidget* Other : TArray<UIoAScreenWidget*>{InventoryScreen, CraftingScreen, TechTreeScreen, BodySelectScreen, MainMenu, ChestScreen, OpenScreen.Get()})
	{
		if (Other && Other != Screen && Other->IsOpen())
		{
			Other->SetOpen(false);
		}
	}
	Screen->SetOpen(bOpen);
	OpenScreen = bOpen ? Screen : nullptr;
	if (Hud)
	{
		Hud->SetPanelOpen(bOpen);
	}

	APlayerController* PC = Screen->GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	PC->SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void UIoAInventoryComponent::Multicast_PlayHarvest_Implementation(UAnimMontage* Montage)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Montage)
	{
		return;
	}
	// The archer let go before the server's draw came back: it would hold the pose with nothing to end it.
	const UIoAItemData* InHand = GetEquipped(EIoAEquipSlot::Hand);
	if (InHand && Montage == InHand->DrawMontage && !bDrawingBow && Character->IsLocallyControlled())
	{
		return;
	}
	const float Length = Character->PlayAnimMontage(Montage);
	// Some tools change grip for the swing (both hands on a spear) and go back to the carry grip after it.
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	if (Tool && (Tool->bUseHoldWhenUsing || Tool->bCarryOnBodyHand) && HeldComponent && Tool->IsUseMontage(Montage))
	{
		ApplyGrip(Tool, true);
		TWeakObjectPtr<const UIoAItemData> WeakTool = Tool;
		GetWorld()->GetTimerManager().SetTimer(GripTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakTool]
		{
			if (HeldComponent && WeakTool.IsValid() && GetEquipped(EIoAEquipSlot::Hand) == WeakTool.Get())
			{
				ApplyGrip(WeakTool.Get(), false);
			}
		}), FMath::Max(Length, 0.05f), false);
	}
}

void UIoAInventoryComponent::Multicast_HarvestSound_Implementation(const UIoAItemData* Tool, FVector_NetQuantize Where)
{
	if (Tool)
	{
		PlayOneOf(Tool->HarvestSounds, Where, Tool->HarvestSoundVolume);
	}
}

void UIoAInventoryComponent::Multicast_GatherSound_Implementation(const UIoAItemData* Item, FVector_NetQuantize Where)
{
	if (Item)
	{
		PlayOneOf(Item->GatherSounds, Where, Item->GatherSoundVolume);
	}
}

void UIoAInventoryComponent::PlayOneOf(const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Where, float Volume)
{
	const int32 Count = Sounds.Num();
	if (Count == 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	int32 Pick = FMath::RandRange(0, Count - 1);
	if (Pick == LastHarvestSound)
	{
		Pick = (Pick + 1) % Count;
	}
	LastHarvestSound = Pick;
	if (USoundBase* Sound = Sounds[Pick])
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, Volume * FMath::FRandRange(0.88f, 1.f), FMath::FRandRange(0.93f, 1.07f));
	}
}

void UIoAInventoryComponent::Client_Notice_Implementation(const FText& Message)
{
	OnNotice.Broadcast(Message);
}

bool UIoAInventoryComponent::HasToolFor(const FIoAHarvestTarget& Target) const
{
	const UIoAItemData* Needed = Target.RequiredTool();
	return !Needed || GetEquipped(EIoAEquipSlot::Hand) == Needed;
}

void UIoAInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Only the owner needs the bag; everyone needs to see the clothes.
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, Items, COND_OwnerOnly);
	DOREPLIFETIME(UIoAInventoryComponent, Equipped);
	DOREPLIFETIME(UIoAInventoryComponent, BodyType);
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, CharacterId, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, Hotbar, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, KnowledgePoints, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, UnlockedRecipes, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, UnlockedTiers, COND_OwnerOnly);
	// The owner predicts its own draw.
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, bDrawingBow, COND_SkipOwner);
	DOREPLIFETIME(UIoAInventoryComponent, FishingFloat);
	DOREPLIFETIME(UIoAInventoryComponent, EquippedWear);
}

int32 UIoAInventoryComponent::CountItem(const UIoAItemData* Item) const
{
	int32 Total = 0;
	for (const FIoAItemStack& Stack : Items)
	{
		if (Stack.Item == Item)
		{
			Total += Stack.Count;
		}
	}
	return Total;
}

bool UIoAInventoryComponent::CanCraft(const UIoARecipeData* Recipe) const
{
	if (!Recipe || !Recipe->Result || !IsRecipeUnlocked(Recipe) || !IsNearStation(Recipe->RequiredStation))
	{
		return false;
	}
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		if (CountItem(Ingredient.Item) < Ingredient.Count)
		{
			return false;
		}
	}
	return true;
}

UIoAItemData* UIoAInventoryComponent::GetEquipped(EIoAEquipSlot Slot) const
{
	return Equipped.IsValidIndex(static_cast<int32>(Slot)) ? Equipped[static_cast<int32>(Slot)].Get() : nullptr;
}

int32 UIoAInventoryComponent::SpaceFor(const UIoAItemData* Item) const
{
	int32 Space = (MaxSlots - Items.Num()) * Item->MaxStack;
	for (const FIoAItemStack& Stack : Items)
	{
		if (Stack.Item == Item)
		{
			Space += Item->MaxStack - Stack.Count;
		}
	}
	return FMath::Max(Space, 0);
}

int32 UIoAInventoryComponent::AddItem(UIoAItemData* Item, int32 Count, float Wear)
{
	if (!GetOwner()->HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}

	const int32 ToAdd = FMath::Min(Count, SpaceFor(Item));
	int32 Left = ToAdd;
	for (FIoAItemStack& Stack : Items)
	{
		if (Left > 0 && Stack.Item == Item && Stack.Count < Item->MaxStack && Stack.Wear == Wear)
		{
			const int32 Moved = FMath::Min(Left, Item->MaxStack - Stack.Count);
			Stack.Count += Moved;
			Left -= Moved;
		}
	}
	while (Left > 0)
	{
		const int32 Moved = FMath::Min(Left, Item->MaxStack);
		Items.Add({Item, Moved, Wear});
		Left -= Moved;
	}

	if (ToAdd > 0)
	{
		OnRep_Items();
		AutoAssignHotbar(Item);
		Client_ItemGained(Item, ToAdd);
	}
	return ToAdd;
}

float UIoAInventoryComponent::GetBlowProtection() const
{
	float Total = 0.f;
	for (const TObjectPtr<UIoAItemData>& Worn : Equipped)
	{
		Total += Worn ? Worn->BlowProtection : 0.f;
	}
	return FMath::Clamp(Total, 0.f, MaxBlowProtection);
}

float UIoAInventoryComponent::GetColdProtection() const
{
	float Total = 0.f;
	for (const TObjectPtr<UIoAItemData>& Worn : Equipped)
	{
		Total += Worn ? Worn->ColdProtection : 0.f;
	}
	return FMath::Clamp(Total, 0.f, MaxColdProtection);
}

void UIoAInventoryComponent::AddItemOrDrop(UIoAItemData* Item, int32 Count)
{
	const int32 Left = Count - AddItem(Item, Count);
	if (GetOwner()->HasAuthority() && Item && Left > 0)
	{
		AIoADroppedItem::Throw(GetOwner(), Item, Left);
		Client_Notice(FText::Format(FText::FromString(TEXT("Mochila cheia: {0} ficou no chão")), Item->DisplayName));
	}
}

bool UIoAInventoryComponent::RemoveItem(UIoAItemData* Item, int32 Count, int32 First)
{
	if (!GetOwner()->HasAuthority() || !Item || Count <= 0 || CountItem(Item) < Count)
	{
		return false;
	}

	if (Items.IsValidIndex(First) && Items[First].Item == Item)
	{
		const int32 Taken = FMath::Min(Count, Items[First].Count);
		Items[First].Count -= Taken;
		Count -= Taken;
		if (Items[First].Count == 0)
		{
			Items.RemoveAt(First);
		}
	}
	// Take from the last stacks first so the first stack stays full.
	for (int32 i = Items.Num() - 1; i >= 0 && Count > 0; --i)
	{
		if (Items[i].Item == Item)
		{
			const int32 Taken = FMath::Min(Count, Items[i].Count);
			Items[i].Count -= Taken;
			Count -= Taken;
			if (Items[i].Count == 0)
			{
				Items.RemoveAt(i);
			}
		}
	}
	OnRep_Items();
	return true;
}

AIoAResourceNode* UIoAInventoryComponent::FindNodeInReach(bool bNeedsTool) const
{
	const AActor* Owner = GetOwner();
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAFindResource), false, Owner);
	Owner->GetWorld()->OverlapMultiByObjectType(Overlaps, Owner->GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(InteractRange), Params);

	AIoAResourceNode* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AIoAResourceNode* Node = Cast<AIoAResourceNode>(Overlap.GetActor());
		if (!Node || Node->IsDepleted() || Node->NeedsTool() != bNeedsTool)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Node->GetActorLocation(), Owner->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			Best = Node;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

bool UIoAInventoryComponent::FindTarget(bool bNeedsTool, FIoAHarvestTarget& Out) const
{
	const FVector Here = GetOwner()->GetActorLocation();
	FIoAHarvestTarget Instance;
	const AIoAHarvestManager* Manager = AIoAHarvestManager::Get(this);
	const bool bInstance = Manager && Manager->FindInstance(Here, InteractRange, bNeedsTool, Instance);
	AIoAResourceNode* Node = FindNodeInReach(bNeedsTool);

	if (Node && (!bInstance || FVector::Dist2D(Node->GetActorLocation(), Here) <= FVector::Dist2D(Instance.Location, Here)))
	{
		Out = FIoAHarvestTarget();
		Out.Node = Node;
		Out.Location = Node->GetActorLocation();
		return true;
	}
	if (bInstance)
	{
		Out = Instance;
		return true;
	}
	return false;
}

bool UIoAInventoryComponent::FindAnyTarget(FIoAHarvestTarget& Out) const
{
	FIoAHarvestTarget ByHand, WithTool;
	const bool bHand = FindTarget(false, ByHand);
	const bool bTool = FindTarget(true, WithTool);
	if (!bHand && !bTool)
	{
		return false;
	}
	const FVector Here = GetOwner()->GetActorLocation();
	Out = (bHand && (!bTool || FVector::Dist2D(ByHand.Location, Here) <= FVector::Dist2D(WithTool.Location, Here))) ? ByHand : WithTool;
	return true;
}

bool UIoAInventoryComponent::RequestInteract()
{
	FIoAHarvestTarget Target;
	if (IsAnyScreenOpen() || !FindTarget(false, Target))
	{
		return false;
	}
	// Turn locally too: the owning client drives its own pawn's rotation.
	FaceLocation(Target.Location);
	Server_Interact();
	return true;
}

bool UIoAInventoryComponent::RequestUseTool()
{
	if (!GetEquipped(EIoAEquipSlot::Hand) || IsAnyScreenOpen())
	{
		return false;
	}
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	FIoAHarvestTarget Target;
	if (const AIoAAnimal* Prey = Tool->AttackDamage > 0.f ? AnimalInReach(false, Tool->AttackReach) : nullptr)
	{
		FaceLocation(Prey->GetActorLocation());
	}
	else if (FindTarget(true, Target))
	{
		FaceLocation(Target.Location);
	}
	Server_UseTool();
	return true;
}

bool UIoAInventoryComponent::IsAnyScreenOpen() const
{
	return (InventoryScreen && InventoryScreen->IsOpen()) || (CraftingScreen && CraftingScreen->IsOpen()) || (TechTreeScreen && TechTreeScreen->IsOpen());
}

void UIoAInventoryComponent::FaceLocation(const FVector& Location) const
{
	FVector ToTarget = Location - GetOwner()->GetActorLocation();
	ToTarget.Z = 0.f;
	if (!ToTarget.IsNearlyZero())
	{
		GetOwner()->SetActorRotation(ToTarget.Rotation());
	}
}

void UIoAInventoryComponent::RequestCraft(UIoARecipeData* Recipe, int32 Count, AIoACraftingStation* Station)
{
	Server_Craft(Recipe, FMath::Clamp(Count, 1, 99), Station);
}

bool UIoAInventoryComponent::IsStationInReach(const AIoACraftingStation* Station) const
{
	return Station && GetOwner() && FVector::Dist2D(Station->GetActorLocation(), GetOwner()->GetActorLocation()) <= FMath::Max(Station->Radius, InteractRange) + 150.f;
}

int32 UIoAInventoryComponent::MaxCraftable(const UIoARecipeData* Recipe) const
{
	if (!Recipe || Recipe->Ingredients.IsEmpty())
	{
		return Recipe ? 99 : 0;
	}
	int32 Most = 99;
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		if (Ingredient.Item && Ingredient.Count > 0)
		{
			Most = FMath::Min(Most, CountItem(Ingredient.Item) / Ingredient.Count);
		}
	}
	return Most;
}

bool UIoAInventoryComponent::CanCraftAt(const UIoARecipeData* Recipe, int32 Count, const AIoACraftingStation* Station, FText* WhyNot) const
{
	auto Fail = [WhyNot](const FText& Reason)
	{
		if (WhyNot)
		{
			*WhyNot = Reason;
		}
		return false;
	};
	if (!Recipe || !Recipe->Result || Count < 1)
	{
		return Fail(FText::FromString(TEXT("Escolha uma receita")));
	}
	if (!IsRecipeUnlocked(Recipe))
	{
		return Fail(FText::FromString(TEXT("Receita ainda não aprendida (Árvore de Evolução)")));
	}
	const UIoAStorageComponent* Out = nullptr;
	if (!Recipe->RequiredStation.IsNone())
	{
		if (!Station || Station->StationId != Recipe->RequiredStation || !IsStationInReach(Station))
		{
			return Fail(FText::Format(FText::FromString(TEXT("Requer {0} por perto")), AIoACraftingStation::NameOf(this, Recipe->RequiredStation)));
		}
		Out = Station->Storage;
	}
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		if (CountItem(Ingredient.Item) < Ingredient.Count * Count)
		{
			return Fail(FText::Format(FText::FromString(TEXT("Faltam materiais: {0}")), Ingredient.Item ? Ingredient.Item->DisplayName : FText::GetEmpty()));
		}
	}
	const int32 Total = FMath::Max(1, Recipe->ResultCount) * Count;
	if (Out ? !Out->CanFit(Recipe->Result, Total) : SpaceFor(Recipe->Result) < Total)
	{
		return Fail(FText::FromString(Out ? TEXT("Saída da bancada cheia: recolha os itens prontos") : TEXT("Mochila sem espaço para o resultado")));
	}
	return true;
}

void UIoAInventoryComponent::RequestEquip(UIoAItemData* Item, int32 Index)
{
	Server_Equip(Item, Index);
}

void UIoAInventoryComponent::RequestUnequip(EIoAEquipSlot Slot)
{
	Server_Unequip(Slot);
}

bool UIoAInventoryComponent::HarvestTarget(const FIoAHarvestTarget& Target)
{
	bool bHarvested = false;
	const UIoAItemData* Tool = Target.RequiredTool();
	// The blow lands even when nothing comes of it (a full bag).
	if (Tool && Tool == GetEquipped(EIoAEquipSlot::Hand) && !Tool->HarvestSounds.IsEmpty())
	{
		Multicast_HarvestSound(Tool, Target.Location);
	}
	if (AIoAResourceNode* Node = Target.Node.Get())
	{
		bHarvested = Node->Harvest(this);
	}
	else if (AIoAHarvestManager* Manager = AIoAHarvestManager::Get(this); Manager && Target.Component.IsValid())
	{
		bHarvested = Manager->HitInstance(Target.Component.Get(), Target.Index, this, GetOwner()->GetActorLocation());
	}
	if (bHarvested)
	{
		const UIoAItemData* Gathered = Target.Yield();
		if (!Tool && Gathered && !Gathered->GatherSounds.IsEmpty())
		{
			Multicast_GatherSound(Gathered, Target.Location);
		}
		AddKnowledge(PointsPerHarvest);
		if (Tool && Tool == GetEquipped(EIoAEquipSlot::Hand))
		{
			WearEquipped(EIoAEquipSlot::Hand, 1.f);
		}
	}
	return bHarvested;
}

void UIoAInventoryComponent::HarvestOnImpact(const FIoAHarvestTarget& Target, float Delay)
{
	// The items land when the swing connects, not when the button is pressed.
	FTimerHandle Timer;
	GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, Target] { HarvestTarget(Target); }),
		FMath::Max(Delay, 0.01f), false);
}

void UIoAInventoryComponent::Server_Interact_Implementation()
{
	const float Now = GetWorld()->GetTimeSeconds();
	FIoAHarvestTarget Target;
	if (Now - LastActionTime < GatherCooldown || !FindTarget(false, Target))
	{
		return;
	}
	LastActionTime = Now;
	FaceLocation(Target.Location);
	Multicast_PlayHarvest(HarvestMontage);
	HarvestOnImpact(Target, GatherImpactDelay);
}

void UIoAInventoryComponent::Server_UseTool_Implementation()
{
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Tool)
	{
		return;
	}
	const bool bCombo = !Tool->AttackCombo.IsEmpty();
	const float ReadyTime = bCombo ? SwingReadyTime : FMath::Max(SwingReadyTime, LastActionTime + ToolUseCooldown);
	if (Now < ReadyTime)
	{
		// A combo press that comes a little early is kept and played as soon as the swing may start, so combos keep their rhythm.
		FTimerManager& Timers = GetWorld()->GetTimerManager();
		if (bCombo && ReadyTime - Now <= SwingBufferTime && !Timers.IsTimerActive(BufferedSwingTimer))
		{
			Timers.SetTimer(BufferedSwingTimer, FTimerDelegate::CreateWeakLambda(this, [this] { Server_UseTool_Implementation(); }), ReadyTime - Now + 0.01f, false);
		}
		return;
	}
	// A carcass at the feet: the click is not for the bush behind it.
	AIoAAnimal* Prey = Tool->AttackDamage > 0.f ? AnimalInReach(false, Tool->AttackReach) : nullptr;
	if (!Prey)
	{
		if (const AIoAAnimal* Carcass = AnimalInReach(true, InteractRange + 80.f))
		{
			Client_Notice(FText::Format(FText::FromString(TEXT("Aperte E: {0} {1}")), Carcass->ButcherVerb, Carcass->GetDisplayName()));
			return;
		}
	}
	// Fighting takes stamina; gathering does not.
	if (Prey)
	{
		UIoAStaminaComponent* Stamina = GetOwner()->FindComponentByClass<UIoAStaminaComponent>();
		if (Stamina && !Stamina->TrySpend(Stamina->AttackCost))
		{
			Client_Notice(FText::FromString(TEXT("Sem fôlego")));
			return;
		}
	}
	LastActionTime = Now;

	// Which swing: the next of the combo while it is still going, otherwise its first one.
	UAnimMontage* Montage = Tool->UseMontage ? Tool->UseMontage.Get() : HarvestMontage.Get();
	float ImpactDelay = ToolImpactDelay;
	float Damage = Tool->AttackDamage;
	bool bHeavy = false;
	if (bCombo)
	{
		const bool bContinue = ComboTool.Get() == Tool && Now <= ComboContinueUntil;
		ComboStep = bContinue ? (ComboStep + 1) % Tool->AttackCombo.Num() : 0;
		ComboTool = Tool;
		const FIoAAttackStep& Step = Tool->AttackCombo[ComboStep];
		if (Step.Montage)
		{
			Montage = Step.Montage;
		}
		ImpactDelay = Step.ImpactTime;
		Damage *= Step.DamageScale;
		bHeavy = Step.DamageScale >= 1.5f;
		ComboContinueUntil = Now + (Montage ? Montage->GetPlayLength() : ImpactDelay) + Tool->ComboGrace;
		SwingReadyTime = Now + ImpactDelay + ComboRecoverTime;
	}

	// An animal in reach takes the swing (weapons only); the hit lands with the swing.
	if (Prey && Damage > 0.f)
	{
		FaceLocation(Prey->GetActorLocation());
		LungeTowards(Prey, ImpactDelay);
		TWeakObjectPtr<AIoAAnimal> WeakPrey = Prey;
		const float Reach = Tool->AttackReach;
		const TWeakObjectPtr<const UIoAItemData> Weapon = Tool;
		GetWorld()->GetTimerManager().SetTimer(StrikeTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakPrey, Weapon, Damage, Reach, bHeavy]
		{
			AIoAAnimal* Hit = WeakPrey.Get();
			if (Hit && FVector::Dist2D(Hit->GetActorLocation(), GetOwner()->GetActorLocation()) <= Reach + 120.f)
			{
				Hit->TakeHit(Damage, GetOwner(), bHeavy);
				if (Weapon.IsValid() && Weapon.Get() == GetEquipped(EIoAEquipSlot::Hand))
				{
					WearEquipped(EIoAEquipSlot::Hand, 1.f);
				}
			}
		}), FMath::Max(ImpactDelay, 0.01f), false);
		Multicast_PlayHarvest(Montage);
		return;
	}

	// The hammer on a damaged hull.
	if (AIoABoat* Broken = BoatToRepair())
	{
		if (RepairMaterialFor(Broken))
		{
			FTimerHandle Timer;
			TWeakObjectPtr<AIoABoat> WeakBoat = Broken;
			GetWorld()->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, WeakBoat] { RepairBoat(WeakBoat.Get()); }), FMath::Max(ImpactDelay, 0.01f), false);
		}
		else
		{
			Client_Notice(FText::FromString(TEXT("Precisa de Madeira ou Tábua para consertar o casco")));
		}
		Multicast_PlayHarvest(Montage);
		return;
	}

	// Always swing; only a target that wants this tool gives anything.
	FIoAHarvestTarget Target;
	if (FindTarget(true, Target))
	{
		FaceLocation(Target.Location);
		if (HasToolFor(Target))
		{
			HarvestOnImpact(Target, ImpactDelay);
		}
		else
		{
			Client_Notice(FText::Format(FText::FromString(TEXT("Precisa de {0} na mão")), Target.RequiredTool()->DisplayName));
		}
	}
	Multicast_PlayHarvest(Montage);
}

void UIoAInventoryComponent::LungeTowards(const AActor* Target, float ImpactDelay)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Target || LungeMaxDistance <= 0.f)
	{
		return;
	}
	// Close the gap to the target's body, up to LungeMaxDistance, arriving just before the weapon connects.
	const FVector ToTarget = Target->GetActorLocation() - Character->GetActorLocation();
	const float Gap = ToTarget.Size2D() - Target->GetSimpleCollisionRadius() - Character->GetSimpleCollisionRadius();
	const float Distance = FMath::Min(Gap - LungeStopGap, LungeMaxDistance);
	if (Distance < 10.f)
	{
		return;
	}
	const float Duration = FMath::Clamp(ImpactDelay * 0.7f, 0.08f, 0.3f);
	const FVector Velocity = ToTarget.GetSafeNormal2D() * (Distance / Duration);
	ApplyLunge(Velocity, Duration);
	// The owning client moves its own pawn, so it runs the same push (the listen server's own pawn already has it).
	if (!Character->IsLocallyControlled())
	{
		Client_Lunge(Velocity, Duration);
	}
}

void UIoAInventoryComponent::Client_Lunge_Implementation(FVector Velocity, float Duration)
{
	ApplyLunge(Velocity, Duration);
}

void UIoAInventoryComponent::ApplyLunge(const FVector& Velocity, float Duration)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || !Movement->IsMovingOnGround())
	{
		return;
	}
	const TSharedPtr<FRootMotionSource_ConstantForce> Push = MakeShared<FRootMotionSource_ConstantForce>();
	Push->InstanceName = TEXT("IoALunge");
	Push->AccumulateMode = ERootMotionAccumulateMode::Override;
	// Gravity still pulls, so the step follows slopes instead of floating.
	Push->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	Push->Priority = 5;
	Push->Force = Velocity;
	Push->Duration = Duration;
	Push->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Push->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	Movement->RemoveRootMotionSource(Push->InstanceName);
	Movement->ApplyRootMotionSource(Push);
}

void UIoAInventoryComponent::CancelAttack(float StunSeconds)
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(StrikeTimer);
	Timers.ClearTimer(BufferedSwingTimer);
	ComboContinueUntil = -1000.f;
	SwingReadyTime = FMath::Max(SwingReadyTime, GetWorld()->GetTimeSeconds() + StunSeconds);
}

void UIoAInventoryComponent::RestoreCarryGrip()
{
	GetWorld()->GetTimerManager().ClearTimer(GripTimer);
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	if (HeldComponent && Tool)
	{
		ApplyGrip(Tool, false);
	}
}

void UIoAInventoryComponent::SetGuardGrip(bool bGuarding)
{
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	// A swing out of the guard set its own grip and will put it back.
	if (HeldComponent && Tool && Tool->CanGuard() && Tool->bUseHoldWhenUsing && !GetWorld()->GetTimerManager().IsTimerActive(GripTimer))
	{
		ApplyGrip(Tool, bGuarding);
		// Behind the guard both hands hold the shaft, on every body.
		bGuardGrip = bGuarding && Tool->bAnimatedHands;
		if (bGuardGrip)
		{
			bFollowLeftHand = true;
			SetComponentTickEnabled(true);
		}
	}
}

void UIoAInventoryComponent::ApplyGrip(const UIoAItemData* Tool, bool bUsing)
{
	if (!HeldComponent)
	{
		return;
	}
	USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mannequin = Character ? Character->GetMesh() : nullptr;

	USceneComponent* Hand = Body;
	FName Bone = HandBoneName;
	FTransform Offset = Tool ? Tool->HoldOffset : FTransform::Identity;
	if (Tool && Tool->bHoldInLeftHand)
	{
		// A bow in the left hand of the body the player sees; the right hand pulls the string.
		Bone = LeftHandBoneName;
		Offset = bUsing && Tool->bUseHoldWhenUsing ? Tool->UseHoldOffset : Tool->HoldOffset;
	}
	else if (Tool && Tool->bCarryOnBodyHand && Body)
	{
		// Always in the fingers the player sees; the swing may use its own grip (UseHoldOffset, also on the body's hand).
		Offset = bUsing && Tool->bUseHoldWhenUsing ? Tool->UseHoldOffset : Tool->CarryHoldOffset;
	}
	else if (Tool && Tool->bAnimatedHands && Mannequin)
	{
		// Weapons animated for the mannequin (spear pack) swing on the hidden mannequin's hand, where their
		// animations put it; the stylized body's hand turns differently from pose to pose.
		Hand = Mannequin;
		if (bUsing && Tool->bUseHoldWhenUsing)
		{
			Offset = Tool->UseHoldOffset;
		}
	}
	else if (bUsing && Tool && Tool->bUseHoldWhenUsing)
	{
		Offset = Tool->UseHoldOffset;
	}
	bool bFollow = false;
	if (const FIoABodyGrip* Grip = Tool && BodyType ? BodyType->Grips.Find(const_cast<UIoAItemData*>(Tool)) : nullptr)
	{
		Offset = bUsing && Tool->bUseHoldWhenUsing ? Grip->Use : Grip->Hold;
		bFollow = Grip->bFollowLeftHand && Hand == Body && Bone == HandBoneName;
	}
	if (Hand && (HeldComponent->GetAttachParent() != Hand || HeldComponent->GetAttachSocketName() != Bone))
	{
		HeldComponent->AttachToComponent(Hand, FAttachmentTransformRules::KeepRelativeTransform, Bone);
	}
	HeldComponent->SetRelativeTransform(Offset);
	bFollowLeftHand = bFollow;
	bGuardGrip = false;
	FollowBase = Offset;
	FollowWeight = 0.f;
	if (bFollowLeftHand)
	{
		SetComponentTickEnabled(true);
	}
}

void UIoAInventoryComponent::FollowLeftHand(float DeltaTime)
{
	const USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	if (!bFollowLeftHand || !HeldComponent || !Body || HeldComponent->GetAttachParent() != Body)
	{
		return;
	}
	// The middle of the closed fingers: where the shaft goes through a fist.
	auto Fist = [Body](const TCHAR* Side)
	{
		FVector Sum = FVector::ZeroVector;
		for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
		{
			for (int32 Joint = 1; Joint <= 3; ++Joint)
			{
				Sum += Body->GetSocketLocation(*FString::Printf(TEXT("%s_0%d_%s"), Finger, Joint, Side));
			}
		}
		return Sum / 12.f;
	};
	// All in the right hand's space, so the frame the pose was taken from does not matter.
	const FTransform Hand = Body->GetSocketTransform(HandBoneName);
	const FVector Right = Hand.InverseTransformPosition(Fist(TEXT("r")));
	const FVector Reach = (Hand.InverseTransformPosition(Fist(TEXT("l"))) - Right).GetSafeNormal();
	FVector Shaft = FollowBase.GetUnitAxis(EAxis::Z);
	Shaft *= FVector::DotProduct(Shaft, Reach) < 0.f ? -1.f : 1.f;
	// Past this the left hand has let go of the shaft (a swing's follow-through): ease back to the plain grip.
	constexpr float LetGoDegrees = 25.f;
	const bool bHolds = bGuardGrip || FVector::DotProduct(Shaft, Reach) > FMath::Cos(FMath::DegreesToRadians(LetGoDegrees));
	// The weight eases, not the turn: while the hand holds, the shaft does not trail behind it.
	FollowWeight = FMath::FInterpConstantTo(FollowWeight, bHolds ? 1.f : 0.f, DeltaTime, 8.f);
	const FQuat FollowTurn = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Shaft, Reach), FollowWeight);
	FTransform Offset = FollowBase;
	Offset.SetRotation(FollowTurn * FollowBase.GetRotation());
	Offset.SetTranslation(Right + FollowTurn.RotateVector(FollowBase.GetTranslation() - Right));
	HeldComponent->SetRelativeTransform(Offset);
}

void UIoAInventoryComponent::Server_Craft_Implementation(UIoARecipeData* Recipe, int32 Count, AIoACraftingStation* Station)
{
	Count = FMath::Clamp(Count, 1, 99);
	// Pieces to place are built through the build component, never here.
	FText WhyNot;
	if (!Recipe || Recipe->Placeable || !CanCraftAt(Recipe, Count, Station, &WhyNot))
	{
		if (!WhyNot.IsEmpty())
		{
			Client_Notice(WhyNot);
		}
		return;
	}
	// Everything was checked above (ingredients and room for all of the result), so nothing below can fail halfway.
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		RemoveItem(Ingredient.Item, Ingredient.Count * Count);
	}
	const int32 Total = FMath::Max(1, Recipe->ResultCount) * Count;
	if (!Recipe->RequiredStation.IsNone() && Station && Station->Storage)
	{
		Station->Storage->AddItem(Recipe->Result, Total);
	}
	else
	{
		AddItem(Recipe->Result, Total);
	}
	AddKnowledge(PointsPerCraft * Count);
}

void UIoAInventoryComponent::RequestStationTake(AIoACraftingStation* Station, UIoAItemData* Item, int32 Count)
{
	Server_StationTake(Station, Item, Count);
}

void UIoAInventoryComponent::RequestStationTakeAll(AIoACraftingStation* Station)
{
	Server_StationTakeAll(Station);
}

void UIoAInventoryComponent::Server_StationTake_Implementation(AIoACraftingStation* Station, UIoAItemData* Item, int32 Count)
{
	if (!IsStationInReach(Station) || !Station->Storage || !Item || Count <= 0)
	{
		return;
	}
	// Only what the bag accepts leaves the station: nothing is lost and nothing doubles.
	const int32 Wanted = FMath::Min(Count, Station->Storage->CountItem(Item));
	const int32 Added = AddItem(Item, Wanted);
	Station->Storage->RemoveItem(Item, Added);
	if (Added < Wanted)
	{
		Client_Notice(FText::FromString(TEXT("Mochila cheia: o resto ficou na bancada")));
	}
}

void UIoAInventoryComponent::Server_StationTakeAll_Implementation(AIoACraftingStation* Station)
{
	if (!IsStationInReach(Station) || !Station->Storage)
	{
		return;
	}
	bool bLeft = false;
	for (const FIoAItemStack& Stack : TArray<FIoAItemStack>(Station->Storage->GetItems()))
	{
		const int32 Added = AddItem(Stack.Item, Stack.Count);
		Station->Storage->RemoveItem(Stack.Item, Added);
		bLeft |= Added < Stack.Count;
	}
	if (bLeft)
	{
		Client_Notice(FText::FromString(TEXT("Mochila cheia: o resto ficou na bancada")));
	}
}

void UIoAInventoryComponent::RequestMoveBagSlot(int32 From, int32 To)
{
	if (From != To)
	{
		Server_MoveBagSlot(From, To);
	}
}

void UIoAInventoryComponent::Server_MoveBagSlot_Implementation(int32 From, int32 To)
{
	if (!Items.IsValidIndex(From) || To < 0 || To >= MaxSlots || From == To)
	{
		return;
	}
	if (Items.IsValidIndex(To))
	{
		// Same item: fill the target stack first; otherwise swap the two.
		if (Items[To].Item == Items[From].Item && Items[To].Item)
		{
			const int32 Room = FMath::Max(0, Items[To].Item->MaxStack - Items[To].Count);
			const int32 Moved = FMath::Min(Room, Items[From].Count);
			if (Moved > 0)
			{
				Items[To].Count += Moved;
				Items[From].Count -= Moved;
				if (Items[From].Count <= 0)
				{
					Items.RemoveAt(From);
				}
				OnRep_Items();
				return;
			}
		}
		Items.Swap(From, To);
	}
	else
	{
		// Empty cell: the bag is a packed list, so the stack goes last.
		const FIoAItemStack Moved = Items[From];
		Items.RemoveAt(From);
		Items.Add(Moved);
	}
	OnRep_Items();
}

bool UIoAInventoryComponent::CanDropItems() const
{
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	return !Vitals || !Vitals->IsDead();
}

void UIoAInventoryComponent::RequestDropBagSlot(int32 Index, int32 Count)
{
	if (Items.IsValidIndex(Index) && Items[Index].Item)
	{
		Server_DropBagSlot(Index, Items[Index].Item, Count > 0 ? Count : Items[Index].Count);
	}
}

void UIoAInventoryComponent::Server_DropBagSlot_Implementation(int32 Index, UIoAItemData* Item, int32 Count)
{
	if (!Items.IsValidIndex(Index) || !Item || Items[Index].Item != Item || Count <= 0 || !CanDropItems())
	{
		return;
	}
	const int32 Thrown = FMath::Min(Count, Items[Index].Count);
	if (!AIoADroppedItem::Throw(GetOwner(), Item, Thrown, Items[Index].Wear))
	{
		return;
	}
	Items[Index].Count -= Thrown;
	if (Items[Index].Count <= 0)
	{
		Items.RemoveAt(Index);
	}
	OnRep_Items();
}

void UIoAInventoryComponent::RequestDropEquipped(EIoAEquipSlot Slot)
{
	if (GetEquipped(Slot))
	{
		Server_DropEquipped(Slot);
	}
}

void UIoAInventoryComponent::Server_DropEquipped_Implementation(EIoAEquipSlot Slot)
{
	UIoAItemData* Item = GetEquipped(Slot);
	if (Item && CanDropItems() && AIoADroppedItem::Throw(GetOwner(), Item, 1, GetEquippedWear(Slot)))
	{
		Equipped[static_cast<int32>(Slot)] = nullptr;
		EquippedWear[static_cast<int32>(Slot)] = 0.f;
		OnRep_Equipped();
	}
}

AIoADroppedItem* UIoAInventoryComponent::DropInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoADroppedItem* Best = nullptr;
	float BestDistance = InteractRange;
	for (TActorIterator<AIoADroppedItem> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - Here;
		const float Distance = To.Size2D();
		if (It->GetItem() && Distance < BestDistance && FMath::Abs(To.Z) < 180.f
			&& (Distance < 90.f || FVector::DotProduct(Facing, To.GetSafeNormal2D()) > 0.4f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UIoAInventoryComponent::Server_PickUpDrop_Implementation(AIoADroppedItem* Drop)
{
	if (!Drop || !Drop->GetItem() || !CanDropItems()
		|| FVector::Dist(Drop->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 200.f)
	{
		return;
	}
	const int32 Added = AddItem(Drop->GetItem(), Drop->GetCount(), Drop->GetWear());
	if (Added > 0)
	{
		if (!Drop->GetItem()->GatherSounds.IsEmpty())
		{
			Multicast_GatherSound(Drop->GetItem(), Drop->GetActorLocation());
		}
		Drop->Take(Added);
	}
	else
	{
		Client_Notice(FText::FromString(TEXT("Mochila cheia")));
	}
}

void UIoAInventoryComponent::OnDropPressed()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (PC && InventoryScreen && InventoryScreen->IsOpen())
	{
		const bool bAll = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
		RequestDropBagSlot(InventoryScreen->GetBagSlotUnderMouse(), bAll ? 0 : 1);
	}
}

void UIoAInventoryComponent::Server_Equip_Implementation(UIoAItemData* Item, int32 Index)
{
	// The one asked for, or the most worn of them.
	Index = Items.IsValidIndex(Index) && Items[Index].Item == Item ? Index : MostWorn(Item);
	const float Wear = Items.IsValidIndex(Index) ? Items[Index].Wear : 0.f;
	if (!Item || !Item->IsWearable() || !RemoveItem(Item, 1, Index))
	{
		return;
	}

	const int32 Slot = static_cast<int32>(Item->EquipSlot);
	if (UIoAItemData* Previous = Equipped[Slot])
	{
		if (AddItem(Previous, 1, EquippedWear[Slot]) == 0)
		{
			AddItem(Item, 1, Wear);  // no room for the old piece: undo
			return;
		}
	}
	Equipped[Slot] = Item;
	EquippedWear[Slot] = Wear;
	OnRep_Equipped();
}

void UIoAInventoryComponent::Server_Unequip_Implementation(EIoAEquipSlot Slot)
{
	UIoAItemData* Item = GetEquipped(Slot);
	if (!Item || AddItem(Item, 1, GetEquippedWear(Slot)) == 0)
	{
		return;
	}
	Equipped[static_cast<int32>(Slot)] = nullptr;
	EquippedWear[static_cast<int32>(Slot)] = 0.f;
	OnRep_Equipped();
}

// Durability: what is in use wears; at the end it breaks and is gone. Repaired where it is made.

float UIoAInventoryComponent::GetEquippedWear(EIoAEquipSlot Slot) const
{
	return EquippedWear.IsValidIndex(static_cast<int32>(Slot)) ? EquippedWear[static_cast<int32>(Slot)] : 0.f;
}

int32 UIoAInventoryComponent::MostWorn(const UIoAItemData* Item) const
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Item && Index < Items.Num(); ++Index)
	{
		if (Items[Index].Item == Item && (Best == INDEX_NONE || Items[Index].Wear > Items[Best].Wear))
		{
			Best = Index;
		}
	}
	return Best;
}

void UIoAInventoryComponent::WearEquipped(EIoAEquipSlot Slot, float Amount)
{
	const int32 Index = static_cast<int32>(Slot);
	const UIoAItemData* Item = GetEquipped(Slot);
	if (!GetOwner()->HasAuthority() || !Item || !Item->WearsOut() || Amount <= 0.f || !EquippedWear.IsValidIndex(Index))
	{
		return;
	}
	const float WarnAt = Item->MaxDurability * (1.f - LowDurability);
	const float Before = EquippedWear[Index];
	EquippedWear[Index] = Before + Amount;
	if (EquippedWear[Index] >= Item->MaxDurability - 0.01f)
	{
		Equipped[Index] = nullptr;
		EquippedWear[Index] = 0.f;
		OnRep_Equipped();
		Client_Notice(FText::Format(FText::FromString(TEXT("Quebrou: {0}")), Item->DisplayName));
		return;
	}
	if (Before < WarnAt && EquippedWear[Index] >= WarnAt)
	{
		Client_Notice(FText::Format(FText::FromString(TEXT("Quase quebrando, conserte logo: {0}")), Item->DisplayName));
	}
	OnRep_Items();
}

void UIoAInventoryComponent::WearClothes(float Blows, float ExposedMinutes)
{
	for (int32 Index = 0; Index < Equipped.Num(); ++Index)
	{
		if (const UIoAItemData* Item = Equipped[Index])
		{
			WearEquipped(static_cast<EIoAEquipSlot>(Index), Item->WearPerBlow * Blows + Item->WearPerExposedMinute * ExposedMinutes);
		}
	}
}

UIoARecipeData* UIoAInventoryComponent::RepairRecipe(const UIoAItemData* Item) const
{
	if (Item && Item->WearsOut() && TechTree)
	{
		for (UIoARecipeData* Recipe : TechTree->Recipes)
		{
			if (Recipe && Recipe->Result == Item && !Recipe->Placeable && !Recipe->Ingredients.IsEmpty())
			{
				return Recipe;
			}
		}
	}
	return nullptr;
}

TArray<FIoAItemStack> UIoAInventoryComponent::RepairCost(const UIoAItemData* Item, float Wear) const
{
	TArray<FIoAItemStack> Cost;
	const UIoARecipeData* Recipe = RepairRecipe(Item);
	if (!Recipe || Wear <= 0.f)
	{
		return Cost;
	}
	const float Share = RepairShare * FMath::Clamp(Wear / Item->MaxDurability, 0.f, 1.f);
	float Sum = 0.f;
	int32 Left = 0;
	TArray<float> Rest;
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		const float Exact = Ingredient.Count * Share;
		Cost.Add({Ingredient.Item, FMath::FloorToInt(Exact)});
		Rest.Add(Exact - FMath::FloorToInt(Exact));
		Sum += Exact;
		Left -= FMath::FloorToInt(Exact);
	}
	// The fractions add up to whole materials, given to the largest ones: the total never passes the share.
	Left += FMath::Max(1, FMath::FloorToInt(Sum + 0.01f));
	for (; Left > 0; --Left)
	{
		int32 Largest = 0;
		for (int32 Index = 1; Index < Rest.Num(); ++Index)
		{
			Largest = Rest[Index] > Rest[Largest] + 0.001f ? Index : Largest;
		}
		++Cost[Largest].Count;
		Rest[Largest] = -1.f;
	}
	Cost.RemoveAll([](const FIoAItemStack& Stack) { return Stack.Count <= 0; });
	return Cost;
}

void UIoAInventoryComponent::RequestRepair(EIoAEquipSlot Slot, int32 Index, UIoAItemData* Item, AIoACraftingStation* Station)
{
	Server_Repair(Slot, Index, Item, Station);
}

void UIoAInventoryComponent::Server_Repair_Implementation(EIoAEquipSlot Slot, int32 Index, UIoAItemData* Item, AIoACraftingStation* Station)
{
	const bool bWorn = Slot != EIoAEquipSlot::None;
	const UIoARecipeData* Recipe = RepairRecipe(Item);
	if (!Recipe || (bWorn ? GetEquipped(Slot) != Item : !Items.IsValidIndex(Index) || Items[Index].Item != Item)
		|| (!Recipe->RequiredStation.IsNone() && (!Station || Station->StationId != Recipe->RequiredStation || !IsStationInReach(Station))))
	{
		return;
	}
	const TArray<FIoAItemStack> Cost = RepairCost(Item, bWorn ? GetEquippedWear(Slot) : Items[Index].Wear);
	if (Cost.IsEmpty())
	{
		return;
	}
	for (const FIoAItemStack& Part : Cost)
	{
		if (CountItem(Part.Item) < Part.Count)
		{
			Client_Notice(FText::Format(FText::FromString(TEXT("Faltam materiais: {0}")), Part.Item->DisplayName));
			return;
		}
	}
	// Mended before the materials leave: taking them out may move the bag's slots.
	(bWorn ? EquippedWear[static_cast<int32>(Slot)] : Items[Index].Wear) = 0.f;
	for (const FIoAItemStack& Part : Cost)
	{
		RemoveItem(Part.Item, Part.Count);
	}
	Client_Notice(FText::Format(FText::FromString(TEXT("Consertado: {0}")), Item->DisplayName));
}

void UIoAInventoryComponent::Client_ItemGained_Implementation(UIoAItemData* Item, int32 Count)
{
	OnItemGained.Broadcast(Item, Count);
}

void UIoAInventoryComponent::OnRep_Items()
{
	OnInventoryChanged.Broadcast();
}

void UIoAInventoryComponent::OnRep_Equipped()
{
	ApplyClothing();
	OnInventoryChanged.Broadcast();
}

USkeletalMeshComponent* UIoAInventoryComponent::FindMeshComponent(FName Name) const
{
	TArray<USkeletalMeshComponent*> Meshes;
	GetOwner()->GetComponents(Meshes);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (Mesh->GetFName() == Name)
		{
			return Mesh;
		}
	}
	return nullptr;
}

void UIoAInventoryComponent::ApplyClothing()
{
	USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	bool bHideTorso = false;
	TSet<FName> Morphs;

	for (EIoAEquipSlot Slot : TEnumRange<EIoAEquipSlot>())
	{
		const UIoAItemData* Item = GetEquipped(Slot);
		if (const FName* GearName = GearComponentNames.Find(Slot))
		{
			if (USkeletalMeshComponent* Gear = FindMeshComponent(*GearName))
			{
				Gear->SetSkeletalMeshAsset(Item ? Item->MeshFor(BodyType) : nullptr);
			}
		}
		if (Item)
		{
			bHideTorso |= Item->bHidesTorsoSkin;
			if (!Item->BodyMorph.IsNone())
			{
				Morphs.Add(Item->BodyMorph);
			}
		}
	}

	if (!Body)
	{
		return;
	}

	// Held tool: a static mesh riding on the hand bone, created the first time one is equipped.
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	if (Tool && Tool->HeldMesh && !HeldComponent)
	{
		HeldComponent = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("HeldTool"));
		HeldComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HeldComponent->SetupAttachment(Body, HandBoneName);
		HeldComponent->RegisterComponent();
	}
	if (HeldComponent)
	{
		GetWorld()->GetTimerManager().ClearTimer(GripTimer);
		ApplyGrip(Tool, false);
		HeldComponent->SetStaticMesh(Tool ? Tool->HeldMesh.Get() : nullptr);
		HeldComponent->SetVisibility(Tool != nullptr);
	}
	// A weapon held in both hands needs the animation's hands (fingers on the shaft, turned wrists), not the fists.
	if (BodyType)
	{
		TSubclassOf<UAnimInstance> WantedAnim = Tool && Tool->bAnimatedHands && BodyType->HandsAnimClass ? BodyType->HandsAnimClass : BodyType->AnimClass;
		// Finger-only variants, when this body has them. Other equipment retains its original animation.
		const bool bWoodcutting = Tool && Tool->GetPathName() == TEXT("/Game/IoA/Items/DA_Item_Machado_Pedra.DA_Item_Machado_Pedra");
		if (!Tool && BodyType->FreeHandsAnimClass)
		{
			WantedAnim = BodyType->FreeHandsAnimClass;
		}
		else if (bWoodcutting && BodyType->WoodcuttingAnimClass)
		{
			WantedAnim = BodyType->WoodcuttingAnimClass;
		}
		if (WantedAnim && Body->GetAnimClass() != WantedAnim)
		{
			Body->SetAnimInstanceClass(WantedAnim);
		}
	}
	// The hidden mannequin drives the body: some tools bring their own idle/walk/run (spear held ready).
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && Character->GetMesh())
	{
		USkeletalMeshComponent* Leader = Character->GetMesh();
		if (!DefaultLocomotionAnim)
		{
			// From the class defaults: right now the mesh may be in a passing pose (at a boat's steering board).
			DefaultLocomotionAnim = Character->GetClass()->GetDefaultObject<ACharacter>()->GetMesh()->GetAnimClass();
		}
		const TSubclassOf<UAnimInstance> WantedLocomotion = Tool && Tool->HeldLocomotionAnim ? Tool->HeldLocomotionAnim : DefaultLocomotionAnim;
		if (WantedLocomotion && Leader->GetAnimClass() != WantedLocomotion)
		{
			Leader->SetAnimInstanceClass(WantedLocomotion);
		}
	}

	for (const FName& Morph : AppliedMorphs.Difference(Morphs))
	{
		Body->SetMorphTarget(Morph, 0.f);
	}
	for (const FName& Morph : Morphs)
	{
		Body->SetMorphTarget(Morph, 1.f);
	}
	AppliedMorphs = MoveTemp(Morphs);

	if (TorsoSkinMaterial && HiddenMaterial)
	{
		// An override list with empty entries renders those sections with the default (grey) material:
		// give every other slot its own material before swapping the torso one.
		if (BodyType && BodyType->Mesh)
		{
			const TArray<FSkeletalMaterial>& Materials = BodyType->Mesh->GetMaterials();
			for (int32 Index = 0; Index < Materials.Num(); ++Index)
			{
				if (Index != TorsoSkinMaterialIndex)
				{
					Body->SetMaterial(Index, Materials[Index].MaterialInterface.Get());
				}
			}
		}
		Body->SetMaterial(TorsoSkinMaterialIndex, bHideTorso ? HiddenMaterial.Get() : TorsoSkinMaterial.Get());
	}
	if (BodyType && BodyType->Mesh)
	{
		const TArray<FSkeletalMaterial>& Materials = BodyType->Mesh->GetMaterials();
		for (const TPair<int32, TObjectPtr<UMaterialInterface>>& Covered : BodyType->TorsoCoveredMaterials)
		{
			if (Materials.IsValidIndex(Covered.Key))
			{
				Body->SetMaterial(Covered.Key, bHideTorso ? Covered.Value.Get() : Materials[Covered.Key].MaterialInterface.Get());
			}
		}
	}
}

void UIoAInventoryComponent::OnHotbarPressed(int32 Index)
{
	if (IsBuilding(GetOwner()))
	{
		return;
	}
	// With the inventory open, the number key files the hovered item into that slot instead.
	if (InventoryScreen && InventoryScreen->IsOpen())
	{
		if (UIoAItemData* Hovered = InventoryScreen->GetHoveredItem())
		{
			RequestSetHotbarSlot(Index, Hovered);
		}
		return;
	}
	if (!IsAnyScreenOpen())
	{
		SelectHotbarSlot(Index);
	}
}

void UIoAInventoryComponent::SelectHotbarSlot(int32 Index)
{
	if (!Hotbar.IsValidIndex(Index))
	{
		return;
	}
	UIoAItemData* Item = Hotbar[Index];
	UIoAItemData* InHand = GetEquipped(EIoAEquipSlot::Hand);
	if (!Item || Item == InHand)
	{
		if (InHand)
		{
			RequestUnequip(EIoAEquipSlot::Hand);
		}
		return;
	}
	if (Item->EquipSlot == EIoAEquipSlot::Hand && CountItem(Item) > 0)
	{
		RequestEquip(Item);
	}
}

void UIoAInventoryComponent::RequestSetHotbarSlot(int32 Index, UIoAItemData* Item)
{
	Server_SetHotbarSlot(Index, Item);
}

void UIoAInventoryComponent::Server_SetHotbarSlot_Implementation(int32 Index, UIoAItemData* Item)
{
	if (!Hotbar.IsValidIndex(Index) || (Item && Item->EquipSlot != EIoAEquipSlot::Hand))
	{
		return;
	}
	if (Item)
	{
		const int32 Previous = Hotbar.IndexOfByKey(Item);
		if (Previous != INDEX_NONE)
		{
			// Moving onto an occupied slot swaps the two.
			Hotbar[Previous] = Hotbar[Index];
		}
	}
	Hotbar[Index] = Item;
	OnRep_Hotbar();
}

void UIoAInventoryComponent::AutoAssignHotbar(UIoAItemData* Item)
{
	if (!Item || Item->EquipSlot != EIoAEquipSlot::Hand || Hotbar.Contains(Item))
	{
		return;
	}
	const int32 Free = Hotbar.IndexOfByKey(nullptr);
	if (Free != INDEX_NONE)
	{
		Hotbar[Free] = Item;
		OnRep_Hotbar();
	}
}

void UIoAInventoryComponent::OnRep_Hotbar()
{
	OnInventoryChanged.Broadcast();
}

void UIoAInventoryComponent::InitProgress()
{
	if (!TechTree)
	{
		return;
	}
	for (int32 Index = 0; Index < TechTree->Tiers.Num(); ++Index)
	{
		if (TechTree->Tiers[Index].bUnlockedAtStart)
		{
			UnlockedTiers.AddUnique(Index + 1);
		}
	}
	for (UIoARecipeData* Recipe : TechTree->Recipes)
	{
		if (Recipe && Recipe->bStartsUnlocked)
		{
			UnlockedRecipes.AddUnique(Recipe);
		}
	}
	OnRep_Progress();
}

TArray<UIoARecipeData*> UIoAInventoryComponent::GetCraftableRecipes() const
{
	TArray<UIoARecipeData*> Out;
	if (TechTree)
	{
		for (UIoARecipeData* Recipe : TechTree->Recipes)
		{
			if (IsRecipeUnlocked(Recipe))
			{
				Out.Add(Recipe);
			}
		}
	}
	return Out;
}

bool UIoAInventoryComponent::IsNearStation(FName StationId) const
{
	return AIoACraftingStation::IsNear(GetOwner(), StationId);
}

bool UIoAInventoryComponent::IsRecipeUnlocked(const UIoARecipeData* Recipe) const
{
	return Recipe && (Recipe->bStartsUnlocked || UnlockedRecipes.Contains(Recipe));
}

bool UIoAInventoryComponent::IsTierUnlocked(int32 Tier) const
{
	return UnlockedTiers.Contains(Tier);
}

bool UIoAInventoryComponent::CanUnlock(const UIoARecipeData* Recipe, FText* WhyNot) const
{
	auto Fail = [WhyNot](const TCHAR* Reason)
	{
		if (WhyNot)
		{
			*WhyNot = FText::FromString(Reason);
		}
		return false;
	};
	if (!Recipe)
	{
		return Fail(TEXT(""));
	}
	if (IsRecipeUnlocked(Recipe))
	{
		return Fail(TEXT("J\u00e1 desbloqueada"));
	}
	if (!IsTierUnlocked(Recipe->Tier))
	{
		return Fail(TEXT("N\u00edvel bloqueado"));
	}
	for (const UIoARecipeData* Required : Recipe->Prerequisites)
	{
		if (!IsRecipeUnlocked(Required))
		{
			return Fail(TEXT("Desbloqueie os requisitos primeiro"));
		}
	}
	if (KnowledgePoints < Recipe->KnowledgeCost)
	{
		return Fail(TEXT("Conhecimento insuficiente"));
	}
	return true;
}

void UIoAInventoryComponent::RequestUnlock(UIoARecipeData* Recipe)
{
	Server_Unlock(Recipe);
}

void UIoAInventoryComponent::Server_Unlock_Implementation(UIoARecipeData* Recipe)
{
	if (!TechTree || !TechTree->Recipes.Contains(Recipe) || !CanUnlock(Recipe))
	{
		return;
	}
	KnowledgePoints -= Recipe->KnowledgeCost;
	UnlockedRecipes.Add(Recipe);
	OnRep_Progress();
	Client_Notice(FText::Format(FText::FromString(TEXT("Receita desbloqueada: {0}")), Recipe->Result ? Recipe->Result->DisplayName : FText::GetEmpty()));
}

void UIoAInventoryComponent::UnlockTier(int32 Tier)
{
	if (GetOwner()->HasAuthority() && !UnlockedTiers.Contains(Tier))
	{
		UnlockedTiers.Add(Tier);
		OnRep_Progress();
	}
}

void UIoAInventoryComponent::AddKnowledge(int32 Points)
{
	if (GetOwner()->HasAuthority() && Points > 0)
	{
		KnowledgePoints += Points;
		OnRep_Progress();
	}
}

void UIoAInventoryComponent::OnRep_Progress()
{
	OnInventoryChanged.Broadcast();
}

void UIoAInventoryComponent::PlayToolSwing()
{
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	Multicast_PlayHarvest(Tool && Tool->UseMontage ? Tool->UseMontage.Get() : HarvestMontage.Get());
}

void UIoAInventoryComponent::WriteSave(FIoAPlayerSave& Out) const
{
	Out.Transform = GetOwner()->GetActorTransform();
	Out.Body = FSoftObjectPath(BodyType.Get());
	if (const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>())
	{
		Out.bHasBed = Vitals->HasBed();
		Out.BedLocation = Vitals->GetBedLocation();
		Out.Thirst = Vitals->GetThirst();
		Out.Hunger = Vitals->GetHunger();
		Out.Warmth = Vitals->GetWarmth();
	}
	for (const FIoAItemStack& Stack : Items)
	{
		Out.Items.Add({FSoftObjectPath(Stack.Item.Get()), Stack.Count, Stack.Wear});
	}
	for (const UIoAItemData* Item : Equipped)
	{
		Out.Equipped.Add(FSoftObjectPath(Item));
	}
	Out.EquippedWear = EquippedWear;
	for (const UIoAItemData* Item : Hotbar)
	{
		Out.Hotbar.Add(FSoftObjectPath(Item));
	}
	Out.KnowledgePoints = KnowledgePoints;
	for (const UIoARecipeData* Recipe : UnlockedRecipes)
	{
		Out.UnlockedRecipes.Add(FSoftObjectPath(Recipe));
	}
	Out.UnlockedTiers = UnlockedTiers;
}

void UIoAInventoryComponent::ReadSave(const FIoAPlayerSave& Saved)
{
	auto Load = [](const FSoftObjectPath& Path) { return Path.IsValid() ? Path.TryLoad() : nullptr; };

	Items.Reset();
	for (const FIoASavedStack& Stack : Saved.Items)
	{
		if (UIoAItemData* Item = Cast<UIoAItemData>(Load(Stack.Item)))
		{
			Items.Add({Item, Stack.Count, Stack.Wear});
		}
	}
	for (int32 Index = 0; Index < Equipped.Num(); ++Index)
	{
		Equipped[Index] = Saved.Equipped.IsValidIndex(Index) ? Cast<UIoAItemData>(Load(Saved.Equipped[Index])) : nullptr;
		EquippedWear[Index] = Equipped[Index] && Saved.EquippedWear.IsValidIndex(Index) ? Saved.EquippedWear[Index] : 0.f;
	}
	for (int32 Index = 0; Index < Hotbar.Num(); ++Index)
	{
		Hotbar[Index] = Saved.Hotbar.IsValidIndex(Index) ? Cast<UIoAItemData>(Load(Saved.Hotbar[Index])) : nullptr;
	}
	KnowledgePoints = Saved.KnowledgePoints;
	for (const FSoftObjectPath& Path : Saved.UnlockedRecipes)
	{
		if (UIoARecipeData* Recipe = Cast<UIoARecipeData>(Load(Path)))
		{
			UnlockedRecipes.AddUnique(Recipe);
		}
	}
	for (int32 Tier : Saved.UnlockedTiers)
	{
		UnlockedTiers.AddUnique(Tier);
	}

	if (UIoABodyData* Body = Cast<UIoABodyData>(Load(Saved.Body)))
	{
		BodyType = Body;
		ApplyBody();
	}

	OnRep_Items();
	OnRep_Equipped();
	OnRep_Hotbar();
	OnRep_Progress();
}

bool UIoAInventoryComponent::IsHelmCloser(const AActor* Than) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const AIoABoat* Boat = Pawn && Than ? AIoABuiltBoat::Of(Than) : nullptr;
	if (!Boat || Boat->GetPilot() || !Boat->IsHelmNear(Pawn->GetActorLocation()))
	{
		return false;
	}
	const FVector Helm = Boat->GetActorTransform().TransformPosition(Boat->PilotSpot);
	return FVector::Dist2D(Helm, Pawn->GetActorLocation()) < FVector::Dist2D(Than->GetActorLocation(), Pawn->GetActorLocation());
}

AIoACraftingStation* UIoAInventoryComponent::StationInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoACraftingStation* Best = nullptr;
	float BestDistance = InteractRange + 150.f;
	for (TActorIterator<AIoACraftingStation> It(GetWorld()); It; ++It)
	{
		const FVector ToStation = It->GetActorLocation() - Here;
		const float Distance = ToStation.Size2D();
		// Close enough, and roughly in front (or so close that facing does not matter).
		if (Distance < BestDistance && (Distance < 120.f || FVector::DotProduct(Facing, ToStation.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return IsHelmCloser(Best) ? nullptr : Best;
}

void UIoAInventoryComponent::OpenStation(AIoACraftingStation* Station)
{
	if (!Station || !CraftingScreen)
	{
		return;
	}
	if (Station->UnlocksTier > 0 && !IsTierUnlocked(Station->UnlocksTier))
	{
		Server_UseStation(Station);
	}
	CraftingScreen->SetStation(Station);
	if (!CraftingScreen->IsOpen())
	{
		ToggleScreen(CraftingScreen);
	}
}

void UIoAInventoryComponent::Server_UseStation_Implementation(AIoACraftingStation* Station)
{
	if (Station && Station->UnlocksTier > 0 && FVector::Dist(Station->GetActorLocation(), GetOwner()->GetActorLocation()) <= InteractRange + 300.f)
	{
		UnlockTier(Station->UnlocksTier);
	}
}

AIoAChest* UIoAInventoryComponent::ChestInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoAChest* Best = nullptr;
	float BestDistance = InteractRange + 50.f;
	for (TActorIterator<AIoAChest> It(GetWorld()); It; ++It)
	{
		// Boats are chests too, but only some have a hold, opened from its own spot on deck.
		if (It->GetCapacity() <= 0)
		{
			continue;
		}
		const FVector ToChest = It->GetOpenLocation() - Here;
		const float Distance = ToChest.Size2D();
		const float Reach = It->GetOpenReach();
		if (It->IsPlayerBuilt() && Distance < BestDistance && (Reach <= 0.f || Distance < Reach)
			&& (Distance < 120.f || FVector::DotProduct(Facing, ToChest.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return IsHelmCloser(Best) ? nullptr : Best;
}

void UIoAInventoryComponent::OpenChest(AIoAChest* Chest)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Chest || !PC || !ChestScreenClass)
	{
		return;
	}
	if (!ChestScreen)
	{
		ChestScreen = CreateWidget<UIoAChestWidget>(PC, ChestScreenClass);
		ChestScreen->Init(this);
		ChestScreen->AddToViewport(20);
	}
	ChestScreen->SetChest(Chest);
	if (!ChestScreen->IsOpen())
	{
		ToggleScreen(ChestScreen);
	}
}

void UIoAInventoryComponent::RequestChestMove(AIoAChest* Chest, UIoAItemData* Item, int32 Count, bool bFromChest, int32 Index)
{
	Server_ChestMove(Chest, Item, Count, bFromChest, Index);
}

void UIoAInventoryComponent::Server_ChestMove_Implementation(AIoAChest* Chest, UIoAItemData* Item, int32 Count, bool bFromChest, int32 Index)
{
	if (!Chest || !Item || Count <= 0 || FVector::Dist2D(Chest->GetOpenLocation(), GetOwner()->GetActorLocation()) > InteractRange + 300.f)
	{
		return;
	}
	// Things that wear move one stack at a time, each with its own wear.
	const TArray<FIoAItemStack>& From = bFromChest ? Chest->GetItems() : Items;
	if (!From.IsValidIndex(Index) || From[Index].Item != Item)
	{
		Index = From.IndexOfByPredicate([Item](const FIoAItemStack& Stack) { return Stack.Item == Item; });
	}
	if (!From.IsValidIndex(Index))
	{
		return;
	}
	const float Wear = From[Index].Wear;
	if (Item->WearsOut())
	{
		Count = FMath::Min(Count, From[Index].Count);
	}
	if (bFromChest)
	{
		int32 InChest = 0;
		for (const FIoAItemStack& Stack : Chest->GetItems())
		{
			InChest += Stack.Item == Item ? Stack.Count : 0;
		}
		const int32 Available = FMath::Min(Count, InChest);
		const int32 Added = AddItem(Item, Available, Wear);
		Chest->RemoveItem(Item, Added, Index);
	}
	else
	{
		const int32 Owned = FMath::Min(Count, CountItem(Item));
		// (What is in the hand or on the body is not in the bag, so it is never touched here.)
		const int32 Stored = Chest->AddItem(Item, Owned, Wear);
		RemoveItem(Item, Stored, Index);
	}
}

AIoABed* UIoAInventoryComponent::BedInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoABed* Best = nullptr;
	float BestDistance = InteractRange + 50.f;
	for (TActorIterator<AIoABed> It(GetWorld()); It; ++It)
	{
		const FVector ToBed = It->GetActorLocation() - Here;
		const float Distance = ToBed.Size2D();
		if (It->IsPlayerBuilt() && Distance < BestDistance && (Distance < 140.f || FVector::DotProduct(Facing, ToBed.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

AIoARainCollector* UIoAInventoryComponent::CollectorInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoARainCollector* Best = nullptr;
	float BestDistance = InteractRange + 50.f;
	for (TActorIterator<AIoARainCollector> It(GetWorld()); It; ++It)
	{
		const FVector ToIt = It->GetActorLocation() - Here;
		const float Distance = ToIt.Size2D();
		if (It->IsPlayerBuilt() && Distance < BestDistance && (Distance < 140.f || FVector::DotProduct(Facing, ToIt.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

AIoABoatAnchor* UIoAInventoryComponent::AnchorInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || PilotedBoat())
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoABoatAnchor* Best = nullptr;
	float BestDistance = 200.f;
	for (TActorIterator<AIoABoatAnchor> It(GetWorld()); It; ++It)
	{
		const FVector ToIt = It->GetActorLocation() - Here;
		const float Distance = ToIt.Size2D();
		// From the deck, not from the water under it.
		if (AIoABuiltBoat::Of(*It) && FMath::Abs(ToIt.Z) < 160.f && Distance < BestDistance && (Distance < 90.f || FVector::DotProduct(Facing, ToIt.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	if (!Best || IsHelmCloser(Best))
	{
		return nullptr;
	}
	// A crate or bench beside it wins when it is nearer.
	const AIoACraftingStation* Station = StationInReach();
	const AIoAChest* Chest = ChestInReach();
	const bool bOther = (Station && FVector::Dist2D(Station->GetActorLocation(), Here) < BestDistance)
		|| (Chest && FVector::Dist2D(Chest->GetOpenLocation(), Here) < BestDistance);
	return bOther ? nullptr : Best;
}

void UIoAInventoryComponent::Server_UseAnchor_Implementation(AIoABoatAnchor* Anchor)
{
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	if (!Anchor || (Vitals && Vitals->IsDead()) || FVector::Dist(Anchor->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 300.f)
	{
		return;
	}
	if (!Anchor->IsDown() && !Anchor->IsClear())
	{
		Client_Notice(FText::FromString(TEXT("A âncora precisa ficar na beira do barco, virada para o mar")));
		return;
	}
	Anchor->SetDown(!Anchor->IsDown());
	Client_Notice(FText::FromString(Anchor->IsDown() ? TEXT("Âncora solta: o barco fica preso aqui") : TEXT("Âncora recolhida")));
}

int32 UIoAInventoryComponent::CountFillable() const
{
	int32 Count = 0;
	for (const FIoAItemStack& Stack : Items)
	{
		if (Stack.Item && Stack.Item->FillsInto)
		{
			Count += Stack.Count;
		}
	}
	return Count;
}

void UIoAInventoryComponent::Server_FillFromCollector_Implementation(AIoARainCollector* Collector)
{
	if (!Collector || FVector::Dist2D(Collector->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 300.f)
	{
		return;
	}
	if (CountFillable() == 0)
	{
		Client_Notice(FText::FromString(TEXT("Você não tem cuias vazias")));
		return;
	}
	if (Collector->GetWater() == 0)
	{
		Client_Notice(FText::FromString(TEXT("O coletor está vazio: espere a chuva")));
		return;
	}
	// Fill stack by stack (a copy: filling changes the bag).
	int32 Filled = 0;
	const TArray<FIoAItemStack> Bag = Items;
	for (const FIoAItemStack& Stack : Bag)
	{
		if (!Stack.Item || !Stack.Item->FillsInto)
		{
			continue;
		}
		const int32 Given = Collector->TakeWater(Stack.Count);
		if (Given > 0)
		{
			RemoveItem(Stack.Item, Given);
			AddItem(Stack.Item->FillsInto, Given);
			Filled += Given;
		}
		if (Collector->GetWater() == 0)
		{
			break;
		}
	}
	Client_Notice(FText::Format(FText::FromString(TEXT("Você encheu {0} {1}")), Filled, FText::FromString(Filled == 1 ? TEXT("cuia") : TEXT("cuias"))));
}

bool UIoAInventoryComponent::CanUseTannery(const AIoATannery* Tannery) const
{
	return Tannery && Tannery->GetFree() > 0 && Tannery->BatchesFrom(CountItem(Tannery->RawHide), Tannery->Fuel ? CountItem(Tannery->Fuel) : 0) > 0;
}

void UIoAInventoryComponent::RequestTannerHides(AIoATannery* Tannery, int32 Count)
{
	Server_UseTannery(Tannery, Count);
}

void UIoAInventoryComponent::Server_UseTannery_Implementation(AIoATannery* Tannery, int32 Count)
{
	if (!Tannery || !Tannery->RawHide || Count <= 0 || !IsStationInReach(Tannery))
	{
		return;
	}
	const int32 Put = Tannery->AddHides(FMath::Min(Count, Tannery->BatchesFrom(CountItem(Tannery->RawHide), Tannery->Fuel ? CountItem(Tannery->Fuel) : 0)));
	if (Put > 0)
	{
		RemoveItem(Tannery->RawHide, Put * Tannery->RawPerBatch);
		if (Tannery->Fuel && Tannery->FuelPerBatch > 0)
		{
			RemoveItem(Tannery->Fuel, Put * Tannery->FuelPerBatch);
		}
		const int32 Minutes = FMath::CeilToInt(Tannery->CureSeconds / 60.f);
		Client_Notice(FText::FromString(FString::Printf(TEXT("%s %s %s: %s em %d min"), *Tannery->Counted(Put), *Tannery->Doing.ToLower(), *Tannery->Where, *Tannery->ReadyIn, Minutes)));
	}
	else if (CountItem(Tannery->RawHide) > 0)
	{
		Client_Notice(FText::FromString(*(Tannery->GetFree() > 0 ? FString::Printf(TEXT("Cada %s precisa de %d %s e %d %s"), *Tannery->One, Tannery->RawPerBatch,
			*Tannery->RawHide->DisplayName.ToString(), Tannery->FuelPerBatch, Tannery->Fuel ? *Tannery->Fuel->DisplayName.ToString() : TEXT(""))
			: FString::Printf(TEXT("Não cabem mais %s %s"), *Tannery->Many, *Tannery->Where))));
	}
}

void UIoAInventoryComponent::RequestDrink(UIoAItemData* Item)
{
	Server_Drink(Item);
}

void UIoAInventoryComponent::Server_Drink_Implementation(UIoAItemData* Item)
{
	UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	// A drink in the hand (picked on the hotbar) counts too: the bag refills the hand while it has more.
	const bool bHeld = Item && GetEquipped(EIoAEquipSlot::Hand) == Item;
	if (!Item || !Item->IsConsumable() || !Vitals || Vitals->IsDead() || (CountItem(Item) <= 0 && !bHeld))
	{
		return;
	}
	// Refused only when it would do nothing at all: a coconut still feeds someone who is not thirsty.
	const bool bThirsty = Item->IsDrink() && Vitals->GetThirst() < Vitals->MaxThirst - 0.5f;
	const bool bHungry = Item->IsFood() && Vitals->GetHunger() < Vitals->MaxHunger - 0.5f;
	if (!bThirsty && !bHungry)
	{
		Client_Notice(FText::FromString(Item->IsFood() ? TEXT("Você não está com fome") : TEXT("Você não está com sede")));
		return;
	}
	if (CountItem(Item) > 0)
	{
		RemoveItem(Item, 1);
	}
	else
	{
		Equipped[static_cast<int32>(EIoAEquipSlot::Hand)] = nullptr;
		OnRep_Equipped();
	}
	Vitals->Drink(Item->ThirstRestore);
	Vitals->Eat(Item->HungerRestore);
	if (Item->DrinkLeaves)
	{
		AddItem(Item->DrinkLeaves, 1);
	}
}

AIoAAnimal* UIoAInventoryComponent::AnimalInReach(bool bDead, float Reach) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoAAnimal* Best = nullptr;
	float BestDistance = Reach;
	for (TActorIterator<AIoAAnimal> It(GetWorld()); It; ++It)
	{
		// Measured to the body's edge, so a long animal can be reached from its side.
		const FVector ToAnimal = It->GetActorLocation() - Here;
		const float Distance = ToAnimal.Size2D() - It->GetSimpleCollisionRadius();
		if (It->IsDead() == bDead && Distance < BestDistance && (Distance < 60.f || FVector::DotProduct(Facing, ToAnimal.GetSafeNormal2D()) > 0.4f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UIoAInventoryComponent::Server_Skin_Implementation(AIoAAnimal* Animal)
{
	if (!Animal || !Animal->IsDead() || FVector::Dist2D(Animal->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 300.f)
	{
		return;
	}
	const FText Name = Animal->GetDisplayName();
	const FText Done = Animal->ButcheredWord;
	// Whole arrows still in the carcass come back with the skinning.
	TArray<AActor*> Attached;
	Animal->GetAttachedActors(Attached);
	TArray<AIoAArrow*> Arrows;
	for (AActor* Actor : Attached)
	{
		if (AIoAArrow* Arrow = Cast<AIoAArrow>(Actor))
		{
			Arrows.Add(Arrow);
		}
	}
	// Said first: a full bag has its own notice, which must be the one that stays.
	Client_Notice(FText::Format(FText::FromString(TEXT("{0} {1}")), Name, Done));
	if (Animal->Skin(this))
	{
		AddKnowledge(PointsPerHarvest);
		for (AIoAArrow* Arrow : Arrows)
		{
			AddItemOrDrop(Arrow->GetAmmo(), 1);
			Arrow->Destroy();
		}
	}
}

void UIoAInventoryComponent::Server_UseBed_Implementation(AIoABed* Bed)
{
	UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	if (!Bed || !Vitals || Vitals->IsDead() || FVector::Dist2D(Bed->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 300.f)
	{
		return;
	}
	// Sleeping here: this bed is where the player wakes up after dying, and the world is saved.
	Vitals->SetBed(Bed->GetActorLocation());
	if (UIoASaveSubsystem* Saves = GetWorld()->GetSubsystem<UIoASaveSubsystem>())
	{
		Saves->SaveNow();
	}
	Client_Notice(FText::Format(FText::FromString(TEXT("{0}: você vai renascer aqui. Jogo salvo.")), Bed->GetDisplayName()));
}

AIoABoat* UIoAInventoryComponent::BoatInReach() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || PilotedBoat())
	{
		return nullptr;
	}
	const FVector Here = Pawn->GetActorLocation();
	const FVector Facing = Pawn->GetControlRotation().Vector().GetSafeNormal2D();
	AIoABoat* Best = nullptr;
	float BestDistance = InteractRange;
	for (TActorIterator<AIoABoat> It(GetWorld()); It; ++It)
	{
		// Measured to the hull's edge, so a long boat can be boarded from its side or from the deck.
		const FVector ToBoat = It->GetActorLocation() - Here;
		const float Distance = It->DistanceTo(Here);
		// On a big deck the helm is taken from beside it, not from the bow.
		if (Distance <= 0.f && !It->IsHelmNear(Here) && !It->NeedsToClimb(Cast<ACharacter>(Pawn)))
		{
			continue;
		}
		if (It->IsUsable() && !It->IsSinking() && (!It->GetPilot() || It->NeedsToClimb(Cast<ACharacter>(Pawn))) && Distance < BestDistance && (Distance < 120.f || FVector::DotProduct(Facing, ToBoat.GetSafeNormal2D()) > 0.35f))
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

AIoABoat* UIoAInventoryComponent::PilotedBoat() const
{
	AIoABoat* Boat = Cast<AIoABoat>(GetOwner() ? GetOwner()->GetAttachParentActor() : nullptr);
	return Boat && Boat->GetPilot() == GetOwner() ? Boat : nullptr;
}

void UIoAInventoryComponent::Server_Board_Implementation(AIoABoat* Boat)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	if (!Boat || !Character || (Vitals && Vitals->IsDead()) || PilotedBoat()
		|| FVector::Dist2D(Boat->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + Boat->HalfSize.X + 200.f)
	{
		return;
	}
	// From the water or a pier onto a high deck first; the helm is taken from there.
	if (Boat->NeedsToClimb(Character))
	{
		Boat->ClimbAboard(Character);
		return;
	}
	if (!Boat->Board(Character))
	{
		Client_Notice(FText::FromString(TEXT("Alguém já está remando")));
	}
}

UIoARecipeData* UIoAInventoryComponent::BoatUpgradeFor(const AIoABoat* Boat) const
{
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	return Boat && Tool && Tool->bIsBuildTool ? Boat->GetUpgradeRecipe() : nullptr;
}

AIoABoat* UIoAInventoryComponent::BoatToRepair() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UIoAItemData* Tool = GetEquipped(EIoAEquipSlot::Hand);
	if (!Character || !Tool || !Tool->bIsBuildTool || PilotedBoat())
	{
		return nullptr;
	}
	AIoABoat* Best = nullptr;
	float BestDistance = 180.f;
	for (TActorIterator<AIoABoat> It(GetWorld()); It; ++It)
	{
		// From its deck, or beside it: on the beach, on a pier or swimming.
		const float Distance = It->IsAboard(Character) ? -1.f : It->DistanceTo(Character->GetActorLocation());
		if (It->GetHullDamage() > 0.f && !It->IsSinking() && Distance < BestDistance
			&& FMath::Abs(It->GetActorLocation().Z - Character->GetActorLocation().Z) < 700.f)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

UIoAItemData* UIoAInventoryComponent::RepairMaterialFor(const AIoABoat* Boat) const
{
	const UIoABoatData* Data = Boat ? Boat->GetBoatData() : nullptr;
	if (!Data)
	{
		return nullptr;
	}
	float Share = 0.f;
	int32 Cost = 1;
	Boat->GetRepairStep(Share, Cost);
	for (UIoAItemData* Item : Data->RepairMaterials)
	{
		if (Item && CountItem(Item) >= Cost)
		{
			return Item;
		}
	}
	return nullptr;
}

void UIoAInventoryComponent::RepairBoat(AIoABoat* Boat)
{
	UIoAItemData* Material = Boat && Boat == BoatToRepair() ? RepairMaterialFor(Boat) : nullptr;
	if (!Material)
	{
		return;
	}
	float Share = 0.f;
	int32 Cost = 1;
	Boat->GetRepairStep(Share, Cost);
	if (!RemoveItem(Material, Cost))
	{
		return;
	}
	Boat->DamageHull(-Share);
	Boat->Multicast_HullSound(GetOwner()->GetActorLocation(), false);
	WearEquipped(EIoAEquipSlot::Hand, 1.f);
	if (Boat->GetHullDamage() <= 0.f)
	{
		Client_Notice(FText::FromString(TEXT("Casco consertado")));
	}
}

bool UIoAInventoryComponent::HasIngredients(const UIoARecipeData* Recipe) const
{
	if (!Recipe)
	{
		return false;
	}
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		if (CountItem(Ingredient.Item) < Ingredient.Count)
		{
			return false;
		}
	}
	return true;
}

void UIoAInventoryComponent::Server_UpgradeBoat_Implementation(AIoABoat* Boat)
{
	UIoARecipeData* Upgrade = BoatUpgradeFor(Boat);
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	if (!Upgrade || (Vitals && Vitals->IsDead()) || PilotedBoat()
		|| FVector::Dist2D(Boat->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + Boat->HalfSize.X + 200.f)
	{
		return;
	}
	if (!IsRecipeUnlocked(Upgrade))
	{
		Client_Notice(FText::FromString(TEXT("Desbloqueie a melhoria na árvore de tecnologia")));
		return;
	}
	if (!HasIngredients(Upgrade))
	{
		Client_Notice(FText::FromString(TEXT("Faltam materiais para melhorar")));
		return;
	}
	if (Boat->GetPilot())
	{
		Client_Notice(FText::FromString(TEXT("Alguém está remando")));
		return;
	}
	for (const FIoAItemStack& Ingredient : Upgrade->Ingredients)
	{
		RemoveItem(Ingredient.Item, Ingredient.Count);
	}
	Boat->ApplyUpgrade(Upgrade);
	PlayToolSwing();
}

void UIoAInventoryComponent::Server_LeaveBoat_Implementation()
{
	if (AIoABoat* Boat = PilotedBoat())
	{
		Boat->Leave();
	}
}

void UIoAInventoryComponent::Server_BoatState_Implementation(AIoABoat* Boat, FIoABoatState State)
{
	if (Boat && Boat->GetPilot() == GetOwner())
	{
		Boat->ReceiveState(State);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Fishing: a click casts, a click on the bite lands the fish (see AIoAFishingFloat).

bool UIoAInventoryComponent::FindFishingSpot(FVector& OutSpot, float& OutDepth) const
{
	const UIoAItemData* Rod = GetEquipped(EIoAEquipSlot::Hand);
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	float Sea = 0.f;
	if (!Rod || !Rod->bIsFishingRod || !PC || !PC->PlayerCameraManager || PilotedBoat() || Character->GetCharacterMovement()->IsSwimming()
		|| !AIoABoat::WaterSurfaceAt(GetWorld(), Character->GetActorLocation(), false, Sea))
	{
		return false;
	}
	// Where the view meets the sea; looking level or up casts as far as it goes.
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FVector View = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const FVector Far = Character->GetActorLocation() + View.GetSafeNormal2D() * Rod->CastRange;
	const FVector Aim = View.Z < -0.02f && Eye.Z > Sea ? Eye + View * ((Sea - Eye.Z) / View.Z) : Far;
	return AIoAFishingFloat::FindSpot(Character, Rod, Aim, OutSpot, OutDepth);
}

bool UIoAInventoryComponent::CanCastLine() const
{
	FVector Spot;
	float Depth = 0.f;
	return FindFishingSpot(Spot, Depth);
}

void UIoAInventoryComponent::UseFishingRod()
{
	if (IsAnyScreenOpen())
	{
		return;
	}
	if (IsValid(FishingFloat))
	{
		if (!FishingFloat->IsReeling() && !FishingFloat->IsFlying())
		{
			Server_ReelLine();
		}
		return;
	}
	FVector Spot;
	float Depth = 0.f;
	if (!FindFishingSpot(Spot, Depth))
	{
		OnNotice.Broadcast(FText::FromString(TEXT("Mire no mar para lançar a linha")));
		return;
	}
	Server_CastLine(Spot);
}

void UIoAInventoryComponent::Server_CastLine_Implementation(FVector_NetQuantize Aim)
{
	UIoAItemData* Rod = GetEquipped(EIoAEquipSlot::Hand);
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	FVector Spot;
	float Depth = 0.f;
	if (IsValid(FishingFloat) || !Rod || !Rod->bIsFishingRod || !Character || (Vitals && Vitals->IsDead()) || PilotedBoat()
		|| Character->GetCharacterMovement()->IsSwimming() || !AIoAFishingFloat::FindSpot(Character, Rod, Aim, Spot, Depth))
	{
		return;
	}
	Character->SetActorRotation(FRotator(0.f, (Spot - Character->GetActorLocation()).Rotation().Yaw, 0.f));
	FishingFloat = AIoAFishingFloat::CastLine(Character, Rod, Spot, Depth);
	if (Rod->UseMontage)
	{
		Multicast_PlayHarvest(Rod->UseMontage);
	}
}

void UIoAInventoryComponent::Server_ReelLine_Implementation()
{
	if (IsValid(FishingFloat))
	{
		FishingFloat->Reel();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Bow: hold the click to draw, let go to shoot.

float UIoAInventoryComponent::GetDrawFraction() const
{
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	if (!bDrawingBow || !Bow || !Bow->IsRangedWeapon())
	{
		return 0.f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - DrawStartTime) / FMath::Max(Bow->DrawTime, 0.05f), 0.f, 1.f);
}

void UIoAInventoryComponent::StartDraw()
{
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	if (bDrawingBow || !Bow || !Bow->IsRangedWeapon() || IsAnyScreenOpen() || PilotedBoat())
	{
		return;
	}
	if (CountItem(Bow->AmmoItem) <= 0)
	{
		OnNotice.Broadcast(FText::Format(FText::FromString(TEXT("Sem {0}")), (Bow->AmmoItem ? Bow->AmmoItem->DisplayName : FText::GetEmpty())));
		return;
	}
	// The owner does not wait for the server to show its own draw.
	bDrawingBow = true;
	DrawStartTime = GetWorld()->GetTimeSeconds();
	ApplyDrawState();
	if (!GetOwner()->HasAuthority())
	{
		Server_StartDraw();
	}
	else
	{
		Server_StartDraw_Implementation();
	}
}

void UIoAInventoryComponent::ReleaseDraw()
{
	if (!bDrawingBow)
	{
		return;
	}
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	const bool bShoot = Bow && Bow->IsRangedWeapon() && GetDrawFraction() >= Bow->MinDrawFraction;

	// The point under the crosshair: what the camera looks at, past the player.
	FVector Target = GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 5000.f;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr; PC && PC->PlayerCameraManager)
	{
		const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
		const FVector End = Start + PC->PlayerCameraManager->GetCameraRotation().Vector() * 15000.f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABowAim), false, GetOwner());
		FHitResult Hit;
		Target = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.ImpactPoint : End;
		// Something right in front of the camera (the player's own shoulder area): aim through it.
		if (FVector::Dist(Start, Target) < 250.f)
		{
			Target = End;
		}
	}
	if (!GetOwner()->HasAuthority())
	{
		bDrawingBow = false;
		ApplyDrawState();
		Server_ReleaseDraw(Target, bShoot);
	}
	else
	{
		// The host is its own server: that call ends the draw.
		Server_ReleaseDraw_Implementation(Target, bShoot);
	}
}

void UIoAInventoryComponent::Server_StartDraw_Implementation()
{
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	if (!Bow || !Bow->IsRangedWeapon() || CountItem(Bow->AmmoItem) <= 0 || PilotedBoat())
	{
		bDrawingBow = false;
		ApplyDrawState();
		return;
	}
	bDrawingBow = true;
	DrawStartTime = GetWorld()->GetTimeSeconds();
	ApplyDrawState();
	if (Bow->DrawMontage)
	{
		Multicast_PlayHarvest(Bow->DrawMontage);
	}
}

void UIoAInventoryComponent::Server_ReleaseDraw_Implementation(FVector_NetQuantize Target, bool bShoot)
{
	UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	// The server's own clock decides how far the string came back (a little slack for the trip over the network).
	const float Held = GetWorld()->GetTimeSeconds() - DrawStartTime + 0.1f;
	const float Draw = Bow && Bow->IsRangedWeapon() ? FMath::Clamp(Held / FMath::Max(Bow->DrawTime, 0.05f), 0.f, 1.f) : 0.f;
	const bool bWasDrawing = bDrawingBow;
	bDrawingBow = false;
	ApplyDrawState();
	if (!bShoot || !bWasDrawing || !Bow || !Bow->IsRangedWeapon() || Draw < Bow->MinDrawFraction)
	{
		return;
	}
	UIoAItemData* Ammo = Bow->AmmoItem;
	if (!RemoveItem(Ammo, 1))
	{
		Client_Notice(FText::Format(FText::FromString(TEXT("Sem {0}")), (Ammo ? Ammo->DisplayName : FText::GetEmpty())));
		return;
	}

	// Leaves the bow, in front of the chest; aims a little high so it drops onto the crosshair.
	const AActor* Owner = GetOwner();
	const FVector Origin = Owner->GetActorLocation() + FVector(0.f, 0.f, 50.f) + Owner->GetActorForwardVector() * 45.f;
	const float Speed = Bow->ShotSpeed * FMath::Lerp(0.55f, 1.f, Draw);
	const float Distance = FVector::Dist(Origin, Target);
	const float Flight = Distance / Speed;
	const float Gravity = -GetWorld()->GetGravityZ();
	const FVector Aim = Target + FVector(0.f, 0.f, FMath::Min(0.5f * Gravity * Flight * Flight, Distance * 0.5f));
	const FVector Velocity = (Aim - Origin).GetSafeNormal() * Speed;

	FActorSpawnParameters Params;
	Params.Owner = GetOwner();
	Params.Instigator = Cast<APawn>(GetOwner());
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AIoAArrow* Arrow = GetWorld()->SpawnActor<AIoAArrow>(AIoAArrow::StaticClass(), Origin, Velocity.Rotation(), Params))
	{
		Arrow->Launch(Ammo, Velocity, Bow->RangedDamage * FMath::Lerp(0.4f, 1.f, Draw));
	}
	if (Bow->ShootMontage)
	{
		Multicast_PlayHarvest(Bow->ShootMontage);
	}
	WearEquipped(EIoAEquipSlot::Hand, 1.f);
}

void UIoAInventoryComponent::OnRep_DrawingBow()
{
	DrawStartTime = GetWorld()->GetTimeSeconds();
	ApplyDrawState();
}

void UIoAInventoryComponent::ApplyDrawState()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		return;
	}
	if (!bCameraDefaultsKnown)
	{
		bCameraDefaultsKnown = true;
		// From the class: right now the player may be sprinting or guarding.
		const UCharacterMovementComponent* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>()->GetCharacterMovement();
		DefaultWalkSpeed = Defaults->MaxWalkSpeed;
		bDefaultOrientToMovement = Defaults->bOrientRotationToMovement;
		if (const USpringArmComponent* Arm = Character->FindComponentByClass<USpringArmComponent>())
		{
			DefaultArmLength = Arm->TargetArmLength;
			DefaultSocketOffset = Arm->SocketOffset;
		}
		if (const UCameraComponent* Camera = Character->FindComponentByClass<UCameraComponent>())
		{
			DefaultFieldOfView = Camera->FieldOfView;
		}
	}
	// Drawing: faces where the camera looks and walks slowly.
	Character->bUseControllerRotationYaw = bDrawingBow;
	Movement->bOrientRotationToMovement = bDrawingBow ? false : bDefaultOrientToMovement;
	Movement->MaxWalkSpeed = bDrawingBow ? DefaultWalkSpeed * AimWalkScale : DefaultWalkSpeed;
	SetComponentTickEnabled(true);

	// The aim is held in a loop, so every machine ends it itself when the string is let go (shot or not).
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	if (bDrawingBow)
	{
		HeldDraw = Bow ? Bow->DrawMontage.Get() : nullptr;
	}
	else if (HeldDraw.IsValid())
	{
		Character->StopAnimMontage(HeldDraw.Get());
		HeldDraw.Reset();
	}

	// The bow turns upright and points ahead in the aiming hand, and hangs again after the shot.
	if (Bow && Bow->IsRangedWeapon() && Bow->bUseHoldWhenUsing)
	{
		FTimerManager& Timers = GetWorld()->GetTimerManager();
		Timers.ClearTimer(GripTimer);
		if (bDrawingBow)
		{
			ApplyGrip(Bow, true);
		}
		else
		{
			Timers.SetTimer(GripTimer, FTimerDelegate::CreateWeakLambda(this, [this]
			{
				const UIoAItemData* Held = GetEquipped(EIoAEquipSlot::Hand);
				if (!bDrawingBow && Held)
				{
					ApplyGrip(Held, false);
				}
			}), 0.6f, false);
		}
	}
	// An arrow on the string, for everyone to see.
	UStaticMesh* ArrowLook = Bow && Bow->AmmoItem ? Bow->AmmoItem->ProjectileMesh.Get() : nullptr;
	if (bDrawingBow && ArrowLook && !NockedArrow)
	{
		NockedArrow = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("NockedArrow"));
		NockedArrow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NockedArrow->SetupAttachment(GetOwner()->GetRootComponent());
		NockedArrow->RegisterComponent();
	}
	if (NockedArrow)
	{
		NockedArrow->SetStaticMesh(ArrowLook);
		NockedArrow->SetVisibility(false);
	}
	if (!bDrawingBow)
	{
		UpdateBowString(false, FVector::ZeroVector);
	}
}

void UIoAInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// The bow was put away (or the player boarded) mid-draw.
	if (bDrawingBow && GetOwner()->HasAuthority())
	{
		const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
		if (!Bow || !Bow->IsRangedWeapon() || PilotedBoat())
		{
			bDrawingBow = false;
			ApplyDrawState();
		}
	}

	UpdateNockedArrow();
	FollowLeftHand(DeltaTime);

	// The owner's camera eases in over the shoulder and back out.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && Pawn->IsLocallyControlled() && bCameraDefaultsKnown && (bDrawingBow || AimBlend > 0.f))
	{
		AimBlend = FMath::FInterpConstantTo(AimBlend, bDrawingBow ? 1.f : 0.f, DeltaTime, 5.f);
		const float Ease = FMath::SmoothStep(0.f, 1.f, AimBlend);
		if (USpringArmComponent* Arm = Pawn->FindComponentByClass<USpringArmComponent>())
		{
			Arm->TargetArmLength = FMath::Lerp(DefaultArmLength, AimArmLength, Ease);
			Arm->SocketOffset = FMath::Lerp(DefaultSocketOffset, AimSocketOffset, Ease);
		}
		if (UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
		{
			Camera->SetFieldOfView(FMath::Lerp(DefaultFieldOfView, AimFieldOfView, Ease));
		}
		if (!bDrawingBow && AimBlend <= 0.f)
		{
			SetComponentTickEnabled(bFollowLeftHand);
		}
	}
	else if (!bDrawingBow)
	{
		SetComponentTickEnabled(bFollowLeftHand);
	}
}

AIoAArrow* UIoAInventoryComponent::ArrowInReach() const
{
	const FVector Here = GetOwner()->GetActorLocation();
	AIoAArrow* Best = nullptr;
	float BestDist = InteractRange;
	for (TActorIterator<AIoAArrow> It(GetWorld()); It; ++It)
	{
		if (!It->CanPickUp())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), Here);
		if (Dist < BestDist)
		{
			Best = *It;
			BestDist = Dist;
		}
	}
	return Best;
}

void UIoAInventoryComponent::Server_PickUpArrow_Implementation(AIoAArrow* Arrow)
{
	if (!Arrow || !Arrow->CanPickUp() || FVector::Dist(Arrow->GetActorLocation(), GetOwner()->GetActorLocation()) > InteractRange + 150.f)
	{
		return;
	}
	UIoAItemData* Ammo = Arrow->GetAmmo();
	if (AddItem(Ammo, 1) > 0)
	{
		Client_ItemGained(Ammo, 1);
		Arrow->Destroy();
	}
	else
	{
		Client_Notice(FText::FromString(TEXT("Mochila cheia")));
	}
}

void UIoAInventoryComponent::UpdateNockedArrow()
{
	if (!NockedArrow)
	{
		return;
	}
	USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	// Shown once the string hand has come back to the bow (the first part of the draw reaches for the arrow).
	const bool bShow = bDrawingBow && Body && GetDrawFraction() >= 0.55f && Body->DoesSocketExist(TEXT("middle_01_r"));
	NockedArrow->SetVisibility(bShow);
	if (!bShow)
	{
		UpdateBowString(false, FVector::ZeroVector);
		return;
	}
	auto Fist = [Body](const TCHAR* A, const TCHAR* B)
	{
		return (Body->GetSocketLocation(A) + Body->GetSocketLocation(B)) * 0.5f;
	};
	// The nock sits on the string between the index and middle fingers; the shaft rests on top of the bow fist, on
	// the index knuckle (the fist's top is from the little finger toward the index), not through the hand.
	FVector StringHand = Fist(TEXT("index_02_r"), TEXT("middle_02_r"));
	const FVector Index = Body->GetSocketLocation(TEXT("index_01_l"));
	const FVector FistUp = (Index - Body->GetSocketLocation(TEXT("pinky_01_l"))).GetSafeNormal();
	const FVector BowHand = Index + FistUp * ArrowRestHeight;
	if (BodyType && BodyType->NockAwayFromChest > 0.f)
	{
		const FVector Draw = (BowHand - StringHand).GetSafeNormal();
		const FVector FromChest = StringHand - Body->GetSocketLocation(TEXT("spine_05"));
		StringHand += FVector::VectorPlaneProject(FromChest, Draw).GetSafeNormal() * BodyType->NockAwayFromChest;
	}
	UpdateBowString(true, StringHand);
	const FVector Along = (BowHand - StringHand).GetSafeNormal();
	// The mesh's origin is the head: it sits ahead of the bow by what the shaft is longer than the draw.
	const float Length = NockedArrow->GetStaticMesh() ? NockedArrow->GetStaticMesh()->GetBoundingBox().GetSize().X : 75.f;
	NockedArrow->SetWorldLocationAndRotation(StringHand + Along * (Length - 3.f), Along.Rotation());
}

void UIoAInventoryComponent::UpdateBowString(bool bPulled, const FVector& Hand)
{
	const UIoAItemData* Bow = GetEquipped(EIoAEquipSlot::Hand);
	bPulled = bPulled && HeldComponent && Bow && Bow->StringlessMesh && Bow->StringMesh;
	if (!bPulled)
	{
		if (StringUpper && StringUpper->IsVisible())
		{
			StringUpper->SetVisibility(false);
			StringLower->SetVisibility(false);
			StringTouch->SetVisibility(false);
			HeldComponent->SetRelativeScale3D(FVector::OneVector);
			HeldComponent->SetStaticMesh(Bow ? Bow->HeldMesh.Get() : nullptr);
		}
		return;
	}
	if (!StringUpper)
	{
		auto MakeHalf = [this](const TCHAR* Name)
		{
			UStaticMeshComponent* Half = NewObject<UStaticMeshComponent>(GetOwner(), Name);
			Half->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Half->SetupAttachment(GetOwner()->GetRootComponent());
			Half->SetVisibility(false);
			Half->RegisterComponent();
			return Half;
		};
		StringUpper = MakeHalf(TEXT("BowStringUpper"));
		StringLower = MakeHalf(TEXT("BowStringLower"));
		StringTouch = MakeHalf(TEXT("BowStringTouch"));
	}
	HeldComponent->SetStaticMesh(Bow->StringlessMesh);

	// The limbs bend with the pull: the bow gets deeper and shorter, and the string's ends go with them.
	HeldComponent->SetRelativeScale3D(FVector::OneVector);
	const FVector Middle = HeldComponent->GetComponentTransform().TransformPosition((Bow->StringTop + Bow->StringBottom) * 0.5f);
	const float Pull = FMath::Clamp(FVector::Dist(Hand, Middle) / 50.f, 0.f, 1.f) * Bow->LimbFlex;
	HeldComponent->SetRelativeScale3D(FVector(1.f + Pull, 1.f, 1.f - Pull * 0.25f));

	const FTransform& Space = HeldComponent->GetComponentTransform();
	auto Stretch = [Bow](UStaticMeshComponent* Half, const FVector& End, const FVector& To)
	{
		const FVector Line = To - End;
		Half->SetStaticMesh(Bow->StringMesh);
		Half->SetWorldLocationAndRotation(End, Line.Rotation());
		Half->SetWorldScale3D(FVector(Line.Size() / 100.f, 1.f, 1.f));
		Half->SetVisibility(true);
	};
	Stretch(StringUpper, Space.TransformPosition(Bow->StringTop), Hand);

	const FVector Bottom = Space.TransformPosition(Bow->StringBottom);
	const USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName);
	const bool bRound = Body && BodyType && BodyType->StringRoundChest > 0.f;
	FVector Touch = Hand;
	if (bRound)
	{
		const FVector Down = (Bottom - Hand).GetSafeNormal();
		Touch = Hand + Down * BodyType->StringTouchesAt;
		Touch += FVector::VectorPlaneProject(Touch - Body->GetSocketLocation(TEXT("spine_05")), Down).GetSafeNormal() * BodyType->StringRoundChest;
		Stretch(StringTouch, Touch, Hand);
	}
	StringTouch->SetVisibility(bRound);
	Stretch(StringLower, Bottom, Touch);
}
