// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "HeaderGenerator.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "HAL/PlatformFileManager.h"

FString FHeaderGenerator::EscapeMetaString(const FString& InValue)
{
	FString Escaped = InValue;
	Escaped.ReplaceInline(TEXT("\\"), TEXT("\\\\"));
	Escaped.ReplaceInline(TEXT("\""), TEXT("\\\""));
	Escaped.ReplaceInline(TEXT("\r"), TEXT(""));
	Escaped.ReplaceInline(TEXT("\n"), TEXT(" "));
	return Escaped;
}

FString FHeaderGenerator::GetDefaultInitializerForType(const FString& CppType)
{
	const FString T = CppType.TrimStartAndEnd();
	if (T == TEXT("bool")) return TEXT("false");
	if (T == TEXT("float")) return TEXT("0.0f");
	if (T == TEXT("double")) return TEXT("0.0");
	if (T == TEXT("int32") || T == TEXT("int64") || T == TEXT("uint8") || T == TEXT("uint32") || T == TEXT("uint64")) return TEXT("0");
	if (T.EndsWith(TEXT("*"))) return TEXT("nullptr");
	return FString();
}

bool FHeaderGenerator::IsTypeDirectlyHashable(const FString& CppType)
{
	const FString T = CppType.TrimStartAndEnd();
	// Containers (TArray/TMap/TSet) and FText do not have built-in GetTypeHash overloads in UE5.
	if (T.StartsWith(TEXT("TArray<")) || T.StartsWith(TEXT("TMap<")) || T.StartsWith(TEXT("TSet<")) || T == TEXT("FText"))
	{
		return false;
	}
	return true;
}

void FHeaderGenerator::GenerateHeaders(const FTypeMigrationManifest& Manifest)
{
	FString OutputDir = FPaths::ProjectDir() / TEXT("Source") / FApp::GetProjectName() / TEXT("Public/MigratedTypes");
	IFileManager::Get().MakeDirectory(*OutputDir, true);

	if (Manifest.Enums.Num() > 0)
	{
		FString EnumsContent = TEXT("#pragma once\n\n#include \"CoreMinimal.h\"\n#include \"MigratedEnums.generated.h\"\n\n");
		for (const auto& EnumInfo : Manifest.Enums)
		{
			EnumsContent += GenerateEnumHeader(EnumInfo) + TEXT("\n\n");
		}
		FFileHelper::SaveStringToFile(EnumsContent, *(OutputDir / TEXT("MigratedEnums.h")));
	}
	else
	{
		FString EnumsContent = TEXT("#pragma once\n\n#include \"CoreMinimal.h\"\n\n");
		FFileHelper::SaveStringToFile(EnumsContent, *(OutputDir / TEXT("MigratedEnums.h")));
	}

	if (Manifest.Structs.Num() > 0)
	{
		TArray<FStructManifestInfo> SortedStructs = Manifest.Structs;
		SortStructsTopologically(SortedStructs);

		FString StructsContent = TEXT("#pragma once\n\n#include \"CoreMinimal.h\"\n#include \"MigratedTypes/MigratedEnums.h\"\n#include \"MigratedStructs.generated.h\"\n\n");
		for (const auto& StructInfo : SortedStructs)
		{
			StructsContent += GenerateStructHeader(StructInfo) + TEXT("\n\n");
		}
		FFileHelper::SaveStringToFile(StructsContent, *(OutputDir / TEXT("MigratedStructs.h")));
	}
	else
	{
		FString StructsContent = TEXT("#pragma once\n\n#include \"CoreMinimal.h\"\n#include \"MigratedTypes/MigratedEnums.h\"\n\n");
		FFileHelper::SaveStringToFile(StructsContent, *(OutputDir / TEXT("MigratedStructs.h")));
	}
}

FString FHeaderGenerator::GenerateEnumHeader(const FEnumManifestInfo& EnumInfo)
{
	FString Result = FString::Printf(TEXT("UENUM(BlueprintType)\nenum class %s : uint8\n{\n"), *EnumInfo.NativeName);
	for (const auto& Entry : EnumInfo.Entries)
	{
		Result += FString::Printf(TEXT("\t%s UMETA(DisplayName = \"%s\"),\n"), *Entry.Name, *EscapeMetaString(Entry.DisplayName));
	}
	Result += TEXT("};");
	return Result;
}

FString FHeaderGenerator::GenerateStructHeader(const FStructManifestInfo& StructInfo)
{
	FString Result = FString::Printf(
		TEXT("USTRUCT(BlueprintType)\nstruct %s\n{\n\tGENERATED_BODY()\n\n"),
		*StructInfo.NativeName
	);

	TArray<FString> FieldNames;
	bool bAllFieldsHashable = (StructInfo.Properties.Num() > 0);

	for (const auto& Prop : StructInfo.Properties)
	{
		const FString PropIdentifier = !Prop.CleanPropertyName.IsEmpty() ? Prop.CleanPropertyName : Prop.RawPropertyName;
		const FString DefaultInit = GetDefaultInitializerForType(Prop.PropertyType);
		const FString InitSuffix = DefaultInit.IsEmpty() ? TEXT("") : FString::Printf(TEXT(" = %s"), *DefaultInit);

		if (!Prop.DisplayName.IsEmpty())
		{
			Result += FString::Printf(
				TEXT("\tUPROPERTY(EditAnywhere, BlueprintReadWrite, Category = \"Migrated\", meta = (DisplayName = \"%s\"))\n\t%s %s%s;\n\n"),
				*EscapeMetaString(Prop.DisplayName),
				*Prop.PropertyType,
				*PropIdentifier,
				*InitSuffix
			);
		}
		else
		{
			Result += FString::Printf(
				TEXT("\tUPROPERTY(EditAnywhere, BlueprintReadWrite, Category = \"Migrated\")\n\t%s %s%s;\n\n"),
				*Prop.PropertyType,
				*PropIdentifier,
				*InitSuffix
			);
		}

		FieldNames.Add(PropIdentifier);
		if (!IsTypeDirectlyHashable(Prop.PropertyType))
		{
			bAllFieldsHashable = false;
		}
	}

	// Safe field-by-field equality (avoids FMemory::Memcmp UB on FString/TArray/padding bytes).
	Result += FString::Printf(TEXT("\tbool operator==(const %s& Other) const\n\t{\n\t\treturn "), *StructInfo.NativeName);
	if (FieldNames.Num() == 0)
	{
		Result += TEXT("true");
	}
	else
	{
		for (int32 Index = 0; Index < FieldNames.Num(); ++Index)
		{
			if (Index > 0)
			{
				Result += TEXT(" && ");
			}
			Result += FString::Printf(TEXT("%s == Other.%s"), *FieldNames[Index], *FieldNames[Index]);
		}
	}
	Result += TEXT(";\n\t}\n\n");

	Result += FString::Printf(
		TEXT("\tbool operator!=(const %s& Other) const\n\t{\n\t\treturn !(*this == Other);\n\t}\n"),
		*StructInfo.NativeName
	);

	// Emit GetTypeHash using HashCombine ONLY when every field is safely hashable.
	if (bAllFieldsHashable)
	{
		Result += FString::Printf(TEXT("\n\tfriend uint32 GetTypeHash(const %s& Value)\n\t{\n\t\tuint32 Hash = 0;\n"), *StructInfo.NativeName);
		for (const FString& FieldName : FieldNames)
		{
			Result += FString::Printf(TEXT("\t\tHash = HashCombine(Hash, GetTypeHash(Value.%s));\n"), *FieldName);
		}
		Result += TEXT("\t\treturn Hash;\n\t}\n");
	}

	Result += TEXT("};");
	return Result;
}

void FHeaderGenerator::SortStructsTopologically(TArray<FStructManifestInfo>& InOutStructs)
{
	TArray<FStructManifestInfo> Result;
	TSet<FString> EmittedAssetPaths;

	bool bMadeProgress = true;
	while (InOutStructs.Num() > 0 && bMadeProgress)
	{
		bMadeProgress = false;
		for (int32 i = InOutStructs.Num() - 1; i >= 0; --i)
		{
			const FStructManifestInfo& Candidate = InOutStructs[i];
			bool bAllDepsEmitted = true;

			for (const FString& Dep : Candidate.Dependencies)
			{
				if (Dep != Candidate.AssetPath && !EmittedAssetPaths.Contains(Dep))
				{
					bool bDepIsManaged = false;
					for (const auto& S : InOutStructs)
					{
						if (S.AssetPath == Dep) { bDepIsManaged = true; break; }
					}

					if (bDepIsManaged)
					{
						bAllDepsEmitted = false;
						break;
					}
				}
			}

			if (bAllDepsEmitted)
			{
				EmittedAssetPaths.Add(Candidate.AssetPath);
				Result.Add(Candidate);
				InOutStructs.RemoveAt(i);
				bMadeProgress = true;
			}
		}
	}

	Result.Append(InOutStructs);
	InOutStructs = Result;
}
