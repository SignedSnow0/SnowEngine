using Avalonia.Controls;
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
}
