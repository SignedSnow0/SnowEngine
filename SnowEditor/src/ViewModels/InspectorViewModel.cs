using System.Collections.ObjectModel;
using System.Numerics;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using CommunityToolkit.Mvvm.ComponentModel;
using CommunityToolkit.Mvvm.Input;
using Dock.Model.Mvvm.Controls;
using SnowEditor.Engine;
using SnowEditor.Engine.Interop;

namespace SnowEditor.ViewModels;

public sealed partial class TextureSlotViewModel : ObservableObject
{
    private readonly Func<string, Task> _onPick;
    private readonly Func<string, Task> _onClear;

    [ObservableProperty]
    private string _filePath;

    [ObservableProperty]
    private Bitmap? _thumbnail;

    public TextureSlotViewModel(
        string bindingName,
        string displayName,
        string filePath,
        Func<string, Task> onPick,
        Func<string, Task> onClear)
    {
        BindingName = bindingName;
        DisplayName = displayName;
        _filePath = filePath;
        _onPick = onPick;
        _onClear = onClear;
        LoadThumbnail(filePath);
    }

    public string BindingName { get; }
    public string DisplayName { get; }
    public string FileName => string.IsNullOrWhiteSpace(FilePath) ? "(Default)" : Path.GetFileName(FilePath);
    public bool HasTexture => !string.IsNullOrWhiteSpace(FilePath);

    partial void OnFilePathChanged(string value)
    {
        OnPropertyChanged(nameof(FileName));
        OnPropertyChanged(nameof(HasTexture));
        LoadThumbnail(value);
    }

    [RelayCommand]
    private Task PickAsync() => _onPick(BindingName);

    [RelayCommand]
    private Task ClearAsync() => _onClear(BindingName);

    private void LoadThumbnail(string path)
    {
        Thumbnail = null;
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
        {
            return;
        }

        try
        {
            using var stream = File.OpenRead(path);
            Thumbnail = Bitmap.DecodeToWidth(stream, 48);
        }
        catch
        {
            Thumbnail = null;
        }
    }
}

public sealed partial class MaterialSlotViewModel : ObservableObject
{
    private readonly Action<MaterialSettingsDto, bool> _onSettingsChanged;
    private readonly Func<string, string?, bool, Task<bool>> _onTextureChanged;
    private readonly Func<Task>? _onCreateInstance;
    private readonly Func<Task>? _onAssignMaterial;
    private readonly Func<Task<string?>>? _pickTextureAsync;
    private bool _suppressPush;

    [ObservableProperty] private double _colorR;
    [ObservableProperty] private double _colorG;
    [ObservableProperty] private double _colorB;
    [ObservableProperty] private double _metallic;
    [ObservableProperty] private double _roughness;
    [ObservableProperty] private double _emissiveR;
    [ObservableProperty] private double _emissiveG;
    [ObservableProperty] private double _emissiveB;
    [ObservableProperty] private double _emissiveFactor;

    public MaterialSlotViewModel(
        MaterialSlotDto dto,
        bool isStandaloneAsset,
        Action<MaterialSettingsDto, bool> onSettingsChanged,
        Func<string, string?, bool, Task<bool>> onTextureChanged,
        Func<Task>? onCreateInstance,
        Func<Task>? onAssignMaterial,
        Func<Task<string?>>? pickTextureAsync)
    {
        NodePath = dto.NodePath;
        SlotIndex = dto.SlotIndex;
        GpuMaterialIndex = dto.GpuMaterialIndex;
        IsInstance = dto.IsInstance;
        IsStandaloneAsset = isStandaloneAsset;
        Name = string.IsNullOrWhiteSpace(dto.Name) ? $"Material {dto.SlotIndex}" : dto.Name;
        ManifestPath = dto.ManifestPath;
        BaseManifestPath = dto.BaseManifestPath;
        _onSettingsChanged = onSettingsChanged;
        _onTextureChanged = onTextureChanged;
        _onCreateInstance = onCreateInstance;
        _onAssignMaterial = onAssignMaterial;
        _pickTextureAsync = pickTextureAsync;

        _suppressPush = true;
        _colorR = dto.Settings.Color.X;
        _colorG = dto.Settings.Color.Y;
        _colorB = dto.Settings.Color.Z;
        _metallic = dto.Settings.MetallicFactor;
        _roughness = dto.Settings.RoughnessFactor;
        _emissiveR = dto.Settings.EmissiveColor.X;
        _emissiveG = dto.Settings.EmissiveColor.Y;
        _emissiveB = dto.Settings.EmissiveColor.Z;
        _emissiveFactor = dto.Settings.EmissiveFactor;
        _suppressPush = false;

        Textures =
        [
            CreateTexSlot("uAlbedoMap", "Albedo", dto.AlbedoTexture),
            CreateTexSlot("uNormalMap", "Normal", dto.NormalTexture),
            CreateTexSlot("uMetallicRoughnessMap", "Metal/Rough", dto.MetallicRoughnessTexture),
            CreateTexSlot("uAmbientOcclusionMap", "AO", dto.AmbientOcclusionTexture),
            CreateTexSlot("uEmissionMap", "Emission", dto.EmissionTexture)
        ];
    }

    public string NodePath { get; }
    public uint SlotIndex { get; }
    public uint GpuMaterialIndex { get; }
    public bool IsInstance { get; }
    public bool IsStandaloneAsset { get; }
    public string Name { get; }
    public string ManifestPath { get; }
    public string BaseManifestPath { get; }

    public string HeaderTitle => IsStandaloneAsset ? Name : $"{Name}  (Slot {SlotIndex})";
    public string Subtitle => string.IsNullOrWhiteSpace(NodePath)
        ? Path.GetFileName(ManifestPath)
        : $"{NodePath}  •  {Path.GetFileName(ManifestPath)}";
    public string BadgeText => IsInstance ? "Instance" : "Shared";
    public bool CanCreateInstance => !IsStandaloneAsset && !string.IsNullOrWhiteSpace(ManifestPath);
    public bool CanAssignMaterial => !IsStandaloneAsset;
    public bool CanSaveManifest => !string.IsNullOrWhiteSpace(ManifestPath);

    public IBrush AlbedoSwatchBrush => ToBrush(ColorR, ColorG, ColorB);
    public IBrush EmissiveSwatchBrush => ToBrush(EmissiveR, EmissiveG, EmissiveB);

    public ObservableCollection<TextureSlotViewModel> Textures { get; }

    private TextureSlotViewModel CreateTexSlot(string binding, string label, string path)
    {
        return new TextureSlotViewModel(
            binding,
            label,
            path,
            async b =>
            {
                if (_pickTextureAsync is null) return;
                var picked = await _pickTextureAsync();
                if (string.IsNullOrWhiteSpace(picked)) return;
                if (await _onTextureChanged(b, picked, true))
                {
                    var slot = Textures.FirstOrDefault(t => t.BindingName == b);
                    if (slot is not null) slot.FilePath = picked;
                }
            },
            async b =>
            {
                if (await _onTextureChanged(b, null, true))
                {
                    var slot = Textures.FirstOrDefault(t => t.BindingName == b);
                    if (slot is not null) slot.FilePath = string.Empty;
                }
            });
    }

    partial void OnColorRChanged(double value) { OnPropertyChanged(nameof(AlbedoSwatchBrush)); PushSettings(false); }
    partial void OnColorGChanged(double value) { OnPropertyChanged(nameof(AlbedoSwatchBrush)); PushSettings(false); }
    partial void OnColorBChanged(double value) { OnPropertyChanged(nameof(AlbedoSwatchBrush)); PushSettings(false); }
    partial void OnMetallicChanged(double value) => PushSettings(false);
    partial void OnRoughnessChanged(double value) => PushSettings(false);
    partial void OnEmissiveRChanged(double value) { OnPropertyChanged(nameof(EmissiveSwatchBrush)); PushSettings(false); }
    partial void OnEmissiveGChanged(double value) { OnPropertyChanged(nameof(EmissiveSwatchBrush)); PushSettings(false); }
    partial void OnEmissiveBChanged(double value) { OnPropertyChanged(nameof(EmissiveSwatchBrush)); PushSettings(false); }
    partial void OnEmissiveFactorChanged(double value) => PushSettings(false);

    private MaterialSettingsDto BuildDto() => new(
        new Vector3((float)ColorR, (float)ColorG, (float)ColorB),
        (float)Metallic,
        new Vector3((float)EmissiveR, (float)EmissiveG, (float)EmissiveB),
        (float)Roughness,
        (float)EmissiveFactor);

    private void PushSettings(bool saveToDisk)
    {
        if (_suppressPush) return;
        _onSettingsChanged(BuildDto(), saveToDisk);
    }

    [RelayCommand]
    private void SaveManifest() => PushSettings(saveToDisk: true);

    [RelayCommand]
    private Task CreateInstanceAsync() => _onCreateInstance is not null ? _onCreateInstance() : Task.CompletedTask;

    [RelayCommand]
    private Task AssignMaterialAsync() => _onAssignMaterial is not null ? _onAssignMaterial() : Task.CompletedTask;

    private static IBrush ToBrush(double r, double g, double b)
    {
        byte rb = (byte)Math.Clamp(Math.Round(r * 255.0), 0, 255);
        byte gb = (byte)Math.Clamp(Math.Round(g * 255.0), 0, 255);
        byte bb = (byte)Math.Clamp(Math.Round(b * 255.0), 0, 255);
        return new SolidColorBrush(Color.FromRgb(rb, gb, bb));
    }
}

public sealed partial class InspectorViewModel : Tool
{
    private readonly EditorEngineService? _engine;
    private uint? _selectedEntityId;
    private string? _inspectedMaterialManifestPath;
    private bool _suppressPush;

    [ObservableProperty] private bool _hasEntitySelection;
    [ObservableProperty] private bool _hasMaterialAssetSelection;
    [ObservableProperty] private string _selectedEntityName = "No selection";
    [ObservableProperty] private string _selectedEntityType = "None";
    [ObservableProperty] private string _selectedEntityIdText = "—";
    [ObservableProperty] private bool _isEntityVisible = true;
    [ObservableProperty] private string _searchQuery = string.Empty;

    // Transform
    [ObservableProperty] private bool _hasTransform;
    [ObservableProperty] private double _posX;
    [ObservableProperty] private double _posY;
    [ObservableProperty] private double _posZ;
    [ObservableProperty] private double _rotX;
    [ObservableProperty] private double _rotY;
    [ObservableProperty] private double _rotZ;
    [ObservableProperty] private double _scaleX = 1.0;
    [ObservableProperty] private double _scaleY = 1.0;
    [ObservableProperty] private double _scaleZ = 1.0;

    // Model
    [ObservableProperty] private bool _hasModel;
    [ObservableProperty] private string _modelManifestPath = string.Empty;

    // Directional Light
    [ObservableProperty] private bool _hasDirectionalLight;
    [ObservableProperty] private double _dirLightR = 1.0;
    [ObservableProperty] private double _dirLightG = 0.98;
    [ObservableProperty] private double _dirLightB = 0.95;
    [ObservableProperty] private double _dirLightIntensity = 1.0;
    [ObservableProperty] private Vector3 _dirLightDirection = new(0f, -1f, 0f);

    // Point Light
    [ObservableProperty] private bool _hasPointLight;
    [ObservableProperty] private double _pointLightR = 1.0;
    [ObservableProperty] private double _pointLightG = 1.0;
    [ObservableProperty] private double _pointLightB = 1.0;
    [ObservableProperty] private double _pointLightIntensity = 1.0;
    [ObservableProperty] private double _pointLightRadius = 10.0;
    [ObservableProperty] private double _pointLightFalloff = 1.0;
    private Vector3 _pointLightPos;

    // Spot Light
    [ObservableProperty] private bool _hasSpotLight;
    [ObservableProperty] private double _spotLightR = 1.0;
    [ObservableProperty] private double _spotLightG = 1.0;
    [ObservableProperty] private double _spotLightB = 1.0;
    [ObservableProperty] private double _spotLightIntensity = 2.0;
    [ObservableProperty] private double _spotLightRadius = 15.0;
    [ObservableProperty] private double _spotLightFalloff = 1.0;
    [ObservableProperty] private double _spotLightInnerCutoff = 30.0;
    [ObservableProperty] private double _spotLightOuterCutoff = 45.0;
    private Vector3 _spotLightPos;
    private Vector3 _spotLightDir = new(0f, 0f, -1f);

    // Standalone Material Asset
    [ObservableProperty] private MaterialSlotViewModel? _standaloneMaterial;

    public InspectorViewModel()
        : this(null)
    {
    }

    internal InspectorViewModel(EditorEngineService? engine)
    {
        _engine = engine;
        Id = "Inspector";
        Title = "Properties";
        CanClose = false;
        CanFloat = true;
    }

    public ObservableCollection<MaterialSlotViewModel> MaterialSlots { get; } = [];

    public bool HasAnySelection => HasEntitySelection || HasMaterialAssetSelection;
    public bool ShowEmptyState => !HasAnySelection;

    public bool ShowTransformSection => HasEntitySelection && HasTransform && MatchesSearch("Transform Position Rotation Scale");
    public bool ShowModelSection => HasEntitySelection && HasModel && MatchesSearch("Model Manifest Materials");
    public bool ShowDirectionalLightSection => HasEntitySelection && HasDirectionalLight && MatchesSearch("Directional Light Color Intensity");
    public bool ShowPointLightSection => HasEntitySelection && HasPointLight && MatchesSearch("Point Light Color Intensity Radius Falloff");
    public bool ShowSpotLightSection => HasEntitySelection && HasSpotLight && MatchesSearch("Spot Light Color Intensity Radius Falloff Cutoff");

    public bool CanAddTransform => HasEntitySelection && !HasTransform;
    public bool CanAddModel => HasEntitySelection && !HasModel;
    public bool CanAddDirectionalLight => HasEntitySelection && !HasDirectionalLight;
    public bool CanAddPointLight => HasEntitySelection && !HasPointLight;
    public bool CanAddSpotLight => HasEntitySelection && !HasSpotLight;

    public string ModelManifestDisplay =>
        string.IsNullOrWhiteSpace(ModelManifestPath) ? "(No model assigned)" : Path.GetFileName(ModelManifestPath);

    public IBrush DirLightSwatchBrush => ToBrush(DirLightR, DirLightG, DirLightB);
    public IBrush PointLightSwatchBrush => ToBrush(PointLightR, PointLightG, PointLightB);
    public IBrush SpotLightSwatchBrush => ToBrush(SpotLightR, SpotLightG, SpotLightB);

    public Func<Task<string?>>? RequestPickModelManifestAsync { get; set; }
    public Func<Task<string?>>? RequestPickMaterialManifestAsync { get; set; }
    public Func<Task<string?>>? RequestPickTextureFileAsync { get; set; }

    public event Action<uint, string>? EntityNameChanged;
    public event Action<uint, bool>? EntityVisibilityChanged;
    public event Action<uint, TransformDto>? EntityTransformChanged;
    public event Action<uint>? EntityDeletedRequested;
    public event Action? AssetsMayHaveChanged;

    public async Task SetSelectedEntityAsync(uint? entityId)
    {
        _inspectedMaterialManifestPath = null;
        StandaloneMaterial = null;
        HasMaterialAssetSelection = false;

        if (!entityId.HasValue || _engine is null)
        {
            ClearEntityState();
            return;
        }

        _selectedEntityId = entityId.Value;
        await ReloadSelectedEntityAsync();
    }

    public async Task InspectMaterialAssetAsync(string manifestPath)
    {
        if (_engine is null || string.IsNullOrWhiteSpace(manifestPath))
        {
            return;
        }

        ClearEntityState();
        _inspectedMaterialManifestPath = manifestPath;

        var dto = await _engine.GetMaterialManifestInfoAsync(manifestPath);
        if (dto is null)
        {
            return;
        }

        HasMaterialAssetSelection = true;
        SelectedEntityName = dto.Name;
        SelectedEntityType = dto.IsInstance ? "MaterialInstance" : "Material";
        SelectedEntityIdText = Path.GetFileName(manifestPath);

        StandaloneMaterial = new MaterialSlotViewModel(
            dto,
            isStandaloneAsset: true,
            onSettingsChanged: (settings, save) => _engine.SetMaterialManifestSettings(manifestPath, settings, save),
            onTextureChanged: (binding, texPath, save) => _engine.SetMaterialManifestTextureAsync(manifestPath, binding, texPath, save),
            onCreateInstance: null,
            onAssignMaterial: null,
            pickTextureAsync: RequestPickTextureFileAsync);

        NotifyVisibilityProperties();
    }

    public async Task ReloadSelectedEntityAsync()
    {
        if (!_selectedEntityId.HasValue || _engine is null)
        {
            ClearEntityState();
            return;
        }

        var details = await _engine.GetEntityDetailsAsync(_selectedEntityId.Value);
        if (details is null)
        {
            ClearEntityState();
            return;
        }

        _suppressPush = true;
        try
        {
            HasEntitySelection = true;
            SelectedEntityName = details.Summary.Tag;
            SelectedEntityIdText = $"#{details.Summary.Id}";
            IsEntityVisible = details.Summary.Visible;
            SelectedEntityType = ResolveTypeLabel(details.Summary.Components);

            HasTransform = details.Transform.HasValue;
            if (details.Transform is { } tf)
            {
                PosX = tf.Position.X; PosY = tf.Position.Y; PosZ = tf.Position.Z;
                RotX = tf.Rotation.X; RotY = tf.Rotation.Y; RotZ = tf.Rotation.Z;
                ScaleX = tf.Scale.X; ScaleY = tf.Scale.Y; ScaleZ = tf.Scale.Z;
            }

            HasModel = details.Summary.Components.HasFlag(SnowEngineComponentFlags.Model);
            ModelManifestPath = details.ModelPath ?? string.Empty;
            OnPropertyChanged(nameof(ModelManifestDisplay));

            MaterialSlots.Clear();
            var entityId = details.Summary.Id;
            foreach (var slot in details.MaterialSlots)
            {
                var capturedNode = slot.NodePath;
                var capturedSlot = slot.SlotIndex;
                MaterialSlots.Add(new MaterialSlotViewModel(
                    slot,
                    isStandaloneAsset: false,
                    onSettingsChanged: (s, save) =>
                        _engine.SetEntityMaterialSettings(entityId, capturedNode, capturedSlot, s, save),
                    onTextureChanged: (binding, tex, save) =>
                        _engine.SetEntityMaterialTextureAsync(entityId, capturedNode, capturedSlot, binding, tex, save),
                    onCreateInstance: async () =>
                    {
                        var created = await _engine.CreateMaterialInstanceAsync(entityId, capturedNode, capturedSlot);
                        if (!string.IsNullOrWhiteSpace(created))
                        {
                            AssetsMayHaveChanged?.Invoke();
                            await ReloadSelectedEntityAsync();
                        }
                    },
                    onAssignMaterial: async () =>
                    {
                        if (RequestPickMaterialManifestAsync is null) return;
                        var picked = await RequestPickMaterialManifestAsync();
                        if (string.IsNullOrWhiteSpace(picked)) return;
                        if (await _engine.AssignEntityMaterialAsync(entityId, capturedNode, capturedSlot, picked))
                        {
                            await ReloadSelectedEntityAsync();
                        }
                    },
                    pickTextureAsync: RequestPickTextureFileAsync));
            }

            HasDirectionalLight = details.DirectionalLight.HasValue;
            if (details.DirectionalLight is { } dl)
            {
                DirLightDirection = dl.Direction;
                DirLightR = dl.Color.X; DirLightG = dl.Color.Y; DirLightB = dl.Color.Z;
                DirLightIntensity = dl.Intensity;
            }

            HasPointLight = details.PointLight.HasValue;
            if (details.PointLight is { } pl)
            {
                _pointLightPos = pl.Position;
                PointLightR = pl.Color.X; PointLightG = pl.Color.Y; PointLightB = pl.Color.Z;
                PointLightIntensity = pl.Intensity;
                PointLightRadius = pl.Radius;
                PointLightFalloff = pl.Falloff;
            }

            HasSpotLight = details.SpotLight.HasValue;
            if (details.SpotLight is { } sl)
            {
                _spotLightPos = sl.Position;
                _spotLightDir = sl.Direction;
                SpotLightR = sl.Color.X; SpotLightG = sl.Color.Y; SpotLightB = sl.Color.Z;
                SpotLightIntensity = sl.Intensity;
                SpotLightRadius = sl.Radius;
                SpotLightFalloff = sl.Falloff;
                SpotLightInnerCutoff = sl.InnerCutoffDegrees;
                SpotLightOuterCutoff = sl.OuterCutoffDegrees;
            }
        }
        finally
        {
            _suppressPush = false;
        }

        NotifyVisibilityProperties();
    }

    public void ApplyTransformFromGizmo(uint entityId, TransformDto tf)
    {
        if (!_selectedEntityId.HasValue || _selectedEntityId.Value != entityId)
        {
            return;
        }

        _suppressPush = true;
        try
        {
            PosX = tf.Position.X; PosY = tf.Position.Y; PosZ = tf.Position.Z;
            RotX = tf.Rotation.X; RotY = tf.Rotation.Y; RotZ = tf.Rotation.Z;
            ScaleX = tf.Scale.X; ScaleY = tf.Scale.Y; ScaleZ = tf.Scale.Z;
        }
        finally
        {
            _suppressPush = false;
        }
    }

    public void ApplyVisibilityFromOutliner(uint entityId, bool visible)
    {
        if (!_selectedEntityId.HasValue || _selectedEntityId.Value != entityId)
        {
            return;
        }

        _suppressPush = true;
        IsEntityVisible = visible;
        _suppressPush = false;
    }

    public TransformDto? GetCurrentTransform()
    {
        if (!HasEntitySelection || !HasTransform)
        {
            return null;
        }

        return new TransformDto(
            new Vector3((float)PosX, (float)PosY, (float)PosZ),
            new Vector3((float)RotX, (float)RotY, (float)RotZ),
            new Vector3((float)ScaleX, (float)ScaleY, (float)ScaleZ));
    }

    private void ClearEntityState()
    {
        _suppressPush = true;
        _selectedEntityId = null;
        HasEntitySelection = false;
        SelectedEntityName = "No selection";
        SelectedEntityType = "None";
        SelectedEntityIdText = "—";
        IsEntityVisible = false;
        HasTransform = false;
        HasModel = false;
        ModelManifestPath = string.Empty;
        MaterialSlots.Clear();
        HasDirectionalLight = false;
        HasPointLight = false;
        HasSpotLight = false;
        _suppressPush = false;
        NotifyVisibilityProperties();
    }

    private void NotifyVisibilityProperties()
    {
        OnPropertyChanged(nameof(HasAnySelection));
        OnPropertyChanged(nameof(ShowEmptyState));
        OnPropertyChanged(nameof(ShowTransformSection));
        OnPropertyChanged(nameof(ShowModelSection));
        OnPropertyChanged(nameof(ShowDirectionalLightSection));
        OnPropertyChanged(nameof(ShowPointLightSection));
        OnPropertyChanged(nameof(ShowSpotLightSection));
        OnPropertyChanged(nameof(CanAddTransform));
        OnPropertyChanged(nameof(CanAddModel));
        OnPropertyChanged(nameof(CanAddDirectionalLight));
        OnPropertyChanged(nameof(CanAddPointLight));
        OnPropertyChanged(nameof(CanAddSpotLight));
        OnPropertyChanged(nameof(DirLightSwatchBrush));
        OnPropertyChanged(nameof(PointLightSwatchBrush));
        OnPropertyChanged(nameof(SpotLightSwatchBrush));
    }

    private bool MatchesSearch(string keywords)
    {
        var q = SearchQuery.Trim();
        return string.IsNullOrEmpty(q) || keywords.Contains(q, StringComparison.OrdinalIgnoreCase);
    }

    partial void OnSearchQueryChanged(string value) => NotifyVisibilityProperties();

    partial void OnSelectedEntityNameChanged(string value)
    {
        if (_suppressPush || !HasEntitySelection || !_selectedEntityId.HasValue || _engine is null) return;
        _engine.SetEntityTag(_selectedEntityId.Value, value);
        EntityNameChanged?.Invoke(_selectedEntityId.Value, value);
    }

    partial void OnIsEntityVisibleChanged(bool value)
    {
        if (_suppressPush || !HasEntitySelection || !_selectedEntityId.HasValue || _engine is null) return;
        _engine.SetEntityVisible(_selectedEntityId.Value, value);
        EntityVisibilityChanged?.Invoke(_selectedEntityId.Value, value);
    }

    partial void OnPosXChanged(double value) => PushTransform();
    partial void OnPosYChanged(double value) => PushTransform();
    partial void OnPosZChanged(double value) => PushTransform();
    partial void OnRotXChanged(double value) => PushTransform();
    partial void OnRotYChanged(double value) => PushTransform();
    partial void OnRotZChanged(double value) => PushTransform();
    partial void OnScaleXChanged(double value) => PushTransform();
    partial void OnScaleYChanged(double value) => PushTransform();
    partial void OnScaleZChanged(double value) => PushTransform();

    private void PushTransform()
    {
        if (_suppressPush || !HasEntitySelection || !HasTransform || !_selectedEntityId.HasValue || _engine is null)
        {
            return;
        }

        var tf = new TransformDto(
            new Vector3((float)PosX, (float)PosY, (float)PosZ),
            new Vector3((float)RotX, (float)RotY, (float)RotZ),
            new Vector3((float)ScaleX, (float)ScaleY, (float)ScaleZ));
        _engine.SetTransform(_selectedEntityId.Value, tf);
        EntityTransformChanged?.Invoke(_selectedEntityId.Value, tf);
    }

    partial void OnDirLightRChanged(double value) { OnPropertyChanged(nameof(DirLightSwatchBrush)); PushDirLight(); }
    partial void OnDirLightGChanged(double value) { OnPropertyChanged(nameof(DirLightSwatchBrush)); PushDirLight(); }
    partial void OnDirLightBChanged(double value) { OnPropertyChanged(nameof(DirLightSwatchBrush)); PushDirLight(); }
    partial void OnDirLightIntensityChanged(double value) => PushDirLight();

    private void PushDirLight()
    {
        if (_suppressPush || !HasDirectionalLight || !_selectedEntityId.HasValue || _engine is null) return;
        _engine.SetDirectionalLight(_selectedEntityId.Value, new DirectionalLightDto(
            DirLightDirection,
            new Vector3((float)DirLightR, (float)DirLightG, (float)DirLightB),
            (float)DirLightIntensity));
    }

    partial void OnPointLightRChanged(double value) { OnPropertyChanged(nameof(PointLightSwatchBrush)); PushPointLight(); }
    partial void OnPointLightGChanged(double value) { OnPropertyChanged(nameof(PointLightSwatchBrush)); PushPointLight(); }
    partial void OnPointLightBChanged(double value) { OnPropertyChanged(nameof(PointLightSwatchBrush)); PushPointLight(); }
    partial void OnPointLightIntensityChanged(double value) => PushPointLight();
    partial void OnPointLightRadiusChanged(double value) => PushPointLight();
    partial void OnPointLightFalloffChanged(double value) => PushPointLight();

    private void PushPointLight()
    {
        if (_suppressPush || !HasPointLight || !_selectedEntityId.HasValue || _engine is null) return;
        _engine.SetPointLight(_selectedEntityId.Value, new PointLightDto(
            HasTransform ? new Vector3((float)PosX, (float)PosY, (float)PosZ) : _pointLightPos,
            new Vector3((float)PointLightR, (float)PointLightG, (float)PointLightB),
            (float)PointLightRadius,
            (float)PointLightIntensity,
            (float)PointLightFalloff));
    }

    partial void OnSpotLightRChanged(double value) { OnPropertyChanged(nameof(SpotLightSwatchBrush)); PushSpotLight(); }
    partial void OnSpotLightGChanged(double value) { OnPropertyChanged(nameof(SpotLightSwatchBrush)); PushSpotLight(); }
    partial void OnSpotLightBChanged(double value) { OnPropertyChanged(nameof(SpotLightSwatchBrush)); PushSpotLight(); }
    partial void OnSpotLightIntensityChanged(double value) => PushSpotLight();
    partial void OnSpotLightRadiusChanged(double value) => PushSpotLight();
    partial void OnSpotLightFalloffChanged(double value) => PushSpotLight();
    partial void OnSpotLightInnerCutoffChanged(double value) => PushSpotLight();
    partial void OnSpotLightOuterCutoffChanged(double value) => PushSpotLight();

    private void PushSpotLight()
    {
        if (_suppressPush || !HasSpotLight || !_selectedEntityId.HasValue || _engine is null) return;
        _engine.SetSpotLight(_selectedEntityId.Value, new SpotLightDto(
            HasTransform ? new Vector3((float)PosX, (float)PosY, (float)PosZ) : _spotLightPos,
            _spotLightDir,
            new Vector3((float)SpotLightR, (float)SpotLightG, (float)SpotLightB),
            (float)SpotLightInnerCutoff,
            (float)SpotLightOuterCutoff,
            (float)SpotLightIntensity,
            (float)SpotLightRadius,
            (float)SpotLightFalloff));
    }

    /* ── Commands ───────────────────────────────────────────────────────── */

    [RelayCommand]
    private void ResetTransform()
    {
        if (!HasTransform) return;
        _suppressPush = true;
        PosX = PosY = PosZ = 0.0;
        RotX = RotY = RotZ = 0.0;
        ScaleX = ScaleY = ScaleZ = 1.0;
        _suppressPush = false;
        PushTransform();
    }

    [RelayCommand]
    private async Task AddComponentAsync(SnowEngineComponentType componentType)
    {
        if (!HasEntitySelection || !_selectedEntityId.HasValue || _engine is null) return;
        var id = _selectedEntityId.Value;

        if (componentType == SnowEngineComponentType.Model)
        {
            await ChangeModelAsync();
            return;
        }

        if (await _engine.AddComponentAsync(id, componentType))
        {
            await ReloadSelectedEntityAsync();
        }
    }

    [RelayCommand]
    private async Task RemoveComponentAsync(SnowEngineComponentType componentType)
    {
        if (!HasEntitySelection || !_selectedEntityId.HasValue || _engine is null) return;
        if (await _engine.RemoveComponentAsync(_selectedEntityId.Value, componentType))
        {
            await ReloadSelectedEntityAsync();
        }
    }

    [RelayCommand]
    private async Task ChangeModelAsync()
    {
        if (!HasEntitySelection || !_selectedEntityId.HasValue || _engine is null || RequestPickModelManifestAsync is null)
        {
            return;
        }

        var manifest = await RequestPickModelManifestAsync();
        if (string.IsNullOrWhiteSpace(manifest)) return;

        if (await _engine.SetEntityModelAsync(_selectedEntityId.Value, manifest))
        {
            await ReloadSelectedEntityAsync();
        }
    }

    [RelayCommand]
    private async Task ReimportModelAsync()
    {
        if (_engine is null || string.IsNullOrWhiteSpace(ModelManifestPath)) return;
        if (await _engine.ReimportModelAsync(ModelManifestPath))
        {
            await ReloadSelectedEntityAsync();
        }
    }

    [RelayCommand]
    private void DeleteEntity()
    {
        if (HasEntitySelection && _selectedEntityId.HasValue)
        {
            EntityDeletedRequested?.Invoke(_selectedEntityId.Value);
        }
    }

    private static string ResolveTypeLabel(SnowEngineComponentFlags flags)
    {
        if (flags.HasFlag(SnowEngineComponentFlags.DirectionalLight)) return "DirectionalLight";
        if (flags.HasFlag(SnowEngineComponentFlags.PointLight)) return "PointLight";
        if (flags.HasFlag(SnowEngineComponentFlags.SpotLight)) return "SpotLight";
        if (flags.HasFlag(SnowEngineComponentFlags.Model)) return "Model";
        return "Entity";
    }

    private static IBrush ToBrush(double r, double g, double b)
    {
        byte rb = (byte)Math.Clamp(Math.Round(r * 255.0), 0, 255);
        byte gb = (byte)Math.Clamp(Math.Round(g * 255.0), 0, 255);
        byte bb = (byte)Math.Clamp(Math.Round(b * 255.0), 0, 255);
        return new SolidColorBrush(Color.FromRgb(rb, gb, bb));
    }
}
