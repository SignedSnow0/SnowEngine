using System.Runtime.InteropServices;

namespace SnowEngine.Scripting;

public abstract class ScriptComponent
{
    public abstract void OnLoad();
    public abstract void OnUpdate(float deltaTime);
    public abstract void OnDestroy();
}

public static class ScriptManager
{
    [UnmanagedCallersOnly]
    public static uint CreateInstance(IntPtr typeNamePtr)
    {
        string? typeName = Marshal.PtrToStringUni(typeNamePtr);
        if (string.IsNullOrEmpty(typeName))
        {
            return 0;
        }

        Type? type = FindScriptType(typeName);
        if (type == null || !typeof(ScriptComponent).IsAssignableFrom(type))
        {
            return 0;
        }

        if (Activator.CreateInstance(type) is not ScriptComponent instance)
        {
            return 0;
        }

        uint handle = sNextHandle++;
        int index = sScripts.Count;

        sScripts.Add(instance);
        sIndexToHandle.Add(handle);
        sHandleToIndex[handle] = index;
        return handle;
    }

    [UnmanagedCallersOnly]
    public static void OnCreate(uint handle)
    {
        if (sHandleToIndex.TryGetValue(handle, out int index) && index < sScripts.Count)
        {
            sScripts[(int)index].OnLoad();
        }
    }

    [UnmanagedCallersOnly]
    public static void OnUpdate(uint handle, float deltaTime)
    {
        if (sHandleToIndex.TryGetValue(handle, out int index) && index < sScripts.Count)
        {
            sScripts[index].OnUpdate(deltaTime);
        }
    }

    [UnmanagedCallersOnly]
    public static void OnDestroy(uint handle)
    {
        if (sHandleToIndex.TryGetValue(handle, out int index) && index < sScripts.Count)
        {
            sScripts[index].OnDestroy();
        }
    }

    [UnmanagedCallersOnly]
    public static void DestroyInstance(uint handle)
    {
        if (!sHandleToIndex.TryGetValue(handle, out int index))
        {
            return;
        }

        int lastIndex = sScripts.Count - 1;
        if (index != lastIndex)
        {
            var lastScript = sScripts[lastIndex];
            uint lastHandle = sIndexToHandle[lastIndex];

            sScripts[index] = lastScript;
            sIndexToHandle[index] = lastHandle;
            sHandleToIndex[lastHandle] = index;
        }

        sScripts.RemoveAt(lastIndex);
        sIndexToHandle.RemoveAt(lastIndex);
        sHandleToIndex.Remove(handle);
    }

    [UnmanagedCallersOnly]
    public static void UpdateAll(float deltaTime)
    {
        var scripts = CollectionsMarshal.AsSpan(sScripts);
        foreach (var script in scripts)
        {
            script.OnUpdate(deltaTime);
        }
    }

    private static Type? FindScriptType(string typeName)
    {
        foreach (var assembly in AppDomain.CurrentDomain.GetAssemblies())
        {
            Type? type = assembly.GetType(typeName);
            if (type != null)
            {
                return type;
            }
        }
        return null;
    }

    private static readonly List<ScriptComponent> sScripts = [];
    private static readonly List<uint> sIndexToHandle = [];
    private static readonly Dictionary<uint, int> sHandleToIndex = [];

    private static uint sNextHandle = 1;
}