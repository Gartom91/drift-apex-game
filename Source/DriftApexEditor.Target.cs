using UnrealBuildTool;
public class DriftApexEditorTarget : TargetRules
{
	public DriftApexEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "DriftCore", "DriftDraw", "DriftSplash", "DriftApex", "DriftApexEditor" });
	}
}
