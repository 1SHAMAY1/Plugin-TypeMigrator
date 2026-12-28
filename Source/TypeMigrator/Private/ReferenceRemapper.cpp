#include "ReferenceRemapper.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "K2Node_MakeStruct.h"
#include "K2Node_BreakStruct.h"
#include "EdGraph/EdGraph.h"
#include "FileHelpers.h"
#include "ObjectTools.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

bool FReferenceRemapper::ExecuteMigration(const FString& JsonManifestPath)
{
	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *JsonManifestPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[TypeMigrator] Could not read manifest at: %s"), *JsonManifestPath);
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[TypeMigrator] Failed to parse JSON manifest."));
		return false;
	}

	// 1. Build Property Renaming / Redirection Map: RawName -> CleanName
	TMap<FString, FString> RawToCleanMemberMap;
	TMap<FString, UScriptStruct*> StructMap;
	TMap<FString, UEnum*> EnumMap;
	TArray<FString> AssetsToDelete;

	const auto& StructsArray = RootObject->GetArrayField(TEXT("Structs"));
	for (const auto& SVal : StructsArray)
	{
		auto SObj = SVal->AsObject();
		FString Path = SObj->GetStringField(TEXT("AssetPath"));
		FString NativeName = SObj->GetStringField(TEXT("NativeName"));

		if (SObj->HasField(TEXT("Properties")))
		{
			for (const auto& PVal : SObj->GetArrayField(TEXT("Properties")))
			{
				auto PObj = PVal->AsObject();
				FString RawName = PObj->GetStringField(TEXT("RawPropertyName"));
				FString CleanName = PObj->GetStringField(TEXT("CleanPropertyName"));
				if (!RawName.IsEmpty() && !CleanName.IsEmpty())
				{
					RawToCleanMemberMap.Add(RawName, CleanName);
				}
			}
		}

		FString ReflectionName = NativeName;
		if (ReflectionName.StartsWith(TEXT("F")))
		{
			ReflectionName = ReflectionName.RightChop(1);
		}

		UScriptStruct* NativeStruct = FindFirstObject<UScriptStruct>(*ReflectionName, EFindFirstObjectOptions::NativeFirst);
		if (!NativeStruct)
		{
			NativeStruct = FindFirstObject<UScriptStruct>(*NativeName, EFindFirstObjectOptions::NativeFirst);
		}

		if (NativeStruct)
		{
			StructMap.Add(Path, NativeStruct);
			AssetsToDelete.Add(Path);
			UE_LOG(LogTemp, Display, TEXT("[TypeMigrator] Found native struct for '%s' -> '%s'"), *Path, *NativeStruct->GetName());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[TypeMigrator] Compiled native struct '%s' (or '%s') was not found in reflection database!"), *ReflectionName, *NativeName);
		}
	}

	const auto& EnumsArray = RootObject->GetArrayField(TEXT("Enums"));
	for (const auto& EVal : EnumsArray)
	{
		auto EObj = EVal->AsObject();
		FString Path = EObj->GetStringField(TEXT("AssetPath"));
		FString NativeName = EObj->GetStringField(TEXT("NativeName"));

		FString ReflectionName = NativeName;
		if (ReflectionName.StartsWith(TEXT("E")))
		{
			ReflectionName = ReflectionName.RightChop(1);
		}

		UEnum* NativeEnum = FindFirstObject<UEnum>(*ReflectionName, EFindFirstObjectOptions::NativeFirst);
		if (!NativeEnum)
		{
			NativeEnum = FindFirstObject<UEnum>(*NativeName, EFindFirstObjectOptions::NativeFirst);
		}

		if (NativeEnum)
		{
			EnumMap.Add(Path, NativeEnum);
			AssetsToDelete.Add(Path);
			UE_LOG(LogTemp, Display, TEXT("[TypeMigrator] Found native enum for '%s' -> '%s'"), *Path, *NativeEnum->GetName());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[TypeMigrator] Compiled native enum '%s' (or '%s') was not found in reflection database!"), *ReflectionName, *NativeName);
		}
	}

	// 2. Remap Affected Blueprints
	TArray<UPackage*> DirtyPackages;
	const auto& OccurrencesArray = RootObject->GetArrayField(TEXT("Occurrences"));

	for (const auto& OccVal : OccurrencesArray)
	{
		auto OccObj = OccVal->AsObject();
		FString AssetPath = OccObj->GetStringField(TEXT("AssetPath"));
		FString VarName = OccObj->GetStringField(TEXT("Variable"));
		FString SavedValue = OccObj->GetStringField(TEXT("Value"));

		UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *AssetPath);
		if (!Blueprint) continue;

		RemapBlueprintVariables(Blueprint, StructMap, EnumMap);
		RemapGraphNodes(Blueprint, StructMap);

		// Translate Raw property names in SavedValue string to Clean names
		FString TranslatedValue = SavedValue;
		for (const auto& Pair : RawToCleanMemberMap)
		{
			TranslatedValue = TranslatedValue.Replace(*Pair.Key, *Pair.Value);
		}

		// Reapply CDO Value
		if (Blueprint->GeneratedClass)
		{
			UObject* CDO = Blueprint->GeneratedClass->GetDefaultObject();
			if (FProperty* Prop = Blueprint->GeneratedClass->FindPropertyByName(*VarName))
			{
				Prop->ImportText_Direct(*TranslatedValue, Prop->ContainerPtrToValuePtr<uint8>(CDO), CDO, PPF_None);
			}
		}

		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		DirtyPackages.AddUnique(Blueprint->GetOutermost());
	}

	// 3. Save Packages
	if (DirtyPackages.Num() > 0)
	{
		UEditorLoadingAndSavingUtils::SavePackages(DirtyPackages, true);
	}

	// 4. Force Delete Old BP Assets (ObjectTools::ForceDeleteObjects)
	DeleteOldAssets(AssetsToDelete);

	return true;
}

void FReferenceRemapper::RemapBlueprintVariables(UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap, const TMap<FString, UEnum*>& EnumMap)
{
	for (FBPVariableDescription& Var : Blueprint->NewVariables)
	{
		if (Var.VarType.PinCategory == UEdGraphSchema_K2::PC_Struct)
		{
			UObject* SubObj = Var.VarType.PinSubCategoryObject.Get();
			if (SubObj && StructMap.Contains(SubObj->GetPathName()))
			{
				Var.VarType.PinSubCategoryObject = StructMap[SubObj->GetPathName()];
			}
		}
		else if (Var.VarType.PinCategory == UEdGraphSchema_K2::PC_Byte || Var.VarType.PinCategory == UEdGraphSchema_K2::PC_Enum)
		{
			UObject* SubObj = Var.VarType.PinSubCategoryObject.Get();
			if (SubObj && EnumMap.Contains(SubObj->GetPathName()))
			{
				Var.VarType.PinCategory = UEdGraphSchema_K2::PC_Enum;
				Var.VarType.PinSubCategoryObject = EnumMap[SubObj->GetPathName()];
			}
		}
		else if (Var.VarType.IsMap())
		{
			UObject* KeyObj = Var.VarType.PinSubCategoryObject.Get();
			if (KeyObj && StructMap.Contains(KeyObj->GetPathName()))
			{
				Var.VarType.PinSubCategoryObject = StructMap[KeyObj->GetPathName()];
			}

			UObject* ValObj = Var.VarType.PinValueType.TerminalSubCategoryObject.Get();
			if (ValObj && StructMap.Contains(ValObj->GetPathName()))
			{
				Var.VarType.PinValueType.TerminalSubCategoryObject = StructMap[ValObj->GetPathName()];
			}
		}
		else if (Var.VarType.IsSet() || Var.VarType.IsArray())
		{
			UObject* SubObj = Var.VarType.PinSubCategoryObject.Get();
			if (SubObj && StructMap.Contains(SubObj->GetPathName()))
			{
				Var.VarType.PinSubCategoryObject = StructMap[SubObj->GetPathName()];
			}
		}
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
}

void FReferenceRemapper::RemapGraphNodes(UBlueprint* Blueprint, const TMap<FString, UScriptStruct*>& StructMap)
{
	TArray<UEdGraph*> AllGraphs;
	Blueprint->GetAllGraphs(AllGraphs);

	for (UEdGraph* Graph : AllGraphs)
	{
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (UK2Node_MakeStruct* MakeNode = Cast<UK2Node_MakeStruct>(Node))
			{
				if (MakeNode->StructType && StructMap.Contains(MakeNode->StructType->GetPathName()))
				{
					MakeNode->StructType = StructMap[MakeNode->StructType->GetPathName()];
					MakeNode->ReconstructNode();
				}
			}
			else if (UK2Node_BreakStruct* BreakNode = Cast<UK2Node_BreakStruct>(Node))
			{
				if (BreakNode->StructType && StructMap.Contains(BreakNode->StructType->GetPathName()))
				{
					BreakNode->StructType = StructMap[BreakNode->StructType->GetPathName()];
					BreakNode->ReconstructNode();
				}
			}
		}
	}
}

void FReferenceRemapper::DeleteOldAssets(const TArray<FString>& OldAssetPaths)
{
	TArray<UObject*> ObjectsToDelete;
	for (const FString& Path : OldAssetPaths)
	{
		if (UObject* Obj = LoadObject<UObject>(nullptr, *Path))
		{
			ObjectsToDelete.Add(Obj);
		}
	}

	if (ObjectsToDelete.Num() > 0)
	{
		ObjectTools::ForceDeleteObjects(ObjectsToDelete, false);
	}
}
