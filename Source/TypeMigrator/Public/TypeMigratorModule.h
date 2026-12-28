// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTypeMigrator, Log, All);

class FTypeMigratorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenuExtensions();
	void OnStoreDataAndGenerateHeaders();
	void OnReplaceReferencesAndCleanup();
	void OnDumpAllAssetsToJson();
	void OnRebuildBlueprintFromJson();
	void OnExportBlueprintToCpp();
};
