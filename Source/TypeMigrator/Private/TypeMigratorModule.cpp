// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "TypeMigratorModule.h"
#include "ToolMenus.h"
#include "TypeScanner.h"
#include "HeaderGenerator.h"
#include "ReferenceRemapper.h"
#include "BlueprintDumper.h"
#include "BlueprintRebuilder.h"
#include "BlueprintCppExporter.h"
#include "Misc/App.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY(LogTypeMigrator);

#define LOCTEXT_NAMESPACE "FTypeMigratorModule"

namespace
{
	void ShowInteractiveDialog(const FText& Message)
	{
		if (!FApp::IsUnattended() && !GIsAutomationTesting)
		{
			FMessageDialog::Open(EAppMsgType::Ok, Message);
		}
	}
}

void FTypeMigratorModule::StartupModule()
{
	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FTypeMigratorModule::RegisterMenuExtensions)
	);
}

void FTypeMigratorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
}

void FTypeMigratorModule::RegisterMenuExtensions()
{
	FToolMenuOwnerScoped OwnerScoped(this);
	UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar");
	if (!ToolbarMenu) return;

	FToolMenuSection& Section = ToolbarMenu->AddSection("TypeMigratorSection", LOCTEXT("TypeMigratorSection", "Type Migrator"));

	FToolMenuEntry ComboButtonEntry = FToolMenuEntry::InitComboButton(
		"TypeMigratorCombo",
		FUIAction(),
		FOnGetContent::CreateLambda([this]() {
			FMenuBuilder MenuBuilder(true, nullptr);

			MenuBuilder.AddMenuEntry(
				LOCTEXT("StoreAndGenLabel", "1. Store Data & Generate C++ Headers"),
				LOCTEXT("StoreAndGenTooltip", "Scans UserDefinedEnums/Structs, dumps defaults & occurrences to JSON, and generates .h files."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateRaw(this, &FTypeMigratorModule::OnStoreDataAndGenerateHeaders))
			);

			MenuBuilder.AddSeparator();

			MenuBuilder.AddMenuEntry(
				LOCTEXT("RemapAndCleanLabel", "2. Replace References & Clean Up"),
				LOCTEXT("RemapAndCleanTooltip", "Remaps BP variables and pins to compiled C++ types, injects saved values, and deletes old BP assets."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateRaw(this, &FTypeMigratorModule::OnReplaceReferencesAndCleanup))
			);

			MenuBuilder.AddSeparator();

			MenuBuilder.AddMenuEntry(
				LOCTEXT("DumpAllAssetsLabel", "3. Dump All Blueprints / Assets to JSON (Schema v2)"),
				LOCTEXT("DumpAllAssetsTooltip", "Exports project Blueprints, CDOOverrides, CDODefaults, SCS components, and K2Node metadata into Saved/BlueprintDump/."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateRaw(this, &FTypeMigratorModule::OnDumpAllAssetsToJson))
			);

			MenuBuilder.AddMenuEntry(
				LOCTEXT("RebuildBPLabel", "4. Rebuild Blueprint from JSON (CLI: -mode=rebuild)"),
				LOCTEXT("RebuildBPTooltip", "Use commandlet -run=TypeMigrator -mode=rebuild -input=<path.json> -target=/Game/Path/BP_Name for automated Tier 1 rebuild."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateRaw(this, &FTypeMigratorModule::OnRebuildBlueprintFromJson))
			);

			MenuBuilder.AddMenuEntry(
				LOCTEXT("ExportCppLabel", "5. Export Blueprint Skeleton to C++ (CLI: -mode=tocpp)"),
				LOCTEXT("ExportCppTooltip", "Use commandlet -run=TypeMigrator -mode=tocpp -input=/Game/Path/BP_Name.BP_Name to generate .h/.cpp scaffolding."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateRaw(this, &FTypeMigratorModule::OnExportBlueprintToCpp))
			);

			return MenuBuilder.MakeWidget();
		}),
		LOCTEXT("TypeMigratorBtnLabel", "Type Migrator"),
		LOCTEXT("TypeMigratorBtnTooltip", "Migrate types to C++, dump AI-ready Blueprint JSON v2, rebuild from JSON, or export C++ skeletons"),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Adjust")
	);

	Section.AddEntry(ComboButtonEntry);
}

void FTypeMigratorModule::OnStoreDataAndGenerateHeaders()
{
	FTypeScanner Scanner;
	FTypeMigrationManifest Manifest = Scanner.ScanAndExtract();

	const FString JsonPath = FPaths::ProjectSavedDir() / TEXT("TypeMigration/TypeMigrationData.json");
	if (Scanner.SaveManifestToJson(Manifest, JsonPath))
	{
		FHeaderGenerator Generator;
		Generator.GenerateHeaders(Manifest);

		ShowInteractiveDialog(LOCTEXT("Step1Complete",
			"Step 1 Completed successfully!\n\n1. Data saved to Saved/TypeMigration/\n2. C++ Headers generated in Source/<Project>/Public/MigratedTypes/\n\nCompile your C++ code (Ctrl+Alt+F11 or IDE), then run Step 2."));
	}
}

void FTypeMigratorModule::OnReplaceReferencesAndCleanup()
{
	const FString JsonPath = FPaths::ProjectSavedDir() / TEXT("TypeMigration/TypeMigrationData.json");
	FReferenceRemapper Remapper;

	if (Remapper.ExecuteMigration(JsonPath))
	{
		ShowInteractiveDialog(LOCTEXT("Step2Complete",
			"Step 2 Completed!\n\nAll references have been remapped to native C++ types, values re-injected, and old Blueprint assets removed."));
	}
}

void FTypeMigratorModule::OnDumpAllAssetsToJson()
{
	if (FBlueprintDumper::DumpAllProjectAssetsToJson())
	{
		ShowInteractiveDialog(LOCTEXT("DumpComplete",
			"Export Completed!\n\nAll Blueprints (Schema v2: CDOOverrides, CDODefaults, SCS components, K2Node metadata) saved into Saved/BlueprintDump/."));
	}
}

void FTypeMigratorModule::OnRebuildBlueprintFromJson()
{
	ShowInteractiveDialog(LOCTEXT("RebuildHint",
		"Run headless JSON->BP rebuild with:\n\nUnrealEditor-Cmd.exe <Project.uproject> -run=TypeMigrator -mode=rebuild -input=<path.json> -target=/Game/Path/BP_Name"));
}

void FTypeMigratorModule::OnExportBlueprintToCpp()
{
	ShowInteractiveDialog(LOCTEXT("ToCppHint",
		"Run headless BP->C++ skeleton export with:\n\nUnrealEditor-Cmd.exe <Project.uproject> -run=TypeMigrator -mode=tocpp -input=/Game/Path/BP_Name.BP_Name [-out=<dir>]"));
}

#undef LOCTEXT_NAMESPACE
IMPLEMENT_MODULE(FTypeMigratorModule, TypeMigrator)
