#include "IoAHitShake.h"

void UIoAHitShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	OutInfo.Duration = FCameraShakeDuration(Duration);
}

void UIoAHitShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	Elapsed = 0.f;
}

void UIoAHitShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Elapsed += Params.DeltaTime;
	const float Alpha = FMath::Clamp(Elapsed / FMath::Max(Duration, 0.01f), 0.f, 1.f);
	// Full strength at once, fading out quadratically: a kick, not a rumble.
	const float Wave = FMath::Sin(Elapsed * Frequency * 2.f * UE_PI) * FMath::Square(1.f - Alpha) * Amplitude * Params.GetTotalScale();
	OutResult.Location = FVector(-Wave, 0.f, Wave * 0.4f);
	OutResult.Rotation = FRotator(Wave * 0.35f, 0.f, 0.f);
}

bool UIoAHitShakePattern::IsFinishedImpl() const
{
	return Elapsed >= Duration;
}

UIoAHitShake::UIoAHitShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;
	SetRootShakePattern(CreateDefaultSubobject<UIoAHitShakePattern>(TEXT("Pattern")));
}
