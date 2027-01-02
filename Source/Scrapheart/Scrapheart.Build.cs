using UnrealBuildTool;

public class Scrapheart : ModuleRules
{
	public Scrapheart(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Files are built in changing groups, so private names in one may match locals in another. That is harmless.
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PublicIncludePaths.Add(ModuleDirectory);
		// One folder per topic, see ARCHITECTURE.md. Files name each other without the folder.
		foreach (string Folder in new string[] { "Core", "Player", "Enemies", "World", "Bot", "UI" }) PublicIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, Folder));
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "DeveloperSettings"
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "Slate", "SlateCore", "AudioMixer", "RenderCore", "RHI", "HTTP", "Json" });
		if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("hid.lib"); // ScrapPad reads controllers directly
	}
}
