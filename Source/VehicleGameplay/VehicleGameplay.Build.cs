using UnrealBuildTool;

public class VehicleGameplay : ModuleRules
{
    public VehicleGameplay(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "ProceduralMeshComponent",
            "UMG",
            "Slate",
            "SlateCore",
            "Niagara",
            "AudioExtensions"
        });

        PublicIncludePaths.AddRange(new string[]
        {
            ModuleDirectory,
            System.IO.Path.Combine(ModuleDirectory, "Vehicles"),
            System.IO.Path.Combine(ModuleDirectory, "VehiclePhysics"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleControllers"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleAudio"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleCameras"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleCustomization"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleGarage"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleUI"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleEffects"),
            System.IO.Path.Combine(ModuleDirectory, "VehicleIntegration"),
            System.IO.Path.Combine(ModuleDirectory, "TestTrack"),
            System.IO.Path.Combine(ModuleDirectory, "UE5")
        });
    }
}
