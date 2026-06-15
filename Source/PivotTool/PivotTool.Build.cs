// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class PivotTool : ModuleRules
{
	public PivotTool(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.AddRange(
			new string[] {
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core", "CoreUObject", "Engine"
			}
			);
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore",
				"UnrealEd",          // GEditor, FScopedTransaction
				"EditorStyle",
				"LevelEditor",       // реєстрація таб-панелі
				"ToolMenus",         // меню Tools
				"StaticMeshEditor",  // доступ до LOD/mesh data
				"MeshDescription",   // FMeshDescription для bake
				"StaticMeshDescription",
				"InputCore",
				"WorkspaceMenuStructure"
			}
			);
		
		
		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
			}
			);
	}
}
