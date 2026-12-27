using UnrealBuildTool;
public class JadeSample : ModuleRules
{
	public JadeSample(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore", "RHI", "WebRTC", "WebSockets", "Json", "ProceduralMeshComponent" });
		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL", "zlib");   // what WebRTC itself is built on
	}
}
