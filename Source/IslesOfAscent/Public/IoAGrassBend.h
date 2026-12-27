#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IoAGrassBend.generated.h"

class UMaterialParameterCollection;

/**
 * Tells the grass materials who is walking through them: each frame it writes the feet of the characters nearest to the
 * camera (players and animals) to MPC_Grama, and the grass leans away from them. Only looks; runs on every machine with a screen.
 */
UCLASS()
class ISLESOFASCENT_API UIoAGrassBend : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> Parameters;

	/** Walkers written last frame, to clear the slots nobody uses any more. */
	int32 LastCount = 0;
};
