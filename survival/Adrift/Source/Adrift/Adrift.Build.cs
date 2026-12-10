using UnrealBuildTool;

public class Adrift : ModuleRules
{
	public Adrift(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"ProceduralMeshComponent", "DeveloperSettings", "Niagara", "Landscape"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// 에디터 모듈(AdriftEditor)이 게임 헤더를 포함할 수 있게
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
