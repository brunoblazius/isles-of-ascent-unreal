#include "IoACraftingStation.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "IoAStorageComponent.h"

AIoACraftingStation::AIoACraftingStation()
{
	Storage = CreateDefaultSubobject<UIoAStorageComponent>(TEXT("Storage"));
	Storage->Capacity = 9;
}

bool AIoACraftingStation::IsNear(const AActor* Who, FName StationId)
{
	if (!Who || StationId.IsNone())
	{
		return true;
	}
	for (TActorIterator<AIoACraftingStation> It(Who->GetWorld()); It; ++It)
	{
		if (It->StationId == StationId && FVector::Dist(It->GetActorLocation(), Who->GetActorLocation()) <= It->Radius)
		{
			return true;
		}
	}
	return false;
}

FText AIoACraftingStation::NameOf(const UObject* WorldContext, FName StationId)
{
	if (UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		for (TActorIterator<AIoACraftingStation> It(World); It; ++It)
		{
			if (It->StationId == StationId)
			{
				return It->DisplayName;
			}
		}
	}
	return FText::FromName(StationId);
}
