using UnrealBuildTool;
public class HollowCrownTarget : TargetRules
{
    public HollowCrownTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("HollowCrown");
    }
}
