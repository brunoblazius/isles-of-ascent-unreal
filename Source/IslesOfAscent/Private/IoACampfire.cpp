#include "IoACampfire.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Sound/SoundBase.h"

AIoACampfire::AIoACampfire()
{
	PrimaryActorTick.bCanEverTick = true;
	StationId = TEXT("Fogueira");
	DisplayName = FText::FromString(TEXT("Fogueira"));

	Flames = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flames"));
	Flames->SetupAttachment(Mesh);
	Flames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flames->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
	Light->SetAttenuationRadius(650.f);
	// No shadows: the logs around the light would throw a star of long shadows across the ground.
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(BaseIntensity);

	Crackle = CreateDefaultSubobject<UAudioComponent>(TEXT("Crackle"));
	Crackle->SetupAttachment(Mesh);
	Crackle->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	Crackle->bAutoActivate = false;
}

void AIoACampfire::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer && Crackle->Sound)
	{
		// Each fire starts at its own point of the loop, so two side by side do not crackle together.
		Crackle->Play(FMath::FRandRange(0.f, FMath::Min(Crackle->Sound->GetDuration(), 60.f) * 0.9f));
	}
}

void AIoACampfire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Two out-of-step waves plus a little noise read as fire rather than a pulse.
	Time += DeltaSeconds;
	const float Wave = 0.55f * FMath::Sin(Time * 7.3f) + 0.3f * FMath::Sin(Time * 13.1f + 1.7f) + 0.15f * FMath::FRandRange(-1.f, 1.f);
	Light->SetIntensity(BaseIntensity * (1.f + Flicker * Wave));
}
