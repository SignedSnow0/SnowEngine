using SnowEngine.Scripting;
using SnowEngine.Core;

namespace SnowEngine.Testing;

public class TestScript : ScriptComponent
{
    public override void OnLoad()
    {
        Logger.LogInfo("TestScript OnLoad called");
    }

    public override void OnDestroy()
    {
        Logger.LogInfo("TestScript OnDestroy called");
    }
    public override void OnUpdate(float dt)
    {
        Logger.LogInfo($"TestScript OnUpdate called with deltaTime: {dt}");
    }
}