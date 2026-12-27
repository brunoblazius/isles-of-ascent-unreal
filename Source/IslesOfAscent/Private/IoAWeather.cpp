#include "IoAWeather.h"

#include "GerstnerWaterWaves.h"
#include "IoAAudioSettings.h"
#include "IoABoat.h"
#include "IoABuildPiece.h"
#include "IoADayCycle.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterSubsystem.h"

namespace
{
	const FName CoverageParam(TEXT("Cloud_GlobalCoverage"));
	const FName StormParam(TEXT("StormClouds"));
	constexpr float RainCellSize = 150.f;
	/** Rings around the listener where the shoreline is looked for (cm). */
	constexpr float ShoreRings[] = { 400.f, 1000.f, 2000.f, 3500.f, 5500.f, 8000.f, 11000.f };
	constexpr int32 ShoreSpokes = 16;
	constexpr float NoShore = 100000.f;

	FCollisionObjectQueryParams SolidObjects()
	{
		FCollisionObjectQueryParams Params;
		Params.AddObjectTypesToQuery(ECC_WorldStatic);
		Params.AddObjectTypesToQuery(ECC_WorldDynamic);
		return Params;
	}

	const FName LightningColorParam(TEXT("Storm_LightningColor"));

	// Tests: IoA.LightningHold 1 freezes the flash at its brightest so it can be looked at.
	TAutoConsoleVariable<int32> CVarLightningHold(TEXT("IoA.LightningHold"), 0, TEXT("1 = keep the lightning flash and bolt on (tests)."));

	FAutoConsoleCommandWithWorldAndArgs GLightningCommand(
		TEXT("IoA.Lightning"),
		TEXT("IoA.Lightning: a lightning strike now (server)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AIoAWeather* Weather = AIoAWeather::Get(World);
			if (Weather && Weather->HasAuthority())
			{
				Weather->StrikeLightning();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GRainCommand(
		TEXT("IoA.Rain"),
		TEXT("IoA.Rain 1 starts the rain now, IoA.Rain 0 stops it (server)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AIoAWeather* Weather = AIoAWeather::Get(World);
			if (Weather && Weather->HasAuthority())
			{
				Weather->SetRaining(Args.Num() == 0 || Args[0] != TEXT("0"));
			}
		}));
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GStormCommand(
		TEXT("IoA.Storm"),
		TEXT("IoA.Storm 1: a heavy storm now, IoA.Storm 2: warn first, IoA.Storm 0: end it (server)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AIoAWeather* Weather = AIoAWeather::Get(World);
			if (Weather && Weather->HasAuthority())
			{
				Weather->SetStorm(Args.Num() == 0 || Args[0] != TEXT("0"), Args.Num() > 0 && Args[0] == TEXT("2"));
			}
		}));
}

AIoAWeather::AIoAWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(Root);
	Drops->SetUsingAbsoluteLocation(true);
	Drops->SetUsingAbsoluteRotation(true);
	Drops->SetUsingAbsoluteScale(true);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCastShadow(false);
	Drops->SetMobility(EComponentMobility::Movable);
	Drops->bNeverDistanceCull = true;

	Sound = CreateDefaultSubobject<UAudioComponent>(TEXT("Sound"));
	Sound->SetupAttachment(Root);
	Sound->bAutoActivate = false;
	Sound->bAllowSpatialization = false;

	WindAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("WindAudio"));
	WindAudio->SetupAttachment(Root);
	WindAudio->bAutoActivate = false;
	WindAudio->bAllowSpatialization = false;

	for (TPair<TObjectPtr<UAudioComponent>*, const TCHAR*> Loop : { TPair<TObjectPtr<UAudioComponent>*, const TCHAR*>(&SeaWindAudio, TEXT("SeaWindAudio")),
		TPair<TObjectPtr<UAudioComponent>*, const TCHAR*>(&BeachAudio, TEXT("BeachAudio")), TPair<TObjectPtr<UAudioComponent>*, const TCHAR*>(&OpenSeaAudio, TEXT("OpenSeaAudio")) })
	{
		UAudioComponent* Audio = CreateDefaultSubobject<UAudioComponent>(Loop.Value);
		Audio->SetupAttachment(Root);
		Audio->bAutoActivate = false;
		Audio->bAllowSpatialization = false;
		*Loop.Key = Audio;
	}

	Bolt = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bolt"));
	Bolt->SetupAttachment(Root);
	Bolt->SetUsingAbsoluteLocation(true);
	Bolt->SetUsingAbsoluteRotation(true);
	Bolt->SetUsingAbsoluteScale(true);
	Bolt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bolt->SetCastShadow(false);
	Bolt->SetMobility(EComponentMobility::Movable);
	Bolt->bNeverDistanceCull = true;
	Bolt->SetVisibility(false);

	FlashLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Root);
	FlashLight->SetUsingAbsoluteRotation(true);
	FlashLight->SetMobility(EComponentMobility::Movable);
	FlashLight->SetIntensity(0.f);
	FlashLight->SetCastShadows(false);
	FlashLight->SetAtmosphereSunLight(false);
	// The sun stays the light used for water, fog and translucency.
	FlashLight->ForwardShadingPriority = -10;
	FlashLight->SetLightColor(FLinearColor(0.75f, 0.82f, 1.f));
	FlashLight->SetVisibility(false);
}

AIoAWeather* AIoAWeather::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<AIoAWeather> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AIoAWeather::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAWeather, bRaining);
	DOREPLIFETIME(AIoAWeather, bStorm);
	DOREPLIFETIME(AIoAWeather, bStormComing);
	DOREPLIFETIME(AIoAWeather, WindYawTarget);
	DOREPLIFETIME(AIoAWeather, WindStrengthTarget);
}

void AIoAWeather::BeginPlay()
{
	Super::BeginPlay();

	const float Now = GetWorld()->GetTimeSeconds();
	if (HasAuthority())
	{
		WindYawTarget = FMath::FRandRange(0.f, 360.f);
		WindStrengthTarget = FMath::FRandRange(ClearWind.X, ClearWind.Y);
		NextChangeTime = Now + FMath::FRandRange(ClearDuration.X, ClearDuration.Y);
		NextWindTime = Now + 30.f;
		NextLightningTime = Now + FMath::FRandRange(LightningInterval.X, LightningInterval.Y);
	}
	WindYaw = WindYawTarget;
	WindStrength = WindStrengthTarget;

	bVisuals = !IsNetMode(NM_DedicatedServer) && DropMesh && DropMaterial;
	if (bVisuals)
	{
		Drops->SetStaticMesh(DropMesh);
		Drops->SetMaterial(0, DropMaterial);
		DropPos.SetNum(MaxDrops);
		DropXforms.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), MaxDrops);
		Drops->AddInstances(DropXforms, false, true);
		Bolt->SetStaticMesh(DropMesh);
		BoltMID = UMaterialInstanceDynamic::Create(DropMaterial, this);
		BoltMID->SetVectorParameterValue(TEXT("Cor"), FLinearColor(30.f, 32.f, 45.f));
		Bolt->SetMaterial(0, BoltMID);
		FindSky();
	}
	if (RainSound && !IsNetMode(NM_DedicatedServer))
	{
		Sound->SetSound(RainSound);
	}
	if (WindSound && !IsNetMode(NM_DedicatedServer))
	{
		WindAudio->SetSound(WindSound);
		WindAudio->Play(FMath::FRandRange(0.f, 8.f));
	}
	if (!IsNetMode(NM_DedicatedServer))
	{
		// The sea loops start silent; UpdateSound brings them in.
		for (const TPair<UAudioComponent*, USoundBase*>& Loop : { TPair<UAudioComponent*, USoundBase*>(SeaWindAudio, SeaWindSound),
			TPair<UAudioComponent*, USoundBase*>(BeachAudio, BeachSound), TPair<UAudioComponent*, USoundBase*>(OpenSeaAudio, OpenSeaSound) })
		{
			if (Loop.Value)
			{
				Loop.Key->SetSound(Loop.Value);
				Loop.Key->SetVolumeMultiplier(0.f);
				Loop.Key->Play(FMath::FRandRange(0.f, 15.f));
			}
		}
	}
	SetUpSea();
}

void AIoAWeather::SetUpSea()
{
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		UWaterBodyComponent* Body = It->GetWaterBodyComponent();
		if (!Body || It->GetWaterBodyType() != EWaterBodyType::Ocean)
		{
			continue;
		}
		const UGerstnerWaterWaves* Source = Body->GetWaterWaves() ? Cast<UGerstnerWaterWaves>(Body->GetWaterWaves()->GetWaterWaves()) : nullptr;
		const UGerstnerWaterWaveGeneratorSimple* Heights = Source ? Cast<UGerstnerWaterWaveGeneratorSimple>(Source->GerstnerWaveGenerator) : nullptr;
		if (!Heights)
		{
			return;
		}
		BaseAmplitude = FVector2D(Heights->MinAmplitude, Heights->MaxAmplitude);
		SeaWaves = DuplicateObject<UGerstnerWaterWaves>(Source, *It);
		SeaWaves->SetFlags(RF_Transient);
		// Handed over at its highest, so whatever the water mesh remembers of its size fits every sea.
		SeaScale = FMath::Max(WaveScale.Y, StormWaveScale);
		UpdateSea(0.f);
		It->SetWaterWaves(SeaWaves);
		SeaScale = FMath::Lerp(WaveScale.X, WaveScale.Y, FMath::Pow(FMath::Clamp(WindStrength / FMath::Max(1.f, RainWind.Y), 0.f, 1.f), 1.5f));
		UpdateSea(0.f);
		return;
	}
}

float AIoAWeather::GetSeaForce() const
{
	return FMath::Clamp((SeaScale - WaveScale.X) / FMath::Max(0.01f, WaveScale.Y - WaveScale.X), 0.f, 1.f);
}

void AIoAWeather::UpdateSea(float DeltaSeconds)
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	if (UWaterSubsystem* Water = State && DeltaSeconds > 0.f ? UWaterSubsystem::GetWaterSubsystem(GetWorld()) : nullptr)
	{
		// Runs on by itself and leans towards the server's time, whose corrections come in small steps.
		const float ServerTime = State->GetServerWorldTimeSeconds();
		SeaClock = SeaClock < 0.f || FMath::Abs(SeaClock + DeltaSeconds - ServerTime) > 1.f ? ServerTime
			: SeaClock + DeltaSeconds + (ServerTime - SeaClock - DeltaSeconds) * FMath::Min(1.f, DeltaSeconds * 0.5f);
		Water->SetSmoothedWorldTimeSeconds(SeaClock);
		Water->SetShouldOverrideSmoothedWorldTimeSeconds(true);
		Water->SetOverrideSmoothedWorldTimeSeconds(SeaClock);
	}
	const float Force = FMath::Clamp(WindStrength / FMath::Max(1.f, RainWind.Y), 0.f, 1.f);
	const float Target = IsStorming() ? StormWaveScale : FMath::Lerp(WaveScale.X, WaveScale.Y, FMath::Pow(Force, 1.5f));
	SeaScale = DeltaSeconds > 0.f ? FMath::FInterpConstantTo(SeaScale, Target, DeltaSeconds, WaveChange) : SeaScale;
	if (!SeaWaves || FMath::Abs(SeaScale - AppliedSeaScale) < 0.002f)
	{
		return;
	}
	AppliedSeaScale = SeaScale;
	// Only the heights change: lengths and directions set where each wave is, and changing them would make the sea jump.
	UGerstnerWaterWaveGeneratorSimple* Heights = CastChecked<UGerstnerWaterWaveGeneratorSimple>(SeaWaves->GerstnerWaveGenerator);
	Heights->MinAmplitude = BaseAmplitude.X * SeaScale;
	Heights->MaxAmplitude = BaseAmplitude.Y * SeaScale;
	SeaWaves->RecomputeWaves(false);
	if (FWaterBodyManager* Water = UWaterSubsystem::GetWaterBodyManager(GetWorld()))
	{
		Water->RequestWaveDataRebuild();
	}
	if (SeaParameters && !IsNetMode(NM_DedicatedServer))
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, SeaParameters, TEXT("Forca"), GetSeaForce());
	}
}

void AIoAWeather::FloatSwimmers(float DeltaSeconds)
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UCharacterMovementComponent* Movement = It->GetCharacterMovement();
		const bool bSwims = Movement && Movement->IsSwimming();
		float* Lift = Floating.Find(*It);
		if (!bSwims && !Lift)
		{
			continue;
		}
		const FVector At = It->GetActorLocation();
		float Flat = 0.f, Wave = 0.f;
		const bool bSea = AIoABoat::WaterSurfaceAt(GetWorld(), At, false, Flat) && AIoABoat::WaterSurfaceAt(GetWorld(), At, true, Wave);
		// Less and less the deeper they dive: 1.5 m below the surface the water is still.
		const float Want = bSwims && bSea ? FMath::Clamp(1.f - (Flat - 60.f - At.Z) / 150.f, 0.f, 1.f) : 0.f;
		const float Now = FMath::FInterpConstantTo(Lift ? *Lift : 0.f, Want, DeltaSeconds, 2.f);
		const float Up = Now * (Wave - Flat);
		// The visible body hangs from the character's own mesh, whose height the character's Blueprint sets while swimming.
		for (USceneComponent* Child : It->GetMesh()->GetAttachChildren())
		{
			if (Child && Child->IsA<USkeletalMeshComponent>())
			{
				Child->SetRelativeLocation(It->GetMesh()->GetComponentTransform().InverseTransformVector(FVector(0.f, 0.f, Up)));
			}
		}
		if (USpringArmComponent* Arm = It->FindComponentByClass<USpringArmComponent>())
		{
			Arm->TargetOffset.Z = Up;
		}
		if (Now > 0.f || bSwims)
		{
			Floating.Add(*It, Now);
		}
		else
		{
			Floating.Remove(*It);
		}
	}
}

bool AIoAWeather::IsOpenSea(const FVector2D& At) const
{
	float Level = 0.f;
	if (!AIoABoat::WaterSurfaceAt(GetWorld(), FVector(At, 0.f), false, Level))
	{
		return false;
	}
	constexpr int32 Spokes = 8;
	for (const float Radius : { OpenSeaRadius * 0.35f, OpenSeaRadius * 0.7f, OpenSeaRadius })
	{
		for (int32 Spoke = 0; Spoke < Spokes; ++Spoke)
		{
			const float Angle = Spoke * UE_TWO_PI / Spokes;
			if (!IsSeaAt(At + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius, Level))
			{
				return false;
			}
		}
	}
	return true;
}

bool AIoAWeather::IsSeaAt(const FVector2D& At, float Level) const
{
	// Piers, trees and boats stand over the ground: the lowest thing hit is the ground itself.
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, FVector(At, 12000.f), FVector(At, Level - 60.f), FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(IoAShore), false));
	for (const FHitResult& Hit : Hits)
	{
		const AActor* What = Hit.GetActor();
		if (Hit.ImpactPoint.Z > Level - 50.f && What && !What->IsA<AWaterBody>() && !What->IsA<AIoABuildPiece>())
		{
			return false;
		}
	}
	return true;
}

void AIoAWeather::SampleShore(const FVector& Around)
{
	constexpr int32 Samples = ShoreSpokes * UE_ARRAY_COUNT(ShoreRings);
	if (ShoreSample == 0)
	{
		ShoreCentre = FVector2D(Around);
		AIoABoat::WaterSurfaceAt(GetWorld(), Around, false, SeaLevel);
		bShoreFromSea = IsSeaAt(ShoreCentre);
		ShoreNearest = NoShore;
	}
	for (int32 Step = 0; Step < 8 && ShoreSample < Samples; ++Step, ++ShoreSample)
	{
		// Nearest ring first: the first one that differs settles it.
		const float Radius = ShoreRings[ShoreSample / ShoreSpokes];
		const float Angle = (ShoreSample % ShoreSpokes) * UE_TWO_PI / ShoreSpokes;
		if (IsSeaAt(ShoreCentre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius) != bShoreFromSea)
		{
			ShoreNearest = Radius;
			ShoreSample = Samples;
			break;
		}
	}
	if (ShoreSample >= Samples)
	{
		ShoreDistance = bShoreFromSea ? ShoreNearest : -ShoreNearest;
		ShoreSample = 0;
	}
}

FVector AIoAWeather::GetWind() const
{
	return FRotator(0.f, WindYaw, 0.f).Vector() * WindStrength;
}

bool AIoAWeather::IsSheltered(const FVector& Location, const AActor* Ignore) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoARainShelter), false, Ignore);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, Location, Location + FVector(0.f, 0.f, 2500.f), SolidObjects(), Params);
}

bool AIoAWeather::IsUnderRoof(const FVector& Location, const AActor* Ignore) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoARoof), false, Ignore);
	FHitResult Hit;
	// Trees and rocks are scattered as instances; what is built stands on its own.
	return GetWorld()->LineTraceSingleByObjectType(Hit, Location, Location + FVector(0.f, 0.f, 1200.f), SolidObjects(), Params)
		&& !Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
}

void AIoAWeather::SetRaining(bool bRain)
{
	if (!HasAuthority())
	{
		return;
	}
	bRaining = bRain;
	bStorm = bRain && bStormComing;
	bStormComing = false;
	bNextDrawn = false;
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector2D& Range = bRain ? RainDuration : ClearDuration;
	NextChangeTime = Now + FMath::FRandRange(Range.X, Range.Y);
	const FVector2D& Wind = WindRange();
	WindStrengthTarget = FMath::FRandRange(Wind.X, Wind.Y);
	ForceNetUpdate();
}

void AIoAWeather::SetStorm(bool bInStorm, bool bWarnFirst)
{
	if (!HasAuthority())
	{
		return;
	}
	if (bInStorm && bWarnFirst)
	{
		SetRaining(false);
		NextChangeTime = GetWorld()->GetTimeSeconds() + StormWarning;
		bNextDrawn = true;
	}
	bStormComing = bInStorm;
	if (!bWarnFirst)
	{
		SetRaining(bInStorm);
	}
}

void AIoAWeather::StrikeLightning()
{
	if (HasAuthority())
	{
		Multicast_Lightning(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(LightningDistance.X, LightningDistance.Y), FMath::Rand());
	}
}

void AIoAWeather::Multicast_Lightning_Implementation(float Yaw, float Distance, int32 Seed)
{
	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	// Around this player (the island is small next to the distances), so everyone sees one far off.
	const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Base(Camera.X + Dir.X * Distance, Camera.Y + Dir.Y * Distance, 0.f);

	FRandomStream Rand(Seed);
	const float Far = FMath::GetMappedRangeValueClamped(FVector2D(LightningDistance.X, LightningDistance.Y), FVector2D(0.f, 1.f), Distance);
	FlashNear = FMath::Lerp(1.f, 0.35f, Far);
	FlashAge = 0.f;
	FlashPulses.Reset();
	const int32 Pulses = Rand.RandRange(2, 3);
	float Start = 0.f;
	for (int32 i = 0; i < Pulses; ++i)
	{
		FlashPulses.Add(FVector2D(Start, i == 0 ? 1.f : Rand.FRandRange(0.45f, 0.9f)));
		Start += Rand.FRandRange(0.12f, 0.3f);
	}
	// The flash lights the island from the strike's side, from high up.
	FlashLight->SetWorldRotation(FRotator(-55.f, Yaw + 180.f, 0.f));
	if (bVisuals)
	{
		BuildBolt(Base, Camera, Seed);
	}
	// Sound travels at ~343 m/s: the thunder comes later, softer and deeper the farther it fell.
	if (ThunderSounds.Num() > 0)
	{
		Thunders.Add(FThunder{ Distance / 34300.f, ThunderVolume * FMath::Lerp(1.f, 0.45f, Far), FMath::Lerp(1.f, 0.82f, Far),
			Rand.RandRange(0, ThunderSounds.Num() - 1) });
	}
}

void AIoAWeather::BuildBolt(const FVector& Base, const FVector& Camera, int32 Seed)
{
	FRandomStream Rand(Seed ^ 0x5bd1e995);
	const float Distance = FVector::Dist2D(Base, Camera);
	// Wide enough to read from far away; the streak material fades its edges.
	const float Width = FMath::Clamp(Distance * 0.006f, 300.f, 1500.f);
	TArray<FTransform> Segments;

	auto AddPath = [&](FVector From, FVector Heading, int32 Count, float Step, float Wander)
	{
		for (int32 i = 0; i < Count; ++i)
		{
			FVector Next = From + Heading * Step;
			Next.X += Rand.FRandRange(-Wander, Wander);
			Next.Y += Rand.FRandRange(-Wander, Wander);
			const FVector Seg = Next - From;
			const FVector Mid = (From + Next) * 0.5f;
			FVector ToCam = Camera - Mid;
			ToCam.Z = 0.f;
			ToCam.Normalize();
			// Each piece a little longer than its step, so the faded ends overlap.
			const FVector Scale(Seg.Size() * 1.35f / 100.f, Width / 100.f, 1.f);
			Segments.Add(FTransform(FRotationMatrix::MakeFromXZ(Seg.GetSafeNormal(), ToCam).ToQuat(), Mid, Scale));
			From = Next;
		}
		return From;
	};

	const int32 Count = 16;
	const float Step = BoltHeight / Count;
	TArray<FVector> Points;
	FVector P(Base.X, Base.Y, BoltHeight);
	for (int32 i = 0; i < Count; ++i)
	{
		Points.Add(P);
		P = AddPath(P, FVector::DownVector, 1, Step, Step * 0.45f);
	}
	// One or two branches that die out in the air.
	for (int32 b = Rand.RandRange(1, 2); b > 0; --b)
	{
		const FVector From = Points[Rand.RandRange(2, Count / 2)];
		const FVector Heading = (FVector(Rand.FRandRange(-1.f, 1.f), Rand.FRandRange(-1.f, 1.f), -1.2f)).GetSafeNormal();
		AddPath(From, Heading, Rand.RandRange(3, 5), Step * 0.8f, Step * 0.4f);
	}
	Bolt->ClearInstances();
	Bolt->AddInstances(Segments, false, true);
	Bolt->SetVisibility(true);
}

float AIoAWeather::FlashAt(float Age) const
{
	float F = 0.f;
	for (const FVector2D& Pulse : FlashPulses)
	{
		if (Age >= Pulse.X)
		{
			F = FMath::Max(F, Pulse.Y * FMath::Exp(-(Age - Pulse.X) / 0.07f));
		}
	}
	return F;
}

void AIoAWeather::UpdateLightning(float DeltaSeconds, const FVector& Camera)
{
	for (int32 i = Thunders.Num() - 1; i >= 0; --i)
	{
		FThunder& Thunder = Thunders[i];
		if ((Thunder.Time -= DeltaSeconds) <= 0.f)
		{
			if (USoundBase* Clip = ThunderSounds.IsValidIndex(Thunder.Index) ? ThunderSounds[Thunder.Index].Get() : nullptr)
			{
				UGameplayStatics::PlaySound2D(this, Clip, Thunder.Volume * UIoAAudioSettings::Get(EIoAVolume::Rain), Thunder.Pitch);
			}
			Thunders.RemoveAt(i);
		}
	}

	if (FlashAge < 0.f)
	{
		return;
	}
	FlashAge = CVarLightningHold.GetValueOnGameThread() != 0 ? 0.01f : FlashAge + DeltaSeconds;
	const float F = FlashAt(FlashAge) * FlashNear;
	const bool bDone = FlashAge > 1.5f;
	FlashLight->SetVisibility(!bDone && F > 0.01f);
	FlashLight->SetIntensity(FlashIntensity * F);
	if (BoltMID)
	{
		BoltMID->SetScalarParameterValue(TEXT("Opacidade"), FMath::Clamp(FlashAt(FlashAge) * 1.5f, 0.f, 1.f));
	}
	AppliedFlash = bDone ? 0.f : F;
	AppliedSkyAmount = -1.f;  // the sky is set again below, with the flash
	if (bDone)
	{
		FlashAge = -1.f;
		Bolt->SetVisibility(false);
		Bolt->ClearInstances();
	}
}

void AIoAWeather::ServerCycle(float Now)
{
	if (!bRaining && !bNextDrawn && Now >= NextChangeTime - StormWarning)
	{
		bNextDrawn = true;
		bStormComing = FMath::FRand() < StormChance;
		ForceNetUpdate();
	}
	if (Now >= NextChangeTime)
	{
		SetRaining(!bRaining);
	}
	if (Now >= NextLightningTime)
	{
		NextLightningTime = Now + FMath::FRandRange(LightningInterval.X, LightningInterval.Y) * (IsStorming() ? 0.4f : 1.f);
		if (bRaining && RainAmount >= LightningMinRain)
		{
			StrikeLightning();
		}
	}
	if (Now >= NextWindTime)
	{
		NextWindTime = Now + FMath::FRandRange(25.f, 50.f);
		WindYawTarget = FRotator::NormalizeAxis(WindYawTarget + FMath::FRandRange(-45.f, 45.f));
		const FVector2D& Wind = WindRange();
		WindStrengthTarget = FMath::FRandRange(Wind.X, Wind.Y);
	}
}

void AIoAWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		ServerCycle(GetWorld()->GetTimeSeconds());
	}

	RainAmount = FMath::FInterpConstantTo(RainAmount, bRaining ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(FadeTime, 0.1f));
	StormAmount = FMath::FInterpConstantTo(StormAmount, IsStorming() ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(FadeTime, 0.1f));
	WindYaw = FMath::FixedTurn(WindYaw, WindYawTarget, 4.f * DeltaSeconds);
	WindStrength = FMath::FInterpConstantTo(WindStrength, WindStrengthTarget, DeltaSeconds, 30.f);
	UpdateSea(DeltaSeconds);

	if (IsNetMode(NM_DedicatedServer))
	{
		return;
	}

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();

	UpdateLightning(DeltaSeconds, Camera);
	if (bVisuals)
	{
		UpdateDrops(DeltaSeconds, Camera);
		UpdateSky();
	}
	FloatSwimmers(DeltaSeconds);
	SampleShore(PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : Camera);
	UpdateSound(Camera);
}

float AIoAWeather::FloorAt(const FVector& Point, const FVector& Camera)
{
	const FIntPoint Key(FMath::FloorToInt(Point.X / RainCellSize), FMath::FloorToInt(Point.Y / RainCellSize));
	const float Now = GetWorld()->GetTimeSeconds();
	const FCell* Cell = Floors.Find(Key);
	if (Cell && Now - Cell->Time < 6.f)
	{
		return Cell->Z;
	}
	if (TracesThisFrame >= 48)
	{
		// Not measured yet: let the drop fall to the camera's feet; it is fixed within a few frames.
		return Cell ? Cell->Z : Camera.Z - 250.f;
	}
	++TracesThisFrame;
	const FVector Center((Key.X + 0.5f) * RainCellSize, (Key.Y + 0.5f) * RainCellSize, 0.f);
	const FVector Start(Center.X, Center.Y, Camera.Z + DropHeight + 300.f);
	const FVector End(Center.X, Center.Y, Camera.Z - 5000.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoARainFloor), false);
	const float Z = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, SolidObjects(), Params) ? Hit.ImpactPoint.Z : End.Z;
	Floors.Add(Key, FCell{ Z, Now });
	return Z;
}

void AIoAWeather::RespawnDrop(int32 Index, const FVector& Camera, bool bAnywhere)
{
	// Lead the wind a little so the upwind side is not empty.
	const FVector Lead = GetWind() * 0.6f;
	const FVector2D Offset = FMath::RandPointInCircle(DropRadius);
	FVector P(Camera.X + Offset.X - Lead.X, Camera.Y + Offset.Y - Lead.Y, 0.f);
	const float Top = Camera.Z + DropHeight;
	const float Floor = FloorAt(P, Camera);
	const float Low = bAnywhere ? Camera.Z - 300.f : Top - 200.f;
	P.Z = FMath::FRandRange(FMath::Max(Low, Floor + 20.f), FMath::Max(Top, Floor + 220.f));
	DropPos[Index] = P;
}

void AIoAWeather::UpdateDrops(float DeltaSeconds, const FVector& Camera)
{
	TracesThisFrame = 0;
	const int32 Wanted = FMath::RoundToInt(MaxDrops * FMath::SmoothStep(0.f, 1.f, RainAmount));
	if (Wanted == 0 && ActiveDrops == 0)
	{
		if (Floors.Num() > 0)
		{
			Floors.Reset();
		}
		return;
	}

	const FVector Velocity = FVector(0.f, 0.f, -FallSpeed) + GetWind() * 0.6f;
	const FVector Dir = Velocity.GetSafeNormal();
	const FVector Step = Velocity * DeltaSeconds;
	const FVector Scale(DropSize.X / 100.f, DropSize.Y / 100.f, 1.f);
	const FVector Hidden = FVector::ZeroVector;

	for (int32 i = 0; i < MaxDrops; ++i)
	{
		if (i >= Wanted)
		{
			if (i < ActiveDrops)
			{
				DropXforms[i] = FTransform(FQuat::Identity, Camera, Hidden);
			}
			continue;
		}
		FVector& P = DropPos[i];
		if (i >= ActiveDrops)
		{
			RespawnDrop(i, Camera, true);
		}
		else
		{
			P += Step;
			const float DX = P.X - Camera.X, DY = P.Y - Camera.Y;
			if (DX * DX + DY * DY > FMath::Square(DropRadius * 1.2f) || P.Z < FloorAt(P, Camera))
			{
				RespawnDrop(i, Camera, false);
			}
		}
		FVector ToCam = Camera - P;
		ToCam.Z = 0.f;
		if (!ToCam.Normalize())
		{
			ToCam = FVector::ForwardVector;
		}
		DropXforms[i] = FTransform(FRotationMatrix::MakeFromXZ(Dir, ToCam).ToQuat(), P, Scale);
	}
	ActiveDrops = Wanted;
	Drops->BatchUpdateInstancesTransforms(0, DropXforms, true, true, true);

	// Forget cells far behind.
	if (Floors.Num() > 4000)
	{
		const float Limit = FMath::Square(DropRadius * 2.f);
		for (auto It = Floors.CreateIterator(); It; ++It)
		{
			const FVector2D C((It.Key().X + 0.5f) * RainCellSize, (It.Key().Y + 0.5f) * RainCellSize);
			if (FVector2D::DistSquared(C, FVector2D(Camera)) > Limit)
			{
				It.RemoveCurrent();
			}
		}
	}
}

void AIoAWeather::FindSky()
{
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		BaseSun = Sun.IsValid() ? Sun->Intensity : 0.f;
		break;
	}
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		SkyLight = It->GetLightComponent();
		BaseSkyLight = SkyLight.IsValid() ? SkyLight->Intensity : 0.f;
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		Fog = It->GetComponent();
		BaseFog = Fog.IsValid() ? Fog->FogDensity : 0.f;
		BaseFogGlow = Fog.IsValid() ? Fog->FogInscatteringLuminance : FLinearColor::Black;
		break;
	}
	for (TActorIterator<AVolumetricCloud> It(GetWorld()); It; ++It)
	{
		Clouds = It->FindComponentByClass<UVolumetricCloudComponent>();
		UMaterialInterface* CloudMaterial = Clouds.IsValid() ? Clouds->Material.LoadSynchronous() : nullptr;
		if (CloudMaterial)
		{
			CloudMID = UMaterialInstanceDynamic::Create(CloudMaterial, this);
			CloudMID->GetScalarParameterValue(CoverageParam, BaseCoverage);
			CloudMID->GetVectorParameterValue(LightningColorParam, BaseLightningColor);
			Clouds->SetMaterial(CloudMID);
		}
		break;
	}
}

void AIoAWeather::UpdateSky()
{
	const float A = FMath::SmoothStep(0.f, 1.f, RainAmount);
	const AIoADayCycle* Day = AIoADayCycle::Get(this);
	const float Night = Day ? Day->GetNightAmount() : 0.f;
	const float SunNow = Day ? Day->GetLightIntensity(BaseSun) : BaseSun;
	if (FMath::Abs(A - AppliedSkyAmount) < 0.002f && FMath::Abs(Night - AppliedNight) < 0.002f && FMath::Abs(SunNow - AppliedSun) < 0.002f
		&& FMath::Abs(StormAmount - AppliedStorm) < 0.002f)
	{
		return;
	}
	AppliedSkyAmount = A;
	AppliedNight = Night;
	AppliedSun = SunNow;
	AppliedStorm = StormAmount;
	const float StormLight = FMath::Lerp(1.f, StormLightScale, FMath::SmoothStep(0.f, 1.f, StormAmount));
	if (Sun.IsValid())
	{
		Sun->SetIntensity(SunNow * FMath::Lerp(1.f, RainSunScale, A) * StormLight);
	}
	if (SkyLight.IsValid())
	{
		SkyLight->SetIntensity(BaseSkyLight * FMath::Lerp(1.f, Day ? Day->NightSkyLightScale : 1.f, Night) * FMath::Lerp(1.f, RainSkyLightScale, A) * StormLight * (1.f + FlashSkyLight * AppliedFlash));
	}
	if (Fog.IsValid())
	{
		Fog->SetFogDensity(BaseFog * FMath::Lerp(1.f, RainFogScale, A));
		Fog->SetFogInscatteringColor(BaseFogGlow * FMath::Lerp(1.f, Day ? Day->NightFogGlow : 1.f, Night));
	}
	if (CloudMID)
	{
		CloudMID->SetScalarParameterValue(CoverageParam, FMath::Lerp(BaseCoverage, RainCloudCoverage, A));
		CloudMID->SetScalarParameterValue(StormParam, A);
		CloudMID->SetVectorParameterValue(LightningColorParam, BaseLightningColor * (1.f + 6.f * AppliedFlash));
	}
}

void AIoAWeather::UpdateSound(const FVector& Camera)
{
	// Under a roof the weather sounds muffled and a bit quieter.
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const bool bCovered = Pawn && IsSheltered(Pawn->GetActorLocation() + FVector(0.f, 0.f, 60.f), Pawn);
	SoundShelter = FMath::FInterpConstantTo(SoundShelter, bCovered ? 1.f : 0.f, GetWorld()->GetDeltaSeconds(), 2.f);
	const float Cutoff = FMath::Lerp(20000.f, 1800.f, SoundShelter);
	const float Muffled = FMath::Lerp(1.f, 0.5f, SoundShelter);
	auto Play = [this, Cutoff](UAudioComponent* Audio, float Volume)
	{
		Audio->SetVolumeMultiplier(Volume);
		Audio->SetLowPassFilterEnabled(SoundShelter > 0.01f);
		Audio->SetLowPassFilterFrequency(Cutoff);
	};

	// Surf on both sides of the shoreline, then swell and the open sea's wind further out.
	const float Step = GetWorld()->GetDeltaSeconds();
	BeachMix = FMath::FInterpConstantTo(BeachMix, 1.f - FMath::SmoothStep(800.f, 8000.f, FMath::Abs(ShoreDistance)), Step, 0.4f);
	OpenSeaMix = FMath::FInterpConstantTo(OpenSeaMix, FMath::SmoothStep(300.f, 6000.f, ShoreDistance), Step, 0.4f);
	SeaWindMix = FMath::FInterpConstantTo(SeaWindMix, FMath::SmoothStep(1500.f, 8000.f, ShoreDistance), Step, 0.4f);
	const float Sea = SeaVolume * UIoAAudioSettings::Get(EIoAVolume::Sea) * FMath::Lerp(0.5f, 1.f, GetSeaForce()) * Muffled;
	Play(BeachAudio, Sea * BeachMix);
	Play(OpenSeaAudio, Sea * OpenSeaMix);

	if (WindSound)
	{
		const float Force = FMath::Clamp(WindStrength / FMath::Max(1.f, RainWind.Y), 0.f, 1.f);
		const float Volume = WindVolume * UIoAAudioSettings::Get(EIoAVolume::Wind) * Force * Muffled;
		const float AtSea = SeaWindSound ? SeaWindMix : 0.f;
		WindAudio->SetPitchMultiplier(FMath::Lerp(0.92f, 1.08f, Force));
		SeaWindAudio->SetPitchMultiplier(FMath::Lerp(0.92f, 1.08f, Force));
		Play(WindAudio, Volume * FMath::Cos(AtSea * UE_HALF_PI));
		Play(SeaWindAudio, Volume * FMath::Sin(AtSea * UE_HALF_PI));
	}
	if (!RainSound)
	{
		return;
	}
	const float Volume = RainVolume * UIoAAudioSettings::Get(EIoAVolume::Rain) * FMath::SmoothStep(0.f, 1.f, RainAmount);
	if (Volume <= 0.001f)
	{
		if (Sound->IsPlaying())
		{
			Sound->Stop();
		}
		return;
	}
	if (!Sound->IsPlaying())
	{
		Sound->Play(FMath::FRandRange(0.f, 8.f));
	}
	Sound->SetVolumeMultiplier(Volume * FMath::Lerp(1.f, 0.6f, SoundShelter));
	Sound->SetLowPassFilterEnabled(SoundShelter > 0.01f);
	Sound->SetLowPassFilterFrequency(Cutoff);
}
