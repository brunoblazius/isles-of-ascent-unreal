#include "IoARainCollector.h"

#include "IoAItemData.h"
#include "IoARecipeData.h"
#include "IoAWeather.h"
#include "Net/UnrealNetwork.h"

AIoARainCollector::AIoARainCollector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
}

FText AIoARainCollector::GetDisplayName() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Result && !Built->Result->DisplayName.IsEmpty() ? Built->Result->DisplayName : FText::FromString(TEXT("Coletor de chuva"));
}

void AIoARainCollector::SetWater(int32 Value)
{
	Water = FMath::Clamp(Value, 0, MaxWater);
}

int32 AIoARainCollector::TakeWater(int32 Wanted)
{
	const int32 Given = FMath::Clamp(Wanted, 0, Water);
	Water -= Given;
	if (Given > 0)
	{
		ForceNetUpdate();
	}
	return Given;
}

bool AIoARainCollector::IsCatchingRain() const
{
	const AIoAWeather* Weather = AIoAWeather::Get(this);
	return Weather && Weather->GetRainAmount() > 0.05f && !Weather->IsSheltered(GetActorLocation() + FVector(0.f, 0.f, CatchHeight), this);
}

void AIoARainCollector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !IsPlayerBuilt() || Water >= MaxWater)
	{
		return;
	}
	const AIoAWeather* Weather = AIoAWeather::Get(this);
	if (!IsCatchingRain() || !Weather)
	{
		return;
	}
	Progress += DeltaSeconds * Weather->GetRainAmount() / SecondsPerPortion;
	if (Progress >= 1.f)
	{
		Progress -= 1.f;
		Water = FMath::Min(MaxWater, Water + 1);
		ForceNetUpdate();
	}
}

void AIoARainCollector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoARainCollector, Water);
}
