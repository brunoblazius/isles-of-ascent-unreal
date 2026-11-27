#include "IoAInventoryComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "IoACraftingWidget.h"
#include "IoAHudWidget.h"
#include "IoAInventoryWidget.h"
#include "IoARecipeData.h"
#include "IoAResourceNode.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

UIoAInventoryComponent::UIoAInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	Equipped.SetNum(static_cast<int32>(EIoAEquipSlot::Count));
	GearComponentNames.Add(EIoAEquipSlot::Torso, TEXT("Gear_Torso"));
	GearComponentNames.Add(EIoAEquipSlot::Legs, TEXT("Gear_Legs"));
	GearComponentNames.Add(EIoAEquipSlot::Feet, TEXT("Gear_Feet"));
	GearComponentNames.Add(EIoAEquipSlot::Head, TEXT("Gear_Head"));
	GearComponentNames.Add(EIoAEquipSlot::Hands, TEXT("Gear_Hands"));
	GearComponentNames.Add(EIoAEquipSlot::Belt, TEXT("Gear_Belt"));
	HudClass = UIoAHudWidget::StaticClass();
	InventoryScreenClass = UIoAInventoryWidget::StaticClass();
	CraftingScreenClass = UIoACraftingWidget::StaticClass();
}

void UIoAInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	Equipped.SetNum(static_cast<int32>(EIoAEquipSlot::Count));
	if (USkeletalMeshComponent* Body = FindMeshComponent(BodyComponentName))
	{
		TorsoSkinMaterial = Body->GetMaterial(TorsoSkinMaterialIndex);
	}
	ApplyClothing();

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &UIoAInventoryComponent::OnControllerChanged);
	}
	SetupLocalPlayer();
}

void UIoAInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TeardownLocalPlayer();
	Super::EndPlay(EndPlayReason);
}

void UIoAInventoryComponent::OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	TeardownLocalPlayer();
	SetupLocalPlayer();
}

void UIoAInventoryComponent::SetupLocalPlayer()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || LocalInput)
	{
		return;
	}

	// Our own input component on top of the stack, so the character Blueprint's bindings stay untouched.
	LocalInput = NewObject<UEnhancedInputComponent>(this, TEXT("IoAInventoryInput"));
	LocalInput->RegisterComponent();
	if (InteractAction)
	{
		LocalInput->BindAction(InteractAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::OnInteractPressed);
	}
	if (InventoryAction)
	{
		LocalInput->BindAction(InventoryAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::ToggleInventoryScreen);
	}
	if (CraftingAction)
	{
		LocalInput->BindAction(CraftingAction, ETriggerEvent::Started, this, &UIoAInventoryComponent::ToggleCraftingScreen);
	}
	PC->PushInputComponent(LocalInput);

	if (HudClass)
	{
		Hud = CreateWidget<UIoAHudWidget>(PC, HudClass);
		Hud->Init(this);
		Hud->AddToViewport(10);
	}
	if (InventoryScreenClass)
	{
		InventoryScreen = CreateWidget<UIoAInventoryWidget>(PC, InventoryScreenClass);
		InventoryScreen->Init(this);
		InventoryScreen->AddToViewport(20);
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
	for (UUserWidget* Screen : TArray<UUserWidget*>{Hud, InventoryScreen, CraftingScreen})
	{
		if (Screen)
		{
			Screen->RemoveFromParent();
		}
	}
	Hud = nullptr;
	InventoryScreen = nullptr;
	CraftingScreen = nullptr;
}

void UIoAInventoryComponent::OnInteractPressed()
{
	RequestInteract();
}

void UIoAInventoryComponent::ToggleInventoryScreen()
{
	ToggleScreen(InventoryScreen);
}

void UIoAInventoryComponent::ToggleCraftingScreen()
{
	ToggleScreen(CraftingScreen);
}

void UIoAInventoryComponent::ToggleScreen(UIoAScreenWidget* Screen)
{
	if (!Screen)
	{
		return;
	}
	const bool bOpen = !Screen->IsOpen();
	for (UIoAScreenWidget* Other : TArray<UIoAScreenWidget*>{InventoryScreen, CraftingScreen})
	{
		if (Other && Other != Screen && Other->IsOpen())
		{
			Other->SetOpen(false);
		}
	}
	Screen->SetOpen(bOpen);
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

void UIoAInventoryComponent::Multicast_PlayHarvest_Implementation()
{
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && HarvestMontage)
	{
		Character->PlayAnimMontage(HarvestMontage);
	}
}

void UIoAInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Only the owner needs the bag; everyone needs to see the clothes.
	DOREPLIFETIME_CONDITION(UIoAInventoryComponent, Items, COND_OwnerOnly);
	DOREPLIFETIME(UIoAInventoryComponent, Equipped);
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
	if (!Recipe || !Recipe->Result)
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

int32 UIoAInventoryComponent::AddItem(UIoAItemData* Item, int32 Count)
{
	if (!GetOwner()->HasAuthority() || !Item || Count <= 0)
	{
		return 0;
	}

	const int32 ToAdd = FMath::Min(Count, SpaceFor(Item));
	int32 Left = ToAdd;
	for (FIoAItemStack& Stack : Items)
	{
		if (Left > 0 && Stack.Item == Item && Stack.Count < Item->MaxStack)
		{
			const int32 Moved = FMath::Min(Left, Item->MaxStack - Stack.Count);
			Stack.Count += Moved;
			Left -= Moved;
		}
	}
	while (Left > 0)
	{
		const int32 Moved = FMath::Min(Left, Item->MaxStack);
		Items.Add({Item, Moved});
		Left -= Moved;
	}

	if (ToAdd > 0)
	{
		OnRep_Items();
		Client_ItemGained(Item, ToAdd);
	}
	return ToAdd;
}

bool UIoAInventoryComponent::RemoveItem(UIoAItemData* Item, int32 Count)
{
	if (!GetOwner()->HasAuthority() || !Item || Count <= 0 || CountItem(Item) < Count)
	{
		return false;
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

AIoAResourceNode* UIoAInventoryComponent::FindResourceInReach() const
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
		if (!Node || Node->IsDepleted())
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

bool UIoAInventoryComponent::RequestInteract()
{
	if (!FindResourceInReach())
	{
		return false;
	}
	Server_Interact();
	return true;
}

void UIoAInventoryComponent::RequestCraft(UIoARecipeData* Recipe)
{
	Server_Craft(Recipe);
}

void UIoAInventoryComponent::RequestEquip(UIoAItemData* Item)
{
	Server_Equip(Item);
}

void UIoAInventoryComponent::RequestUnequip(EIoAEquipSlot Slot)
{
	Server_Unequip(Slot);
}

void UIoAInventoryComponent::Server_Interact_Implementation()
{
	AIoAResourceNode* Node = FindResourceInReach();
	if (Node && Node->Harvest(this))
	{
		Multicast_PlayHarvest();
	}
}

void UIoAInventoryComponent::Server_Craft_Implementation(UIoARecipeData* Recipe)
{
	if (!CanCraft(Recipe) || SpaceFor(Recipe->Result) < Recipe->ResultCount)
	{
		return;
	}
	for (const FIoAItemStack& Ingredient : Recipe->Ingredients)
	{
		RemoveItem(Ingredient.Item, Ingredient.Count);
	}
	AddItem(Recipe->Result, Recipe->ResultCount);
}

void UIoAInventoryComponent::Server_Equip_Implementation(UIoAItemData* Item)
{
	if (!Item || !Item->IsWearable() || !RemoveItem(Item, 1))
	{
		return;
	}

	const int32 Slot = static_cast<int32>(Item->EquipSlot);
	if (UIoAItemData* Previous = Equipped[Slot])
	{
		if (AddItem(Previous, 1) == 0)
		{
			AddItem(Item, 1);  // no room for the old piece: undo
			return;
		}
	}
	Equipped[Slot] = Item;
	OnRep_Equipped();
}

void UIoAInventoryComponent::Server_Unequip_Implementation(EIoAEquipSlot Slot)
{
	UIoAItemData* Item = GetEquipped(Slot);
	if (!Item || AddItem(Item, 1) == 0)
	{
		return;
	}
	Equipped[static_cast<int32>(Slot)] = nullptr;
	OnRep_Equipped();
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
				Gear->SetSkeletalMeshAsset(Item ? Item->EquipMesh.Get() : nullptr);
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
		Body->SetMaterial(TorsoSkinMaterialIndex, bHideTorso ? HiddenMaterial.Get() : TorsoSkinMaterial.Get());
	}
}
