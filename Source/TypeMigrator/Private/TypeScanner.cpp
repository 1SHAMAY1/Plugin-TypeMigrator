// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "TypeScanner.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Engine/Blueprint.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FTypeMigrationManifest FTypeScanner::ScanAndExtract()
{
	FTypeMigrationManifest Manifest;
	ExtractEnums(Manifest);
	ExtractStructs(Manifest);
	ExtractOccurrences(Manifest);
	return Manifest;
}

void FTypeScanner::ExtractEnums(FTypeMigrationManifest& OutManifest)
{
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> EnumAssets;
	AssetRegistryModule.Get().GetAssetsByClass(UUserDefinedEnum::StaticClass()->GetClassPathName(), EnumAssets);

	for (const FAssetData& AssetData : EnumAssets)
	{
		// Only migrate project content under /Game/
		if (!AssetData.PackagePath.ToString().StartsWith(TEXT("/Game"))) continue;

		UUserDefinedEnum* UDEnum = Cast<UUserDefinedEnum>(AssetData.GetAsset());
		if (!UDEnum) continue;

		FEnumManifestInfo Info;
		Info.AssetPath = AssetData.GetObjectPathString();
		Info.NativeName = FString::Printf(TEXT("E%s"), *UDEnum->GetName());

		for (int32 i = 0; i < UDEnum->NumEnums() - 1; ++i) // Ignore _MAX entry
		{
			FEnumEntryInfo Entry;
			Entry.Name = UDEnum->GetAuthoredNameStringByIndex(i);
			Entry.DisplayName = UDEnum->GetDisplayNameTextByIndex(i).ToString();
			Entry.Tooltip = UDEnum->GetToolTipTextByIndex(i).ToString();
			Info.Entries.Add(Entry);
		}
		OutManifest.Enums.Add(Info);
	}
}

FString FTypeScanner::ConvertPropertyToCppType(const FProperty* Prop)
{
	if (!Prop) return TEXT("int32");

	if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
	{
		if (ByteProp->Enum) return FString::Printf(TEXT("E%s"), *ByteProp->Enum->GetName());
		return TEXT("uint8");
	}
	if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
	{
		return EnumProp->GetEnum() ? FString::Printf(TEXT("E%s"), *EnumProp->GetEnum()->GetName()) : TEXT("uint8");
	}
	if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
	{
		return StructProp->Struct ? FString::Printf(TEXT("F%s"), *StructProp->Struct->GetName()) : TEXT("FVector");
	}
	if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Prop))
	{
		return FString::Printf(TEXT("TArray<%s>"), *ConvertPropertyToCppType(ArrayProp->Inner));
	}
	if (const FSetProperty* SetProp = CastField<FSetProperty>(Prop))
	{
		return FString::Printf(TEXT("TSet<%s>"), *ConvertPropertyToCppType(SetProp->ElementProp));
	}
	if (const FMapProperty* MapProp = CastField<FMapProperty>(Prop))
	{
		return FString::Printf(TEXT("TMap<%s, %s>"), *ConvertPropertyToCppType(MapProp->KeyProp), *ConvertPropertyToCppType(MapProp->ValueProp));
	}
	if (CastField<FBoolProperty>(Prop)) return TEXT("bool");
	if (CastField<FIntProperty>(Prop)) return TEXT("int32");
	if (CastField<FInt64Property>(Prop)) return TEXT("int64");
	if (CastField<FFloatProperty>(Prop)) return TEXT("float");
	if (CastField<FDoubleProperty>(Prop)) return TEXT("double");
	if (CastField<FStrProperty>(Prop)) return TEXT("FString");
	if (CastField<FNameProperty>(Prop)) return TEXT("FName");
	if (CastField<FTextProperty>(Prop)) return TEXT("FText");

	return Prop->GetCPPType();
}

void FTypeScanner::ExtractStructs(FTypeMigrationManifest& OutManifest)
{
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> StructAssets;
	AssetRegistryModule.Get().GetAssetsByClass(UUserDefinedStruct::StaticClass()->GetClassPathName(), StructAssets);

	for (const FAssetData& AssetData : StructAssets)
	{
		// Only migrate project content under /Game/
		if (!AssetData.PackagePath.ToString().StartsWith(TEXT("/Game"))) continue;

		UUserDefinedStruct* UDStruct = Cast<UUserDefinedStruct>(AssetData.GetAsset());
		if (!UDStruct) continue;

		FStructManifestInfo Info;
		Info.AssetPath = AssetData.GetObjectPathString();
		Info.NativeName = FString::Printf(TEXT("F%s"), *UDStruct->GetName());

		const uint8* StructDefaults = UDStruct->GetDefaultInstance();
		TSet<FString> UsedCleanNames;

		for (TFieldIterator<FProperty> PropIt(UDStruct); PropIt; ++PropIt)
		{
			FProperty* Prop = *PropIt;
			FStructPropertyInfo PropInfo;
			PropInfo.RawPropertyName = Prop->GetName();
			
			// Extract clean authored name from UserDefinedStruct
			FString AuthoredName = UDStruct->GetAuthoredNameForField(Prop);
			if (AuthoredName.IsEmpty())
			{
				AuthoredName = Prop->GetName();
			}

			// Sanitize into valid C++ identifier
			FString CleanName = TEXT("");
			for (TCHAR Char : AuthoredName)
			{
				if (FChar::IsAlnum(Char) || Char == TCHAR('_'))
				{
					CleanName.AppendChar(Char);
				}
				else if (FChar::IsWhitespace(Char))
				{
					CleanName.AppendChar(TCHAR('_'));
				}
			}

			if (CleanName.IsEmpty() || FChar::IsDigit(CleanName[0]))
			{
				CleanName = FString::Printf(TEXT("Var_%s"), *CleanName);
			}

			// Ensure uniqueness
			FString UniqueCleanName = CleanName;
			int32 Counter = 1;
			while (UsedCleanNames.Contains(UniqueCleanName))
			{
				UniqueCleanName = FString::Printf(TEXT("%s_%d"), *CleanName, Counter++);
			}
			UsedCleanNames.Add(UniqueCleanName);

			PropInfo.CleanPropertyName = UniqueCleanName;
			PropInfo.DisplayName = AuthoredName;
			PropInfo.PropertyType = ConvertPropertyToCppType(Prop);

			if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
			{
				if (StructProp->Struct)
				{
					PropInfo.SubCategoryObject = StructProp->Struct->GetPathName();
					Info.Dependencies.AddUnique(PropInfo.SubCategoryObject);
				}
			}
			else if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Prop))
			{
				if (const FStructProperty* InnerStruct = CastField<FStructProperty>(ArrayProp->Inner))
				{
					if (InnerStruct->Struct) Info.Dependencies.AddUnique(InnerStruct->Struct->GetPathName());
				}
			}
			else if (const FMapProperty* MapProp = CastField<FMapProperty>(Prop))
			{
				if (const FStructProperty* KeyStruct = CastField<FStructProperty>(MapProp->KeyProp))
				{
					if (KeyStruct->Struct) Info.Dependencies.AddUnique(KeyStruct->Struct->GetPathName());
				}
				if (const FStructProperty* ValStruct = CastField<FStructProperty>(MapProp->ValueProp))
				{
					if (ValStruct->Struct) Info.Dependencies.AddUnique(ValStruct->Struct->GetPathName());
				}
			}

			if (StructDefaults)
			{
				FString ExportVal;
				Prop->ExportText_Direct(ExportVal, Prop->ContainerPtrToValuePtr<uint8>(StructDefaults), StructDefaults, nullptr, PPF_None);
				PropInfo.DefaultValueString = ExportVal;
			}

			Info.Properties.Add(PropInfo);
		}
		OutManifest.Structs.Add(Info);
	}
}

void FTypeScanner::ExtractOccurrences(FTypeMigrationManifest& OutManifest)
{
	TSet<FString> TargetUDTypePaths;
	for (const auto& E : OutManifest.Enums) TargetUDTypePaths.Add(E.AssetPath);
	for (const auto& S : OutManifest.Structs) TargetUDTypePaths.Add(S.AssetPath);

	if (TargetUDTypePaths.Num() == 0) return;

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	TArray<FAssetData> BlueprintAssets;
	AssetRegistryModule.Get().GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), BlueprintAssets);

	for (const FAssetData& AssetData : BlueprintAssets)
	{
		if (!AssetData.PackagePath.ToString().StartsWith(TEXT("/Game"))) continue;

		UBlueprint* Blueprint = Cast<UBlueprint>(AssetData.GetAsset());
		if (!Blueprint || !Blueprint->GeneratedClass) continue;

		UObject* CDO = Blueprint->GeneratedClass->GetDefaultObject();
		if (!CDO) continue;

		for (TFieldIterator<FProperty> PropIt(Blueprint->GeneratedClass); PropIt; ++PropIt)
		{
			FProperty* Prop = *PropIt;
			bool bIsTargetType = false;

			if (const FStructProperty* StructProp = CastField<FStructProperty>(Prop))
			{
				if (StructProp->Struct && TargetUDTypePaths.Contains(StructProp->Struct->GetPathName()))
				{
					bIsTargetType = true;
				}
			}
			else if (const FByteProperty* ByteProp = CastField<FByteProperty>(Prop))
			{
				if (ByteProp->Enum && TargetUDTypePaths.Contains(ByteProp->Enum->GetPathName()))
				{
					bIsTargetType = true;
				}
			}
			else if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(Prop))
			{
				if (EnumProp->GetEnum() && TargetUDTypePaths.Contains(EnumProp->GetEnum()->GetPathName()))
				{
					bIsTargetType = true;
				}
			}
			else if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Prop))
			{
				if (const FStructProperty* InnerStruct = CastField<FStructProperty>(ArrayProp->Inner))
				{
					if (InnerStruct->Struct && TargetUDTypePaths.Contains(InnerStruct->Struct->GetPathName()))
					{
						bIsTargetType = true;
					}
				}
			}
			else if (const FMapProperty* MapProp = CastField<FMapProperty>(Prop))
			{
				if (const FStructProperty* KeyStruct = CastField<FStructProperty>(MapProp->KeyProp))
				{
					if (KeyStruct->Struct && TargetUDTypePaths.Contains(KeyStruct->Struct->GetPathName())) bIsTargetType = true;
				}
				if (const FStructProperty* ValStruct = CastField<FStructProperty>(MapProp->ValueProp))
				{
					if (ValStruct->Struct && TargetUDTypePaths.Contains(ValStruct->Struct->GetPathName())) bIsTargetType = true;
				}
			}

			if (bIsTargetType)
			{
				FString ExportVal;
				Prop->ExportText_Direct(ExportVal, Prop->ContainerPtrToValuePtr<uint8>(CDO), CDO, nullptr, PPF_None);

				FOccurrenceValueInfo OccInfo;
				OccInfo.AssetPath = AssetData.GetObjectPathString();
				OccInfo.TargetVariableName = Prop->GetName();
				OccInfo.SerializedValue = ExportVal;
				OccInfo.bIsPinLiteral = false;
				OutManifest.Occurrences.Add(OccInfo);
			}
		}
	}
}

bool FTypeScanner::SaveManifestToJson(const FTypeMigrationManifest& Manifest, const FString& FilePath)
{
	TSharedPtr<FJsonObject> RootObject = MakeShared<FJsonObject>();

	// Serialize Enums
	TArray<TSharedPtr<FJsonValue>> EnumsJson;
	for (const auto& EnumInfo : Manifest.Enums)
	{
		TSharedPtr<FJsonObject> EObj = MakeShared<FJsonObject>();
		EObj->SetStringField(TEXT("AssetPath"), EnumInfo.AssetPath);
		EObj->SetStringField(TEXT("NativeName"), EnumInfo.NativeName);

		TArray<TSharedPtr<FJsonValue>> EntriesJson;
		for (const auto& Entry : EnumInfo.Entries)
		{
			TSharedPtr<FJsonObject> EntryObj = MakeShared<FJsonObject>();
			EntryObj->SetStringField(TEXT("Name"), Entry.Name);
			EntryObj->SetStringField(TEXT("DisplayName"), Entry.DisplayName);
			EntryObj->SetStringField(TEXT("Tooltip"), Entry.Tooltip);
			EntriesJson.Add(MakeShared<FJsonValueObject>(EntryObj));
		}
		EObj->SetArrayField(TEXT("Entries"), EntriesJson);

		EnumsJson.Add(MakeShared<FJsonValueObject>(EObj));
	}
	RootObject->SetArrayField(TEXT("Enums"), EnumsJson);

	// Serialize Structs
	TArray<TSharedPtr<FJsonValue>> StructsJson;
	for (const auto& SInfo : Manifest.Structs)
	{
		TSharedPtr<FJsonObject> SObj = MakeShared<FJsonObject>();
		SObj->SetStringField(TEXT("AssetPath"), SInfo.AssetPath);
		SObj->SetStringField(TEXT("NativeName"), SInfo.NativeName);

		TArray<TSharedPtr<FJsonValue>> PropsJson;
		for (const auto& Prop : SInfo.Properties)
		{
			TSharedPtr<FJsonObject> PObj = MakeShared<FJsonObject>();
			PObj->SetStringField(TEXT("RawPropertyName"), Prop.RawPropertyName);
			PObj->SetStringField(TEXT("CleanPropertyName"), Prop.CleanPropertyName);
			PObj->SetStringField(TEXT("DisplayName"), Prop.DisplayName);
			PObj->SetStringField(TEXT("PropertyType"), Prop.PropertyType);
			PObj->SetStringField(TEXT("DefaultValue"), Prop.DefaultValueString);
			PropsJson.Add(MakeShared<FJsonValueObject>(PObj));
		}
		SObj->SetArrayField(TEXT("Properties"), PropsJson);

		StructsJson.Add(MakeShared<FJsonValueObject>(SObj));
	}
	RootObject->SetArrayField(TEXT("Structs"), StructsJson);

	// Serialize Occurrences
	TArray<TSharedPtr<FJsonValue>> OccurrencesJson;
	for (const auto& Occ : Manifest.Occurrences)
	{
		TSharedPtr<FJsonObject> OObj = MakeShared<FJsonObject>();
		OObj->SetStringField(TEXT("AssetPath"), Occ.AssetPath);
		OObj->SetStringField(TEXT("Variable"), Occ.TargetVariableName);
		OObj->SetStringField(TEXT("Value"), Occ.SerializedValue);
		OccurrencesJson.Add(MakeShared<FJsonValueObject>(OObj));
	}
	RootObject->SetArrayField(TEXT("Occurrences"), OccurrencesJson);

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(RootObject.ToSharedRef(), Writer);

	return FFileHelper::SaveStringToFile(OutputString, *FilePath);
}
