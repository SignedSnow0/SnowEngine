using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Interactivity;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Platform.Storage;
using SnowEditor.ViewModels;

namespace SnowEditor.Views;

public partial class MainWindow : Window
{
    private bool _allowCloseWithoutPrompt;

    public MainWindow()
    {
        InitializeComponent();
        PropertyChanged += OnWindowPropertyChanged;
        DataContextChanged += OnDataContextChanged;
        KeyDown += OnWindowKeyDown;
    }

    private void OnDataContextChanged(object? sender, EventArgs e)
    {
        if (DataContext is MainWindowViewModel vm)
        {
            vm.RequestPickFolderAsync = PickFolderAsync;
            vm.RequestPickFileAsync = PickFileAsync;
            vm.RequestConfirmSaveAsync = ConfirmSaveDialogAsync;
        }
    }

    private void OnWindowKeyDown(object? sender, KeyEventArgs e)
    {
        if (DataContext is not MainWindowViewModel vm)
        {
            return;
        }

        if (e.Key == Key.F12)
        {
            vm.RequestRenderDocCapture();
            e.Handled = true;
            return;
        }

        if (e.KeyModifiers == KeyModifiers.Control)
        {
            switch (e.Key)
            {
                case Key.S:
                    if (vm.SaveProjectCommand.CanExecute(null))
                    {
                        vm.SaveProjectCommand.Execute(null);
                        e.Handled = true;
                    }
                    break;
                case Key.N:
                    vm.NewProjectCommand.Execute(null);
                    e.Handled = true;
                    break;
                case Key.O:
                    vm.OpenProjectCommand.Execute(null);
                    e.Handled = true;
                    break;
            }
        }
    }

    private async Task<string?> PickFolderAsync(string? suggestedStartDir)
    {
        IStorageFolder? startFolder = null;
        if (!string.IsNullOrWhiteSpace(suggestedStartDir) && Directory.Exists(suggestedStartDir))
        {
            startFolder = await StorageProvider.TryGetFolderFromPathAsync(suggestedStartDir);
        }

        var result = await StorageProvider.OpenFolderPickerAsync(new FolderPickerOpenOptions
        {
            Title = "Select Project Folder",
            AllowMultiple = false,
            SuggestedStartLocation = startFolder
        });

        return result.FirstOrDefault()?.TryGetLocalPath();
    }

    private async Task<string?> PickFileAsync(string title, string[] patterns, string? suggestedStartDir)
    {
        IStorageFolder? startFolder = null;
        if (!string.IsNullOrWhiteSpace(suggestedStartDir) && Directory.Exists(suggestedStartDir))
        {
            startFolder = await StorageProvider.TryGetFolderFromPathAsync(suggestedStartDir);
        }

        var result = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions
        {
            Title = title,
            AllowMultiple = false,
            SuggestedStartLocation = startFolder,
            FileTypeFilter =
            [
                new FilePickerFileType(title) { Patterns = patterns },
                FilePickerFileTypes.All
            ]
        });

        return result.FirstOrDefault()?.TryGetLocalPath();
    }

    private async Task<bool?> ConfirmSaveDialogAsync(string projectName)
    {
        bool? dialogResult = null;
        var dialog = new Window
        {
            Title = "Unsaved Changes",
            Width = 380,
            Height = 148,
            CanResize = false,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            Background = new SolidColorBrush(Color.Parse("#18181D"))
        };

        var saveBtn = new Button { Content = "Save", Padding = new Thickness(14, 5) };
        var discardBtn = new Button { Content = "Don't Save", Padding = new Thickness(12, 5) };
        var cancelBtn = new Button { Content = "Cancel", Padding = new Thickness(12, 5) };

        saveBtn.Click += (_, _) => { dialogResult = true; dialog.Close(); };
        discardBtn.Click += (_, _) => { dialogResult = false; dialog.Close(); };
        cancelBtn.Click += (_, _) => { dialogResult = null; dialog.Close(); };

        var buttons = new StackPanel
        {
            Orientation = Orientation.Horizontal,
            HorizontalAlignment = HorizontalAlignment.Right,
            Spacing = 8,
            Children = { saveBtn, discardBtn, cancelBtn }
        };

        dialog.Content = new Border
        {
            Padding = new Thickness(16),
            Child = new DockPanel
            {
                LastChildFill = true,
                Children =
                {
                    buttons,
                    new TextBlock
                    {
                        Text = $"Project '{projectName}' has unsaved changes. Would you like to save before continuing?",
                        TextWrapping = TextWrapping.Wrap,
                        Foreground = new SolidColorBrush(Color.Parse("#E4E4E8")),
                        FontSize = 12.5,
                        VerticalAlignment = VerticalAlignment.Center
                    }
                }
            }
        };
        DockPanel.SetDock(buttons, Avalonia.Controls.Dock.Bottom);

        await dialog.ShowDialog(this);
        return dialogResult;
    }

    protected override async void OnClosing(WindowClosingEventArgs e)
    {
        if (!_allowCloseWithoutPrompt &&
            DataContext is MainWindowViewModel vm &&
            vm.HasActiveProject &&
            vm.IsProjectDirty)
        {
            e.Cancel = true;
            if (await vm.ConfirmSaveIfDirtyAsync())
            {
                _allowCloseWithoutPrompt = true;
                Close();
            }

            return;
        }

        base.OnClosing(e);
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

    private void OnMinimizeClick(object? sender, RoutedEventArgs e) => WindowState = WindowState.Minimized;
    private void OnMaximizeRestoreClick(object? sender, RoutedEventArgs e) => ToggleMaximize();
    private void OnCloseClick(object? sender, RoutedEventArgs e) => Close();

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
            if (control is Button or Menu or MenuItem or ComboBox)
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
        DataContextChanged -= OnDataContextChanged;
        KeyDown -= OnWindowKeyDown;

        if (DataContext is MainWindowViewModel vm)
        {
            vm.Dispose();
        }

        base.OnClosed(e);
    }
}
