#include "IoAAudioSettings.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* VolumeSection = TEXT("IoA.Audio");
	constexpr int32 Volumes = static_cast<int32>(EIoAVolume::Count);
	const TCHAR* VolumeKeys[Volumes] = { TEXT("General"), TEXT("Wind"), TEXT("Rain"), TEXT("Sea") };
	const float VolumeDefaults[Volumes] = { 1.f, 0.6f, 1.f, 1.f };

	/** This machine's volumes, read from disk the first time. */
	float* Values()
	{
		static float Stored[Volumes];
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			for (int32 Index = 0; Index < Volumes; ++Index)
			{
				Stored[Index] = VolumeDefaults[Index];
				GConfig->GetFloat(VolumeSection, VolumeKeys[Index], Stored[Index], GGameUserSettingsIni);
				Stored[Index] = FMath::Clamp(Stored[Index], 0.f, 1.f);
			}
		}
		return Stored;
	}

	void ApplyGeneral(const UWorld* World)
	{
		if (FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr)
		{
			Device->SetTransientPrimaryVolume(UIoAAudioSettings::Get(EIoAVolume::General));
		}
	}
}

float UIoAAudioSettings::Get(EIoAVolume Volume)
{
	return Values()[static_cast<int32>(Volume)];
}

void UIoAAudioSettings::Set(const UObject* WorldContext, EIoAVolume Volume, float Value)
{
	Values()[static_cast<int32>(Volume)] = FMath::Clamp(Value, 0.f, 1.f);
	if (Volume == EIoAVolume::General && WorldContext)
	{
		ApplyGeneral(WorldContext->GetWorld());
	}
}

void UIoAAudioSettings::Save()
{
	for (int32 Index = 0; Index < Volumes; ++Index)
	{
		GConfig->SetFloat(VolumeSection, VolumeKeys[Index], Values()[Index], GGameUserSettingsIni);
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UIoAAudioSettings::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ApplyGeneral(&InWorld);
}

bool UIoAAudioSettings::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
