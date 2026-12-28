// Copyright (c) 2026 Shankharaj Datta. All Rights Reserved. Licensed under the MIT License.

#include "BlueprintCppExporter.h"
#include "BlueprintDumper.h"
#include "TypeMigratorModule.h"

#include "Dom/JsonObject.h"
#include "Engine/Blueprint.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	FString PinCategoryToCppType(const FString& PinCategory, const FString& SubObjPath, const FString& ContainerType, const FString& ValueCat, const FString& ValueSubObj)
	{
		auto ResolveScalar = [](const FString& Cat, const FString& ObjPath) -> FString
		{
			const FString ObjName = FPaths::GetExtension(ObjPath).IsEmpty() ? ObjPath : FPaths::GetExtension(ObjPath);
			if (Cat == TEXT("bool")) return TEXT("bool");
			if (Cat == TEXT("int")) return TEXT("int32");
			if (Cat == TEXT("int64")) return TEXT("int64");
			if (Cat == TEXT("real") || Cat == TEXT("float")) return TEXT("float");
			if (Cat == TEXT("double")) return TEXT("double");
			if (Cat == TEXT("string")) return TEXT("FString");
			if (Cat == TEXT("name")) return TEXT("FName");
			if (Cat == TEXT("text")) return TEXT("FText");
			if (Cat == TEXT("byte")) return ObjName.IsEmpty() ? TEXT("uint8") : ObjName;
			if (Cat == TEXT("struct")) return ObjName.IsEmpty() ? TEXT("FVector") : FString::Printf(TEXT("F%s"), *ObjName);
			if (Cat == TEXT("object") || Cat == TEXT("softobject")) return ObjName.IsEmpty() ? TEXT("TObjectPtr<UObject>") : FString::Printf(TEXT("TObjectPtr<U%s>"), *ObjName);
			return TEXT("UObject*");
		};

		const FString BaseType = ResolveScalar(PinCategory, SubObjPath);
		if (ContainerType == TEXT("Array"))
		{
			return FString::Printf(TEXT("TArray<%s>"), *BaseType);
		}
		if (ContainerType == TEXT("Set"))
		{
			return FString::Printf(TEXT("TSet<%s>"), *BaseType);
		}
		if (ContainerType == TEXT("Map"))
		{
			return FString::Printf(TEXT("TMap<%s, %s>"), *BaseType, *ResolveScalar(ValueCat, ValueSubObj));
		}
		return BaseType;
	}

	FString CleanClassName(const FString& RawName)
	{
		FString Name = RawName;
		Name.ReplaceInline(TEXT("BP_"), TEXT(""));
		Name.ReplaceInline(TEXT(" "), TEXT(""));
		return Name.IsEmpty() ? TEXT("GeneratedActor") : Name;
	}
}

FBlueprintCppExportResult FBlueprintCppExporter::GenerateCppScaffold(UBlueprint* Blueprint)
{
	FBlueprintCppExportResult Result;
	if (!Blueprint || !IsValid(Blueprint))
	{
		return Result;
	}

	const TSharedPtr<FJsonObject> Json = FBlueprintDumper::DumpBlueprintToJsonObject(Blueprint, false);
	const TSharedPtr<FJsonObject> BPData = Json->GetObjectField(TEXT("BlueprintData"));

	const FString ParentPath = BPData->GetStringField(TEXT("ParentClass"));
	const FString ParentName = Blueprint->ParentClass ? FString::Printf(TEXT("%s%s"), Blueprint->ParentClass->GetPrefixCPP(), *Blueprint->ParentClass->GetName()) : TEXT("AActor");
	const FString Prefix = Blueprint->ParentClass ? Blueprint->ParentClass->GetPrefixCPP() : TEXT("A");
	const FString BaseName = CleanClassName(Blueprint->GetName());
	Result.ClassName = Prefix + BaseName;

	// Build Header (.h)
	FString H;
	H += TEXT("#pragma once\n\n#include \"CoreMinimal.h\"\n");
	H += FString::Printf(TEXT("#include \"%s.generated.h\"\n\n"), *BaseName);

	// Forward declare SCS components.
	TArray<TSharedPtr<FJsonValue>> Comps;
	if (BPData->HasTypedField<EJson::Array>(TEXT("Components")))
	{
		Comps = BPData->GetArrayField(TEXT("Components"));
	}
	TSet<FString> ForwardDeclared;
	for (const TSharedPtr<FJsonValue>& Val : Comps)
	{
		const TSharedPtr<FJsonObject> CompObj = Val.IsValid() ? Val->AsObject() : nullptr;
		if (!CompObj.IsValid()) continue;
		const FString CompClassName = FPaths::GetExtension(CompObj->GetStringField(TEXT("ComponentClass")));
		if (!CompClassName.IsEmpty() && !ForwardDeclared.Contains(CompClassName))
		{
			ForwardDeclared.Add(CompClassName);
			H += FString::Printf(TEXT("class U%s;\n"), *CompClassName);
		}
	}
	if (ForwardDeclared.Num() > 0)
	{
		H += TEXT("\n");
	}

	H += FString::Printf(TEXT("UCLASS(Blueprintable)\nclass %s : public %s"), *Result.ClassName, *ParentName);
	if (BPData->HasTypedField<EJson::Array>(TEXT("ImplementedInterfaces")))
	{
		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("ImplementedInterfaces")))
		{
			const FString IfaceName = FPaths::GetExtension(Val->AsString());
			if (!IfaceName.IsEmpty())
			{
				H += FString::Printf(TEXT(", public I%s"), *IfaceName);
			}
		}
	}
	H += TEXT("\n{\n\tGENERATED_BODY()\n\npublic:\n");
	H += FString::Printf(TEXT("\t%s();\n\n"), *Result.ClassName);

	// SCS Components as UPROPERTY
	for (const TSharedPtr<FJsonValue>& Val : Comps)
	{
		const TSharedPtr<FJsonObject> CompObj = Val.IsValid() ? Val->AsObject() : nullptr;
		if (!CompObj.IsValid()) continue;
		const FString CompName = CompObj->GetStringField(TEXT("ComponentName"));
		const FString CompClassName = FPaths::GetExtension(CompObj->GetStringField(TEXT("ComponentClass")));
		H += FString::Printf(
			TEXT("\tUPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = \"Components\")\n\tTObjectPtr<U%s> %s;\n\n"),
			*CompClassName, *CompName);
	}

	// Member Variables
	if (BPData->HasTypedField<EJson::Array>(TEXT("MemberVariables")))
	{
		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("MemberVariables")))
		{
			const TSharedPtr<FJsonObject> VarObj = Val.IsValid() ? Val->AsObject() : nullptr;
			if (!VarObj.IsValid()) continue;
			const FString VarName = VarObj->GetStringField(TEXT("VarName"));
			const FString Category = VarObj->GetStringField(TEXT("Category"));
			FString ValueCat;
			FString ValueSubObj;
			VarObj->TryGetStringField(TEXT("ValueTerminalCategory"), ValueCat);
			VarObj->TryGetStringField(TEXT("ValueTerminalSubCategoryObject"), ValueSubObj);
			const FString CppType = PinCategoryToCppType(
				VarObj->GetStringField(TEXT("PinCategory")),
				VarObj->GetStringField(TEXT("SubCategoryObject")),
				VarObj->GetStringField(TEXT("ContainerType")),
				ValueCat,
				ValueSubObj);

			H += FString::Printf(
				TEXT("\tUPROPERTY(EditAnywhere, BlueprintReadWrite, Category = \"%s\")\n\t%s %s;\n\n"),
				Category.IsEmpty() ? TEXT("Default") : *Category,
				*CppType,
				*VarName);
		}
	}

	// Function graph stubs
	TArray<FString> StubFunctions;
	if (BPData->HasTypedField<EJson::Array>(TEXT("Graphs")))
	{
		for (const TSharedPtr<FJsonValue>& Val : BPData->GetArrayField(TEXT("Graphs")))
		{
			const TSharedPtr<FJsonObject> GraphObj = Val.IsValid() ? Val->AsObject() : nullptr;
			if (!GraphObj.IsValid()) continue;
			const FString GraphName = GraphObj->GetStringField(TEXT("GraphName"));
			const FString GraphType = GraphObj->GetStringField(TEXT("GraphType"));
			if (GraphType == TEXT("GT_Function") && !GraphName.IsEmpty() && GraphName != TEXT("UserConstructionScript"))
			{
				StubFunctions.Add(GraphName);
				H += FString::Printf(TEXT("\tUFUNCTION(BlueprintCallable, Category = \"Generated\")\n\tvoid %s();\n\n"), *GraphName);
			}
		}
	}

	H += TEXT("};\n");

	// Build Source (.cpp)
	FString C;
	C += FString::Printf(TEXT("#include \"%s.h\"\n\n"), *BaseName);
	C += FString::Printf(TEXT("%s::%s()\n{\n"), *Result.ClassName, *Result.ClassName);

	for (const TSharedPtr<FJsonValue>& Val : Comps)
	{
		const TSharedPtr<FJsonObject> CompObj = Val.IsValid() ? Val->AsObject() : nullptr;
		if (!CompObj.IsValid()) continue;
		const FString CompName = CompObj->GetStringField(TEXT("ComponentName"));
		const FString CompClassName = FPaths::GetExtension(CompObj->GetStringField(TEXT("ComponentClass")));
		const bool bIsRoot = CompObj->GetBoolField(TEXT("bIsRootComponent"));
		const FString ParentComp = CompObj->GetStringField(TEXT("ParentComponent"));

		C += FString::Printf(TEXT("\t%s = CreateDefaultSubobject<U%s>(TEXT(\"%s\"));\n"), *CompName, *CompClassName, *CompName);
		if (bIsRoot)
		{
			C += FString::Printf(TEXT("\tRootComponent = %s;\n"), *CompName);
		}
		else if (!ParentComp.IsEmpty())
		{
			C += FString::Printf(TEXT("\t%s->SetupAttachment(%s);\n"), *CompName, *ParentComp);
		}
	}

	if (BPData->HasTypedField<EJson::Object>(TEXT("CDOOverrides")))
	{
		const TSharedPtr<FJsonObject> Overrides = BPData->GetObjectField(TEXT("CDOOverrides"));
		if (Overrides->Values.Num() > 0)
		{
			C += TEXT("\n\t// CDO property overrides captured from Blueprint:\n");
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Overrides->Values)
			{
				C += FString::Printf(TEXT("\t// TODO: %s = %s;\n"), *Pair.Key, *Pair.Value->AsString());
			}
		}
	}

	C += TEXT("}\n");

	for (const FString& FuncName : StubFunctions)
	{
		C += FString::Printf(TEXT("\nvoid %s::%s()\n{\n\t// TODO: port Blueprint graph logic for '%s'.\n}\n"),
			*Result.ClassName, *FuncName, *FuncName);
	}

	Result.HeaderContent = MoveTemp(H);
	Result.SourceContent = MoveTemp(C);
	return Result;
}

bool FBlueprintCppExporter::ExportBlueprintToCpp(UBlueprint* Blueprint, const FString& OutputDir)
{
	const FBlueprintCppExportResult Export = GenerateCppScaffold(Blueprint);
	if (Export.ClassName.IsEmpty())
	{
		return false;
	}

	const FString TargetDir = OutputDir.IsEmpty()
		? (FPaths::ProjectSavedDir() / TEXT("BlueprintCppExport"))
		: OutputDir;
	IFileManager::Get().MakeDirectory(*TargetDir, true);

	const FString BaseFileName = CleanClassName(Blueprint->GetName());
	const bool bWroteH = FFileHelper::SaveStringToFile(Export.HeaderContent, *(TargetDir / (BaseFileName + TEXT(".h"))));
	const bool bWroteCpp = FFileHelper::SaveStringToFile(Export.SourceContent, *(TargetDir / (BaseFileName + TEXT(".cpp"))));

	UE_LOG(LogTypeMigrator, Display, TEXT("[BlueprintCppExporter] Exported %s (.h/.cpp) to %s"),
		*Export.ClassName, *TargetDir);
	return bWroteH && bWroteCpp;
}
