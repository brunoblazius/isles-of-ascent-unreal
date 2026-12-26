#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoABuildComponent.generated.h"

class AController;
class AIoABuildPiece;
class AIoABuiltBoat;
class AIoADoor;
class APawn;
class UEnhancedInputComponent;
class UInputAction;
class UIoABuildMenuWidget;
class UIoAInventoryComponent;
class UIoARecipeData;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;
struct FInputActionValue;

/**
 * Building with the hammer: right click opens the build menu, the chosen piece follows the camera as a green/red
 * ghost snapped to a 2 m grid, the mouse wheel turns it and left click builds it (the server checks and pays).
 * Picking "Desmontar" turns left click into taking pieces down for a partial refund.
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoABuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoABuildComponent();

	/** Left click while building: place or take down. Returns true if building used the click. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool HandlePrimary();

	UFUNCTION(BlueprintCallable, Category = "Build")
	void Select(UIoARecipeData* Recipe);

	UFUNCTION(BlueprintCallable, Category = "Build")
	void SelectDemolish();

	UFUNCTION(BlueprintCallable, Category = "Build")
	void Cancel();

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsBuilding() const { return SelectedRecipe != nullptr || bDemolish; }

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsDemolishing() const { return bDemolish; }

	UFUNCTION(BlueprintPure, Category = "Build")
	UIoARecipeData* GetSelected() const { return SelectedRecipe; }

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsPlacementValid() const { return bValid; }
	/** Why the current placement is refused (empty when it is valid). */
	UFUNCTION(BlueprintPure, Category = "Build")
	FText GetBlockReason() const { return BlockReason; }
	/** Name of the piece that would be taken down, when demolishing. */
	UFUNCTION(BlueprintPure, Category = "Build")
	FText GetDemolishTarget() const;

	/** A built door the player is looking at, close enough to open with E. */
	AIoADoor* DoorInView() const;

	/** Asks the server to open or close this door (a climber pushing a trapdoor open). */
	void RequestToggle(AIoADoor* Door) { Server_ToggleDoor(Door); }

	/** E: opens or closes the door in view. Returns false if there is none. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool ToggleDoorInView();

	/** How close a door has to be to open it. */
	UPROPERTY(EditAnywhere, Category = "Build")
	float DoorRange = 300.f;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> BuildMenuAction = nullptr;

	/** Mouse wheel (Axis1D): turns the piece. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> RotateAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Build")
	TSubclassOf<UIoABuildMenuWidget> MenuClass;

	/** Translucent material with a "Color" vector parameter, used for the ghost. */
	UPROPERTY(EditAnywhere, Category = "Build")
	TObjectPtr<UMaterialInterface> GhostMaterial = nullptr;

	/** Farthest a piece can be placed from the player. */
	UPROPERTY(EditAnywhere, Category = "Build")
	float Reach = 700.f;

	UPROPERTY(EditAnywhere, Category = "Build")
	float GridSize = 200.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	void SetupLocalPlayer();
	void TeardownLocalPlayer();
	void OnMenuPressed();
	void OnRotate(const FInputActionValue& Value);

	UIoAInventoryComponent* GetInventory() const;
	bool HasBuildTool() const;

	/** The hammer, or nothing for pieces built from the crafting screen. */
	bool CanBuild(const UIoARecipeData* Recipe) const;

	/** Camera trace; false if it hits nothing in range. */
	bool TraceView(FHitResult& Hit) const;

	/**
	 * Where the selected piece would go in the world, snapped; sets Reason when it cannot go there.
	 * OutBoat: the built boat it would be fixed to (null on land, or when a hull square starts a new boat).
	 */
	bool ComputePlacement(const UIoARecipeData* Recipe, float InYaw, FTransform& Out, AIoABuiltBoat*& OutBoat, FText& Reason) const;

	/** ComputePlacement for the parts of a boat's hull and rig. */
	bool ComputeBoatPlacement(const UIoARecipeData* Recipe, float InYaw, const FHitResult& Hit, bool bHit, FTransform& Out, AIoABuiltBoat*& OutBoat, FText& Reason) const;

	/** Too far, taken, or not enough materials: the checks every piece goes through. */
	bool CheckPlacement(const UIoARecipeData* Recipe, const FTransform& Transform, FText& Reason) const;

	/** Where the view crosses the sea, unless land or a piece above the water is in the way. */
	bool SeaInView(const FHitResult& Hit, FVector& OutAt) const;

	/** How deep the sea is at Location, up to 3000. */
	float SeaDepth(const FVector& Location) const;

	/** Top of the highest floor piece (or the ground) under Location. */
	bool SurfaceBelow(const FVector& Location, float& OutZ) const;

	/** True if a built piece with the same snap already sits at this spot. */
	bool IsOccupied(const UIoARecipeData* Recipe, const FTransform& Transform) const;

	AIoABuildPiece* PieceInView() const;

	void UpdateGhost();
	void HideGhost();

	UFUNCTION(Server, Reliable)
	void Server_Place(UIoARecipeData* Recipe, FTransform Transform, AIoABuiltBoat* Boat);

	UFUNCTION(Server, Reliable)
	void Server_Demolish(AIoABuildPiece* Piece);

	UFUNCTION(Server, Reliable)
	void Server_ToggleDoor(AIoADoor* Door);

	UPROPERTY(Transient)
	TObjectPtr<UIoARecipeData> SelectedRecipe = nullptr;

	bool bDemolish = false;
	float Yaw = 0.f;
	bool bValid = false;
	FText BlockReason;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Ghost = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UIoABuildMenuWidget> Menu = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> LocalInput = nullptr;
};
