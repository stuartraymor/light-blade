using UnrealBuildTool;

public class LightBlade : ModuleRules
{
	public LightBlade(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Keep translation-unit-local palettes private as the edited file set changes.
		bUseUnity = false;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
		if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new string[] { "Landscape" });
		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "ImageCore", "Json", "RenderCore", "RHI", "Slate", "SlateCore" }); // DBTestScript.cpp
	}
}
