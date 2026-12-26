#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoABuildPiece.generated.h"

class UIoARecipeData;
class UStaticMeshComponent;

/** Something a player built (wall, floor, workbench). Replicated; remembers its recipe for refunds and saving. */
UCLASS()
class ISLESOFASCENT_API AIoABuildPiece : public AActor
{
	GENERATED_BODY()

public:
	AIoABuildPiece();

	/** Server: sets the recipe (and its mesh, for plain pieces) right after spawning. */
	void Setup(UIoARecipeData* InRecipe);

	UIoARecipeData* GetRecipe() const { return Recipe; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Build")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** False for pieces placed by hand in the editor (they are not saved or demolished). */
	bool IsPlayerBuilt() const { return Recipe != nullptr; }

	/** Makes it able to move with a built boat (on every machine). */
	void RideBoat();

	virtual void OnRep_AttachmentReplication() override;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** On every machine, after the recipe (and its mesh) arrive or change. */
	virtual void OnRecipeApplied() {}

private:
	UFUNCTION()
	void OnRep_Recipe();

	/** Floors and stations keep the landscape grass from growing through them (on every machine). */
	void ClearGrass();

	UPROPERTY(ReplicatedUsing = OnRep_Recipe)
	TObjectPtr<UIoARecipeData> Recipe = nullptr;
};
