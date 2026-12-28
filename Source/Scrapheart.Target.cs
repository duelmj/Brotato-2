using UnrealBuildTool;

public class ScrapheartTarget : TargetRules
{
	public ScrapheartTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("Scrapheart");
	}
}
