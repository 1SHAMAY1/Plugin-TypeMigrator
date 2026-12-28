# TypeMigrator — Architecture

**Module Type:** `Editor` (strictly editor-only; excluded from packaged game runtime builds).  
**Target Engine:** Unreal Engine 5.8+  
**Log Category:** `LogTypeMigrator`

## Components

| Class / File | Responsibility |
| :--- | :--- |
| `TypeScanner` | Discovers `UUserDefinedStruct` / `UUserDefinedEnum` assets in `/Game` and project-owned `Plugins/`. |
| `HeaderGenerator` | Emits `MigratedEnums.h` and `MigratedStructs.h` with topological ordering, GUID-stripped names, primitive defaults, escaped `DisplayName` metadata, and safe field-by-field `operator==` / `HashCombine` `GetTypeHash()` (omits `GetTypeHash` for `TArray`, `TMap`, `TSet`, `FText`). |
| `ReferenceRemapper` | Remaps Blueprint variables, CDO values, and graph pins to generated native C++ types and cleans up deprecated BP assets. |
| `FBlueprintDumper` | Exports Blueprints to **Schema v2 JSON** (`CDOOverrides`, full `CDODefaults`, `SimpleConstructionScript` components, `PinSubCategory`, full `SubCategoryObject` `GetPathName()`, map `PinValueType`, and exact `K2Node` metadata). |
| `FBlueprintRebuilder` | Tier 1 JSON → Blueprint rebuilder restoring variables, containers, component templates, and UE 5.8 `PC_Real` `PinSubCategory`. |
| `FBlueprintCppExporter` | Tier 1 Blueprint → `.h`/`.cpp` class scaffold generator using `TryGetStringField` for optional map metadata. |
| `UHeadlessMigrationCommandlet` | CLI entry point exposing `-mode=export|remap|dump|rebuild|tocpp` for CI pipelines. |

## Headless & CI Safety
- All user prompts (`FMessageDialog`) are guarded behind `!FApp::IsUnattended() && !GIsAutomationTesting`.
- Zero runtime dependencies; unused `JsonUtilities` dependency removed.
