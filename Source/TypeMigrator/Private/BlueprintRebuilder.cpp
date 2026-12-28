#include "BlueprintRebuilder.h"
#include "TypeMigratorModule.h"

#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace
{
	UObject* ResolveObjectByPath(const FString& Path)
	{
		if (Path.IsEmpty() || Path == TEXT("None"))
		{
			return nullptr;
		}
		if (UObject* Found = FindObject<UObject>(nullptr, *Path))
		{
			return Found;
		}
		return LoadObject<UObject>(nullptr, *Path);
	}

	bool BuildPinTypeFromJson(const TSharedPtr<FJsonObject>& VarObj, FEdGraphPinType& OutPinType)
	{
		if (!VarObj.IsValid())
		{
			return false;
		}

		const FString PinCatStr = VarObj->GetStringField(TEXT("PinCategory"));
		OutPinType = FEdGraphPinType();
		OutPinType.PinCategory = FName(*PinCatStr);

		FString PinSubCatStr;
		if (VarObj->TryGetStringField(TEXT("PinSubCategory"), PinSubCatStr) && !PinSubCatStr.IsEmpty() && PinSubCatStr != TEXT("None"))
		{
			OutPinType.PinSubCategory = FName(*PinSubCatStr);
		}
		else if (OutPinType.PinCategory == TEXT("real"))
		{
			OutPinType.PinSubCategory = TEXT("double");
		}

		const FString SubObjPath = VarObj->GetStringField(TEXT("SubCategoryObject"));
		if (!SubObjPath.IsEmpty())
		{
			OutPinType.PinSubCategoryObject = ResolveObjectByPath(SubObjPath);
		}

		const FString ContainerType = VarObj->GetStringField(TEXT("ContainerType"));
		if (ContainerType == TEXT("Array"))
		{
			OutPinType.ContainerType = EPinContainerType::Array;
		}
		else if (ContainerType == TEXT("Set"))
		{
			OutPinType.ContainerType = EPinContainerType::Set;
		}
		else if (ContainerType == TEXT("Map"))
		{
			OutPinType.ContainerType = EPinContainerType::Map;
			FString ValCat;
			if (VarObj->TryGetStringField(TEXT("ValueTerminalCategory"), ValCat))
			{
				OutPinType.PinValueType.TerminalCategory = FName(*ValCat);
			}
			FString ValSubPath;
			if (VarObj->TryGetStringField(TEXT("ValueTerminalSubCategoryObject"), ValSubPath) && !ValSubPath.IsEmpty())
			{
				OutPinType.PinValueType.TerminalSubCategoryObject = ResolveObjectByPath(ValSubPath);
			}
		}

		bool bRef = false;
		if (VarObj->TryGetBoolField(TEXT("bIsReference"), bRef))
		{
			OutPinType.bIsReference = bRef;
		}
		bool bConst = false;
		if (VarObj->TryGetBoolField(TEXT("bIsConst"), bConst))
		{
			OutPinType.bIsConst = bConst;
		}
		return true;
	}
}

UBlueprint* FBlueprintRebuilder::RebuildBlueprintFromJsonFile(
	const FString& JsonFilePath,
	const FString& TargetPackagePath,
	FString* OutError,
	bool bTransientOnly)
{
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *JsonFilePath))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Failed to read JSON file: %s"), *JsonFilePath);
		return nullptr;
	}

	TSharedPtr<FJsonObject> RootObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		if (OutError) *OutError = FString::Printf(TEXT("Failed to parse JSON file: %s"), *JsonFilePath);
		return nullptr;
	}

	return RebuildBlueprintFromJsonObject(RootObj, TargetPackagePath, OutError, bTransientOnly);
}

UBlueprint* FBlueprintRebuilder::RebuildBlueprintFromJsonObject(
	const TSharedPtr<FJsonObject>& AssetJson,
	const FString& TargetPackagePath,
	FString* OutError,
	bool bTransientOnly)
{
	if (!AssetJson.IsValid() || !AssetJson->HasTypedField<EJson::Object>(TEXT("BlueprintData")))
	{
		if (OutError) *OutError = TEXT("JSON missing required 'BlueprintData' object.");
		return nullptr;
	}

	const TSharedPtr<FJsonObject> BPData = AssetJson->GetObjectField(TEXT("BlueprintData"));
	const FString ParentClassPath = BPData->GetStringField(TEXT("ParentClass"));
	UClass* ParentClass = Cast<UClass>(ResolveObjectByPath(ParentClassPath));
	if (!ParentClass)
	{
		if (OutError) *OutError = FString::Printf(TEXT("Could not resolve ParentClass: '%s'."), *ParentClassPath);
		return nullptr;
	}

	const FString AssetName = FPackageName::GetLongPackageAssetName(TargetPackagePath);
	UPackage* TargetPackage = bTransientOnly
		? GetTransientPackage()
		: CreatePackage(*TargetPackagePath);

	if (!TargetPackage || AssetName.IsEmpty())
	{
		if (OutError) *OutError = FString::Printf(TEXT("Invalid TargetPackagePath: '%s'."), *TargetPackagePath);
		return nullptr;
	}

	const EBlueprintType BPType = BPTYPE_Normal;
	UBlueprint* NewBP = FKismetEditorUtilities::CreateBlueprint(
		ParentClass,
		TargetPackage,
		FName(*AssetName),
		BPType,
		UBlueprint::StaticClass(),
		UBlueprintGeneratedClass::StaticClass(),
		FName(TEXT("TypeMigratorRebuilder")));

	if (!NewBP)
	{
		if (OutError) *OutError = FString::Printf(TEXT("FKismetEditorUtilities::CreateBlueprint failed for '%s'."), *AssetName);
		return nullptr;
	}

	// 1. Implemented Interfaces
	if (BPData->HasTypedField<EJson::Array>(TEXT("ImplementedInterfaces")))
	{
		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("ImplementedInterfaces")))
		{
			const FString InterfacePath = Val.IsValid() ? Val->AsString() : FString();
			if (UClass* InterfaceClass = Cast<UClass>(ResolveObjectByPath(InterfacePath)))
			{
				FBlueprintEditorUtils::ImplementNewInterface(NewBP, InterfaceClass->GetClassPathName());
			}
		}
	}

	// 2. Member Variables
	if (BPData->HasTypedField<EJson::Array>(TEXT("MemberVariables")))
	{
		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("MemberVariables")))
		{
			const TSharedPtr<FJsonObject> VarObj = Val.IsValid() ? Val->AsObject() : nullptr;
			if (!VarObj.IsValid()) continue;

			const FString VarName = VarObj->GetStringField(TEXT("VarName"));
			if (VarName.IsEmpty()) continue;

			FEdGraphPinType PinType;
			if (!BuildPinTypeFromJson(VarObj, PinType)) continue;

			const FString DefaultValue = VarObj->GetStringField(TEXT("DefaultValue"));
			FBlueprintEditorUtils::AddMemberVariable(NewBP, FName(*VarName), PinType, DefaultValue);

			const FString Category = VarObj->GetStringField(TEXT("Category"));
			if (!Category.IsEmpty())
			{
				FBlueprintEditorUtils::SetBlueprintVariableCategory(NewBP, FName(*VarName), nullptr, FText::FromString(Category));
			}
		}
	}

	// 3. SimpleConstructionScript Components
	if (NewBP->SimpleConstructionScript && BPData->HasTypedField<EJson::Array>(TEXT("Components")))
	{
		USimpleConstructionScript* SCS = NewBP->SimpleConstructionScript;
		TMap<FString, USCS_Node*> CreatedNodes;
		TArray<TPair<USCS_Node*, FString>> PendingAttachments;

		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("Components")))
		{
			const TSharedPtr<FJsonObject> CompObj = Val.IsValid() ? Val->AsObject() : nullptr;
			if (!CompObj.IsValid()) continue;

			const FString CompName = CompObj->GetStringField(TEXT("ComponentName"));
			const FString CompClassPath = CompObj->GetStringField(TEXT("ComponentClass"));
			UClass* CompClass = Cast<UClass>(ResolveObjectByPath(CompClassPath));
			if (!CompClass || !CompClass->IsChildOf(UActorComponent::StaticClass()))
			{
				continue;
			}

			USCS_Node* Node = SCS->CreateNode(CompClass, FName(*CompName));
			if (!Node) continue;

			if (USceneComponent* SceneComp = Cast<USceneComponent>(Node->ComponentTemplate))
			{
				FString LocStr, RotStr, ScaleStr;
				if (CompObj->TryGetStringField(TEXT("RelativeLocation"), LocStr))
				{
					FVector Loc;
					if (Loc.InitFromString(LocStr)) SceneComp->SetRelativeLocation(Loc);
				}
				if (CompObj->TryGetStringField(TEXT("RelativeRotation"), RotStr))
				{
					FRotator Rot;
					if (Rot.InitFromString(RotStr)) SceneComp->SetRelativeRotation(Rot);
				}
				if (CompObj->TryGetStringField(TEXT("RelativeScale"), ScaleStr))
				{
					FVector Scale;
					if (Scale.InitFromString(ScaleStr)) SceneComp->SetRelativeScale3D(Scale);
				}
			}

			CreatedNodes.Add(CompName, Node);
			const FString ParentName = CompObj->GetStringField(TEXT("ParentComponent"));
			if (!ParentName.IsEmpty())
			{
				PendingAttachments.Emplace(Node, ParentName);
			}
			else
			{
				SCS->AddNode(Node);
			}
		}

		for (const TPair<USCS_Node*, FString>& Attach : PendingAttachments)
		{
			if (USCS_Node** ParentNode = CreatedNodes.Find(Attach.Value))
			{
				(*ParentNode)->AddChildNode(Attach.Key);
			}
			else
			{
				SCS->AddNode(Attach.Key);
			}
		}
	}

	// Compile once so GeneratedClass exists before applying CDOOverrides.
	FKismetEditorUtilities::CompileBlueprint(NewBP, EBlueprintCompileOptions::SkipGarbageCollection);

	// 4. Apply CDOOverrides onto compiled GeneratedClass CDO
	if (NewBP->GeneratedClass && BPData->HasTypedField<EJson::Object>(TEXT("CDOOverrides")))
	{
		UObject* CDO = NewBP->GeneratedClass->GetDefaultObject(false);
		const TSharedPtr<FJsonObject> OverridesObj = BPData->GetObjectField(TEXT("CDOOverrides"));
		if (CDO && OverridesObj.IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : OverridesObj->Values)
			{
				FProperty* Prop = NewBP->GeneratedClass->FindPropertyByName(FName(*Pair.Key));
				if (!Prop || !Pair.Value.IsValid())
				{
					continue;
				}
				if (Prop->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated))
				{
					continue;
				}
				const FString TextValue = Pair.Value->AsString();
				void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(CDO);
				Prop->ImportText_Direct(*TextValue, ValuePtr, CDO, PPF_None);
			}
		}
	}

	// Final compile to verify integrity.
	FKismetEditorUtilities::CompileBlueprint(NewBP, EBlueprintCompileOptions::SkipGarbageCollection);

	if (NewBP->Status == BS_Error)
	{
		if (OutError) *OutError = FString::Printf(TEXT("Rebuilt Blueprint '%s' compiled with errors."), *AssetName);
		UE_LOG(LogTypeMigrator, Warning, TEXT("%s"), OutError ? **OutError : TEXT("Blueprint compile error."));
	}
	else
	{
		UE_LOG(LogTypeMigrator, Display, TEXT("[BlueprintRebuilder] Rebuilt Tier 1 Blueprint '%s' (Status=%d)."),
			*AssetName, static_cast<int32>(NewBP->Status));
	}

	return NewBP;
}
