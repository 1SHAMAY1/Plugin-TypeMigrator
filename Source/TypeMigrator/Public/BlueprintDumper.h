// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"

class UBlueprint;
class UEdGraph;
class UEdGraphNode;
class FJsonObject;

class TYPEMIGRATOR_API FBlueprintDumper
{
public:
	static constexpr int32 CurrentSchemaVersion = 2;

	/** Dumps every project asset under /Game (and optionally enabled project content plugins) to Saved/BlueprintDump/. */
	static bool DumpAllProjectAssetsToJson(
		const FString& OutputDirectory = TEXT(""),
		bool bIncludeInheritedCDODefaults = true,
		bool bScanProjectPlugins = true);

	/** Public testable API returning SchemaVersion 2 JSON for a single Blueprint (no disk write). */
	static TSharedPtr<FJsonObject> DumpBlueprintToJsonObject(
		UBlueprint* Blueprint,
		bool bIncludeInheritedCDODefaults = true);

	/** Collects /Game plus optionally enabled project-owned content plugins (excludes /Engine and Marketplace plugins). */
	static TArray<FString> CollectScanPackagePaths(bool bIncludeProjectPlugins);

	/** Dumps a single graph node including exact K2Node metadata. */
	static TSharedPtr<FJsonObject> DumpGraphNodeToJson(UEdGraphNode* Node);

private:
	static TSharedPtr<FJsonObject> DumpBlueprintData(UBlueprint* Blueprint, bool bIncludeInheritedCDODefaults);
	static TSharedPtr<FJsonObject> DumpComponentsToJson(UBlueprint* Blueprint);
	static TSharedPtr<FJsonObject> DumpGraphToJson(UEdGraph* Graph);
	static TSharedPtr<FJsonObject> DumpCDOPropertiesToJson(UObject* Object, UObject* DefaultObjectForDiff);
	static void AppendK2NodeMetadata(UEdGraphNode* Node, FJsonObject& OutNodeJson);
};
