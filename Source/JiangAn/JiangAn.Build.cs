using UnrealBuildTool;
public class JiangAn : ModuleRules {
 public JiangAn(ReadOnlyTargetRules t):base(t){
 PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent"});
 PrivateDependencyModuleNames.Add("RapidJSON");
 RuntimeDependencies.Add("$(ProjectDir)/Data/*.json", StagedFileType.UFS);
 }
}
