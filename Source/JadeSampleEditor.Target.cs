using UnrealBuildTool;
public class JadeSampleEditorTarget : TargetRules
{
	public JadeSampleEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("JadeSample");
	}
}
