#include "BlueprintDumper.h"
#include "TypeMigratorModule.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SceneComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "HAL/PlatformFileManager.h"
#include "Interfaces/IPluginManager.h"
#include "K2Node.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_CallFunction.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_Variable.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UnrealType.h"

TArray<FString> FBlueprintDumper::CollectScanPackagePaths(bool bIncludeProjectPlugins)
{
	TSet<FString> UniquePaths;
	TArray<FString> OrderedPaths;

	auto AddPath = [&UniquePaths, &OrderedPaths](FString RawPath)
	{
		RawPath.TrimStartAndEndInline();
		while (RawPath.Len() > 1 && RawPath.EndsWith(TEXT("/")))
		{
			RawPath.LeftChopInline(1, EAllowShrinking::No);
		}
		if (!RawPath.IsEmpty() && !UniquePaths.Contains(RawPath))
		{
			UniquePaths.Add(RawPath);
			OrderedPaths.Add(RawPath);
		}
	};

	AddPath(TEXT("/Game"));

	if (bIncludeProjectPlugins)
	{
		for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetEnabledPlugins())
		{
			if (Plugin->CanContainContent() && Plugin->GetLoadedFrom() == EPluginLoadedFrom::Project)
			{
				AddPath(Plugin->GetMountedAssetPath());
			}
		}
	}

	return OrderedPaths;
}

bool FBlueprintDumper::DumpAllProjectAssetsToJson(
	const FString& OutputDirectory,
	bool bIncludeInheritedCDODefaults,
	bool bScanProjectPlugins)
{
	FString TargetDir = OutputDirectory;
	if (TargetDir.IsEmpty())
	{
		TargetDir = FPaths::ProjectSavedDir() / TEXT("BlueprintDump");
	}
	IFileManager::Get().MakeDirectory(*TargetDir, true);

	const TArray<FString> ScanRoots = CollectScanPackagePaths(bScanProjectPlugins);
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	for (const FString& Root : ScanRoots)
	{
		Filter.PackagePaths.Add(FName(*Root));
	}

	TArray<FAssetData> AllAssets;
	AssetRegistry.GetAssets(Filter, AllAssets);

	int32 ExportedCount = 0;

	for (const FAssetData& AssetData : AllAssets)
	{
		UObject* LoadedAsset = AssetData.GetAsset();
		if (!LoadedAsset || !IsValid(LoadedAsset))
		{
			continue;
		}

		TSharedPtr<FJsonObject> AssetJson;
		if (UBlueprint* Blueprint = Cast<UBlueprint>(LoadedAsset))
		{
			AssetJson = DumpBlueprintToJsonObject(Blueprint, bIncludeInheritedCDODefaults);
		}
		else
		{
			AssetJson = MakeShared<FJsonObject>();
			AssetJson->SetNumberField(TEXT("SchemaVersion"), CurrentSchemaVersion);
			AssetJson->SetStringField(TEXT("EngineVersion"), FEngineVersion::Current().ToString());
			AssetJson->SetStringField(TEXT("AssetClass"), AssetData.AssetClassPath.ToString());
			AssetJson->SetStringField(TEXT("PackageName"), AssetData.PackageName.ToString());
			AssetJson->SetStringField(TEXT("AssetName"), AssetData.AssetName.ToString());
			AssetJson->SetStringField(TEXT("ObjectPath"), AssetData.GetObjectPathString());
			AssetJson->SetObjectField(TEXT("Properties"), DumpCDOPropertiesToJson(LoadedAsset, nullptr));
		}

		if (!AssetJson.IsValid())
		{
			continue;
		}

		FString RelPath = AssetData.PackageName.ToString();
		if (RelPath.StartsWith(TEXT("/")))
		{
			RelPath.RightChopInline(1, EAllowShrinking::No);
		}

		const FString OutFilePath = TargetDir / FString::Printf(TEXT("%s.json"), *RelPath);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutFilePath), true);

		FString OutputString;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
		if (FJsonSerializer::Serialize(AssetJson.ToSharedRef(), Writer)
			&& FFileHelper::SaveStringToFile(OutputString, *OutFilePath))
		{
			++ExportedCount;
		}
	}

	UE_LOG(LogTypeMigrator, Display, TEXT("[BlueprintDumper] Exported %d assets (Schema v%d) to %s"),
		ExportedCount, CurrentSchemaVersion, *TargetDir);
	return true;
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpBlueprintToJsonObject(UBlueprint* Blueprint, bool bIncludeInheritedCDODefaults)
{
	TSharedPtr<FJsonObject> AssetJson = MakeShared<FJsonObject>();
	if (!Blueprint || !IsValid(Blueprint))
	{
		return AssetJson;
	}

	AssetJson->SetNumberField(TEXT("SchemaVersion"), CurrentSchemaVersion);
	AssetJson->SetStringField(TEXT("EngineVersion"), FEngineVersion::Current().ToString());
	AssetJson->SetStringField(TEXT("AssetClass"), Blueprint->GetClass()->GetPathName());
	AssetJson->SetStringField(TEXT("PackageName"), Blueprint->GetOutermost()->GetName());
	AssetJson->SetStringField(TEXT("AssetName"), Blueprint->GetName());
	AssetJson->SetStringField(TEXT("ObjectPath"), Blueprint->GetPathName());
	AssetJson->SetObjectField(TEXT("BlueprintData"), DumpBlueprintData(Blueprint, bIncludeInheritedCDODefaults));

	return AssetJson;
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpBlueprintData(UBlueprint* Blueprint, bool bIncludeInheritedCDODefaults)
{
	TSharedPtr<FJsonObject> BPJson = MakeShared<FJsonObject>();
	if (!Blueprint || !IsValid(Blueprint))
	{
		return BPJson;
	}

	BPJson->SetStringField(TEXT("ParentClass"), Blueprint->ParentClass ? Blueprint->ParentClass->GetPathName() : TEXT("None"));
	BPJson->SetStringField(TEXT("BlueprintType"), UEnum::GetValueAsString(Blueprint->BlueprintType));

	// 1. Implemented Interfaces
	TArray<TSharedPtr<FJsonValue>> InterfacesArray;
	for (const FBPInterfaceDescription& InterfaceDesc : Blueprint->ImplementedInterfaces)
	{
		if (InterfaceDesc.Interface)
		{
			InterfacesArray.Add(MakeShared<FJsonValueString>(InterfaceDesc.Interface->GetPathName()));
		}
	}
	BPJson->SetArrayField(TEXT("ImplementedInterfaces"), InterfacesArray);

	// 2. Member Variables (with full SubCategoryObject path + map PinValueType + ref/const flags)
	TArray<TSharedPtr<FJsonValue>> VariablesArray;
	for (const FBPVariableDescription& Var : Blueprint->NewVariables)
	{
		TSharedPtr<FJsonObject> VarObj = MakeShared<FJsonObject>();
		VarObj->SetStringField(TEXT("VarName"), Var.VarName.ToString());
		VarObj->SetStringField(TEXT("FriendlyName"), Var.FriendlyName);
		VarObj->SetStringField(TEXT("Category"), Var.Category.ToString());
		VarObj->SetStringField(TEXT("PinCategory"), Var.VarType.PinCategory.ToString());
		VarObj->SetStringField(TEXT("PinSubCategory"), Var.VarType.PinSubCategory.ToString());
		VarObj->SetStringField(TEXT("SubCategoryObject"), Var.VarType.PinSubCategoryObject.IsValid() ? Var.VarType.PinSubCategoryObject->GetPathName() : TEXT(""));
		VarObj->SetStringField(TEXT("ContainerType"),
			Var.VarType.IsArray() ? TEXT("Array") : (Var.VarType.IsSet() ? TEXT("Set") : (Var.VarType.IsMap() ? TEXT("Map") : TEXT("Single"))));
		if (Var.VarType.IsMap())
		{
			VarObj->SetStringField(TEXT("ValueTerminalCategory"), Var.VarType.PinValueType.TerminalCategory.ToString());
			VarObj->SetStringField(TEXT("ValueTerminalSubCategoryObject"),
				Var.VarType.PinValueType.TerminalSubCategoryObject.IsValid()
					? Var.VarType.PinValueType.TerminalSubCategoryObject->GetPathName()
					: TEXT(""));
		}
		VarObj->SetBoolField(TEXT("bIsReference"), Var.VarType.bIsReference);
		VarObj->SetBoolField(TEXT("bIsConst"), Var.VarType.bIsConst);
		VarObj->SetStringField(TEXT("DefaultValue"), Var.DefaultValue);
		VariablesArray.Add(MakeShared<FJsonValueObject>(VarObj));
	}
	BPJson->SetArrayField(TEXT("MemberVariables"), VariablesArray);

	// 3. SimpleConstructionScript Component Hierarchy
	TSharedPtr<FJsonObject> SCSObj = DumpComponentsToJson(Blueprint);
	if (SCSObj.IsValid())
	{
		BPJson->SetArrayField(TEXT("Components"), SCSObj->GetArrayField(TEXT("Components")));
	}

	// 4. CDO Overrides (diff vs ParentClass CDO) + Optional Full CDODefaults snapshot (anti-hallucination)
	if (Blueprint->GeneratedClass)
	{
		UObject* CDO = Blueprint->GeneratedClass->GetDefaultObject(false);
		UObject* ParentCDO = Blueprint->ParentClass ? Blueprint->ParentClass->GetDefaultObject(false) : nullptr;
		if (CDO && IsValid(CDO))
		{
			BPJson->SetObjectField(TEXT("CDOOverrides"), DumpCDOPropertiesToJson(CDO, ParentCDO));
			if (bIncludeInheritedCDODefaults)
			{
				BPJson->SetObjectField(TEXT("CDODefaults"), DumpCDOPropertiesToJson(CDO, nullptr));
			}
		}
	}

	// 5. Graphs & Nodes (Full logic representation + K2Node metadata)
	TArray<UEdGraph*> AllGraphs;
	Blueprint->GetAllGraphs(AllGraphs);

	TArray<TSharedPtr<FJsonValue>> GraphsArray;
	for (UEdGraph* Graph : AllGraphs)
	{
		if (Graph && IsValid(Graph))
		{
			GraphsArray.Add(MakeShared<FJsonValueObject>(DumpGraphToJson(Graph)));
		}
	}
	BPJson->SetArrayField(TEXT("Graphs"), GraphsArray);

	return BPJson;
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpComponentsToJson(UBlueprint* Blueprint)
{
	TSharedPtr<FJsonObject> Wrapper = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> CompArray;

	if (Blueprint && Blueprint->SimpleConstructionScript)
	{
		USimpleConstructionScript* SCS = Blueprint->SimpleConstructionScript;
		const TArray<USCS_Node*>& AllNodes = SCS->GetAllNodes();
		USCS_Node* DefaultRoot = SCS->GetDefaultSceneRootNode();

		for (USCS_Node* Node : AllNodes)
		{
			if (!Node || !Node->ComponentClass)
			{
				continue;
			}
			// Skip empty default scene root if not explicitly referenced as parent.
			if (Node == DefaultRoot && Node->ChildNodes.Num() == 0 && !Node->ComponentTemplate)
			{
				continue;
			}

			TSharedPtr<FJsonObject> CompObj = MakeShared<FJsonObject>();
			CompObj->SetStringField(TEXT("ComponentName"), Node->GetVariableName().ToString());
			CompObj->SetStringField(TEXT("ComponentClass"), Node->ComponentClass->GetPathName());
			CompObj->SetBoolField(TEXT("bIsRootComponent"), SCS->GetRootNodes().Contains(Node));

			FString ParentName;
			for (USCS_Node* PotentialParent : AllNodes)
			{
				if (PotentialParent && PotentialParent->ChildNodes.Contains(Node))
				{
					ParentName = PotentialParent->GetVariableName().ToString();
					break;
				}
			}
			CompObj->SetStringField(TEXT("ParentComponent"), ParentName);

			if (USceneComponent* SceneComp = Cast<USceneComponent>(Node->ComponentTemplate))
			{
				const FTransform RelXf = SceneComp->GetRelativeTransform();
				CompObj->SetStringField(TEXT("RelativeLocation"), RelXf.GetLocation().ToString());
				CompObj->SetStringField(TEXT("RelativeRotation"), RelXf.Rotator().ToString());
				CompObj->SetStringField(TEXT("RelativeScale"), RelXf.GetScale3D().ToString());
			}

			if (Node->ComponentTemplate)
			{
				UObject* Archetype = Node->ComponentClass->GetDefaultObject(false);
				CompObj->SetObjectField(TEXT("PropertyOverrides"), DumpCDOPropertiesToJson(Node->ComponentTemplate, Archetype));
			}

			CompArray.Add(MakeShared<FJsonValueObject>(CompObj));
		}
	}

	Wrapper->SetArrayField(TEXT("Components"), CompArray);
	return Wrapper;
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpGraphToJson(UEdGraph* Graph)
{
	TSharedPtr<FJsonObject> GraphJson = MakeShared<FJsonObject>();
	if (!Graph || !IsValid(Graph))
	{
		return GraphJson;
	}

	GraphJson->SetStringField(TEXT("GraphName"), Graph->GetName());
	if (const UEdGraphSchema* Schema = Graph->GetSchema())
	{
		GraphJson->SetStringField(TEXT("GraphType"), UEnum::GetValueAsString(Schema->GetGraphType(Graph)));
	}
	else
	{
		GraphJson->SetStringField(TEXT("GraphType"), TEXT("Unknown"));
	}

	TArray<TSharedPtr<FJsonValue>> NodesArray;
	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (Node && IsValid(Node))
		{
			NodesArray.Add(MakeShared<FJsonValueObject>(DumpGraphNodeToJson(Node)));
		}
	}
	GraphJson->SetArrayField(TEXT("Nodes"), NodesArray);

	return GraphJson;
}

void FBlueprintDumper::AppendK2NodeMetadata(UEdGraphNode* Node, FJsonObject& OutNodeJson)
{
	if (const UK2Node_CallFunction* CallFunc = Cast<UK2Node_CallFunction>(Node))
	{
		OutNodeJson.SetStringField(TEXT("FunctionName"), CallFunc->FunctionReference.GetMemberName().ToString());
		UClass* MemberParent = CallFunc->FunctionReference.GetMemberParentClass();
		OutNodeJson.SetStringField(TEXT("MemberParent"), MemberParent ? MemberParent->GetPathName() : TEXT(""));
		OutNodeJson.SetBoolField(TEXT("bIsPureFunc"), CallFunc->IsNodePure());
		OutNodeJson.SetBoolField(TEXT("bIsSelfContext"), CallFunc->FunctionReference.IsSelfContext());
	}
	else if (const UK2Node_Variable* VarNode = Cast<UK2Node_Variable>(Node))
	{
		OutNodeJson.SetStringField(TEXT("VariableName"), VarNode->VariableReference.GetMemberName().ToString());
		UClass* MemberParent = VarNode->VariableReference.GetMemberParentClass();
		OutNodeJson.SetStringField(TEXT("MemberParent"), MemberParent ? MemberParent->GetPathName() : TEXT(""));
		OutNodeJson.SetBoolField(TEXT("bIsSelfContext"), VarNode->VariableReference.IsSelfContext());
	}
	else if (const UK2Node_CustomEvent* CustomEvent = Cast<UK2Node_CustomEvent>(Node))
	{
		OutNodeJson.SetStringField(TEXT("CustomFunctionName"), CustomEvent->CustomFunctionName.ToString());
	}
	else if (const UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node))
	{
		OutNodeJson.SetStringField(TEXT("EventName"), EventNode->EventReference.GetMemberName().ToString());
		UClass* MemberParent = EventNode->EventReference.GetMemberParentClass();
		OutNodeJson.SetStringField(TEXT("MemberParent"), MemberParent ? MemberParent->GetPathName() : TEXT(""));
	}
	else if (const UK2Node_DynamicCast* CastNode = Cast<UK2Node_DynamicCast>(Node))
	{
		OutNodeJson.SetStringField(TEXT("TargetType"), CastNode->TargetType ? CastNode->TargetType->GetPathName() : TEXT(""));
	}
	else if (const UK2Node_MakeStruct* MakeStruct = Cast<UK2Node_MakeStruct>(Node))
	{
		OutNodeJson.SetStringField(TEXT("StructType"), MakeStruct->StructType ? MakeStruct->StructType->GetPathName() : TEXT(""));
	}
	else if (const UK2Node_BreakStruct* BreakStruct = Cast<UK2Node_BreakStruct>(Node))
	{
		OutNodeJson.SetStringField(TEXT("StructType"), BreakStruct->StructType ? BreakStruct->StructType->GetPathName() : TEXT(""));
	}
	else if (const UK2Node_MacroInstance* MacroNode = Cast<UK2Node_MacroInstance>(Node))
	{
		OutNodeJson.SetStringField(TEXT("MacroGraph"), MacroNode->GetMacroGraph() ? MacroNode->GetMacroGraph()->GetPathName() : TEXT(""));
	}
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpGraphNodeToJson(UEdGraphNode* Node)
{
	TSharedPtr<FJsonObject> NodeJson = MakeShared<FJsonObject>();
	if (!Node || !IsValid(Node))
	{
		return NodeJson;
	}

	NodeJson->SetStringField(TEXT("NodeClass"), Node->GetClass() ? Node->GetClass()->GetName() : TEXT("Unknown"));
	NodeJson->SetStringField(TEXT("NodeTitle"), Node->GetClass() ? Node->GetNodeTitle(ENodeTitleType::FullTitle).ToString() : Node->GetName());
	NodeJson->SetStringField(TEXT("NodeGuid"), Node->NodeGuid.ToString());
	NodeJson->SetNumberField(TEXT("NodePosX"), Node->NodePosX);
	NodeJson->SetNumberField(TEXT("NodePosY"), Node->NodePosY);

	AppendK2NodeMetadata(Node, *NodeJson);

	TArray<TSharedPtr<FJsonValue>> PinsArray;
	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (!Pin)
		{
			continue;
		}

		TSharedPtr<FJsonObject> PinObj = MakeShared<FJsonObject>();
		PinObj->SetStringField(TEXT("PinName"), Pin->PinName.ToString());
		PinObj->SetStringField(TEXT("Direction"), Pin->Direction == EGPD_Input ? TEXT("Input") : TEXT("Output"));
		PinObj->SetStringField(TEXT("PinCategory"), Pin->PinType.PinCategory.ToString());
		PinObj->SetStringField(TEXT("PinSubCategory"), Pin->PinType.PinSubCategory.ToString());
		// Full object path preserves disambiguation for JSON->BP and AI inspection.
		PinObj->SetStringField(TEXT("SubCategoryObject"), Pin->PinType.PinSubCategoryObject.IsValid() ? Pin->PinType.PinSubCategoryObject->GetPathName() : TEXT(""));
		PinObj->SetBoolField(TEXT("bIsReference"), Pin->PinType.bIsReference);
		PinObj->SetBoolField(TEXT("bIsConst"), Pin->PinType.bIsConst);
		PinObj->SetStringField(TEXT("DefaultValue"), Pin->GetDefaultAsString());

		TArray<TSharedPtr<FJsonValue>> LinksArray;
		for (UEdGraphPin* LinkedPin : Pin->LinkedTo)
		{
			if (LinkedPin && LinkedPin->GetOwningNode())
			{
				TSharedPtr<FJsonObject> LinkObj = MakeShared<FJsonObject>();
				LinkObj->SetStringField(TEXT("TargetNodeGuid"), LinkedPin->GetOwningNode()->NodeGuid.ToString());
				LinkObj->SetStringField(TEXT("TargetPinName"), LinkedPin->PinName.ToString());
				LinksArray.Add(MakeShared<FJsonValueObject>(LinkObj));
			}
		}
		PinObj->SetArrayField(TEXT("LinkedTo"), LinksArray);

		PinsArray.Add(MakeShared<FJsonValueObject>(PinObj));
	}
	NodeJson->SetArrayField(TEXT("Pins"), PinsArray);

	return NodeJson;
}

TSharedPtr<FJsonObject> FBlueprintDumper::DumpCDOPropertiesToJson(UObject* Object, UObject* DefaultObjectForDiff)
{
	TSharedPtr<FJsonObject> PropsJson = MakeShared<FJsonObject>();
	if (!Object || !IsValid(Object))
	{
		return PropsJson;
	}

	UClass* ObjClass = Object->GetClass();
	if (!ObjClass)
	{
		return PropsJson;
	}

	const bool bCanDiffAgainstDefault = DefaultObjectForDiff
		&& IsValid(DefaultObjectForDiff)
		&& Object->GetClass()->IsChildOf(DefaultObjectForDiff->GetClass());

	for (TFieldIterator<FProperty> PropIt(ObjClass); PropIt; ++PropIt)
	{
		FProperty* Prop = *PropIt;
		if (!Prop || Prop->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated))
		{
			continue;
		}
		if (Prop->IsA<FDelegateProperty>()
			|| Prop->IsA<FMulticastDelegateProperty>()
			|| Prop->IsA<FMulticastInlineDelegateProperty>()
			|| Prop->IsA<FMulticastSparseDelegateProperty>())
		{
			continue;
		}
		if (!Prop->IsInContainer(ObjClass->GetPropertiesSize()))
		{
			continue;
		}

		// When diffing against ParentCDO, verify the property also exists in ParentCDO's container.
		const void* DefaultPtr = nullptr;
		if (bCanDiffAgainstDefault && Prop->IsInContainer(DefaultObjectForDiff->GetClass()->GetPropertiesSize())
			&& DefaultObjectForDiff->GetClass()->HasProperty(Prop))
		{
			DefaultPtr = DefaultObjectForDiff;
		}

		if (DefaultPtr && Prop->Identical_InContainer(Object, DefaultPtr, 0, PPF_None))
		{
			continue;
		}

		FString ExportVal;
		Prop->ExportText_InContainer(0, ExportVal, Object, DefaultPtr, nullptr, PPF_None);
		if (!ExportVal.IsEmpty())
		{
			PropsJson->SetStringField(Prop->GetName(), ExportVal);
		}
	}

	return PropsJson;
}
