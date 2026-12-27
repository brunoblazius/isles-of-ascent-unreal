#include "IoAGrassBend.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

namespace
{
	TAutoConsoleVariable<int32> CVarGrassBend(TEXT("IoA.GrassBend"), 1, TEXT("0: the grass ignores whoever walks through it."));

	/** As many as the materials read (Pe0 to Pe3). */
	constexpr int32 MaxWalkers = 4;
	/** Farther from the camera than this (cm) nobody would see it. */
	constexpr float MaxDistance = 3500.f;
	/** The grass leans within this much more than the character's own width (cm). */
	constexpr float Reach = 35.f;

	const FName Slots[MaxWalkers] = {TEXT("Pe0"), TEXT("Pe1"), TEXT("Pe2"), TEXT("Pe3")};
}

bool UIoAGrassBend::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UIoAGrassBend::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UIoAGrassBend::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	// The grass materials refer to it too, so it is always in a packaged game.
	Parameters = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/IoA/Materials/MPC_Grama.MPC_Grama"));
}

TStatId UIoAGrassBend::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UIoAGrassBend, STATGROUP_Tickables);
}

void UIoAGrassBend::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!Parameters || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	struct FWalker
	{
		FLinearColor Foot;
		double Distance;
	};
	TArray<FWalker, TInlineAllocator<16>> Walkers;
	if (CVarGrassBend.GetValueOnGameThread() > 0)
	{
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			const UCapsuleComponent* Capsule = It->GetCapsuleComponent();
			const double Distance = FVector::DistSquared(Eye, It->GetActorLocation());
			if (Capsule && !It->IsHidden() && Distance < FMath::Square(MaxDistance))
			{
				const FVector Foot = It->GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
				Walkers.Add({FLinearColor(Foot.X, Foot.Y, Foot.Z, Capsule->GetScaledCapsuleRadius() + Reach), Distance});
			}
		}
		Walkers.Sort([](const FWalker& A, const FWalker& B) { return A.Distance < B.Distance; });
	}
	const int32 Count = FMath::Min(Walkers.Num(), MaxWalkers);
	for (int32 Index = 0; Index < FMath::Max(Count, LastCount); ++Index)
	{
		// A radius of 0 bends nothing.
		UKismetMaterialLibrary::SetVectorParameterValue(World, Parameters, Slots[Index], Index < Count ? Walkers[Index].Foot : FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
	LastCount = Count;
}
