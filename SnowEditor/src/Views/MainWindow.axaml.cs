using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Media;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class MainWindow : Window
{
    public MainWindow()
    {
        InitializeComponent();
        PropertyChanged += OnWindowPropertyChanged;
    }

    private void OnWindowPropertyChanged(object? sender, AvaloniaPropertyChangedEventArgs e)
    {
        if (e.Property != WindowStateProperty)
        {
            return;
        }

        bool isMaximized = WindowState == WindowState.Maximized;
        if (RootChromeBorder is not null)
        {
            RootChromeBorder.Padding = isMaximized ? new Thickness(7) : new Thickness(0);
            RootChromeBorder.BorderThickness = isMaximized ? new Thickness(0) : new Thickness(1);
        }

        if (MaximizeIconPath is not null &&
            Application.Current?.TryFindResource(isMaximized ? "IconRestore" : "IconMaximize", out var resource) == true &&
            resource is Geometry geometry)
        {
            MaximizeIconPath.Data = geometry;
        }
    }

    private void OnTitleBarPointerPressed(object? sender, PointerPressedEventArgs e)
    {
        if (!e.GetCurrentPoint(this).Properties.IsLeftButtonPressed)
        {
            return;
        }

        if (e.Source is Control source && IsInteractiveControl(source))
        {
            return;
        }

        BeginMoveDrag(e);
    }

    private void OnTitleBarDoubleTapped(object? sender, TappedEventArgs e)
    {
        if (e.Source is Control source && IsInteractiveControl(source))
        {
            return;
        }

        ToggleMaximize();
    }

    private void OnMinimizeClick(object? sender, RoutedEventArgs e)
    {
        WindowState = WindowState.Minimized;
    }

    private void OnMaximizeRestoreClick(object? sender, RoutedEventArgs e)
    {
        ToggleMaximize();
    }

    private void OnCloseClick(object? sender, RoutedEventArgs e)
    {
        Close();
    }

    private void ToggleMaximize()
    {
        WindowState = WindowState == WindowState.Maximized
            ? WindowState.Normal
            : WindowState.Maximized;
    }

    private static bool IsInteractiveControl(Control? control)
    {
        while (control is not null)
        {
            if (control is Button or Menu or MenuItem)
            {
                return true;
            }

            control = control.Parent as Control;
        }

        return false;
    }

    protected override void OnClosed(EventArgs e)
    {
        PropertyChanged -= OnWindowPropertyChanged;

        if (DataContext is MainWindowViewModel vm)
        {
            vm.Dispose();
        }

        base.OnClosed(e);
    }
}
