**TypeMigrator** is an **Editor-only** C++ utility plugin for **Unreal Engine 5.8+** (`"Type": "Editor"`) that migrates `UserDefinedStruct` / `UserDefinedEnum` assets to native C++ headers, dumps Blueprints to AI-ready **Schema v2 JSON**, rebuilds Tier 1 Blueprints from JSON, and exports Tier 1 C++ class scaffolds.

### Key Features
- **BP Type Migration to Native C++**: Topological export of `UUserDefinedStruct` & `UUserDefinedEnum` to `MigratedEnums.h` and `MigratedStructs.h` with GUID-stripped member names, primitive defaults, escaped `DisplayName` metadata, and safe field-by-field `operator==` / `HashCombine` `GetTypeHash()`.
- **AI-Ready Blueprint JSON Dumper (`SchemaVersion: 2`)**: Exports `CDOOverrides`, full `CDODefaults` (default ON), `SimpleConstructionScript` components, exact `K2Node` metadata, `PinSubCategory` (fixes UE 5.8 `PC_Real` assert), full `SubCategoryObject` `GetPathName()`, map `PinValueType`, and project-owned `Plugins/` scope.
- **Tier 1 JSON → Blueprint Rebuilder (`-mode=rebuild`)**: Reconstructs Blueprint assets from Schema v2 JSON dumps with variables, containers, and component templates.
- **Tier 1 Blueprint → C++ Exporter (`-mode=tocpp`)**: Exports clean `.h`/`.cpp` class scaffolds with forward-declared SCS components, `UPROPERTY` variables, constructor subobjects, `CDOOverrides` comments, and function stubs.
- **Headless & CI Ready**: Uses `LogTypeMigrator`, suppresses `FMessageDialog` under `FApp::IsUnattended() || GIsAutomationTesting`, and supports `-mode=export|remap|dump|rebuild|tocpp`.

### Technical Specs
- **Engine Version**: Unreal Engine 5.8+ (root plugin layout, `"Type": "Editor"`)
- **Platform**: Win64 Pre-Compiled (`.dll` + `.modules` included; zero `.pdb` bloat)
- **Verified Tests**: `5/5` headless automation tests passing on UE 5.8.4 (`0` warnings, `0` errors)
- **License**: MIT

### Quick Installation
1. Download `TypeMigrator-UE5.8-v1.0.0.zip` below.
2. Extract the `TypeMigrator` folder into `<YourProject>/Plugins/`.
3. Open Unreal Editor and confirm **TypeMigrator** is enabled under **Edit > Plugins > Editor**.

---

Part of the [**Unreal Essential Suite**](https://github.com/1SHAMAY1/Unreal-Essential-Suite) — [Live Web Portal & Docs](https://1shamay1.github.io/Unreal-Essential-Suite/)
