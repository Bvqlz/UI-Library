using UnrealBuildTool;

// The library core. For now it's only a placeholder so feature modules have
// something to depend on. The gesture bridge, intent router and event channel
// (Core_Architecture_Design.md) land here as their stories are built.
public class HTUICore : ModuleRules
{
	public HTUICore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
	}
}
