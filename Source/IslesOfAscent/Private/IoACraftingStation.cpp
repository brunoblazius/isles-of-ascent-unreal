#include "IoACraftingStation.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AIoACraftingStation::AIoACraftingStation()
{
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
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
