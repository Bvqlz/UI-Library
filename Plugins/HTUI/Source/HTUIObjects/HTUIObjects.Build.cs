using UnrealBuildTool;

// Object lifecycle: adding objects from a catalog and removing them again.
// Like every feature module, it may depend on the engine and HTUICore only.
// Never add the sample, another feature module or the Interaction SDK here.
// The HTUI.Objects.Isolation test checks this list.
public class HTUIObjects : ModuleRules
{
	public HTUIObjects(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "HTUICore" });
	}
}
