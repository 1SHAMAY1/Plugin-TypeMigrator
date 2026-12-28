// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"

class FReferenceRemapper
{
public:
	bool ExecuteMigration(const FString& JsonManifestPath);

private:
	void RemapBlueprintVariables(class UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap, const TMap<FString, UEnum*>& EnumMap);
	void RemapGraphNodes(class UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap);
	void DeleteOldAssets(const TArray<FString>& OldAssetPaths);
};
