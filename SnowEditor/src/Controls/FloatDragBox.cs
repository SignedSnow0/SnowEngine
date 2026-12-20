using System.Globalization;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Data;
using Avalonia.Input;
using Avalonia.Layout;
using Avalonia.Media;

namespace SnowEditor.Controls;

/// <summary>
/// Compact editor numeric box with optional colored axis bar, direct typing,
/// and horizontal pointer-drag scrubbing.
/// </summary>
public sealed class FloatDragBox : UserControl
{
    public static readonly StyledProperty<double> ValueProperty =
        AvaloniaProperty.Register<FloatDragBox, double>(
            nameof(Value),
            defaultValue: 0.0,
            defaultBindingMode: BindingMode.TwoWay);

    public static readonly StyledProperty<double> MinimumProperty =
        AvaloniaProperty.Register<FloatDragBox, double>(nameof(Minimum), double.NegativeInfinity);

    public static readonly StyledProperty<double> MaximumProperty =
        AvaloniaProperty.Register<FloatDragBox, double>(nameof(Maximum), double.PositiveInfinity);

    public static readonly StyledProperty<double> StepProperty =
        AvaloniaProperty.Register<FloatDragBox, double>(nameof(Step), 0.05);

    public static readonly StyledProperty<string> FormatStringProperty =
        AvaloniaProperty.Register<FloatDragBox, string>(nameof(FormatString), "F3");

    public static readonly StyledProperty<string?> AxisLabelProperty =
        AvaloniaProperty.Register<FloatDragBox, string?>(nameof(AxisLabel));

    public static readonly StyledProperty<IBrush?> AxisBrushProperty =
        AvaloniaProperty.Register<FloatDragBox, IBrush?>(nameof(AxisBrush));

    private readonly Border _shell;
    private readonly Border _axisBar;
    private readonly Border _dragHandle;
    private readonly TextBlock _axisText;
    private readonly TextBox _textBox;

    private bool _isDragging;
    private Point _dragStartPoint;
    private double _dragStartValue;
    private bool _suppressTextCommit;

    public FloatDragBox()
    {
        Height = 22;

        _axisBar = new Border
        {
            Width = 3,
            CornerRadius = new CornerRadius(2, 0, 0, 2),
            IsVisible = false
        };

        _axisText = new TextBlock
        {
            FontSize = 10.5,
            FontWeight = FontWeight.SemiBold,
            HorizontalAlignment = HorizontalAlignment.Center,
            VerticalAlignment = VerticalAlignment.Center
        };

        _dragHandle = new Border
        {
            Width = 17,
            Background = Brushes.Transparent,
            Cursor = new Cursor(StandardCursorType.SizeWestEast),
            Child = _axisText,
            IsVisible = false
        };

        _dragHandle.PointerPressed += OnDragHandlePointerPressed;
        _dragHandle.PointerMoved += OnDragHandlePointerMoved;
        _dragHandle.PointerReleased += OnDragHandlePointerReleased;
        _dragHandle.PointerCaptureLost += OnDragHandleCaptureLost;

        _textBox = new TextBox
        {
            BorderThickness = new Thickness(0),
            Background = Brushes.Transparent,
            Padding = new Thickness(4, 0, 4, 0),
            MinHeight = 18,
            Height = 20,
            FontSize = 11,
            VerticalContentAlignment = VerticalAlignment.Center,
            Foreground = new SolidColorBrush(Color.Parse("#E4E4E8"))
        };

        if (Application.Current?.TryFindResource("EditorMonoFont", out var monoFont) == true &&
            monoFont is FontFamily ff)
        {
            _textBox.FontFamily = ff;
        }

        _textBox.KeyDown += OnTextBoxKeyDown;
        _textBox.LostFocus += OnTextBoxLostFocus;

        var grid = new Grid
        {
            ColumnDefinitions = new ColumnDefinitions("Auto,Auto,*")
        };
        Grid.SetColumn(_axisBar, 0);
        Grid.SetColumn(_dragHandle, 1);
        Grid.SetColumn(_textBox, 2);
        grid.Children.Add(_axisBar);
        grid.Children.Add(_dragHandle);
        grid.Children.Add(_textBox);

        _shell = new Border
        {
            Background = new SolidColorBrush(Color.Parse("#131317")),
            BorderBrush = new SolidColorBrush(Color.Parse("#23232A")),
            BorderThickness = new Thickness(1),
            CornerRadius = new CornerRadius(3),
            Child = grid
        };

        Content = _shell;
        SyncTextFromValue();
    }

    public double Value
    {
        get => GetValue(ValueProperty);
        set => SetValue(ValueProperty, value);
    }

    public double Minimum
    {
        get => GetValue(MinimumProperty);
        set => SetValue(MinimumProperty, value);
    }

    public double Maximum
    {
        get => GetValue(MaximumProperty);
        set => SetValue(MaximumProperty, value);
    }

    public double Step
    {
        get => GetValue(StepProperty);
        set => SetValue(StepProperty, value);
    }

    public string FormatString
    {
        get => GetValue(FormatStringProperty);
        set => SetValue(FormatStringProperty, value);
    }

    public string? AxisLabel
    {
        get => GetValue(AxisLabelProperty);
        set => SetValue(AxisLabelProperty, value);
    }

    public IBrush? AxisBrush
    {
        get => GetValue(AxisBrushProperty);
        set => SetValue(AxisBrushProperty, value);
    }

    protected override void OnPropertyChanged(AvaloniaPropertyChangedEventArgs change)
    {
        base.OnPropertyChanged(change);

        if (change.Property == ValueProperty || change.Property == FormatStringProperty)
        {
            if (!_textBox.IsFocused)
            {
                SyncTextFromValue();
            }
        }
        else if (change.Property == AxisLabelProperty || change.Property == AxisBrushProperty)
        {
            UpdateAxisVisuals();
        }
    }

    private void UpdateAxisVisuals()
    {
        bool hasLabel = !string.IsNullOrEmpty(AxisLabel);
        bool hasBrush = AxisBrush is not null;

        _axisBar.IsVisible = hasBrush;
        _axisBar.Background = AxisBrush;

        _dragHandle.IsVisible = hasLabel || hasBrush;
        _axisText.Text = AxisLabel ?? "↔";
        _axisText.Foreground = AxisBrush ?? new SolidColorBrush(Color.Parse("#8A8A96"));
    }

    private void SyncTextFromValue()
    {
        _suppressTextCommit = true;
        try
        {
            var fmt = string.IsNullOrWhiteSpace(FormatString) ? "F3" : FormatString;
            _textBox.Text = Value.ToString(fmt, CultureInfo.InvariantCulture);
        }
        finally
        {
            _suppressTextCommit = false;
        }
    }

    private void CommitText()
    {
        if (_suppressTextCommit)
        {
            return;
        }

        if (double.TryParse(_textBox.Text, NumberStyles.Float, CultureInfo.InvariantCulture, out var parsed) &&
            double.IsFinite(parsed))
        {
            SetClampedValue(parsed);
        }

        SyncTextFromValue();
    }

    private void SetClampedValue(double candidate)
    {
        var clamped = Math.Clamp(candidate, Minimum, Maximum);
        if (Math.Abs(clamped - Value) > 1e-7)
        {
            Value = clamped;
        }
    }

    private void OnTextBoxKeyDown(object? sender, KeyEventArgs e)
    {
        if (e.Key == Key.Enter)
        {
            CommitText();
            e.Handled = true;
        }
        else if (e.Key == Key.Escape)
        {
            SyncTextFromValue();
            e.Handled = true;
        }
    }

    private void OnTextBoxLostFocus(object? sender, Avalonia.Interactivity.RoutedEventArgs e)
    {
        CommitText();
    }

    private void OnDragHandlePointerPressed(object? sender, PointerPressedEventArgs e)
    {
        if (!e.GetCurrentPoint(_dragHandle).Properties.IsLeftButtonPressed)
        {
            return;
        }

        _isDragging = true;
        _dragStartPoint = e.GetPosition(this);
        _dragStartValue = Value;
        e.Pointer.Capture(_dragHandle);
        e.Handled = true;
    }

    private void OnDragHandlePointerMoved(object? sender, PointerEventArgs e)
    {
        if (!_isDragging)
        {
            return;
        }

        var current = e.GetPosition(this);
        var dx = current.X - _dragStartPoint.X;

        double multiplier = Step;
        if (e.KeyModifiers.HasFlag(KeyModifiers.Shift))
        {
            multiplier *= 0.1;
        }
        else if (e.KeyModifiers.HasFlag(KeyModifiers.Control))
        {
            multiplier *= 5.0;
        }

        SetClampedValue(_dragStartValue + (dx * multiplier));
        SyncTextFromValue();
        e.Handled = true;
    }

    private void OnDragHandlePointerReleased(object? sender, PointerReleasedEventArgs e)
    {
        if (!_isDragging)
        {
            return;
        }

        _isDragging = false;
        e.Pointer.Capture(null);
        e.Handled = true;
    }

    private void OnDragHandleCaptureLost(object? sender, PointerCaptureLostEventArgs e)
    {
        _isDragging = false;
    }
}
