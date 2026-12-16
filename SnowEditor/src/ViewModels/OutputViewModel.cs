using System.Collections.ObjectModel;
using Avalonia.Controls;
using Avalonia.Media;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;

namespace SnowEditor.ViewModels;

public enum LogSeverity
{
    Message,
    Warning,
    Error
}

public sealed class OutputLogEntry
{
    private static readonly IBrush MessageBrush = new SolidColorBrush(Color.Parse("#D4D4DC"));
    private static readonly IBrush WarningBrush = new SolidColorBrush(Color.Parse("#F5C451"));
    private static readonly IBrush ErrorBrush = new SolidColorBrush(Color.Parse("#F87171"));

    public OutputLogEntry(string rawLine)
    {
        Timestamp = DateTime.Now.ToString("HH:mm:ss");
        RawLine = rawLine;

        if (rawLine.Contains("[Error]", StringComparison.OrdinalIgnoreCase) ||
            rawLine.Contains("error", StringComparison.OrdinalIgnoreCase) ||
            rawLine.Contains("fault", StringComparison.OrdinalIgnoreCase) ||
            rawLine.Contains("failed", StringComparison.OrdinalIgnoreCase))
        {
            Severity = LogSeverity.Error;
        }
        else if (rawLine.Contains("[Warning]", StringComparison.OrdinalIgnoreCase) ||
                 rawLine.Contains("warn", StringComparison.OrdinalIgnoreCase))
        {
            Severity = LogSeverity.Warning;
        }
        else
        {
            Severity = LogSeverity.Message;
        }

        Category = rawLine.Contains("[Editor]", StringComparison.OrdinalIgnoreCase) ? "Editor" : "Engine";
    }

    public string Timestamp { get; }
    public string Category { get; }
    public string RawLine { get; }
    public LogSeverity Severity { get; }

    public IBrush MessageForeground => Severity switch
    {
        LogSeverity.Error => ErrorBrush,
        LogSeverity.Warning => WarningBrush,
        _ => MessageBrush
    };
}

public sealed partial class OutputViewModel : Tool
{
    private const int MaxLines = 500;
    private readonly List<OutputLogEntry> _allEntries = [];

    [ObservableProperty]
    private bool _showMessages = true;

    [ObservableProperty]
    private bool _showWarnings = true;

    [ObservableProperty]
    private bool _showErrors = true;

    [ObservableProperty]
    private string _filterText = string.Empty;

    [ObservableProperty]
    private int _messageCount;

    [ObservableProperty]
    private int _warningCount;

    [ObservableProperty]
    private int _errorCount;

    public OutputViewModel()
    {
        Id = "Output";
        Title = "Output Log";
        CanClose = false;
        CanFloat = true;

        if (Design.IsDesignMode)
        {
            AppendLine("[Editor] SnowEngine viewport host ready.");
            AppendLine("[Engine] Vulkan swapchain initialized (1280x720).");
        }
    }

    public ObservableCollection<OutputLogEntry> FilteredEntries { get; } = [];

    partial void OnShowMessagesChanged(bool value) => RebuildFiltered();
    partial void OnShowWarningsChanged(bool value) => RebuildFiltered();
    partial void OnShowErrorsChanged(bool value) => RebuildFiltered();
    partial void OnFilterTextChanged(string value) => RebuildFiltered();

    public void AppendLine(string line)
    {
        if (_allEntries.Count >= MaxLines)
        {
            var removed = _allEntries[0];
            _allEntries.RemoveAt(0);
            AdjustCount(removed.Severity, -1);
            if (FilteredEntries.Count > 0 && ReferenceEquals(FilteredEntries[0], removed))
            {
                FilteredEntries.RemoveAt(0);
            }
        }

        var entry = new OutputLogEntry(line);
        _allEntries.Add(entry);
        AdjustCount(entry.Severity, +1);

        if (MatchesFilter(entry))
        {
            FilteredEntries.Add(entry);
        }
    }

    [RelayCommand]
    private void Clear()
    {
        _allEntries.Clear();
        FilteredEntries.Clear();
        MessageCount = 0;
        WarningCount = 0;
        ErrorCount = 0;
    }

    private void AdjustCount(LogSeverity severity, int delta)
    {
        switch (severity)
        {
            case LogSeverity.Message:
                MessageCount = Math.Max(0, MessageCount + delta);
                break;
            case LogSeverity.Warning:
                WarningCount = Math.Max(0, WarningCount + delta);
                break;
            case LogSeverity.Error:
                ErrorCount = Math.Max(0, ErrorCount + delta);
                break;
        }
    }

    private void RebuildFiltered()
    {
        FilteredEntries.Clear();
        foreach (var entry in _allEntries)
        {
            if (MatchesFilter(entry))
            {
                FilteredEntries.Add(entry);
            }
        }
    }

    private bool MatchesFilter(OutputLogEntry entry)
    {
        bool severityAllowed = entry.Severity switch
        {
            LogSeverity.Message => ShowMessages,
            LogSeverity.Warning => ShowWarnings,
            LogSeverity.Error => ShowErrors,
            _ => true
        };

        if (!severityAllowed)
        {
            return false;
        }

        var query = FilterText.Trim();
        return string.IsNullOrEmpty(query) ||
               entry.RawLine.Contains(query, StringComparison.OrdinalIgnoreCase) ||
               entry.Category.Contains(query, StringComparison.OrdinalIgnoreCase);
    }
}
