using Dock.Avalonia.Controls;
using Dock.Model.Controls;
using Dock.Model.Core;
using Dock.Model.Mvvm;
using Dock.Model.Mvvm.Controls;
using SnowEditor.ViewModels;

namespace SnowEditor.Docking;

public sealed class EditorDockFactory : Factory
{
    private readonly ViewportDocumentViewModel _viewportDocument;
    private readonly SceneHierarchyViewModel _sceneHierarchy;
    private readonly InspectorViewModel _inspector;
    private readonly RenderSettingsViewModel _renderSettings;
    private readonly AssetsViewModel _assets;
    private readonly OutputViewModel _output;
    private readonly PerformanceViewModel _performance;

    public EditorDockFactory(
        ViewportDocumentViewModel viewportDocument,
        SceneHierarchyViewModel sceneHierarchy,
        InspectorViewModel inspector,
        RenderSettingsViewModel renderSettings,
        AssetsViewModel assets,
        OutputViewModel output,
        PerformanceViewModel performance)
    {
        _viewportDocument = viewportDocument;
        _sceneHierarchy = sceneHierarchy;
        _inspector = inspector;
        _renderSettings = renderSettings;
        _assets = assets;
        _output = output;
        _performance = performance;
    }

    public override IRootDock CreateLayout()
    {
        var sceneOutlinerDock = new ToolDock
        {
            Id = "SceneOutlinerDock",
            Title = "Scene Outliner",
            Proportion = 0.36,
            Alignment = Alignment.Left,
            VisibleDockables = CreateList<IDockable>(_sceneHierarchy),
            ActiveDockable = _sceneHierarchy
        };

        var propertiesDock = new ToolDock
        {
            Id = "PropertiesDock",
            Title = "Properties",
            Proportion = 0.64,
            Alignment = Alignment.Left,
            VisibleDockables = CreateList<IDockable>(_inspector, _renderSettings),
            ActiveDockable = _inspector
        };

        var leftColumn = new ProportionalDock
        {
            Id = "LeftColumn",
            Proportion = 0.27,
            Orientation = Orientation.Vertical,
            IsCollapsable = false,
            VisibleDockables = CreateList<IDockable>(
                sceneOutlinerDock,
                new ProportionalDockSplitter(),
                propertiesDock)
        };

        var viewportDocumentDock = new DocumentDock
        {
            Id = "ViewportDocumentDock",
            Title = "Viewport",
            Proportion = 0.66,
            CanCreateDocument = false,
            IsCollapsable = false,
            VisibleDockables = CreateList<IDockable>(_viewportDocument),
            ActiveDockable = _viewportDocument
        };

        var bottomDock = new ToolDock
        {
            Id = "BottomDock",
            Title = "Asset Browser",
            Proportion = 0.34,
            Alignment = Alignment.Bottom,
            VisibleDockables = CreateList<IDockable>(_output, _performance, _assets),
            ActiveDockable = _assets
        };

        var rightColumn = new ProportionalDock
        {
            Id = "RightColumn",
            Proportion = 0.73,
            Orientation = Orientation.Vertical,
            IsCollapsable = false,
            VisibleDockables = CreateList<IDockable>(
                viewportDocumentDock,
                new ProportionalDockSplitter(),
                bottomDock)
        };

        var mainLayout = new ProportionalDock
        {
            Id = "MainLayout",
            Orientation = Orientation.Horizontal,
            IsCollapsable = false,
            VisibleDockables = CreateList<IDockable>(
                leftColumn,
                new ProportionalDockSplitter(),
                rightColumn)
        };

        var rootDock = CreateRootDock();
        rootDock.Id = "RootDock";
        rootDock.IsCollapsable = false;
        rootDock.VisibleDockables = CreateList<IDockable>(mainLayout);
        rootDock.ActiveDockable = mainLayout;
        rootDock.DefaultDockable = mainLayout;

        return rootDock;
    }

    public override void InitLayout(IDockable layout)
    {
        ContextLocator = new Dictionary<string, Func<object?>>();

        HostWindowLocator = new Dictionary<string, Func<IHostWindow?>>
        {
            [nameof(IDockWindow)] = () => new HostWindow()
        };

        DockableLocator = new Dictionary<string, Func<IDockable?>>
        {
            ["Viewport"] = () => _viewportDocument,
            ["SceneHierarchy"] = () => _sceneHierarchy,
            ["Inspector"] = () => _inspector,
            ["RenderSettings"] = () => _renderSettings,
            ["Assets"] = () => _assets,
            ["Output"] = () => _output,
            ["Performance"] = () => _performance
        };

        base.InitLayout(layout);
    }
}
