#include "IoADayCycle.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "IoASaveSubsystem.h"
#include "IoAWeather.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

namespace
{
	/** Below this height (degrees) the sun has set for good and the light becomes the moon. */
	constexpr float DuskElevation = -6.f;

	FAutoConsoleCommandWithWorldAndArgs GTimeCommand(
		TEXT("IoA.Time"),
		TEXT("IoA.Time <0-24>: jumps ahead to that hour (server, tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AIoADayCycle* Day = AIoADayCycle::Get(World);
			if (Day && Day->HasAuthority() && Args.Num() > 0)
			{
				Day->SetHour(FCString::Atof(*Args[0]));
			}
		}));
}

AIoADayCycle::AIoADayCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);

	StarDome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StarDome"));
	RootComponent = StarDome;
	StarDome->SetMobility(EComponentMobility::Movable);
	StarDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StarDome->SetCastShadow(false);
	StarDome->bAffectDynamicIndirectLighting = false;
	StarDome->bAffectDistanceFieldLighting = false;
	StarDome->bVisibleInRayTracing = false;
	StarDome->SetCanEverAffectNavigation(false);
	StarDome->SetVisibility(false);
}

AIoADayCycle* AIoADayCycle::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<AIoADayCycle> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AIoADayCycle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoADayCycle, ClockOffset);
}

void AIoADayCycle::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		const UIoASaveSubsystem* Saves = GetWorld()->GetSubsystem<UIoASaveSubsystem>();
		const double Saved = Saves ? Saves->GetSavedClock() : -1.0;
		ClockOffset = (Saved >= 0.0 ? Saved : SecondsAtHour(StartHour)) - ServerSeconds();
	}
	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		break;
	}
	if (Sun.IsValid())
	{
		SunYaw = Sun->GetComponentRotation().Yaw;
		SunColor = Sun->LightColor;
		bSunTemperature = Sun->bUseTemperature;
	}
	if (StarMaterial)
	{
		StarMID = UMaterialInstanceDynamic::Create(StarMaterial, this);
		StarDome->SetMaterial(0, StarMID);
	}
	MoveLight();
}

double AIoADayCycle::ServerSeconds() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

double AIoADayCycle::GetClock() const
{
	return FMath::Max(0.0, ServerSeconds() + ClockOffset);
}

int32 AIoADayCycle::GetDay() const
{
	return FMath::FloorToInt32(GetClock() / CycleSeconds()) + 1;
}

float AIoADayCycle::GetHour() const
{
	const double Seconds = FMath::Fmod(GetClock(), CycleSeconds());
	const double Light = DayMinutes * 60.0;
	const double Hour = Seconds < Light ? 6.0 + 12.0 * Seconds / Light : 18.0 + 12.0 * (Seconds - Light) / (NightMinutes * 60.0);
	return static_cast<float>(Hour >= 24.0 ? Hour - 24.0 : Hour);
}

double AIoADayCycle::SecondsAtHour(float Hour) const
{
	const double Since = FMath::Fmod(Hour - 6.0 + 24.0, 24.0);
	return Since < 12.0 ? Since / 12.0 * DayMinutes * 60.0 : (DayMinutes + (Since - 12.0) / 12.0 * NightMinutes) * 60.0;
}

void AIoADayCycle::SetHour(float Hour)
{
	if (HasAuthority())
	{
		const double Ahead = SecondsAtHour(Hour) - FMath::Fmod(GetClock(), CycleSeconds());
		ClockOffset += Ahead < 0.0 ? Ahead + CycleSeconds() : Ahead;
		ForceNetUpdate();
	}
}

float AIoADayCycle::GetSunElevation() const
{
	return NoonElevation * FMath::Sin((GetHour() - 6.f) / 12.f * UE_PI);
}

float AIoADayCycle::GetNightAmount() const
{
	return 1.f - FMath::SmoothStep(DuskElevation, 8.f, GetSunElevation());
}

float AIoADayCycle::GetLightIntensity(float SunIntensity) const
{
	const float Elevation = GetSunElevation();
	// Both parts are dark where they swap, so the light can jump across the sky unseen.
	return Elevation > DuskElevation
		? SunIntensity * FMath::SmoothStep(DuskElevation, 0.f, Elevation)
		: MoonIntensity * (1.f - FMath::SmoothStep(DuskElevation - 12.f, DuskElevation, Elevation));
}

void AIoADayCycle::MoveLight()
{
	if (!Sun.IsValid())
	{
		return;
	}
	const float Hour = GetHour();
	const float Elevation = GetSunElevation();
	const bool bMoon = Elevation <= DuskElevation;
	// Share of the way across the sky; at a quarter of it the yaw is the map's own.
	const float Across = bMoon ? FMath::Fmod(Hour + 6.f, 24.f) / 12.f : (Hour - 6.f) / 12.f;
	const float Height = bMoon ? MoonElevation * FMath::Sin(Across * UE_PI) : Elevation;
	const FRotator Rotation(-Height, SunYaw + (Across - 0.25f) * SunSweep, 0.f);
	if (bMoon != bMoonUp)
	{
		bMoonUp = bMoon;
		Sun->SetUseTemperature(bMoon ? false : bSunTemperature);
		Sun->SetLightColor(bMoon ? MoonColor : FLinearColor(SunColor));
	}
	if (FMath::Abs(Rotation.Pitch - AppliedRotation.Pitch) + FMath::Abs(Rotation.Yaw - AppliedRotation.Yaw) >= LightStep)
	{
		AppliedRotation = Rotation;
		Sun->SetWorldRotation(Rotation);
	}
}

void AIoADayCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	MoveLight();
	if (StarMID)
	{
		const AIoAWeather* Weather = AIoAWeather::Get(this);
		const float Stars = FMath::Square(GetNightAmount()) * (1.f - (Weather ? Weather->GetRainAmount() : 0.f));
		if (FMath::Abs(Stars - AppliedStars) > 0.002f)
		{
			AppliedStars = Stars;
			StarMID->SetScalarParameterValue(TEXT("Estrelas"), Stars);
			StarDome->SetVisibility(Stars > 0.003f);
		}
	}
}
