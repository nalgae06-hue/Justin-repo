using UnrealBuildTool;

public class AdriftEditorTarget : TargetRules
{
	public AdriftEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "Adrift", "AdriftEditor" });
	}
}
