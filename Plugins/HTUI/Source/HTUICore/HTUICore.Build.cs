using UnrealBuildTool;

public class HTUICore : ModuleRules
{
    public HTUICore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags" });

        PrivateDependencyModuleNames.AddRange(new string[] { "GameplayMessageRuntime" });
    }
}