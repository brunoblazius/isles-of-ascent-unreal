#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAItemData.h"
#include "IoAInventoryComponent.generated.h"

class AController;
class AIoAResourceNode;
class APawn;
class UAnimMontage;
class UEnhancedInputComponent;
class UInputAction;
class UIoACraftingWidget;
class UIoAHudWidget;
class UIoAInventoryWidget;
class UIoAScreenWidget;
class UIoARecipeData;
class UMaterialInterface;
class USkeletalMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIoAInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIoAItemGained, UIoAItemData*, Item, int32, Count);

/**
 * Player inventory + worn clothing. The server owns the state; clients call the Request* functions,
 * which run as server RPCs and come back through replication.
 *
 * Clothing visuals: each slot drives a SkeletalMeshComponent on the owner named in GearComponentNames,
 * sets the item's body morph on BodyComponentName, and hides the body's torso skin section when needed.
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoAInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAInventoryComponent();

	UFUNCTION(BlueprintPure, Category = "Inventory")
	const TArray<FIoAItemStack>& GetItems() const { return Items; }

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 CountItem(const UIoAItemData* Item) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool CanCraft(const UIoARecipeData* Recipe) const;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	UIoAItemData* GetEquipped(EIoAEquipSlot Slot) const;

	/** Server only. Adds as many as fit; returns how many were added. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	int32 AddItem(UIoAItemData* Item, int32 Count);

	/** Server only. Removes Count or nothing. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool RemoveItem(UIoAItemData* Item, int32 Count);

	/** Harvests the nearest resource in reach. Returns true if one was in reach (checked locally). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RequestInteract();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestCraft(UIoARecipeData* Recipe);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestEquip(UIoAItemData* Item);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestUnequip(EIoAEquipSlot Slot);

	/** Nearest harvestable node within InteractRange of the owner, or null. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	AIoAResourceNode* FindResourceInReach() const;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FIoAInventoryChanged OnInventoryChanged;

	/** Fires on the owning client when a harvest or craft adds items. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FIoAItemGained OnItemGained;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = 1))
	int32 MaxSlots = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	float InteractRange = 250.f;

	/** Recipes this player can craft. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	TArray<TObjectPtr<UIoARecipeData>> KnownRecipes;

	/** Played on the owner character's main mesh by everyone when a harvest succeeds. */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	TObjectPtr<UAnimMontage> HarvestMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> InteractAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> InventoryAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> CraftingAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoAHudWidget> HudClass;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoAInventoryWidget> InventoryScreenClass;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoACraftingWidget> CraftingScreenClass;

	/** Opens the inventory screen, or closes it if open. Only one screen is open at a time. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleInventoryScreen();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleCraftingScreen();

	UPROPERTY(EditAnywhere, Category = "Clothing")
	FName BodyComponentName = TEXT("StylizedMesh");

	UPROPERTY(EditAnywhere, Category = "Clothing")
	TMap<EIoAEquipSlot, FName> GearComponentNames;

	UPROPERTY(EditAnywhere, Category = "Clothing")
	int32 TorsoSkinMaterialIndex = 1;

	UPROPERTY(EditAnywhere, Category = "Clothing")
	TObjectPtr<UMaterialInterface> HiddenMaterial = nullptr;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	/** Binds input and creates the HUD widget when the owner is the local player's pawn. */
	void SetupLocalPlayer();
	void TeardownLocalPlayer();
	void OnInteractPressed();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHarvest();

	UFUNCTION(Server, Reliable)
	void Server_Interact();

	UFUNCTION(Server, Reliable)
	void Server_Craft(UIoARecipeData* Recipe);

	UFUNCTION(Server, Reliable)
	void Server_Equip(UIoAItemData* Item);

	UFUNCTION(Server, Reliable)
	void Server_Unequip(EIoAEquipSlot Slot);

	UFUNCTION(Client, Reliable)
	void Client_ItemGained(UIoAItemData* Item, int32 Count);

	UFUNCTION()
	void OnRep_Items();

	UFUNCTION()
	void OnRep_Equipped();

	/** How many of Item would fit right now. */
	int32 SpaceFor(const UIoAItemData* Item) const;

	void ApplyClothing();
	USkeletalMeshComponent* FindMeshComponent(FName Name) const;

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FIoAItemStack> Items;

	/** Indexed by EIoAEquipSlot. */
	UPROPERTY(ReplicatedUsing = OnRep_Equipped)
	TArray<TObjectPtr<UIoAItemData>> Equipped;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> TorsoSkinMaterial = nullptr;

	TSet<FName> AppliedMorphs;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> LocalInput = nullptr;

	void ToggleScreen(UIoAScreenWidget* Screen);

	UPROPERTY(Transient)
	TObjectPtr<UIoAHudWidget> Hud = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoAInventoryWidget> InventoryScreen = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoACraftingWidget> CraftingScreen = nullptr;
};
