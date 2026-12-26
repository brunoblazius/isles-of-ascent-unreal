#include "IoABuildPiece.h"

#include "Components/StaticMeshComponent.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.h"
#include "LandscapeProxy.h"
#include "Net/UnrealNetwork.h"

AIoABuildPiece::AIoABuildPiece()
{
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void AIoABuildPiece::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoABuildPiece, Recipe);
}

void AIoABuildPiece::Setup(UIoARecipeData* InRecipe)
{
	Recipe = InRecipe;
	OnRep_Recipe();
}

void AIoABuildPiece::OnRep_Recipe()
{
	// Pieces take their look from the recipe when it has a mesh; others keep their Blueprint mesh.
	const UIoAPlaceableData* Placeable = Recipe ? Recipe->Placeable.Get() : nullptr;
	if (Placeable && Placeable->Mesh)
	{
		Mesh->SetStaticMesh(Placeable->Mesh);
	}
	ClearGrass();
	OnRecipeApplied();
}

void AIoABuildPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ALandscapeProxy::RemoveExclusionBox(FWeakObjectPtr(this));
	Super::EndPlay(EndPlayReason);
}

void AIoABuildPiece::RideBoat()
{
	TInlineComponentArray<USceneComponent*> Parts(this);
	for (USceneComponent* Part : Parts)
	{
		if (Part->Mobility != EComponentMobility::Movable)
		{
			Part->SetMobility(EComponentMobility::Movable);
		}
	}
	ALandscapeProxy::RemoveExclusionBox(FWeakObjectPtr(this));
}

void AIoABuildPiece::OnRep_AttachmentReplication()
{
	if (GetAttachmentReplication().AttachParent)
	{
		RideBoat();
	}
	Super::OnRep_AttachmentReplication();
}

void AIoABuildPiece::ClearGrass()
{
	const UIoAPlaceableData* Placeable = Recipe ? Recipe->Placeable.Get() : nullptr;
	if (!Placeable || GetNetMode() == NM_DedicatedServer || GetAttachParentActor() || (Placeable->Snap != EIoASnap::Floor && Placeable->Snap != EIoASnap::Free))
	{
		return;
	}
	// Only grass growing close enough to poke through: on high stilts the grass underneath stays.
	constexpr float GrassHeight = 100.f;
	const FBox Bounds = GetComponentsBoundingBox();
	const float Base = Placeable->Snap == EIoASnap::Floor ? GetActorLocation().Z : Bounds.Min.Z;
	// Stations get a margin: grass growing just outside leans over a small footprint.
	const float Margin = Placeable->Snap == EIoASnap::Free ? 30.f : 0.f;
	const FBox Footprint(FVector(Bounds.Min.X - Margin, Bounds.Min.Y - Margin, Base - GrassHeight), FVector(Bounds.Max.X + Margin, Bounds.Max.Y + Margin, Bounds.Max.Z + 50.f));
	ALandscapeProxy::RemoveExclusionBox(FWeakObjectPtr(this));
	ALandscapeProxy::AddExclusionBox(FWeakObjectPtr(this), Footprint);
}
