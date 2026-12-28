// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "TypeMigratorCommandlet.h"
#include "TypeMigratorModule.h"
#include "TypeScanner.h"
#include "HeaderGenerator.h"
#include "ReferenceRemapper.h"
#include "BlueprintDumper.h"
#include "BlueprintRebuilder.h"
#include "BlueprintCppExporter.h"
#include "Engine/Blueprint.h"
#include "Misc/Paths.h"

UTypeMigratorCommandlet::UTypeMigratorCommandlet()
{
	IsServer = false;
	IsClient = false;
	IsEditor = true;
	LogToConsole = true;
	ShowErrorCount = false;
	UseCommandletResultAsExitCode = true;
}

int32 UTypeMigratorCommandlet::Main(const FString& Params)
{
	TArray<FString> Tokens;
	TArray<FString> Switches;
	TMap<FString, FString> ParamMap;
	ParseCommandLine(*Params, Tokens, Switches, ParamMap);

	const FString Mode = ParamMap.FindRef(TEXT("mode")).ToLower();
	const FString JsonPath = FPaths::ProjectSavedDir() / TEXT("TypeMigration/TypeMigrationData.json");

	if (Mode == TEXT("export") || Mode == TEXT("store"))
	{
		UE_LOG(LogTypeMigrator, Display, TEXT("Running Headless Action 1: Scanning & Code Generation..."));

		FTypeScanner Scanner;
		FTypeMigrationManifest Manifest = Scanner.ScanAndExtract();
		if (!Scanner.SaveManifestToJson(Manifest, JsonPath))
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Failed to save JSON manifest!"));
			return 1;
		}

		FHeaderGenerator Generator;
		Generator.GenerateHeaders(Manifest);
		UE_LOG(LogTypeMigrator, Display, TEXT("Step 1 Complete. Headers written. Compile project next."));
		return 0;
	}
	else if (Mode == TEXT("remap") || Mode == TEXT("replace"))
	{
		UE_LOG(LogTypeMigrator, Display, TEXT("Running Headless Action 2: Remapping References & Deleting Old Assets..."));

		FReferenceRemapper Remapper;
		if (!Remapper.ExecuteMigration(JsonPath))
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Failed during migration step!"));
			return 1;
		}
		UE_LOG(LogTypeMigrator, Display, TEXT("Step 2 Complete. All references remapped and old assets deleted."));
		return 0;
	}
	else if (Mode == TEXT("dump") || Mode == TEXT("dumpall") || Mode == TEXT("exportall"))
	{
		const FString OutDir = ParamMap.FindRef(TEXT("out"));
		UE_LOG(LogTypeMigrator, Display, TEXT("Running Headless Action 3: Dumping all Blueprints & Assets (Schema v%d)..."),
			FBlueprintDumper::CurrentSchemaVersion);

		if (!FBlueprintDumper::DumpAllProjectAssetsToJson(OutDir, true, true))
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Failed dumping assets to JSON!"));
			return 1;
		}
		return 0;
	}
	else if (Mode == TEXT("rebuild"))
	{
		const FString InputJson = ParamMap.FindRef(TEXT("input"));
		const FString TargetPath = ParamMap.FindRef(TEXT("target"));
		if (InputJson.IsEmpty() || TargetPath.IsEmpty())
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Usage: -mode=rebuild -input=<path.json> -target=/Game/Path/BP_Name"));
			return 1;
		}

		FString Error;
		UBlueprint* Rebuilt = FBlueprintRebuilder::RebuildBlueprintFromJsonFile(InputJson, TargetPath, &Error, false);
		if (!Rebuilt || Rebuilt->Status == BS_Error)
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Rebuild failed: %s"), *Error);
			return 1;
		}
		return 0;
	}
	else if (Mode == TEXT("tocpp"))
	{
		const FString InputBP = ParamMap.FindRef(TEXT("input"));
		const FString OutDir = ParamMap.FindRef(TEXT("out"));
		if (InputBP.IsEmpty())
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Usage: -mode=tocpp -input=/Game/Path/BP_Name.BP_Name [-out=<dir>]"));
			return 1;
		}

		UBlueprint* BP = LoadObject<UBlueprint>(nullptr, *InputBP);
		if (!BP)
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Failed to load Blueprint: %s"), *InputBP);
			return 1;
		}
		if (!FBlueprintCppExporter::ExportBlueprintToCpp(BP, OutDir))
		{
			UE_LOG(LogTypeMigrator, Error, TEXT("Failed exporting Blueprint C++ scaffold: %s"), *InputBP);
			return 1;
		}
		return 0;
	}

	UE_LOG(LogTypeMigrator, Error, TEXT("Invalid mode! Use -mode=export, -mode=remap, -mode=dump, -mode=rebuild, or -mode=tocpp"));
	return 1;
}
