using UnrealBuildTool;

// 에디터 전용 모듈: 텍스처·머티리얼·메시·섬 레벨을 절차적으로 생성해 /Game/Generated 에 저장
public class AdriftEditor : ModuleRules
{
	public AdriftEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "UnrealEd", "MaterialEditor", "AssetRegistry",
			"MeshDescription", "StaticMeshDescription", "Landscape", "EditorScriptingUtilities",
			"PhysicsCore", "EngineSettings", "Adrift"
		});
	}
}
