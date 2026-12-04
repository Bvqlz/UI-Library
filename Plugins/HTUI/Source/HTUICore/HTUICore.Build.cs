using UnrealBuildTool;

// The library core: gesture bridge, event channel and shared types.
// HTUICore is the only module that reads Interaction SDK input. The SDK is a private dependency, so its
// headers never reach a module that depends on the core. The HTUI.Core.GestureBridge.Isolation test checks this.
public class HTUICore : ModuleRules
{
    public HTUICore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags" });

        PrivateDependencyModuleNames.AddRange(new string[] { "GameplayMessageRuntime" });

        // Meta XR Interaction SDK, installed per machine at Plugins/MetaXRInteraction (see README.md).
        // Read only by Private/Sources/HTUIIsdkPointerSource.
        PrivateDependencyModuleNames.AddRange(new string[] { "OculusInteraction" });
    }
}
