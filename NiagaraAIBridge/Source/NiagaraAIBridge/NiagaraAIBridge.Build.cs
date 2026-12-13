using UnrealBuildTool;

public class NiagaraAIBridge : ModuleRules
{
	public NiagaraAIBridge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			"Json",
			"JsonUtilities",
			"HTTPServer",
			"AssetRegistry",
			"AssetTools",
			"Niagara",
			"NiagaraCore",
			"NiagaraShader",
			"NiagaraEditor",
			"PythonScriptPlugin",
		});
	}
}
