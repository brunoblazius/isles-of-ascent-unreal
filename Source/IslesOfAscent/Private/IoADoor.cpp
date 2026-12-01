#include "IoADoor.h"

#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"

AIoADoor::AIoADoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	RootComponent = Hinge;
	Mesh->SetupAttachment(Hinge);
}

void AIoADoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoADoor, bOpen);
}

void AIoADoor::Toggle()
{
	bOpen = !bOpen;
}

void AIoADoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Every machine swings its own copy towards the replicated state.
	const float Target = bOpen ? OpenAngle : 0.f;
	if (Angle != Target)
	{
		Angle = FMath::FInterpConstantTo(Angle, Target, DeltaSeconds, SwingSpeed);
		Mesh->SetRelativeRotation(FRotator(0.f, Angle, 0.f));
	}
}
