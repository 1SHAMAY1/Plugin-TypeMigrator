// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BlueprintCppExporter.h"
#include "BlueprintDumper.h"
#include "BlueprintRebuilder.h"
#include "HeaderGenerator.h"
#include "TypeScanner.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "GameFramework/Actor.h"
#include "Interfaces/IPluginManager.h"
#include "K2Node_CallFunction.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/Package.h"

namespace
{
	UBlueprint* CreateSampleBlueprint(const FName Name)
	{
		UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
			AActor::StaticClass(),
			GetTransientPackage(),
			Name,
			BPTYPE_Normal,
			UBlueprint::StaticClass(),
			UBlueprintGeneratedClass::StaticClass(),
			TEXT("TypeMigratorTest"));

		if (!BP)
		{
			return nullptr;
		}

		// Add a float variable with a non-default value.
		FEdGraphPinType FloatType;
		FloatType.PinCategory = UEdGraphSchema_K2::PC_Real;
		FloatType.PinSubCategory = UEdGraphSchema_K2::PC_Double;
		FBlueprintEditorUtils::AddMemberVariable(BP, TEXT("Health"), FloatType, TEXT("125.0"));
		FBlueprintEditorUtils::SetBlueprintVariableCategory(BP, TEXT("Health"), nullptr, FText::FromString(TEXT("Stats")));

		// Add an SCS StaticMeshComponent.
		if (BP->SimpleConstructionScript)
		{
			USCS_Node* MeshNode = BP->SimpleConstructionScript->CreateNode(UStaticMeshComponent::StaticClass(), TEXT("BodyMesh"));
			BP->SimpleConstructionScript->AddNode(MeshNode);
		}

		// Add a K2Node_CallFunction (PrintString) to EventGraph so metadata export is tested.
		if (BP->UbergraphPages.Num() > 0 && BP->UbergraphPages[0])
		{
			UEdGraph* EventGraph = BP->UbergraphPages[0];
			UK2Node_CallFunction* CallNode = NewObject<UK2Node_CallFunction>(EventGraph);
			CallNode->FunctionReference.SetExternalMember(
				GET_FUNCTION_NAME_CHECKED(UKismetSystemLibrary, PrintString),
				UKismetSystemLibrary::StaticClass());
			CallNode->CreateNewGuid();
			EventGraph->AddNode(CallNode, false, false);
			CallNode->AllocateDefaultPins();
		}

		FKismetEditorUtilities::CompileBlueprint(BP, EBlueprintCompileOptions::SkipGarbageCollection);
		return BP;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTypeMigratorHeaderGenSafeEqHashTest,
	"TypeMigrator.HeaderGen.SafeEqualityAndHashForStrings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTypeMigratorHeaderGenSafeEqHashTest::RunTest(const FString& Parameters)
{
	FStructManifestInfo StructInfo;
	StructInfo.NativeName = TEXT("FTestItemData");

	FStructPropertyInfo NameProp;
	NameProp.CleanPropertyName = TEXT("DisplayName");
	NameProp.DisplayName = TEXT("Item \"Name\"");
	NameProp.PropertyType = TEXT("FString");
	StructInfo.Properties.Add(NameProp);

	FStructPropertyInfo CountProp;
	CountProp.CleanPropertyName = TEXT("Count");
	CountProp.DisplayName = TEXT("Count");
	CountProp.PropertyType = TEXT("int32");
	StructInfo.Properties.Add(CountProp);

	const FString Header = FHeaderGenerator::GenerateStructHeader(StructInfo);
	TestFalse(TEXT("Never emits unsafe FMemory::Memcmp"), Header.Contains(TEXT("FMemory::Memcmp")));
	TestFalse(TEXT("Never emits unsafe FCrc::MemCrc32"), Header.Contains(TEXT("FCrc::MemCrc32")));
	TestTrue(TEXT("Uses field-by-field equality"), Header.Contains(TEXT("DisplayName == Other.DisplayName && Count == Other.Count")));
	TestTrue(TEXT("Uses HashCombine for hashable fields"), Header.Contains(TEXT("HashCombine(Hash, GetTypeHash(Value.DisplayName))")));
	TestTrue(TEXT("Initializes int32 default to 0"), Header.Contains(TEXT("int32 Count = 0;")));
	TestTrue(TEXT("Escapes quotes in DisplayName"), Header.Contains(TEXT("Item \\\"Name\\\"")));

	// Non-hashable container (TArray) omits GetTypeHash safely.
	FStructPropertyInfo TagsProp;
	TagsProp.CleanPropertyName = TEXT("Tags");
	TagsProp.PropertyType = TEXT("TArray<FString>");
	StructInfo.Properties.Add(TagsProp);
	const FString ArrayHeader = FHeaderGenerator::GenerateStructHeader(StructInfo);
	TestFalse(TEXT("Omits GetTypeHash when struct contains TArray"), ArrayHeader.Contains(TEXT("GetTypeHash")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTypeMigratorDumperSchemaV2Test,
	"TypeMigrator.Dumper.SchemaV2CDOAndNodeMetadata",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTypeMigratorDumperSchemaV2Test::RunTest(const FString& Parameters)
{
	UBlueprint* BP = CreateSampleBlueprint(TEXT("BP_TestDumperSource"));
	TestNotNull(TEXT("Sample Blueprint created"), BP);
	if (!BP) return false;

	const TSharedPtr<FJsonObject> Json = FBlueprintDumper::DumpBlueprintToJsonObject(BP, true);
	TestEqual(TEXT("SchemaVersion is 2"), static_cast<int32>(Json->GetNumberField(TEXT("SchemaVersion"))), FBlueprintDumper::CurrentSchemaVersion);

	const TSharedPtr<FJsonObject> BPData = Json->GetObjectField(TEXT("BlueprintData"));
	TestTrue(TEXT("CDOOverrides object exists"), BPData->HasTypedField<EJson::Object>(TEXT("CDOOverrides")));
	TestTrue(TEXT("CDODefaults full snapshot exists"), BPData->HasTypedField<EJson::Object>(TEXT("CDODefaults")));
	TestTrue(TEXT("Components array includes BodyMesh"), BPData->GetArrayField(TEXT("Components")).Num() >= 1);

	// Verify K2Node_CallFunction metadata exported.
	bool bFoundPrintStringMeta = false;
	for (const TSharedPtr<FJsonValue>& GVal : BPData->GetArrayField(TEXT("Graphs")))
	{
		for (const TSharedPtr<FJsonValue>& NVal : GVal->AsObject()->GetArrayField(TEXT("Nodes")))
		{
			const TSharedPtr<FJsonObject> NodeObj = NVal->AsObject();
			if (NodeObj->HasField(TEXT("FunctionName")) && NodeObj->GetStringField(TEXT("FunctionName")) == TEXT("PrintString"))
			{
				bFoundPrintStringMeta = NodeObj->GetStringField(TEXT("MemberParent")).Contains(TEXT("KismetSystemLibrary"));
				break;
			}
		}
	}
	TestTrue(TEXT("K2Node_CallFunction exports FunctionName & MemberParent"), bFoundPrintStringMeta);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTypeMigratorRebuilderRoundTripTest,
	"TypeMigrator.Rebuilder.JsonToBlueprintRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTypeMigratorRebuilderRoundTripTest::RunTest(const FString& Parameters)
{
	UBlueprint* SourceBP = CreateSampleBlueprint(TEXT("BP_TestRebuildSource"));
	TestNotNull(TEXT("Source BP created"), SourceBP);
	if (!SourceBP) return false;

	const TSharedPtr<FJsonObject> DumpJson = FBlueprintDumper::DumpBlueprintToJsonObject(SourceBP, false);
	FString RebuildError;
	UBlueprint* RebuiltBP = FBlueprintRebuilder::RebuildBlueprintFromJsonObject(
		DumpJson, TEXT("/Engine/Transient/BP_TestRebuilt"), &RebuildError, true);

	TestNotNull(FString::Printf(TEXT("Rebuilt BP created (%s)"), *RebuildError), RebuiltBP);
	if (!RebuiltBP) return false;

	TestTrue(TEXT("Rebuilt BP compiled without errors"), RebuiltBP->Status != BS_Error);
	TestEqual(TEXT("ParentClass preserved"), RebuiltBP->ParentClass.Get(), AActor::StaticClass());

	const bool bHasHealthVar = RebuiltBP->NewVariables.ContainsByPredicate([](const FBPVariableDescription& V)
	{
		return V.VarName == TEXT("Health");
	});
	TestTrue(TEXT("Member variable 'Health' preserved"), bHasHealthVar);

	const bool bHasBodyMesh = RebuiltBP->SimpleConstructionScript
		&& RebuiltBP->SimpleConstructionScript->GetAllNodes().ContainsByPredicate([](USCS_Node* N)
		{
			return N && N->GetVariableName() == TEXT("BodyMesh");
		});
	TestTrue(TEXT("SCS component 'BodyMesh' preserved"), bHasBodyMesh);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTypeMigratorCppExporterTest,
	"TypeMigrator.CppExporter.GeneratesValidClassScaffold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTypeMigratorCppExporterTest::RunTest(const FString& Parameters)
{
	UBlueprint* BP = CreateSampleBlueprint(TEXT("BP_TestHero"));
	TestNotNull(TEXT("Sample BP created"), BP);
	if (!BP) return false;

	const FBlueprintCppExportResult Export = FBlueprintCppExporter::GenerateCppScaffold(BP);
	TestEqual(TEXT("ClassName strips BP_ prefix and adds A"), Export.ClassName, FString(TEXT("ATestHero")));
	TestTrue(TEXT("Header contains UCLASS(Blueprintable)"), Export.HeaderContent.Contains(TEXT("UCLASS(Blueprintable)")));
	TestTrue(TEXT("Header inherits public AActor"), Export.HeaderContent.Contains(TEXT("public AActor")));
	TestTrue(TEXT("Header declares Health UPROPERTY"), Export.HeaderContent.Contains(TEXT("Health;")));
	TestTrue(TEXT("Header declares BodyMesh component"), Export.HeaderContent.Contains(TEXT("BodyMesh;")));
	TestTrue(TEXT("Source creates BodyMesh via CreateDefaultSubobject"), Export.SourceContent.Contains(TEXT("CreateDefaultSubobject<UStaticMeshComponent>(TEXT(\"BodyMesh\"))")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTypeMigratorScopeTest,
	"TypeMigrator.Scope.ProjectPluginsAndNoDialogHeadless",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTypeMigratorScopeTest::RunTest(const FString& Parameters)
{
	const TArray<FString> WithPlugins = FBlueprintDumper::CollectScanPackagePaths(true);
	const TArray<FString> WithoutPlugins = FBlueprintDumper::CollectScanPackagePaths(false);

	TestTrue(TEXT("Always includes /Game"), WithPlugins.Contains(TEXT("/Game")));
	TestFalse(TEXT("Never includes /Engine"), WithPlugins.Contains(TEXT("/Engine")));
	TestEqual(TEXT("Without plugins contains only /Game"), WithoutPlugins.Num(), 1);

	for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPlugins())
	{
		const FString Mount = Plugin->GetMountedAssetPath();
		if (Plugin->CanContainContent() && Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project)
		{
			TestTrue(FString::Printf(TEXT("Project plugin '%s' included"), *Plugin->GetName()),
				WithPlugins.ContainsByPredicate([&](const FString& P) { return Mount.StartsWith(P); }));
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
