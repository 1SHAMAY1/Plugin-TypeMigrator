# TypeMigrator — User Guide & Developer Manual

> **Plugin Version:** 1.0.0  
> **Target Engine:** Unreal Engine 5.8+  
> **Module Type:** Editor-only (`TypeMigrator`)  
> **Verified Tests:** `5/5` headless automation tests passing on UE 5.8.4 (`0` warnings, `0` errors)  
> **Author:** Shankharaj Datta · **License:** MIT

---

## Table of Contents
1. [Installation](#1-installation)
2. [Directory Structure](#2-directory-structure)
3. [Core Capabilities](#3-core-capabilities)
4. [Commandlet Modes](#4-commandlet-modes)
5. [Schema v2 Blueprint JSON Output](#5-schema-v2-blueprint-json-output)
6. [Automated Verification](#6-automated-verification)

---

## 1. Installation
1. Download `TypeMigrator-UE5.8-v1.0.0.zip` or clone into `<YourProject>/Plugins/TypeMigrator/`.
2. Launch Unreal Editor and enable **TypeMigrator** under **Edit → Plugins → Editor**.
3. Use via the Editor commandlet (`UnrealEditor-Cmd.exe`) or the C++ classes under `Source/TypeMigrator/Public/`.

---

## 2. Directory Structure

```text
Plugin-TypeMigrator/
├── Config/
│   └── FilterPlugin.ini
├── docs/
│   ├── ARCHITECTURE.md
│   └── USER_GUIDE.md
├── Resources/
│   ├── Icon128.png
│   ├── social-preview.png
│   ├── social-preview.svg
│   └── TypeMigratorIcon.svg
├── Source/
│   └── TypeMigrator/
│       ├── Private/
│       │   ├── Tests/
│       │   │   └── TypeMigratorTests.cpp
│       │   ├── BlueprintCppExporter.cpp
│       │   ├── BlueprintDumper.cpp
│       │   ├── BlueprintRebuilder.cpp
│       │   ├── HeaderGenerator.cpp
│       │   ├── ReferenceRemapper.cpp
│       │   ├── TypeMigratorCommandlet.cpp
│       │   ├── TypeMigratorModule.cpp
│       │   └── TypeScanner.cpp
│       ├── Public/
│       │   ├── BlueprintCppExporter.h
│       │   ├── BlueprintDumper.h
│       │   ├── BlueprintRebuilder.h
│       │   ├── HeaderGenerator.h
│       │   ├── ReferenceRemapper.h
│       │   ├── TypeMigratorCommandlet.h
│       │   ├── TypeMigratorModule.h
│       │   └── TypeScanner.h
│       └── TypeMigrator.Build.cs
├── .gitattributes
├── .gitignore
├── CHANGELOG.md
├── CODE_OF_CONDUCT.md
├── CONTRIBUTING.md
├── LICENSE
├── README.md
├── RELEASE_NOTES.md
├── SECURITY.md
└── TypeMigrator.uplugin
```

---

## 3. Core Capabilities
| Class | Purpose |
| :--- | :--- |
| **`TypeScanner`** | Scans `/Game` (or target paths) for `UserDefinedStruct` and `UserDefinedEnum` assets. |
| **`HeaderGenerator`** | Emits clean UE 5.8 C++ headers with field-by-field `operator==` and `HashCombine` `GetTypeHash`. |
| **`ReferenceRemapper`** | Remaps asset references from legacy Blueprint types to native C++ types. |
| **`BlueprintDumper`** | Exports Blueprint assets to AI-ready **Schema v2 JSON**. |
| **`BlueprintRebuilder`** | Rebuilds Tier 1 Blueprints from Schema v2 JSON. |
| **`BlueprintCppExporter`** | Exports Tier 1 C++ class header/source scaffolds from Schema v2 JSON. |

---

## 4. Commandlet Modes
Run headless via `UnrealEditor-Cmd.exe`:
```powershell
# Dump Blueprints to Schema v2 JSON
UnrealEditor-Cmd.exe "<YourProject>.uproject" -run=TypeMigrator -mode=dump -unattended -nopause -nullrhi

# Rebuild Tier 1 Blueprints from JSON
UnrealEditor-Cmd.exe "<YourProject>.uproject" -run=TypeMigrator -mode=rebuild -unattended -nopause -nullrhi

# Export Tier 1 C++ class scaffolds
UnrealEditor-Cmd.exe "<YourProject>.uproject" -run=TypeMigrator -mode=tocpp -unattended -nopause -nullrhi
```

---

## 5. Schema v2 Blueprint JSON Output
The dumper captures structured context designed so both engineers and AI coding tools avoid guessing Blueprint fields:
- Class Default Object (**CDO**) diffs + full snapshots
- Simple Construction Script (**SCS**) component hierarchy
- Variables with exact types, `PinSubCategory`, and safe `TryGetStringField` Map terminal handling (zero `LogJson` warnings on non-Map variables)
- `K2Node` graph metadata and pin connections

---

## 6. Automated Verification
Run all **5** headless automation tests in UE 5.8+:
```powershell
UnrealEditor-Cmd.exe "<YourProject>.uproject" `
  -ExecCmds="Automation RunTests TypeMigrator; Quit" `
  -unattended -nopause -nullrhi -nosplash -NoSound
```
Test suite location: `Source/TypeMigrator/Private/Tests/TypeMigratorTests.cpp`.

---

## Complete C++ API Reference (Extracted from Headers)

> Editor-only C++ plugin — accessed via C++ includes, Editor toolbar, or `UnrealEditor-Cmd.exe` commandlet (no Blueprint UFUNCTION nodes exposed).

### `BlueprintDumper` (`Source\TypeMigrator\Public\BlueprintDumper.h`)

| Signature | Access |
| :--- | :---: |
| `static TArray<FString> CollectScanPackagePaths(bool bIncludeProjectPlugins)` | C++ |
| `static TSharedPtr<FJsonObject> DumpGraphNodeToJson(UEdGraphNode* Node)` | C++ |
| `static TSharedPtr<FJsonObject> DumpBlueprintData(UBlueprint* Blueprint, bool bIncludeInheritedCDODefaults)` | C++ |
| `static TSharedPtr<FJsonObject> DumpComponentsToJson(UBlueprint* Blueprint)` | C++ |
| `static TSharedPtr<FJsonObject> DumpGraphToJson(UEdGraph* Graph)` | C++ |
| `static TSharedPtr<FJsonObject> DumpCDOPropertiesToJson(UObject* Object, UObject* DefaultObjectForDiff)` | C++ |
| `static void AppendK2NodeMetadata(UEdGraphNode* Node, FJsonObject& OutNodeJson)` | C++ |

### `HeaderGenerator` (`Source\TypeMigrator\Public\HeaderGenerator.h`)

| Signature | Access |
| :--- | :---: |
| `void GenerateHeaders(const FTypeMigrationManifest& Manifest)` | C++ |
| `static FString GenerateEnumHeader(const FEnumManifestInfo& EnumInfo)` | C++ |
| `static FString GenerateStructHeader(const FStructManifestInfo& StructInfo)` | C++ |
| `static FString EscapeMetaString(const FString& InValue)` | C++ |
| `static FString GetDefaultInitializerForType(const FString& CppType)` | C++ |
| `static bool IsTypeDirectlyHashable(const FString& CppType)` | C++ |
| `void SortStructsTopologically(TArray<FStructManifestInfo>& InOutStructs)` | C++ |

### `ReferenceRemapper` (`Source\TypeMigrator\Public\ReferenceRemapper.h`)

| Signature | Access |
| :--- | :---: |
| `bool ExecuteMigration(const FString& JsonManifestPath)` | C++ |
| `void RemapBlueprintVariables(class UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap, const TMap<FString, UEnum*>& EnumMap)` | C++ |
| `void RemapGraphNodes(class UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap)` | C++ |
| `void DeleteOldAssets(const TArray<FString>& OldAssetPaths)` | C++ |

### `TypeMigratorCommandlet` (`Source\TypeMigrator\Public\TypeMigratorCommandlet.h`)

| Signature | Access |
| :--- | :---: |
| `virtual int32 Main(const FString& Params) override` | C++ |

### `TypeMigratorModule` (`Source\TypeMigrator\Public\TypeMigratorModule.h`)

| Signature | Access |
| :--- | :---: |
| `virtual void StartupModule() override` | C++ |
| `virtual void ShutdownModule() override` | C++ |
| `void RegisterMenuExtensions()` | C++ |
| `void OnStoreDataAndGenerateHeaders()` | C++ |
| `void OnReplaceReferencesAndCleanup()` | C++ |
| `void OnDumpAllAssetsToJson()` | C++ |
| `void OnRebuildBlueprintFromJson()` | C++ |
| `void OnExportBlueprintToCpp()` | C++ |

### `TypeScanner` (`Source\TypeMigrator\Public\TypeScanner.h`)

| Signature | Access |
| :--- | :---: |
| `bool SaveManifestToJson(const FTypeMigrationManifest& Manifest, const FString& FilePath)` | C++ |
| `void ExtractEnums(FTypeMigrationManifest& OutManifest)` | C++ |
| `void ExtractStructs(FTypeMigrationManifest& OutManifest)` | C++ |
| `void ExtractOccurrences(FTypeMigrationManifest& OutManifest)` | C++ |
| `FString ConvertPropertyToCppType(const FProperty* Prop)` | C++ |
