// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "SKCharacterEditor.h"
#include "FSKCharacterEditorStyle.h"
#include "SKCharacterEditorCommands.h"

#define LOCTEXT_NAMESPACE "FSKCharacterEditorModule"

DEFINE_LOG_CATEGORY(LogSKCharacterEditor);

void FSKCharacterEditorModule::StartupModule()
{
    UE_LOG(LogSKCharacterEditor, Display, TEXT("SKCharacterEditorModule Startup"));
    FSKCharacterEditorStyle::Initialize();

    FSKCharacterEditorCommands::Register();
}

void FSKCharacterEditorModule::ShutdownModule()
{
    UE_LOG(LogSKCharacterEditor, Display, TEXT("SKCharacterEditorModule Shutdown"));
    FSKCharacterEditorStyle::Shutdown();
    
    FSKCharacterEditorCommands::Unregister();
}

#undef LOCTEXT_NAMESPACE
    
IMPLEMENT_MODULE(FSKCharacterEditorModule, SKCharacterEditor)