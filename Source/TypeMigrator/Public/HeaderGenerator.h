// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "TypeScanner.h"

class TYPEMIGRATOR_API FHeaderGenerator
{
public:
	void GenerateHeaders(const FTypeMigrationManifest& Manifest);

	/** Generates a single UENUM header block. Public for headless verification. */
	static FString GenerateEnumHeader(const FEnumManifestInfo& EnumInfo);

	/** Generates a single USTRUCT header block with safe field-by-field == and HashCombine. */
	static FString GenerateStructHeader(const FStructManifestInfo& StructInfo);

	/** Escapes backslashes and double quotes for safe UMETA string literals. */
	static FString EscapeMetaString(const FString& InValue);

	/** Returns a safe default initializer literal for primitive C++ types, or empty if class/struct handles construction. */
	static FString GetDefaultInitializerForType(const FString& CppType);

	/** Returns true when a generated field type supports GetTypeHash cleanly without UB. */
	static bool IsTypeDirectlyHashable(const FString& CppType);

private:
	void SortStructsTopologically(TArray<FStructManifestInfo>& InOutStructs);
};
