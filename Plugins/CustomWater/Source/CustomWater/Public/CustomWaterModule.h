// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Logging/LogMacros.h"
#include "Modules/ModuleInterface.h"

class ICustomWaterEditorServices;

//////////////////////////////////////////////////////////////////////////
// ICustomWaterModuleInterface

CUSTOMWATER_API DECLARE_LOG_CATEGORY_EXTERN(LogCustomWater, Log, All);


class ICustomWaterModuleInterface : public IModuleInterface
{
public:
#if WITH_EDITOR
	virtual CUSTOMWATER_API void SetWaterEditorServices(ICustomWaterEditorServices* InWaterEditorServices) = 0;
	virtual CUSTOMWATER_API ICustomWaterEditorServices* GetWaterEditorServices() const = 0;
#endif // WITH_EDITOR
};

#if UE_ENABLE_INCLUDE_ORDER_DEPRECATED_IN_5_2
#include "CoreMinimal.h"
#include "Stats/Stats.h"
#endif
