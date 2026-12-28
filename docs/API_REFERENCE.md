# TypeMigrator — C++ & Blueprint API Reference

> Part of the nested documentation for **TypeMigrator**: [README](../README.md) · [User Guide](USER_GUIDE.md) · [Architecture](ARCHITECTURE.md)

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
