#include "IoATannery.h"

#include "IoAStorageComponent.h"
#include "Net/UnrealNetwork.h"

AIoATannery::AIoATannery()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	StationId = TEXT("Curtume");
	DisplayName = FText::FromString(TEXT("Curtume"));
}

int32 AIoATannery::BatchesFrom(int32 Raw, int32 FuelCount) const
{
	const int32 ByRaw = Raw / FMath::Max(1, RawPerBatch);
	return Fuel && FuelPerBatch > 0 ? FMath::Min(ByRaw, FuelCount / FuelPerBatch) : ByRaw;
}

int32 AIoATannery::AddHides(int32 Count)
{
	const int32 Added = FMath::Clamp(Count, 0, GetFree());
	for (int32 i = 0; i < Added; ++i)
	{
		Timers.Add(CureSeconds);
	}
	Publish();
	return Added;
}

int32 AIoATannery::TakeHidesBack()
{
	const int32 Count = Timers.Num();
	Timers.Reset();
	Publish();
	return Count;
}

void AIoATannery::SetTimers(const TArray<float>& InTimers)
{
	Timers.Reset();
	for (const float Left : InTimers)
	{
		if (Timers.Num() < Capacity)
		{
			Timers.Add(FMath::Clamp(Left, 0.f, CureSeconds));
		}
	}
	Publish();
}

void AIoATannery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || Timers.Num() == 0)
	{
		return;
	}
	// Every hide cures on its own clock; a cured one leaves only when its leather fits in the output.
	for (int32 i = Timers.Num() - 1; i >= 0; --i)
	{
		Timers[i] = FMath::Max(0.f, Timers[i] - DeltaSeconds);
		if (Timers[i] <= 0.f && Leather && Storage && Storage->AddItem(Leather, 1) == 1)
		{
			Timers.RemoveAt(i);
		}
	}
	Publish();
}

void AIoATannery::Publish()
{
	float Next = 0.f;
	for (const float Left : Timers)
	{
		Next = Next > 0.f ? FMath::Min(Next, Left) : Left;
	}
	const int32 NewSeconds = FMath::CeilToInt(Next);
	if (Curing != Timers.Num() || SecondsToNext != NewSeconds)
	{
		Curing = Timers.Num();
		SecondsToNext = NewSeconds;
		ForceNetUpdate();
	}
}

void AIoATannery::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoATannery, Curing);
	DOREPLIFETIME(AIoATannery, SecondsToNext);
}
