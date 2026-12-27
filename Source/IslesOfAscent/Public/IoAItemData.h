#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoABodyData.h"
#include "IoAItemData.generated.h"

class UAnimMontage;
class USkeletalMesh;
class UStaticMesh;
class UTexture2D;
class UIoAItemData;

/** Body slots a wearable item can occupy. Order matches the equipment array. */
UENUM(BlueprintType)
enum class EIoAEquipSlot : uint8
{
	None,
	Torso,
	Legs,
	Feet,
	Head,
	Hands,
	Belt,
	/** Held tool (axe, pickaxe). */
	Hand,
	Count UMETA(Hidden)
};
ENUM_RANGE_BY_FIRST_AND_LAST(EIoAEquipSlot, EIoAEquipSlot::Torso, EIoAEquipSlot::Hand);

/** Tab an item is listed under in the crafting screen. */
UENUM(BlueprintType)
enum class EIoAItemCategory : uint8
{
	Material,
	Tool,
	Clothing,
	/** Construction pieces and stations (tech tree section only). */
	Building
};

USTRUCT(BlueprintType)
struct FIoAItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<UIoAItemData> Item = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = 1))
	int32 Count = 1;

	/** Durability used up (0 = new). Only on things that wear out, which never stack. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	float Wear = 0.f;
};

/** One swing of a weapon's combo. */
USTRUCT(BlueprintType)
struct FIoAAttackStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	/** Seconds into the montage when the weapon connects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = 0))
	float ImpactTime = 0.45f;

	/** Multiplies the weapon's AttackDamage (a finisher hits harder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = 0))
	float DamageScale = 1.f;
};

/**
 * One kind of item (resource, tool, clothing piece). New items are new assets of this class;
 * no code changes are needed to add them.
 */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoAItemData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EIoAItemCategory ItemCategory = EIoAItemCategory::Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (ClampMin = 1))
	int32 MaxStack = 50;

	/** Uses it lasts (0 = never wears out). At the end it breaks and is gone. A tool loses 1 per blow, piece, shot or fish. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = 0))
	float MaxDurability = 0.f;

	/** Clothing: durability lost with each blow taken while worn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = 0))
	float WearPerBlow = 0.f;

	/** Clothing: durability lost per minute out in the full cold of the night or in the rain. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = 0))
	float WearPerExposedMinute = 0.f;

	bool WearsOut() const { return MaxDurability > 0.f; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip")
	EIoAEquipSlot EquipSlot = EIoAEquipSlot::None;

	/** Garment mesh on the base body skeleton, shown on the matching Gear_* component. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None"))
	TObjectPtr<USkeletalMesh> EquipMesh = nullptr;

	/** The same garment made for other bodies (each on its own skeleton); bodies not listed wear EquipMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None"))
	TMap<TObjectPtr<UIoABodyData>, TObjectPtr<USkeletalMesh>> BodyMeshes;

	/** Body morph target that tucks the skin under this garment (e.g. Fit_Torso_Pano). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None"))
	FName BodyMorph;

	/** Hide the body's torso-core material section while worn (skin that would poke through). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None"))
	bool bHidesTorsoSkin = false;

	/** Armour: share (0..1) of a blow's damage this piece stops while worn. Pieces add up; falls, drowning, hunger and thirst ignore it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None", ClampMin = 0, ClampMax = 1))
	float BlowProtection = 0.f;

	/** Clothing: share (0..1) of the cold this piece keeps off while worn. Pieces add up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equip", meta = (EditCondition = "EquipSlot != EIoAEquipSlot::None", ClampMin = 0, ClampMax = 1))
	float ColdProtection = 0.f;

	/** Mesh held in the right hand while a Hand-slot item is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TObjectPtr<UStaticMesh> HeldMesh = nullptr;

	/** Placement of HeldMesh relative to the hand bone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	FTransform HoldOffset;

	/** Played when this tool is used on a resource that requires it (chop, mine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TObjectPtr<UAnimMontage> UseMontage = nullptr;

	/** While UseMontage plays, HeldMesh sits at UseHoldOffset instead (a spear gripped in both hands to thrust). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bUseHoldWhenUsing = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "bUseHoldWhenUsing"))
	FTransform UseHoldOffset;

	/** HeldMesh rides on the visible body's hand, so it sits in the fingers the player sees: at CarryHoldOffset for idle,
	 *  walk and run, and at UseHoldOffset (if bUseHoldWhenUsing) while UseMontage plays. HoldOffset is then unused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bCarryOnBodyHand = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "bCarryOnBodyHand"))
	FTransform CarryHoldOffset;

	/** While held, the body's hands follow the animation (fingers close on the shaft) instead of the fixed fists. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bAnimatedHands = false;

	/** Locomotion (idle, walk, run) of the hidden mannequin while held, e.g. holding a spear; none keeps the default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TSubclassOf<UAnimInstance> HeldLocomotionAnim;

	/** Damage a swing does to an animal in front (0: this tool does not hurt animals). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand", ClampMin = 0))
	float AttackDamage = 0.f;

	/** How far a swing reaches an animal (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand", ClampMin = 0))
	float AttackReach = 200.f;

	/**
	 * Swings in order: pressing again before one ends (plus ComboGrace) goes on to the next, then back to the first.
	 * Empty: every swing is UseMontage.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TArray<FIoAAttackStep> AttackCombo;

	/** Seconds after a combo swing ends in which the next press still continues the combo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand", ClampMin = 0))
	float ComboGrace = 0.35f;

	/** Played instead of the body's flinch when the holder is hurt (a spear-ready recoil). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TObjectPtr<UAnimMontage> HitReactMontage = nullptr;

	/** A weapon or tool that can be raised to block blows (not a bow, a rod, food, or the hammer, whose button opens the build menu). */
	bool CanGuard() const
	{
		return EquipSlot == EIoAEquipSlot::Hand && HeldMesh && !IsConsumable() && !IsRangedWeapon() && !bIsFishingRod && !bIsBuildTool;
	}

	/** UseMontage or one of the combo's swings. */
	bool IsUseMontage(const UAnimMontage* Montage) const
	{
		return Montage && (Montage == UseMontage || AttackCombo.ContainsByPredicate([Montage](const FIoAAttackStep& Step) { return Step.Montage == Montage; }));
	}

	/** A bow: hold the click to draw (aiming over the shoulder), let go to shoot one AmmoItem. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TObjectPtr<UIoAItemData> AmmoItem = nullptr;

	/** Damage of a shot at full draw (a quick shot does less, down to MinDrawFraction of it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr", ClampMin = 0))
	float RangedDamage = 35.f;

	/** Seconds to reach full draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr", ClampMin = 0.05))
	float DrawTime = 0.9f;

	/** Arrow speed at full draw (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr", ClampMin = 100))
	float ShotSpeed = 5000.f;

	/** Letting go before this share of DrawTime does not shoot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr", ClampMin = 0, ClampMax = 1))
	float MinDrawFraction = 0.3f;

	/** Played (upper body) when the draw starts and when the arrow leaves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	TObjectPtr<UAnimMontage> DrawMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	TObjectPtr<UAnimMontage> ShootMontage = nullptr;

	/** Locomotion while drawing (aim walk); none keeps HeldLocomotionAnim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	TSubclassOf<UAnimInstance> AimLocomotionAnim;

	/** Shown instead of HeldMesh while the string is pulled: the bow alone, its string drawn apart up to the hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	TObjectPtr<UStaticMesh> StringlessMesh = nullptr;

	/** A piece of string 100 cm long along +X, stretched from each end of the bow to the hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	TObjectPtr<UStaticMesh> StringMesh = nullptr;

	/** Where the string is tied, on the bow's mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	FVector StringTop = FVector(-18.5f, 0.f, 65.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "AmmoItem != nullptr"))
	FVector StringBottom = FVector(-18.5f, 0.f, -65.f);

	/** How much the limbs bend at full draw (0 = rigid). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = 0, ClampMax = 1))
	float LimbFlex = 0.3f;

	/** HeldMesh goes in the left hand (a bow); the right hand is free to pull the string. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bHoldInLeftHand = false;

	/** Ammo: the mesh that flies and sticks where it lands (+X forward, tip at the front). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	TObjectPtr<UStaticMesh> ProjectileMesh = nullptr;

	/** Ammo: chance (0..1) it breaks when it hits an animal instead of staying to be picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = 0, ClampMax = 1))
	float BreakChance = 0.3f;

	bool IsRangedWeapon() const { return AmmoItem != nullptr; }

	/** A fishing rod: a click casts the line onto the sea, and another lands the fish when it bites. StringMesh is the line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bIsFishingRod = false;

	/** Where the line leaves the rod, on HeldMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	FVector RodTip = FVector(0.f, 0.f, 170.f);

	/** How far it casts (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 200))
	float CastRange = 1100.f;

	/** Seconds until a fish bites, at least and at most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 0.5))
	float BiteMinSeconds = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 0.5))
	float BiteMaxSeconds = 14.f;

	/** Seconds the fish stays on the hook. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 0.3))
	float BiteWindow = 1.6f;

	/** What bites. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<UIoAItemData> Catch = nullptr;

	/** What may bite instead where the sea is at least DeepWater deep. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<UIoAItemData> DeepCatch = nullptr;

	/** Depth DeepCatch needs (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 0))
	float DeepWater = 300.f;

	/** Chance (0..1) of DeepCatch in deep water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod", ClampMin = 0, ClampMax = 1))
	float DeepChance = 0.4f;

	/** The float. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<UStaticMesh> FloatMesh = nullptr;

	/** The float landing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<class USoundBase> SplashSound = nullptr;

	/** A fish pulling the float under. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<class USoundBase> BiteSound = nullptr;

	/** The line leaving the water. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fishing", meta = (EditCondition = "bIsFishingRod"))
	TObjectPtr<class USoundBase> ReelSound = nullptr;

	/** This tool striking what it gathers (axe on a tree): one is picked each time, never the same twice in a row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	TArray<TObjectPtr<class USoundBase>> HarvestSounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand", ClampMin = 0))
	float HarvestSoundVolume = 1.f;

	/** Played where this item is gathered by hand or picked up from the ground; one at random. Empty = silent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Sound")
	TArray<TObjectPtr<class USoundBase>> GatherSounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Sound", meta = (ClampMin = 0))
	float GatherSoundVolume = 1.f;

	/** In the hand, opens the build menu (right click) and places pieces (left click). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bIsBuildTool = false;

	/** A station kit made at a workbench: clicking it in the bag places it with this recipe (whose cost is the kit itself). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<class UIoARecipeData> PlaceRecipe = nullptr;

	/** A drink: clicking it in the bag restores this much thirst. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drink", meta = (ClampMin = 0))
	float ThirstRestore = 0.f;

	/** Food: eating it restores this much hunger. An item can be both (a coconut). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Food", meta = (ClampMin = 0))
	float HungerRestore = 0.f;

	/** What stays in the bag after drinking or eating (the empty gourd). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drink")
	TObjectPtr<UIoAItemData> DrinkLeaves = nullptr;

	/** An empty container: a rain collector turns it into this item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drink")
	TObjectPtr<UIoAItemData> FillsInto = nullptr;

	bool IsDrink() const { return ThirstRestore > 0.f; }
	bool IsFood() const { return HungerRestore > 0.f; }
	/** Clicking it in the bag (or with it in the hand) uses it up. */
	bool IsConsumable() const { return IsDrink() || IsFood(); }

	bool IsWearable() const { return EquipSlot != EIoAEquipSlot::None && EquipSlot != EIoAEquipSlot::Count; }

	/** The garment mesh for Body (EquipMesh when it has no variant of its own). */
	USkeletalMesh* MeshFor(const UIoABodyData* Body) const
	{
		const TObjectPtr<USkeletalMesh>* Variant = Body ? BodyMeshes.Find(const_cast<UIoABodyData*>(Body)) : nullptr;
		return Variant ? Variant->Get() : EquipMesh.Get();
	}
};
