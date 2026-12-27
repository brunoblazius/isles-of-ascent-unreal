#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IoAAudioSettings.generated.h"

/** Volumes the player sets (Configurações, "Som"). */
enum class EIoAVolume : uint8
{
	General,
	Wind,
	Rain,
	Sea,
	Count
};

/**
 * The player's volumes, 0 to 1, kept with this machine's game settings (GameUserSettings.ini, [IoA.Audio]).
 * General turns the whole game up or down and is applied here, also to each map as it starts; the others are
 * read by whoever plays that sound (AIoAWeather).
 */
UCLASS()
class ISLESOFASCENT_API UIoAAudioSettings : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static float Get(EIoAVolume Volume);

	/** Changes a volume, heard at once. Kept on disk only after Save(). */
	static void Set(const UObject* WorldContext, EIoAVolume Volume, float Value);

	static void Save();

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
