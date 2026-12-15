#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

namespace NiagaraAI
{
	/** Runs one command on the game thread. Always returns {"ok": bool, "result": {...}} or {"ok": false, "error": "..."}. */
	TSharedRef<FJsonObject> Execute(const FString& Command, const TSharedPtr<FJsonObject>& Params);

	/** Parses a {"command","params"} request string, runs it, and serializes the response. */
	FString ExecuteJsonString(const FString& RequestJson);
}
