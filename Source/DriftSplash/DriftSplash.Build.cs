using UnrealBuildTool;
public class DriftSplash : ModuleRules
{
	public DriftSplash(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs; PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "SlateCore", "Slate" });
		PrivateDependencyModuleNames.AddRange(new string[] { "CoreUObject", "Engine", "InputCore", "MoviePlayer" });
	}
}
