using UnrealBuildTool;
public class JiangAnTarget : TargetRules {
 public JiangAnTarget(TargetInfo t):base(t){
 Type=TargetType.Game;
 DefaultBuildSettings=BuildSettingsVersion.Latest;
 IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
 ExtraModuleNames.Add("JiangAn");
 }
}
