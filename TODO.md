# SeeD TODO

Roadmap, moved out of the top of Main.cpp. `[X]` done, `[O]` in progress, `[ ]` open.

## [X] 1. Shader Execution Reordering (SER)
https://devblogs.microsoft.com/directx/shader-execution-reordering/
- Target the EXISTING DXR pipeline. pathtracer.hlsl already has
 raygeneration/miss/closesthit/anyhit shaders + TraceRay/DispatchRays,
 so no DXR rewrite is needed.
- Use MaybeReorderThread to reorder by hit/material coherence AFTER
 TraceRay returns, to cut shading divergence (threads in a warp that
 hit different materials/closest-hit paths get regrouped).
- Biggest win is exactly this multi-material pipeline case.

## [X] 2. Opacity Micro Map (OMM)
https://github.com/NVIDIA-RTX/OMM
- Cutout already works in RT but is costly: it goes through the any-hit
 shaders in pathtracer.hlsl (alpha test in any-hit).
- OMM lets the RT cores skip most any-hit invocations (known-opaque /
 known-transparent micro-triangles), keeping any-hit only for the
 unknown border region.
- Touches the same RT shaders as SER -> implement alongside point 1.

## [X] 3. Simple terrain with Erosion
https://blog.runevision.com/2026/03/fast-and-gorgeous-erosion-filter.html
- GPU "terrain paint" pass: compute the base heightmap + erosion on the
 GPU and store the result into a final heightmap texture.
- Geometry: ONE clustered terrain grid mesh stored ONCE in mesh storage,
 instanced across a quadtree (the quadtree drives instance/LOD
 selection and per-node world extents). Think a clean mesh separation
 from the pixel shader and height deformation so we can swap the quadtree
 for a Concurent Binary Tree https://github.com/AnisB/large_cbt
- Deformation: displace vertices in the MESH SHADER by sampling the
 final heightmap at render time (no baked geometry, no duplicated
 storage per node).
- The terrain will be an ECS component. The base heightmap (before erosion)
 will be computed from an initial map plus some additionnal brushes, also
 ECS components with a local heightmap texture that will be blended into
 the base heightmap via a compute shader.
- The brushes will be painted in the editor, and the terrain will be updated
 in real time when a toggle is set to true on the terrain component.
- Once the terrain is finalized, the toggle will be set to false and the
 terrain will be baked into a final heightmap texture.

## [X] 4. Reduce mesh storage and vertex strides  (FULL commit, no fallback)
- Meshlet indices on 8 bits.
- Vertex positions on 16 bits, LOCAL to the cluster center: store a
 per-cluster center + extent/scale and reconstruct world/local pos in
 the mesh shader (adjust the vertex fetch accordingly).
- This is foundational: terrain (3) and skinning (6) build on it.
- WATCH: GPU culling has a latent empty-LOD bug (far instances vanish if
 the selected LOD has 0 meshlets) -- re-check culling after changing
 the meshlet/cluster format.

## [X] 5. Project file
- Simple .txt format (like the existing .seed / UILayout.txt files).
- Stores: asset directory, scene to load, and window/render settings.

## [ ] 6. Mesh skinning feature
- PREREQUISITE: Assimp bone-list loading must be done first (see point 7
 dependency: bones come from asset loading).
- Approach: duplicate the mesh per skinned instance; a compute shader
 reads the ORIGINAL mesh and writes the transformed (skinned) copy.

## [ ] 7. Simple animation system
- Bone list comes from Assimp asset loading.
- Feeds the bone matrices consumed by the skinning compute shader (6).

## [X] 8. Jolt integration with ECS
- ECS components: rigidbody, collisionmesh, constraint.
- System A: initializes Jolt bodies/constraints from the ECS components.
- System B: reads transforms back from Jolt and writes them into the ECS
 each frame.
- Physic.h: RigidBody / CollisionShape / Constraint / PhysicsBody, plus Vehicle + Wheel
 (wheeled cars, wheel child Transforms are written back from the simulation)

## [X] 9. Execute pass command buffers as soon as they are ready, in the correct
order -- WITHOUT locking a dedicated thread just to do the submission.

## [O] 10. DLSS parameters UI: model, quality.
Changing quality is craching
- UI done (Editor.h), quality change is deferred to Renderer::ApplyPendingViewChange
  (Flush, release the NGX feature, views Off/On).
- fixed: the scene vanished after a quality change. The assets were still loaded; the rebuilt
  views only uploaded the dirty instances into their new buffer (DirtyTrackingStructuredBuffer::Upload).
- no check on the creation of the reservoir buffers (giReservoir CreateBuffer in
  Renderer.h, resolution.x * resolution.y entries): crashes on Ultra Quality, maybe the
  buffer is too big ?

## [X] 11. GBuffer draw calls (ExecuteIndirect) must be able to run different
shaders -- at least one with early-Z and one without -- so cutout works
in the GBuffer (mirrors the RT cutout handling).

## [X] 12. Do a better component metadata parsing
for the moment it´s only getting components in world.h, but it should
be able to parse any header file and get all the components in it.
- GenerateComponentMetaData() (ComponentMetaTypes.h) walks EVERY .h of SeeD\src, so a
  component can live next to the system that owns it. ComponentMetaData.h is now
  included from Main.cpp (after the last header) instead of from World.h.
- the field scan follows brace depth, so a nested enum/struct no longer truncates the
  member list (State had NO members, and trailing fields were being dropped silently)
- members carry their exact sizeof, components their alignof: VerifyKnownComponents can
  now prove the table covers the whole struct, and Load stops guessing sizes from the
  next member's offset

## [ ] 13. Particule system that will be able to feed some atmospheric scattering
data in the froxels (via simple spheres at first)

## [ ] 14. texture importer does not work correctly when texture is not 32bits and pow2

## [X] 15. deal with this comment in renderer.h :
// Path registration only (no entity, no bucket) for the other built-in mesh-shader variants.....
- obsolete: the comment is gone from Renderer.h

## [X] 16. All task scheduling allocates a lot.
See to recreate the scheduling only when not the same as the previous frame.
- Engine::BuildSchedule builds the frame graph once and RUN() re-runs it; it is rebuilt only
  when Engine::ScheduleKey (the ECS system count, the albedo fallback) changes
- no more subflows (Taskflow clears and re-emplaces them every run): world, renderer and each
  view are persistent tf::Taskflow modules (composed_of), Schedule functions take a FlowBuilder&
- per-frame work that lived in Schedule bodies is now a task (World::FrameStart,
  Renderer::BeginFrame, MainView::PrepareFrameQueries); per-frame loop ranges go through std::ref
- still allocating per frame: Taskflow's for_each_index spawns its workers' async tasks at run
  time (TF_ENABLE_TASK_POOL would recycle them), and executor.run creates a topology

## [X] 17. rework MeshData to store compressed vertices to avoid Pack vertices each loading.
- PackMeshVertices (GPU.h) runs once at import, from MeshLoader::Process; MeshData and the
  .mesh file carry VertexPacked + the AABB, so GetOrCreate is a straight upload
- .mesh gained a magic + version : an entry from an older build is refused with a message
  instead of being read as garbage (delete the project cache folder and re-import)

## [ ] 18. add default values ins component metadata, and use them when the component is created
and to reset the component to default values (in global or one component at a time)

## [X] 19. rework omm resources (in a new struct with 2 entries for high and low ?)
maybe even drop the low res omm. Put all in 1 function (formating / cleaning code)
- dropped the low-res omm: only the LOD0 BLAS carries one now
- GPU resources moved into Mesh::OMM (array / indices / inputs / indexFormat / textureHash)
- OMMData flattened (no more LOD sections), sidecar bumped to version 2
- one bake function (OMMBake::BakeAndWrite) and one build function (BuildOMMArray)

## [ ] 20. avoid multiple upload() per frame for StructuredUploadBuffer. They can flag as dirty once
and only upload once per frame. (see StructuredUploadBuffer::Upload() )

## [ ] 21. add gpu profile for tracy : tracy gpu zone with multithreaded command buffer recording is not working well.
it create a lane per thread that did the recording... not nice

## [X] 22. add a validation and conversion function to convert old version of the world to the new one
(for example if a component is removed or added) and add a UI function to start the conversion
- not needed as a separate tool: the current loading system can take a slow path to load a
  previous version of the world file, so an old world is converted by simply resaving it.

## [ ] 23. better resource transition. always return to the comon state after a pass ?
since this is the end of a commandlist for each pass, the transition event should not degrade the performance.

## [ ] 24. DLSS hit distance for reflections are not working correctly. reflection are blurry when moving.

## [X] 25. shader picker for Components::Shader: let the user pick a .hlsl file, scan it for the
#pragma <stage> <PublicName> <entry...> lines it declares (the same convention the shader
compiler itself parses in Loading.h), and pick one of the found variations to fill the
Shader entity's path field, instead of typing the "path|entry" string by hand.
- ShaderLoader::ParsePragma/ListVariations (Loading.h) read the pragmas; Parse() now
  uses the same reader, so the picker can only offer what the compiler would find
- Components::ShaderPropertyDraw (UI.h) is the file + variation combo pair

## [X] 26. add feature validation for DMA/GPUUpload: check if the GPU supports it, and if not, fall back to CPU upload.
- GPU::features.gpuUploadHeap comes from OPTIONS16.GPUUploadHeapSupported (needs ReBAR);
  Resource::CreateBuffer(upload) picks GPU_UPLOAD or plain UPLOAD from it, with the
  initial state each heap requires (COMMON vs GENERIC_READ).

## [ ] 27. do a smater system to check cpu and gpu struct sizes and alignments. (structs.h)

## [X] 28. PSO render target formats were guessed from PS reflection (a float4 output always became
R32G32B32A32_FLOAT) and did not match the textures they are bound to.
- ShaderLoader reads `SV_TargetN; // DXGI_FORMAT_xxx` (declared before the #pragma) and the
  declared format wins over the reflected one; meshCommon.hlsli and debug.hlsl are annotated
  (debug lines draw into 'lighted': R16G16B16A16_FLOAT, was R32G32B32A32_FLOAT).
- the stage branches are one table (ShaderLoader::stages + BuildVariation).
- Debug builds check the bound targets (SetupView) against the PSO formats in SetGraphic and
  log + assert once per shader, instead of waiting for D3D12 ERROR #613 on an executed draw.
- still true: resources bound as RTs must be created as render targets (ViewTexture::RenderTarget).

## [ ] 29. Build SeeD with /arch:AVX2 (SeeD.vcxproj EnableEnhancedInstructionSet, currently SSE2).
Jolt.lib is built AVX2 and its Jolt.cmake marks /arch:AVX2 PUBLIC, so SeeD should match.
Tried 2026-10-25 and reverted: asset loading broke. Likely cause: under AVX hlslpp stores
float4x4 & co. as __m256, which changes size/alignment/padding, so code that hashes or
serializes raw struct bytes (asset ids, .seed files) sees different or stale bits.
Find and fix those byte-level hashes first. HLSL_Extension.h already avoids the
SSE-only f32_128_N members, so it compiles under both.

## [ ] 30. move haze pass from gbuffers to it own pass

## [ ] 31. Shrink the mesh Vertex from 24 to 16 bytes (for heavy-mesh scenes; no gain on the RC track,
which is not bandwidth bound -- measure on a heavy scene before/after).
- uv: float2 -> UNORM16x2 local to a per-mesh UV bounds (like packedPos vs the mesh AABB).
  Not half floats: they lose precision on large tiling UVs.
- normal + tangent in ONE uint: e.g. 2x10-bit octahedral normal + quantized tangent angle
  around the normal (handedness already lives in packedPos' 4th SNORM16).
- Touches: importer, .mesh cache version (re-bake), GPU.h VertexPacked, structs.hlsl Vertex,
  mesh.hlsl, RT hit decode (GetRTSurface) and the visibility-buffer resolve (GetVisibilityHit).
- BLAS memory is unchanged (driver keeps its own position copy); gains are VRAM + vertex fetch.
- Already octahedral elsewhere: Vertex normal/tangent, GIReservoirCompressed.hitNormal. The
  GBuffer normal stays RGBA16F: it is DLSS-RR's normal input with roughness packed in .w.

## [ ] 32. GameBuild: a shipping configuration with every editor feature stripped out.
- a GAME_BUILD define (own vcxproj configuration) that compiles out Editor.h, EditorState,
  EditorView, the editor windows, gizmos, PropertyDraw functions, the shader hot reload,
  the asset importers (ship the baked cache only) and the editor-only GPU buffers
  (EditorContext, debug draw, selection).
- keep EditorWindow and GameWindow separate for that reason: game windows (HUD, menus)
  ship, editor windows don't.
- start the startup scene in play mode, no editor camera.

## [X] 33. USD importer next to the assimp one.
- Every import goes through one ImportedScene (SceneImport.h, SeeD's conventions): ImportAssimp.h
  and ImportUSD.h read into it, SceneBuilder makes the entities. assimp keeps its convention flags:
  they run before it triangulates, so moving them would change the FBX diagonals.
- USD reads through LightUSD v1.0.0 (ex TinyUSDZ), its "next" core only, built from
  Third\LightUSD.vcxproj; no Tydra. Transforms, meshes (GeomSubsets), UsdPreviewSurface,
  sphere/distant lights (Blender 5.4's writer factors), cameras.
- Checked: assimp path bit-identical .seed/.mesh/albedo vs before; Cornell box USD vs glTF captures
  within noise; usda/usdc/usdz give the same scene.
- Materials: the MaterialX OpenPBR shader Blender writes (inputs = Material fields in snake_case,
  through the reflection table; images found at the end of its node graph), else UsdPreviewSurface.
- Every mesh optimisation is meshoptimizer's, in MeshLoader::Process (weld, vertex cache, fetch);
  assimp only triangulates.
- Calibration captures every scene from glTF and USD; both score the same (velvet ball included).
- Open: subdivision surfaces come in as their cage; PointInstancer, DomeLight, rect and disk lights
  are skipped; MaterialX graphs other than OpenPBR (Blender's non-Principled BSDFs) are not read;
  the RC car model dialog still lists FBX/glTF only.

## [ ] 34. Classroom calibration: explain the gap (SeeD ~0.36x direct, ~0.55x full, glTF = USD).
- Scene: make_classroom_scene.py converts Blender's Classroom demo (Principled on baked textures,
  sphere lights), Tools\Calibration\README.md. Both formats score the same, so it is the renderer.
- Lamps: 0.18 m sphere lights poking out of 0.19 m shades. Shadow rays now aim at the sphere's near
  side (raytracingCommon.hlsl GetLightData), not a disk through its centre (ceiling was black);
  the ceiling is now brighter than Cycles: compare the sampling against Cycles' sphere sampling.
- Direct-only: Cycles counts the emissive lamp shades as light (mesh lights); check whether SeeD's
  directOnly samples emissive meshes at all.
- Chrome chair frames (smooth metal) ~2-4x too bright, also in direct: in Cycles' 0-bounce render
  they only show light highlights; check what SeeD's directOnly adds to smooth specular.
- Walls/back of the room darker than Cycles.

## [O] 35. NEE-AT (light sampling that learns which lights matter)
https://github.com/NVIDIA-RTX/RTXPT (our own version of its algorithm, not a port)
- [X] Test scene: many_lights in Tools\Calibration, with a noise score before DLSS.
- [X] One list for analytic lights and triangles, weighed by power (lightList.hlsl).
- [X] Follow a light between frames (this frame's index -> last frame's): instances and lights change slots.
- [X] Per-pixel feedback: the light that reached the pixel, blended with the power to weigh the lights.
- [X] Per-tile light lists built from the reprojected feedback, for the primary hit.
- [X] The same tiles for the first hit of the SHARC update paths (the tiles are now built in LightingProbes).
- Baseline, 2026-12-27, RTX 4050 Laptop, 742x418, 1 spp, average of 3 glTF runs and 1 USD run:
  relMSE before DLSS 24.7 direct, 4.1 full; lighting 1.83 ms direct, 1.84 ms full (min), emissiveTriangles 0.05 ms.
- With the single list: 33.6 direct, 4.9 full; lighting 1.87 ms direct. Worse on purpose-built ground: the sealed
  room holds 90% of the point lights' power but 81% of their count, and the old sampler picked them evenly
  (equal weights give the old noise back).
- With the feedback: 6.1 direct, 1.05 full; lighting 1.96 ms direct, lightList 0.07 ms. Shuffling the list every
  frame changes nothing; without following the lights it goes up to 9 (triangles) and 18 (points).
- With the tile lists: 2.8 direct, 0.68 full; lighting 2.00 ms direct, lightList 0.10 ms. Fewer candidates are
  better now (4 instead of 8): they are compared unshadowed, which drowns what the tiles know of the shadows.
  Not fewer than 4: 2 is noisier on Cricket Hollow, 1 explodes.
- Tiles in the SHARC update, 2026-12-31, RTX 4080, many_lights full, variance of the cache between runs (32 frames
  window): direct light alone -27%, whole cache -9% (0.0067 -> 0.0062), final image unchanged, probes +0.005 ms.
  Tiles for the later bounces too (hit projected on the screen, depth and facing tested): -20%, final image
  unchanged. Tried, not kept: most of the cache's noise is not in the light picks.
- SHARCAccumulationFrameNum is what sets the response, 2026-12-31, many_lights, all lights off, indirect light left in
  the image (share of the lit image, about 60% at the switch) after 250 / 500 frames, and moving camera (cameraSpeed 0.02,
  120 frames: block error against the path tracer without the cache / noise after DLSS):
  128: 32% / 17%, 5.8% / 2.9%.  64: 20% / 7%, 4.7% / 2.7%.  32: 8% / 1%, 2.7% / 2.2%.  16: 2% / 0%, 2.4% / 1.7%.
  Moving in classroom, the four windows can't be told apart (7.1 to 7.3% error, 5.6% of it the reference's own noise).
  Still camera, change per frame after DLSS: 0.25% from 128 to 32, 0.28% at 16. The fade is 3 to 4 times longer than
  the window because the cache feeds itself through the later bounces. No GPU cost either way.
  Default 32 since (was 128). Calibration scores are the same at both, glTF and USD, except classroom's first capture
  after launch: brighter, so closer to Cycles, and more so at 128 (0.6 to 1.2 stops, against 0.9 to 1.2 at 32). From
  the second capture on both read 1.15 (glTF) and 1.28 stops (USD): those are the numbers to trust.
- The mean must stay where it is: 1.04 direct, 1.05 full. That offset is not the sampler's: cornell, with its
  single bulb, reads 1.045 too (against Blender 5.3).

## [X] 36. One average value per material at ray hits (no texture fetch at ray hits).
- `rayHitTextures` in the Rendering window, saved in the project. Off: the RT shaders are compiled with
  RT_MATERIAL_AVERAGES and a hit reads its material's packed averages instead of the textures.
- A texture's average is computed once, the first time it is loaded, and kept in its .texver (TextureAverage).
- Gain measured 2026-12-30: 0.11 ms of a 7.76 ms GPU frame, same image within noise (RTX 4080, 4K, DLSS Ultra
  Performance, Cricket Hollow park). It has to be compiled out: a runtime branch gave 0.07 of the 0.18 ms that
  skipping every fetch gave in a first test.
- Known loss: sharp reflections of textured surfaces, emission textures (hence even emitters, see CLAUDE.md).
- The alpha test keeps its texture: a leaf's outline is inside its triangles.
