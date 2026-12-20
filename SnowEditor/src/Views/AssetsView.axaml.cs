using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.VisualTree;
using SnowEditor.Engine;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class AssetsView : UserControl
{
    private const double DragThresholdPx = 5.0;

    private Point _dragStartPoint;
    private AssetEntryItem? _dragCandidate;
    private PointerPressedEventArgs? _dragTriggerEvent;
    private bool _isDragging;

    public AssetsView()
    {
        InitializeComponent();

        if (EntriesListBox is not null)
        {
            EntriesListBox.AddHandler(InputElement.PointerPressedEvent, OnEntriesPointerPressed, RoutingStrategies.Tunnel);
            EntriesListBox.AddHandler(InputElement.PointerMovedEvent, OnEntriesPointerMoved, RoutingStrategies.Tunnel);
            EntriesListBox.AddHandler(InputElement.PointerReleasedEvent, OnEntriesPointerReleased, RoutingStrategies.Tunnel);
        }
    }

    private void OnEntriesDoubleTapped(object? sender, TappedEventArgs e)
    {
        if (DataContext is AssetsViewModel vm && vm.SelectedEntry is { IsDirectory: true })
        {
            vm.OpenEntry(vm.SelectedEntry);
        }
    }

    private void OnEntriesPointerPressed(object? sender, PointerPressedEventArgs e)
    {
        ResetDragCandidate();

        if (EntriesListBox is null || !e.GetCurrentPoint(EntriesListBox).Properties.IsLeftButtonPressed)
        {
            return;
        }

        var entry = FindAssetEntry(e.Source as Visual);
        if (entry is not { IsModelManifest: true })
        {
            return;
        }

        _dragStartPoint = e.GetPosition(EntriesListBox);
        _dragCandidate = entry;
        _dragTriggerEvent = e;
    }

    private async void OnEntriesPointerMoved(object? sender, PointerEventArgs e)
    {
        if (_isDragging || _dragCandidate is null || _dragTriggerEvent is null || EntriesListBox is null)
        {
            return;
        }

        if (!e.GetCurrentPoint(EntriesListBox).Properties.IsLeftButtonPressed)
        {
            ResetDragCandidate();
            return;
        }

        var current = e.GetPosition(EntriesListBox);
        var delta = current - _dragStartPoint;
        if ((delta.X * delta.X) + (delta.Y * delta.Y) < DragThresholdPx * DragThresholdPx)
        {
            return;
        }

        var entry = _dragCandidate;
        var triggerEvent = _dragTriggerEvent;
        ResetDragCandidate();
        _isDragging = true;

        try
        {
            var data = EditorDragDrop.CreateModelManifestData(entry.FullPath);
            await DragDrop.DoDragDropAsync(triggerEvent, data, DragDropEffects.Copy);
        }
        finally
        {
            _isDragging = false;
        }
    }

    private void OnEntriesPointerReleased(object? sender, PointerReleasedEventArgs e)
    {
        ResetDragCandidate();
    }

    private static AssetEntryItem? FindAssetEntry(Visual? visual)
    {
        var current = visual;
        while (current is not null)
        {
            if (current is ListBoxItem { DataContext: AssetEntryItem entry })
            {
                return entry;
            }

            current = current.GetVisualParent();
        }

        return null;
    }

    private void ResetDragCandidate()
    {
        _dragCandidate = null;
        _dragTriggerEvent = null;
    }
}
