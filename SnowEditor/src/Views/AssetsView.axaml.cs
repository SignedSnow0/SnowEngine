using Avalonia.Controls;
using Avalonia.Input;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class AssetsView : UserControl
{
    public AssetsView()
    {
        InitializeComponent();
    }

    private void OnEntriesDoubleTapped(object? sender, TappedEventArgs e)
    {
        if (DataContext is AssetsViewModel vm)
        {
            vm.OpenEntry(vm.SelectedEntry);
        }
    }
}
