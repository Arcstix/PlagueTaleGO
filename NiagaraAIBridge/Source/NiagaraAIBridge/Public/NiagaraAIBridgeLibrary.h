#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NiagaraAIBridgeLibrary.generated.h"

/**
 * Python / Blueprint entry point to the same command set the HTTP bridge exposes.
 * Python:  unreal.NiagaraAIBridgeLibrary.execute_command('{"command":"ping","params":{}}')
 */
UCLASS()
class UNiagaraAIBridgeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Runs one bridge command. Request: {"command": "...", "params": {...}}. Returns JSON {"ok": bool, "result"|"error": ...}. */
	UFUNCTION(BlueprintCallable, Category = "Niagara AI Bridge")
	static FString ExecuteCommand(const FString& RequestJson);
};
