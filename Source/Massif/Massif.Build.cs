using UnrealBuildTool;
public class Massif : ModuleRules
{
	public Massif(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "RenderCore", "RHI", "ApplicationCore", "ImageWrapper",
			"ProceduralMeshComponent" });
		if (Target.Platform == UnrealTargetPlatform.Mac) PublicFrameworks.AddRange(new string[] { "CoreBluetooth", "Security", "IOKit" }); // le home trainer, le trousseau, la batterie
	}
}
