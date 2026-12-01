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
		ApplyAngle(Angle);
	}
}

void AIoADoor::ApplyAngle(float InAngle)
{
	Mesh->SetRelativeRotation(FRotator(0.f, InAngle, 0.f));
}

AIoATrapdoor::AIoATrapdoor()
{
	Noun = FText::FromString(TEXT("alçapão"));
	OpenAngle = 105.f;
	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lid"));
	Lid->SetupAttachment(Mesh);
	Lid->SetRelativeLocation(FVector(0.f, 58.f, 0.f));
}

void AIoATrapdoor::ApplyAngle(float InAngle)
{
	// The floor stays put; only the lid lifts, toward +Y over its hinge.
	Lid->SetRelativeRotation(FRotator(0.f, 0.f, InAngle));
}
