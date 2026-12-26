using UnrealBuildTool;
public class JadeSampleTarget : TargetRules
{
	public JadeSampleTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("JadeSample");
	}
}
