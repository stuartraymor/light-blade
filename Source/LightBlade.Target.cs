using System;
using UnrealBuildTool;

public class LightBladeTarget : TargetRules
{
	public LightBladeTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LightBlade");

		// The compiler writes the path of every source file into the program. Cut off the
		// builder's own folder, so that the packed game does not carry a Windows user name.
		string Home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
		if (Target.Platform == UnrealTargetPlatform.Win64 && Home.Length > 0 && !Home.Contains(' '))
		{
			bOverrideBuildEnvironment = true;
			AdditionalCompilerArguments = "/d1trimfile:" + Home + "\\";
		}
	}
}
