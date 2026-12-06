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

	/** In the hand, opens the build menu (right click) and places pieces (left click). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tool", meta = (EditCondition = "EquipSlot == EIoAEquipSlot::Hand"))
	bool bIsBuildTool = false;

	/** A station kit made at a workbench: clicking it in the bag places it with this recipe (whose cost is the kit itself). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<class UIoARecipeData> PlaceRecipe = nullptr;

	bool IsWearable() const { return EquipSlot != EIoAEquipSlot::None && EquipSlot != EIoAEquipSlot::Count; }

	/** The garment mesh for Body (EquipMesh when it has no variant of its own). */
	USkeletalMesh* MeshFor(const UIoABodyData* Body) const
	{
		const TObjectPtr<USkeletalMesh>* Variant = Body ? BodyMeshes.Find(const_cast<UIoABodyData*>(Body)) : nullptr;
		return Variant ? Variant->Get() : EquipMesh.Get();
	}
};
