#include "Modules/ModuleManager.h"
#include "HttpServerModule.h"
#include "IHttpRouter.h"
#include "HttpServerRequest.h"
#include "HttpServerResponse.h"
#include "HttpPath.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "NiagaraAICommands.h"
#include "NiagaraAIBridgeLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogNiagaraAIBridge, Log, All);

FString UNiagaraAIBridgeLibrary::ExecuteCommand(const FString& RequestJson)
{
	return NiagaraAI::ExecuteJsonString(RequestJson);
}

class FNiagaraAIBridgeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (IsRunningCommandlet())
		{
			return; // No server in commandlets; the Python library entry point still works.
		}

		Port = 30110;
		const FString EnvPort = FPlatformMisc::GetEnvironmentVariable(TEXT("NIAGARA_AI_PORT"));
		if (!EnvPort.IsEmpty())
		{
			Port = FCString::Atoi(*EnvPort);
		}
		FParse::Value(FCommandLine::Get(), TEXT("NiagaraAIPort="), Port);

		// The HTTPServer module binds to "localhost" unless [HTTPServer.Listeners] DefaultBindAddress is changed.
		FHttpServerModule& HttpServer = FHttpServerModule::Get();
		Router = HttpServer.GetHttpRouter(Port, /*bFailOnBindFailure*/ true);
		if (!Router.IsValid())
		{
			UE_LOG(LogNiagaraAIBridge, Error, TEXT("Niagara AI Bridge: could not bind port %u (set NIAGARA_AI_PORT to change it)."), Port);
			return;
		}

		RouteHandle = Router->BindRoute(
			FHttpPath(TEXT("/niagara")),
			EHttpServerRequestVerbs::VERB_POST,
			FHttpRequestHandler::CreateRaw(this, &FNiagaraAIBridgeModule::HandleRequest));

		HttpServer.StartAllListeners();
		UE_LOG(LogNiagaraAIBridge, Log, TEXT("Niagara AI Bridge listening on http://127.0.0.1:%u/niagara"), Port);
	}

	virtual void ShutdownModule() override
	{
		if (Router.IsValid() && RouteHandle.IsValid())
		{
			Router->UnbindRoute(RouteHandle);
		}
		Router.Reset();
	}

private:
	static bool HasBridgeHeader(const FHttpServerRequest& Request)
	{
		// Browsers cannot send a custom header cross-origin without a CORS preflight, which we never answer.
		for (const TPair<FString, TArray<FString>>& Header : Request.Headers)
		{
			if (Header.Key.Equals(TEXT("X-Niagara-AI"), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}

	bool HandleRequest(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
	{
		if (!HasBridgeHeader(Request))
		{
			OnComplete(FHttpServerResponse::Error(EHttpServerResponseCodes::Forbidden, TEXT("missing_header"), TEXT("X-Niagara-AI header required")));
			return true;
		}

		FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
		const FString Body(Converter.Length(), Converter.Get());

		const FString Response = NiagaraAI::ExecuteJsonString(Body);
		OnComplete(FHttpServerResponse::Create(Response, TEXT("application/json")));
		return true;
	}

	uint32 Port = 30110;
	TSharedPtr<IHttpRouter> Router;
	FHttpRouteHandle RouteHandle;
};

IMPLEMENT_MODULE(FNiagaraAIBridgeModule, NiagaraAIBridge)
