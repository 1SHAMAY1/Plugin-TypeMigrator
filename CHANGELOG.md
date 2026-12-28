# Changelog

## [1.0.0] - 2026-12-28

### Added
- **Schema v2 Blueprint JSON Dumper**: Exports `CDOOverrides`, full `CDODefaults` (default ON), `SimpleConstructionScript` components, exact `K2Node` metadata, `PinSubCategory`, full `SubCategoryObject` `GetPathName()`, map `PinValueType`, and project-owned `Plugins/` scope.
- **Tier 1 JSON → Blueprint Rebuilder (`FBlueprintRebuilder`)**: Reconstructs Blueprints from Schema v2 JSON dumps (`-mode=rebuild`), including UE 5.8 `PC_Real` `PinSubCategory` handling.
- **Tier 1 Blueprint → C++ Exporter (`FBlueprintCppExporter`)**: Generates `.h`/`.cpp` class scaffolds (`-mode=tocpp`) with optional JSON field guards (`TryGetStringField`).
- **Headless Automation Suite**: 5/5 passing tests on UE 5.8.4 (`0` warnings, `0` errors).
- **CI Release Packaging**: GitHub Actions workflow packaging clean UE 5.8 `.zip` archives on `v*` tags.

### Fixed
- Replaced `FMemory::Memcmp` / `FCrc::MemCrc32` UB in generated structs with safe field-by-field `operator==` and `HashCombine` (skipping `GetTypeHash` for `TArray`, `TMap`, `TSet`, and `FText`).
- Added default primitive initializers and `EscapeMetaString` for `DisplayName` metadata.
- Added `LogTypeMigrator`, headless dialog guard (`!FApp::IsUnattended() && !GIsAutomationTesting`), and removed unused `JsonUtilities` dependency.
- Switched optional `ValueTerminalCategory` and `ValueTerminalSubCategoryObject` reads in `BlueprintCppExporter.cpp` to `TryGetStringField` to eliminate `LogJson` warnings on non-Map variables.
- Marked `"EngineVersion": "5.8.0"` and `"IsExperimentalVersion": false`.
