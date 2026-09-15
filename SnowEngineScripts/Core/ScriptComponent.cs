namespace SnowEngine.Core;

public abstract class ScriptComponent
{
    public virtual void OnCreate() { }
    public virtual void OnDestroy() { }
    public virtual void OnUpdate(float dt) { }
}

public class TestScript : ScriptComponent
{
    public override void OnUpdate(float dt)
    {
        Logger.LogInfo($"TestScript OnUpdate called with deltaTime: {dt}");
    }
}