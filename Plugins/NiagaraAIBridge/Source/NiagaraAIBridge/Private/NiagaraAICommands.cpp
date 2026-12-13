#include "NiagaraAICommands.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/StringOutputDevice.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectIterator.h"

#include "Editor.h"
#include "FileHelpers.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Factories/Factory.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeOutput.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraDataInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraTypes.h"
#include "NiagaraCommon.h"
#include "NiagaraShared.h"

#include "ViewModels/NiagaraSystemViewModel.h"
#include "ViewModels/NiagaraEmitterHandleViewModel.h"
#include "ViewModels/Stack/NiagaraStackViewModel.h"
#include "ViewModels/Stack/NiagaraStackEntry.h"
#include "ViewModels/Stack/NiagaraStackScriptItemGroup.h"
#include "ViewModels/Stack/NiagaraStackModuleItem.h"
#include "ViewModels/Stack/NiagaraStackFunctionInput.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"
#include "ViewModels/Stack/NiagaraParameterHandle.h"

#include "IPythonScriptPlugin.h"
#include "PythonScriptTypes.h"

namespace NiagaraAI
{
// ---------------------------------------------------------------------------------------------------------------------
// Small JSON helpers
// ---------------------------------------------------------------------------------------------------------------------

using FJsonArray = TArray<TSharedPtr<FJsonValue>>;

struct FCtx
{
	const FJsonObject& P;
	TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	FString Err;

	explicit FCtx(const FJsonObject& InParams) : P(InParams) {}

	bool Fail(const FString& Message) { Err = Message; return false; }

	FString Str(const TCHAR* Key, const FString& Default = FString()) const
	{
		FString V;
		return P.TryGetStringField(Key, V) ? V : Default;
	}
	bool Has(const TCHAR* Key) const { return P.HasField(Key); }
	bool Bool(const TCHAR* Key, bool Default) const
	{
		bool V;
		return P.TryGetBoolField(Key, V) ? V : Default;
	}
	int32 Int(const TCHAR* Key, int32 Default) const
	{
		int32 V;
		return P.TryGetNumberField(Key, V) ? V : Default;
	}
	bool Require(const TCHAR* Key, FString& OutValue)
	{
		if (!P.TryGetStringField(Key, OutValue) || OutValue.IsEmpty())
		{
			return Fail(FString::Printf(TEXT("Missing required string parameter '%s'."), Key));
		}
		return true;
	}
};

static FString JsonToString(const TSharedRef<FJsonObject>& Obj)
{
	FString Out;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(Obj, Writer);
	return Out;
}

static FString Truncate(const FString& In, int32 Max = 300)
{
	return In.Len() > Max ? In.Left(Max) + TEXT("...") : In;
}

// ---------------------------------------------------------------------------------------------------------------------
// Asset helpers
// ---------------------------------------------------------------------------------------------------------------------

/** "/Game/FX/NS_Fire" -> "/Game/FX/NS_Fire.NS_Fire" */
static FString NormalizeObjectPath(const FString& InPath)
{
	FString Path = InPath.TrimStartAndEnd();
	if (Path.StartsWith(TEXT("'")) || Path.Contains(TEXT("'")))
	{
		// NiagaraSystem'/Game/X.X' style reference
		int32 First, Last;
		if (Path.FindChar('\'', First) && Path.FindLastChar('\'', Last) && Last > First)
		{
			Path = Path.Mid(First + 1, Last - First - 1);
		}
	}
	if (!Path.Contains(TEXT(".")))
	{
		Path = Path + TEXT(".") + FPackageName::GetShortName(Path);
	}
	return Path;
}

template <typename T>
static T* LoadAsset(const FString& Path, FCtx& C)
{
	T* Obj = LoadObject<T>(nullptr, *NormalizeObjectPath(Path));
	if (!Obj)
	{
		C.Fail(FString::Printf(TEXT("Could not load %s at '%s'."), *T::StaticClass()->GetName(), *Path));
	}
	return Obj;
}

static UClass* FindScriptClass(const FString& ModuleName, const FString& ClassName)
{
	return FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/%s.%s"), *ModuleName, *ClassName));
}

// ---------------------------------------------------------------------------------------------------------------------
// Value conversion (Niagara struct <-> JSON)
// ---------------------------------------------------------------------------------------------------------------------

static TSharedPtr<FJsonValue> FloatArray(const uint8* Mem, int32 Count)
{
	FJsonArray Arr;
	const float* F = reinterpret_cast<const float*>(Mem);
	for (int32 i = 0; i < Count; ++i)
	{
		Arr.Add(MakeShared<FJsonValueNumber>(F[i]));
	}
	return MakeShared<FJsonValueArray>(Arr);
}

static int32 FloatCountForStruct(const FString& Name)
{
	if (Name == TEXT("Vector2f")) return 2;
	if (Name == TEXT("Vector3f") || Name == TEXT("NiagaraPosition")) return 3;
	if (Name == TEXT("Vector4f") || Name == TEXT("Quat4f") || Name == TEXT("LinearColor")) return 4;
	return 0;
}

static TSharedPtr<FJsonValue> StructToJson(const UScriptStruct* Struct, const uint8* Mem, const UEnum* Enum)
{
	if (!Struct || !Mem)
	{
		return MakeShared<FJsonValueNull>();
	}
	const FString Name = Struct->GetName();
	if (Name == TEXT("NiagaraFloat"))
	{
		return MakeShared<FJsonValueNumber>(*reinterpret_cast<const float*>(Mem));
	}
	if (Name == TEXT("NiagaraInt32"))
	{
		const int32 V = *reinterpret_cast<const int32*>(Mem);
		if (Enum)
		{
			// Display names are what users see (user-defined enums have internal names like "NewEnumerator1").
			FString EnumName = Enum->GetDisplayNameTextByValue(V).ToString();
			if (EnumName.IsEmpty())
			{
				EnumName = Enum->GetNameStringByValue(V);
			}
			if (!EnumName.IsEmpty())
			{
				return MakeShared<FJsonValueString>(EnumName);
			}
		}
		return MakeShared<FJsonValueNumber>(V);
	}
	if (Name == TEXT("NiagaraBool"))
	{
		return MakeShared<FJsonValueBoolean>(*reinterpret_cast<const int32*>(Mem) != 0);
	}
	if (const int32 Count = FloatCountForStruct(Name))
	{
		return FloatArray(Mem, Count);
	}
	FString Text;
	Struct->ExportText(Text, Mem, nullptr, nullptr, PPF_None, nullptr);
	return MakeShared<FJsonValueString>(Truncate(Text));
}

static bool ImportStructText(const UScriptStruct* Struct, uint8* Mem, const FString& Text, FString& OutErr)
{
	FStringOutputDevice Errors;
	const TCHAR* Result = Struct->ImportText(*Text, Mem, nullptr, PPF_None, &Errors, Struct->GetName());
	if (!Result || !Errors.IsEmpty())
	{
		OutErr = FString::Printf(TEXT("Could not parse '%s' as %s. %s"), *Text, *Struct->GetName(), *Errors);
		return false;
	}
	return true;
}

/** Writes a JSON value into already-initialized struct memory. Accepts numbers, bools, arrays, {"X":..} objects, enum names or UE text. */
static bool JsonToStruct(const UScriptStruct* Struct, uint8* Mem, const UEnum* Enum, const TSharedPtr<FJsonValue>& Value, FString& OutErr)
{
	if (!Struct || !Value.IsValid())
	{
		OutErr = TEXT("No value given.");
		return false;
	}
	const FString Name = Struct->GetName();

	if (Name == TEXT("NiagaraFloat"))
	{
		double D;
		if (Value->TryGetNumber(D)) { *reinterpret_cast<float*>(Mem) = (float)D; return true; }
	}
	else if (Name == TEXT("NiagaraInt32"))
	{
		double D;
		if (Value->TryGetNumber(D)) { *reinterpret_cast<int32*>(Mem) = (int32)D; return true; }
		FString S;
		if (Enum && Value->TryGetString(S))
		{
			int64 EnumValue = Enum->GetValueByNameString(S);
			if (EnumValue == INDEX_NONE)
			{
				// Try matching the display name / short name case-insensitively.
				for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
				{
					const FString Short = Enum->GetNameStringByIndex(i);
					const FString Display = Enum->GetDisplayNameTextByIndex(i).ToString();
					if (Short.Equals(S, ESearchCase::IgnoreCase) || Display.Equals(S, ESearchCase::IgnoreCase))
					{
						EnumValue = Enum->GetValueByIndex(i);
						break;
					}
				}
			}
			if (EnumValue == INDEX_NONE)
			{
				FString Options;
				for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
				{
					Options += TEXT("\"") + Enum->GetDisplayNameTextByIndex(i).ToString() + TEXT("\" ");
				}
				OutErr = FString::Printf(TEXT("'%s' is not a value of %s. Options: %s"), *S, *Enum->GetName(), *Options);
				return false;
			}
			*reinterpret_cast<int32*>(Mem) = (int32)EnumValue;
			return true;
		}
	}
	else if (Name == TEXT("NiagaraBool"))
	{
		bool B;
		double D;
		FString S;
		if (Value->TryGetBool(B)) { reinterpret_cast<FNiagaraBool*>(Mem)->SetValue(B); return true; }
		if (Value->TryGetNumber(D)) { reinterpret_cast<FNiagaraBool*>(Mem)->SetValue(D != 0.0); return true; }
		if (Value->TryGetString(S)) { reinterpret_cast<FNiagaraBool*>(Mem)->SetValue(S.ToBool()); return true; }
	}
	else if (const int32 Count = FloatCountForStruct(Name))
	{
		const FJsonArray* Arr;
		double D;
		if (Value->TryGetArray(Arr))
		{
			float* F = reinterpret_cast<float*>(Mem);
			for (int32 i = 0; i < Count && i < Arr->Num(); ++i)
			{
				F[i] = (float)(*Arr)[i]->AsNumber();
			}
			if (Name == TEXT("LinearColor") && Arr->Num() == 3)
			{
				F[3] = 1.0f;
			}
			return true;
		}
		if (Value->TryGetNumber(D))
		{
			float* F = reinterpret_cast<float*>(Mem);
			for (int32 i = 0; i < Count; ++i) { F[i] = (float)D; }
			if (Name == TEXT("LinearColor")) { F[3] = 1.0f; }
			return true;
		}
	}

	// Object {"X":1,"Y":2} -> "(X=1,Y=2)"
	const TSharedPtr<FJsonObject>* Obj;
	if (Value->TryGetObject(Obj))
	{
		FString Text = TEXT("(");
		bool bFirst = true;
		for (const auto& Pair : (*Obj)->Values)
		{
			FString V;
			if (!Pair.Value->TryGetString(V))
			{
				double D;
				bool B;
				if (Pair.Value->TryGetNumber(D)) V = FString::SanitizeFloat(D);
				else if (Pair.Value->TryGetBool(B)) V = B ? TEXT("True") : TEXT("False");
			}
			Text += (bFirst ? FString() : FString(TEXT(","))) + FString(Pair.Key) + TEXT("=") + V;
			bFirst = false;
		}
		Text += TEXT(")");
		return ImportStructText(Struct, Mem, Text, OutErr);
	}

	FString S;
	if (Value->TryGetString(S))
	{
		return ImportStructText(Struct, Mem, S, OutErr);
	}

	OutErr = FString::Printf(TEXT("Unsupported value for type %s."), *Name);
	return false;
}

static FString TypeName(const FNiagaraTypeDefinition& Type)
{
	if (UEnum* Enum = Type.GetEnum())
	{
		return FString::Printf(TEXT("enum %s"), *Enum->GetName());
	}
	if (Type.IsDataInterface())
	{
		return FString::Printf(TEXT("data_interface %s"), Type.GetClass() ? *Type.GetClass()->GetName() : TEXT("?"));
	}
	if (Type.IsUObject())
	{
		return FString::Printf(TEXT("object %s"), Type.GetClass() ? *Type.GetClass()->GetName() : TEXT("?"));
	}
	return Type.GetName();
}

static bool ParseUserType(const FString& InType, FNiagaraTypeDefinition& Out)
{
	const FString T = InType.ToLower();
	if (T == TEXT("float")) { Out = FNiagaraTypeDefinition::GetFloatDef(); return true; }
	if (T == TEXT("int") || T == TEXT("int32")) { Out = FNiagaraTypeDefinition::GetIntDef(); return true; }
	if (T == TEXT("bool")) { Out = FNiagaraTypeDefinition::GetBoolDef(); return true; }
	if (T == TEXT("vec2") || T == TEXT("vector2")) { Out = FNiagaraTypeDefinition::GetVec2Def(); return true; }
	if (T == TEXT("vec3") || T == TEXT("vector") || T == TEXT("vector3")) { Out = FNiagaraTypeDefinition::GetVec3Def(); return true; }
	if (T == TEXT("vec4") || T == TEXT("vector4")) { Out = FNiagaraTypeDefinition::GetVec4Def(); return true; }
	if (T == TEXT("color") || T == TEXT("linearcolor")) { Out = FNiagaraTypeDefinition::GetColorDef(); return true; }
	if (T == TEXT("position")) { Out = FNiagaraTypeDefinition::GetPositionDef(); return true; }
	if (T == TEXT("quat")) { Out = FNiagaraTypeDefinition::GetQuatDef(); return true; }
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Reflection property helpers (renderers, emitter settings, system settings, data interfaces)
// ---------------------------------------------------------------------------------------------------------------------

static FProperty* FindPropertyLoose(const UStruct* Struct, const FString& Name)
{
	if (FProperty* P = FindFProperty<FProperty>(Struct, *Name))
	{
		return P;
	}
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		if (It->GetName().Equals(Name, ESearchCase::IgnoreCase) || It->GetDisplayNameText().ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			return *It;
		}
	}
	return nullptr;
}

/** Sets Struct/Container property at dotted Path (nested structs allowed) from UE text. Returns the top-level property. */
static FProperty* SetPropertyText(const UStruct* Struct, void* Container, const FString& Path, const FString& Value, UObject* Owner, FString& OutErr)
{
	TArray<FString> Parts;
	Path.ParseIntoArray(Parts, TEXT("."));
	if (Parts.Num() == 0)
	{
		OutErr = TEXT("Empty property path.");
		return nullptr;
	}

	const UStruct* CurStruct = Struct;
	void* CurContainer = Container;
	FProperty* TopProperty = nullptr;
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		FProperty* Prop = FindPropertyLoose(CurStruct, Parts[i]);
		if (!Prop)
		{
			FString Available;
			for (TFieldIterator<FProperty> It(CurStruct); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_Edit)) { Available += It->GetName() + TEXT(" "); }
			}
			OutErr = FString::Printf(TEXT("Property '%s' not found on %s. Editable properties: %s"), *Parts[i], *CurStruct->GetName(), *Available);
			return nullptr;
		}
		if (!TopProperty)
		{
			TopProperty = Prop;
		}
		if (i < Parts.Num() - 1)
		{
			FStructProperty* StructProp = CastField<FStructProperty>(Prop);
			if (!StructProp)
			{
				OutErr = FString::Printf(TEXT("'%s' is not a struct, cannot go deeper."), *Parts[i]);
				return nullptr;
			}
			CurContainer = StructProp->ContainerPtrToValuePtr<void>(CurContainer);
			CurStruct = StructProp->Struct;
		}
		else
		{
			FStringOutputDevice Errors;
			void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(CurContainer);
			const TCHAR* Result = Prop->ImportText_Direct(*Value, ValuePtr, Owner, PPF_None, &Errors);
			if (!Result || !Errors.IsEmpty())
			{
				OutErr = FString::Printf(TEXT("Could not set '%s' to '%s'. %s"), *Path, *Value, *Errors);
				return nullptr;
			}
		}
	}
	return TopProperty;
}

static TSharedRef<FJsonObject> DumpProperties(const UStruct* Struct, const void* Container, UObject* Owner)
{
	TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		FProperty* Prop = *It;
		if (!Prop->HasAnyPropertyFlags(CPF_Edit) || Prop->HasAnyPropertyFlags(CPF_Deprecated))
		{
			continue;
		}
		FString Text;
		Prop->ExportTextItem_Direct(Text, Prop->ContainerPtrToValuePtr<void>(Container), nullptr, Owner, PPF_None);
		Out->SetStringField(Prop->GetName(), Truncate(Text, 200));
	}
	return Out;
}

static const UScriptStruct* EmitterDataStruct()
{
	return FindObject<UScriptStruct>(nullptr, TEXT("/Script/Niagara.VersionedNiagaraEmitterData"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Stage names
// ---------------------------------------------------------------------------------------------------------------------

static FString StageName(ENiagaraScriptUsage Usage)
{
	switch (Usage)
	{
	case ENiagaraScriptUsage::SystemSpawnScript: return TEXT("SystemSpawn");
	case ENiagaraScriptUsage::SystemUpdateScript: return TEXT("SystemUpdate");
	case ENiagaraScriptUsage::EmitterSpawnScript: return TEXT("EmitterSpawn");
	case ENiagaraScriptUsage::EmitterUpdateScript: return TEXT("EmitterUpdate");
	case ENiagaraScriptUsage::ParticleSpawnScript:
	case ENiagaraScriptUsage::ParticleSpawnScriptInterpolated: return TEXT("ParticleSpawn");
	case ENiagaraScriptUsage::ParticleUpdateScript: return TEXT("ParticleUpdate");
	case ENiagaraScriptUsage::ParticleEventScript: return TEXT("ParticleEvent");
	case ENiagaraScriptUsage::ParticleSimulationStageScript: return TEXT("SimulationStage");
	default: return StaticEnum<ENiagaraScriptUsage>()->GetNameStringByValue((int64)Usage);
	}
}

static bool ParseStage(const FString& In, ENiagaraScriptUsage& Out)
{
	FString S = In.Replace(TEXT(" "), TEXT("")).Replace(TEXT("_"), TEXT(""));
	S.RemoveFromEnd(TEXT("Script"), ESearchCase::IgnoreCase);
	static const TPair<const TCHAR*, ENiagaraScriptUsage> Map[] = {
		{TEXT("SystemSpawn"), ENiagaraScriptUsage::SystemSpawnScript},
		{TEXT("SystemUpdate"), ENiagaraScriptUsage::SystemUpdateScript},
		{TEXT("EmitterSpawn"), ENiagaraScriptUsage::EmitterSpawnScript},
		{TEXT("EmitterUpdate"), ENiagaraScriptUsage::EmitterUpdateScript},
		{TEXT("ParticleSpawn"), ENiagaraScriptUsage::ParticleSpawnScript},
		{TEXT("ParticleUpdate"), ENiagaraScriptUsage::ParticleUpdateScript},
	};
	for (const auto& Pair : Map)
	{
		if (S.Equals(Pair.Key, ESearchCase::IgnoreCase))
		{
			Out = Pair.Value;
			return true;
		}
	}
	return false;
}

static bool IsSystemUsage(ENiagaraScriptUsage U)
{
	return U == ENiagaraScriptUsage::SystemSpawnScript || U == ENiagaraScriptUsage::SystemUpdateScript;
}

static bool IsSystemTarget(const FString& EmitterName)
{
	return EmitterName.IsEmpty() || EmitterName.Equals(TEXT("System"), ESearchCase::IgnoreCase);
}

// ---------------------------------------------------------------------------------------------------------------------
// Editing session: a headless system view model, the same machinery the Niagara editor UI uses.
// ---------------------------------------------------------------------------------------------------------------------

struct FSession
{
	UNiagaraSystem* System = nullptr;
	TSharedPtr<FNiagaraSystemViewModel> VM;
	bool bReopenEditor = false;
	bool bModified = false;

	explicit FSession(UNiagaraSystem* InSystem) : System(InSystem)
	{
		// An open Niagara editor keeps its own view model; close it while we edit and reopen afterwards.
		if (GEditor)
		{
			if (UAssetEditorSubsystem* AES = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
			{
				if (AES->FindEditorsForAsset(System).Num() > 0)
				{
					AES->CloseAllEditorsForAsset(System);
					bReopenEditor = true;
				}
			}
		}

		FNiagaraSystemViewModelOptions Options;
		Options.bCanModifyEmittersFromTimeline = true;
		Options.bCanSimulate = false;
		Options.bCanAutoCompile = false;
		Options.bIsForDataProcessingOnly = true;
		Options.EditMode = ENiagaraSystemViewModelEditMode::SystemAsset;
		// The message manager asserts on an unset key.
		Options.MessageLogGuid = System->GetAssetGuid().IsValid() ? System->GetAssetGuid() : FGuid::NewGuid();
		VM = MakeShared<FNiagaraSystemViewModel>();
		VM->Initialize(*System, Options);
	}

	~FSession()
	{
		VM.Reset();
		if (bModified && System)
		{
			System->MarkPackageDirty();
			System->RequestCompile(false);
		}
		if (bReopenEditor && GEditor)
		{
			if (UAssetEditorSubsystem* AES = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
			{
				AES->OpenEditorForAsset(System);
			}
		}
	}

	TSharedPtr<FNiagaraEmitterHandleViewModel> FindEmitter(const FString& Name, FCtx& C) const
	{
		FString Names;
		for (const TSharedRef<FNiagaraEmitterHandleViewModel>& Handle : VM->GetEmitterHandleViewModels())
		{
			if (Handle->GetName().ToString().Equals(Name, ESearchCase::IgnoreCase))
			{
				return Handle;
			}
			Names += Handle->GetName().ToString() + TEXT(" ");
		}
		C.Fail(FString::Printf(TEXT("Emitter '%s' not found. Emitters: %s"), *Name, *Names));
		return nullptr;
	}

	/** Stack root for "System" (empty name) or for an emitter. */
	UNiagaraStackEntry* GetStackRoot(const FString& EmitterName, FCtx& C) const
	{
		UNiagaraStackViewModel* StackVM = nullptr;
		if (IsSystemTarget(EmitterName))
		{
			StackVM = VM->GetSystemStackViewModel();
		}
		else if (TSharedPtr<FNiagaraEmitterHandleViewModel> Handle = FindEmitter(EmitterName, C))
		{
			StackVM = Handle->GetEmitterStackViewModel();
		}
		if (!StackVM || !StackVM->GetRootEntry())
		{
			if (C.Err.IsEmpty()) C.Fail(TEXT("Could not build the stack view model."));
			return nullptr;
		}
		return StackVM->GetRootEntry();
	}
};

struct FModuleRef
{
	UNiagaraStackModuleItem* Item = nullptr;
	ENiagaraScriptUsage Usage = ENiagaraScriptUsage::Function;
	FGuid UsageId;
	int32 Index = 0;
};

static void CollectModules(UNiagaraStackEntry* Root, bool bSystemTarget, TArray<FModuleRef>& Out)
{
	TArray<UNiagaraStackScriptItemGroup*> Groups;
	Root->GetUnfilteredChildrenOfType(Groups, true);
	TSet<UNiagaraStackModuleItem*> Seen;
	for (UNiagaraStackScriptItemGroup* Group : Groups)
	{
		if (IsSystemUsage(Group->GetScriptUsage()) != bSystemTarget)
		{
			continue;
		}
		TArray<UNiagaraStackModuleItem*> Modules;
		Group->GetUnfilteredChildrenOfType(Modules, true);
		int32 Index = 0;
		for (UNiagaraStackModuleItem* Module : Modules)
		{
			if (Seen.Contains(Module)) continue;
			Seen.Add(Module);
			Out.Add({Module, Group->GetScriptUsage(), Group->GetScriptUsageId(), Index++});
		}
	}
}

static FString ModuleName(UNiagaraStackModuleItem* Item)
{
	return Item->GetModuleNode().GetFunctionName();
}

static bool FindModule(FSession& S, FCtx& C, FModuleRef& Out)
{
	FString EmitterName = C.Str(TEXT("emitter"));
	FString Wanted;
	if (!C.Require(TEXT("module"), Wanted)) return false;

	UNiagaraStackEntry* Root = S.GetStackRoot(EmitterName, C);
	if (!Root) return false;

	ENiagaraScriptUsage StageFilter = ENiagaraScriptUsage::Function;
	const bool bHasStage = C.Has(TEXT("stage")) && ParseStage(C.Str(TEXT("stage")), StageFilter);

	TArray<FModuleRef> Modules;
	CollectModules(Root, IsSystemTarget(EmitterName), Modules);

	TArray<FModuleRef> Matches;
	FString Available;
	for (const FModuleRef& M : Modules)
	{
		const bool bStageOk = !bHasStage || StageName(M.Usage) == StageName(StageFilter);
		const FString Name = ModuleName(M.Item);
		const FString Display = M.Item->GetDisplayName().ToString();
		Available += FString::Printf(TEXT("%s:%s "), *StageName(M.Usage), *Name);
		if (bStageOk && (Name.Equals(Wanted, ESearchCase::IgnoreCase) || Display.Equals(Wanted, ESearchCase::IgnoreCase)))
		{
			Matches.Add(M);
		}
	}
	if (Matches.Num() == 0)
	{
		return C.Fail(FString::Printf(TEXT("Module '%s' not found. Available: %s"), *Wanted, *Available));
	}
	if (Matches.Num() > 1)
	{
		return C.Fail(FString::Printf(TEXT("Module '%s' is ambiguous; pass 'stage'. Available: %s"), *Wanted, *Available));
	}
	Out = Matches[0];
	return true;
}

static FString ValueModeName(UNiagaraStackFunctionInput::EValueMode Mode)
{
	using EM = UNiagaraStackFunctionInput::EValueMode;
	switch (Mode)
	{
	case EM::Local: return TEXT("local");
	case EM::Linked: return TEXT("linked");
	case EM::LinkedShared: return TEXT("linked_shared");
	case EM::Dynamic: return TEXT("dynamic_input");
	case EM::Data: return TEXT("data_interface");
	case EM::ObjectAsset: return TEXT("object_asset");
	case EM::Expression: return TEXT("expression");
	case EM::DefaultFunction: return TEXT("default_function");
	case EM::InvalidOverride: return TEXT("invalid_override");
	case EM::UnsupportedDefault: return TEXT("unsupported_default");
	default: return TEXT("none");
	}
}

/** Walks the stack under Entry; a nested input (inside a dynamic input) gets path "Parent/Child". */
static void CollectInputs(UNiagaraStackEntry* Entry, const FString& Prefix, TArray<TPair<FString, UNiagaraStackFunctionInput*>>& Out, int32 Depth = 0)
{
	if (Depth > 12) return;
	TArray<UNiagaraStackEntry*> Children;
	Entry->GetUnfilteredChildren(Children);
	for (UNiagaraStackEntry* Child : Children)
	{
		if (UNiagaraStackFunctionInput* Input = Cast<UNiagaraStackFunctionInput>(Child))
		{
			const FString Path = Prefix + Input->GetInputParameterHandle().GetName().ToString();
			Out.Add({Path, Input});
			CollectInputs(Input, Path + TEXT("/"), Out, Depth + 1);
		}
		else if (!Cast<UNiagaraStackModuleItem>(Child))
		{
			CollectInputs(Child, Prefix, Out, Depth + 1);
		}
	}
}

static TSharedRef<FJsonObject> DescribeInput(const FString& Path, UNiagaraStackFunctionInput* Input)
{
	TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
	J->SetStringField(TEXT("name"), Path);
	J->SetStringField(TEXT("display_name"), Input->GetDisplayName().ToString());
	const FNiagaraTypeDefinition& Type = Input->GetInputType();
	J->SetStringField(TEXT("type"), TypeName(Type));
	const UNiagaraStackFunctionInput::EValueMode Mode = Input->GetValueMode();
	J->SetStringField(TEXT("mode"), ValueModeName(Mode));

	using EM = UNiagaraStackFunctionInput::EValueMode;
	switch (Mode)
	{
	case EM::Local:
		if (TSharedPtr<const FStructOnScope> Local = Input->GetLocalValueStruct())
		{
			J->SetField(TEXT("value"), StructToJson(Cast<UScriptStruct>(Local->GetStruct()), Local->GetStructMemory(), Type.GetEnum()));
		}
		break;
	case EM::Linked:
	case EM::LinkedShared:
		J->SetStringField(TEXT("value"), Input->GetLinkedParameterValue().GetName().ToString());
		break;
	case EM::Dynamic:
		if (UNiagaraNodeFunctionCall* Node = Input->GetDynamicInputNode())
		{
			J->SetStringField(TEXT("value"), Node->GetFunctionName());
			if (Node->FunctionScript)
			{
				J->SetStringField(TEXT("dynamic_input_script"), Node->FunctionScript->GetPathName());
			}
		}
		break;
	case EM::Data:
		if (UNiagaraDataInterface* DI = Input->GetDataValueObject())
		{
			J->SetStringField(TEXT("value"), DI->GetClass()->GetName());
			J->SetObjectField(TEXT("properties"), DumpProperties(DI->GetClass(), DI, DI));
		}
		break;
	case EM::ObjectAsset:
		if (UObject* Obj = Input->GetObjectAssetValue())
		{
			J->SetStringField(TEXT("value"), Obj->GetPathName());
		}
		break;
	case EM::Expression:
		J->SetStringField(TEXT("value"), Input->GetCustomExpressionText().ToString());
		break;
	default:
		break;
	}
	return J;
}

static TSharedRef<FJsonObject> DescribeModule(const FModuleRef& M, bool bIncludeInputs)
{
	TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
	J->SetNumberField(TEXT("index"), M.Index);
	J->SetStringField(TEXT("name"), ModuleName(M.Item));
	J->SetStringField(TEXT("display_name"), M.Item->GetDisplayName().ToString());
	J->SetBoolField(TEXT("enabled"), M.Item->GetIsEnabled());
	UNiagaraNodeFunctionCall& Node = M.Item->GetModuleNode();
	if (Node.FunctionScript)
	{
		J->SetStringField(TEXT("script"), Node.FunctionScript->GetPathName());
	}
	if (bIncludeInputs)
	{
		TArray<TPair<FString, UNiagaraStackFunctionInput*>> Inputs;
		CollectInputs(M.Item, FString(), Inputs);
		FJsonArray Arr;
		for (const auto& Pair : Inputs)
		{
			Arr.Add(MakeShared<FJsonValueObject>(DescribeInput(Pair.Key, Pair.Value)));
		}
		J->SetArrayField(TEXT("inputs"), Arr);
	}
	return J;
}

static FJsonArray DescribeStages(UNiagaraStackEntry* Root, bool bSystemTarget, bool bIncludeInputs)
{
	TArray<FModuleRef> Modules;
	CollectModules(Root, bSystemTarget, Modules);
	TMap<FString, FJsonArray> ByStage;
	TArray<FString> Order;
	for (const FModuleRef& M : Modules)
	{
		const FString Stage = StageName(M.Usage);
		if (!ByStage.Contains(Stage)) Order.Add(Stage);
		ByStage.FindOrAdd(Stage).Add(MakeShared<FJsonValueObject>(DescribeModule(M, bIncludeInputs)));
	}
	FJsonArray Stages;
	for (const FString& Stage : Order)
	{
		TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("stage"), Stage);
		J->SetArrayField(TEXT("modules"), ByStage[Stage]);
		Stages.Add(MakeShared<FJsonValueObject>(J));
	}
	return Stages;
}

static FNiagaraEmitterHandle* FindHandle(UNiagaraSystem* System, const FString& Name, FCtx& C)
{
	FString Names;
	for (FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		if (Handle.GetName().ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			return &Handle;
		}
		Names += Handle.GetName().ToString() + TEXT(" ");
	}
	C.Fail(FString::Printf(TEXT("Emitter '%s' not found. Emitters: %s"), *Name, *Names));
	return nullptr;
}

static FJsonArray DescribeUserParameters(UNiagaraSystem* System)
{
	FJsonArray Arr;
	const FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	for (const FNiagaraVariableWithOffset& Var : Store.ReadParameterVariables())
	{
		TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("name"), Var.GetName().ToString());
		const FNiagaraTypeDefinition& Type = Var.GetType();
		J->SetStringField(TEXT("type"), TypeName(Type));
		if (Type.IsDataInterface())
		{
			if (UNiagaraDataInterface* DI = Store.GetDataInterface(Var.Offset))
			{
				J->SetStringField(TEXT("value"), DI->GetClass()->GetName());
			}
		}
		else if (Type.IsUObject())
		{
			if (UObject* Obj = Store.GetUObject(Var.Offset))
			{
				J->SetStringField(TEXT("value"), Obj->GetPathName());
			}
		}
		else if (const uint8* Data = Store.GetParameterData(Var.Offset, Type))
		{
			J->SetField(TEXT("value"), StructToJson(Type.GetScriptStruct(), Data, Type.GetEnum()));
		}
		Arr.Add(MakeShared<FJsonValueObject>(J));
	}
	return Arr;
}

static UNiagaraGraph* GetGraphForTarget(UNiagaraSystem* System, const FString& EmitterName, FCtx& C)
{
	UNiagaraScriptSource* Source = nullptr;
	if (IsSystemTarget(EmitterName))
	{
		Source = Cast<UNiagaraScriptSource>(System->GetSystemSpawnScript()->GetLatestSource());
	}
	else if (FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName, C))
	{
		if (FVersionedNiagaraEmitterData* Data = Handle->GetEmitterData())
		{
			Source = Cast<UNiagaraScriptSource>(Data->GraphSource);
		}
		else
		{
			C.Fail(TEXT("This emitter has no editable graph (stateless/lightweight emitters are not supported)."));
		}
	}
	if (!Source || !Source->NodeGraph)
	{
		if (C.Err.IsEmpty()) C.Fail(TEXT("Could not find the script graph."));
		return nullptr;
	}
	return Source->NodeGraph;
}

// ---------------------------------------------------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------------------------------------------------

static bool Cmd_Ping(FCtx& C)
{
	C.Out->SetStringField(TEXT("engine"), FEngineVersion::Current().ToString());
	C.Out->SetStringField(TEXT("bridge"), TEXT("NiagaraAIBridge 1.0"));
	C.Out->SetBoolField(TEXT("python_available"), IPythonScriptPlugin::Get() && IPythonScriptPlugin::Get()->IsPythonAvailable());
	return true;
}

static bool Cmd_ListAssets(FCtx& C)
{
	const FString Type = C.Str(TEXT("type"), TEXT("system")).ToLower();
	const FString PathFilter = C.Str(TEXT("path"));
	const FString NameFilter = C.Str(TEXT("filter"));
	const int32 Limit = C.Int(TEXT("limit"), 200);

	FTopLevelAssetPath ClassPath;
	FString DefaultPath;
	if (Type == TEXT("system")) ClassPath = UNiagaraSystem::StaticClass()->GetClassPathName();
	else if (Type == TEXT("emitter")) { ClassPath = UNiagaraEmitter::StaticClass()->GetClassPathName(); }
	else if (Type == TEXT("module")) { ClassPath = UNiagaraScript::StaticClass()->GetClassPathName(); DefaultPath = TEXT("/Niagara/Modules"); }
	else if (Type == TEXT("dynamic_input")) { ClassPath = UNiagaraScript::StaticClass()->GetClassPathName(); DefaultPath = TEXT("/Niagara/DynamicInputs"); }
	else if (Type == TEXT("script")) ClassPath = UNiagaraScript::StaticClass()->GetClassPathName();
	else if (Type == TEXT("material")) ClassPath = FTopLevelAssetPath(TEXT("/Script/Engine"), TEXT("Material"));
	else if (Type == TEXT("material_instance")) ClassPath = FTopLevelAssetPath(TEXT("/Script/Engine"), TEXT("MaterialInstanceConstant"));
	else if (Type == TEXT("texture")) ClassPath = FTopLevelAssetPath(TEXT("/Script/Engine"), TEXT("Texture2D"));
	else if (Type == TEXT("static_mesh")) ClassPath = FTopLevelAssetPath(TEXT("/Script/Engine"), TEXT("StaticMesh"));
	else return C.Fail(TEXT("type must be one of: system, emitter, module, dynamic_input, script, material, material_instance, texture, static_mesh"));

	const FString Path = PathFilter.IsEmpty() ? DefaultPath : PathFilter;

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	// The registry may still be discovering assets (startup, plugin content): make sure the searched area is scanned.
	if (!Path.IsEmpty())
	{
		Registry.ScanPathsSynchronous({Path}, /*bForceRescan*/ false);
	}
	else if (Registry.IsLoadingAssets())
	{
		Registry.WaitForCompletion();
	}
	TArray<FAssetData> Assets;
	Registry.GetAssetsByClass(ClassPath, Assets, true);

	FJsonArray Arr;
	int32 Total = 0;
	for (const FAssetData& Asset : Assets)
	{
		const FString PackagePath = Asset.PackageName.ToString();
		if (!Path.IsEmpty() && !PackagePath.StartsWith(Path, ESearchCase::IgnoreCase)) continue;
		if (!NameFilter.IsEmpty() && !Asset.AssetName.ToString().Contains(NameFilter) && !PackagePath.Contains(NameFilter)) continue;
		++Total;
		if (Arr.Num() >= Limit) continue;

		TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
		J->SetStringField(TEXT("path"), PackagePath);
		J->SetStringField(TEXT("name"), Asset.AssetName.ToString());
		FString Tag;
		if (Asset.GetTagValue(FName(TEXT("Usage")), Tag)) J->SetStringField(TEXT("usage"), Tag);
		if (Asset.GetTagValue(FName(TEXT("TemplateSpecification")), Tag)) J->SetStringField(TEXT("template"), Tag);
		Arr.Add(MakeShared<FJsonValueObject>(J));
	}
	C.Out->SetNumberField(TEXT("total_matches"), Total);
	C.Out->SetArrayField(TEXT("assets"), Arr);
	return true;
}

static bool AddEmitterToSession(FSession& S, const FString& EmitterPath, const FString& NewName, FCtx& C, FString& OutName)
{
	UNiagaraEmitter* Emitter = LoadAsset<UNiagaraEmitter>(EmitterPath, C);
	if (!Emitter) return false;
	FGuid Version = Emitter->GetExposedVersion().VersionGuid;
	TSharedPtr<FNiagaraEmitterHandleViewModel> Handle = S.VM->AddEmitter(*Emitter, Version);
	if (!Handle.IsValid())
	{
		return C.Fail(FString::Printf(TEXT("Could not add emitter '%s'."), *EmitterPath));
	}
	if (!NewName.IsEmpty())
	{
		Handle->SetName(FName(*NewName));
	}
	OutName = Handle->GetName().ToString();
	S.bModified = true;
	return true;
}

static bool Cmd_CreateSystem(FCtx& C)
{
	FString Path;
	if (!C.Require(TEXT("path"), Path)) return false;
	Path = FPackageName::ObjectPathToPackageName(Path);
	if (!FPackageName::IsValidLongPackageName(Path))
	{
		return C.Fail(FString::Printf(TEXT("'%s' is not a valid package path (expected e.g. /Game/FX/NS_Fire)."), *Path));
	}
	if (FPackageName::DoesPackageExist(Path) || FindObject<UObject>(nullptr, *NormalizeObjectPath(Path)))
	{
		return C.Fail(FString::Printf(TEXT("An asset already exists at '%s'."), *Path));
	}

	UClass* FactoryClass = FindScriptClass(TEXT("NiagaraEditor"), TEXT("NiagaraSystemFactoryNew"));
	if (!FactoryClass) return C.Fail(TEXT("NiagaraSystemFactoryNew not found (is the Niagara plugin enabled?)."));
	UFactory* Factory = NewObject<UFactory>(GetTransientPackage(), FactoryClass);

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	UNiagaraSystem* System = Cast<UNiagaraSystem>(AssetTools.CreateAsset(
		FPackageName::GetShortName(Path), FPackageName::GetLongPackagePath(Path), UNiagaraSystem::StaticClass(), Factory));
	if (!System) return C.Fail(TEXT("Asset creation failed."));

	FJsonArray Added;
	const FJsonArray* Emitters;
	if (C.P.TryGetArrayField(TEXT("emitters"), Emitters) && Emitters->Num() > 0)
	{
		FSession S(System);
		for (const TSharedPtr<FJsonValue>& Value : *Emitters)
		{
			FString Template, Name;
			const TSharedPtr<FJsonObject>* Obj;
			if (Value->TryGetObject(Obj))
			{
				(*Obj)->TryGetStringField(TEXT("template"), Template);
				(*Obj)->TryGetStringField(TEXT("name"), Name);
			}
			else
			{
				Value->TryGetString(Template);
			}
			FString FinalName;
			if (!AddEmitterToSession(S, Template, Name, C, FinalName)) return false;
			Added.Add(MakeShared<FJsonValueString>(FinalName));
		}
	}
	System->MarkPackageDirty();
	System->RequestCompile(false);
	C.Out->SetStringField(TEXT("system"), System->GetPathName());
	C.Out->SetArrayField(TEXT("emitters"), Added);
	return true;
}

static bool Cmd_DuplicateAsset(FCtx& C)
{
	FString Source, Destination;
	if (!C.Require(TEXT("source"), Source) || !C.Require(TEXT("destination"), Destination)) return false;
	UObject* Src = LoadObject<UObject>(nullptr, *NormalizeObjectPath(Source));
	if (!Src) return C.Fail(FString::Printf(TEXT("Could not load '%s'."), *Source));
	Destination = FPackageName::ObjectPathToPackageName(Destination);
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
	UObject* New = AssetTools.DuplicateAsset(FPackageName::GetShortName(Destination), FPackageName::GetLongPackagePath(Destination), Src);
	if (!New) return C.Fail(TEXT("Duplicate failed (does the destination already exist?)."));
	C.Out->SetStringField(TEXT("asset"), New->GetPathName());
	return true;
}

static bool Cmd_DescribeSystem(FCtx& C)
{
	FString Path;
	if (!C.Require(TEXT("system"), Path)) return false;
	UNiagaraSystem* System = LoadAsset<UNiagaraSystem>(Path, C);
	if (!System) return false;
	const bool bInputs = C.Bool(TEXT("include_inputs"), true);
	const FString OnlyEmitter = C.Str(TEXT("emitter"));

	FSession S(System);
	C.Out->SetStringField(TEXT("system"), System->GetPathName());
	C.Out->SetArrayField(TEXT("user_parameters"), DescribeUserParameters(System));

	if (OnlyEmitter.IsEmpty() || IsSystemTarget(OnlyEmitter))
	{
		if (UNiagaraStackEntry* Root = S.GetStackRoot(FString(), C))
		{
			C.Out->SetArrayField(TEXT("system_stages"), DescribeStages(Root, true, bInputs));
		}
	}

	FJsonArray EmittersJson;
	for (const TSharedRef<FNiagaraEmitterHandleViewModel>& HandleVM : S.VM->GetEmitterHandleViewModels())
	{
		const FString Name = HandleVM->GetName().ToString();
		if (!OnlyEmitter.IsEmpty() && !Name.Equals(OnlyEmitter, ESearchCase::IgnoreCase)) continue;

		TSharedRef<FJsonObject> E = MakeShared<FJsonObject>();
		E->SetStringField(TEXT("name"), Name);
		E->SetBoolField(TEXT("enabled"), HandleVM->GetIsEnabled());
		FNiagaraEmitterHandle* Handle = HandleVM->GetEmitterHandle();
		FVersionedNiagaraEmitterData* Data = Handle ? Handle->GetEmitterData() : nullptr;
		if (Data)
		{
			E->SetStringField(TEXT("sim_target"), StaticEnum<ENiagaraSimTarget>()->GetNameStringByValue((int64)Data->SimTarget));
			E->SetBoolField(TEXT("local_space"), Data->bLocalSpace);

			FJsonArray Renderers;
			int32 Index = 0;
			for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
			{
				TSharedRef<FJsonObject> R = MakeShared<FJsonObject>();
				R->SetNumberField(TEXT("index"), Index++);
				R->SetStringField(TEXT("class"), Renderer ? Renderer->GetClass()->GetName() : TEXT("null"));
				if (Renderer)
				{
					R->SetBoolField(TEXT("enabled"), Renderer->GetIsEnabled());
					for (const TCHAR* PropName : {TEXT("Material"), TEXT("Alignment"), TEXT("FacingMode"), TEXT("SubImageSize")})
					{
						if (FProperty* Prop = FindFProperty<FProperty>(Renderer->GetClass(), PropName))
						{
							FString Text;
							Prop->ExportTextItem_Direct(Text, Prop->ContainerPtrToValuePtr<void>(Renderer), nullptr, Renderer, PPF_None);
							R->SetStringField(PropName, Truncate(Text, 200));
						}
					}
				}
				Renderers.Add(MakeShared<FJsonValueObject>(R));
			}
			E->SetArrayField(TEXT("renderers"), Renderers);
		}
		else
		{
			E->SetStringField(TEXT("note"), TEXT("Stateless/lightweight emitter: stack editing not supported by this bridge."));
		}

		if (UNiagaraStackViewModel* StackVM = HandleVM->GetEmitterStackViewModel())
		{
			if (UNiagaraStackEntry* Root = StackVM->GetRootEntry())
			{
				E->SetArrayField(TEXT("stages"), DescribeStages(Root, false, bInputs));
			}
		}
		EmittersJson.Add(MakeShared<FJsonValueObject>(E));
	}
	C.Out->SetArrayField(TEXT("emitters"), EmittersJson);
	return true;
}

static UNiagaraSystem* RequireSystem(FCtx& C)
{
	FString Path;
	if (!C.Require(TEXT("system"), Path)) return nullptr;
	return LoadAsset<UNiagaraSystem>(Path, C);
}

static bool Cmd_AddEmitter(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString EmitterPath;
	if (!System || !C.Require(TEXT("emitter_asset"), EmitterPath)) return false;
	FSession S(System);
	FString FinalName;
	if (!AddEmitterToSession(S, EmitterPath, C.Str(TEXT("name")), C, FinalName)) return false;
	C.Out->SetStringField(TEXT("emitter"), FinalName);
	return true;
}

static bool Cmd_RemoveEmitter(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Name;
	if (!System || !C.Require(TEXT("emitter"), Name)) return false;
	FSession S(System);
	TSharedPtr<FNiagaraEmitterHandleViewModel> Handle = S.FindEmitter(Name, C);
	if (!Handle) return false;
	TSet<FGuid> Ids;
	Ids.Add(Handle->GetId());
	S.VM->DeleteEmitters(Ids);
	S.bModified = true;
	return true;
}

static bool Cmd_RenameEmitter(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Name, NewName;
	if (!System || !C.Require(TEXT("emitter"), Name) || !C.Require(TEXT("new_name"), NewName)) return false;
	FSession S(System);
	TSharedPtr<FNiagaraEmitterHandleViewModel> Handle = S.FindEmitter(Name, C);
	if (!Handle) return false;
	Handle->SetName(FName(*NewName));
	S.bModified = true;
	C.Out->SetStringField(TEXT("emitter"), Handle->GetName().ToString());
	return true;
}

static bool Cmd_SetEmitterEnabled(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Name;
	if (!System || !C.Require(TEXT("emitter"), Name)) return false;
	FSession S(System);
	TSharedPtr<FNiagaraEmitterHandleViewModel> Handle = S.FindEmitter(Name, C);
	if (!Handle) return false;
	Handle->SetIsEnabled(C.Bool(TEXT("enabled"), true), false);
	S.bModified = true;
	return true;
}

static bool Cmd_AddModule(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString ScriptPath, StageText;
	if (!System || !C.Require(TEXT("module_script"), ScriptPath) || !C.Require(TEXT("stage"), StageText)) return false;
	ENiagaraScriptUsage Usage;
	if (!ParseStage(StageText, Usage))
	{
		return C.Fail(TEXT("stage must be one of SystemSpawn, SystemUpdate, EmitterSpawn, EmitterUpdate, ParticleSpawn, ParticleUpdate."));
	}
	const FString EmitterName = C.Str(TEXT("emitter"));
	if (IsSystemUsage(Usage) != IsSystemTarget(EmitterName))
	{
		return C.Fail(TEXT("System stages need emitter empty/'System'; emitter and particle stages need an emitter name."));
	}
	UNiagaraScript* Script = LoadAsset<UNiagaraScript>(ScriptPath, C);
	if (!Script) return false;

	FSession S(System);
	UNiagaraGraph* Graph = GetGraphForTarget(System, EmitterName, C);
	if (!Graph) return false;
	UNiagaraNodeOutput* Output = Graph->FindEquivalentOutputNode(Usage, FGuid());
	if (!Output) return C.Fail(TEXT("Stage output node not found in graph."));

	const int32 Index = C.Int(TEXT("index"), INDEX_NONE);
	UNiagaraNodeFunctionCall* Node = FNiagaraStackGraphUtilities::AddScriptModuleToStack(Script, *Output, Index, C.Str(TEXT("name")));
	if (!Node) return C.Fail(TEXT("AddScriptModuleToStack failed (is this script a module, and valid for that stage?)."));
	S.bModified = true;
	C.Out->SetStringField(TEXT("module"), Node->GetFunctionName());
	C.Out->SetStringField(TEXT("stage"), StageName(Usage));
	return true;
}

static bool Cmd_RemoveModule(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	FSession S(System);
	FModuleRef M;
	if (!FindModule(S, C, M)) return false;
	FText Why;
	if (!M.Item->TestCanDeleteWithMessage(Why))
	{
		return C.Fail(FString::Printf(TEXT("Cannot delete: %s"), *Why.ToString()));
	}
	M.Item->Delete();
	S.bModified = true;
	return true;
}

static bool Cmd_SetModuleEnabled(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	FSession S(System);
	FModuleRef M;
	if (!FindModule(S, C, M)) return false;
	M.Item->SetIsEnabled(C.Bool(TEXT("enabled"), true));
	S.bModified = true;
	return true;
}

static bool Cmd_SetModuleInput(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString InputName;
	if (!System || !C.Require(TEXT("input"), InputName)) return false;
	FSession S(System);
	FModuleRef M;
	if (!FindModule(S, C, M)) return false;

	TArray<TPair<FString, UNiagaraStackFunctionInput*>> Inputs;
	CollectInputs(M.Item, FString(), Inputs);
	UNiagaraStackFunctionInput* Input = nullptr;
	FString Available;
	for (const auto& Pair : Inputs)
	{
		Available += Pair.Key + TEXT(", ");
		if (Pair.Key.Equals(InputName, ESearchCase::IgnoreCase) || Pair.Value->GetDisplayName().ToString().Equals(InputName, ESearchCase::IgnoreCase))
		{
			Input = Pair.Value;
			break;
		}
	}
	if (!Input)
	{
		return C.Fail(FString::Printf(TEXT("Input '%s' not found on module '%s'. Inputs: %s"), *InputName, *ModuleName(M.Item), *Available));
	}

	const FNiagaraTypeDefinition& Type = Input->GetInputType();
	FString Text;

	if (C.Bool(TEXT("reset"), false))
	{
		Input->Reset();
	}
	else if (C.P.TryGetStringField(TEXT("link"), Text))
	{
		Input->SetLinkedParameterValue(FNiagaraVariableBase(Type, FName(*Text)));
	}
	else if (C.P.TryGetStringField(TEXT("dynamic_input"), Text))
	{
		UNiagaraScript* DynamicInput = LoadAsset<UNiagaraScript>(Text, C);
		if (!DynamicInput) return false;
		Input->SetDynamicInput(DynamicInput);
	}
	else if (C.P.TryGetStringField(TEXT("expression"), Text))
	{
		Input->SetCustomExpression(Text);
	}
	else if (C.P.TryGetStringField(TEXT("asset"), Text))
	{
		UObject* Asset = LoadObject<UObject>(nullptr, *NormalizeObjectPath(Text));
		if (!Asset) return C.Fail(FString::Printf(TEXT("Could not load asset '%s'."), *Text));
		Input->SetObjectAssetValue(Asset);
	}
	else if (C.Has(TEXT("di_properties")))
	{
		UNiagaraDataInterface* DI = Input->GetDataValueObject();
		if (!DI) return C.Fail(TEXT("This input is not a data interface value."));
		const TSharedPtr<FJsonObject>* Props;
		if (!C.P.TryGetObjectField(TEXT("di_properties"), Props)) return C.Fail(TEXT("di_properties must be an object {\"Prop\": \"value\"}."));
		DI->Modify();
		for (const auto& Pair : (*Props)->Values)
		{
			FString V;
			if (!Pair.Value->TryGetString(V))
			{
				double D; bool B;
				if (Pair.Value->TryGetNumber(D)) V = FString::SanitizeFloat(D);
				else if (Pair.Value->TryGetBool(B)) V = B ? TEXT("True") : TEXT("False");
			}
			FString Err;
			FProperty* Prop = SetPropertyText(DI->GetClass(), DI, FString(Pair.Key), V, DI, Err);
			if (!Prop) return C.Fail(Err);
			FPropertyChangedEvent Event(Prop);
			DI->PostEditChangeProperty(Event);
		}
	}
	else if (C.Has(TEXT("value")))
	{
		UScriptStruct* Struct = Type.GetScriptStruct();
		if (!Struct) return C.Fail(FString::Printf(TEXT("Input type %s cannot take a plain value; use link/dynamic_input/asset/di_properties."), *TypeName(Type)));
		TSharedRef<FStructOnScope> NewValue = MakeShared<FStructOnScope>(Struct);
		if (TSharedPtr<const FStructOnScope> Current = Input->GetLocalValueStruct())
		{
			if (Current->GetStruct() == Struct)
			{
				Struct->CopyScriptStruct(NewValue->GetStructMemory(), Current->GetStructMemory());
			}
		}
		FString Err;
		if (!JsonToStruct(Struct, NewValue->GetStructMemory(), Type.GetEnum(), C.P.TryGetField(TEXT("value")), Err)) return C.Fail(Err);
		Input->SetLocalValue(NewValue);
	}
	else
	{
		return C.Fail(TEXT("Give one of: value, link, dynamic_input, expression, asset, di_properties, reset."));
	}

	S.bModified = true;
	C.Out->SetObjectField(TEXT("input"), DescribeInput(InputName, Input));
	return true;
}

static bool Cmd_SetUserParameter(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Name, TypeText;
	if (!System || !C.Require(TEXT("name"), Name)) return false;
	if (!Name.StartsWith(TEXT("User."))) Name = TEXT("User.") + Name;

	FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	FNiagaraTypeDefinition Type;
	bool bExists = false;
	for (const FNiagaraVariableWithOffset& Var : Store.ReadParameterVariables())
	{
		if (Var.GetName().ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			Type = Var.GetType();
			Name = Var.GetName().ToString();
			bExists = true;
			break;
		}
	}
	if (!bExists)
	{
		if (!C.Require(TEXT("type"), TypeText)) return false;
		if (!ParseUserType(TypeText, Type)) return C.Fail(TEXT("type must be float, int, bool, vec2, vec3, vec4, color, position or quat."));
	}
	if (!Type.GetScriptStruct()) return C.Fail(TEXT("Only value-type user parameters can be set by this command."));

	System->Modify();
	FNiagaraVariable Var(Type, FName(*Name));
	if (!bExists)
	{
		Store.AddParameter(Var, true, true);
	}
	if (C.Has(TEXT("value")))
	{
		FStructOnScope Value(Type.GetScriptStruct());
		if (const uint8* Current = Store.GetParameterData(Var))
		{
			Type.GetScriptStruct()->CopyScriptStruct(Value.GetStructMemory(), Current);
		}
		FString Err;
		if (!JsonToStruct(Type.GetScriptStruct(), Value.GetStructMemory(), Type.GetEnum(), C.P.TryGetField(TEXT("value")), Err)) return C.Fail(Err);
		Store.SetParameterData(Value.GetStructMemory(), Var, true);
	}
	System->MarkPackageDirty();
	System->RequestCompile(false);
	C.Out->SetArrayField(TEXT("user_parameters"), DescribeUserParameters(System));
	return true;
}

static bool Cmd_RemoveUserParameter(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Name;
	if (!System || !C.Require(TEXT("name"), Name)) return false;
	if (!Name.StartsWith(TEXT("User."))) Name = TEXT("User.") + Name;
	FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	for (const FNiagaraVariableWithOffset& Var : Store.ReadParameterVariables())
	{
		if (Var.GetName().ToString().Equals(Name, ESearchCase::IgnoreCase))
		{
			System->Modify();
			const FNiagaraVariableBase ToRemove(Var);
			Store.RemoveParameter(ToRemove);
			System->MarkPackageDirty();
			System->RequestCompile(false);
			return true;
		}
	}
	return C.Fail(FString::Printf(TEXT("User parameter '%s' not found."), *Name));
}

static bool Cmd_AddRenderer(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString EmitterName, TypeText;
	if (!System || !C.Require(TEXT("emitter"), EmitterName) || !C.Require(TEXT("type"), TypeText)) return false;
	static const TMap<FString, FString> Short = {
		{TEXT("sprite"), TEXT("NiagaraSpriteRendererProperties")},
		{TEXT("mesh"), TEXT("NiagaraMeshRendererProperties")},
		{TEXT("ribbon"), TEXT("NiagaraRibbonRendererProperties")},
		{TEXT("light"), TEXT("NiagaraLightRendererProperties")},
		{TEXT("component"), TEXT("NiagaraComponentRendererProperties")},
		{TEXT("decal"), TEXT("NiagaraDecalRendererProperties")},
		{TEXT("volume"), TEXT("NiagaraVolumeRendererProperties")},
	};
	const FString* Mapped = Short.Find(TypeText.ToLower());
	UClass* Class = FindScriptClass(TEXT("Niagara"), Mapped ? *Mapped : TypeText);
	if (!Class || !Class->IsChildOf(UNiagaraRendererProperties::StaticClass()))
	{
		return C.Fail(TEXT("type must be sprite, mesh, ribbon, light, component, decal, volume or a renderer class name."));
	}
	FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName, C);
	if (!Handle) return false;
	FVersionedNiagaraEmitter Instance = Handle->GetInstance();
	if (!Instance.Emitter || !Handle->GetEmitterData()) return C.Fail(TEXT("Emitter has no editable data."));

	Instance.Emitter->Modify();
	UNiagaraRendererProperties* Renderer = NewObject<UNiagaraRendererProperties>(Instance.Emitter, Class, NAME_None, RF_Transactional);
	Instance.Emitter->AddRenderer(Renderer, Instance.Version);
	System->MarkPackageDirty();
	System->RequestCompile(false);
	C.Out->SetNumberField(TEXT("index"), Handle->GetEmitterData()->GetRenderers().Num() - 1);
	return true;
}

static bool Cmd_RemoveRenderer(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString EmitterName;
	if (!System || !C.Require(TEXT("emitter"), EmitterName)) return false;
	FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName, C);
	if (!Handle) return false;
	FVersionedNiagaraEmitter Instance = Handle->GetInstance();
	FVersionedNiagaraEmitterData* Data = Handle->GetEmitterData();
	const int32 Index = C.Int(TEXT("renderer_index"), -1);
	if (!Data || !Data->GetRenderers().IsValidIndex(Index)) return C.Fail(TEXT("Invalid renderer_index."));
	Instance.Emitter->Modify();
	Instance.Emitter->RemoveRenderer(Data->GetRenderers()[Index], Instance.Version);
	System->MarkPackageDirty();
	System->RequestCompile(false);
	return true;
}

/** Resolves the object/struct targeted by {emitter?, renderer_index?} for get/set_properties. */
struct FPropTarget
{
	const UStruct* Struct = nullptr;
	void* Container = nullptr;
	UObject* Owner = nullptr;
	UNiagaraEmitter* Emitter = nullptr; // set when editing emitter data
	FGuid Version;
};

static bool ResolvePropTarget(UNiagaraSystem* System, FCtx& C, FPropTarget& T)
{
	const FString EmitterName = C.Str(TEXT("emitter"));
	if (IsSystemTarget(EmitterName))
	{
		T.Struct = System->GetClass();
		T.Container = System;
		T.Owner = System;
		return true;
	}
	FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName, C);
	if (!Handle) return false;
	FVersionedNiagaraEmitterData* Data = Handle->GetEmitterData();
	FVersionedNiagaraEmitter Instance = Handle->GetInstance();
	if (!Data || !Instance.Emitter) return C.Fail(TEXT("Emitter has no editable data."));
	if (C.Has(TEXT("renderer_index")))
	{
		const int32 Index = C.Int(TEXT("renderer_index"), -1);
		if (!Data->GetRenderers().IsValidIndex(Index)) return C.Fail(TEXT("Invalid renderer_index."));
		UNiagaraRendererProperties* Renderer = Data->GetRenderers()[Index];
		T.Struct = Renderer->GetClass();
		T.Container = Renderer;
		T.Owner = Renderer;
		return true;
	}
	T.Struct = EmitterDataStruct();
	if (!T.Struct) return C.Fail(TEXT("VersionedNiagaraEmitterData struct not found."));
	T.Container = Data;
	T.Owner = Instance.Emitter;
	T.Emitter = Instance.Emitter;
	T.Version = Instance.Version;
	return true;
}

static bool Cmd_GetProperties(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	FPropTarget T;
	if (!ResolvePropTarget(System, C, T)) return false;
	C.Out->SetStringField(TEXT("target"), T.Struct->GetName());
	C.Out->SetObjectField(TEXT("properties"), DumpProperties(T.Struct, T.Container, T.Owner));
	return true;
}

static bool Cmd_SetProperty(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	FString Property;
	if (!System || !C.Require(TEXT("property"), Property)) return false;
	FString Value;
	if (!C.P.TryGetStringField(TEXT("value"), Value))
	{
		double D; bool B;
		if (C.P.TryGetNumberField(TEXT("value"), D)) Value = FString::SanitizeFloat(D);
		else if (C.P.TryGetBoolField(TEXT("value"), B)) Value = B ? TEXT("True") : TEXT("False");
		else return C.Fail(TEXT("value is required (UE text format, e.g. \"GPUComputeSim\", \"True\", \"(X=1,Y=2,Z=3)\", \"/Game/M_Fire.M_Fire\")."));
	}
	FPropTarget T;
	if (!ResolvePropTarget(System, C, T)) return false;

	T.Owner->Modify();
	FString Err;
	FProperty* Prop = SetPropertyText(T.Struct, T.Container, Property, Value, T.Owner, Err);
	if (!Prop) return C.Fail(Err);

	FPropertyChangedEvent Event(Prop, EPropertyChangeType::ValueSet);
	if (T.Emitter)
	{
		T.Emitter->PostEditChangeVersionedProperty(Event, T.Version);
	}
	else
	{
		T.Owner->PostEditChangeProperty(Event);
	}
	System->MarkPackageDirty();
	System->RequestCompile(false);

	FString NewText;
	Prop->ExportTextItem_Direct(NewText, Prop->ContainerPtrToValuePtr<void>(T.Container), nullptr, T.Owner, PPF_None);
	C.Out->SetStringField(Prop->GetName(), Truncate(NewText));
	return true;
}

static void AddScriptStatus(UNiagaraScript* Script, const FString& Label, FJsonArray& Out, int32& NumErrors)
{
	if (!Script) return;
	TSharedRef<FJsonObject> J = MakeShared<FJsonObject>();
	J->SetStringField(TEXT("script"), Label);
	J->SetStringField(TEXT("status"), StaticEnum<ENiagaraScriptCompileStatus>()->GetNameStringByValue((int64)Script->GetLastCompileStatus()));
	FJsonArray Events;
	for (const FNiagaraCompileEvent& Event : Script->GetVMExecutableData().LastCompileEvents)
	{
		if (Event.Severity == FNiagaraCompileEventSeverity::Error || Event.Severity == FNiagaraCompileEventSeverity::Warning)
		{
			const bool bError = Event.Severity == FNiagaraCompileEventSeverity::Error;
			NumErrors += bError ? 1 : 0;
			Events.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("%s: %s"), bError ? TEXT("ERROR") : TEXT("WARNING"), *Event.Message)));
		}
	}
	J->SetArrayField(TEXT("messages"), Events);
	Out.Add(MakeShared<FJsonValueObject>(J));
}

static bool Cmd_Compile(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	System->RequestCompile(C.Bool(TEXT("force"), false));
	System->WaitForCompilationComplete(false, false);

	FJsonArray Scripts;
	int32 NumErrors = 0;
	AddScriptStatus(System->GetSystemSpawnScript(), TEXT("System/Spawn"), Scripts, NumErrors);
	AddScriptStatus(System->GetSystemUpdateScript(), TEXT("System/Update"), Scripts, NumErrors);
	for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
	{
		if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
		{
			TArray<UNiagaraScript*> EmitterScripts;
			Data->GetScripts(EmitterScripts, true, true);
			for (UNiagaraScript* Script : EmitterScripts)
			{
				AddScriptStatus(Script, Handle.GetName().ToString() + TEXT("/") + StageName(Script->GetUsage()), Scripts, NumErrors);
			}
		}
	}
	C.Out->SetNumberField(TEXT("error_count"), NumErrors);
	C.Out->SetArrayField(TEXT("scripts"), Scripts);
	return true;
}

static bool Cmd_Save(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	if (System->HasOutstandingCompilationRequests())
	{
		System->WaitForCompilationComplete(false, false);
	}
	TArray<UPackage*> Packages = {System->GetOutermost()};
	if (!UEditorLoadingAndSavingUtils::SavePackages(Packages, false)) return C.Fail(TEXT("Save failed."));
	C.Out->SetStringField(TEXT("saved"), System->GetOutermost()->GetName());
	return true;
}

static bool Cmd_OpenEditor(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(System);
	return true;
}

static FVector ReadVector(const FJsonObject& P, const TCHAR* Key, const FVector& Default)
{
	const FJsonArray* Arr;
	if (P.TryGetArrayField(Key, Arr) && Arr->Num() >= 3)
	{
		return FVector((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber(), (*Arr)[2]->AsNumber());
	}
	return Default;
}

static bool Cmd_SpawnInLevel(FCtx& C)
{
	UNiagaraSystem* System = RequireSystem(C);
	if (!System) return false;
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World) return C.Fail(TEXT("No editor world."));
	UClass* ActorClass = FindScriptClass(TEXT("Niagara"), TEXT("NiagaraActor"));
	if (!ActorClass) return C.Fail(TEXT("NiagaraActor class not found."));

	const FVector Location = ReadVector(C.P, TEXT("location"), FVector::ZeroVector);
	const FVector Rot = ReadVector(C.P, TEXT("rotation"), FVector::ZeroVector);
	const FRotator Rotation(Rot.X, Rot.Y, Rot.Z); // pitch, yaw, roll

	FActorSpawnParameters Params;
	AActor* Actor = World->SpawnActor(ActorClass, &Location, &Rotation, Params);
	if (!Actor) return C.Fail(TEXT("Spawn failed."));
	if (UNiagaraComponent* Component = Actor->FindComponentByClass<UNiagaraComponent>())
	{
		Component->SetAsset(System);
		Component->Activate(true);
	}
	const FString Label = C.Str(TEXT("label"));
	if (!Label.IsEmpty()) Actor->SetActorLabel(Label);
	C.Out->SetStringField(TEXT("actor"), Actor->GetActorLabel());
	return true;
}

static bool Cmd_ExecutePython(FCtx& C)
{
	FString Code;
	if (!C.Require(TEXT("code"), Code)) return false;
	IPythonScriptPlugin* Python = IPythonScriptPlugin::Get();
	if (!Python || !Python->IsPythonAvailable()) return C.Fail(TEXT("Python is not available in this editor."));

	FPythonCommandEx Command;
	Command.Command = Code;
	Command.ExecutionMode = EPythonCommandExecutionMode::ExecuteFile;
	Command.FileExecutionScope = EPythonFileExecutionScope::Public;
	const bool bOk = Python->ExecPythonCommandEx(Command);

	FString Log;
	for (const FPythonLogOutputEntry& Entry : Command.LogOutput)
	{
		Log += Entry.Output + TEXT("\n");
	}
	C.Out->SetStringField(TEXT("output"), Truncate(Log, 20000));
	if (!bOk)
	{
		return C.Fail(FString::Printf(TEXT("Python error:\n%s\n%s"), *Command.CommandResult, *Truncate(Log, 20000)));
	}
	return true;
}

using FCommandFn = bool (*)(FCtx&);

static const TMap<FString, FCommandFn>& Commands()
{
	static const TMap<FString, FCommandFn> Map = {
		{TEXT("ping"), &Cmd_Ping},
		{TEXT("list_assets"), &Cmd_ListAssets},
		{TEXT("create_system"), &Cmd_CreateSystem},
		{TEXT("duplicate_asset"), &Cmd_DuplicateAsset},
		{TEXT("describe_system"), &Cmd_DescribeSystem},
		{TEXT("add_emitter"), &Cmd_AddEmitter},
		{TEXT("remove_emitter"), &Cmd_RemoveEmitter},
		{TEXT("rename_emitter"), &Cmd_RenameEmitter},
		{TEXT("set_emitter_enabled"), &Cmd_SetEmitterEnabled},
		{TEXT("add_module"), &Cmd_AddModule},
		{TEXT("remove_module"), &Cmd_RemoveModule},
		{TEXT("set_module_enabled"), &Cmd_SetModuleEnabled},
		{TEXT("set_module_input"), &Cmd_SetModuleInput},
		{TEXT("set_user_parameter"), &Cmd_SetUserParameter},
		{TEXT("remove_user_parameter"), &Cmd_RemoveUserParameter},
		{TEXT("add_renderer"), &Cmd_AddRenderer},
		{TEXT("remove_renderer"), &Cmd_RemoveRenderer},
		{TEXT("get_properties"), &Cmd_GetProperties},
		{TEXT("set_property"), &Cmd_SetProperty},
		{TEXT("compile"), &Cmd_Compile},
		{TEXT("save"), &Cmd_Save},
		{TEXT("open_editor"), &Cmd_OpenEditor},
		{TEXT("spawn_in_level"), &Cmd_SpawnInLevel},
		{TEXT("execute_python"), &Cmd_ExecutePython},
	};
	return Map;
}

static TSharedRef<FJsonObject> RunOne(const FString& Command, const TSharedPtr<FJsonObject>& Params)
{
	TSharedRef<FJsonObject> Response = MakeShared<FJsonObject>();
	const FCommandFn* Fn = Commands().Find(Command);
	if (!Fn)
	{
		TArray<FString> Names;
		Commands().GetKeys(Names);
		Names.Add(TEXT("batch"));
		Response->SetBoolField(TEXT("ok"), false);
		Response->SetStringField(TEXT("error"), FString::Printf(TEXT("Unknown command '%s'. Commands: %s"), *Command, *FString::Join(Names, TEXT(", "))));
		return Response;
	}
	const TSharedRef<FJsonObject> EmptyParams = MakeShared<FJsonObject>();
	FCtx Ctx(Params.IsValid() ? *Params : *EmptyParams);
	const bool bOk = (*Fn)(Ctx);
	Response->SetBoolField(TEXT("ok"), bOk);
	if (bOk)
	{
		Response->SetObjectField(TEXT("result"), Ctx.Out);
	}
	else
	{
		Response->SetStringField(TEXT("error"), Ctx.Err.IsEmpty() ? TEXT("Command failed.") : Ctx.Err);
	}
	return Response;
}

TSharedRef<FJsonObject> Execute(const FString& Command, const TSharedPtr<FJsonObject>& Params)
{
	if (Command == TEXT("batch"))
	{
		// {"commands": [{"command": "...", "params": {...}}, ...]} — stops at the first failure.
		TSharedRef<FJsonObject> Response = MakeShared<FJsonObject>();
		FJsonArray Results;
		const FJsonArray* List;
		bool bAllOk = true;
		if (Params.IsValid() && Params->TryGetArrayField(TEXT("commands"), List))
		{
			for (const TSharedPtr<FJsonValue>& Item : *List)
			{
				const TSharedPtr<FJsonObject>* Obj;
				if (!Item->TryGetObject(Obj)) continue;
				FString Sub;
				(*Obj)->TryGetStringField(TEXT("command"), Sub);
				const TSharedPtr<FJsonObject>* SubParams = nullptr;
				(*Obj)->TryGetObjectField(TEXT("params"), SubParams);
				TSharedRef<FJsonObject> R = Sub == TEXT("batch")
					? RunOne(TEXT("<nested batch not allowed>"), nullptr)
					: RunOne(Sub, SubParams ? *SubParams : nullptr);
				Results.Add(MakeShared<FJsonValueObject>(R));
				if (!R->GetBoolField(TEXT("ok"))) { bAllOk = false; break; }
			}
		}
		Response->SetBoolField(TEXT("ok"), bAllOk);
		TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
		Result->SetArrayField(TEXT("results"), Results);
		Response->SetObjectField(TEXT("result"), Result);
		if (!bAllOk) Response->SetStringField(TEXT("error"), TEXT("A command in the batch failed; see results."));
		return Response;
	}
	return RunOne(Command, Params);
}

FString ExecuteJsonString(const FString& RequestJson)
{
	TSharedPtr<FJsonObject> Request;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RequestJson);
	if (!FJsonSerializer::Deserialize(Reader, Request) || !Request.IsValid())
	{
		TSharedRef<FJsonObject> Err = MakeShared<FJsonObject>();
		Err->SetBoolField(TEXT("ok"), false);
		Err->SetStringField(TEXT("error"), TEXT("Request body is not valid JSON."));
		return JsonToString(Err);
	}
	FString Command;
	Request->TryGetStringField(TEXT("command"), Command);
	const TSharedPtr<FJsonObject>* Params = nullptr;
	Request->TryGetObjectField(TEXT("params"), Params);
	return JsonToString(Execute(Command, Params ? *Params : nullptr));
}

} // namespace NiagaraAI
