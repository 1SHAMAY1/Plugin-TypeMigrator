// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"

class UBlueprint;

struct TYPEMIGRATOR_API FBlueprintCppExportResult
{
	FString ClassName;
	FString HeaderContent;
	FString SourceContent;
};

class TYPEMIGRATOR_API FBlueprintCppExporter
{
public:
	/** Generates clean Tier 1 C++ .h/.cpp class scaffolding from a Blueprint in memory (testable, zero disk IO). */
	static FBlueprintCppExportResult GenerateCppScaffold(UBlueprint* Blueprint);

	/** Writes generated .h/.cpp files into OutputDir (defaults to Saved/BlueprintCppExport/). */
	static bool ExportBlueprintToCpp(UBlueprint* Blueprint, const FString& OutputDir = TEXT(""));
};
