using UnrealBuildTool;
/// Fizyka, trasy i zasady gry w czystym C++. Ten sam kod kompiluje się poza silnikiem (Tools/compare.cmd).
public class DriftCore : ModuleRules
{
	public DriftCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		// Silnik domyślnie pozwala kompilatorowi przestawiać działania. Tu wynik ma być taki jak w oryginale co do ostatniego bitu.
		FPSemantics = FPSemanticsMode.Precise;
		OptimizeCode = CodeOptimization.Always;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PublicDependencyModuleNames.Add("Core");
		PrivateDependencyModuleNames.AddRange(new string[] { "Projects", "RenderCore", "RHI" });
		string Rays = System.IO.Path.Combine(ModuleDirectory, "../../Shaders/Gen/Promienie.usf"); // powstaje z Tools/promienie.mjs; bez niego działa zwykły shader silnika
		ExternalDependencies.Add(Rays); PrivateDefinitions.Add("DRIFT_RAYS=" + (System.IO.File.Exists(Rays) ? 1 : 0));
	}
}
