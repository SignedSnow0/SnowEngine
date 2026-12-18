using System.Numerics;
using Avalonia;
using Avalonia.Media;
using SnowEditor.Engine;
using SnowEditor.ViewModels;

namespace SnowEditor.Controls;

internal enum GizmoAxis
{
    None,
    X,
    Y,
    Z,
    XY,
    XZ,
    YZ,
    Uniform
}

/// <summary>
/// Renders a 3D perspective ground grid and interactive 3D Translate / Rotate / Scale
/// gizmos directly in Avalonia's DrawingContext using the engine's live View/Proj matrices.
/// </summary>
internal sealed class ViewportGizmoOverlay
{
    private static readonly IPen MinorGridPen = new Pen(new SolidColorBrush(Color.FromArgb(34, 255, 255, 255)), 1.0);
    private static readonly IPen MajorGridPen = new Pen(new SolidColorBrush(Color.FromArgb(72, 255, 255, 255)), 1.2);
    private static readonly IPen CenterXAxisPen = new Pen(new SolidColorBrush(Color.FromArgb(140, 224, 92, 92)), 1.5);
    private static readonly IPen CenterZAxisPen = new Pen(new SolidColorBrush(Color.FromArgb(140, 74, 144, 226)), 1.5);

    private static readonly Color ColorX = Color.Parse("#E05C5C");
    private static readonly Color ColorY = Color.Parse("#65B865");
    private static readonly Color ColorZ = Color.Parse("#4A90E2");
    private static readonly Color ColorHighlight = Color.Parse("#FACC15");
    private static readonly Color ColorUniform = Color.Parse("#E4E4E8");

    private const float HitThresholdPx = 11.0f;
    private const int RingSegments = 48;

    private GizmoAxis _hoveredAxis = GizmoAxis.None;
    private GizmoAxis _activeAxis = GizmoAxis.None;
    private TransformDto _dragStartTransform;
    private Vector3 _dragStartHitPoint;
    private float _dragStartAxisParam;
    private float _dragStartAngle;
    private Point _dragStartScreenPoint;
    private CameraMatricesDto? _dragCamera;

    public bool IsDragging => _activeAxis != GizmoAxis.None;
    public GizmoAxis HoveredAxis => _hoveredAxis;

    public void RenderGrid(DrawingContext context, Rect bounds, CameraMatricesDto camera)
    {
        if (bounds.Width < 2 || bounds.Height < 2)
        {
            return;
        }

        var vp = camera.ViewProjection;
        int centerX = (int)MathF.Round(camera.Position.X / 10f) * 10;
        int centerZ = (int)MathF.Round(camera.Position.Z / 10f) * 10;
        const int halfExtent = 30;

        for (int i = -halfExtent; i <= halfExtent; i++)
        {
            int x = centerX + i;
            int z = centerZ + i;

            // Line parallel to Z at X = x
            var xPen = x == 0 ? CenterZAxisPen : (x % 5 == 0 ? MajorGridPen : MinorGridPen);
            DrawClippedWorldSegment(
                context, bounds, vp,
                new Vector3(x, 0f, centerZ - halfExtent),
                new Vector3(x, 0f, centerZ + halfExtent),
                xPen);

            // Line parallel to X at Z = z
            var zPen = z == 0 ? CenterXAxisPen : (z % 5 == 0 ? MajorGridPen : MinorGridPen);
            DrawClippedWorldSegment(
                context, bounds, vp,
                new Vector3(centerX - halfExtent, 0f, z),
                new Vector3(centerX + halfExtent, 0f, z),
                zPen);
        }
    }

    public void RenderGizmo(
        DrawingContext context,
        Rect bounds,
        CameraMatricesDto camera,
        TransformDto transform,
        ViewportGizmoMode mode)
    {
        if (mode == ViewportGizmoMode.Select || bounds.Width < 2 || bounds.Height < 2)
        {
            return;
        }

        var vp = camera.ViewProjection;
        var origin = transform.Position;
        if (!ProjectWorldToScreen(origin, vp, bounds, out var originScreen))
        {
            return;
        }

        float size = ComputeGizmoWorldSize(origin, camera.Position);

        switch (mode)
        {
            case ViewportGizmoMode.Translate:
                DrawTranslateGizmo(context, bounds, vp, origin, originScreen, size);
                break;
            case ViewportGizmoMode.Rotate:
                DrawRotateGizmo(context, bounds, vp, origin, size);
                break;
            case ViewportGizmoMode.Scale:
                DrawScaleGizmo(context, bounds, vp, origin, originScreen, size);
                break;
        }
    }

    public bool UpdateHover(
        Point pointerPos,
        Rect bounds,
        CameraMatricesDto? camera,
        TransformDto transform,
        ViewportGizmoMode mode)
    {
        if (IsDragging)
        {
            return true;
        }

        var next = camera is null || mode == ViewportGizmoMode.Select
            ? GizmoAxis.None
            : HitTest(pointerPos, bounds, camera, transform, mode);

        if (next != _hoveredAxis)
        {
            _hoveredAxis = next;
            return true;
        }

        return false;
    }

    public bool TryBeginDrag(
        Point pointerPos,
        Rect bounds,
        CameraMatricesDto? camera,
        TransformDto transform,
        ViewportGizmoMode mode)
    {
        if (camera is null || mode == ViewportGizmoMode.Select)
        {
            return false;
        }

        var hit = HitTest(pointerPos, bounds, camera, transform, mode);
        if (hit == GizmoAxis.None)
        {
            return false;
        }

        _activeAxis = hit;
        _hoveredAxis = hit;
        _dragStartTransform = transform;
        _dragStartScreenPoint = pointerPos;
        _dragCamera = camera;

        if (TryBuildRay(pointerPos, bounds, camera, out var rayOrigin, out var rayDir))
        {
            switch (mode)
            {
                case ViewportGizmoMode.Translate:
                    if (hit is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                    {
                        var axisDir = AxisVector(hit);
                        _dragStartAxisParam = ClosestPointParamOnAxis(rayOrigin, rayDir, transform.Position, axisDir);
                    }
                    else if (hit is GizmoAxis.XY or GizmoAxis.XZ or GizmoAxis.YZ)
                    {
                        var normal = PlaneNormal(hit);
                        TryRayPlane(rayOrigin, rayDir, transform.Position, normal, out _dragStartHitPoint);
                    }
                    break;

                case ViewportGizmoMode.Rotate:
                    if (hit is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                    {
                        var axisDir = AxisVector(hit);
                        if (TryRayPlane(rayOrigin, rayDir, transform.Position, axisDir, out var planeHit))
                        {
                            _dragStartAngle = ComputeAngleAroundAxis(planeHit - transform.Position, axisDir);
                        }
                    }
                    break;

                case ViewportGizmoMode.Scale:
                    if (hit is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                    {
                        var axisDir = AxisVector(hit);
                        _dragStartAxisParam = ClosestPointParamOnAxis(rayOrigin, rayDir, transform.Position, axisDir);
                    }
                    break;
            }
        }

        return true;
    }

    public bool TryUpdateDrag(
        Point pointerPos,
        Rect bounds,
        ViewportGizmoMode mode,
        out TransformDto updatedTransform)
    {
        updatedTransform = _dragStartTransform;
        if (!IsDragging || _dragCamera is null)
        {
            return false;
        }

        var camera = _dragCamera;
        if (!TryBuildRay(pointerPos, bounds, camera, out var rayOrigin, out var rayDir))
        {
            return false;
        }

        switch (mode)
        {
            case ViewportGizmoMode.Translate:
                if (_activeAxis is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                {
                    var axisDir = AxisVector(_activeAxis);
                    float currentParam = ClosestPointParamOnAxis(rayOrigin, rayDir, _dragStartTransform.Position, axisDir);
                    float delta = currentParam - _dragStartAxisParam;
                    updatedTransform = _dragStartTransform with
                    {
                        Position = _dragStartTransform.Position + (axisDir * delta)
                    };
                    return true;
                }
                else if (_activeAxis is GizmoAxis.XY or GizmoAxis.XZ or GizmoAxis.YZ)
                {
                    var normal = PlaneNormal(_activeAxis);
                    if (TryRayPlane(rayOrigin, rayDir, _dragStartTransform.Position, normal, out var hitPoint))
                    {
                        var delta = hitPoint - _dragStartHitPoint;
                        updatedTransform = _dragStartTransform with
                        {
                            Position = _dragStartTransform.Position + delta
                        };
                        return true;
                    }
                }
                break;

            case ViewportGizmoMode.Rotate:
                if (_activeAxis is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                {
                    var axisDir = AxisVector(_activeAxis);
                    if (TryRayPlane(rayOrigin, rayDir, _dragStartTransform.Position, axisDir, out var planeHit))
                    {
                        float currentAngle = ComputeAngleAroundAxis(planeHit - _dragStartTransform.Position, axisDir);
                        float deltaDeg = NormalizeAngleDelta(currentAngle - _dragStartAngle) * (180.0f / MathF.PI);
                        var rot = _dragStartTransform.Rotation;
                        rot = _activeAxis switch
                        {
                            GizmoAxis.X => rot with { X = WrapDegrees(rot.X + deltaDeg) },
                            GizmoAxis.Y => rot with { Y = WrapDegrees(rot.Y + deltaDeg) },
                            GizmoAxis.Z => rot with { Z = WrapDegrees(rot.Z + deltaDeg) },
                            _ => rot
                        };
                        updatedTransform = _dragStartTransform with { Rotation = rot };
                        return true;
                    }
                }
                break;

            case ViewportGizmoMode.Scale:
                if (_activeAxis == GizmoAxis.Uniform)
                {
                    float dx = (float)(pointerPos.X - _dragStartScreenPoint.X);
                    float factor = MathF.Max(0.01f, 1.0f + (dx * 0.006f));
                    updatedTransform = _dragStartTransform with
                    {
                        Scale = _dragStartTransform.Scale * factor
                    };
                    return true;
                }
                else if (_activeAxis is GizmoAxis.X or GizmoAxis.Y or GizmoAxis.Z)
                {
                    var axisDir = AxisVector(_activeAxis);
                    float gizmoSize = MathF.Max(0.05f, ComputeGizmoWorldSize(_dragStartTransform.Position, camera.Position));
                    float currentParam = ClosestPointParamOnAxis(rayOrigin, rayDir, _dragStartTransform.Position, axisDir);
                    float delta = (currentParam - _dragStartAxisParam) / gizmoSize;
                    float factor = MathF.Max(0.01f, 1.0f + delta);
                    var scale = _dragStartTransform.Scale;
                    scale = _activeAxis switch
                    {
                        GizmoAxis.X => scale with { X = scale.X * factor },
                        GizmoAxis.Y => scale with { Y = scale.Y * factor },
                        GizmoAxis.Z => scale with { Z = scale.Z * factor },
                        _ => scale
                    };
                    updatedTransform = _dragStartTransform with { Scale = scale };
                    return true;
                }
                break;
        }

        return false;
    }

    public void EndDrag()
    {
        _activeAxis = GizmoAxis.None;
        _dragCamera = null;
    }

    /* ── Drawing Helpers ────────────────────────────────────────────────── */

    private void DrawTranslateGizmo(
        DrawingContext context,
        Rect bounds,
        Matrix4x4 vp,
        Vector3 origin,
        Point originScreen,
        float size)
    {
        // Plane quads first (underneath axes)
        float pSize = size * 0.28f;
        DrawPlaneHandle(context, bounds, vp, origin, Vector3.UnitX * pSize, Vector3.UnitY * pSize, GizmoAxis.XY, ColorZ);
        DrawPlaneHandle(context, bounds, vp, origin, Vector3.UnitX * pSize, Vector3.UnitZ * pSize, GizmoAxis.XZ, ColorY);
        DrawPlaneHandle(context, bounds, vp, origin, Vector3.UnitY * pSize, Vector3.UnitZ * pSize, GizmoAxis.YZ, ColorX);

        // X, Y, Z arrows
        DrawArrowAxis(context, bounds, vp, origin, originScreen, Vector3.UnitX * size, GizmoAxis.X, ColorX);
        DrawArrowAxis(context, bounds, vp, origin, originScreen, Vector3.UnitY * size, GizmoAxis.Y, ColorY);
        DrawArrowAxis(context, bounds, vp, origin, originScreen, Vector3.UnitZ * size, GizmoAxis.Z, ColorZ);

        // Center dot
        context.DrawEllipse(new SolidColorBrush(ColorUniform), null, originScreen, 3.5, 3.5);
    }

    private void DrawRotateGizmo(
        DrawingContext context,
        Rect bounds,
        Matrix4x4 vp,
        Vector3 origin,
        float size)
    {
        float radius = size * 0.92f;
        DrawRing(context, bounds, vp, origin, Vector3.UnitY, Vector3.UnitZ, radius, GizmoAxis.X, ColorX);
        DrawRing(context, bounds, vp, origin, Vector3.UnitX, Vector3.UnitZ, radius, GizmoAxis.Y, ColorY);
        DrawRing(context, bounds, vp, origin, Vector3.UnitX, Vector3.UnitY, radius, GizmoAxis.Z, ColorZ);
    }

    private void DrawScaleGizmo(
        DrawingContext context,
        Rect bounds,
        Matrix4x4 vp,
        Vector3 origin,
        Point originScreen,
        float size)
    {
        DrawScaleAxis(context, bounds, vp, origin, originScreen, Vector3.UnitX * size, GizmoAxis.X, ColorX);
        DrawScaleAxis(context, bounds, vp, origin, originScreen, Vector3.UnitY * size, GizmoAxis.Y, ColorY);
        DrawScaleAxis(context, bounds, vp, origin, originScreen, Vector3.UnitZ * size, GizmoAxis.Z, ColorZ);

        var centerColor = IsHighlighted(GizmoAxis.Uniform) ? ColorHighlight : ColorUniform;
        context.DrawRectangle(
            new SolidColorBrush(centerColor),
            new Pen(new SolidColorBrush(Color.Parse("#111114")), 1.2),
            new Rect(originScreen.X - 5, originScreen.Y - 5, 10, 10));
    }

    private void DrawArrowAxis(
        DrawingContext context, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Point originScreen, Vector3 axisOffset, GizmoAxis axis, Color baseColor)
    {
        if (!ProjectWorldToScreen(origin + axisOffset, vp, bounds, out var tipScreen))
        {
            return;
        }

        bool active = IsHighlighted(axis);
        var color = active ? ColorHighlight : baseColor;
        var brush = new SolidColorBrush(color);
        var pen = new Pen(brush, active ? 3.2 : 2.2, lineCap: PenLineCap.Round);
        context.DrawLine(pen, originScreen, tipScreen);

        var dir = new Vector2((float)(tipScreen.X - originScreen.X), (float)(tipScreen.Y - originScreen.Y));
        float len = dir.Length();
        if (len < 4f)
        {
            return;
        }

        dir /= len;
        var perp = new Vector2(-dir.Y, dir.X);
        const float headLen = 11f;
        const float headHalfWidth = 4.5f;

        var p1 = tipScreen;
        var p2 = new Point(tipScreen.X - dir.X * headLen + perp.X * headHalfWidth, tipScreen.Y - dir.Y * headLen + perp.Y * headHalfWidth);
        var p3 = new Point(tipScreen.X - dir.X * headLen - perp.X * headHalfWidth, tipScreen.Y - dir.Y * headLen - perp.Y * headHalfWidth);

        var geom = new StreamGeometry();
        using (var gc = geom.Open())
        {
            gc.BeginFigure(p1, true);
            gc.LineTo(p2);
            gc.LineTo(p3);
            gc.EndFigure(true);
        }

        context.DrawGeometry(brush, null, geom);
    }

    private void DrawScaleAxis(
        DrawingContext context, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Point originScreen, Vector3 axisOffset, GizmoAxis axis, Color baseColor)
    {
        if (!ProjectWorldToScreen(origin + axisOffset, vp, bounds, out var tipScreen))
        {
            return;
        }

        bool active = IsHighlighted(axis);
        var color = active ? ColorHighlight : baseColor;
        var brush = new SolidColorBrush(color);
        var pen = new Pen(brush, active ? 3.2 : 2.2, lineCap: PenLineCap.Round);
        context.DrawLine(pen, originScreen, tipScreen);
        context.DrawRectangle(brush, null, new Rect(tipScreen.X - 4.5, tipScreen.Y - 4.5, 9, 9));
    }

    private void DrawPlaneHandle(
        DrawingContext context, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Vector3 u, Vector3 v, GizmoAxis axis, Color baseColor)
    {
        if (!ProjectWorldToScreen(origin + (u * 0.2f) + (v * 0.2f), vp, bounds, out var p0) ||
            !ProjectWorldToScreen(origin + u + (v * 0.2f), vp, bounds, out var p1) ||
            !ProjectWorldToScreen(origin + u + v, vp, bounds, out var p2) ||
            !ProjectWorldToScreen(origin + (u * 0.2f) + v, vp, bounds, out var p3))
        {
            return;
        }

        bool active = IsHighlighted(axis);
        var c = active ? ColorHighlight : baseColor;
        var fill = new SolidColorBrush(Color.FromArgb(active ? (byte)110 : (byte)55, c.R, c.G, c.B));
        var stroke = new Pen(new SolidColorBrush(Color.FromArgb(active ? (byte)230 : (byte)150, c.R, c.G, c.B)), 1.2);

        var geom = new StreamGeometry();
        using (var gc = geom.Open())
        {
            gc.BeginFigure(p0, true);
            gc.LineTo(p1);
            gc.LineTo(p2);
            gc.LineTo(p3);
            gc.EndFigure(true);
        }

        context.DrawGeometry(fill, stroke, geom);
    }

    private void DrawRing(
        DrawingContext context, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Vector3 basisA, Vector3 basisB, float radius, GizmoAxis axis, Color baseColor)
    {
        bool active = IsHighlighted(axis);
        var color = active ? ColorHighlight : baseColor;
        var pen = new Pen(new SolidColorBrush(color), active ? 3.0 : 2.0);

        Point? prev = null;
        for (int i = 0; i <= RingSegments; i++)
        {
            float angle = (i / (float)RingSegments) * MathF.Tau;
            var world = origin + ((basisA * MathF.Cos(angle)) + (basisB * MathF.Sin(angle))) * radius;
            if (ProjectWorldToScreen(world, vp, bounds, out var screen))
            {
                if (prev.HasValue)
                {
                    context.DrawLine(pen, prev.Value, screen);
                }

                prev = screen;
            }
            else
            {
                prev = null;
            }
        }
    }

    /* ── Hit Testing ────────────────────────────────────────────────────── */

    private GizmoAxis HitTest(
        Point pointer,
        Rect bounds,
        CameraMatricesDto camera,
        TransformDto transform,
        ViewportGizmoMode mode)
    {
        var vp = camera.ViewProjection;
        var origin = transform.Position;
        if (!ProjectWorldToScreen(origin, vp, bounds, out var originScreen))
        {
            return GizmoAxis.None;
        }

        float size = ComputeGizmoWorldSize(origin, camera.Position);

        if (mode == ViewportGizmoMode.Scale)
        {
            if (Distance(pointer, originScreen) <= 9.0)
            {
                return GizmoAxis.Uniform;
            }
        }

        if (mode is ViewportGizmoMode.Translate or ViewportGizmoMode.Scale)
        {
            GizmoAxis bestAxis = GizmoAxis.None;
            double bestDist = HitThresholdPx;

            TestAxisSegment(pointer, bounds, vp, origin, originScreen, Vector3.UnitX * size, GizmoAxis.X, ref bestAxis, ref bestDist);
            TestAxisSegment(pointer, bounds, vp, origin, originScreen, Vector3.UnitY * size, GizmoAxis.Y, ref bestAxis, ref bestDist);
            TestAxisSegment(pointer, bounds, vp, origin, originScreen, Vector3.UnitZ * size, GizmoAxis.Z, ref bestAxis, ref bestDist);

            if (bestAxis != GizmoAxis.None)
            {
                return bestAxis;
            }

            if (mode == ViewportGizmoMode.Translate)
            {
                float pSize = size * 0.28f;
                if (HitTestPlaneQuad(pointer, bounds, vp, origin, Vector3.UnitX * pSize, Vector3.UnitY * pSize))
                {
                    return GizmoAxis.XY;
                }
                if (HitTestPlaneQuad(pointer, bounds, vp, origin, Vector3.UnitX * pSize, Vector3.UnitZ * pSize))
                {
                    return GizmoAxis.XZ;
                }
                if (HitTestPlaneQuad(pointer, bounds, vp, origin, Vector3.UnitY * pSize, Vector3.UnitZ * pSize))
                {
                    return GizmoAxis.YZ;
                }
            }
        }
        else if (mode == ViewportGizmoMode.Rotate)
        {
            float radius = size * 0.92f;
            GizmoAxis bestAxis = GizmoAxis.None;
            double bestDist = HitThresholdPx;

            TestRingHit(pointer, bounds, vp, origin, Vector3.UnitY, Vector3.UnitZ, radius, GizmoAxis.X, ref bestAxis, ref bestDist);
            TestRingHit(pointer, bounds, vp, origin, Vector3.UnitX, Vector3.UnitZ, radius, GizmoAxis.Y, ref bestAxis, ref bestDist);
            TestRingHit(pointer, bounds, vp, origin, Vector3.UnitX, Vector3.UnitY, radius, GizmoAxis.Z, ref bestAxis, ref bestDist);

            return bestAxis;
        }

        return GizmoAxis.None;
    }

    private static void TestAxisSegment(
        Point pointer, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Point originScreen, Vector3 axisOffset, GizmoAxis axis,
        ref GizmoAxis bestAxis, ref double bestDist)
    {
        if (!ProjectWorldToScreen(origin + axisOffset, vp, bounds, out var tipScreen))
        {
            return;
        }

        double d = DistancePointToSegment(pointer, originScreen, tipScreen);
        if (d < bestDist)
        {
            bestDist = d;
            bestAxis = axis;
        }
    }

    private static void TestRingHit(
        Point pointer, Rect bounds, Matrix4x4 vp,
        Vector3 origin, Vector3 basisA, Vector3 basisB, float radius, GizmoAxis axis,
        ref GizmoAxis bestAxis, ref double bestDist)
    {
        Point? prev = null;
        for (int i = 0; i <= RingSegments; i++)
        {
            float angle = (i / (float)RingSegments) * MathF.Tau;
            var world = origin + ((basisA * MathF.Cos(angle)) + (basisB * MathF.Sin(angle))) * radius;
            if (ProjectWorldToScreen(world, vp, bounds, out var screen))
            {
                if (prev.HasValue)
                {
                    double d = DistancePointToSegment(pointer, prev.Value, screen);
                    if (d < bestDist)
                    {
                        bestDist = d;
                        bestAxis = axis;
                    }
                }

                prev = screen;
            }
            else
            {
                prev = null;
            }
        }
    }

    private static bool HitTestPlaneQuad(
        Point pointer, Rect bounds, Matrix4x4 vp, Vector3 origin, Vector3 u, Vector3 v)
    {
        if (!ProjectWorldToScreen(origin + (u * 0.2f) + (v * 0.2f), vp, bounds, out var p0) ||
            !ProjectWorldToScreen(origin + u + (v * 0.2f), vp, bounds, out var p1) ||
            !ProjectWorldToScreen(origin + u + v, vp, bounds, out var p2) ||
            !ProjectWorldToScreen(origin + (u * 0.2f) + v, vp, bounds, out var p3))
        {
            return false;
        }

        return PointInTriangle(pointer, p0, p1, p2) || PointInTriangle(pointer, p0, p2, p3);
    }

    /* ── Math & Projection Helpers ──────────────────────────────────────── */

    private bool IsHighlighted(GizmoAxis axis) =>
        _activeAxis == axis || (_activeAxis == GizmoAxis.None && _hoveredAxis == axis);

    private static float ComputeGizmoWorldSize(Vector3 worldOrigin, Vector3 cameraPos)
    {
        float dist = Vector3.Distance(worldOrigin, cameraPos);
        return MathF.Max(0.15f, dist * 0.16f);
    }

    private static Vector3 AxisVector(GizmoAxis axis) => axis switch
    {
        GizmoAxis.X => Vector3.UnitX,
        GizmoAxis.Y => Vector3.UnitY,
        GizmoAxis.Z => Vector3.UnitZ,
        _ => Vector3.UnitY
    };

    private static Vector3 PlaneNormal(GizmoAxis axis) => axis switch
    {
        GizmoAxis.XY => Vector3.UnitZ,
        GizmoAxis.XZ => Vector3.UnitY,
        GizmoAxis.YZ => Vector3.UnitX,
        _ => Vector3.UnitY
    };

    private static bool ProjectWorldToScreen(Vector3 world, Matrix4x4 viewProj, Rect bounds, out Point screen)
    {
        var clip = Vector4.Transform(new Vector4(world, 1.0f), viewProj);
        if (clip.W <= 1e-4f)
        {
            screen = default;
            return false;
        }

        float invW = 1.0f / clip.W;
        float ndcX = clip.X * invW;
        float ndcY = clip.Y * invW;

        screen = new Point(
            bounds.X + ((ndcX * 0.5f) + 0.5f) * bounds.Width,
            bounds.Y + (0.5f - (ndcY * 0.5f)) * bounds.Height);
        return true;
    }

    private static void DrawClippedWorldSegment(
        DrawingContext context, Rect bounds, Matrix4x4 viewProj, Vector3 a, Vector3 b, IPen pen)
    {
        var ca = Vector4.Transform(new Vector4(a, 1.0f), viewProj);
        var cb = Vector4.Transform(new Vector4(b, 1.0f), viewProj);

        const float nearW = 0.05f;
        if (ca.W < nearW && cb.W < nearW)
        {
            return;
        }

        if (ca.W < nearW)
        {
            float t = (nearW - ca.W) / (cb.W - ca.W);
            ca = Vector4.Lerp(ca, cb, t);
        }
        else if (cb.W < nearW)
        {
            float t = (nearW - cb.W) / (ca.W - cb.W);
            cb = Vector4.Lerp(cb, ca, t);
        }

        var sa = new Point(
            bounds.X + (((ca.X / ca.W) * 0.5f) + 0.5f) * bounds.Width,
            bounds.Y + (0.5f - ((ca.Y / ca.W) * 0.5f)) * bounds.Height);
        var sb = new Point(
            bounds.X + (((cb.X / cb.W) * 0.5f) + 0.5f) * bounds.Width,
            bounds.Y + (0.5f - ((cb.Y / cb.W) * 0.5f)) * bounds.Height);

        context.DrawLine(pen, sa, sb);
    }

    private static bool TryBuildRay(
        Point pointer, Rect bounds, CameraMatricesDto camera, out Vector3 origin, out Vector3 direction)
    {
        origin = camera.Position;
        direction = Vector3.UnitZ;

        if (bounds.Width < 1 || bounds.Height < 1 || !Matrix4x4.Invert(camera.ViewProjection, out var invVp))
        {
            return false;
        }

        float ndcX = (float)(((pointer.X - bounds.X) / bounds.Width) * 2.0 - 1.0);
        float ndcY = (float)(1.0 - ((pointer.Y - bounds.Y) / bounds.Height) * 2.0);

        // Main camera uses Reversed-Z (near = 1.0, far = 0.0).
        var near4 = Vector4.Transform(new Vector4(ndcX, ndcY, 1.0f, 1.0f), invVp);
        var far4 = Vector4.Transform(new Vector4(ndcX, ndcY, 0.0f, 1.0f), invVp);
        if (MathF.Abs(near4.W) < 1e-6f || MathF.Abs(far4.W) < 1e-6f)
        {
            return false;
        }

        var nearPos = new Vector3(near4.X, near4.Y, near4.Z) / near4.W;
        var farPos = new Vector3(far4.X, far4.Y, far4.Z) / far4.W;
        var dir = farPos - nearPos;
        if (dir.LengthSquared() < 1e-8f)
        {
            return false;
        }

        origin = nearPos;
        direction = Vector3.Normalize(dir);
        return true;
    }

    private static float ClosestPointParamOnAxis(
        Vector3 rayOrigin, Vector3 rayDir, Vector3 axisOrigin, Vector3 axisDir)
    {
        var w0 = axisOrigin - rayOrigin;
        float a = Vector3.Dot(axisDir, axisDir);
        float b = Vector3.Dot(axisDir, rayDir);
        float c = Vector3.Dot(rayDir, rayDir);
        float d = Vector3.Dot(axisDir, w0);
        float e = Vector3.Dot(rayDir, w0);
        float denom = (a * c) - (b * b);
        if (MathF.Abs(denom) < 1e-6f)
        {
            return 0f;
        }

        return ((b * e) - (c * d)) / denom;
    }

    private static bool TryRayPlane(
        Vector3 rayOrigin, Vector3 rayDir, Vector3 planePoint, Vector3 planeNormal, out Vector3 hit)
    {
        float denom = Vector3.Dot(rayDir, planeNormal);
        if (MathF.Abs(denom) < 1e-5f)
        {
            hit = planePoint;
            return false;
        }

        float t = Vector3.Dot(planePoint - rayOrigin, planeNormal) / denom;
        hit = rayOrigin + (rayDir * t);
        return true;
    }

    private static float ComputeAngleAroundAxis(Vector3 v, Vector3 axis)
    {
        var helper = MathF.Abs(axis.Y) < 0.9f ? Vector3.UnitY : Vector3.UnitX;
        var tangent = Vector3.Normalize(Vector3.Cross(axis, helper));
        var bitangent = Vector3.Cross(axis, tangent);
        return MathF.Atan2(Vector3.Dot(v, bitangent), Vector3.Dot(v, tangent));
    }

    private static float NormalizeAngleDelta(float delta)
    {
        while (delta > MathF.PI) delta -= MathF.Tau;
        while (delta < -MathF.PI) delta += MathF.Tau;
        return delta;
    }

    private static float WrapDegrees(float deg)
    {
        deg %= 360f;
        return deg;
    }

    private static double Distance(Point a, Point b)
    {
        double dx = a.X - b.X;
        double dy = a.Y - b.Y;
        return Math.Sqrt((dx * dx) + (dy * dy));
    }

    private static double DistancePointToSegment(Point p, Point a, Point b)
    {
        double vx = b.X - a.X;
        double vy = b.Y - a.Y;
        double lenSq = (vx * vx) + (vy * vy);
        if (lenSq < 1e-6)
        {
            return Distance(p, a);
        }

        double t = Math.Clamp((((p.X - a.X) * vx) + ((p.Y - a.Y) * vy)) / lenSq, 0.0, 1.0);
        var proj = new Point(a.X + (t * vx), a.Y + (t * vy));
        return Distance(p, proj);
    }

    private static bool PointInTriangle(Point p, Point a, Point b, Point c)
    {
        static double Cross(Point o, Point u, Point v) =>
            ((u.X - o.X) * (v.Y - o.Y)) - ((u.Y - o.Y) * (v.X - o.X));

        double d1 = Cross(p, a, b);
        double d2 = Cross(p, b, c);
        double d3 = Cross(p, c, a);
        bool hasNeg = d1 < 0 || d2 < 0 || d3 < 0;
        bool hasPos = d1 > 0 || d2 > 0 || d3 > 0;
        return !(hasNeg && hasPos);
    }
}
