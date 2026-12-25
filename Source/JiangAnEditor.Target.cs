using UnrealBuildTool;
public class JiangAnEditorTarget : TargetRules {
 public JiangAnEditorTarget(TargetInfo t):base(t){
 Type=TargetType.Editor;
 DefaultBuildSettings=BuildSettingsVersion.Latest;
 IncludeOrderVersion=EngineIncludeOrderVersion.Latest;
 ExtraModuleNames.Add("JiangAn");
 }
}
