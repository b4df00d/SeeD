#pragma once

// Every external header SeeD uses (Windows, std, D3D12 and the libraries in Third\), in one place and
// before any engine code. Main.cpp includes it first; engine headers include only engine headers,
// except the ones that also compile on their own in a test harness (String.h, ComponentMetaTypes.h,
// RCBuggyKinematics.h, ImageWriter.h), which keep the std headers they use.
// Order matters where noted.

// SeeD always compiled with these off without saying so: Tracy's sources disable them and never
// restore them (TracySystem.cpp 4996, TracySocket.cpp 4244/4267), and TracyClient.cpp used to be
// included first in Main.cpp. Now explicit. 4996: strcpy & co, 4244/4267: narrowing conversions.
#pragma warning(disable: 4996 4244 4267)

// ---------------- Windows ----------------
// NOMINMAX: no min/max macros (they break hlslpp, taskflow and Jolt). SeeD always built this way
// without saying so: TracyClient.cpp, included first, defined NOMINMAX before the first windows.h.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <WinUser.h>
#include <Shellapi.h>
#include <io.h>
#include <fcntl.h>
#include <time.h>
#include <wincodec.h>
// Game controllers: XInput for Xbox pads, HID for everything else (IO.h, Joystick.h)
#include <Xinput.h>
#include <hidsdi.h>
#include <hidusage.h>
#pragma comment(lib, "Xinput.lib")
#pragma comment(lib, "hid.lib")

// ---------------- math ----------------
#include "../../Third/hlslpp-master/include/hlsl++.h"

// ---------------- std ----------------
#include <algorithm>
#include <atomic>
#include <bitset>
#include <cassert>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <concepts>
#include <cstdarg>
#include <deque>
#include <queue>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <ostream>
#include <random>
#include <sstream>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// ---------------- profiling ----------------
// TracyClient.cpp (the implementation) is compiled with these same defines in Tracy.cpp.
// Deploy builds (the shipped game) have no profiler : no listening socket, ZoneScoped compiles out.
// System tracing is on: run SeeD as administrator and Tracy's "CPU data" shows one row per core with
// the thread running on it (named by TracyWorkerNames, SysCommonIncludes.h). Not elevated, it stays off silently.
// QPC timer: with the default cycle counter, the kernel's context switches land outside the frames.
#ifndef SEED_DEPLOY
#define TRACY_ENABLE
#endif
#define TRACY_ON_DEMAND
#define TRACY_TIMER_QPC
#include "../../Third/tracy-master/public/tracy/Tracy.hpp"

// ---------------- ImGui ----------------
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx12.h"
#include "../../Third/ImGuizmo-master/ImGuizmo.h"

// ---------------- D3D12 ----------------
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#include <d3d12.h>
#include <d3d12shader.h>
#include <dxgi1_4.h>
#include "D3d12sdklayers.h"
#include "../../Third/D3D12MemoryAllocator-master/include/D3D12MemAlloc.h"
// pix3.h only emits events when USE_PIX is defined before it (GPU.h / Renderer.h test it too).
// current version of pix and thread is not good ! do define No_Thread for pix to work
#ifndef SEED_DEPLOY // Deploy ships no WinPixEventRuntime.dll
#define USE_PIX
#endif
#ifdef USE_PIX
#include "pix3.h"
#endif

// ---------------- tasks ----------------
#include "../../Third/taskflow-master/taskflow/taskflow.hpp"
#include "../../Third/taskflow-master/taskflow/algorithm/for_each.hpp"

// ---------------- assets ----------------
#include "../../Third/DirectXTex-main/DirectXTex/DirectXTex.h"
#include <dstorage.h>
#include "../../Third/meshoptimizer-master/src/meshoptimizer.h"
#include "../../Third/assimp-master/include/assimp/Importer.hpp"
#include "../../Third/assimp-master/include/assimp/Exporter.hpp"
#include "../../Third/assimp-master/include/assimp/scene.h"
#include "../../Third/assimp-master/include/assimp/postprocess.h"
#include "../../Third/assimp-master/include/assimp/GltfMaterial.h"
#include "../../Third/omm-main/include/omm.hpp"
#include "../../Third/LightUSD-1.0.0/src/next/load-usd.hh"
#include "../../Third/LightUSD-1.0.0/src/next/stage/stage.hh"
#include "../../Third/LightUSD-1.0.0/src/next/eval/xform-eval.hh"
#include "../../Third/LightUSD-1.0.0/src/next/eval/attribute-eval.hh"
#include "../../Third/LightUSD-1.0.0/src/next/schema/usd-shade.hh"
#include "../../Third/LightUSD-1.0.0/src/next/schema/usd-lux.hh"
#include "../../Third/LightUSD-1.0.0/src/next/schema/usd-geom-camera.hh"
#pragma comment(lib, "dxcompiler.lib")
#include "../../Third/DirectXShaderCompiler-main/inc/dxcapi.h"

// ---------------- upscaling / downsampling ----------------
#include "ffx_api/ffx_api.hpp"
#include "ffx_api/dx12/ffx_api_dx12.hpp"
#include "FidelityFX/host/backends/dx12/ffx_dx12.h"
#include "FidelityFX/host/ffx_spd.h"
#include "nvsdk_ngx.h"
#include "nvsdk_ngx_helpers.h"
#include "nvsdk_ngx_helpers_dlssd.h"

// ---------------- Jolt ----------------
// SeeD builds with /fp:fast, and MSVC 19.52 /O2 /fp:fast miscompiles Jolt's SIMD sign-mask math:
// Quat::operator* flips term signs and returns a non-unit quaternion (trips the IsNormalized
// assert in MotionProperties::GetInverseInertiaForRotation, Release only). Precise semantics for
// every Jolt inline function fixes it, even when inlined into /fp:fast SeeD code. Jolt.lib itself
// is built /fp:precise for the same reason (Build/CMakeLists.txt).
#pragma float_control(precise, on, push)

#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/FPException.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/MotionType.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/PhysicsStepListener.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/SimShapeFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#ifdef JPH_DEBUG_RENDERER
#include <Jolt/Renderer/DebugRendererSimple.h>
#endif

#pragma float_control(pop)
