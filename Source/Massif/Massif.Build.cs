using UnrealBuildTool;
public class Massif : ModuleRules
{
	public Massif(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "RenderCore", "RHI",
			"ProceduralMeshComponent" });
		if (Target.Platform == UnrealTargetPlatform.Mac) PublicFrameworks.Add("CoreBluetooth"); // le home trainer
	}
}
