#include "IoAForge.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AIoAForge::AIoAForge()
{
	StationId = TEXT("Forja");
	DisplayName = FText::FromString(TEXT("Forja de Pedra"));
	RawPerBatch = 2;
	FuelPerBatch = 1;
	CureSeconds = 60.f;
	Verb = TEXT("Fundir");
	Doing = TEXT("Fundindo");
	One = TEXT("barra");
	Many = TEXT("barras");
	Where = TEXT("na Forja");
	ReadyIn = TEXT("a primeira fica pronta");

	Flames = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flames"));
	Flames->SetupAttachment(Mesh);
	Flames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flames->SetCastShadow(false);
	Flames->SetVisibility(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetLightColor(FLinearColor(1.f, 0.45f, 0.15f));
	Light->SetAttenuationRadius(600.f);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetVisibility(false);
}

void AIoAForge::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		GetWorldTimerManager().SetTimer(FlickerTimer, this, &AIoAForge::Flicker, 0.05f, true);
	}
}

void AIoAForge::Flicker()
{
	const bool bBurning = GetCuring() > 0;
	if (Flames->IsVisible() != bBurning)
	{
		Flames->SetVisibility(bBurning);
		Light->SetVisibility(bBurning);
	}
	if (bBurning)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		Light->SetIntensity(BaseIntensity * (1.f + 0.2f * (0.6f * FMath::Sin(Time * 7.3f) + 0.4f * FMath::Sin(Time * 13.1f + 1.7f))));
	}
}
