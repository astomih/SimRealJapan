#pragma once
#include "Commandlets/Commandlet.h"
#include "DWGenerateCommandlet.generated.h"

UCLASS()
class UDWGenerateCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UDWGenerateCommandlet();
    virtual int32 Main(const FString& Params) override;
};
