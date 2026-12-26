using UnrealBuildTool;
public class JiangAn : ModuleRules {
 public JiangAn(ReadOnlyTargetRules t):base(t){
 PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent"});
 PrivateDependencyModuleNames.Add("RapidJSON");
 // Rebuild the staging manifest when the standalone rules configuration changes.
 ExternalDependencies.Add(System.IO.Path.Combine(ModuleDirectory, "..", "..", "Data", "rules.json"));
 RuntimeDependencies.Add("$(ProjectDir)/Data/*.json", StagedFileType.UFS);
 }
}
