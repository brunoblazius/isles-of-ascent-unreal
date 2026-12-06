// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SyntySqliteCoreModule.h"

#define LOCTEXT_NAMESPACE "FSyntySqliteCoreModule"

void FSyntySqliteCoreModule::StartupModule()
{

}

void FSyntySqliteCoreModule::ShutdownModule()
{
	// The database connection is owned by USidekickDBSubsystem and torn down by the engine via
	// its Deinitialize(). Do not call Deinitialize() here - the engine already does, and a manual
	// call would close/free the connection twice.
}



#undef LOCTEXT_NAMESPACE
    
IMPLEMENT_MODULE(FSyntySqliteCoreModule, SyntySqliteCore)