// Copyright 2024-2026 Horizon Games and all contributors at https://github.com/HorizonGamesRoland/ActorIO/graphs/contributors

using System.IO;
using UnrealBuildTool;
public class ActorIO : ModuleRules
{
	public ActorIO(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject"
        });

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Engine",
			"DeveloperSettings"
        });

        AddInstancedStructSupport(Target);
        AddCascadeSupport(Target);
    }

    private void AddInstancedStructSupport(ReadOnlyTargetRules Target)
	{
        // Keep in sync with ActorIOEditor.Build.cs
        // Tried using a PublicIncludePath instead of this *beautiful* solution, but it did not work.

        if (Target.Version.MajorVersion == 5 && Target.Version.MinorVersion >= 5)
        {
            // UE 5.5+:
            // TInstancedStruct is moved to the CoreUObject module of the engine.
            PrivateDefinitions.Add("INSTANCED_STRUCT_H=\"StructUtils/InstancedStruct.h\"");
        }
        else
        {
            // UE 5.0 - 5.4:
            // TInstancedStruct is part of the StructUtils plugin.
            PublicDependencyModuleNames.Add("StructUtils");
            PrivateDefinitions.Add("INSTANCED_STRUCT_H=\"InstancedStruct.h\"");
        }
    }

    private void AddCascadeSupport(ReadOnlyTargetRules Target)
    {
        if (Target.Version.MajorVersion == 5 && Target.Version.MinorVersion >= 9)
        {
            // UE 5.9+:
            // Cascade particle system is moved from the Engine module to its own plugin.
            PrivateDependencyModuleNames.Add("CascadeRuntime");
        }
    }
}
