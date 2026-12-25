using UnrealBuildTool;
public class DriftApexTarget : TargetRules
{
	public DriftApexTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "DriftCore", "DriftDraw", "DriftSplash", "DriftApex" });
	}
}
