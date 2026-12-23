using Avalonia.Controls;
using Avalonia.Input;
using SnowEditor.Engine;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class ViewportView : UserControl
{
    public ViewportView()
    {
        InitializeComponent();

        if (ViewportSurface is not null)
        {
            ViewportSurface.CameraOrbitRequested += OnCameraOrbit;
            ViewportSurface.CameraPanRequested += OnCameraPan;
            ViewportSurface.CameraZoomRequested += OnCameraZoom;
            ViewportSurface.FocusSelectedRequested += OnFocusSelected;
            ViewportSurface.DeleteSelectedRequested += OnDeleteSelected;
            ViewportSurface.GizmoModeChangeRequested += OnGizmoModeChange;
            ViewportSurface.GizmoTransformChanged += OnGizmoTransformChanged;
            ViewportSurface.PickRequested += OnPickRequested;
        }

        if (ViewportRootGrid is not null)
        {
            ViewportRootGrid.AddHandler(DragDrop.DragOverEvent, OnDragOver);
            ViewportRootGrid.AddHandler(DragDrop.DragLeaveEvent, OnDragLeave);
            ViewportRootGrid.AddHandler(DragDrop.DropEvent, OnDrop);
        }
    }

    private ViewportDocumentViewModel? ViewModel => DataContext as ViewportDocumentViewModel;

    private void OnCameraOrbit(float dx, float dy) => ViewModel?.HandleCameraOrbit(dx, dy);
    private void OnCameraPan(float dx, float dy) => ViewModel?.HandleCameraPan(dx, dy);
    private void OnCameraZoom(float delta) => ViewModel?.HandleCameraZoom(delta);
    private void OnFocusSelected() => ViewModel?.FocusSelected();
    private void OnDeleteSelected() => ViewModel?.HandleDeleteRequested();
    private void OnGizmoModeChange(ViewportGizmoMode mode) => ViewModel?.SetGizmoMode(mode);
    private void OnGizmoTransformChanged(TransformDto tf) => ViewModel?.HandleGizmoTransformChanged(tf);
    private void OnPickRequested(float u, float v) => ViewModel?.HandleViewportPick(u, v);

    private void OnDragOver(object? sender, DragEventArgs e)
    {
        if (EditorDragDrop.TryGetModelManifestPath(e.DataTransfer, out var manifestPath))
        {
            e.DragEffects = DragDropEffects.Copy;
            ViewModel?.SetModelDragOver(true, Path.GetFileName(manifestPath));
            e.Handled = true;
            return;
        }

        e.DragEffects = DragDropEffects.None;
        ViewModel?.SetModelDragOver(false, null);
    }

    private void OnDragLeave(object? sender, DragEventArgs e)
    {
        ViewModel?.SetModelDragOver(false, null);
    }

    private void OnDrop(object? sender, DragEventArgs e)
    {
        ViewModel?.SetModelDragOver(false, null);

        if (EditorDragDrop.TryGetModelManifestPath(e.DataTransfer, out var manifestPath))
        {
            e.Handled = true;
            ViewModel?.HandleModelAssetDropped(manifestPath);
        }
    }
}
