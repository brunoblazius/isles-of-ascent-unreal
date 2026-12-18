#include "IoAArrow.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "IoAAnimal.h"
#include "IoAItemData.h"
#include "Net/UnrealNetwork.h"

AIoAArrow::AIoAArrow()
{
	bReplicates = true;
	SetReplicateMovement(true);

	Tip = CreateDefaultSubobject<USphereComponent>(TEXT("Tip"));
	Tip->InitSphereRadius(3.f);
	Tip->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Tip->SetCollisionObjectType(ECC_WorldDynamic);
	Tip->SetCollisionResponseToAllChannels(ECR_Ignore);
	Tip->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Tip->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	// Animals are touched (and hurt), players are flown through.
	Tip->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Tip->SetGenerateOverlapEvents(true);
	RootComponent = Tip;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Tip);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Tip);
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
	Movement->ProjectileGravityScale = 1.f;
	Movement->bAutoActivate = false;
}

void AIoAArrow::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAArrow, Ammo);
	DOREPLIFETIME(AIoAArrow, bStuck);
	DOREPLIFETIME(AIoAArrow, Look);
}

void AIoAArrow::Launch(UIoAItemData* InAmmo, const FVector& Velocity, float InDamage)
{
	Ammo = InAmmo;
	Look = InAmmo ? InAmmo->ProjectileMesh.Get() : nullptr;
	OnRep_Look();
	Damage = InDamage;
	if (AActor* Shooter = GetOwner())
	{
		Tip->IgnoreActorWhenMoving(Shooter, true);
	}
	Tip->OnComponentBeginOverlap.AddDynamic(this, &AIoAArrow::OnTouch);
	Movement->OnProjectileStop.AddDynamic(this, &AIoAArrow::OnStop);
	SetActorRotation(Velocity.Rotation());
	Movement->Velocity = Velocity;
	Movement->Activate(true);
	// One that never lands (shot out to sea) goes away too.
	SetLifeSpan(30.f);
}

void AIoAArrow::OnRep_Look()
{
	Mesh->SetStaticMesh(Look);
}

void AIoAArrow::PostNetReceiveVelocity(const FVector& NewVelocity)
{
	if (bStuck)
	{
		return;
	}
	Movement->Velocity = NewVelocity;
	if (!Movement->IsActive() && !NewVelocity.IsNearlyZero())
	{
		Movement->Activate(true);
	}
}

void AIoAArrow::OnRep_Stuck()
{
	if (bStuck)
	{
		Movement->StopMovementImmediately();
		Movement->Deactivate();
		Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AIoAArrow::OnTouch(UPrimitiveComponent* Overlapped, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep)
{
	AIoAAnimal* Animal = Cast<AIoAAnimal>(Other);
	if (!HasAuthority() || bStuck || !Animal)
	{
		return;
	}
	const FVector Where = bFromSweep ? FVector(Sweep.ImpactPoint) : GetActorLocation();
	if (!Animal->IsDead())
	{
		Animal->TakeHit(Damage, GetOwner(), false);
		if (Ammo && FMath::FRand() < Ammo->BreakChance)
		{
			// Broken on the hit: no arrow to get back.
			Ammo = nullptr;
		}
	}
	Stick(Where, Animal->GetMesh());
}

void AIoAArrow::OnStop(const FHitResult& Hit)
{
	if (!HasAuthority() || bStuck)
	{
		return;
	}
	// On something that moves (a boat), it rides along.
	USceneComponent* Parent = Hit.GetComponent() && Hit.GetComponent()->Mobility == EComponentMobility::Movable ? Hit.GetComponent() : nullptr;
	Stick(Hit.ImpactPoint, Parent);
}

void AIoAArrow::Stick(const FVector& Where, USceneComponent* Parent)
{
	bStuck = true;
	const FVector Forward = Movement->Velocity.IsNearlyZero() ? GetActorForwardVector() : Movement->Velocity.GetSafeNormal();
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The head sinks in a little.
	SetActorLocationAndRotation(Where + Forward * 6.f, Forward.Rotation());
	if (Parent)
	{
		AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
	}
	SetLifeSpan(LifeSeconds);
	ForceNetUpdate();
}
