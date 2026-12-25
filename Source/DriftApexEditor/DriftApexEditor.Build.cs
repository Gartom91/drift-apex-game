using UnrealBuildTool;
public class DriftApexEditor : ModuleRules
{
	public DriftApexEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "UnrealEd", "DriftCore", "DriftApex", "Json", "ImageCore", "ImageWrapper", "MeshDescription", "StaticMeshDescription", "AssetRegistry", "RenderCore", "RHI", "NaniteAssemblyEditorUtils" });
	}
}
