using CommunityToolkit.Mvvm.ComponentModel;
using Dock.Model.Mvvm.Controls;

namespace SnowEditor.ViewModels;

public sealed partial class InspectorViewModel : Tool
{
    [ObservableProperty]
    private string _selectedEntityName = "No entity selected";

    [ObservableProperty]
    private string _selectedEntityType = "None";

    [ObservableProperty]
    private string _selectedEntityUuid = "00000000-0000-0000-0000-000000000000";

    [ObservableProperty]
    private bool _hasSelection;

    [ObservableProperty]
    private bool _isEntityEnabled = true;

    [ObservableProperty]
    private string _searchQuery = string.Empty;

    [ObservableProperty]
    private string _hint = "Component editing will bind directly to SnowEngine once scene C API hooks are exposed.";

    public InspectorViewModel()
    {
        Id = "Inspector";
        Title = "Properties";
        CanClose = false;
        CanFloat = true;
    }

    public void SetSelectedEntity(SceneEntityItem? entity)
    {
        if (entity is null)
        {
            HasSelection = false;
            SelectedEntityName = "No entity selected";
            SelectedEntityType = "None";
            SelectedEntityUuid = "—";
            IsEntityEnabled = false;
            return;
        }

        HasSelection = true;
        SelectedEntityName = entity.Name;
        SelectedEntityType = entity.EntityType;
        SelectedEntityUuid = entity.Uuid;
        IsEntityEnabled = entity.IsEntityVisible;
    }
}
