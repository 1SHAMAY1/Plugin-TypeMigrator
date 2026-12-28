# TypeMigrator — User Guide

## Installation
1. Extract `TypeMigrator` into `<YourProject>/Plugins/TypeMigrator/`.
   ```bash
   cd YourProject/Plugins
   git clone https://github.com/1SHAMAY1/Plugin-TypeMigrator.git TypeMigrator
   ```
2. Open Unreal Editor and enable **TypeMigrator** under **Edit > Plugins > Editor**.

## Editor Toolbar Usage
Click the **Type Migrator** dropdown in the Level Editor toolbar:
1. **Export Structs & Enums to C++ Headers** — generates `MigratedEnums.h` and `MigratedStructs.h`.
2. **Remap References & Clean Old Assets** — after compiling C++, remaps references and removes old BP types.
3. **Dump All Blueprints to JSON** — exports Schema v2 JSON dumps to `Saved/BlueprintDump/`.

## Headless CLI Usage
```bat
UnrealEditor-Cmd.exe "YourProject.uproject" -run=TypeMigrator -mode=<mode> -unattended -nopause -stdout -NoLoadingScreen
```

| Mode | Flags | Description |
| :--- | :--- | :--- |
| `-mode=export` | — | Export `UUserDefinedStruct` / `UUserDefinedEnum` headers |
| `-mode=remap` | — | Remap Blueprint references & delete old BP assets |
| `-mode=dump` | — | Dump Blueprints to `Saved/BlueprintDump/*.json` |
| `-mode=rebuild` | `-input=<file.json> -target=/Game/...` | Rebuild a Tier 1 Blueprint from Schema v2 JSON |
| `-mode=tocpp` | `-input=/Game/... [-out=<dir>]` | Export `.h`/`.cpp` scaffold (defaults to `Saved/BlueprintCppExport/`) |

## Verified Automation Tests
Run locally on UE 5.8+:
```bat
UnrealEditor-Cmd.exe "YourProject.uproject" -NullRHI -NoSound -unattended -nopause -ExecCmds="Automation RunTests TypeMigrator; Quit" -TestExit="Automation Test Queue Empty"
```

Verified **5/5 passing** on UE 5.8.4 (`0` warnings, `0` errors):
- `TypeMigrator.CppExporter.GeneratesValidClassScaffold`
- `TypeMigrator.Dumper.SchemaV2CDOAndNodeMetadata`
- `TypeMigrator.HeaderGen.SafeEqualityAndHashForStrings`
- `TypeMigrator.Rebuilder.JsonToBlueprintRoundTrip`
- `TypeMigrator.Scope.ProjectPluginsAndNoDialogHeadless`
