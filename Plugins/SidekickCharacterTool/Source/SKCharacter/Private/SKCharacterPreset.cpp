// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SKCharacterPreset.h"

#if WITH_EDITOR
void USKCharacterPreset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	// UE_LOG(LogTemp, Display, TEXT("Property Changed %s"), *PropertyChangedEvent.Property->GetFName().ToString());
	UObject::PostEditChangeProperty(PropertyChangedEvent);
	OnObjectChanged.Broadcast();
	UE_LOG(LogTemp, Warning, TEXT("USKCharacterPreset::PostEditChangeProperty"));

	// Source Texture Changed
	FName ChangedProp = PropertyChangedEvent.MemberProperty 
						   ? PropertyChangedEvent.MemberProperty->GetFName()
						   : NAME_None;

	if (ChangedProp == GET_MEMBER_NAME_CHECKED(USKCharacterPreset, SourceTexture))
	{
		UE_LOG(LogTemp, Warning, TEXT("MyTexture was changed!"));
		// todo: Trigger temporary memory material population

		// TemporaryTexture
	}
}

#endif