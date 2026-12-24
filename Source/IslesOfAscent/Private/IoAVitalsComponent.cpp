#include "IoAVitalsComponent.h"

#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "IoABed.h"
#include "IoADeathWidget.h"
#include "IoAInventoryComponent.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** A free spot on the ground near Base (stepping around in a ring when others stand there). */
	FVector GroundSpotNear(const UWorld* World, const FVector& Base, const AActor* Who, float Ring)
	{
		const ACharacter* Character = Cast<ACharacter>(Who);
		const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.f;
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(Who);
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const FVector Spot = Base + FRotator(0.f, 45.f * Step, 0.f).RotateVector(FVector(Ring, 0.f, 0.f));
			FHitResult Ground;
			// Start just above the spot, so a roof built over it is not mistaken for the ground.
			if (World->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 120.f), Spot - FVector(0.f, 0.f, 2000.f), ECC_Visibility, Params))
			{
				const FVector Feet = Ground.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 5.f);
				if (!World->OverlapAnyTestByChannel(Feet, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.f, HalfHeight - 5.f), Params))
				{
					return Feet;
				}
			}
		}
		return Base + FVector(0.f, 0.f, HalfHeight + 50.f);
	}
}

UIoAVitalsComponent::UIoAVitalsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	SetIsReplicatedByDefault(true);
}

void UIoAVitalsComponent::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	Breath = MaxBreath;
	Thirst = MaxThirst;
	Hunger = MaxHunger;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && GetOwner()->HasAuthority())
	{
		Character->LandedDelegate.AddDynamic(this, &UIoAVitalsComponent::OnLanded);
	}
}

void UIoAVitalsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (DeathScreen)
	{
		DeathScreen->RemoveFromParent();
		DeathScreen = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool UIoAVitalsComponent::HeadUnderwater() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	// Swimming with the whole capsule in the water volume: the head is under.
	return Movement && Movement->IsSwimming() && Movement->ImmersionDepth() >= 0.97f;
}

void UIoAVitalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !GetOwner()->HasAuthority() || bDead)
	{
		return;
	}
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (Movement && Movement->IsFalling())
	{
		FallSpeed = FMath::Max(FallSpeed, -Movement->Velocity.Z);
	}
	else if (Movement && !Movement->IsFalling() && !Movement->IsMovingOnGround())
	{
		FallSpeed = 0.f; // swimming or flying: no fall to land from
	}

	bUnderwater = HeadUnderwater();
	if (bUnderwater)
	{
		Breath = FMath::Max(0.f, Breath - DeltaTime);
		if (Breath <= 0.f)
		{
			ApplyDamage(DrownDamagePerSecond * DeltaTime);
		}
	}
	else
	{
		Breath = FMath::Min(MaxBreath, Breath + DeltaTime * 4.f);
		if (Thirst > 0.f && Hunger > 0.f)
		{
			Health = FMath::Min(MaxHealth, Health + HealthRegenPerSecond * DeltaTime);
		}
	}

	Thirst = FMath::Max(0.f, Thirst - MaxThirst / (ThirstMinutes * 60.f) * DeltaTime);
	if (Thirst <= 0.f)
	{
		ApplyDamage(ThirstDamagePerSecond * DeltaTime);
	}

	Hunger = FMath::Max(0.f, Hunger - MaxHunger / (HungerMinutes * 60.f) * DeltaTime);
	if (Hunger <= 0.f)
	{
		ApplyDamage(HungerDamagePerSecond * DeltaTime);
	}
}

void UIoAVitalsComponent::Eat(float Amount)
{
	if (!bDead)
	{
		Hunger = FMath::Min(MaxHunger, Hunger + Amount);
	}
}

void UIoAVitalsComponent::RestoreHunger(float Value)
{
	Hunger = Value < 0.f ? MaxHunger : FMath::Clamp(Value, 0.f, MaxHunger);
}

void UIoAVitalsComponent::Drink(float Amount)
{
	if (!bDead)
	{
		Thirst = FMath::Min(MaxThirst, Thirst + Amount);
	}
}

void UIoAVitalsComponent::RestoreThirst(float Value)
{
	Thirst = Value < 0.f ? MaxThirst : FMath::Clamp(Value, 0.f, MaxThirst);
}

namespace
{
	// Tests: IoA.Hunger 20 sets every player's hunger (server).
	FAutoConsoleCommandWithWorldAndArgs GHungerCommand(
		TEXT("IoA.Hunger"),
		TEXT("IoA.Hunger <0-100>: sets every player's hunger, 0 = starving (server, tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() == 0)
			{
				return;
			}
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				if (UIoAVitalsComponent* Vitals = It->FindComponentByClass<UIoAVitalsComponent>(); Vitals && It->HasAuthority())
				{
					Vitals->RestoreHunger(FMath::Max(0.f, FCString::Atof(*Args[0])));
				}
			}
		}));

	// Tests: IoA.Thirst 20 sets every player's thirst (server).
	FAutoConsoleCommandWithWorldAndArgs GThirstCommand(
		TEXT("IoA.Thirst"),
		TEXT("IoA.Thirst <0-100>: sets every player's thirst (server, tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() == 0)
			{
				return;
			}
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				if (UIoAVitalsComponent* Vitals = It->FindComponentByClass<UIoAVitalsComponent>(); Vitals && It->HasAuthority())
				{
					Vitals->RestoreThirst(FCString::Atof(*Args[0]));
				}
			}
		}));
}

void UIoAVitalsComponent::OnLanded(const FHitResult& Hit)
{
	// Landing in water is safe; on ground the damage grows with the impact speed.
	const float Speed = FallSpeed;
	FallSpeed = 0.f;
	if (Speed > SafeFallSpeed)
	{
		ApplyDamage(MaxHealth * FMath::Clamp((Speed - SafeFallSpeed) / (DeadlyFallSpeed - SafeFallSpeed), 0.f, 1.f));
	}
}

void UIoAVitalsComponent::ApplyDamage(float Amount)
{
	if (!GetOwner()->HasAuthority() || bDead || Amount <= 0.f)
	{
		return;
	}
	Health = FMath::Max(0.f, Health - Amount);
	if (Health <= 0.f)
	{
		Die();
	}
}

void UIoAVitalsComponent::TakeBlow(float Amount, const AActor* Attacker)
{
	if (!GetOwner()->HasAuthority() || bDead || Amount <= 0.f)
	{
		return;
	}
	UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	ApplyDamage(Amount * (1.f - (Inv ? Inv->GetBlowProtection() : 0.f)));
	if (bDead)
	{
		return;
	}
	if (Inv)
	{
		Inv->CancelAttack(HitStun);
	}
	// Away from the attacker, with a little lift so ground friction does not swallow the shove at once.
	FVector Push = FVector::ZeroVector;
	if (Attacker)
	{
		Push = (GetOwner()->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D() * HitKnockback;
		Push.Z = HitKnockback * 0.35f;
	}
	Multicast_Flinch(Push);
}

void UIoAVitalsComponent::Multicast_Flinch_Implementation(FVector Push)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || bDead)
	{
		return;
	}
	UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	const UIoAItemData* Tool = Inv ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
	if (UAnimMontage* Montage = Tool && Tool->HitReactMontage ? Tool->HitReactMontage.Get() : HitMontage.Get())
	{
		Character->PlayAnimMontage(Montage);
	}
	if (Inv)
	{
		Inv->RestoreCarryGrip();
	}
	// The server and the owning client both move the pawn, so the shove is applied on both (no correction snap).
	if (!Push.IsNearlyZero() && (Character->HasAuthority() || Character->IsLocallyControlled()))
	{
		Character->LaunchCharacter(Push, true, true);
	}
}

void UIoAVitalsComponent::Die()
{
	bDead = true;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->GetCharacterMovement()->DisableMovement();
	}
	OnRep_Dead();
}

void UIoAVitalsComponent::OnRep_Dead()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	if (!PC || !PC->IsLocalController() || !Inv)
	{
		return;
	}
	if (bDead && !DeathScreen)
	{
		DeathScreen = CreateWidget<UIoADeathWidget>(PC, UIoADeathWidget::StaticClass());
		DeathScreen->Init(Inv);
		DeathScreen->SetVitals(this);
		DeathScreen->AddToViewport(50);
	}
	if (DeathScreen && DeathScreen->IsOpen() != bDead)
	{
		Inv->ToggleScreen(DeathScreen);
	}
}

void UIoAVitalsComponent::SetBed(const FVector& Location)
{
	bHasBed = true;
	BedLocation = Location;
}

void UIoAVitalsComponent::RestoreBed(bool bInHasBed, const FVector& Location)
{
	bHasBed = bInHasBed;
	BedLocation = Location;
}

void UIoAVitalsComponent::RequestRespawn()
{
	Server_Respawn();
}

void UIoAVitalsComponent::Server_Respawn_Implementation()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!bDead || !Character)
	{
		return;
	}
	// The bed still standing where it was chosen, else beside the player start.
	FVector Base = FVector::ZeroVector;
	bool bFound = false;
	if (bHasBed)
	{
		for (TActorIterator<AIoABed> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist(It->GetActorLocation(), BedLocation) < 150.f)
			{
				Base = It->GetActorLocation();
				bFound = true;
				break;
			}
		}
		bHasBed = bFound;
	}
	if (!bFound)
	{
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Base = It->GetActorLocation();
			break;
		}
	}
	Character->SetActorLocation(GroundSpotNear(GetWorld(), Base, Character, bFound ? 120.f : 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Health = MaxHealth;
	Breath = MaxBreath;
	Thirst = FMath::Max(Thirst, MaxThirst * 0.5f);
	Hunger = FMath::Max(Hunger, MaxHunger * 0.5f);
	FallSpeed = 0.f;
	bDead = false;
	OnRep_Dead();
}

void UIoAVitalsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UIoAVitalsComponent, Health, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAVitalsComponent, Breath, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAVitalsComponent, Thirst, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAVitalsComponent, Hunger, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAVitalsComponent, bUnderwater, COND_OwnerOnly);
	DOREPLIFETIME(UIoAVitalsComponent, bDead);
}
