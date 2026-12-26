#include "IoAAnimal.h"

#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "IoAHitShake.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoAInventoryComponent.h"
#include "IoAVitalsComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	/** Ground lower than this is the beach or the sea: animals keep away from it. */
	constexpr float MinGroundZ = 80.f;
	constexpr float LookInterval = 0.25f;
}

AIoAAnimal::AIoAAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 42.f);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 300.f, 0.f);
	Movement->MaxWalkSpeed = WalkSpeed;
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AIoAAnimal::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	if (HasAuthority())
	{
		if (Home.IsZero())
		{
			Home = GetActorLocation();
		}
		StartRest();
	}
}

void AIoAAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !bDead)
	{
		ThinkServer(DeltaSeconds);
	}
	UpdateAnimation();
}

void AIoAAnimal::ThinkServer(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (FlutterLift > 0.f && GetCharacterMovement()->IsFalling())
	{
		// In the air: it glides on until it lands.
		return;
	}
	if (Now < OneShotUntil)
	{
		// Mid attack or flinch: stand.
		return;
	}

	// Who is around (a few times a second).
	if (Now >= NextLookTime)
	{
		NextLookTime = Now + LookInterval;
		const bool bHealthy = Health > MaxHealth * FleeHealthFraction;
		const bool bAngry = Now < AngryUntil && bHealthy;
		AActor* Near = NearestPlayer(bAngry ? NoticeRange * 3.f : NoticeRange);
		if (Near)
		{
			Threat = Near;
			if (bAngry)
			{
				if (Mood != EMood::Backoff)
				{
					Mood = EMood::Charge;
				}
			}
			else if (Mood != EMood::Flee && Mood != EMood::Warn)
			{
				// A new encounter: a bold one stands its ground and warns before charging; the rest run.
				bEating = false;
				if (bHealthy && FMath::FRand() < Aggression)
				{
					Mood = EMood::Warn;
					MoodUntil = Now + WarnTime;
				}
				else
				{
					Mood = EMood::Flee;
					MoodUntil = Now + 5.f;
				}
			}
		}
		else if (Mood == EMood::Charge || Mood == EMood::Backoff || Mood == EMood::Warn || (Mood == EMood::Flee && Now >= MoodUntil))
		{
			Threat.Reset();
			StartRest();
		}
	}

	switch (Mood)
	{
	case EMood::Rest:
		if (Now >= MoodUntil)
		{
			PickWanderPoint();
		}
		break;
	case EMood::Wander:
		if (FVector::Dist2D(GetActorLocation(), WanderPoint) < 90.f || Now >= MoodUntil)
		{
			StartRest();
		}
		else
		{
			MoveTowards(WanderPoint, WalkSpeed);
		}
		break;
	case EMood::Flee:
		if (const AActor* From = Threat.Get())
		{
			FVector Away = (GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D();
			// Running into the sea is no escape: bend back towards home when the ground ahead is too low.
			FVector Ground;
			if (!IsGoodGround(GetActorLocation() + Away * 300.f, Ground))
			{
				Away = (Away + (Home - GetActorLocation()).GetSafeNormal2D() * 1.5f).GetSafeNormal2D();
			}
			MoveTowards(GetActorLocation() + Away * 500.f, RunSpeed);
			TryFlutter(Away);
		}
		break;
	case EMood::Warn:
		if (const AActor* Target = Threat.Get())
		{
			// Stands facing the player; charges when the warning runs out or the player steps right up.
			const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, ToTarget.Rotation().Yaw, 0.f), DeltaSeconds, 8.f));
			if (Now >= MoodUntil || ToTarget.Size2D() < AttackRange * 1.5f)
			{
				Mood = EMood::Charge;
				AngryUntil = Now + 12.f;
			}
		}
		break;
	case EMood::Backoff:
		if (const AActor* From = Threat.Get())
		{
			// A few steps back after goring, then in again: the player's window to strike.
			if (Now >= MoodUntil)
			{
				Mood = EMood::Charge;
			}
			else
			{
				MoveTowards(GetActorLocation() + (GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D() * 300.f, WalkSpeed * 1.6f);
			}
		}
		break;
	case EMood::Charge:
		if (AActor* Victim = Threat.Get())
		{
			if (FVector::Dist2D(GetActorLocation(), Victim->GetActorLocation()) <= AttackRange)
			{
				if (Now - LastAttackTime >= AttackCooldown)
				{
					Attack(Victim);
				}
			}
			else
			{
				MoveTowards(Victim->GetActorLocation(), RunSpeed);
			}
		}
		break;
	}
}

void AIoAAnimal::PickWanderPoint()
{
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const FVector Candidate = Home + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(200.f, WanderRadius);
		FVector Ground;
		if (IsGoodGround(Candidate, Ground))
		{
			WanderPoint = Ground;
			Mood = EMood::Wander;
			MoodUntil = GetWorld()->GetTimeSeconds() + 20.f;
			bEating = false;
			return;
		}
	}
	StartRest();
}

void AIoAAnimal::StartRest()
{
	Mood = EMood::Rest;
	MoodUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(3.f, 9.f);
	bEating = FMath::FRand() < 0.5f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AIoAAnimal::MoveTowards(const FVector& Point, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const FVector Direction = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		AddMovementInput(Direction);
	}
}

void AIoAAnimal::TryFlutter(const FVector& Away)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Gravity = -GetCharacterMovement()->GetGravityZ();
	if (FlutterLift <= 0.f || Now < NextFlutterTime || Gravity <= 0.f || Away.IsNearlyZero())
	{
		return;
	}
	// Never out over the sea or down a cliff.
	const float AirTime = 2.f * FlutterLift / Gravity;
	FVector Ground;
	if (!IsGoodGround(GetActorLocation() + Away * FlutterSpeed * AirTime, Ground) || FMath::Abs(Ground.Z - GetActorLocation().Z) > 400.f)
	{
		NextFlutterTime = Now + 0.4f;
		return;
	}
	SetActorRotation(Away.Rotation());
	LaunchCharacter(Away * FlutterSpeed + FVector(0.f, 0.f, FlutterLift), true, true);
	NextFlutterTime = Now + AirTime + FlutterRest;
}

void AIoAAnimal::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (bDead)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
}

void AIoAAnimal::Attack(AActor* Victim)
{
	LastAttackTime = GetWorld()->GetTimeSeconds();
	const FVector ToVictim = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorRotation(ToVictim.Rotation());
	PlayOnce(AttackAnim);
	// After the gore it steps back before charging again (OneShotUntil now ends with the attack animation).
	Mood = EMood::Backoff;
	MoodUntil = FMath::Max(OneShotUntil, GetWorld()->GetTimeSeconds()) + BackoffTime;
	// The tusks land partway through; a victim who stepped away by then is missed.
	TWeakObjectPtr<AActor> WeakVictim = Victim;
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, WeakVictim]
	{
		AActor* Target = WeakVictim.Get();
		UIoAVitalsComponent* Vitals = Target ? Target->FindComponentByClass<UIoAVitalsComponent>() : nullptr;
		if (!bDead && Vitals && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= AttackRange * 1.3f)
		{
			Vitals->TakeBlow(AttackDamage, this);
		}
	}), FMath::Max(AttackImpactDelay, 0.01f), false);
}

void AIoAAnimal::TakeHit(float Damage, AActor* From, bool bHeavy)
{
	if (!HasAuthority() || bDead || Damage <= 0.f)
	{
		return;
	}
	Health = FMath::Max(0.f, Health - Damage);

	// The number pops where the weapon met the body: its near side, a little up.
	const FVector Away = From ? (GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	const FVector Where = GetActorLocation() - Away * GetCapsuleComponent()->GetScaledCapsuleRadius() + FVector(0.f, 0.f, 25.f);
	Multicast_Hit(Damage, Where, bHeavy, From);

	if (Health <= 0.f)
	{
		Die();
		return;
	}
	LaunchCharacter(Away * HitKnockback * (bHeavy ? 2.f : 1.f) + FVector(0.f, 0.f, bHeavy ? 120.f : 0.f), true, false);
	PlayOnce(HitAnim);
	Threat = From;
	bEating = false;
	if (FMath::FRand() < ChargeChance && Health > MaxHealth * FleeHealthFraction)
	{
		Mood = EMood::Charge;
		AngryUntil = GetWorld()->GetTimeSeconds() + 12.f;
	}
	else
	{
		Mood = EMood::Flee;
		MoodUntil = GetWorld()->GetTimeSeconds() + 6.f;
	}
}

void AIoAAnimal::Multicast_Hit_Implementation(float Damage, FVector_NetQuantize Where, bool bHeavy, AActor* Attacker)
{
	const float Now = GetWorld()->GetTimeSeconds();
	Popups.RemoveAll([Now](const FDamagePopup& Popup) { return Now - Popup.Born > 2.f; });
	Popups.Add({ Where, Damage, bHeavy, Now });
	ShowBarUntil = Now + BarShowTime;
	PlayHitSound(Where, bHeavy);

	if (HitFlashMaterial)
	{
		GetMesh()->SetOverlayMaterial(HitFlashMaterial);
		GetWorldTimerManager().SetTimer(FlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]
		{
			GetMesh()->SetOverlayMaterial(nullptr);
		}), bHeavy ? 0.16f : 0.1f, false);
	}

	const float Freeze = HitStop * (bHeavy ? 2.f : 1.f);
	FreezeAnimation(this, Freeze);
	FreezeAnimation(Attacker, Freeze);

	// The attacker's own camera kicks.
	const APawn* AttackerPawn = Cast<APawn>(Attacker);
	if (APlayerController* PC = AttackerPawn ? Cast<APlayerController>(AttackerPawn->GetController()) : nullptr; PC && PC->IsLocalController() && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraShake(UIoAHitShake::StaticClass(), bHeavy ? 1.8f : 1.f);
	}
}

void AIoAAnimal::PlayHitSound(const FVector& Where, bool bHeavy)
{
	const int32 Count = HitSounds.Num();
	if (Count == 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	int32 Pick = FMath::RandRange(0, Count - 1);
	if (Pick == LastHitSound)
	{
		Pick = (Pick + 1) % Count;
	}
	LastHitSound = Pick;
	if (USoundBase* Sound = HitSounds[Pick])
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, HitSoundVolume * (bHeavy ? HeavyHitVolume : 1.f) * FMath::FRandRange(0.9f, 1.f),
			HitSoundPitch * (bHeavy ? HeavyHitPitch : 1.f) * FMath::FRandRange(0.95f, 1.05f));
	}
}

void AIoAAnimal::FreezeAnimation(AActor* Who, float Seconds)
{
	const ACharacter* Character = Cast<ACharacter>(Who);
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body || Seconds <= 0.f)
	{
		return;
	}
	// Only the pose stops (movement and the server's simulation go on), so nothing has to be corrected over the network.
	Body->GlobalAnimRateScale = 0.f;
	TWeakObjectPtr<USkeletalMeshComponent> WeakMesh = Body;
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [WeakMesh]
	{
		if (WeakMesh.IsValid())
		{
			WeakMesh->GlobalAnimRateScale = 1.f;
		}
	}), Seconds, false);
}

void AIoAAnimal::Die()
{
	bDead = true;
	bEating = false;
	GetCharacterMovement()->StopMovementImmediately();
	if (!GetCharacterMovement()->IsFalling())
	{
		GetCharacterMovement()->DisableMovement();
	}
	// Players walk over the carcass.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	OnRep_Dead();
	SetLifeSpan(CarcassLifetime);
	OnDied.Broadcast(this);
}

void AIoAAnimal::OnRep_Dead()
{
	if (bDead)
	{
		// Shot in the air, it drops (Landed stops it); it does not glide.
		GetCharacterMovement()->GravityScale = 1.f;
	}
	if (bDead && DeathAnim)
	{
		// Stays on the last frame (lying on its side).
		GetMesh()->PlayAnimation(DeathAnim, false);
		CurrentLoop = nullptr;
		OneShotUntil = TNumericLimits<float>::Max();
	}
}

bool AIoAAnimal::Skin(UIoAInventoryComponent* Inventory)
{
	if (!HasAuthority() || !bDead || !Inventory || IsActorBeingDestroyed())
	{
		return false;
	}
	for (const FIoAItemStack& Stack : Loot)
	{
		if (Stack.Item && Stack.Count > 0)
		{
			Inventory->AddItemOrDrop(Stack.Item, Stack.Count);
		}
	}
	Destroy();
	return true;
}

AActor* AIoAAnimal::NearestPlayer(float Range) const
{
	AActor* Best = nullptr;
	float BestDistance = Range;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UIoAVitalsComponent* Vitals = It->FindComponentByClass<UIoAVitalsComponent>();
		if (!Vitals || Vitals->IsDead())
		{
			continue;
		}
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (Distance < BestDistance)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool AIoAAnimal::IsGoodGround(const FVector& Point, FVector& OutGround) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAAnimalGround), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.f, 0.f, 3000.f), Point - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
	{
		return false;
	}
	OutGround = Hit.ImpactPoint;
	return Hit.ImpactPoint.Z > MinGroundZ && Hit.ImpactNormal.Z > 0.75f;
}

void AIoAAnimal::PlayOnce(UAnimSequence* Anim)
{
	if (Anim)
	{
		Multicast_PlayOnce(Anim);
	}
}

void AIoAAnimal::Multicast_PlayOnce_Implementation(UAnimSequence* Anim)
{
	if (bDead || !Anim)
	{
		return;
	}
	GetMesh()->PlayAnimation(Anim, false);
	GetMesh()->SetPlayRate(1.f);
	CurrentLoop = nullptr;
	OneShotUntil = GetWorld()->GetTimeSeconds() + Anim->GetPlayLength();
}

void AIoAAnimal::UpdateAnimation()
{
	if (bDead || GetWorld()->GetTimeSeconds() < OneShotUntil)
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	UAnimSequence* Want = FlyAnim && GetCharacterMovement()->IsFalling() ? FlyAnim.Get() : Speed > WalkSpeed * 1.4f ? RunAnim.Get() : Speed > 15.f ? WalkAnim.Get() : (bEating && EatAnim ? EatAnim.Get() : IdleAnim.Get());
	if (Want && Want != CurrentLoop)
	{
		GetMesh()->PlayAnimation(Want, true);
		CurrentLoop = Want;
	}
	// The legs keep pace with the ground.
	float Rate = 1.f;
	if (Want == WalkAnim && WalkAnimSpeed > 0.f)
	{
		Rate = FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 2.5f);
	}
	else if (Want == RunAnim && RunAnimSpeed > 0.f)
	{
		Rate = FMath::Clamp(Speed / RunAnimSpeed, 0.6f, 2.f);
	}
	GetMesh()->SetPlayRate(Rate);
}

void AIoAAnimal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAAnimal, bDead);
	DOREPLIFETIME(AIoAAnimal, bEating);
	DOREPLIFETIME(AIoAAnimal, Health);
}
