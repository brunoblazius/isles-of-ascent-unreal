#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoABoat.h"
#include "IoAHarvestManager.h"
#include "IoAItemData.h"
#include "IoASaveGame.h"
#include "IoAInventoryComponent.generated.h"

class AController;
class APlayerController;
class AIoAResourceNode;
class APawn;
class UAnimMontage;
class UEnhancedInputComponent;
class UInputAction;
class UIoACraftingWidget;
class UIoATechTree;
class UIoATechTreeWidget;
class UIoAHudWidget;
class UIoAInventoryWidget;
class UIoAScreenWidget;
class UIoARecipeData;
class UMaterialInterface;
class USkeletalMeshComponent;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIoAInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIoAItemGained, UIoAItemData*, Item, int32, Count);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FIoANotice, const FText&, Message);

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

	/** Unlocked, ingredients in the bag and the required station nearby. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool CanCraft(const UIoARecipeData* Recipe) const;

	/** Unlocked recipes, in tech tree order (the B screen lists these). */
	TArray<UIoARecipeData*> GetCraftableRecipes() const;

	bool IsNearStation(FName StationId) const;

	/** The crafting station the player is next to and facing, if any (E opens it). */
	class AIoACraftingStation* StationInReach() const;

	/** Opens the crafting screen on this station's recipes. */
	void OpenStation(class AIoACraftingStation* Station);

	UFUNCTION(BlueprintPure, Category = "Tech Tree")
	int32 GetKnowledgePoints() const { return KnowledgePoints; }

	UFUNCTION(BlueprintPure, Category = "Tech Tree")
	bool IsRecipeUnlocked(const UIoARecipeData* Recipe) const;

	UFUNCTION(BlueprintPure, Category = "Tech Tree")
	bool IsTierUnlocked(int32 Tier) const;

	/** Whether Recipe can be unlocked now; if not, WhyNot says what is missing. */
	bool CanUnlock(const UIoARecipeData* Recipe, FText* WhyNot = nullptr) const;

	UFUNCTION(BlueprintCallable, Category = "Tech Tree")
	void RequestUnlock(UIoARecipeData* Recipe);

	/** Server only. Opens a tier (story events, discoveries, building its station). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Tech Tree")
	void UnlockTier(int32 Tier);

	/** Server only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Tech Tree")
	void AddKnowledge(int32 Points);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	UIoAItemData* GetEquipped(EIoAEquipSlot Slot) const;

	/** Share (0..1) of a blow's damage stopped by everything worn, never more than MaxBlowProtection. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetBlowProtection() const;

	/** Armour never stops more than this share of a blow. */
	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (ClampMin = 0, ClampMax = 1))
	float MaxBlowProtection = 0.8f;

	/** Share (0..1) of the cold kept off by everything worn, never more than MaxColdProtection. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	float GetColdProtection() const;

	UPROPERTY(EditAnywhere, Category = "Inventory", meta = (ClampMin = 0, ClampMax = 1))
	float MaxColdProtection = 0.8f;

	static constexpr int32 HotbarSize = 7;

	/** Quick-access bar (keys 1-7): references to items in the bag, null where empty. */
	const TArray<TObjectPtr<UIoAItemData>>& GetHotbar() const { return Hotbar; }

	/** Puts the slot's tool in the hand, or puts it away if it is already there (or the slot is empty). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void SelectHotbarSlot(int32 Index);

	/** Assigns Item to a hotbar slot (null clears it). An item sits in one slot at most. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestSetHotbarSlot(int32 Index, UIoAItemData* Item);

	/** Server only. Adds as many as fit; returns how many were added. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	int32 AddItem(UIoAItemData* Item, int32 Count, float Wear = 0.f);

	/** Server: like AddItem, but what does not fit falls to the ground in front of the player instead of being lost. */
	void AddItemOrDrop(UIoAItemData* Item, int32 Count);

	/** Server only. Removes Count or nothing, from the stack at First before any other. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory")
	bool RemoveItem(UIoAItemData* Item, int32 Count, int32 First = -1);

	/** Durability used up of what is in Slot. */
	UFUNCTION(BlueprintPure, Category = "Durability")
	float GetEquippedWear(EIoAEquipSlot Slot) const;

	/** Bag slot of the most worn Item (used first), or -1. */
	UFUNCTION(BlueprintPure, Category = "Durability")
	int32 MostWorn(const UIoAItemData* Item) const;

	/** Server only: uses up durability of what is in Slot. Warns when little is left; at the end the piece breaks and is gone. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Durability")
	void WearEquipped(EIoAEquipSlot Slot, float Amount);

	/** Server only: wears everything worn on the body for blows taken and minutes out in the cold or the rain. */
	void WearClothes(float Blows, float ExposedMinutes);

	/** Recipe Item is made with, which also says where it is repaired (null: cannot be repaired). */
	UIoARecipeData* RepairRecipe(const UIoAItemData* Item) const;

	/** Materials to make it as new: half the recipe for one about to break, less for less wear, never under 1. */
	TArray<FIoAItemStack> RepairCost(const UIoAItemData* Item, float Wear) const;

	/** Repairs the piece in the equipment Slot, or at Index of the bag when Slot is None. Station null = by hand. */
	UFUNCTION(BlueprintCallable, Category = "Durability")
	void RequestRepair(EIoAEquipSlot Slot, int32 Index, UIoAItemData* Item, class AIoACraftingStation* Station);

	/** Share of durability left at which the player is warned. */
	UPROPERTY(EditAnywhere, Category = "Durability", meta = (ClampMin = 0, ClampMax = 1))
	float LowDurability = 0.15f;

	/** Share of the recipe's materials a full repair takes. */
	UPROPERTY(EditAnywhere, Category = "Durability", meta = (ClampMin = 0, ClampMax = 1))
	float RepairShare = 0.5f;

	/** Harvests the nearest bare-hand resource in reach (E). Returns true if one was in reach (checked locally). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RequestInteract();

	/** Swings the tool in hand (mouse click); harvests the nearest tool resource in reach. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool RequestUseTool();

	/** Crafts Recipe Count times. At a station (Station set) the results go to that station's output store; by hand, to the bag. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestCraft(UIoARecipeData* Recipe, int32 Count = 1, class AIoACraftingStation* Station = nullptr);

	/**
	 * Whether Recipe can be crafted Count times now (at Station, or by hand when it is null), and if not, why.
	 * The same test the server runs: nothing is used up unless all of it passes.
	 */
	bool CanCraftAt(const UIoARecipeData* Recipe, int32 Count, const class AIoACraftingStation* Station, FText* WhyNot = nullptr) const;

	/** Most times Recipe can be crafted from the bag's ingredients (ignores room for the result). */
	int32 MaxCraftable(const UIoARecipeData* Recipe) const;

	/** Moves up to Count of Item from a station's output store into the bag (what does not fit stays there). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestStationTake(class AIoACraftingStation* Station, UIoAItemData* Item, int32 Count);

	/** Moves everything that fits from a station's output store into the bag. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestStationTakeAll(class AIoACraftingStation* Station);

	/** Moves the bag stack at From to slot To (swapping with what is there; past the end = last). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestMoveBagSlot(int32 From, int32 To);

	/** Throws Count of the bag stack at Index on the ground in front of the player (0 = the whole stack). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestDropBagSlot(int32 Index, int32 Count = 0);

	/** Throws what is worn or held in Slot on the ground. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestDropEquipped(EIoAEquipSlot Slot);

	/** Something thrown on the ground next to the player (E picks it up). */
	class AIoADroppedItem* DropInReach() const;

	/** Q with the bag open: throws one of the stack under the mouse (with Shift, all of it). */
	void OnDropPressed();

	/** Puts the bag's raw hides in a tannery to cure (as many as it has room for). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestTannerHides(class AIoATannery* Tannery, int32 Count);

	/** Free bag slots. */
	int32 FreeSlots() const { return FMath::Max(0, MaxSlots - Items.Num()); }

	/** How many of Item still fit in the bag. */
	int32 GetSpaceFor(const UIoAItemData* Item) const { return Item ? SpaceFor(Item) : 0; }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestEquip(UIoAItemData* Item, int32 Index = -1);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestUnequip(EIoAEquipSlot Slot);

	/** Nearest thing in reach (placed resource or scattered tree/rock/bush) harvested with a tool, or by hand. */
	bool FindTarget(bool bNeedsTool, FIoAHarvestTarget& Out) const;

	/** Nearest thing in reach of either kind (for the HUD prompt). */
	bool FindAnyTarget(FIoAHarvestTarget& Out) const;

	bool IsAnyScreenOpen() const;

	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FIoAInventoryChanged OnInventoryChanged;

	/** Fires on the owning client when a harvest or craft adds items. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FIoAItemGained OnItemGained;

	/** Fires on the owning client when an action is refused (e.g. missing tool). */
	UPROPERTY(BlueprintAssignable, Category = "Inventory")
	FIoANotice OnNotice;

	/** True if the hand holds what Target requires (or it needs nothing). */
	bool HasToolFor(const FIoAHarvestTarget& Target) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ClampMin = 1))
	int32 MaxSlots = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
	float InteractRange = 250.f;

	/** Every learnable recipe; what starts unlocked comes from its flags. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	TObjectPtr<UIoATechTree> TechTree = nullptr;

	UPROPERTY(EditAnywhere, Category = "Tech Tree")
	int32 PointsPerHarvest = 1;

	UPROPERTY(EditAnywhere, Category = "Tech Tree")
	int32 PointsPerCraft = 1;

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
	TObjectPtr<UInputAction> TechTreeAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> UseToolAction = nullptr;

	/** Keys 1-7, in order. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<TObjectPtr<UInputAction>> HotbarActions;

	/** Minimum seconds between tool swings (server enforced). */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float ToolUseCooldown = 0.9f;

	UPROPERTY(EditAnywhere, Category = "Inventory")
	float GatherCooldown = 0.6f;

	/** Seconds from the start of the swing to the hit, when the items are given. */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float ToolImpactDelay = 0.45f;

	/** Combo weapons: seconds after a swing connects before the next one may start (it cuts the follow-through short). */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float ComboRecoverTime = 0.2f;

	/** Combo weapons: a press this many seconds before the next swing is allowed is kept and played then. */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float SwingBufferTime = 0.3f;

	/** A swing at an animal steps towards it by up to this much (cm), so thrusts do not land in the air. */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float LungeMaxDistance = 120.f;

	/** The step stops this far (cm) from the animal's body. */
	UPROPERTY(EditAnywhere, Category = "Inventory")
	float LungeStopGap = 45.f;

	UPROPERTY(EditAnywhere, Category = "Inventory")
	float GatherImpactDelay = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoAHudWidget> HudClass;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoAInventoryWidget> InventoryScreenClass;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoACraftingWidget> CraftingScreenClass;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<UIoATechTreeWidget> TechTreeScreenClass;

	/** Opens the inventory screen, or closes it if open. Only one screen is open at a time. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleInventoryScreen();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleCraftingScreen();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleTechTreeScreen();

	/** Opens Screen (closing any other) or closes it, and switches the mouse cursor and input mode. */
	void ToggleScreen(UIoAScreenWidget* Screen);

	/** Server: plays the swing of the tool in hand for everyone. */
	void PlayToolSwing();

	/** Server: a blow lands on this player: the swing about to connect is lost, the combo restarts, and no new swing for StunSeconds. */
	void CancelAttack(float StunSeconds);

	/** Every machine: a flinch cut the swing short, so the tool goes back to its carry grip now. */
	void RestoreCarryGrip();

	/** The guard went up or down: a weapon with its own fighting grip changes to it and back. */
	void SetGuardGrip(bool bGuarding);

	/** Server: copies this player's bag, clothes, hotbar and progress into a save record. */
	void WriteSave(FIoAPlayerSave& Out) const;

	/** Server: restores a save record (and moves the pawn to where it was saved). */
	void ReadSave(const FIoAPlayerSave& Saved);

	/** The character this player plays (null until picked on the character screen). */
	UFUNCTION(BlueprintPure, Category = "Clothing")
	UIoABodyData* GetBodyType() const { return BodyType; }

	/** Picks the body (from the in-game body screen, when the character has none yet). */
	UFUNCTION(BlueprintCallable, Category = "Clothing")
	void RequestChooseBody(UIoABodyData* Body);

	/** Server: the character file this pawn plays (key of its position in the world save). */
	const FString& GetCharacterId() const { return CharacterId; }

	/** Pause menu "Sair": saves, then leaves this game for the main menu. */
	void ReturnToMenu();

	/** The bed the player is next to and facing, if any (E sleeps: respawn point + save). */
	class AIoABed* BedInReach() const;

	/** The rain collector the player is next to and facing, if any (E fills the empty gourds). */
	class AIoARainCollector* CollectorInReach() const;

	/** The boat anchor the player is next to and facing, if it is the nearest thing E could use. */
	class AIoABoatAnchor* AnchorInReach() const;

	/** Empty containers in the bag that a rain collector can fill. */
	int32 CountFillable() const;

	/** E at this tannery has hides to put in: raw hides in the bag and room for them. */
	bool CanUseTannery(const class AIoATannery* Tannery) const;

	/** Drinks one of Item (a drink in the bag). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void RequestDrink(UIoAItemData* Item);

	/** The chest the player is next to and facing, if any (E opens it). */
	class AIoAChest* ChestInReach() const;

	/** Does what pressing E does (tests and scripted input). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void PressInteract() { OnInteractPressed(); }

	/** A free raft or boat the player is next to and facing (E takes the paddle). */
	class AIoABoat* BoatInReach() const;

	/** On a built boat, the helm wins E over a chest or station that is farther away. */
	bool IsHelmCloser(const AActor* Than) const;

	/** With the hammer in hand, the recipe that improves Boat on the water (E), or null. */
	class UIoARecipeData* BoatUpgradeFor(const class AIoABoat* Boat) const;

	/** With the hammer in hand, the damaged boat within its reach (click mends it), or null. */
	class AIoABoat* BoatToRepair() const;

	/** The first of Boat's repair materials there is enough of in the bag for one blow, or null. */
	UIoAItemData* RepairMaterialFor(const class AIoABoat* Boat) const;

	/** True if the bag has every ingredient of Recipe. */
	bool HasIngredients(const class UIoARecipeData* Recipe) const;

	/** The boat this player is paddling, if any. */
	class AIoABoat* PilotedBoat() const;

	/** The pilot's machine: where its boat is now (unreliable, a few times a second). */
	void SendBoatState(class AIoABoat* Boat, const FIoABoatState& State) { Server_BoatState(Boat, State); }

	/** The animal next to the player and in front, alive or a carcass (a swing hits a live one, E skins a dead one). */
	class AIoAAnimal* AnimalInReach(bool bDead, float Reach) const;

	/** Chest screen: moves up to Count of Item out of the chest (bFromChest) or into it. */
	void RequestChestMove(class AIoAChest* Chest, UIoAItemData* Item, int32 Count, bool bFromChest, int32 Index = -1);

	/** Server: shows a message on this player's screen. */
	void SendNotice(const FText& Message) { Client_Notice(Message); }

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<class UIoAChestWidget> ChestScreenClass;

	/** Main menu: dresses this stand-in pawn like Character (or a bare Body when making a new one). */
	void PreviewCharacter(const class UIoACharacterSave* Character, UIoABodyData* Body);

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<class UIoAMainMenuWidget> MainMenuClass;

	/** How often this machine writes its character file while playing. */
	UPROPERTY(EditAnywhere, Category = "Save")
	float LocalSaveSeconds = 30.f;

	/** Characters offered on the character screen, in order. */
	UPROPERTY(EditAnywhere, Category = "Clothing")
	TArray<TObjectPtr<UIoABodyData>> Bodies;

	UPROPERTY(EditAnywhere, Category = "Input")
	TSubclassOf<class UIoABodySelectWidget> BodySelectScreenClass;

	UPROPERTY(EditAnywhere, Category = "Clothing")
	FName BodyComponentName = TEXT("StylizedMesh");

	UPROPERTY(EditAnywhere, Category = "Clothing")
	TMap<EIoAEquipSlot, FName> GearComponentNames;

	UPROPERTY(EditAnywhere, Category = "Clothing")
	int32 TorsoSkinMaterialIndex = 1;

	UPROPERTY(EditAnywhere, Category = "Clothing")
	TObjectPtr<UMaterialInterface> HiddenMaterial = nullptr;

	/** Body bone the held tool is attached to. */
	UPROPERTY(EditAnywhere, Category = "Clothing")
	FName HandBoneName = TEXT("hand_r");

	/** Body bone a left-handed tool (a bow) is attached to. */
	UPROPERTY(EditAnywhere, Category = "Clothing")
	FName LeftHandBoneName = TEXT("hand_l");

	/** Drawing a bow: the camera comes in over the right shoulder. */
	UPROPERTY(EditAnywhere, Category = "Ranged")
	float AimArmLength = 150.f;

	UPROPERTY(EditAnywhere, Category = "Ranged")
	FVector AimSocketOffset = FVector(0.f, 60.f, -25.f);

	UPROPERTY(EditAnywhere, Category = "Ranged")
	float AimFieldOfView = 70.f;

	/** Walk speed while drawing, as a share of the normal one. */
	UPROPERTY(EditAnywhere, Category = "Ranged", meta = (ClampMin = 0.1, ClampMax = 1))
	float AimWalkScale = 0.45f;

	/** Is the player drawing the bow in hand (every machine; drives the aim pose). */
	UFUNCTION(BlueprintPure, Category = "Ranged")
	bool IsDrawingBow() const { return bDrawingBow; }

	/** 0..1, how far the string is pulled (every machine). */
	UFUNCTION(BlueprintPure, Category = "Ranged")
	float GetDrawFraction() const;

	/** What pressing and letting go of the use button does (tests and scripted input). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void PressUseTool() { OnUseToolPressed(); }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ReleaseUseTool() { OnUseToolReleased(); }

	/** The line this player has in the water (every machine), or null. */
	class AIoAFishingFloat* GetFishingFloat() const { return FishingFloat; }

	/** With a rod in the hand: does the crosshair point at sea a line can reach (owner; for the prompt)? */
	bool CanCastLine() const;

	/** A landed arrow next to the player (E picks it up). */
	class AIoAArrow* ArrowInReach() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	/** Binds input and creates the HUD widget when the owner is the local player's pawn. */
	void SetupLocalPlayer();
	void TeardownLocalPlayer();
	void OnInteractPressed();
	void OnUseToolPressed();
	void OnUseToolReleased();
	void OnHotbarPressed(int32 Index);

	/** Local: starts pulling the bow in hand (if there is ammo). */
	void StartDraw();

	/** Local: lets go: shoots at what the crosshair is on if the draw was long enough, else just lowers the bow. */
	void ReleaseDraw();

	UFUNCTION(Server, Reliable)
	void Server_StartDraw();

	/** Target: the point under the crosshair (the server aims from the bow at it). */
	UFUNCTION(Server, Reliable)
	void Server_ReleaseDraw(FVector_NetQuantize Target, bool bShoot);

	UFUNCTION(Server, Reliable)
	void Server_PickUpArrow(class AIoAArrow* Arrow);

	/** Every machine: turns with the camera and walks slower while drawing (and back). */
	void ApplyDrawState();

	UFUNCTION()
	void OnRep_DrawingBow();

	/** Replicated: the aim pose and the crosshair follow it. */
	UPROPERTY(ReplicatedUsing = OnRep_DrawingBow)
	bool bDrawingBow = false;

	/** Fishing: casts towards the crosshair, or brings the line in. */
	void UseFishingRod();
	bool FindFishingSpot(FVector& OutSpot, float& OutDepth) const;

	UFUNCTION(Server, Reliable)
	void Server_CastLine(FVector_NetQuantize Aim);

	UFUNCTION(Server, Reliable)
	void Server_ReelLine();

	UPROPERTY(Replicated)
	TObjectPtr<class AIoAFishingFloat> FishingFloat = nullptr;

	/** The arrow on the string while drawing (every machine; only a look). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> NockedArrow = nullptr;

	/** Every machine: puts the nocked arrow between the hands (from the string hand to past the bow hand). */
	void UpdateNockedArrow();

	/** The two halves of the bow string while it is pulled (every machine; only a look). */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StringUpper = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StringLower = nullptr;

	/** From the hand to where the lower half touches the chest. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> StringTouch = nullptr;

	/** Bends the string (and the bow) to Hand while pulled; otherwise puts the plain bow back. */
	void UpdateBowString(bool bPulled, const FVector& Hand);

	/** How far above the bow hand's index knuckle the nocked arrow rests (cm): on top of the fist, not through it. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow")
	float ArrowRestHeight = 2.5f;

	/** When the current draw started (server and the owning client). */
	float DrawStartTime = 0.f;

	/** Local camera blend towards the aim view (0 normal, 1 aiming) and the view it came from. */
	float AimBlend = 0.f;
	bool bCameraDefaultsKnown = false;
	float DefaultArmLength = 0.f;
	FVector DefaultSocketOffset = FVector::ZeroVector;
	float DefaultFieldOfView = 90.f;
	float DefaultWalkSpeed = 0.f;
	bool bDefaultOrientToMovement = true;
	void FaceLocation(const FVector& Location) const;
	AIoAResourceNode* FindNodeInReach(bool bNeedsTool) const;
	bool HarvestTarget(const FIoAHarvestTarget& Target);
	void HarvestOnImpact(const FIoAHarvestTarget& Target, float Delay);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHarvest(UAnimMontage* Montage);

	/** Everyone hears the tool strike what it gathers. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_HarvestSound(const UIoAItemData* Tool, FVector_NetQuantize Where);

	/** Everyone hears an item being gathered by hand or picked up. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_GatherSound(const UIoAItemData* Item, FVector_NetQuantize Where);

	/** Plays one of Sounds, never the same twice in a row, with a little variation. */
	void PlayOneOf(const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Where, float Volume);

	/** The last sound PlayOneOf picked on this machine. */
	int32 LastHarvestSound = INDEX_NONE;

	UFUNCTION(Client, Reliable)
	void Client_Notice(const FText& Message);

	/** Server: steps the pawn towards Target before the swing connects (and has the owning client do the same). */
	void LungeTowards(const AActor* Target, float ImpactDelay);
	void ApplyLunge(const FVector& Velocity, float Duration);

	UFUNCTION(Client, Reliable)
	void Client_Lunge(FVector Velocity, float Duration);

	UFUNCTION(Server, Reliable)
	void Server_Interact();

	/** Using a station opens the tier it unlocks, for stations built before that rule existed too. */
	UFUNCTION(Server, Reliable)
	void Server_UseStation(class AIoACraftingStation* Station);

	UFUNCTION(Server, Reliable)
	void Server_UseTool();

	UFUNCTION(Server, Reliable)
	void Server_SetHotbarSlot(int32 Index, UIoAItemData* Item);

	UFUNCTION(Server, Reliable)
	void Server_Unlock(UIoARecipeData* Recipe);

	UFUNCTION()
	void OnRep_Progress();

	void InitProgress();

	UFUNCTION()
	void OnRep_Hotbar();

	/** Server: drops a newly gained tool into the first empty hotbar slot. */
	void AutoAssignHotbar(UIoAItemData* Item);

	UFUNCTION(Server, Reliable)
	void Server_Craft(UIoARecipeData* Recipe, int32 Count, class AIoACraftingStation* Station);

	UFUNCTION(Server, Reliable)
	void Server_StationTake(class AIoACraftingStation* Station, UIoAItemData* Item, int32 Count);

	UFUNCTION(Server, Reliable)
	void Server_StationTakeAll(class AIoACraftingStation* Station);

	UFUNCTION(Server, Reliable)
	void Server_MoveBagSlot(int32 From, int32 To);

	/** Item: what the client saw in that slot, in case the bag changed meanwhile. */
	UFUNCTION(Server, Reliable)
	void Server_DropBagSlot(int32 Index, UIoAItemData* Item, int32 Count);

	UFUNCTION(Server, Reliable)
	void Server_DropEquipped(EIoAEquipSlot Slot);

	UFUNCTION(Server, Reliable)
	void Server_PickUpDrop(class AIoADroppedItem* Drop);

	/** Neither dead nor out of the game: may throw things. */
	bool CanDropItems() const;

	/** Station within reach of this player for taking from it or crafting into it. */
	bool IsStationInReach(const class AIoACraftingStation* Station) const;

	UFUNCTION(Server, Reliable)
	void Server_Equip(UIoAItemData* Item, int32 Index);

	UFUNCTION(Server, Reliable)
	void Server_Repair(EIoAEquipSlot Slot, int32 Index, UIoAItemData* Item, class AIoACraftingStation* Station);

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

	UFUNCTION(Server, Reliable)
	void Server_ChooseBody(UIoABodyData* Body);

	class UIoAProfileSubsystem* Profiles() const;

	/** Server: becomes this character (its bag, clothes, progress) and moves to where it stood in this world. */
	void ApplyCharacter(const FString& Id, const FIoAPlayerSave& Data);

	/** A guest's machine sends its own character to the host. */
	void UploadLocalCharacter();

	UFUNCTION(Server, Reliable)
	void Server_UploadCharacter(const FString& Id, const FIoAPlayerSave& Data);

	/** Writes this machine's character file from the replicated state. */
	void SaveLocalCharacter();

	/** Shows the main menu with this pawn as the character preview. */
	void EnterMenu(APlayerController* PC);

	void OnEscapePressed();

	void OnTechTreeClosePressed();

	void OpenChest(class AIoAChest* Chest);

	UFUNCTION(Server, Reliable)
	void Server_UseBed(class AIoABed* Bed);

	UFUNCTION(Server, Reliable)
	void Server_FillFromCollector(class AIoARainCollector* Collector);

	/** Drops the anchor, or winds it up. */
	UFUNCTION(Server, Reliable)
	void Server_UseAnchor(class AIoABoatAnchor* Anchor);

	/** Puts the bag's raw hides in the tannery to cure. */
	UFUNCTION(Server, Reliable)
	void Server_UseTannery(class AIoATannery* Tannery, int32 Count);

	UFUNCTION(Server, Reliable)
	void Server_Drink(UIoAItemData* Item);

	UFUNCTION(Server, Reliable)
	void Server_Board(class AIoABoat* Boat);

	UFUNCTION(Server, Reliable)
	void Server_UpgradeBoat(class AIoABoat* Boat);

	UFUNCTION(Server, Reliable)
	void Server_LeaveBoat();

	/** Server: a hammer blow lands on Boat's hull. */
	void RepairBoat(class AIoABoat* Boat);

	UFUNCTION(Server, Unreliable)
	void Server_BoatState(class AIoABoat* Boat, FIoABoatState State);

	UFUNCTION(Server, Reliable)
	void Server_Skin(class AIoAAnimal* Animal);

	UFUNCTION(Server, Reliable)
	void Server_ChestMove(class AIoAChest* Chest, UIoAItemData* Item, int32 Count, bool bFromChest, int32 Index);

	UPROPERTY(Transient)
	TObjectPtr<class UIoAChestWidget> ChestScreen = nullptr;

	/** The screen currently in front (closed first by ESC). */
	TWeakObjectPtr<UIoAScreenWidget> OpenScreen;

	UPROPERTY(Transient)
	TObjectPtr<class UInputComponent> EscapeInput = nullptr;

	UPROPERTY(Replicated)
	FString CharacterId;

	UPROPERTY(Transient)
	TObjectPtr<class UIoAMainMenuWidget> MainMenu = nullptr;

	FTimerHandle LocalSaveTimer;

	/** Server to the owning client: no character picked yet, show the character screen. */
	UFUNCTION(Client, Reliable)
	void Client_AskBody();

	UFUNCTION()
	void OnRep_BodyType();

	/** Puts BodyType's mesh and animation on the body and garment components. */
	void ApplyBody();

	UPROPERTY(ReplicatedUsing = OnRep_BodyType)
	TObjectPtr<UIoABodyData> BodyType = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UIoABodySelectWidget> BodySelectScreen = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<FIoAItemStack> Items;

	UPROPERTY(ReplicatedUsing = OnRep_Hotbar)
	TArray<TObjectPtr<UIoAItemData>> Hotbar;

	UPROPERTY(ReplicatedUsing = OnRep_Progress)
	int32 KnowledgePoints = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Progress)
	TArray<TObjectPtr<UIoARecipeData>> UnlockedRecipes;

	UPROPERTY(ReplicatedUsing = OnRep_Progress)
	TArray<int32> UnlockedTiers;

	/** Indexed by EIoAEquipSlot. */
	UPROPERTY(ReplicatedUsing = OnRep_Equipped)
	TArray<TObjectPtr<UIoAItemData>> Equipped;

	/** Durability used up of each equipped piece, same indices. */
	UPROPERTY(ReplicatedUsing = OnRep_Items)
	TArray<float> EquippedWear;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> TorsoSkinMaterial = nullptr;

	TSet<FName> AppliedMorphs;

	/** Server: applies this player's saved progress, once. */
	void RestoreSave();

	/** Server: the saved progress was applied once this pawn got its player. */
	bool bRestoredSave = false;

	float LastActionTime = -1000.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldComponent = nullptr;

	/** Puts a tool back in its carry grip after a swing that used another. */
	FTimerHandle GripTimer;

	/** Attaches HeldComponent to the right hand and offset for Tool: the swing grip while bUsing, else the carry grip. */
	void ApplyGrip(const UIoAItemData* Tool, bool bUsing);

	/** Every machine, each frame: keeps a two-handed tool in both fists (FIoABodyGrip::bFollowLeftHand). */
	void FollowLeftHand(float DeltaTime);

	/** HeldComponent follows both hands; its offset before the correction, and the correction (hand bone space). */
	bool bFollowLeftHand = false;
	/** The shaft goes through both fists whatever its angle (guard up). */
	bool bGuardGrip = false;
	FTransform FollowBase;
	float FollowWeight = 0.f;

	/** The draw animation being held (it loops until the string is let go). */
	TWeakObjectPtr<UAnimMontage> HeldDraw;

	/** Server: no tool swing starts before this time (combo recovery, being hit). */
	float SwingReadyTime = -1000.f;

	/** Server: index in the held weapon's AttackCombo of the last swing, and until when a press continues it. */
	int32 ComboStep = 0;
	float ComboContinueUntil = -1000.f;

	/** Server: the weapon the combo belongs to (switching weapons starts over). */
	TWeakObjectPtr<const UIoAItemData> ComboTool;

	/** Server: the swing's hit on an animal, still to land. */
	FTimerHandle StrikeTimer;

	/** Server: a press kept for when the next swing is allowed. */
	FTimerHandle BufferedSwingTimer;

	/** The mannequin's own locomotion, restored when a tool with its own (HeldLocomotionAnim) is put away. */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> DefaultLocomotionAnim;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> LocalInput = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoAHudWidget> Hud = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<class UIoACombatFeedbackWidget> CombatFeedback = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoAInventoryWidget> InventoryScreen = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoACraftingWidget> CraftingScreen = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoATechTreeWidget> TechTreeScreen = nullptr;
};
