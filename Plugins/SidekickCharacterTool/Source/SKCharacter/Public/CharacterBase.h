// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "SKCharacterPreset.h"
#include "GameFramework/Character.h"
#include "CharacterBase.generated.h"

UCLASS(config=Game, BlueprintType)
class SKCHARACTER_API ASidekickCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ASidekickCharacter();

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Mesh", DisplayName="Sidekick Preset")
	USKCharacterPreset* SKPreset;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Destroyed() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
};
