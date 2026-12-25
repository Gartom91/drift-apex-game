using UnrealBuildTool;
/// Własny krok rysowania cząstek dla śledzenia ścieżek. Osobny moduł, bo silnik musi poznać jego shadery przed startem reszty gry.
public class DriftDraw : ModuleRules
{
	public DriftDraw(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "RHI", "RenderCore", "Renderer" });
		// bufory śledzenia ścieżek i GBuffer silnika są tylko w jego wewnętrznych nagłówkach
		foreach (string Part in new string[] { "Private", "Internal" }) PrivateIncludePaths.Add(System.IO.Path.Combine(GetModuleDirectory("Renderer"), Part));
		PrivateDependencyModuleNames.Add("DriftCore"); // on podaje silnikowi folder z shaderami
	}
}
