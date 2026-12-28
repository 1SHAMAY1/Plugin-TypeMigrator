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

## Complete C++ & Blueprint API Reference

> Verified directly from `Source/**/Public/*.h`. Every signature, access flag, and description below matches the actual header declarations.

### `FBlueprintCppExporter` (`Source/TypeMigrator/Public/BlueprintCppExporter.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `static bool ExportBlueprintToCpp(UBlueprint* Blueprint, const FString& OutputDir = TEXT(""))` | C++ (Editor) | Writes generated .h/.cpp files into OutputDir (defaults to Saved/BlueprintCppExport/). |

### `FBlueprintDumper` (`Source/TypeMigrator/Public/BlueprintDumper.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `static bool DumpAllProjectAssetsToJson(const FString& OutputDirectory = TEXT(""), bool bIncludeInheritedCDODefaults = true, bool bScanProjectPlugins = true)` | C++ (Editor) | Dumps every project asset under /Game (and optionally enabled project content plugins) to Saved/BlueprintDump/. |
| `static TSharedPtr<FJsonObject> DumpBlueprintToJsonObject(UBlueprint* Blueprint, bool bIncludeInheritedCDODefaults = true)` | C++ (Editor) | Public testable API returning SchemaVersion 2 JSON for a single Blueprint (no disk write). |
| `static TArray<FString> CollectScanPackagePaths(bool bIncludeProjectPlugins)` | C++ (Editor) | Collects /Game plus optionally enabled project-owned content plugins (excludes /Engine and Marketplace plugins). |
| `static TSharedPtr<FJsonObject> DumpGraphNodeToJson(UEdGraphNode* Node)` | C++ (Editor) | Dumps a single graph node including exact K2Node metadata. |

### `FBlueprintRebuilder` (`Source/TypeMigrator/Public/BlueprintRebuilder.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `static UBlueprint* RebuildBlueprintFromJsonFile(const FString& JsonFilePath, const FString& TargetPackagePath, FString* OutError = nullptr, bool bTransientOnly = false)` | C++ (Editor) | Loads a SchemaVersion 2 JSON dump from disk and rebuilds a Tier 1 Blueprint asset at TargetPackagePath. |
| `static UBlueprint* RebuildBlueprintFromJsonObject(const TSharedPtr<FJsonObject>& AssetJson, const FString& TargetPackagePath, FString* OutError = nullptr, bool bTransientOnly = false)` | C++ (Editor) | Rebuilds a Tier 1 Blueprint (ParentClass, Interfaces, Variables, SCS Components, CDOOverrides) from an in-memory JSON object. |

### `FHeaderGenerator` (`Source/TypeMigrator/Public/HeaderGenerator.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `void GenerateHeaders(const FTypeMigrationManifest& Manifest)` | C++ (Editor) | — |
| `static FString GenerateEnumHeader(const FEnumManifestInfo& EnumInfo)` | C++ (Editor) | Generates a single UENUM header block. Public for headless verification. |
| `static FString GenerateStructHeader(const FStructManifestInfo& StructInfo)` | C++ (Editor) | Generates a single USTRUCT header block with safe field-by-field == and HashCombine. |
| `static FString EscapeMetaString(const FString& InValue)` | C++ (Editor) | Escapes backslashes and double quotes for safe UMETA string literals. |
| `static FString GetDefaultInitializerForType(const FString& CppType)` | C++ (Editor) | Returns a safe default initializer literal for primitive C++ types, or empty if class/struct handles construction. |
| `static bool IsTypeDirectlyHashable(const FString& CppType)` | C++ (Editor) | Returns true when a generated field type supports GetTypeHash cleanly without UB. |

### `FReferenceRemapper` (`Source/TypeMigrator/Public/ReferenceRemapper.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `bool ExecuteMigration(const FString& JsonManifestPath)` | C++ (Editor) | — |

### `UTypeMigratorCommandlet` (`Source/TypeMigrator/Public/TypeMigratorCommandlet.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `virtual int32 Main(const FString& Params) override` | C++ (Editor) | Entry point for headless execution |

### `FTypeMigratorModule` (`Source/TypeMigrator/Public/TypeMigratorModule.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `virtual void StartupModule() override` | C++ (Editor) | — |
| `virtual void ShutdownModule() override` | C++ (Editor) | — |

### `FTypeScanner` (`Source/TypeMigrator/Public/TypeScanner.h`)

| Function Signature | Access | Purpose |
| :--- | :---: | :--- |
| `bool SaveManifestToJson(const FTypeMigrationManifest& Manifest, const FString& FilePath)` | C++ (Editor) | — |
