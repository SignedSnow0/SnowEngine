using Avalonia;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.VisualTree;
using SnowEditor.Engine;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class SceneHierarchyView : UserControl
{
    private const double DragThresholdPx = 5.0;

    private Point _dragStartPoint;
    private SceneEntityItem? _dragCandidate;
    private PointerPressedEventArgs? _dragTriggerEvent;
    private bool _isDragging;

    public SceneHierarchyView()
    {
        InitializeComponent();

        if (SceneListBox is not null)
        {
            SceneListBox.AddHandler(InputElement.PointerPressedEvent, OnListPointerPressed, RoutingStrategies.Tunnel);
            SceneListBox.AddHandler(InputElement.PointerMovedEvent, OnListPointerMoved, RoutingStrategies.Tunnel);
            SceneListBox.AddHandler(InputElement.PointerReleasedEvent, OnListPointerReleased, RoutingStrategies.Tunnel);
            SceneListBox.AddHandler(DragDrop.DragOverEvent, OnDragOver);
            SceneListBox.AddHandler(DragDrop.DragLeaveEvent, OnDragLeave);
            SceneListBox.AddHandler(DragDrop.DropEvent, OnDrop);
        }
    }

    private SceneHierarchyViewModel? ViewModel => DataContext as SceneHierarchyViewModel;

    private void OnListPointerPressed(object? sender, PointerPressedEventArgs e)
    {
        ResetDragCandidate();

        if (SceneListBox is null || !e.GetCurrentPoint(SceneListBox).Properties.IsLeftButtonPressed)
        {
            return;
        }

        if (e.Source is Visual sourceVisual && IsInsideInteractiveChild(sourceVisual))
        {
            return;
        }

        var item = FindEntityItem(e.Source as Visual);
        if (item is null || item.IsRoot)
        {
            return;
        }

        _dragStartPoint = e.GetPosition(SceneListBox);
        _dragCandidate = item;
        _dragTriggerEvent = e;
    }

    private async void OnListPointerMoved(object? sender, PointerEventArgs e)
    {
        if (_isDragging || _dragCandidate is null || _dragTriggerEvent is null || SceneListBox is null)
        {
            return;
        }

        if (!e.GetCurrentPoint(SceneListBox).Properties.IsLeftButtonPressed)
        {
            ResetDragCandidate();
            return;
        }

        var current = e.GetPosition(SceneListBox);
        var delta = current - _dragStartPoint;
        if ((delta.X * delta.X) + (delta.Y * delta.Y) < DragThresholdPx * DragThresholdPx)
        {
            return;
        }

        var entity = _dragCandidate;
        var triggerEvent = _dragTriggerEvent;
        ResetDragCandidate();
        _isDragging = true;

        try
        {
            var data = EditorDragDrop.CreateSceneEntityData(entity.EntityId);
            await DragDrop.DoDragDropAsync(triggerEvent, data, DragDropEffects.Move);
        }
        finally
        {
            _isDragging = false;
            ViewModel?.ClearDropTarget();
        }
    }

    private void OnListPointerReleased(object? sender, PointerReleasedEventArgs e)
    {
        ResetDragCandidate();
    }

    private void OnDragOver(object? sender, DragEventArgs e)
    {
        var vm = ViewModel;
        if (vm is null)
        {
            e.DragEffects = DragDropEffects.None;
            return;
        }

        var targetItem = ResolveDropTargetItem(e);

        if (EditorDragDrop.TryGetModelManifestPath(e.DataTransfer, out _))
        {
            e.DragEffects = DragDropEffects.Copy;
            var resolvedTarget = targetItem ?? (vm.SelectedEntity is { IsRoot: false } selected ? selected : null);
            if (resolvedTarget is not null)
            {
                vm.SetDropTarget(resolvedTarget, rootHighlight: false);
            }
            else
            {
                vm.SetDropTarget(null, rootHighlight: true);
            }

            e.Handled = true;
            return;
        }

        if (EditorDragDrop.TryGetSceneEntityId(e.DataTransfer, out var draggedEntityId))
        {
            uint? targetParentId = targetItem is { IsRoot: false } ? targetItem.EntityId : null;
            if (vm.CanReparent(draggedEntityId, targetParentId))
            {
                e.DragEffects = DragDropEffects.Move;
                if (targetItem is not null)
                {
                    vm.SetDropTarget(targetItem, rootHighlight: false);
                }
                else
                {
                    vm.SetDropTarget(null, rootHighlight: true);
                }
            }
            else
            {
                e.DragEffects = DragDropEffects.None;
                vm.ClearDropTarget();
            }

            e.Handled = true;
            return;
        }

        e.DragEffects = DragDropEffects.None;
        vm.ClearDropTarget();
    }

    private void OnDragLeave(object? sender, DragEventArgs e)
    {
        ViewModel?.ClearDropTarget();
    }

    private async void OnDrop(object? sender, DragEventArgs e)
    {
        var vm = ViewModel;
        if (vm is null)
        {
            return;
        }

        var targetItem = ResolveDropTargetItem(e);
        vm.ClearDropTarget();

        if (EditorDragDrop.TryGetModelManifestPath(e.DataTransfer, out var manifestPath))
        {
            uint? parentId = targetItem is { IsRoot: false }
                ? targetItem.EntityId
                : (targetItem is null && vm.SelectedEntity is { IsRoot: false } selected ? selected.EntityId : null);
            e.Handled = true;
            await vm.CreateModelEntityAtAsync(manifestPath, parentId);
            return;
        }

        if (EditorDragDrop.TryGetSceneEntityId(e.DataTransfer, out var draggedEntityId))
        {
            uint? targetParentId = targetItem is { IsRoot: false } ? targetItem.EntityId : null;
            e.Handled = true;
            await vm.ReparentEntityAsync(draggedEntityId, targetParentId);
        }
    }

    private SceneEntityItem? ResolveDropTargetItem(DragEventArgs e)
    {
        var item = FindEntityItem(e.Source as Visual);
        if (item is not null || SceneListBox is null)
        {
            return item;
        }

        var hit = SceneListBox.InputHitTest(e.GetPosition(SceneListBox)) as Visual;
        return FindEntityItem(hit);
    }

    private static SceneEntityItem? FindEntityItem(Visual? visual)
    {
        var current = visual;
        while (current is not null)
        {
            if (current is ListBoxItem { DataContext: SceneEntityItem entityItem })
            {
                return entityItem;
            }

            current = current.GetVisualParent();
        }

        return null;
    }

    private static bool IsInsideInteractiveChild(Visual? visual)
    {
        var current = visual;
        while (current is not null)
        {
            if (current is ToggleButton or Button)
            {
                return true;
            }

            if (current is ListBoxItem)
            {
                return false;
            }

            current = current.GetVisualParent();
        }

        return false;
    }

    private void ResetDragCandidate()
    {
        _dragCandidate = null;
        _dragTriggerEvent = null;
    }
}
