// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class FJsonObject;

class TYPEMIGRATOR_API FBlueprintRebuilder
{
public:
	/** Loads a SchemaVersion 2 JSON dump from disk and rebuilds a Tier 1 Blueprint asset at TargetPackagePath. */
	static UBlueprint* RebuildBlueprintFromJsonFile(
		const FString& JsonFilePath,
		const FString& TargetPackagePath,
		FString* OutError = nullptr,
		bool bTransientOnly = false);

	/** Rebuilds a Tier 1 Blueprint (ParentClass, Interfaces, Variables, SCS Components, CDOOverrides) from an in-memory JSON object. */
	static UBlueprint* RebuildBlueprintFromJsonObject(
		const TSharedPtr<FJsonObject>& AssetJson,
		const FString& TargetPackagePath,
		FString* OutError = nullptr,
		bool bTransientOnly = false);
};
