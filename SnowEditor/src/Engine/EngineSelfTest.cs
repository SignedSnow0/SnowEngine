using System.Diagnostics;
using System.Numerics;
using SnowEditor.Engine.Interop;

namespace SnowEditor.Engine;

internal static class EngineSelfTest
{
    public static int Run(string? sourceProjectToCopy, string? sourceModelToImport, bool enableValidation = false)
    {
        Console.WriteLine($"=== SnowEditor Headless Integration Self-Test (validation={enableValidation}) ===");

        var tempRoot = Path.Combine(Path.GetTempPath(), "SnowEditorSelfTest_" + Guid.NewGuid().ToString("N")[..8]);
        Directory.CreateDirectory(tempRoot);

        try
        {
            var paths = EditorPaths.Resolve();
            using var host = new EngineHost(paths, enableValidation: enableValidation);
            var service = new EditorEngineService(host);

            int nativeLogsReceived = 0;
            int validationErrors = 0;
            host.LogMessage += msg =>
            {
                if (msg.Contains("[Engine]", StringComparison.Ordinal))
                {
                    Interlocked.Increment(ref nativeLogsReceived);
                }

                if (msg.Contains("[Validation Layer]:", StringComparison.Ordinal) &&
                    !msg.Contains("loader_get_json", StringComparison.Ordinal))
                {
                    Interlocked.Increment(ref validationErrors);
                    Console.Error.WriteLine($"[VALIDATION ERROR] {msg}");
                }
            };

            var ready = new ManualResetEventSlim(false);
            host.StateChanged += () =>
            {
                if (host.State is EngineState.Running or EngineState.Faulted)
                {
                    ready.Set();
                }
            };

            host.Start(640, 360);
            if (!ready.Wait(TimeSpan.FromSeconds(30)) || host.State != EngineState.Running)
            {
                Console.Error.WriteLine($"FAIL: Engine failed to start. State={host.State}, Status={host.StatusMessage}");
                return 1;
            }
            Console.WriteLine($"[PASS] Engine started ({host.Metrics.Width}x{host.Metrics.Height}, Backend={host.Metrics.BackendName})");

            // 1. Test loading a temporary copy of TestProject
            if (!string.IsNullOrWhiteSpace(sourceProjectToCopy) && Directory.Exists(sourceProjectToCopy))
            {
                var projCopy = Path.Combine(tempRoot, "TestProjectCopy");
                CopyDirectory(sourceProjectToCopy, projCopy);

                Assert(service.LoadProjectAsync(projCopy).GetAwaiter().GetResult(), "LoadProjectAsync(TestProjectCopy)");
                var projInfo = service.GetProjectInfoAsync().GetAwaiter().GetResult();
                Assert(projInfo.HasProject && projInfo.Name == "TestProject", $"ProjectInfo expected TestProject, got {projInfo.Name}");
                Console.WriteLine($"[PASS] Loaded project '{projInfo.Name}' with {projInfo.SceneCount} scene(s)");

                var entities = service.GetEntitiesAsync().GetAwaiter().GetResult();
                Assert(entities.Count >= 2, $"Expected >= 2 entities in TestProject, got {entities.Count}");
                var sword = entities.FirstOrDefault(e => e.Tag == "Sword");
                Assert(sword is not null, "Expected 'Sword' entity in TestProject");
                Console.WriteLine($"[PASS] Found {entities.Count} entities: {string.Join(", ", entities.Select(e => e.Tag))}");

                var details = service.GetEntityDetailsAsync(sword!.Id).GetAwaiter().GetResult();
                Assert(details is not null && details.Transform.HasValue, "Sword has Transform");
                Assert(details!.MaterialSlots.Count > 0, $"Sword has material slots (count={details.MaterialSlots.Count})");
                Console.WriteLine($"[PASS] Sword model has {details.MaterialSlots.Count} material slot(s), first='{details.MaterialSlots[0].Name}', albedoTex='{Path.GetFileName(details.MaterialSlots[0].AlbedoTexture)}'");

                var sponza = entities.FirstOrDefault(e => e.Tag == "Sponza");
                if (sponza is not null)
                {
                    var sw = Stopwatch.StartNew();
                    var sponzaDetails = service.GetEntityDetailsAsync(sponza.Id).GetAwaiter().GetResult();
                    sw.Stop();
                    Assert(sponzaDetails is not null && sponzaDetails.MaterialSlots.Count > 0, "Sponza has material slots");
                    Console.WriteLine($"[PASS] Sponza GetEntityDetailsAsync returned {sponzaDetails!.MaterialSlots.Count} material slot(s) in {sw.Elapsed.TotalMilliseconds:F2}ms");
                }

                // Mutate transform, visibility, add point light & spot light, tweak render settings, camera
                var newTransform = new TransformDto(new Vector3(1.5f, 2.5f, -3.5f), new Vector3(15f, 45f, 0f), new Vector3(2f, 2f, 2f));
                service.SetTransform(sword.Id, newTransform);
                service.SetEntityVisible(sword.Id, false);

                var pointId = service.CreateEntityAsync("TestPointLight", SnowEngineComponent.PointLight).GetAwaiter().GetResult();
                Assert(pointId.HasValue, "Create PointLight entity");
                service.SetPointLight(pointId!.Value, new PointLightDto(new Vector3(0, 5, 0), new Vector3(1f, 0.5f, 0.25f), 12f, 4.5f, 1.5f));

                var spotId = service.CreateEntityAsync("TestSpotLight", SnowEngineComponent.SpotLight).GetAwaiter().GetResult();
                Assert(spotId.HasValue, "Create SpotLight entity");
                service.SetSpotLight(spotId!.Value, new SpotLightDto(new Vector3(0, 8, 2), new Vector3(0, -1, 0), new Vector3(0.2f, 0.8f, 1f), 20f, 35f, 6f, 20f, 1.2f));

                var settings = service.GetRenderSettingsAsync().GetAwaiter().GetResult();
                var modifiedSettings = settings with { Exposure = 1.75f, BloomIntensity = 0.25f, DebugView = 2, ShadowSplitLambda = 0.8f };
                service.SetRenderSettings(modifiedSettings);

                service.OrbitCamera(15f, -5f);
                service.ZoomCamera(1.0f);

                // Create a material instance on Sword slot 0
                var slot0 = details.MaterialSlots[0];
                var instPath = service.CreateMaterialInstanceAsync(sword.Id, slot0.NodePath, slot0.SlotIndex, "SwordTestInst").GetAwaiter().GetResult();
                Assert(!string.IsNullOrWhiteSpace(instPath) && File.Exists(instPath), $"CreateMaterialInstance -> {instPath}");
                Console.WriteLine($"[PASS] Created material instance: {Path.GetFileName(instPath)}");

                // Wait for a couple frames and verify frame acquisition + performance stats
                Thread.Sleep(250);
                Assert(host.LatestCameraMatrices is not null, "LatestCameraMatrices populated");
                var perf = service.GetPerformanceStatsAsync().GetAwaiter().GetResult();
                Console.WriteLine($"[PASS] Performance stats polled: GPU wait={perf.GpuWaitMs:F2}ms, GlobalRender={perf.GlobalRenderMs:F2}ms, MainViewValid={perf.MainView.Valid}");

                // Multi-scene test
                var initialSceneCount = projInfo.SceneCount;
                var scene2Idx = service.CreateSceneAsync("Second Scene", activate: true).GetAwaiter().GetResult();
                Assert(scene2Idx.HasValue && scene2Idx.Value == initialSceneCount, $"Create new scene at index {initialSceneCount}");
                Assert(service.SetActiveSceneAsync(0).GetAwaiter().GetResult(), "Switch back to scene 0");

                // Save and reload round-trip verification
                Assert(service.SaveProjectAsync().GetAwaiter().GetResult(), "SaveProjectAsync");
                Assert(service.LoadProjectAsync(projCopy).GetAwaiter().GetResult(), "Reload saved TestProjectCopy");

                var reloadedEntities = service.GetEntitiesAsync().GetAwaiter().GetResult();
                var reloadedSword = reloadedEntities.FirstOrDefault(e => e.Tag == "Sword");
                Assert(reloadedSword is not null && !reloadedSword.Visible, "Sword visibility persisted across reload");
                var reloadedSwordDetails = service.GetEntityDetailsAsync(reloadedSword!.Id).GetAwaiter().GetResult()!;
                Assert(Vector3.Distance(reloadedSwordDetails.Transform!.Value.Position, newTransform.Position) < 0.01f, "Sword transform persisted");
                Assert(reloadedSwordDetails.MaterialSlots[0].IsInstance, "Sword material instance override persisted");

                var reloadedSettings = service.GetRenderSettingsAsync().GetAwaiter().GetResult();
                Assert(Math.Abs(reloadedSettings.Exposure - 1.75f) < 0.01f && reloadedSettings.DebugView == 2, "RenderSettings persisted");
                Assert(service.GetScenesAsync().GetAwaiter().GetResult().Count == initialSceneCount + 1, "Multi-scene count persisted");
                Console.WriteLine("[PASS] Full Save/Reload round-trip verified!");
            }

            // 2. Test creating a brand-new project + importing a raw source model
            var newProjDir = Path.Combine(tempRoot, "FreshProject");
            Assert(service.CreateProjectAsync(newProjDir, "FreshProject").GetAwaiter().GetResult(), "CreateProjectAsync");
            Assert(File.Exists(Path.Combine(newProjDir, ".snow", "project.yaml")), "Fresh project.yaml exists");

            // Verify entity hierarchy parenting, cycle rejection, duplication, unparenting, and persistence
            var parentId = service.CreateEntityAsync("HierarchyParent").GetAwaiter().GetResult();
            Assert(parentId.HasValue, "Create HierarchyParent");
            var childId = service.CreateEntityAsync("HierarchyChild", parentId: parentId).GetAwaiter().GetResult();
            Assert(childId.HasValue, "Create HierarchyChild under HierarchyParent");
            var grandChildId = service.CreateEntityAsync("HierarchyGrandChild", parentId: childId).GetAwaiter().GetResult();
            Assert(grandChildId.HasValue, "Create HierarchyGrandChild under HierarchyChild");

            Assert(!service.SetEntityParentAsync(parentId!.Value, grandChildId).GetAwaiter().GetResult(), "Reject cyclic parenting");

            var hierEntities = service.GetEntitiesAsync().GetAwaiter().GetResult();
            var childSnap = hierEntities.FirstOrDefault(e => e.Id == childId!.Value);
            var grandChildSnap = hierEntities.FirstOrDefault(e => e.Id == grandChildId!.Value);
            Assert(childSnap is not null && childSnap.ParentId == parentId, "Child reports parentId");
            Assert(grandChildSnap is not null && grandChildSnap.ParentId == childId, "GrandChild reports parentId");

            Assert(service.SaveProjectAsync().GetAwaiter().GetResult(), "Save FreshProject with hierarchy");
            Assert(service.LoadProjectAsync(newProjDir).GetAwaiter().GetResult(), "Reload FreshProject with hierarchy");
            var reloadedHier = service.GetEntitiesAsync().GetAwaiter().GetResult();
            var reloadedParent = reloadedHier.FirstOrDefault(e => e.Tag == "HierarchyParent");
            var reloadedChild = reloadedHier.FirstOrDefault(e => e.Tag == "HierarchyChild");
            var reloadedGrandChild = reloadedHier.FirstOrDefault(e => e.Tag == "HierarchyGrandChild");
            Assert(reloadedParent is not null && reloadedChild is not null && reloadedGrandChild is not null, "Hierarchy entities persisted");
            Assert(reloadedChild!.ParentId == reloadedParent!.Id && reloadedGrandChild!.ParentId == reloadedChild.Id, "Hierarchy parent links persisted");

            Assert(service.SetEntityParentAsync(reloadedGrandChild!.Id, null).GetAwaiter().GetResult(), "Unparent HierarchyGrandChild");
            var afterUnparent = service.GetEntitiesAsync().GetAwaiter().GetResult();
            Assert(afterUnparent.First(e => e.Id == reloadedGrandChild!.Id).ParentId is null, "Unparented entity reports null ParentId");
            Console.WriteLine("[PASS] Entity hierarchy parenting, cycle check, unparent, and persistence verified!");

            if (!string.IsNullOrWhiteSpace(sourceModelToImport) && File.Exists(sourceModelToImport))
            {
                var importedManifest = service.ImportModelAsync(sourceModelToImport, "ImportedMesh").GetAwaiter().GetResult();
                Assert(!string.IsNullOrWhiteSpace(importedManifest) && File.Exists(importedManifest), $"ImportModel -> {importedManifest}");
                var spawnedId = service.CreateModelEntityAsync(importedManifest!).GetAwaiter().GetResult();
                Assert(spawnedId.HasValue, "Spawn imported model manifest");
                Assert(service.SaveProjectAsync().GetAwaiter().GetResult(), "Save FreshProject");
                Console.WriteLine($"[PASS] Imported & spawned model into FreshProject: {Path.GetFileName(importedManifest)}");
            }

            // 3. Test GPU ray-query mouse picking (opaque, transparent, paused, hidden, sky miss)
            var pickSceneIdx = service.CreateSceneAsync("PickingTestScene", activate: true).GetAwaiter().GetResult();
            Assert(pickSceneIdx.HasValue, "Create PickingTestScene");

            var emptyPick = service.PickEntityAsync(0.5f, 0.5f).GetAwaiter().GetResult();
            Assert(!emptyPick.Hit && emptyPick.EntityId is null, "Pick on empty scene misses");

            var cubeObjPath = Path.Combine(tempRoot, "pick_cube.obj");
            File.WriteAllText(cubeObjPath,
                """
                # Unit cube centered at origin (CCW outward faces)
                v -1 -1  1
                v  1 -1  1
                v  1  1  1
                v -1  1  1
                v -1 -1 -1
                v  1 -1 -1
                v  1  1 -1
                v -1  1 -1
                f 1 2 3
                f 1 3 4
                f 2 6 7
                f 2 7 3
                f 6 5 8
                f 6 8 7
                f 5 1 4
                f 5 4 8
                f 4 3 7
                f 4 7 8
                f 5 6 2
                f 5 2 1
                """);

            var cubeManifest = service.ImportModelAsync(cubeObjPath, "PickCube").GetAwaiter().GetResult();
            Assert(!string.IsNullOrWhiteSpace(cubeManifest) && File.Exists(cubeManifest), "Import PickCube OBJ");
            var cubeId = service.CreateModelEntityAsync(cubeManifest!, "PickCube").GetAwaiter().GetResult();
            Assert(cubeId.HasValue, "Spawn PickCube entity");

            service.ResetCamera();
            service.FocusCamera(Vector3.Zero, 6.0f);

            var opaquePick = service.PickEntityAsync(0.5f, 0.5f).GetAwaiter().GetResult();
            Assert(opaquePick.Hit && opaquePick.EntityId == cubeId!.Value,
                $"Expected opaque pick hit on cube {cubeId}, got Hit={opaquePick.Hit}, EntityId={opaquePick.EntityId}");
            Assert(opaquePick.Distance > 4.0f && opaquePick.Distance < 5.0f,
                $"Expected front-face hit distance in (4.0, 5.0), got {opaquePick.Distance}");
            Assert(MathF.Abs(opaquePick.WorldPosition.X) <= 1.05f &&
                   MathF.Abs(opaquePick.WorldPosition.Y) <= 1.05f &&
                   MathF.Abs(opaquePick.WorldPosition.Z) <= 1.05f,
                $"Expected hit world position on unit cube, got {opaquePick.WorldPosition}");

            var skyPick = service.PickEntityAsync(0.02f, 0.02f).GetAwaiter().GetResult();
            Assert(!skyPick.Hit && skyPick.EntityId is null, "Pick on sky corner misses");

            var oobPick = service.PickEntityAsync(-0.5f, 1.5f).GetAwaiter().GetResult();
            Assert(!oobPick.Hit && oobPick.EntityId is null, "Out-of-bounds pick misses gracefully");

            // Picking while paused must still work
            host.SetPaused(true);
            var pausedPick = service.PickEntityAsync(0.5f, 0.5f).GetAwaiter().GetResult();
            Assert(pausedPick.Hit && pausedPick.EntityId == cubeId!.Value, "Pick succeeds while viewport is paused");
            host.SetPaused(false);

            // Transparent (AlphaMode::Blend) mesh must also be pickable
            var cubeDetails = service.GetEntityDetailsAsync(cubeId!.Value).GetAwaiter().GetResult();
            Assert(cubeDetails is not null && cubeDetails.MaterialSlots.Count > 0, "PickCube has material slot");
            var cubeSlot = cubeDetails!.MaterialSlots[0];
            service.SetEntityMaterialSettings(
                cubeId.Value,
                cubeSlot.NodePath,
                cubeSlot.SlotIndex,
                cubeSlot.Settings with { AlphaMode = 2, Opacity = 0.5f },
                saveToDisk: false);

            var transparentPick = service.PickEntityAsync(0.5f, 0.5f).GetAwaiter().GetResult();
            Assert(transparentPick.Hit && transparentPick.EntityId == cubeId.Value,
                $"Expected transparent pick hit on cube {cubeId}, got Hit={transparentPick.Hit}, EntityId={transparentPick.EntityId}");

            // Hidden entity must not be picked
            service.SetEntityVisible(cubeId.Value, false);
            var hiddenPick = service.PickEntityAsync(0.5f, 0.5f).GetAwaiter().GetResult();
            Assert(!hiddenPick.Hit && hiddenPick.EntityId is null, "Hidden entity is not picked");

            Console.WriteLine($"[PASS] GPU ray-query mouse picking verified (opaque hit dist={opaquePick.Distance:F2} at {opaquePick.WorldPosition}, transparent hit, paused hit, hidden/sky miss)");

            // Verify native frame readback
            bool gotFrame = false;
            for (int i = 0; i < 40 && !gotFrame; i++)
            {
                if (host.TryAcquireFrame(out var lease) && lease is not null)
                {
                    using (lease)
                    {
                        gotFrame = lease.Width > 0 && lease.Height > 0;
                    }
                }
                else
                {
                    Thread.Sleep(25);
                }
            }
            Assert(gotFrame, "Acquired live RGBA8 frame from Vulkan readback");
            Assert(validationErrors == 0, $"Expected 0 Vulkan validation errors, got {validationErrors}");
            Console.WriteLine($"[PASS] Live Vulkan frame readback verified (native engine logs captured: {nativeLogsReceived}, validation errors: {validationErrors})");

            Console.WriteLine("=== ALL SELF-TESTS PASSED ===");
            return 0;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"FAIL: {ex}");
            return 1;
        }
        finally
        {
            try
            {
                if (Directory.Exists(tempRoot))
                {
                    Directory.Delete(tempRoot, recursive: true);
                }
            }
            catch
            {
                // Ignore temp cleanup errors.
            }
        }
    }

    private static void Assert(bool condition, string message)
    {
        if (!condition)
        {
            throw new InvalidOperationException("Assertion failed: " + message);
        }
    }

    private static void CopyDirectory(string sourceDir, string destDir)
    {
        Directory.CreateDirectory(destDir);
        foreach (var file in Directory.GetFiles(sourceDir))
        {
            File.Copy(file, Path.Combine(destDir, Path.GetFileName(file)), overwrite: true);
        }

        foreach (var sub in Directory.GetDirectories(sourceDir))
        {
            CopyDirectory(sub, Path.Combine(destDir, Path.GetFileName(sub)));
        }
    }
}
