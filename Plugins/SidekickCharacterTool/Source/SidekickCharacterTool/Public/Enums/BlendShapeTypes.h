// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once


UENUM()
enum class EBlendShapeType : int32
{
	// Specify the starting value as 0 to ensure values match server side values.
	Feminine = 0,
	Heavy,
	Skinny,
	Bulk,
	/** MAX - invalid */
	Max UMETA(Hidden),
};