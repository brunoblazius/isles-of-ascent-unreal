#include "IoAAnimalSpawner.h"

#include "Components/BillboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "IoAAnimal.h"
#include "IoABuildPiece.h"
#include "TimerManager.h"

AIoAAnimalSpawner::AIoAAnimalSpawner()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon")))
	{
		Icon->SetupAttachment(RootComponent);
	}
#endif
}

void AIoAAnimalSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !AnimalClass)
	{
		return;
	}
	for (int32 i = 0; i < Count; ++i)
	{
		SpawnOne();
	}
}

void AIoAAnimalSpawner::SpawnOne()
{
	const AIoAAnimal* Defaults = AnimalClass->GetDefaultObject<AIoAAnimal>();
	const float HalfHeight = Defaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAAnimalSpawn), false, this);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FVector Spot = GetActorLocation() + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(0.f, Radius);
		FHitResult Hit;
		// Open ground above the beach only (not on buildings or in the sea).
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Spot + FVector(0.f, 0.f, 5000.f), Spot - FVector(0.f, 0.f, 5000.f), ECC_Visibility, Params)
			|| Hit.ImpactPoint.Z < 80.f || Hit.ImpactNormal.Z < 0.8f || !Hit.GetActor() || Cast<APawn>(Hit.GetActor()) || Hit.GetActor()->IsA(AIoABuildPiece::StaticClass()))
		{
			continue;
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		const FRotator Facing(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
		if (AIoAAnimal* Animal = GetWorld()->SpawnActor<AIoAAnimal>(AnimalClass, Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f), Facing, SpawnParams))
		{
			Animal->SetHome(Hit.ImpactPoint);
			Animal->OnDied.AddUObject(this, &AIoAAnimalSpawner::HandleDied);
			return;
		}
	}
}

void AIoAAnimalSpawner::HandleDied(AIoAAnimal* Animal)
{
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &AIoAAnimalSpawner::SpawnOne), FMath::Max(RespawnSeconds, 1.f), false);
}
