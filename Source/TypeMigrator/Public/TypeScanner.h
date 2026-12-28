// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Engine/UserDefinedEnum.h"
#include "StructUtils/UserDefinedStruct.h"

struct FEnumEntryInfo
{
	FString Name;
	FString DisplayName;
	FString Tooltip;
};

struct FEnumManifestInfo
{
	FString AssetPath;
	FString NativeName; // e.g. EMyCustomEnum
	TArray<FEnumEntryInfo> Entries;
};

struct FStructPropertyInfo
{
	FString RawPropertyName;      // Guid-based property name (MemberVar_0_E84942...)
	FString CleanPropertyName;    // Clean authored name (e.g. Health, PlayerName, etc.)
	FString DisplayName;          // UI Display Name
	FString PropertyType;
	FString SubCategoryObject;    // For nested struct/enum type path
	FString DefaultValueString;
};

struct FStructManifestInfo
{
	FString AssetPath;
	FString NativeName; // e.g. FMyCustomStruct
	TArray<FStructPropertyInfo> Properties;
	TArray<FString> Dependencies; // Asset paths of nested structs
};

struct FOccurrenceValueInfo
{
	FString AssetPath;
	FString TargetVariableName;
	FString SerializedValue;
	bool bIsPinLiteral;
};

struct FTypeMigrationManifest
{
	TArray<FEnumManifestInfo> Enums;
	TArray<FStructManifestInfo> Structs;
	TArray<FOccurrenceValueInfo> Occurrences;
};

class FTypeScanner
{
public:
	FTypeMigrationManifest ScanAndExtract();
	bool SaveManifestToJson(const FTypeMigrationManifest& Manifest, const FString& FilePath);

private:
	void ExtractEnums(FTypeMigrationManifest& OutManifest);
	void ExtractStructs(FTypeMigrationManifest& OutManifest);
	void ExtractOccurrences(FTypeMigrationManifest& OutManifest);
	FString ConvertPropertyToCppType(const FProperty* Prop);
};
