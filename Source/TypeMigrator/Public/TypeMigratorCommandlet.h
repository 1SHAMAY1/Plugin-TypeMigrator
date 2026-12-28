// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "TypeMigratorCommandlet.generated.h"

UCLASS()
class UTypeMigratorCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UTypeMigratorCommandlet();

	/** Entry point for headless execution */
	virtual int32 Main(const FString& Params) override;
};
