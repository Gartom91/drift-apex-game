using System.IO;
using UnrealBuildTool;
public class DriftApex : ModuleRules
{
	public DriftApex(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "DriftCore", "DriftDraw", "DriftSplash" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Json", "RHI", "RenderCore", "Slate", "SlateCore", "ProceduralMeshComponent", "AudioMixer", "WebBrowser", "ApplicationCore", "StreamlineDLSSGBlueprint", "StreamlineCore", "StreamlineRHI", "Streamline" });
		// Dane, które gra czyta wprost z dysku. Siatki i materiały (.uasset) idą do paczki osobno, dlatego nie wolno dołączać całego folderu.
		string Content = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "Content"));
		foreach (string Folder in new string[] { "Drift", "Drift/Fonts", "Web" })
			if (Directory.Exists(Path.Combine(Content, Folder)))
				foreach (string File in Directory.GetFiles(Path.Combine(Content, Folder)))
					if (!File.EndsWith(".uasset") && !File.EndsWith(".umap")) RuntimeDependencies.Add(File, StagedFileType.NonUFS);
	}
}
