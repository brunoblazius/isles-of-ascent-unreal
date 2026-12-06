// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "SQLiteDatabaseConnection.h"

class SYNTYSQLITECORE_API FSyntySqliteCoreModule : public IModuleInterface
{

    
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
    
};
