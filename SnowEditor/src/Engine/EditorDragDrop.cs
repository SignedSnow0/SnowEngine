using System.Globalization;
using Avalonia.Input;

namespace SnowEditor.Engine;

internal static class EditorDragDrop
{
    public static readonly DataFormat<string> ModelManifestFormat =
        DataFormat.CreateStringApplicationFormat("snoweditor.model-manifest");

    public static readonly DataFormat<string> SceneEntityFormat =
        DataFormat.CreateStringApplicationFormat("snoweditor.scene-entity");

    public static DataTransfer CreateModelManifestData(string manifestPath)
    {
        var transfer = new DataTransfer();
        transfer.Add(DataTransferItem.Create(ModelManifestFormat, manifestPath));
        return transfer;
    }

    public static DataTransfer CreateSceneEntityData(uint entityId)
    {
        var transfer = new DataTransfer();
        transfer.Add(DataTransferItem.Create(SceneEntityFormat, entityId.ToString(CultureInfo.InvariantCulture)));
        return transfer;
    }

    public static bool TryGetModelManifestPath(IDataTransfer? transfer, out string manifestPath)
    {
        if (transfer is not null &&
            transfer.TryGetValue(ModelManifestFormat) is { Length: > 0 } path)
        {
            manifestPath = path;
            return true;
        }

        manifestPath = string.Empty;
        return false;
    }

    public static bool TryGetSceneEntityId(IDataTransfer? transfer, out uint entityId)
    {
        if (transfer is not null &&
            transfer.TryGetValue(SceneEntityFormat) is { Length: > 0 } raw &&
            uint.TryParse(raw, NumberStyles.Integer, CultureInfo.InvariantCulture, out entityId))
        {
            return true;
        }

        entityId = 0;
        return false;
    }
}
