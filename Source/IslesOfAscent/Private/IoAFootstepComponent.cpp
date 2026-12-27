#include "IoAFootstepComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "IoABuildPiece.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<int32> CVarStepLog(TEXT("IoA.StepLog"), 0, TEXT("1: writes every footstep to the log (tests)."));

	/** A foot has to swing at least this far down (cm) and end this near the ground for a step. */
	constexpr float MinSwing = 4.f;
	constexpr float GroundSlack = 5.f;

	/** How far one step goes (cm) at a speed, measured on the walking and running animations. */
	float StrideAt(float Speed)
	{
		return 25.f + 0.25f * Speed;
	}
}

UIoAFootstepComponent::UIoAFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the bodies are posed.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	Feet[0].Bone = TEXT("foot_l");
	Feet[1].Bone = TEXT("foot_r");
	static ConstructorHelpers::FObjectFinder<UIoAFootstepData> Default(TEXT("/Game/IoA/Audio/Passos/DA_Passos.DA_Passos"));
	Data = Default.Object;
}

bool UIoAFootstepComponent::HasLanded(FFoot& Foot, float Height, float DeltaTime) const
{
	// Lowest the foot goes, forgotten slowly: slopes and other animations move it.
	Foot.Ground = FMath::Min(Height, Foot.Ground + 6.f * DeltaTime);
	Foot.Highest = FMath::Max(Foot.Highest, Height);
	const bool bStopped = Height > Foot.Last - 12.f * DeltaTime;
	Foot.Last = Height;
	if (bStopped && Foot.Highest - Height > MinSwing && Height - Foot.Ground < GroundSlack)
	{
		Foot.Highest = Height;
		return true;
	}
	return false;
}

void UIoAFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement || !Body || !Data || DeltaTime <= 0.f)
	{
		return;
	}
	const float Speed = Character->GetVelocity().Size2D();
	const bool bRun = Speed >= Data->RunSpeed;
	if (!Movement->IsMovingOnGround())
	{
		bWasFalling = Movement->IsFalling();
		bFresh = true;
		return;
	}
	if (bWasFalling)
	{
		bWasFalling = false;
		PlayStep(*Character, false, Data->LandVolume, 0.88f);
	}
	const float Base = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Speed < 40.f || bFresh)
	{
		// Standing (or just back on the ground): start watching from here.
		for (FFoot& Foot : Feet)
		{
			Foot.Last = Foot.Highest = Foot.Ground = Body->GetSocketLocation(Foot.Bone).Z - Base;
		}
		Travelled = 0.f;
		bFresh = false;
		return;
	}

	Travelled += Speed * DeltaTime;
	const float Stride = StrideAt(Speed);
	bool bStep = false;
	if (Body->WasRecentlyRendered(0.2f))
	{
		for (FFoot& Foot : Feet)
		{
			bStep |= HasLanded(Foot, Body->GetSocketLocation(Foot.Bone).Z - Base, DeltaTime);
		}
		// On slopes the feet reach for the ground: both may settle at once, or one hardly swing.
		bStep = (bStep && Travelled >= Stride * 0.6f) || Travelled >= Stride * 1.4f;
	}
	else
	{
		bStep = Travelled >= Stride;
	}
	if (bStep)
	{
		Travelled = 0.f;
		PlayStep(*Character, bRun, FMath::GetMappedRangeValueClamped(FVector2D(100.f, 500.f), FVector2D(Data->WalkVolume, Data->RunVolume), Speed), 1.f);
	}
}

EPhysicalSurface UIoAFootstepComponent::SurfaceBelow(const ACharacter& Character) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAFootstep), false, &Character);
	Params.bReturnPhysicalMaterial = true;
	const FVector From = Character.GetActorLocation();
	const float Down = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 60.f;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(0.f, 0.f, Down), ECC_Pawn, Params))
	{
		return Data->OtherSurface;
	}
	if (Cast<AIoABuildPiece>(Hit.GetActor()))
	{
		return Data->BuiltSurface;
	}
	const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
	return Surface == SurfaceType_Default ? Data->OtherSurface.GetValue() : Surface;
}

void UIoAFootstepComponent::PlayStep(const ACharacter& Character, bool bRun, float Volume, float Pitch)
{
	const EPhysicalSurface Surface = SurfaceBelow(Character);
	const FIoAStepSounds* Sounds = Data->Surfaces.Find(Surface);
	if (!Sounds)
	{
		return;
	}
	const TArray<TObjectPtr<USoundBase>>& List = bRun && !Sounds->Run.IsEmpty() ? Sounds->Run : Sounds->Walk;
	if (List.IsEmpty())
	{
		return;
	}
	int32 Pick = FMath::RandHelper(List.Num());
	if (List[Pick] == LastSound.Get())
	{
		Pick = (Pick + 1) % List.Num();
	}
	LastSound = List[Pick];
	const FVector At = Character.GetActorLocation() - FVector(0.f, 0.f, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UGameplayStatics::PlaySoundAtLocation(this, List[Pick], At, Volume * Sounds->Volume,
		Pitch * FMath::FRandRange(1.f - Data->PitchVariation, 1.f + Data->PitchVariation), 0.f, Data->Attenuation);
	if (CVarStepLog.GetValueOnGameThread() > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("IoAStep %s t=%.2f surface=%d run=%d vol=%.2f seen=%d %s"), *Character.GetName(), GetWorld()->GetTimeSeconds(),
			static_cast<int32>(Surface), bRun ? 1 : 0, Volume, Body->WasRecentlyRendered(0.2f) ? 1 : 0, *GetNameSafe(List[Pick]));
	}
}
