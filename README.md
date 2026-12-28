# TypeMigrator — Unreal Engine 5.8+ Editor Plugin

> Editor-only C++ utility for **Unreal Engine 5.8+** that migrates `UserDefinedStruct` / `UserDefinedEnum` assets to native C++ headers, dumps Blueprints to AI-ready **Schema v2 JSON**, rebuilds Tier 1 Blueprints from JSON, and exports Tier 1 C++ class scaffolds.

[![License: MIT](https://img.shields.io/badge/License-MIT-gold.svg)](LICENSE)
[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.8%2B-black.svg?logo=unrealengine)](https://www.unrealengine.com)
[![Tests](https://img.shields.io/badge/Tests-5%2F5%20Passing-brightgreen.svg)]()
[![Module Type](https://img.shields.io/badge/Module-Editor--Only-blue.svg)]()

---

![TypeMigrator Banner](Resources/social-preview.png)

## Features

1. **Blueprint Type Migration to Native C++ (`HeaderGenerator` + `ReferenceRemapper`)**
   - Scans `/Game` and project-owned `Plugins/` for `UUserDefinedStruct` and `UUserDefinedEnum`.
   - Generates clean `MigratedEnums.h` and `MigratedStructs.h` with topological dependency resolution, GUID-stripped member names, default primitive initializers, and escaped `DisplayName` metadata.
   - Safe field-by-field `operator==`, `operator!=`, and `HashCombine`-based `GetTypeHash()` (no `FMemory::Memcmp` / `FCrc::MemCrc32` UB; omits `GetTypeHash` when a struct contains `TArray`, `TMap`, `TSet`, or `FText`).
   - Remaps Blueprint variables, CDO property values, and graph pins to the new native C++ types and cleans up deprecated Blueprint assets.

2. **AI-Ready Blueprint JSON Dumper (`SchemaVersion: 2`)**
   - Exports Blueprints to `Saved/BlueprintDump/<AssetPath>.json`.
   - Captures `ParentClass`, `ImplementedInterfaces`, `CDOOverrides` (diff vs `ParentClass` CDO), `CDODefaults` (full CDO snapshot, enabled by default), `SimpleConstructionScript` component trees, member variables (including `PinSubCategory`, full `SubCategoryObject` `GetPathName()`, and map `PinValueType`), and full node graphs with `K2Node` metadata (`CallFunction`, `VariableGet`/`Set`, `Event`, `CustomEvent`, `DynamicCast`, `MakeStruct`/`BreakStruct`, `MacroInstance`).

3. **Tier 1 JSON → Blueprint Rebuilder (`FBlueprintRebuilder`)**
   - Reconstructs a Blueprint asset from a Schema v2 JSON dump, preserving variables, `PinSubCategory` (including UE 5.8 `PC_Real` → `double`), containers (`Array`/`Set`/`Map`), and component templates.

4. **Tier 1 Blueprint → C++ Exporter (`FBlueprintCppExporter`)**
   - Generates `.h` and `.cpp` C++ class scaffolds from a Blueprint with forward-declared SCS components, `UPROPERTY` member variables, `UCLASS`/`GENERATED_BODY()`, `CreateDefaultSubobject` constructor wiring, `CDOOverrides` comments, and function graph stubs.

---

## Installation

### From Release ZIP (Recommended)
1. Download `TypeMigrator-UE5.8-v1.0.0.zip` from [Releases](https://github.com/1SHAMAY1/Plugin-TypeMigrator/releases/tag/v1.0.0).
2. Extract the `TypeMigrator` folder into `<YourProject>/Plugins/`.
3. Open Unreal Editor and confirm **TypeMigrator** is enabled under **Edit > Plugins > Editor**.

### From Git
```bash
cd YourProject/Plugins
git clone https://github.com/1SHAMAY1/Plugin-TypeMigrator.git TypeMigrator
```

Pre-compiled Win64 editor binaries (`UnrealEditor-TypeMigrator.dll` + `UnrealEditor.modules`) are included. This is an **Editor-only** module (`"Type": "Editor"`) and is never packaged into game runtime builds.

---

## Usage

### Editor Toolbar
Open the **Type Migrator** dropdown in the Level Editor toolbar to run:
- **Export Structs & Enums to C++ Headers**
- **Remap References & Clean Old Assets**
- **Dump All Blueprints to JSON**

### Headless CLI (`UnrealEditor-Cmd.exe`)
```bat
UnrealEditor-Cmd.exe "YourProject.uproject" -run=TypeMigrator -mode=<mode> -unattended -nopause -stdout -NoLoadingScreen
```

| Mode | Flags | Description |
| :--- | :--- | :--- |
| `-mode=export` | — | Scans `/Game` and project `Plugins/` and writes `MigratedEnums.h` & `MigratedStructs.h`. |
| `-mode=remap` | — | Remaps Blueprint references to native C++ types and removes old BP assets. |
| `-mode=dump` | — | Dumps Blueprints to Schema v2 JSON in `Saved/BlueprintDump/`. |
| `-mode=rebuild` | `-input=<file.json> -target=/Game/...` | Rebuilds a Blueprint asset from a Schema v2 JSON dump. |
| `-mode=tocpp` | `-input=/Game/... [-out=<dir>]` | Exports `.h`/`.cpp` C++ class scaffold (defaults to `Saved/BlueprintCppExport/`). |

---

## Verified Automated Tests (UE 5.8.4)

`5/5` headless automation tests passing (`EXIT CODE: 0`, 0 warnings, 0 errors):

- `TypeMigrator.CppExporter.GeneratesValidClassScaffold`
- `TypeMigrator.Dumper.SchemaV2CDOAndNodeMetadata`
- `TypeMigrator.HeaderGen.SafeEqualityAndHashForStrings`
- `TypeMigrator.Rebuilder.JsonToBlueprintRoundTrip`
- `TypeMigrator.Scope.ProjectPluginsAndNoDialogHeadless`

Run locally:
```bat
UnrealEditor-Cmd.exe "YourProject.uproject" -NullRHI -NoSound -unattended -nopause -ExecCmds="Automation RunTests TypeMigrator; Quit" -TestExit="Automation Test Queue Empty"
```

---

## Part of the Unreal Essential Suite

Explore the full suite and live portal: [Unreal Essential Suite](https://1shamay1.github.io/Unreal-Essential-Suite/)

## License

Distributed under the [MIT License](LICENSE). Free for commercial and personal Unreal Engine projects.
