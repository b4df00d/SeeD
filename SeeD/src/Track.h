#pragma once

// RC track generator: a port of the Blender add-on Tools/TrackBuilder/rc_track_builder.py.
//
//  - Components::Track holds EVERYTHING about a track: the clicked centerline points, the jumps,
//    every generation setting and the material handles. A track is one entity, and one .seed
//    (File > Save prefab on it pulls the materials and their textures along through the handles).
//  - Systems::TrackBuilder regenerates the geometry whenever the component changes (debounced):
//    carpet strips, borders or shared cell walls, curbs or marker discs, start line, jumps. Each piece
//    is a TRANSIENT child entity of the track (Instance + static mesh collider), never saved: a
//    loaded track rebuilds itself. A transient StartLine child feeds the lap timer (LapTimer.h).
//  - TrackEditorWindow: a top-down 2D editor (draw, move, insert and delete points, place jumps).
//
// Coordinates: the generator works in 2D on the track entity's LOCAL ground plane. 2D (x, y) is
// local (x, z) and the height is local y. Seen from above with x to the right and z up the screen
// (SeeD is left-handed, Y up), "left of the travel direction" is the usual (-t.y, t.x).
//
// Not ported from the add-on (Blender-only or not needed here): the Bezier centerline (points are a
// polyline, the auto-rounded corners do the work), the max-verts-per-mesh splitting (meshlets do it),
// the checkpoint empties, the reference image, the gym, the glTF export.


#define TRACK_MAX_POINTS 128
#define TRACK_MAX_JUMPS 16
#define TRACK_MAX_REMOVED_WALLS 64

namespace Components
{
    // One field per line: the metadata generator parses this.
    struct Track : ComponentBase<Track>
    {
        // ---- centerline: the clicked points, track local XZ, metres
        uint pointCount = 0; // @hidden
        float pointX[TRACK_MAX_POINTS] = {}; // @hidden
        float pointZ[TRACK_MAX_POINTS] = {}; // @hidden
        float pointWidth[TRACK_MAX_POINTS] = {};     // road width multiplier at that point, 1 = trackWidth @hidden
        bool closed = false;                            // loops back to the first point (left open while drawing)
        // ---- road @group(Road)
        float trackWidth = 2.0f; // @drag(0.01, 0.3, 20) @format(%.2f m)
        bool autoCorners = true;                       // round every clicked corner so the road never folds
        float cornerRadius = 1.0f;                     // min centerline radius, raised to half width + border + clearance @drag(0.01, 0.1, 50) @format(%.2f m)
        float step = 0.25f;                             // sample step along the centerline @drag(0.005, 0.05, 2) @format(%.3f m)
        float uvTile = 1.0f;                           // metres per UV tile @drag(0.01, 0.01, 20) @format(%.2f m)
        float sectionLength = 10.0f;                    // road / border meshes are cut every sectionLength metres @drag(0.1, 1, 100) @format(%.1f m)
        // ---- borders and walls @group(Borders and walls)
        uint borderType = 0;                        // @enum(Batten, Rope, None)
        float borderWidth = 0.05f; // @drag(0.001, 0.005, 1) @format(%.3f m)
        float borderHeight = 0.05f; // @drag(0.001, 0.005, 1) @format(%.3f m)
        uint wallMode = 1;                          // Follow road: a border on both road edges. Shared cells: flood fill around the track, walls on the outer limit and shared walls where different parts of the track meet @enum(Follow road, Shared cells)
        float wallDistance = 0.5f;                     // shared cells: max free space between road edge and wall @drag(0.01, 0, 10) @format(%.2f m) @showIf(wallMode==1)
        float wallAngle = 120.0f;                        // shared cells: degrees, bends turning more get a divider wall @drag(0.5, 60, 179) @format(%.1f deg) @showIf(wallMode==1)
        float wallResolution = 0.03f;                   // shared cells: flood fill grid cell size @drag(0.001, 0.005, 0.25) @format(%.3f m) @showIf(wallMode==1)
        uint wallSmooth = 4;                        // shared cells: smoothing passes on the wall lines @range(0, 50) @showIf(wallMode==1)
        float clearance = 0.05f;                        // extra gap required between neighbouring sections @drag(0.005, 0, 2) @format(%.3f m)
        // ---- curbs @group(Curbs, closed)
        bool curbs = true;
        uint curbStyle = 1;                         // @enum(Red/white stripes, Marker discs)
        float curbRadius = 2.5f;                       // corners tighter than this get an inner curb @drag(0.01, 0.2, 50) @format(%.2f m)
        float curbWidth = 0.25f; // @drag(0.005, 0.02, 2) @format(%.3f m) @showIf(curbStyle==0)
        float curbHeight = 0.012f; // @drag(0.001, 0.001, 0.2) @format(%.3f m) @showIf(curbStyle==0)
        float curbExtend = 0.4f; // @drag(0.01, 0, 10) @format(%.2f m)
        float curbStripe = 0.25f; // @drag(0.005, 0.02, 2) @format(%.3f m) @showIf(curbStyle==0)
        float curbOffset = 0.0f; // outer curb edge relative to the road edge (0 = flush, positive = sticks out) @drag(0.005, -1, 1) @format(%.3f m) @showIf(curbStyle==0)
        float discDiameter = 0.25f; // @drag(0.005, 0.05, 2) @format(%.3f m) @showIf(curbStyle==1)
        float discHeight = 0.018f; // @drag(0.001, 0.002, 0.2) @format(%.3f m) @showIf(curbStyle==1)
        float discTopDiameter = 0.025f; // @drag(0.001, 0.002, 0.5) @format(%.3f m) @showIf(curbStyle==1)
        float discGap = 0.0f; // edge-to-edge gap between neighbouring discs (0 = touching, negative = overlapping) @drag(0.005, -0.5, 1) @format(%.3f m) @showIf(curbStyle==1)
        float discOffset = 0.0f; // outer disc edge relative to the road edge (0 = flush, positive = sticks out) @drag(0.005, -1, 1) @format(%.3f m) @showIf(curbStyle==1)
        uint discSegments = 16; // @range(6, 64) @showIf(curbStyle==1)
        // ---- carpet area: strips of carpet laid side by side along local X, centred on the track's origin.
        //      They are the only ground (road material): the track is drawn inside them. @group(Carpet area)
        uint stripCount = 9; // @range(1, 64)
        float stripWidth = 2.0f; // @drag(0.01, 0.2, 10) @format(%.2f m)
        float stripLength = 30.0f; // @drag(0.1, 1, 200) @format(%.1f m)
        float seamTape = 0.05f;                         // width of the tape over each seam between two strips, 0 = none @drag(0.001, 0, 0.5) @format(%.3f m)
        // ---- start line, physics @group(Start line and physics, closed)
        bool startLine = true; // a white line at the first point, and the lap timer's gate
        bool colliders = true;
        float friction = 0.2f; // @drag(0.01, 0, 2) @format(%.2f)
        // ---- surface relief, on the road and the jumps, the same for a given seed @group(Surface, closed)
        uint surface = 0;                               // the car setup's surfaces: carpets ripple and their ramps wear unevenly, dirt gets potholes, bumps and eroded jumps @enum(Carpet, Astro turf, High-grip clay, Loose dirt, Dusty)
        uint surfaceSeed = 1; // @range(0, 9999)
        float surfaceResolution = 0.04f;                // grid spacing of the road and jumps when they have relief @drag(0.001, 0.01, 0.5) @format(%.3f m)
        float waviness = 0.006f;                        // height of the carpet ripples / ground undulations @drag(0.0002, 0, 0.1) @format(%.4f m)
        float wavinessLength = 0.6f;                    // their typical length @drag(0.01, 0.05, 20) @format(%.2f m)
        float potholes = 0.0f;                          // per 10 m of track @drag(0.1, 0, 200) @format(%.1f / 10 m) @showIf(surface>=2)
        float potholeDepth = 0.02f; // @drag(0.0005, 0, 0.2) @format(%.3f m) @showIf(surface>=2)
        float potholeSize = 0.25f;                      // diameter @drag(0.005, 0.02, 2) @format(%.3f m) @showIf(surface>=2)
        float bumps = 0.0f;                             // per 10 m of track @drag(0.1, 0, 200) @format(%.1f / 10 m) @showIf(surface>=2)
        float bumpHeight = 0.015f; // @drag(0.0005, 0, 0.2) @format(%.3f m) @showIf(surface>=2)
        float bumpSize = 0.4f;                          // diameter @drag(0.005, 0.02, 4) @format(%.3f m) @showIf(surface>=2)
        float cracks = 0.3f;                            // share of the ground in cracked patches, like dried mud @drag(0.01, 0, 1) @format(%.2f) @showIf(surface>=2)
        float crackDepth = 0.008f; // @drag(0.0005, 0, 0.1) @format(%.3f m) @showIf(surface>=2)
        float crackWidth = 0.015f;                      // never narrower than two grid cells @drag(0.001, 0.001, 0.2) @format(%.3f m) @showIf(surface>=2)
        float crackSpacing = 0.35f;                     // size of the cells between cracks @drag(0.005, 0.05, 5) @format(%.2f m) @showIf(surface>=2)
        float jumpWear = 0.004f;                         // depth of the worn spots, mostly at take-offs and landings: dirt erodes, carpet ramps get dents and warps @drag(0.0002, 0, 0.1) @format(%.4f m)
        float jumpWearSize = 0.6f;                      // size of a worn spot @drag(0.005, 0.02, 2) @format(%.3f m)
        // ---- jumps, placed on a segment of the centerline (from one clicked point to the next)
        uint jumpCount = 0; // @hidden
        uint jumpSegment[TRACK_MAX_JUMPS] = {};      // from point jumpSegment to the next one @hidden
        float jumpAlong[TRACK_MAX_JUMPS] = {};       // 0..1 along that segment @hidden
        float jumpDistance[TRACK_MAX_JUMPS] = {};    // legacy: metres along the whole centerline, < 0 once the track editor converted it @hidden
        float jumpOffset[TRACK_MAX_JUMPS] = {};      // metres to the left of the centerline @hidden
        uint jumpType[TRACK_MAX_JUMPS] = {};         // 0 tabletop, 1 kicker, 2 double, 3 bump, 4 whoops, 5 steps @hidden
        float jumpWidth[TRACK_MAX_JUMPS] = {};       // 0 = the road width at that point @hidden
        float jumpHeight[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpUpLength[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpTopLength[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpDownLength[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpGap[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpBumpLength[TRACK_MAX_JUMPS] = {}; // @hidden
        uint jumpBumpCount[TRACK_MAX_JUMPS] = {};    // whoops: bumps, steps: risers @hidden
        uint jumpSegments[TRACK_MAX_JUMPS] = {}; // @hidden
        bool jumpSmooth[TRACK_MAX_JUMPS] = {}; // @hidden
        bool jumpReverse[TRACK_MAX_JUMPS] = {}; // @hidden
        bool jumpTape[TRACK_MAX_JUMPS] = {}; // @hidden
        float jumpTapeWidth[TRACK_MAX_JUMPS] = {}; // @hidden
        // ---- shared cell walls removed by hand (2D editor): each point removes the wall nearest to it
        uint removedWallCount = 0; // @hidden
        float removedWallX[TRACK_MAX_REMOVED_WALLS] = {}; // @hidden
        float removedWallZ[TRACK_MAX_REMOVED_WALLS] = {}; // @hidden
        // ---- materials @group(Materials, closed)
        Handle<Material> roadMaterial;
        Handle<Material> borderMaterial;
        Handle<Material> ropeMaterial;
        Handle<Material> curbRedMaterial;
        Handle<Material> curbWhiteMaterial;
        Handle<Material> discMaterial;
        Handle<Material> tapeMaterial;
        // ---- names the generated mesh assets (Track<id>_<piece>), made unique per track by the builder
        uint trackId = 0; // @hidden
        // ---- lap checkpoints (Components::Checkpoint gates, LapTimer.h), every checkpointSpacing metres
        bool checkpoints = true; // checkpoint gates along the track: a lap only counts when the car went through all of them, in order @group(Start line and physics)
        float checkpointSpacing = 10.0f; // @drag(0.1, 1, 1000) @format(%.1f m)
        // ---- reference image under the 2D editor (a photo / plan of the real track), track local XZ
        Handle<Texture> referenceImage; // @hidden
        float referenceX = 0.0f;                       // image centre @hidden
        float referenceZ = 0.0f; // @hidden
        float referenceSize = 30.0f;                    // image width, metres @hidden
        float referenceRotation = 0.0f;                // degrees @hidden
        float referenceOpacity = 0.5f; // @hidden

        // The add-on's defaults, except marker discs, shared cell walls and a 1 m corner radius.
        // No points, no materials: MakeTrack (below) creates those.
        Track()
        {
            for (uint i = 0; i < TRACK_MAX_POINTS; i++)
                pointWidth[i] = 1.0f;
            for (uint j = 0; j < TRACK_MAX_JUMPS; j++)
                ResetJump(j);
        }
        void ResetJump(uint j)
        {
            jumpSegment[j] = 0;
            jumpAlong[j] = 0.0f;
            jumpDistance[j] = -1.0f;
            jumpOffset[j] = 0.0f;
            jumpType[j] = 0;
            jumpWidth[j] = 0.0f;
            jumpSegments[j] = 8;
            jumpReverse[j] = false;
            jumpTape[j] = true;
            jumpTapeWidth[j] = 0.05f;
            ApplyJumpTypeDefaults(j);
        }
        // Shape parameters for jumpType[j]; placement, width, reverse and tape are left alone.
        // Called by ResetJump and when the editor changes a jump's type.
        void ApplyJumpTypeDefaults(uint j)
        {
            jumpHeight[j] = 0.2f;
            jumpUpLength[j] = 0.8f;
            jumpTopLength[j] = 0.6f;
            jumpDownLength[j] = 1.0f;
            jumpGap[j] = 0.6f;
            jumpBumpLength[j] = 0.6f;
            jumpBumpCount[j] = 5;
            jumpSmooth[j] = true;
            switch (jumpType[j])
            {
            case 0: // tabletop
                jumpSmooth[j] = false;
                jumpTopLength[j] = 1.5f;
                break;
            case 1: // kicker
                jumpSmooth[j] = false;
                jumpHeight[j] = 0.1f;
                jumpUpLength[j] = 1.0f;
                break;
            case 2: // double
                jumpGap[j] = 1.0f;
                jumpDownLength[j] = 1.5f;
                jumpHeight[j] = 0.25f;
                jumpTopLength[j] = 0.35f;
                jumpUpLength[j] = 1.0f;
                break;
            case 4: // whoops
                jumpHeight[j] = 0.06f;
                jumpBumpLength[j] = 1.0f;
                jumpBumpCount[j] = 4;
                break;
            }
        }
    };



    // A school sports hall around the track (the add-on's gym). Its own entity: place / rotate it with
    // its Transform, size it here (or "Fit around track"). Local frame: origin = floor centre, X = hall
    // length, Z = hall width, Y up. Everything generated is transient, like the track's pieces.
    struct Gym : ComponentBase<Gym>
    {
        float length = 28.0f; // along the gym's local X @group(Hall) @drag(0.05, 4, 200) @format(%.2f m)
        float width = 16.0f; // along the gym's local Z @drag(0.05, 4, 200) @format(%.2f m)
        float height = 7.0f; // @drag(0.05, 2.5, 50) @format(%.2f m)
        float wallThickness = 0.25f; // @drag(0.01, 0.02, 2) @format(%.2f m)
        uint windowSide = 0;                        // @enum(+Z wall, -Z wall, Both, None)
        float windowBottom = 4.8f; // @drag(0.05, 0.2, 50) @format(%.2f m)
        float windowTop = 6.7f; // @drag(0.05, 0.5, 50) @format(%.2f m)
        float paneWidth = 2.2f; // @drag(0.05, 0.5, 20) @format(%.2f m)
        bool lines = true;                             // handball / basketball / volleyball / badminton court lines @group(Equipment)
        float lineWidth = 0.05f; // @drag(0.001, 0.01, 0.5) @format(%.3f m)
        bool hoops = true;                             // basketball hoops on the end walls
        bool sideHoops = true;                         // and on the long walls
        bool benches = true;
        uint benchesPerWall = 4; // @range(0, 20)
        bool doors = true; // @group(Hall)
        bool handballGoals = true; // @group(Equipment)
        bool ceiling = true;                           // ceiling, beams and light fixtures @group(Ceiling and lights)
        float beamSpacing = 4.0f; // @drag(0.05, 1, 50) @format(%.2f m)
        bool sun = false;                               // a directional light through the windows: the FIRST directional light also drives the sky
        float sunStrength = 5.0f; // @drag(0.05, 0, 1000) @format(%.2f)
        float sunElevation = 35.0f;                     // degrees @drag(0.25, 1, 89) @format(%.1f deg)
        float sunAzimuth = 30.0f;                       // degrees, along the window wall (0 = straight in) @drag(0.25, -80, 80) @format(%.1f deg)
        bool colliders = true; // @group(Hall)
        uint gymId = 0; // @hidden
        Handle<Material> floorMaterial; // @group(Materials, closed)
        Handle<Material> wallMaterial;
        Handle<Material> ceilingMaterial;
        Handle<Material> beamMaterial;
        Handle<Material> frameMaterial;
        Handle<Material> glassMaterial;
        Handle<Material> lineWhiteMaterial;
        Handle<Material> lineBlueMaterial;
        Handle<Material> lineRedMaterial;
        Handle<Material> lineBlackMaterial;
        Handle<Material> woodMaterial;
        Handle<Material> boardMaterial;
        Handle<Material> metalMaterial;
        Handle<Material> ringMaterial;
        Handle<Material> doorMaterial;
        Handle<Material> netMaterial;
        Handle<Material> lightMaterial;
    };

}

// =================================================================================================
//  Generator (pure CPU, no ECS): Components::Track -> TrackGen::Build
// =================================================================================================
namespace TrackGen
{
    enum BorderType : uint { borderBatten = 0, borderRope = 1, borderNone = 2 };
    enum WallMode : uint { wallFollow = 0, wallCells = 1 };
    enum CurbStyle : uint { curbStripes = 0, curbDiscs = 1 };
    enum JumpType : uint { jumpTabletop = 0, jumpKicker = 1, jumpDouble = 2, jumpBump = 3, jumpWhoops = 4, jumpSteps = 5, jumpTypeCount };
    static const char* jumpTypeNames[jumpTypeCount] = { "Tabletop", "Kicker", "Double", "Bump", "Whoops", "Steps" };
    enum Material : uint { matRoad = 0, matBorder, matRope, matCurbRed, matCurbWhite, matDisc, matTape, matCount };
    static const char* materialNames[matCount] = { "Road", "Border", "Rope", "CurbRed", "CurbWhite", "Disc", "Tape" };
    enum IssueKind : uint { issueTight = 0, issueOverlap, issueCorner, issueOutside };

    static constexpr float pi = 3.14159265358979f;

    // Own tiny vector types: plain floats, no hlslpp (its SIMD types and /fp:fast have bitten before).
    struct V2 { float x = 0.0f, y = 0.0f; };
    inline V2 operator+(V2 a, V2 b) { return { a.x + b.x, a.y + b.y }; }
    inline V2 operator-(V2 a, V2 b) { return { a.x - b.x, a.y - b.y }; }
    inline V2 operator-(V2 a) { return { -a.x, -a.y }; }
    inline V2 operator*(V2 a, float s) { return { a.x * s, a.y * s }; }
    inline V2 operator/(V2 a, float s) { return { a.x / s, a.y / s }; }
    inline float Dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
    inline float Cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
    inline float Length(V2 a) { return sqrtf(a.x * a.x + a.y * a.y); }
    inline V2 Normalize(V2 a) { float l = Length(a); return l > 1e-12f ? a / l : V2{ 1.0f, 0.0f }; }
    inline V2 Lerp(V2 a, V2 b, float t) { return a + (b - a) * t; }
    inline V2 Left(V2 v) { return { -v.y, v.x }; }
    inline V2 Rot(V2 v, float a) { float c = cosf(a), s = sinf(a); return { v.x * c - v.y * s, v.x * s + v.y * c }; }

    struct V3 { float x = 0.0f, y = 0.0f, z = 0.0f; };
    inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline V3 operator-(V3 a) { return { -a.x, -a.y, -a.z }; }
    inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline V3 Cross(V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
    inline float Length(V3 a) { return sqrtf(Dot(a, a)); }
    inline V3 Normalize(V3 a) { float l = Length(a); return l > 1e-20f ? a * (1.0f / l) : V3{ 0.0f, 1.0f, 0.0f }; }

    // 2D ground point / direction -> track local 3D
    inline V3 Ground(V2 p, float height) { return { p.x, height, p.y }; }
    inline V3 Flat(V2 d) { return { d.x, 0.0f, d.y }; }
    static const V3 up = { 0.0f, 1.0f, 0.0f };

    inline float Clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

    // SeeD builds with /fp:fast: no IEEE infinities or NaN tests are relied on. "big" is the
    // "no value yet" sentinel, and finiteness of user data is checked on the bits.
    static constexpr float big = 1e30f;
    inline bool IsFinite(float v)
    {
        uint32_t bits;
        memcpy(&bits, &v, 4);
        return (bits & 0x7F800000u) != 0x7F800000u;
    }

    static float BorderWidth(const Components::Track& s) { return s.borderType != borderNone ? s.borderWidth : 0.0f; }

    // The carpet strips' rectangle, track local: strips run along X and stack along Z, centred on the origin.
    inline void CarpetArea(const Components::Track& s, V2& mn, V2& mx)
    {
        V2 half = { 0.5f * std::max(s.stripLength, 1.0f), 0.5f * std::max(s.stripCount, 1u) * std::max(s.stripWidth, 0.2f) };
        mn = -half;
        mx = half;
    }
    // p moved inside the carpet, far enough from its edges for a road of widthMul x trackWidth and its borders.
    inline V2 InsideCarpet(const Components::Track& s, V2 p, float widthMul)
    {
        V2 mn, mx;
        CarpetArea(s, mn, mx);
        float m = 0.5f * s.trackWidth * widthMul + BorderWidth(s);
        V2 inset = { std::min(m, 0.5f * (mx.x - mn.x)), std::min(m, 0.5f * (mx.y - mn.y)) };
        return { Clamp(p.x, mn.x + inset.x, mx.x - inset.x), Clamp(p.y, mn.y + inset.y, mx.y - inset.y) };
    }

    // ---------------------------------------------------------------------------------------------
    //  Surface relief: smooth noise plus potholes and bumps, all from the track's seed
    // ---------------------------------------------------------------------------------------------
    enum Surface : uint { surfaceCarpet = 0, surfaceTurf, surfaceClay, surfaceDirt, surfaceDusty };
    inline bool IsDirt(const Components::Track& s) { return s.surface >= surfaceClay; }

    // lowbias32, from Chris Wellons' "Prospecting for Hash Functions" (nullprogram.com, 2018)
    inline uint Hash(uint x)
    {
        x ^= x >> 16; x *= 0x7feb352du;
        x ^= x >> 15; x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    }
    inline float Random01(uint x, uint seed) { return Hash(x ^ Hash(seed)) * (1.0f / 4294967296.0f); }
    inline float Lattice(int x, int y, uint seed) { return Random01((uint)x * 0x8da6b343u ^ Hash((uint)y * 0xd8163841u), seed) * 2.0f - 1.0f; }

    // Value noise in [-1, 1], quintic fade (C2 across cells).
    static float Noise(V2 p, uint seed)
    {
        float fx = floorf(p.x), fy = floorf(p.y);
        int x = (int)fx, y = (int)fy;
        float tx = p.x - fx, ty = p.y - fy;
        tx = tx * tx * tx * (tx * (tx * 6 - 15) + 10);
        ty = ty * ty * ty * (ty * (ty * 6 - 15) + 10);
        float a = Lattice(x, y, seed) + (Lattice(x + 1, y, seed) - Lattice(x, y, seed)) * tx;
        float b = Lattice(x, y + 1, seed) + (Lattice(x + 1, y + 1, seed) - Lattice(x, y + 1, seed)) * tx;
        return a + (b - a) * ty;
    }
    // Octaves of halving amplitude, still in [-1, 1].
    static float Fractal(V2 p, uint seed, uint octaves)
    {
        float sum = 0.0f, amplitude = 1.0f, total = 0.0f;
        for (uint o = 0; o < octaves; o++, amplitude *= 0.5f, p = p * 2.03f)
        {
            sum += Noise(p, seed + o) * amplitude;
            total += amplitude;
        }
        return sum / total;
    }

    // A pothole (h < 0: a bowl with a sharp rim) or a bump (h > 0: a smooth mound), radius r.
    struct Feature { V2 c; float r = 0.0f, h = 0.0f; };

    // Distance to the nearest cell border of a jittered-grid Voronoi diagram, in cell units.
    // Inigo Quilez, "Voronoi - distances" (iquilezles.org/articles/voronoilines, 2012).
    static float VoronoiBorder(V2 p, uint seed)
    {
        float fx = floorf(p.x), fy = floorf(p.y);
        int x = (int)fx, y = (int)fy;
        V2 f = { p.x - fx, p.y - fy };
        auto site = [&](int i, int j)
        {
            uint cellId = (uint)(x + i) * 0x8da6b343u ^ Hash((uint)(y + j) * 0xd8163841u);
            return V2{ i + 0.1f + 0.8f * Random01(cellId, seed), j + 0.1f + 0.8f * Random01(cellId, seed + 1) } - f;
        };
        V2 nearest;
        int ni = 0, nj = 0;
        float best = big;
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++)
            {
                V2 r = site(i, j);
                if (Dot(r, r) < best) { best = Dot(r, r); nearest = r; ni = i; nj = j; }
            }
        float border = big;
        for (int j = nj - 2; j <= nj + 2; j++)
            for (int i = ni - 2; i <= ni + 2; i++)
            {
                V2 r = site(i, j), d = r - nearest;
                if (Dot(d, d) > 1e-6f)
                    border = std::min(border, Dot((nearest + r) * 0.5f, Normalize(d)));
            }
        return border;
    }

    // The ground's height at any point of the track's plane: road and floor share it, and every
    // piece standing on the ground is draped over it.
    struct Relief
    {
        float waviness = 0.0f, wavinessLength = 1.0f;
        float cracks = 0.0f, crackDepth = 0.0f, crackHalfWidth = 0.01f, crackSpacing = 0.3f;
        uint seed = 0;
        std::vector<Feature> features;
        V2 origin;                              // features bucketed on cells at least a feature diameter wide
        float cell = 1.0f;
        int nx = 0, ny = 0;
        std::vector<std::vector<uint>> buckets;

        bool Flat() const { return waviness <= 0.0f && cracks <= 0.0f && features.empty(); }
        void Bucket(V2 mn, V2 mx)
        {
            float rMax = 0.05f;
            for (const Feature& f : features)
                rMax = std::max(rMax, f.r);
            cell = 2.0f * rMax;
            origin = mn;
            nx = std::max(1, (int)ceilf((mx.x - mn.x) / cell));
            ny = std::max(1, (int)ceilf((mx.y - mn.y) / cell));
            buckets.assign(nx * ny, {});
            for (uint k = 0; k < (uint)features.size(); k++)
            {
                int i = std::clamp((int)floorf((features[k].c.x - origin.x) / cell), 0, nx - 1);
                int j = std::clamp((int)floorf((features[k].c.y - origin.y) / cell), 0, ny - 1);
                buckets[j * nx + i].push_back(k);
            }
        }
        float At(V2 q) const
        {
            float h = waviness > 0.0f ? waviness * Fractal(q / wavinessLength, seed, 3) : 0.0f;
            int ci = (int)floorf((q.x - origin.x) / cell), cj = (int)floorf((q.y - origin.y) / cell);
            for (int j = std::max(cj - 1, 0); j <= std::min(cj + 1, ny - 1); j++)
                for (int i = std::max(ci - 1, 0); i <= std::min(ci + 1, nx - 1); i++)
                    for (uint k : buckets[j * nx + i])
                    {
                        const Feature& f = features[k];
                        float x = 1.0f - Dot(q - f.c, q - f.c) / (f.r * f.r);
                        if (x > 0.0f)
                            h += f.h * (f.h < 0.0f ? x : x * x);
                    }
            if (cracks > 0.0f)
            {
                // dried mud: cracks along the borders of irregular cells, in patches covering about `cracks` of the ground
                float mask = Clamp((Noise(q / (6.0f * crackSpacing), seed + 101) * 0.5f + 0.5f - (1.0f - cracks)) * 5.0f, 0.0f, 1.0f);
                if (mask > 0.0f)
                {
                    V2 p = q / crackSpacing;
                    V2 warp = { Noise(p * 1.7f, seed + 102), Noise(p * 1.7f, seed + 103) };
                    float e = VoronoiBorder(p + warp * 0.25f, seed + 104) * crackSpacing;
                    h -= crackDepth * mask * std::max(0.0f, 1.0f - e / crackHalfWidth);
                }
            }
            return h;
        }
    };

    // Worn jumps: offset along the profile normal at arc position u along the profile, y across.
    // Wear gathers at take-offs and landings (the tape keys); dirt only erodes, along the wheel
    // tracks; carpet ramps dent and warp both ways.
    struct Wear
    {
        float depth = 0.0f, size = 0.1f;
        bool erode = false;
        uint seed = 0;
        std::vector<float> keys;

        float At(float u, float y) const
        {
            if (depth <= 0.0f)
                return 0.0f;
            float nearest = big;
            for (float k : keys)
                nearest = std::min(nearest, fabsf(u - k));
            float weight = 0.35f + 0.65f * expf(-nearest * nearest / (0.04f + size * size));
            if (erode)
                return -depth * weight * Clamp(Fractal({ u / (2.0f * size), y / size }, seed, 2) * 2.5f + 0.4f, 0.0f, 1.0f);
            return depth * weight * Clamp(Fractal({ u / size, y / size }, seed, 2) * 2.5f, -1.0f, 1.0f);
        }
    };

    struct Issue { V2 pos; uint kind; std::string text; };
    struct Polyline { std::vector<V2> pts; bool closed = false; };

    // ---------------------------------------------------------------------------------------------
    //  Mesh accumulation. Faces are n-gons on a shared position list, each oriented against an
    //  explicit outward hint (front faces are clockwise seen from outside in SeeD; the hint makes that
    //  a non-issue), each with a material and a smoothing group (0 = flat). ToMesh splits by material.
    // ---------------------------------------------------------------------------------------------
    struct MeshSet
    {
        struct Face { uint first; uint count; uint material; int group; V3 normal; };
        std::vector<V3> pos;
        std::vector<Face> faces;
        std::vector<uint> corners;
        std::vector<V2> uvs;
        bool worldUV = false;   // jumps: UVs projected from the position (top-down, or side on steep faces)
        float tile = 1.0f;

        uint Add(V3 p) { pos.push_back(p); return (uint)pos.size() - 1; }

        void AddFace(const uint* idx, const V2* uv, uint count, uint material, int group, V3 hint)
        {
            if (count < 3)
                return;
            V3 p0 = pos[idx[0]];
            V3 n = {};
            for (uint k = 1; k + 1 < count; k++)
                n = n + Cross(pos[idx[k]] - p0, pos[idx[k + 1]] - p0);
            if (Length(n) < 1e-14f)
                return;                                 // degenerate (zero area)
            bool flip = Dot(n, hint) < 0.0f;
            Face f;
            f.first = (uint)corners.size();
            f.count = count;
            f.material = material;
            f.group = group;
            f.normal = flip ? -n : n;
            for (uint k = 0; k < count; k++)
            {
                uint j = flip ? count - 1 - k : k;
                corners.push_back(idx[j]);
                uvs.push_back(uv ? uv[j] : V2{});
            }
            faces.push_back(f);
        }
        void AddQuad(uint a, uint b, uint c, uint d, V2 ua, V2 ub, V2 uc, V2 ud, uint material, int group, V3 hint)
        {
            uint idx[4] = { a, b, c, d };
            V2 uv[4] = { ua, ub, uc, ud };
            AddFace(idx, uv, 4, material, group, hint);
        }
        bool Uses(uint material) const
        {
            for (const Face& f : faces)
                if (f.material == material)
                    return true;
            return false;
        }

        // The faces of one material as an engine mesh, centred on its bounds (centre = where the
        // entity goes). Smooth normals average every face of the group, whatever its material.
        bool ToMesh(uint material, MeshLoader::MeshOriginal& out, V3& centre) const
        {
            struct Key
            {
                uint pos; uint group; float u, v;
                bool operator==(const Key& o) const { return pos == o.pos && group == o.group && u == o.u && v == o.v; }
            };
            struct KeyHash
            {
                size_t operator()(const Key& k) const
                {
                    size_t h = std::hash<uint>()(k.pos) * 0x9E3779B97F4A7C15ull;
                    h ^= std::hash<uint>()(k.group) + 0x7F4A7C15ull + (h << 6) + (h >> 2);
                    h ^= std::hash<float>()(k.u) + (h << 6) + (h >> 2);
                    h ^= std::hash<float>()(k.v) + (h << 6) + (h >> 2);
                    return h;
                }
            };

            std::unordered_map<uint64_t, V3> smooth;    // (pos, group) -> summed area-weighted normals
            for (const Face& f : faces)
            {
                if (f.group <= 0)
                    continue;
                for (uint k = 0; k < f.count; k++)
                {
                    uint64_t key = ((uint64_t)corners[f.first + k] << 32) | (uint)f.group;
                    smooth[key] = smooth[key] + f.normal;
                }
            }

            std::vector<V3> P, N, T, B;
            std::vector<V2> UV;
            std::vector<uint> indices;
            std::unordered_map<Key, uint, KeyHash> remap;
            for (uint fi = 0; fi < (uint)faces.size(); fi++)
            {
                const Face& f = faces[fi];
                if (f.material != material)
                    continue;
                V3 fn = Normalize(f.normal);
                uint local[64];
                uint count = std::min(f.count, 64u);
                for (uint k = 0; k < count; k++)
                {
                    uint p = corners[f.first + k];
                    V2 uv = uvs[f.first + k];
                    if (worldUV)
                    {
                        V3 q = pos[p];
                        if (fabsf(fn.y) >= 0.5f) uv = { q.x / tile, q.z / tile };
                        else if (fabsf(fn.x) > fabsf(fn.z)) uv = { q.z / tile, q.y / tile };
                        else uv = { q.x / tile, q.y / tile };
                    }
                    Key key = { p, f.group > 0 ? (uint)f.group : (0x80000000u | fi), uv.x, uv.y };
                    auto found = remap.find(key);
                    if (found != remap.end())
                    {
                        local[k] = found->second;
                        continue;
                    }
                    V3 n = fn;
                    if (f.group > 0)
                        n = Normalize(smooth[((uint64_t)p << 32) | (uint)f.group]);
                    uint v = (uint)P.size();
                    P.push_back(pos[p]);
                    N.push_back(n);
                    UV.push_back(uv);
                    T.push_back({});
                    B.push_back({});
                    remap[key] = v;
                    local[k] = v;
                }
                for (uint k = 1; k + 1 < count; k++)
                {
                    uint i0 = local[0], i1 = local[k], i2 = local[k + 1];
                    indices.push_back(i0);
                    indices.push_back(i1);
                    indices.push_back(i2);
                    V3 e1 = P[i1] - P[i0], e2 = P[i2] - P[i0];
                    V2 d1 = UV[i1] - UV[i0], d2 = UV[i2] - UV[i0];
                    float r = d1.x * d2.y - d2.x * d1.y;
                    if (fabsf(r) < 1e-12f)
                        continue;
                    float inv = 1.0f / r;
                    V3 t = (e1 * d2.y - e2 * d1.y) * inv;
                    V3 b = (e2 * d1.x - e1 * d2.x) * inv;
                    for (uint c : { i0, i1, i2 })
                    {
                        T[c] = T[c] + t;
                        B[c] = B[c] + b;
                    }
                }
            }
            if (indices.empty())
                return false;

            V3 mn = P[0], mx = P[0];
            for (const V3& p : P)
            {
                mn = { std::min(mn.x, p.x), std::min(mn.y, p.y), std::min(mn.z, p.z) };
                mx = { std::max(mx.x, p.x), std::max(mx.y, p.y), std::max(mx.z, p.z) };
            }
            centre = (mn + mx) * 0.5f;

            out.vertices.resize(P.size());
            for (uint i = 0; i < (uint)P.size(); i++)
            {
                V3 n = N[i];
                V3 t = T[i] - n * Dot(n, T[i]);
                if (Length(t) < 1e-8f)
                    t = Cross(fabsf(n.y) < 0.9f ? up : V3{ 1, 0, 0 }, n);
                t = Normalize(t);
                float handed = Dot(Cross(n, t), B[i]) < 0.0f ? -1.0f : 1.0f;
                V3 b = Cross(n, t) * handed;
                V3 p = P[i] - centre;
                Vertex& v = out.vertices[i];
                v = {};
                v.px = p.x; v.py = p.y; v.pz = p.z;
                v.nx = n.x; v.ny = n.y; v.nz = n.z;
                v.tx = t.x; v.ty = t.y; v.tz = t.z;
                v.bx = b.x; v.by = b.y; v.bz = b.z;
                v.u = UV[i].x; v.v = UV[i].y;
                v.u1 = v.u; v.v1 = v.v;
            }
            out.indices = indices;
            V3 half = (mx - mn) * 0.5f;
            out.boundingSphere = float4(0.0f, 0.0f, 0.0f, std::max(Length(half), 1e-3f));
            return true;
        }
    };

    struct Piece
    {
        std::string name;
        MeshSet mesh;
        bool collider = true;
        // When set, the collider is not the mesh but one convex copy of hull (material 0) at each
        // hullAt: a hull is one GJK test where its triangles were dozens.
        MeshSet hull;
        std::vector<V3> hullAt;
    };

    struct JumpPreview
    {
        uint index = 0;
        V2 corners[4];
        V2 centre;
        V2 dir;
    };

    // A lap gate (StartLine / Checkpoint): centred on pos, across the road, driven through along dir.
    struct Gate { V2 pos, dir; float halfWidth = 0.0f; };

    // A light the builder spawns as a transient child (the gym's sun).
    struct LightSpec
    {
        V3 pos;
        V3 dir;                 // direction the light travels (directional lights)
        uint type = 2;          // HLSL::LightType: 0 directional, 1 spot, 2 point
        V3 color = { 1, 1, 1 };
        float power = 1.0f;     // point: watts, directional: irradiance
        float size = 0.0f;      // point: radius, directional: angular size (radians)
        bool shadow = true;
    };

    // Everything one generation produces: the meshes (when asked for) and what the editor draws.
    struct Build
    {
        std::vector<Gate> checkpoints;      // in lap order, after the start line
        std::vector<LightSpec> lights;
        bool ok = false;
        std::string message;
        // resampled centerline
        std::vector<V2> pts, tans, nors;
        std::vector<float> hws, curv;
        std::vector<float> pointArc;        // per clicked point: arc length where the centerline passes it
        bool cyclic = false;
        float ds = 0.0f;
        float total = 0.0f;
        float minRadius = 0.0f;
        // editor preview
        std::vector<Polyline> walls;        // shared cell walls (centerlines of the wall)
        std::vector<bool> wallRemoved;      // per wall: removed by hand, no mesh
        std::vector<Polyline> curbLines;    // stripe curbs, along their outer edge
        std::vector<V3> discs;              // marker discs: x, y, radius
        std::vector<V3> relief;             // potholes and bumps: x, y, radius (negative = pothole)
        std::vector<JumpPreview> jumps;
        bool hasStart = false;
        V2 startPos, startDir;
        float startHalfWidth = 0.0f;
        V2 areaMin, areaMax;                // the carpet strips
        std::vector<float> carpetHeights;   // their collider: carpetSamples^2 heights over areaMin..areaMax, one Jolt height field (no seams)
        uint carpetSamples = 0;
        std::vector<Issue> issues;
        double milliseconds = 0.0;
        // geometry
        std::vector<Piece> pieces;
    };

    struct Options
    {
        bool meshes = true;     // false: preview only (the editor)
        bool walls = true;      // false: skip the shared cell flood fill (the slow part) while dragging
        bool preview = false;   // true: no surface relief, coarser walls and discs (the 3D track while the editor is open)
    };

    // ---------------------------------------------------------------------------------------------
    //  Auto-rounded corners: one turning circle per clicked point, joined by belt tangents
    // ---------------------------------------------------------------------------------------------
    struct Circle { V2 C; float R = 0.0f; int s = 0; int first = 0; int last = 0; float rad = 1.0f; };

    // Line tangent to two "pulleys" (centre C, radius R, turn sign s: +1 left, -1 right, 0 = point).
    static bool BeltTangent(const Circle& c1, const Circle& c2, V2& P1, V2& P2, V2& t, bool& ok)
    {
        V2 D = c2.C - c1.C;
        float m = Length(D);
        if (m < 1e-9f)
            return false;
        float k = c2.s * c2.R - c1.s * c1.R;
        float x = -k / m;
        ok = fabsf(x) <= 1.0f;
        float phi = asinf(Clamp(x, -1.0f, 1.0f));
        t = Rot(D / m, phi);
        P1 = c1.C - Left(t) * (c1.s * c1.R);
        P2 = c2.C - Left(t) * (c2.s * c2.R);
        return true;
    }

    // The circle is sized so that the road plus its border never folds (radius >= half width + border + clearance).
    static std::vector<Circle> CornerCircles(const std::vector<V2>& P, const std::vector<float>& rad, bool cyclic, const Components::Track& s)
    {
        int n = (int)P.size();
        float border = BorderWidth(s);
        std::vector<Circle> circ;
        for (int i = 0; i < n; i++)
        {
            Circle c;
            c.first = c.last = i;
            c.rad = rad[i];
            c.C = P[i];
            if (!cyclic && (i == 0 || i == n - 1))
            {
                circ.push_back(c);
                continue;
            }
            V2 a = P[(i - 1 + n) % n], b = P[i], cc = P[(i + 1) % n];
            V2 din = b - a, dout = cc - b;
            if (Length(din) < 1e-6f || Length(dout) < 1e-6f)
            {
                circ.push_back(c);
                continue;
            }
            din = Normalize(din);
            dout = Normalize(dout);
            float cr = Cross(din, dout);
            float theta = fabsf(atan2f(cr, Dot(din, dout)));
            int sg = cr >= 0.0f ? 1 : -1;
            float hw = 0.5f * s.trackWidth * std::max(rad[i], 0.05f);
            float R = std::max(s.cornerRadius, hw + border + s.clearance + 0.02f);
            V2 bis = dout - din;
            if (Length(bis) < 1e-6f)
                bis = Left(din) * (float)sg;
            bis = Normalize(bis);
            // gentle corners: classic fillet tangent to both clicked lines;
            // sharp corners / hairpins: the arc apex goes (almost) through the clicked point
            float d;
            if (theta <= pi / 2)
                d = R / std::max(cosf(theta / 2), 1e-3f);
            else
                d = R * (sqrtf(2.0f) + (1.0f - sqrtf(2.0f)) * (theta - pi / 2) / (pi / 2));
            c.C = b + bis * d;
            c.R = R;
            c.s = sg;
            circ.push_back(c);
        }

        // Merge consecutive same-direction circles that overlap / would make the road go backwards
        // (e.g. a hairpin drawn with two close 90 degree clicks).
        bool changed = true;
        while (changed && circ.size() > 2)
        {
            changed = false;
            int m = (int)circ.size();
            int count = cyclic ? m : m - 1;
            for (int a = 0; a < count; a++)
            {
                int b = (a + 1) % m;
                Circle c1 = circ[a], c2 = circ[b];
                if (c1.s == 0 || c1.s != c2.s)
                    continue;
                V2 seg = P[c2.first] - P[c1.last];
                V2 P1, P2, t;
                bool ok = false;
                bool valid = BeltTangent(c1, c2, P1, P2, t, ok);
                if (!valid || Dot(t, seg) <= 0.0f || Length(c2.C - c1.C) < 0.1f)
                {
                    Circle merged;
                    merged.C = (c1.C + c2.C) * 0.5f;
                    merged.R = std::max(c1.R, c2.R);
                    merged.s = c1.s;
                    merged.first = c1.first;
                    merged.last = c2.last;
                    merged.rad = std::max(c1.rad, c2.rad);
                    circ[a] = merged;
                    circ.erase(circ.begin() + b);
                    changed = true;
                    break;
                }
            }
        }
        return circ;
    }

    // Turns a clicked polyline into a drivable path made of straights and arcs.
    // pointDense: per clicked point, the dense index where the path passes it (the middle of its corner arc).
    static void RoundedPoly(const std::vector<V2>& P, const std::vector<float>& rad, bool cyclic, const Components::Track& s,
                            std::vector<V2>& dense, std::vector<float>& drad, std::vector<int>& pointDense, std::vector<V2>& issues)
    {
        std::vector<Circle> circ = CornerCircles(P, rad, cyclic, s);
        int n = (int)P.size();
        int m = (int)circ.size();
        pointDense.resize(n);
        for (int i = 0; i < n; i++)
            pointDense[i] = i;
        int nseg = cyclic ? m : m - 1;
        struct Tangent { V2 P1, P2, t; };
        std::vector<Tangent> tang;
        for (int i = 0; i < nseg; i++)
        {
            Tangent tg;
            bool ok = false;
            if (!BeltTangent(circ[i], circ[(i + 1) % m], tg.P1, tg.P2, tg.t, ok))
            {
                dense = P;
                drad = rad;
                return;
            }
            if (!ok)
                issues.push_back((circ[i].C + circ[(i + 1) % m].C) * 0.5f);
            tang.push_back(tg);
        }

        auto addLine = [&](int i, float f0, float f1)
        {
            V2 P1 = tang[i].P1, P2 = tang[i].P2;
            float r0 = circ[i].rad, r1 = circ[(i + 1) % m].rad;
            int steps = std::max(1, (int)(Length(P2 - P1) * (f1 - f0) / 0.1f));
            for (int k = 0; k < steps; k++)
            {
                float f = f0 + (f1 - f0) * k / steps;
                dense.push_back(Lerp(P1, P2, f));
                drad.push_back(r0 * (1.0f - f) + r1 * f);
            }
        };
        // the clicked points of a (merged) circle are spread evenly over its arc
        auto markPoints = [&](const Circle& c, int steps)
        {
            int k0 = (int)dense.size();
            int points = (c.last - c.first + n) % n + 1;
            for (int q = 0; q < points; q++)
                pointDense[(c.first + q) % n] = k0 + (int)roundf(steps * (q + 0.5f) / points);
        };
        auto addArc = [&](int i)
        {
            const Circle& c = circ[i];
            if (c.s == 0 || c.R <= 0.0f)
            {
                markPoints(c, 0);
                return;
            }
            V2 tIn = tang[(i - 1 + nseg) % nseg].t, tOut = tang[i % nseg].t;
            float ang = atan2f(Cross(tIn, tOut), Dot(tIn, tOut));
            if (c.s * ang < 0.0f)
                ang = fabsf(ang) < pi / 2 ? 0.0f : ang + c.s * 2.0f * pi;
            V2 u0 = -Left(tIn) * (float)c.s;
            int steps = std::max(1, (int)(fabsf(ang) * c.R / 0.05f));
            markPoints(c, steps);
            for (int k = 0; k <= steps; k++)
            {
                dense.push_back(c.C + Rot(u0, ang * k / steps) * c.R);
                drad.push_back(c.rad);
            }
        };

        if (cyclic)
        {
            addLine(0, 0.5f, 1.0f);
            for (int i = 1; i < m; i++)
            {
                addArc(i);
                addLine(i, 0.0f, 1.0f);
            }
            addArc(0);
            addLine(0, 0.0f, 0.5f);
        }
        else
        {
            addArc(0);
            addLine(0, 0.0f, 1.0f);
            for (int i = 1; i < m - 1; i++)
            {
                addArc(i);
                addLine(i, 0.0f, 1.0f);
            }
            addArc(m - 1);
            dense.push_back(tang.back().P2);
            drad.push_back(circ.back().rad);
        }
    }

    // ---------------------------------------------------------------------------------------------
    //  Centerline sampling and analysis
    // ---------------------------------------------------------------------------------------------

    // Evenly spaced points along the (rounded) clicked polyline, plus tangents, left normals, half widths.
    static bool SampleCenterline(const Components::Track& s, Build& b, std::vector<V2>& cornerIssues)
    {
        uint count = std::min(s.pointCount, (uint)TRACK_MAX_POINTS);
        std::vector<V2> P;
        std::vector<float> rr;
        std::vector<uint> source;   // clicked point index of each P
        for (uint i = 0; i < count; i++)
        {
            V2 v = { s.pointX[i], s.pointZ[i] };
            if (!IsFinite(v.x) || !IsFinite(v.y) || fabsf(v.x) > 1e6f || fabsf(v.y) > 1e6f)
                continue;
            if (!P.empty() && Length(v - P.back()) < 1e-4f)
                continue;
            P.push_back(v);
            source.push_back(i);
            float w = s.pointWidth[i];
            rr.push_back(IsFinite(w) && w > 0.0f && w < 100.0f ? w : 1.0f);
        }
        bool cyclic = s.closed;
        if (cyclic && P.size() > 1 && Length(P.front() - P.back()) < 1e-4f)
        {
            P.pop_back();
            rr.pop_back();
            source.pop_back();
        }
        if (P.size() < 2)
            return false;
        if (P.size() < 3)
            cyclic = false;

        std::vector<V2> dense;
        std::vector<float> drad;
        std::vector<int> pointDense;
        if (s.autoCorners && (P.size() >= 3 || !cyclic))
            RoundedPoly(P, rr, cyclic, s, dense, drad, pointDense, cornerIssues);
        else
        {
            dense = P;
            drad = rr;
            for (int i = 0; i < (int)P.size(); i++)
                pointDense.push_back(i);
        }

        std::vector<V2> pts;
        std::vector<float> rads;
        std::vector<uint> denseToPts(dense.size());
        for (uint i = 0; i < (uint)dense.size(); i++)
        {
            if (pts.empty() || Length(dense[i] - pts.back()) >= 1e-6f)
            {
                pts.push_back(dense[i]);
                rads.push_back(drad[i]);
            }
            denseToPts[i] = (uint)pts.size() - 1;
        }
        if (pts.size() < 2)
            return false;
        if (cyclic)
        {
            pts.push_back(pts[0]);
            rads.push_back(rads[0]);
        }
        std::vector<float> cum = { 0.0f };
        for (uint i = 1; i < (uint)pts.size(); i++)
            cum.push_back(cum.back() + Length(pts[i] - pts[i - 1]));
        float total = cum.back();
        if (total < 1e-4f)
            return false;

        // skipped clicked points (invalid, duplicates) sit where the previous kept one does
        b.pointArc.assign(count, -1.0f);
        for (uint q = 0; q < (uint)P.size(); q++)
            b.pointArc[source[q]] = fmodf(cum[denseToPts[std::min(pointDense[q], (int)dense.size() - 1)]], total);
        for (uint i = 0; i < count; i++)
            if (b.pointArc[i] < 0.0f)
                b.pointArc[i] = i > 0 ? b.pointArc[i - 1] : b.pointArc[source[0]];

        int samples = std::max(8, (int)roundf(total / std::max(s.step, 0.01f)));
        float ds = total / samples;
        int targets = cyclic ? samples : samples + 1;
        b.pts.clear();
        b.hws.clear();
        uint j = 0;
        for (int k = 0; k < targets; k++)
        {
            float u = k * ds;
            while (j < (uint)cum.size() - 2 && cum[j + 1] < u)
                j++;
            float seg = cum[j + 1] - cum[j];
            float t = seg < 1e-9f ? 0.0f : Clamp((u - cum[j]) / seg, 0.0f, 1.0f);
            b.pts.push_back(Lerp(pts[j], pts[j + 1], t));
            float r = rads[j] * (1.0f - t) + rads[j + 1] * t;
            b.hws.push_back(0.5f * s.trackWidth * std::max(r, 0.05f));
        }
        b.cyclic = cyclic;
        b.ds = ds;
        b.total = cyclic ? (float)b.pts.size() * ds : (float)(b.pts.size() - 1) * ds;

        // tangents and left normals
        uint n = (uint)b.pts.size();
        b.tans.resize(n);
        b.nors.resize(n);
        for (uint i = 0; i < n; i++)
        {
            V2 a, c;
            if (cyclic)
            {
                a = b.pts[(i + n - 1) % n];
                c = b.pts[(i + 1) % n];
            }
            else
            {
                a = b.pts[i > 0 ? i - 1 : 0];
                c = b.pts[std::min(i + 1, n - 1)];
            }
            V2 t = c - a;
            b.tans[i] = Length(t) < 1e-9f ? V2{ 1.0f, 0.0f } : Normalize(t);
            b.nors[i] = Left(b.tans[i]);
        }
        return true;
    }

    // Signed curvature (1/m), positive = turning left.
    static void ComputeCurvature(Build& b, float window = 0.8f)
    {
        int n = (int)b.tans.size();
        int k = std::max(1, (int)roundf(window / b.ds / 2.0f));
        b.curv.resize(n);
        for (int i = 0; i < n; i++)
        {
            V2 a, c;
            float span;
            if (b.cyclic)
            {
                a = b.tans[((i - k) % n + n) % n];
                c = b.tans[(i + k) % n];
                span = 2 * k * b.ds;
            }
            else
            {
                int ia = std::max(0, i - k), ib = std::min(n - 1, i + k);
                a = b.tans[ia];
                c = b.tans[ib];
                span = std::max((ib - ia) * b.ds, 1e-6f);
            }
            b.curv[i] = atan2f(Cross(a, c), Dot(a, c)) / span;
        }
    }

    struct IssueSet
    {
        std::vector<Issue>& out;
        std::unordered_set<uint64_t> seen;
        void Add(V2 loc, uint kind, std::string text)
        {
            int gx = (int)roundf(loc.x / 1.5f), gy = (int)roundf(loc.y / 1.5f);
            uint64_t key = ((uint64_t)kind << 56) ^ ((uint64_t)(uint32_t)gx << 28) ^ (uint64_t)(uint32_t)gy;
            if (seen.insert(key).second)
                out.push_back({ loc, kind, text });
        }
    };

    // Corners too tight for the road + border, and sections that overlap (with cell walls the overlap
    // test is done on the shared walls instead).
    static void Validate(Build& b, float border, float clearance, bool overlap, IssueSet& issues)
    {
        int n = (int)b.pts.size();
        for (int i = 0; i < n; i++)
        {
            float need = b.hws[i] + border + clearance;
            if (fabsf(b.curv[i]) * need > 1.03f)  // small tolerance for sampling noise
                issues.Add(b.pts[i], issueTight, std::format("Corner radius {:.2f} m < {:.2f} m", 1.0f / fabsf(b.curv[i]), need));
        }
        if (!overlap)
            return;
        float maxHw = 0.0f;
        for (float h : b.hws) maxHw = std::max(maxHw, h);
        float cell = 2 * maxHw + 2 * border + clearance;
        std::unordered_map<uint64_t, std::vector<int>> grid;
        auto cellKey = [&](int gx, int gy) { return ((uint64_t)(uint32_t)gx << 32) | (uint32_t)gy; };
        for (int i = 0; i < n; i++)
            grid[cellKey((int)floorf(b.pts[i].x / cell), (int)floorf(b.pts[i].y / cell))].push_back(i);
        for (int i = 0; i < n; i++)
        {
            V2 p = b.pts[i];
            int gx = (int)floorf(p.x / cell), gy = (int)floorf(p.y / cell);
            for (int ox = -1; ox <= 1; ox++)
                for (int oy = -1; oy <= 1; oy++)
                {
                    auto found = grid.find(cellKey(gx + ox, gy + oy));
                    if (found == grid.end())
                        continue;
                    for (int j : found->second)
                    {
                        if (j <= i)
                            continue;
                        float darc = (j - i) * b.ds;
                        if (b.cyclic)
                            darc = std::min(darc, b.total - darc);
                        float need = b.hws[i] + b.hws[j] + 2 * border + clearance;
                        if (darc < 1.6f * need)
                            continue;
                        float d = Length(b.pts[j] - p);
                        if (d < need)
                            issues.Add((p + b.pts[j]) * 0.5f, issueOverlap, std::format("Sections {:.2f} m apart, need {:.2f} m", d, need));
                    }
                }
        }
    }

    // Runs of consecutive flagged samples with the same sign (curbs).
    static std::vector<std::pair<std::vector<int>, int>> FindRuns(const std::vector<bool>& flags, const std::vector<int>& signs, bool cyclic)
    {
        int n = (int)flags.size();
        std::vector<std::pair<std::vector<int>, int>> runs;
        bool any = false, all = true;
        for (bool f : flags) { any |= f; all &= f; }
        if (!any)
            return runs;
        if (all)
        {
            std::vector<int> idx(n);
            for (int i = 0; i < n; i++) idx[i] = i;
            runs.push_back({ idx, signs[0] });
            return runs;
        }
        int start = 0;
        if (cyclic)
            while (flags[start]) start++;
        std::vector<int> cur;
        int cs = 0;
        for (int k = 0; k < n; k++)
        {
            int i = cyclic ? (start + k) % n : k;
            if (flags[i] && !cur.empty() && signs[i] == cs)
                cur.push_back(i);
            else
            {
                if (!cur.empty())
                {
                    runs.push_back({ cur, cs });
                    cur.clear();
                }
                if (flags[i])
                {
                    cur = { i };
                    cs = signs[i];
                }
            }
        }
        if (!cur.empty())
            runs.push_back({ cur, cs });
        return runs;
    }

    static std::vector<int> ExtendRun(const std::vector<int>& idxs, int ext, int n, bool cyclic)
    {
        if (ext <= 0)
            return idxs;
        if (cyclic)
        {
            ext = std::min(ext, std::max(0, (n - (int)idxs.size()) / 2 - 1));
            std::vector<int> out;
            for (int k = ext; k > 0; k--) out.push_back(((idxs.front() - k) % n + n) % n);
            out.insert(out.end(), idxs.begin(), idxs.end());
            for (int k = 1; k <= ext; k++) out.push_back((idxs.back() + k) % n);
            return out;
        }
        int lo = std::max(0, idxs.front() - ext), hi = std::min(n - 1, idxs.back() + ext);
        std::vector<int> out;
        for (int i = lo; i <= hi; i++) out.push_back(i);
        return out;
    }

    // Outward normal of each edge k -> k+1 of a closed 2D profile (dx, z), whatever its winding.
    static std::vector<V2> ProfileNormals(const std::vector<V2>& prof)
    {
        uint m = (uint)prof.size();
        float area = 0.0f;
        for (uint k = 0; k < m; k++)
            area += Cross(prof[k], prof[(k + 1) % m]);
        float sgn = area >= 0.0f ? 1.0f : -1.0f;    // counter-clockwise: the outside is on the right of an edge
        std::vector<V2> out(m);
        for (uint k = 0; k < m; k++)
        {
            V2 e = prof[(k + 1) % m] - prof[k];
            out[k] = V2{ e.y, -e.x } * sgn;
        }
        return out;
    }

    static std::vector<float> ProfilePerimeter(const std::vector<V2>& prof)
    {
        std::vector<float> per = { 0.0f };
        uint m = (uint)prof.size();
        for (uint k = 0; k < m; k++)
            per.push_back(per.back() + Length(prof[(k + 1) % m] - prof[k]));
        return per;
    }

    // Sweeps a closed 2D profile (dx outward from the road edge, z) along the centerline samples idxs.
    // Lateral offset = side * (half width + dx). stripe(ring) picks mats[0] / mats[1] per ring.
    template<typename Stripe>
    static void Sweep(MeshSet& ms, const Build& b, int side, const std::vector<V2>& profile, const std::vector<int>& idxs,
                      bool closed, float tile, const uint* mats, Stripe stripe, bool caps, float vOff, int group)
    {
        uint m = (uint)profile.size();
        uint cnt = (uint)idxs.size();
        if (cnt < 2 || m < 3)
            return;
        std::vector<float> per = ProfilePerimeter(profile);
        std::vector<V2> pn = ProfileNormals(profile);
        uint base = (uint)ms.pos.size();
        for (int i : idxs)
            for (V2 pr : profile)
                ms.Add(Ground(b.pts[i] + b.nors[i] * (side * (b.hws[i] + pr.x)), pr.y));
        uint rings = closed ? cnt : cnt - 1;
        for (uint a = 0; a < rings; a++)
        {
            uint bb = (a + 1) % cnt;
            float va = (vOff + a * b.ds) / tile, vb = (vOff + (a + 1) * b.ds) / tile;
            uint mat = mats[stripe(a)];
            V2 lateral = b.nors[idxs[a]] * (float)side;
            for (uint k = 0; k < m; k++)
            {
                uint k2 = (k + 1) % m;
                V3 hint = Flat(lateral) * pn[k].x + up * pn[k].y;
                ms.AddQuad(base + a * m + k, base + bb * m + k, base + bb * m + k2, base + a * m + k2,
                           { per[k] / tile, va }, { per[k] / tile, vb }, { per[k + 1] / tile, vb }, { per[k + 1] / tile, va },
                           mat, group, hint);
            }
        }
        if (!closed && caps)
        {
            for (int end = 0; end < 2; end++)
            {
                uint a = end == 0 ? 0 : cnt - 1;
                std::vector<uint> f(m);
                std::vector<V2> uv(m);
                for (uint k = 0; k < m; k++)
                {
                    f[k] = base + a * m + k;
                    uv[k] = { profile[k].x / tile, profile[k].y / tile };
                }
                V3 hint = Flat(b.tans[idxs[a]]) * (end == 0 ? -1.0f : 1.0f);
                ms.AddFace(f.data(), uv.data(), m, mats[stripe(a)], 0, hint);
            }
        }
    }

    // Sweeps a closed 2D profile (dx, z) along a 2D polyline, offset (dx - shift) to the left of the
    // direction of travel, mitred at the corners.
    static void SweepPolyline(MeshSet& ms, const std::vector<V2>& pl, bool closed, const std::vector<V2>& profile, float shift,
                              float tile, bool capStart, bool capEnd, float vOff, uint mat, int group)
    {
        uint n = (uint)pl.size();
        uint m = (uint)profile.size();
        if (n < 2 || m < 3)
            return;
        std::vector<float> per = ProfilePerimeter(profile);
        std::vector<V2> pn = ProfileNormals(profile);
        struct Dir { V2 d; float L; };
        std::vector<Dir> dirs;
        uint seglen = closed ? n : n - 1;
        for (uint i = 0; i < seglen; i++)
        {
            V2 d = pl[(i + 1) % n] - pl[i];
            float L = Length(d);
            if (L < 1e-9f) L = 1e-9f;
            dirs.push_back({ d / L, L });
        }
        uint base = (uint)ms.pos.size();
        std::vector<V2> lefts(n);
        std::vector<float> vcoord;
        float acc = vOff;
        for (uint i = 0; i < n; i++)
        {
            Dir d0, d1;
            if (closed)
            {
                d0 = dirs[(i + seglen - 1) % seglen];
                d1 = dirs[i % seglen];
            }
            else
            {
                d0 = dirs[i > 0 ? i - 1 : 0];
                d1 = dirs[std::min(i, seglen - 1)];
            }
            V2 t = d0.d + d1.d;
            if (Length(t) < 1e-6f)
                t = d1.d;
            t = Normalize(t);
            V2 nv = Left(t);
            float miter = 1.0f / std::max(Dot(nv, Left(d1.d)), 0.5f);
            lefts[i] = nv;
            for (V2 pr : profile)
            {
                float o = (pr.x - shift) * miter;
                ms.Add(Ground(pl[i] + nv * o, pr.y));
            }
            if (i > 0)
                acc += dirs[i - 1].L;
            vcoord.push_back(acc);
        }
        if (closed)
            vcoord.push_back(acc + dirs.back().L);
        uint rings = closed ? n : n - 1;
        for (uint a = 0; a < rings; a++)
        {
            uint bb = (a + 1) % n;
            float va = vcoord[a] / tile, vb = vcoord[a + 1] / tile;
            V2 lateral = Left(dirs[a].d);
            for (uint k = 0; k < m; k++)
            {
                uint k2 = (k + 1) % m;
                V3 hint = Flat(lateral) * pn[k].x + up * pn[k].y;
                ms.AddQuad(base + a * m + k2, base + bb * m + k2, base + bb * m + k, base + a * m + k,
                           { per[k + 1] / tile, va }, { per[k + 1] / tile, vb }, { per[k] / tile, vb }, { per[k] / tile, va },
                           mat, group, hint);
            }
        }
        if (!closed)
        {
            for (int end = 0; end < 2; end++)
            {
                if ((end == 0 && !capStart) || (end == 1 && !capEnd))
                    continue;
                uint a = end == 0 ? 0 : n - 1;
                std::vector<uint> f(m);
                std::vector<V2> uv(m);
                for (uint k = 0; k < m; k++)
                {
                    f[k] = base + a * m + k;
                    uv[k] = { profile[k].x / tile, profile[k].y / tile };
                }
                V2 d = end == 0 ? -dirs.front().d : dirs.back().d;
                ms.AddFace(f.data(), uv.data(), m, mat, 0, Flat(d));
            }
        }
    }

    static float PolylineLength(const std::vector<V2>& pl, bool closed)
    {
        uint n = (uint)pl.size();
        if (n < 2) return 0.0f;
        uint m = closed ? n : n - 1;
        float L = 0.0f;
        for (uint i = 0; i < m; i++)
            L += Length(pl[(i + 1) % n] - pl[i]);
        return L;
    }

    static std::vector<V2> DouglasPeucker(const std::vector<V2>& P, float tol)
    {
        uint n = (uint)P.size();
        if (n < 3)
            return P;
        std::vector<bool> keep(n, false);
        keep[0] = keep[n - 1] = true;
        std::vector<std::pair<uint, uint>> stack = { { 0, n - 1 } };
        while (!stack.empty())
        {
            auto [a, b] = stack.back();
            stack.pop_back();
            if (b <= a + 1)
                continue;
            V2 d = P[b] - P[a];
            float L = Length(d);
            float best = -1.0f;
            uint bi = 0;
            for (uint i = a + 1; i < b; i++)
            {
                float dist = L > 1e-12f ? fabsf(Cross(P[i] - P[a], d)) / L : Length(P[i] - P[a]);
                if (dist > best) { best = dist; bi = i; }
            }
            if (best > tol)
            {
                keep[bi] = true;
                stack.push_back({ a, bi });
                stack.push_back({ bi, b });
            }
        }
        std::vector<V2> out;
        for (uint i = 0; i < n; i++)
            if (keep[i]) out.push_back(P[i]);
        return out;
    }

    // ---------------------------------------------------------------------------------------------
    //  Cell walls (Voronoi-like shared walls)
    //
    //  Every ground cell is labelled with the closest part of the track (distance to the road edge,
    //  and the arc length of the nearest centerline point). The drivable area is everything closer
    //  than wallDistance + half a wall to the road edge. Walls go on the outer boundary of that area,
    //  and on the boundary between cells whose nearest track parts are "different parts": the track
    //  turned around between them (tangent angle > wallAngle: hairpins, V shapes -- the divider then
    //  runs up to the centre of curvature), or they are further apart along the track than any single
    //  bend inside the flood fill could explain. (An arc-length threshold alone fails on acute
    //  V-hairpins, whose legs touch while still close along the track.)
    // ---------------------------------------------------------------------------------------------
    struct CellWalls
    {
        std::vector<V2> A, B, Tan;
        std::vector<float> hA, hB, L, S0;
        float total = 0.0f;
        bool cyclic = false;
        float bw = 0.0f, W = 0.0f, cosSplit = 0.0f, T = 0.0f, h = 0.03f;
        float x0 = 0.0f, y0 = 0.0f;
        int nx = 0, ny = 0;
        std::vector<float> best, label;
        std::vector<int> seg;
        std::vector<uint8_t> inside;

        // Signed distance to the road edge of segment k (with interpolated half width).
        float Field(int k, float px, float py, float* tOut = nullptr) const
        {
            float dx = B[k].x - A[k].x, dy = B[k].y - A[k].y;
            float L2 = std::max(dx * dx + dy * dy, 1e-12f);
            float rx = px - A[k].x, ry = py - A[k].y;
            float t = Clamp((rx * dx + ry * dy) / L2, 0.0f, 1.0f);
            float qx = rx - t * dx, qy = ry - t * dy;
            if (tOut) *tOut = t;
            return sqrtf(qx * qx + qy * qy) - (hA[k] + (hB[k] - hA[k]) * t);
        }
        float ArcSep(float a, float b) const
        {
            float d = fabsf(a - b);
            return cyclic ? std::min(d, total - d) : d;
        }
        bool Far(float la, float lb, int ka, int kb) const
        {
            return ArcSep(la, lb) > T || Dot(Tan[ka], Tan[kb]) < cosSplit;
        }
        bool CellAt(float x, float y, int& i, int& j) const
        {
            j = (int)roundf((x - x0) / h);
            i = (int)roundf((y - y0) / h);
            return i >= 0 && i < ny && j >= 0 && j < nx;
        }

        void Init(const Build& b, const Components::Track& s, float border, float resolution)
        {
            cyclic = b.cyclic;
            uint n = (uint)b.pts.size();
            uint segs = cyclic ? n : n - 1;
            float maxHw = 0.0f;
            V2 mn = b.pts[0], mx = b.pts[0];
            for (uint i = 0; i < n; i++)
            {
                maxHw = std::max(maxHw, b.hws[i]);
                mn = { std::min(mn.x, b.pts[i].x), std::min(mn.y, b.pts[i].y) };
                mx = { std::max(mx.x, b.pts[i].x), std::max(mx.y, b.pts[i].y) };
            }
            total = 0.0f;
            for (uint k = 0; k < segs; k++)
            {
                A.push_back(b.pts[k]);
                B.push_back(b.pts[(k + 1) % n]);
                hA.push_back(b.hws[k]);
                hB.push_back(b.hws[(k + 1) % n]);
                float len = Length(B.back() - A.back());
                L.push_back(len);
                S0.push_back(total);
                total += len;
                Tan.push_back(len > 1e-12f ? (B.back() - A.back()) / len : V2{ 1.0f, 0.0f });
            }
            bw = border;
            W = s.wallDistance + 0.5f * border;     // wall centerline, from the road edge
            cosSplit = cosf(s.wallAngle * pi / 180.0f);
            T = 2.0f * pi * (maxHw + W);
            h = std::max(resolution, 0.005f);
            float R = maxHw + W + 3 * h;
            x0 = mn.x - R; y0 = mn.y - R;
            float x1 = mx.x + R, y1 = mx.y + R;
            while ((x1 - x0) * (y1 - y0) / (h * h) > 6e6f)  // keep the grid reasonable
                h *= 1.25f;
            nx = (int)ceilf((x1 - x0) / h) + 1;
            ny = (int)ceilf((y1 - y0) / h) + 1;

            size_t cells = (size_t)nx * ny;
            best.assign(cells, big);
            seg.assign(cells, -1);
            std::vector<float> tpar(cells, 0.0f);
            for (uint k = 0; k < segs; k++)
            {
                float rk = std::max(hA[k], hB[k]) + W + 3 * h;
                int j0 = std::max(0, (int)((std::min(A[k].x, B[k].x) - rk - x0) / h));
                int j1 = std::min(nx, (int)((std::max(A[k].x, B[k].x) + rk - x0) / h) + 2);
                int i0 = std::max(0, (int)((std::min(A[k].y, B[k].y) - rk - y0) / h));
                int i1 = std::min(ny, (int)((std::max(A[k].y, B[k].y) + rk - y0) / h) + 2);
                for (int i = i0; i < i1; i++)
                {
                    float py = y0 + i * h;
                    for (int j = j0; j < j1; j++)
                    {
                        float t;
                        float f = Field(k, x0 + j * h, py, &t);
                        size_t c = (size_t)i * nx + j;
                        if (f < best[c])
                        {
                            best[c] = f;
                            seg[c] = (int)k;
                            tpar[c] = t;
                        }
                    }
                }
            }
            // the carpet's edge bounds the cells: past it (less half a border) the field reads as outside
            V2 amn, amx;
            CarpetArea(s, amn, amx);
            float e = 0.5f * border;
            for (int i = 0; i < ny; i++)
            {
                float py = y0 + i * h;
                for (int j = 0; j < nx; j++)
                {
                    float px = x0 + j * h;
                    float out = std::max({ amn.x + e - px, px - (amx.x - e), amn.y + e - py, py - (amx.y - e) });
                    size_t c = (size_t)i * nx + j;
                    best[c] = std::max(best[c], W + out);
                }
            }
            label.assign(cells, 0.0f);
            inside.assign(cells, 0);
            for (size_t c = 0; c < cells; c++)
            {
                if (seg[c] >= 0)
                    label[c] = S0[seg[c]] + tpar[c] * L[seg[c]];
                inside[c] = best[c] <= W ? 1 : 0;
            }
        }

        // Free distance from p along +N before leaving the area or entering another part.
        float Extent(V2 p, V2 N, float maxD) const
        {
            int i, j;
            if (!CellAt(p.x, p.y, i, j) || seg[(size_t)i * nx + j] < 0)
                return 0.0f;
            size_t c0 = (size_t)i * nx + j;
            float sHere = label[c0];
            int kHere = seg[c0];
            float d = 0.0f;
            while (d < maxD)
            {
                V2 q = p + N * (d + h);
                if (!CellAt(q.x, q.y, i, j))
                    break;
                size_t c = (size_t)i * nx + j;
                if (!inside[c] || Far(label[c], sHere, seg[c], kHere))
                    break;
                d += h;
            }
            return d;
        }

        void Extract(int smoothIters, float clearance, std::vector<Polyline>& out, IssueSet& issues) const
        {
            std::vector<V2> nodes;
            auto X = [&](int j) { return x0 + j * h; };
            auto Y = [&](int i) { return y0 + i * h; };

            // One node per grid edge the wall crosses: an outer boundary (inside != inside) or a shared
            // wall (both inside, different parts: placed where the two parts' fields are equal).
            auto edgeNode = [&](size_t ca, size_t cb, float ax, float ay, float bx, float by, bool horizontal) -> int
            {
                bool ia = inside[ca] != 0, ib = inside[cb] != 0;
                float fa = best[ca], fb = best[cb];
                float t = 0.0f, clr = big;
                if (ia != ib)
                {
                    float den = fb - fa;
                    t = fabsf(den) > 1e-12f && fa < big * 0.5f && fb < big * 0.5f ? Clamp((W - fa) / den, 0.0f, 1.0f) : 0.5f;
                }
                else if (ia && ib)
                {
                    int sa = std::max(seg[ca], 0), sb = std::max(seg[cb], 0);
                    if (!Far(label[ca], label[cb], sa, sb))
                        return -1;
                    float ga = fa - Field(sb, ax, ay);      // <= 0
                    float fAb = Field(sa, bx, by);
                    float gb = fAb - fb;                    // >= 0
                    t = Clamp(-ga / std::max(gb - ga, 1e-12f), 0.0f, 1.0f);
                    clr = fa + t * (fAb - fa);
                }
                else
                    return -1;
                V2 p = { ax + (horizontal ? t * h : 0.0f), ay + (horizontal ? 0.0f : t * h) };
                if (clr < 0.5f * bw + clearance)
                    issues.Add(p, issueOverlap, std::format("Shared wall only {:.2f} m from the road", std::max(clr, 0.0f)));
                nodes.push_back(p);
                return (int)nodes.size() - 1;
            };

            std::vector<int> Hid((size_t)ny * (nx - 1), -1), Vid((size_t)(ny - 1) * nx, -1);
            for (int i = 0; i < ny; i++)
                for (int j = 0; j < nx - 1; j++)
                    Hid[(size_t)i * (nx - 1) + j] = edgeNode((size_t)i * nx + j, (size_t)i * nx + j + 1, X(j), Y(i), X(j) + h, Y(i), true);
            for (int i = 0; i < ny - 1; i++)
                for (int j = 0; j < nx; j++)
                    Vid[(size_t)i * nx + j] = edgeNode((size_t)i * nx + j, (size_t)(i + 1) * nx + j, X(j), Y(i), X(j), Y(i) + h, false);

            // marching squares: two crossings link directly, more meet at a junction in the square centre
            std::vector<std::vector<int>> adj(nodes.size());
            auto link = [&](int a, int b)
            {
                if ((size_t)std::max(a, b) >= adj.size()) adj.resize(std::max(a, b) + 1);
                adj[a].push_back(b);
                adj[b].push_back(a);
            };
            for (int i = 0; i < ny - 1; i++)
                for (int j = 0; j < nx - 1; j++)
                {
                    int sq[4] = { Hid[(size_t)i * (nx - 1) + j], Vid[(size_t)i * nx + j + 1], Hid[(size_t)(i + 1) * (nx - 1) + j], Vid[(size_t)i * nx + j] };
                    int ids[4], cnt = 0;
                    for (int v : sq)
                        if (v >= 0) ids[cnt++] = v;
                    if (cnt < 2)
                        continue;
                    if (cnt == 2)
                        link(ids[0], ids[1]);
                    else
                    {
                        nodes.push_back({ X(j) + 0.5f * h, Y(i) + 0.5f * h });
                        int c = (int)nodes.size() - 1;
                        for (int k = 0; k < cnt; k++)
                            link(c, ids[k]);
                    }
                }
            adj.resize(nodes.size());

            // walk chains between junctions / ends, then the loops left
            std::unordered_set<uint64_t> used;
            auto edgeKey = [](int a, int b) { return ((uint64_t)(uint32_t)a << 32) | (uint32_t)b; };
            auto walk = [&](int a, int b)
            {
                std::vector<int> ch = { a, b };
                used.insert(edgeKey(a, b));
                used.insert(edgeKey(b, a));
                while (adj[b].size() == 2)
                {
                    int nb = adj[b][1] == a ? adj[b][0] : adj[b][1];
                    if (used.count(edgeKey(b, nb)))
                        break;
                    used.insert(edgeKey(b, nb));
                    used.insert(edgeKey(nb, b));
                    a = b;
                    b = nb;
                    ch.push_back(b);
                }
                return ch;
            };
            std::vector<std::pair<std::vector<int>, bool>> chains;
            for (int v = 0; v < (int)adj.size(); v++)
                if (!adj[v].empty() && adj[v].size() != 2)
                    for (int w : adj[v])
                        if (!used.count(edgeKey(v, w)))
                            chains.push_back({ walk(v, w), false });
            for (int v = 0; v < (int)adj.size(); v++)
                for (int w : adj[v])
                    if (!used.count(edgeKey(v, w)))
                    {
                        std::vector<int> ch = walk(v, w);
                        bool closed = ch.back() == ch.front();
                        if (closed)
                            ch.pop_back();
                        chains.push_back({ ch, closed });
                    }

            for (auto& [ch, closed] : chains)
            {
                std::vector<V2> Pn;
                for (int v : ch) Pn.push_back(nodes[v]);
                uint n = (uint)Pn.size();
                if (n < 2 || (!closed && Length(Pn.back() - Pn.front()) < 1e-6f && n < 3))
                    continue;
                for (int it = 0; it < smoothIters; it++)
                {
                    if (closed && n >= 3)
                    {
                        std::vector<V2> Q(n);
                        for (uint i = 0; i < n; i++)
                            Q[i] = Pn[i] * 0.5f + (Pn[(i + n - 1) % n] + Pn[(i + 1) % n]) * 0.25f;
                        Pn = Q;
                    }
                    else if (!closed && n >= 3)
                    {
                        std::vector<V2> Q = Pn;
                        for (uint i = 1; i + 1 < n; i++)
                            Q[i] = Pn[i] * 0.5f + (Pn[i - 1] + Pn[i + 1]) * 0.25f;
                        Pn = Q;
                    }
                }
                std::vector<V2> pl;
                if (closed)
                {
                    std::vector<V2> loop = Pn;
                    loop.push_back(Pn[0]);
                    pl = DouglasPeucker(loop, 0.004f);
                    pl.pop_back();
                    if (pl.size() < 3)
                        continue;
                }
                else
                {
                    pl = DouglasPeucker(Pn, 0.004f);
                    // push ends that sit on a junction outward so the walls overlap there
                    for (int end = 0; end < 2; end++)
                    {
                        int v = end == 0 ? ch.front() : ch.back();
                        if (adj[v].size() >= 3 && pl.size() >= 2)
                        {
                            V2& pe = end == 0 ? pl.front() : pl.back();
                            V2 pin = end == 0 ? pl[1] : pl[pl.size() - 2];
                            V2 e = pe - pin;
                            float el = Length(e);
                            if (el > 1e-9f)
                                pe = pe + e * (0.5f * bw / el);
                        }
                    }
                }
                if (PolylineLength(pl, closed) < std::max(2 * h, 0.02f))
                    continue;
                out.push_back({ pl, closed });
            }
        }
    };

    // ---------------------------------------------------------------------------------------------
    //  Small shapes
    // ---------------------------------------------------------------------------------------------

    // Marker disc: thin vertical rim, then a shallow cone up to a small flat top at the centre.
    static void DiscMesh(MeshSet& ms, float cx, float cy, float z0, float r, float h, int segs, float rTop, uint mat)
    {
        float rim = std::min(0.003f, 0.3f * h);
        rTop = std::min(std::max(rTop, 0.001f), 0.9f * r);
        float ringR[3] = { r, r, rTop };
        float ringZ[3] = { z0, z0 + rim, z0 + h };
        uint base = (uint)ms.pos.size();
        float d = 2.0f * r;
        auto uvOf = [&](V3 p) { return V2{ 0.5f + (p.x - cx) / d, 0.5f + (p.z - cy) / d }; };
        for (int ring = 0; ring < 3; ring++)
            for (int k = 0; k < segs; k++)
            {
                float a = 2 * pi * k / segs;
                ms.Add({ cx + ringR[ring] * cosf(a), ringZ[ring], cy + ringR[ring] * sinf(a) });
            }
        for (int ring = 0; ring < 2; ring++)
            for (int k = 0; k < segs; k++)
            {
                int k2 = (k + 1) % segs;
                uint i0 = base + ring * segs + k, i1 = base + ring * segs + k2, i2 = base + (ring + 1) * segs + k2, i3 = base + (ring + 1) * segs + k;
                float a = 2 * pi * (k + 0.5f) / segs;
                V3 radial = { cosf(a), 0.0f, sinf(a) };
                V3 hint = ring == 0 ? radial : radial + up;
                ms.AddQuad(i0, i1, i2, i3, uvOf(ms.pos[i0]), uvOf(ms.pos[i1]), uvOf(ms.pos[i2]), uvOf(ms.pos[i3]), mat, ring == 0 ? 1 : 2, hint);
            }
        std::vector<uint> f(segs);
        std::vector<V2> uv(segs);
        for (int k = 0; k < segs; k++) { f[k] = base + k; uv[k] = uvOf(ms.pos[f[k]]); }
        ms.AddFace(f.data(), uv.data(), segs, mat, 0, -up);                        // bottom
        for (int k = 0; k < segs; k++) { f[k] = base + 2 * segs + k; uv[k] = uvOf(ms.pos[f[k]]); }
        ms.AddFace(f.data(), uv.data(), segs, mat, 0, up);                         // top
    }

    static std::vector<V2> BorderProfile(const Components::Track& s)
    {
        if (s.borderType == borderRope)
        {
            float r = s.borderWidth * 0.5f;
            std::vector<V2> p;
            for (int k = 0; k < 8; k++)
            {
                float a = -pi / 2 + 2 * pi * k / 8;
                p.push_back({ r + r * cosf(a), r + r * sinf(a) });
            }
            return p;
        }
        float bw = s.borderWidth, bh = s.borderHeight;
        return { { 0.0f, 0.0f }, { bw, 0.0f }, { bw, bh }, { 0.0f, bh } };
    }

    // ---------------------------------------------------------------------------------------------
    //  Jumps
    // ---------------------------------------------------------------------------------------------
    enum Ease { easeLinear, easeSmooth, easeIn };
    static std::vector<V2> Ramp(float x0, float z0, float x1, float z1, int segs, Ease ease)
    {
        std::vector<V2> out;
        for (int k = 0; k <= segs; k++)
        {
            float t = (float)k / segs;
            float e = t;
            if (ease == easeSmooth) e = t * t * (3 - 2 * t);
            else if (ease == easeIn) e = z1 > z0 ? t * t : 1 - (1 - t) * (1 - t);
            out.push_back({ x0 + (x1 - x0) * t, z0 + (z1 - z0) * e });
        }
        return out;
    }
    static std::vector<V2> Bump(float x0, float length, float h, int segs)
    {
        std::vector<V2> out;
        for (int k = 0; k <= segs; k++)
            out.push_back({ x0 + length * k / segs, h * 0.5f * (1 - cosf(2 * pi * k / segs)) });
        return out;
    }
    static void Append(std::vector<V2>& a, const std::vector<V2>& b, uint skip = 0)
    {
        a.insert(a.end(), b.begin() + std::min((size_t)skip, b.size()), b.end());
    }

    // Closed-to-ground profiles (x along the track centred on 0, z up).
    static std::vector<std::vector<V2>> JumpProfiles(const Components::Track& s, uint j)
    {
        float h = std::max(s.jumpHeight[j], 0.01f);
        int sg = s.jumpSmooth[j] ? std::max(1, (int)s.jumpSegments[j]) : 1;
        Ease ease = s.jumpSmooth[j] ? easeSmooth : easeLinear;
        float up = std::max(s.jumpUpLength[j], 0.05f), top = std::max(s.jumpTopLength[j], 0.0f), down = std::max(s.jumpDownLength[j], 0.05f);
        switch (s.jumpType[j])
        {
        case jumpKicker:
        {
            float x0 = -up / 2;
            std::vector<V2> a = Ramp(x0, 0.0f, x0 + up, h, sg, s.jumpSmooth[j] ? easeIn : easeLinear);
            a.push_back({ x0 + up, 0.0f });
            return { a };
        }
        case jumpTabletop:
        {
            float L = up + top + down, x0 = -L / 2;
            std::vector<V2> a = Ramp(x0, 0.0f, x0 + up, h, sg, ease);
            Append(a, Ramp(x0 + up + top, h, x0 + L, 0.0f, sg, ease), top < 1e-4f ? 1 : 0);
            return { a };
        }
        case jumpDouble:
        {
            float back = std::min(h, up);      // ~45 degree inner faces
            float halfTop = top * 0.5f;
            float gap = std::max(s.jumpGap[j], 0.0f);
            float L = up + halfTop + back + gap + back + halfTop + down;
            float x = -L / 2;
            std::vector<V2> A = Ramp(x, 0.0f, x + up, h, sg, ease);
            x += up + halfTop;
            Append(A, Ramp(x, h, x + back, 0.0f, 1, easeLinear), halfTop > 1e-4f ? 0 : 1);
            x += back + gap;
            std::vector<V2> B = Ramp(x, 0.0f, x + back, h, 1, easeLinear);
            x += back + halfTop;
            Append(B, Ramp(x, h, x + down, 0.0f, sg, ease), halfTop > 1e-4f ? 0 : 1);
            return { A, B };
        }
        case jumpBump:
        {
            float bl = std::max(s.jumpBumpLength[j], 0.05f);
            return { Bump(-bl / 2, bl, h, std::max(sg, 8)) };
        }
        case jumpWhoops:
        {
            float bl = std::max(s.jumpBumpLength[j], 0.05f);
            uint count = std::max(1u, std::min(s.jumpBumpCount[j], 50u));
            float L = count * bl;
            std::vector<std::vector<V2>> out;
            for (uint i = 0; i < count; i++)
                out.push_back(Bump(-L / 2 + i * bl, bl, h, std::max(sg, 8)));
            return out;
        }
        case jumpSteps:
        {
            // A tabletop whose landing is a staircase: take-off ramp, flat top, then `count` equal
            // risers down to the floor, the treads between them spread over the landing length.
            uint steps = std::max(1u, std::min(s.jumpBumpCount[j], 50u));
            float stairs = steps > 1 ? down : 0.0f;
            float L = up + top + stairs, x0 = -L / 2;
            std::vector<V2> a = Ramp(x0, 0.0f, x0 + up, h, sg, ease);
            float x = x0 + up + top;
            if (top > 1e-4f)
                a.push_back({ x, h });
            float tread = steps > 1 ? stairs / (steps - 1) : 0.0f;
            for (uint k = 1; k <= steps; k++)
            {
                float z = h * (1.0f - (float)k / steps);
                a.push_back({ x, z });                 // riser
                if (k < steps)
                {
                    x += tread;
                    a.push_back({ x, z });             // tread
                }
            }
            return { a };
        }
        }
        return {};
    }

    // Arc positions along a jump profile that get duct tape: ground contacts, the lip at the top of
    // every climb, the edge where every descent starts, and any sharp corner.
    static std::vector<float> TapeKeys(const std::vector<V2>& prof, const std::vector<float>& along)
    {
        uint m = (uint)prof.size();
        std::vector<float> ang;
        for (uint k = 0; k + 1 < m; k++)
            ang.push_back(atan2f(prof[k + 1].y - prof[k].y, prof[k + 1].x - prof[k].x));
        float flat = 5.0f * pi / 180.0f;
        std::vector<float> keys = { 0.0f };
        for (uint i = 1; i + 1 < m; i++)
        {
            float a0 = ang[i - 1], a1 = ang[i];
            bool lip = a0 > flat && a1 <= flat;
            bool edge = a0 >= -flat && a1 < -flat;
            bool kink = fabsf(a1 - a0) > 25.0f * pi / 180.0f;
            if (lip || edge || kink)
                keys.push_back(along[i]);
        }
        keys.push_back(along.back());
        std::sort(keys.begin(), keys.end());
        std::vector<float> out;
        for (float s : keys)
            if (out.empty() || s - out.back() > 0.03f)
                out.push_back(s);
        return out;
    }

    // One jump, in track local space: profile x along Tj, y across along Nj, centred on c. The riding
    // surface is a grid of about res: worn along the profile normal (never deeper than half the
    // height above the ground), then draped over the ground. Each profile segment is its own
    // smoothing group. The tape is laid on that final surface.
    static void JumpMesh(MeshSet& ms, const std::vector<std::vector<V2>>& profiles, float w, float res, Wear wear, const Relief& relief,
                         bool tape, float tapeWidth, V2 c, V2 Tj, V2 Nj)
    {
        auto P = [&](float x, float y, float z) { return Ground(c + Tj * x + Nj * y, z); };
        auto groundAt = [&](float x, float y) { return relief.Flat() ? 0.0f : relief.At(c + Tj * x + Nj * y); };
        V3 T3 = Flat(Tj), N3 = Flat(Nj);
        uint cols = std::max(1u, std::min((uint)ceilf(2.0f * w / res), 512u));
        auto across = [&](uint col) { return -w + 2.0f * w * col / cols; };
        int group = 1;
        for (const std::vector<V2>& raw : profiles)
        {
            std::vector<V2> prof = { raw[0] };
            for (uint k = 1; k < (uint)raw.size(); k++)
                if (Length(raw[k] - prof.back()) > 1e-6f)
                    prof.push_back(raw[k]);
            uint m = (uint)prof.size();
            if (m < 3)
                continue;
            std::vector<float> along = { 0.0f };
            for (uint k = 1; k < m; k++)
                along.push_back(along.back() + Length(prof[k] - prof[k - 1]));
            float total = along.back();
            if (total < 1e-6f)
                continue;
            wear.keys = TapeKeys(prof, along);
            auto offset = [&](float u, float y, float height)
            {
                return wear.depth > 0.0f ? wear.At(u, y) * Clamp(height / (2.0f * wear.depth), 0.0f, 1.0f) : 0.0f;
            };
            auto segNormal = [&](uint k)
            {
                V2 d = prof[k + 1] - prof[k];
                float L = Length(d);
                if (L < 1e-12f) L = 1.0f;
                return V2{ -d.y / L, d.x / L };       // left of the travel direction = outward
            };
            auto vertexNormal = [&](uint k) { return Normalize(segNormal(k > 0 ? k - 1 : 0) + segNormal(std::min(k, m - 2))); };

            // riding surface: rows along the profile, every profile point plus subdivisions
            struct Row { float u; V2 p, n; uint seg; };
            std::vector<Row> rows;
            for (uint k = 0; k + 1 < m; k++)
            {
                uint sub = std::max(1u, std::min((uint)ceilf((along[k + 1] - along[k]) / res), 512u));
                for (uint i = 0; i < sub; i++)
                {
                    float t = (float)i / sub;
                    rows.push_back({ along[k] + (along[k + 1] - along[k]) * t, Lerp(prof[k], prof[k + 1], t), i == 0 ? vertexNormal(k) : segNormal(k), k });
                }
            }
            rows.push_back({ total, prof[m - 1], vertexNormal(m - 1), m - 2 });
            uint R = (uint)rows.size();
            std::vector<uint> grid(R * (cols + 1)), GL(R), GR(R);
            for (uint r = 0; r < R; r++)
            {
                const Row& row = rows[r];
                for (uint col = 0; col <= cols; col++)
                {
                    float y = across(col), d = offset(row.u, y, row.p.y);
                    float g = groundAt(row.p.x, y);
                    grid[r * (cols + 1) + col] = ms.Add(P(row.p.x + row.n.x * d, y, g + row.p.y + row.n.y * d));
                }
                V3 l = ms.pos[grid[r * (cols + 1)]], rr = ms.pos[grid[r * (cols + 1) + cols]];
                GL[r] = ms.Add({ l.x, groundAt(row.p.x, -w), l.z });
                GR[r] = ms.Add({ rr.x, groundAt(row.p.x, w), rr.z });
            }
            auto V = [&](uint r, uint col) { return grid[r * (cols + 1) + col]; };
            V2 z = {};
            for (uint r = 0; r + 1 < R; r++)
            {
                V2 sn = segNormal(rows[r].seg);
                V3 outward = T3 * sn.x + up * sn.y;
                for (uint col = 0; col < cols; col++)
                    ms.AddQuad(V(r, col), V(r + 1, col), V(r + 1, col + 1), V(r, col + 1), z, z, z, z, matRoad, group + (int)rows[r].seg, outward);   // riding surface
                if (rows[r].p.y > 1e-6f || rows[r + 1].p.y > 1e-6f)
                {
                    // sides, as strips down to the ground: the area under a profile is not always star shaped
                    ms.AddQuad(GL[r], V(r, 0), V(r + 1, 0), GL[r + 1], z, z, z, z, matRoad, 0, -N3);
                    ms.AddQuad(GR[r], V(r, cols), V(r + 1, cols), GR[r + 1], z, z, z, z, matRoad, 0, N3);
                }
            }
            ms.AddQuad(GL[0], GR[0], GR[R - 1], GL[R - 1], z, z, z, z, matRoad, 0, -up);       // bottom
            group += (int)m;

            if (!tape)
                continue;
            // Thin closed slabs of tape (0.3-2 mm above the riding surface) wrapping the profile around each
            // key edge. Every sample is a point of the final surface: a row, or interpolated between two.
            struct Sample { uint r; float t; V2 n; };
            auto sampleAt = [&](float u)
            {
                uint r = 0;
                while (r + 2 < R && rows[r + 1].u <= u)
                    r++;
                float span = rows[r + 1].u - rows[r].u;
                return Sample{ r, span < 1e-9f ? 0.0f : Clamp((u - rows[r].u) / span, 0.0f, 1.0f), segNormal(rows[r].seg) };
            };
            const float loOff = 0.0003f, hiOff = 0.002f;
            for (float s : wear.keys)
            {
                float a = std::max(0.0f, s - tapeWidth / 2), b = std::min(total, s + tapeWidth / 2);
                if (b - a < 1e-4f)
                    continue;
                std::vector<Sample> samples = { sampleAt(a) };
                for (uint r = 0; r < R; r++)
                    if (a + 1e-6f < rows[r].u && rows[r].u < b - 1e-6f)
                        samples.push_back({ r, 0.0f, rows[r].n });
                samples.push_back(sampleAt(b));
                uint base0 = (uint)ms.pos.size();
                for (const Sample& sm : samples)
                {
                    V3 n3 = T3 * sm.n.x + up * sm.n.y;
                    uint r1 = std::min(sm.r + 1, R - 1);
                    for (uint col = 0; col <= cols; col++)
                    {
                        V3 p0 = ms.pos[V(sm.r, col)], p1 = ms.pos[V(r1, col)];
                        V3 p = p0 + (p1 - p0) * sm.t;
                        for (float off : { loOff, hiOff })
                            ms.Add(p + n3 * off);
                    }
                }
                auto T = [&](uint i, uint col, uint hi) { return base0 + (i * (cols + 1) + col) * 2 + hi; };
                uint n = (uint)samples.size();
                for (uint i = 0; i + 1 < n; i++)
                {
                    V3 outward = T3 * samples[i].n.x + up * samples[i].n.y;
                    for (uint col = 0; col < cols; col++)
                    {
                        ms.AddQuad(T(i, col, 1), T(i + 1, col, 1), T(i + 1, col + 1, 1), T(i, col + 1, 1), z, z, z, z, matTape, 0, outward);    // top
                        ms.AddQuad(T(i, col, 0), T(i, col + 1, 0), T(i + 1, col + 1, 0), T(i + 1, col, 0), z, z, z, z, matTape, 0, -outward);   // bottom
                    }
                    ms.AddQuad(T(i, 0, 0), T(i + 1, 0, 0), T(i + 1, 0, 1), T(i, 0, 1), z, z, z, z, matTape, 0, -N3);                         // side -Y
                    ms.AddQuad(T(i, cols, 0), T(i, cols, 1), T(i + 1, cols, 1), T(i + 1, cols, 0), z, z, z, z, matTape, 0, N3);              // side +Y
                }
                V2 t0 = { samples.front().n.y, -samples.front().n.x }, t1 = { samples.back().n.y, -samples.back().n.x };
                for (uint col = 0; col < cols; col++)
                {
                    ms.AddQuad(T(0, col, 0), T(0, col, 1), T(0, col + 1, 1), T(0, col + 1, 0), z, z, z, z, matTape, 0, -(T3 * t0.x + up * t0.y));    // end caps
                    ms.AddQuad(T(n - 1, col, 0), T(n - 1, col + 1, 0), T(n - 1, col + 1, 1), T(n - 1, col, 1), z, z, z, z, matTape, 0, T3 * t1.x + up * t1.y);
                }
            }
        }
    }

    // Point, tangent and half width at arc length u along the resampled centerline.
    static void FrameAt(const Build& b, float u, V2& p, V2& t, float& hw)
    {
        int n = (int)b.pts.size();
        float f = u / b.ds;
        if (b.cyclic)
        {
            f = fmodf(f, (float)n);
            if (f < 0) f += n;
        }
        else
            f = Clamp(f, 0.0f, (float)(n - 1));
        int i0 = std::min((int)floorf(f), n - 1);
        int i1 = b.cyclic ? (i0 + 1) % n : std::min(i0 + 1, n - 1);
        float a = f - i0;
        p = Lerp(b.pts[i0], b.pts[i1], a);
        t = Normalize(Lerp(b.tans[i0], b.tans[i1], a));
        hw = b.hws[i0] * (1 - a) + b.hws[i1] * a;
    }

    // Arc length of the centerline point nearest to q.
    static float NearestArc(const Build& b, V2 q)
    {
        int best = 0;
        float bestD = big;
        for (int i = 0; i < (int)b.pts.size(); i++)
        {
            float d = Dot(b.pts[i] - q, b.pts[i] - q);
            if (d < bestD) { bestD = d; best = i; }
        }
        float u = best * b.ds + Dot(q - b.pts[best], b.tans[best]);
        if (b.cyclic)
        {
            u = fmodf(u, b.total);
            if (u < 0) u += b.total;
        }
        else
            u = Clamp(u, 0.0f, b.total);
        return u;
    }

    // Start arc length and length of the centerline from clicked point i to the next one.
    static void SegmentSpan(const Build& b, uint i, float& a0, float& span)
    {
        uint n = (uint)b.pointArc.size();
        a0 = b.pointArc[i];
        span = b.pointArc[(i + 1) % n] - a0;
        if (b.cyclic && span < 0.0f)
            span += b.total;
    }
    static uint SegmentCount(const Build& b)
    {
        uint n = (uint)b.pointArc.size();
        return n < 2 ? 0 : b.cyclic ? n : n - 1;
    }

    // Arc length of jump j along the centerline.
    static float JumpArc(const Build& b, const Components::Track& s, uint j)
    {
        if (s.jumpDistance[j] >= 0.0f)
            return s.jumpDistance[j];
        uint segs = SegmentCount(b);
        if (segs == 0)
            return 0.0f;
        float a0, span;
        SegmentSpan(b, std::min(s.jumpSegment[j], segs - 1), a0, span);
        return a0 + Clamp(s.jumpAlong[j], 0.0f, 1.0f) * span;
    }

    // The segment and fraction along it of arc length u.
    static void ArcToSegment(const Build& b, float u, uint& segment, float& along)
    {
        segment = 0;
        along = 0.0f;
        for (uint i = 0; i < SegmentCount(b); i++)
        {
            float a0, span;
            SegmentSpan(b, i, a0, span);
            float d = u - a0;
            if (b.cyclic)
                d = fmodf(fmodf(d, b.total) + b.total, b.total);
            if (d >= 0.0f && d <= span + 1e-4f)
            {
                segment = i;
                along = span > 0.0f ? Clamp(d / span, 0.0f, 1.0f) : 0.0f;
                return;
            }
        }
    }

    // Where jump j sits: centre, its axes (reversed jumps point backwards) and half width.
    static bool JumpFrame(const Build& b, const Components::Track& s, uint j, V2& c, V2& Tj, V2& Nj, float& w)
    {
        if (b.pts.size() < 2)
            return false;
        V2 p, T;
        float hw;
        FrameAt(b, JumpArc(b, s, j), p, T, hw);
        V2 N = Left(T);
        c = p + N * s.jumpOffset[j];
        Tj = s.jumpReverse[j] ? -T : T;
        Nj = s.jumpReverse[j] ? -N : N;
        w = (s.jumpWidth[j] > 0.0f ? s.jumpWidth[j] : 2.0f * hw) * 0.5f;
        return true;
    }

    // ---------------------------------------------------------------------------------------------
    //  The whole track
    // ---------------------------------------------------------------------------------------------
    static float PolylineDistance(const Polyline& l, V2 p, V2* nearest = nullptr)
    {
        float best = big;
        uint n = (uint)l.pts.size();
        uint segs = l.closed ? n : n - 1;
        for (uint i = 0; i < segs; i++)
        {
            V2 a = l.pts[i], d = l.pts[(i + 1) % n] - a;
            float L2 = Dot(d, d);
            V2 q = L2 < 1e-12f ? a : a + d * Clamp(Dot(p - a, d) / L2, 0.0f, 1.0f);
            float dist = Length(q - p);
            if (dist < best)
            {
                best = dist;
                if (nearest) *nearest = q;
            }
        }
        return best;
    }

    // The wall nearest to p, if closer than reach, else -1.
    // Cuts every wall into equal open chunks of at most maxLength, so they can be removed one by one.
    // Cuts fall inside a segment: both sides end square to the same direction and meet exactly.
    static std::vector<Polyline> SplitWalls(const std::vector<Polyline>& walls, float maxLength)
    {
        std::vector<Polyline> out;
        for (const Polyline& w : walls)
        {
            std::vector<V2> pts = w.pts;
            if (w.closed && !pts.empty())
                pts.push_back(pts[0]);
            float total = 0.0f;
            for (uint i = 1; i < (uint)pts.size(); i++)
                total += Length(pts[i] - pts[i - 1]);
            uint chunks = std::max(1u, (uint)ceilf(total / maxLength));
            if (chunks == 1 || pts.size() < 2)
            {
                out.push_back(w);
                continue;
            }
            float len = total / chunks, along = 0.0f;
            Polyline chunk;
            chunk.pts.push_back(pts[0]);
            for (uint i = 1; i < (uint)pts.size(); i++)
            {
                V2 a = pts[i - 1], b = pts[i];
                float segL = Length(b - a), at = 0.0f;
                while (along + (segL - at) > len && segL > 1e-9f)
                {
                    at += len - along;
                    V2 cut = Lerp(a, b, at / segL);
                    chunk.pts.push_back(cut);
                    out.push_back(chunk);
                    chunk.pts = { cut };
                    along = 0.0f;
                }
                along += segL - at;
                chunk.pts.push_back(b);
            }
            if (chunk.pts.size() >= 2 && along > 1e-4f)
                out.push_back(chunk);
            else if (!out.empty())
                out.back().pts.back() = pts.back();    // rounding left a sliver: the last chunk ends on the wall's end
        }
        return out;
    }

    static int NearestWall(const std::vector<Polyline>& walls, V2 p, float reach)
    {
        int found = -1;
        for (uint k = 0; k < (uint)walls.size(); k++)
        {
            float d = PolylineDistance(walls[k], p);
            if (d < reach)
            {
                reach = d;
                found = (int)k;
            }
        }
        return found;
    }

    // A removal point keeps hold of its wall while the track is edited, within this distance.
    static const float removedWallReach = 0.5f;
    static const float wallChunkLength = 4.0f;    // walls are cut into chunks of at most this, each removable by hand

    static std::vector<bool> RemovedWalls(const Components::Track& s, const std::vector<Polyline>& walls)
    {
        std::vector<bool> removed(walls.size(), false);
        for (uint j = 0; j < std::min(s.removedWallCount, (uint)TRACK_MAX_REMOVED_WALLS); j++)
        {
            int k = NearestWall(walls, { s.removedWallX[j], s.removedWallZ[j] }, removedWallReach);
            if (k >= 0)
                removed[k] = true;
        }
        return removed;
    }

    static std::shared_ptr<Build> Generate(const Components::Track& s, Options opt)
    {
        ZoneScopedN("TrackGenerate");
        auto start = std::chrono::steady_clock::now();
        auto out = std::make_shared<Build>();
        Build& b = *out;

        std::vector<V2> cornerIssues;
        if (!SampleCenterline(s, b, cornerIssues))
        {
            b.message = s.pointCount < 2 ? "Draw at least 2 points" : "Centerline too short";
            return out;
        }
        ComputeCurvature(b);
        uint n = (uint)b.pts.size();
        float tile = std::max(s.uvTile, 0.01f);
        bool cyclic = b.cyclic;
        float ds = b.ds;
        uint nseg = cyclic ? n : n - 1;
        IssueSet issues{ b.issues };
        float border = BorderWidth(s);

        // sections (same boundaries the add-on used for its checkpoints)
        int nSections = std::max(1, (int)(b.total / std::max(s.sectionLength, 1.0f)));
        std::vector<int> bounds;
        for (int k = 0; k < nSections; k++)
            bounds.push_back((int)roundf((float)k * nseg / nSections));
        bounds.push_back((int)nseg);
        std::sort(bounds.begin(), bounds.end());
        bounds.erase(std::unique(bounds.begin(), bounds.end()), bounds.end());
        auto ringIdx = [&](int s0, int s1)
        {
            std::vector<int> idx;
            for (int i = s0; i <= s1; i++) idx.push_back(i % (int)n);
            return idx;
        };

        std::unique_ptr<CellWalls> cells;
        if (s.wallMode == wallCells && opt.walls)
        {
            ZoneScopedN("TrackCellWalls");
            cells = std::make_unique<CellWalls>();
            cells->Init(b, s, border, s.wallResolution * (opt.preview ? 2.0f : 1.0f));
        }

        // ---- the ground: the carpet strips; the road must stay on them
        CarpetArea(s, b.areaMin, b.areaMax);
        V2 groundMin = b.areaMin, groundMax = b.areaMax;
        float roadArea = 0.0f;
        for (uint i = 0; i < n; i++)
        {
            roadArea += 2.0f * b.hws[i] * ds;
            for (int side : { 1, -1 })
            {
                V2 e = b.pts[i] + b.nors[i] * (side * (b.hws[i] + border));
                if (e.x < groundMin.x || e.x > groundMax.x || e.y < groundMin.y || e.y > groundMax.y)
                    issues.Add(e, issueOutside, "The road leaves the carpet - move the points inside");
            }
        }

        // ---- surface relief of the ground: waviness everywhere; potholes, bumps and cracks on dirt,
        //      scattered over the whole ground at the road's density
        float fine = std::max(s.surfaceResolution, 0.005f);
        Relief relief;
        relief.seed = Hash(s.surfaceSeed);
        relief.waviness = opt.preview ? 0.0f : std::max(s.waviness, 0.0f);
        relief.wavinessLength = std::max(s.wavinessLength, 0.05f);
        if (!opt.preview && IsDirt(s) && s.crackDepth > 0.0f)
        {
            relief.cracks = Clamp(s.cracks, 0.0f, 1.0f);
            relief.crackDepth = s.crackDepth;
            relief.crackHalfWidth = 0.5f * std::max(s.crackWidth, 2.0f * fine);
            relief.crackSpacing = std::max(s.crackSpacing, 0.05f);
        }
        float groundArea = (groundMax.x - groundMin.x) * (groundMax.y - groundMin.y);
        auto scatter = [&](float per10m, float size, float h, uint stream)
        {
            if (opt.preview || !IsDirt(s) || per10m <= 0.0f || h == 0.0f || roadArea <= 0.0f)
                return;
            uint count = (uint)std::min(roundf(per10m * b.total / 10.0f * groundArea / roadArea), 50000.0f);
            for (uint k = 0; k < count; k++)
            {
                uint id = (stream << 24) + k * 4;
                Feature f;
                f.c = { groundMin.x + (groundMax.x - groundMin.x) * Random01(id, relief.seed), groundMin.y + (groundMax.y - groundMin.y) * Random01(id + 2, relief.seed) };
                f.r = 0.5f * std::max(size, 0.02f) * (0.6f + 0.8f * Random01(id + 1, relief.seed));
                f.h = h * (0.5f + 0.5f * Random01(id + 3, relief.seed));
                relief.features.push_back(f);
                b.relief.push_back({ f.c.x, f.c.y, h < 0.0f ? -f.r : f.r });
            }
        };
        scatter(s.potholes, s.potholeSize, -s.potholeDepth, 1);
        scatter(s.bumps, s.bumpSize, s.bumpHeight, 2);
        relief.Bucket(groundMin, groundMax);
        float res = relief.Flat() ? big : fine;
        // pieces standing on the ground (borders, curbs, discs, start line, jumps) follow it
        auto drape = [&](MeshSet& ms)
        {
            if (!relief.Flat())
                for (V3& p : ms.pos)
                    p.y += relief.At({ p.x, p.z });
        };

        // ---- borders: shared cell walls, or battens / rope following both road edges
        if (s.borderType != borderNone)
        {
            std::vector<V2> prof = BorderProfile(s);
            bool rope = s.borderType == borderRope;
            uint mat = rope ? matRope : matBorder;
            int group = rope ? 1 : 0;
            if (cells)
            {
                cells->Extract((int)s.wallSmooth, s.clearance, b.walls, issues);
                b.walls = SplitWalls(b.walls, wallChunkLength);
                b.wallRemoved = RemovedWalls(s, b.walls);
                if (opt.meshes)
                    for (uint k = 0; k < (uint)b.walls.size(); k++)
                    {
                        if (b.wallRemoved[k])
                            continue;
                        Piece piece;
                        piece.name = std::format("Wall_{:03}", k);
                        SweepPolyline(piece.mesh, b.walls[k].pts, b.walls[k].closed, prof, 0.5f * border, tile, true, true, 0.0f, mat, group);
                        drape(piece.mesh);
                        b.pieces.push_back(std::move(piece));
                    }
            }
            else if (opt.meshes)
            {
                uint mats[2] = { mat, mat };
                for (uint sec = 0; sec + 1 < (uint)bounds.size(); sec++)
                {
                    std::vector<int> idxs = ringIdx(bounds[sec], bounds[sec + 1]);
                    for (int side : { 1, -1 })
                    {
                        Piece piece;
                        piece.name = std::format("Border{}_S{:02}", side > 0 ? "L" : "R", sec);
                        Sweep(piece.mesh, b, side, prof, idxs, false, tile, mats, [](uint) { return 0; }, false, bounds[sec] * ds, group);
                        drape(piece.mesh);
                        b.pieces.push_back(std::move(piece));
                    }
                }
            }
        }

        // ---- curbs (vibreurs): red/white stripes or marker discs on the inside of tight corners
        if (s.curbs)
        {
            float thr = 1.0f / std::max(s.curbRadius, 0.01f);
            std::vector<bool> flags(n);
            std::vector<int> signs(n);
            for (uint i = 0; i < n; i++)
            {
                flags[i] = fabsf(b.curv[i]) > thr;
                signs[i] = b.curv[i] > 0 ? 1 : -1;
            }
            float cw = s.curbWidth, ch = s.curbHeight;
            float co = s.curbOffset;
            std::vector<V2> cprof = { { co - cw, 0.0f }, { co, 0.0f }, { co, ch }, { co - cw * 0.7f, ch } };
            int ext = (int)roundf(s.curbExtend / ds);
            float stripeLen = std::max(s.curbStripe, 0.01f);
            bool discs = s.curbStyle == curbDiscs;
            float dr = 0.5f * s.discDiameter;
            // only direct neighbours may overlap, so two alternating heights avoid z-fighting
            float dsp = std::max(s.discDiameter + s.discGap, 0.5f * s.discDiameter + 0.005f);
            std::vector<V2> allDiscs;
            uint k = 0;
            auto runs = FindRuns(flags, signs, cyclic);
            for (auto& [runIdx, sg] : runs)
            {
                std::vector<int> idxs = ExtendRun(runIdx, ext, (int)n, cyclic);
                if (idxs.size() < 2)
                    continue;
                if (!discs)
                {
                    Polyline line;
                    for (int i : idxs)
                        line.pts.push_back(b.pts[i] + b.nors[i] * (sg * (b.hws[i] - cw + co)));
                    b.curbLines.push_back(line);
                    if (opt.meshes)
                    {
                        Piece piece;
                        piece.name = std::format("Curb_{:03}", k++);
                        uint mats[2] = { matCurbRed, matCurbWhite };
                        Sweep(piece.mesh, b, sg, cprof, idxs, false, tile, mats,
                              [&](uint a) { return (uint)((int)(a * ds / stripeLen) % 2); }, true, 0.0f, 0);
                        drape(piece.mesh);
                        b.pieces.push_back(std::move(piece));
                    }
                    continue;
                }
                // Path of the disc centres, on the inside of the corner: the outer disc edge sits on the
                // road edge (+ overhang), whatever the walls do.
                std::vector<V2> path;
                for (int i : idxs)
                    path.push_back(b.pts[i] + b.nors[i] * (sg * (b.hws[i] - dr + s.discOffset)));
                std::vector<float> cum = { 0.0f };
                for (uint a = 1; a < (uint)path.size(); a++)
                    cum.push_back(cum.back() + Length(path[a] - path[a - 1]));
                auto at = [&](float u)
                {
                    uint a = 0;
                    while (a < (uint)cum.size() - 2 && cum[a + 1] < u)
                        a++;
                    float segL = cum[a + 1] - cum[a];
                    float t = segL < 1e-9f ? 0.0f : Clamp((u - cum[a]) / segL, 0.0f, 1.0f);
                    return Lerp(path[a], path[a + 1], t);
                };
                // discs spaced by their real centre-to-centre distance (the path is much shorter than
                // the centerline in tight corners)
                auto place = [&](float u0)
                {
                    std::vector<float> us = { u0 };
                    V2 last = at(u0);
                    float u = u0;
                    while (true)
                    {
                        u += 0.01f;
                        if (u > cum.back())
                            return us;
                        if (Length(at(u) - last) >= dsp)
                        {
                            float lo = u - 0.01f, hi = u;
                            for (int it = 0; it < 8; it++)
                            {
                                float mid = 0.5f * (lo + hi);
                                if (Length(at(mid) - last) >= dsp) hi = mid; else lo = mid;
                            }
                            u = hi;
                            us.push_back(u);
                            last = at(u);
                        }
                    }
                };
                std::vector<float> us = place(0.0f);
                us = place(0.5f * (cum.back() - us.back()));     // centre the row on the run
                Piece piece;
                piece.name = std::format("Discs_{:03}", k++);
                const uint hullSegments = 8;
                DiscMesh(piece.hull, 0.0f, 0.0f, 0.0f, dr, s.discHeight, hullSegments, 0.5f * s.discTopDiameter, 0);
                uint placed = 0;
                for (float u : us)
                {
                    V2 q = at(u);
                    bool duplicate = false;     // neighbouring runs (curb extend) may reach the same spot
                    for (V2 o : allDiscs)
                        if (Dot(q - o, q - o) < (dsp - 0.005f) * (dsp - 0.005f)) { duplicate = true; break; }
                    if (duplicate)
                        continue;
                    float z0 = 0.001f * (placed % 2);
                    placed++;
                    allDiscs.push_back(q);
                    b.discs.push_back({ q.x, q.y, dr });
                    if (opt.meshes)
                    {
                        DiscMesh(piece.mesh, q.x, q.y, z0, dr, s.discHeight, opt.preview ? 6 : std::max(6, std::min((int)s.discSegments, 64)), 0.5f * s.discTopDiameter, matDisc);
                        piece.hullAt.push_back({ q.x, z0 + (relief.Flat() ? 0.0f : relief.At(q)), q.y });
                    }
                }
                if (opt.meshes && placed > 0)
                {
                    drape(piece.mesh);
                    b.pieces.push_back(std::move(piece));
                }
            }
        }

        // A gate across the road at sample i: with cell walls it spans the whole cell, wall to wall.
        auto gateAt = [&](uint i)
        {
            Gate g;
            V2 p = b.pts[i], N = b.nors[i];
            float hw = b.hws[i];
            g.dir = b.tans[i];
            if (cells)
            {
                float mxd = hw + cells->W;
                float el = cells->Extent(p, N, mxd), er = cells->Extent(p, -N, mxd);
                g.pos = p + N * (0.5f * (el - er));
                g.halfWidth = 0.5f * (el + er) + 0.5f * border;
            }
            else
            {
                g.pos = p;
                g.halfWidth = hw + border;
            }
            return g;
        };

        // ---- checkpoints: the lap timer wants every one of them, in order, for a lap to count
        if (s.checkpoints)
        {
            int count = std::max(1, (int)(b.total / std::max(s.checkpointSpacing, 1.0f)));
            for (int k = 1; k < count; k++)
                b.checkpoints.push_back(gateAt((uint)((int)roundf(k * b.total / count / ds) % (int)n)));
        }

        // ---- start line (a white quad, and the lap timer gate)
        if (s.startLine)
        {
            V2 p = b.pts[0], T = b.tans[0], N = b.nors[0];
            float hw = b.hws[0];
            Gate g = gateAt(0);
            b.hasStart = true;
            b.startDir = g.dir;
            b.startPos = g.pos;
            b.startHalfWidth = g.halfWidth;
            if (opt.meshes)
            {
                Piece piece;
                piece.name = "StartLine";
                piece.collider = false;
                MeshSet& ms = piece.mesh;
                // A checkered strip across the road, two rows of ~10 cm squares (white: the CurbWhite
                // material, black: Rope), raised 3 mm above the carpet so it never z-fights with it.
                int cols = std::max(2, (int)roundf(2.0f * hw / 0.1f));
                float sq = 2.0f * hw / cols;
                for (int row = 0; row < 2; row++)
                    for (int col = 0; col < cols; col++)
                    {
                        float a0 = (row - 1) * sq, a1 = row * sq;           // along the track
                        float b0 = -hw + col * sq, b1 = b0 + sq;            // across (left = +N)
                        uint mat = (row + col) % 2 ? matCurbWhite : matRope;
                        V2 c[4] = { p + T * a0 + N * b0, p + T * a1 + N * b0, p + T * a1 + N * b1, p + T * a0 + N * b1 };
                        uint lo[4], hi[4];
                        for (int k = 0; k < 4; k++)
                        {
                            lo[k] = ms.Add(Ground(c[k], -0.001f));
                            hi[k] = ms.Add(Ground(c[k], 0.003f));
                        }
                        ms.AddQuad(hi[0], hi[1], hi[2], hi[3], { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, mat, 0, up);
                        V3 sideHint[4] = { Flat(-N), Flat(T), Flat(N), Flat(-T) };
                        for (int k = 0; k < 4; k++)
                        {
                            int k2 = (k + 1) % 4;
                            ms.AddQuad(lo[k], lo[k2], hi[k2], hi[k], { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, mat, 0, sideHint[k]);
                        }
                    }
                drape(ms);
                b.pieces.push_back(std::move(piece));
            }
        }

        // ---- carpet: one mesh per strip, and a strip of tape over each seam. They share their edges and never
        //      overlap. A grid of about surfaceResolution when the ground has relief.
        if (opt.meshes)
        {
            uint strips = std::max(s.stripCount, 1u);
            float width = (groundMax.y - groundMin.y) / strips;
            float tape = Clamp(s.seamTape, 0.0f, 0.5f * width);
            uint gx = std::max(1u, std::min((uint)ceilf((groundMax.x - groundMin.x) / res), 4096u));
            auto band = [&](std::string name, float y0, float y1, uint mat)
            {
                Piece piece;
                piece.name = std::move(name);
                piece.collider = false;
                MeshSet& ms = piece.mesh;
                uint gy = std::max(1u, std::min((uint)ceilf((y1 - y0) / res), 4096u));
                for (uint y = 0; y <= gy; y++)
                    for (uint x = 0; x <= gx; x++)
                        ms.Add(Ground({ groundMin.x + (groundMax.x - groundMin.x) * x / gx, y0 + (y1 - y0) * y / gy }, 0.0f));
                drape(ms);
                auto uvOf = [&](uint k) { return V2{ ms.pos[k].x / tile, ms.pos[k].z / tile }; };
                for (uint y = 0; y < gy; y++)
                    for (uint x = 0; x < gx; x++)
                    {
                        uint a = y * (gx + 1) + x, c = a + gx + 1;
                        ms.AddQuad(a, a + 1, c + 1, c, uvOf(a), uvOf(a + 1), uvOf(c + 1), uvOf(c), mat, relief.Flat() ? 0 : 1, up);
                    }
                b.pieces.push_back(std::move(piece));
            };
            float y0 = groundMin.y;
            for (uint k = 0; k < strips; k++)
            {
                bool last = k + 1 == strips;
                float seam = groundMin.y + width * (k + 1);
                float y1 = last ? groundMax.y : seam - 0.5f * tape;
                band(std::format("Strip_{:02}", k), y0, y1, matRoad);
                y0 = last ? y1 : seam + 0.5f * tape;
                if (!last && tape > 0.0f)
                    band(std::format("Tape_{:02}", k), y1, y0, matTape);
            }

            V2 size = groundMax - groundMin;
            uint n = relief.Flat() ? 4 : std::min((uint)ceilf(std::max(size.x, size.y) / fine) + 1, 4096u);
            n = std::max((n + 1) & ~1u, 4u);   // a whole number of Jolt's 2 x 2 blocks
            b.carpetSamples = n;
            b.carpetHeights.assign(n * n, 0.0f);
            if (!relief.Flat())
                for (uint y = 0; y < n; y++)
                    for (uint x = 0; x < n; x++)
                        b.carpetHeights[y * n + x] = relief.At({ groundMin.x + size.x * x / (n - 1), groundMin.y + size.y * y / (n - 1) });
        }

        // ---- jumps
        for (uint j = 0; j < std::min(s.jumpCount, (uint)TRACK_MAX_JUMPS); j++)
        {
            V2 c, Tj, Nj;
            float w;
            if (!JumpFrame(b, s, j, c, Tj, Nj, w))
                continue;
            auto profiles = JumpProfiles(s, j);
            float x0 = big, x1 = -big;
            for (auto& prof : profiles)
                for (V2 p : prof) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); }
            if (x0 > big * 0.5f)
                continue;
            JumpPreview jp;
            jp.index = j;
            jp.centre = c;
            jp.dir = Tj;
            jp.corners[0] = c + Tj * x0 - Nj * w;
            jp.corners[1] = c + Tj * x1 - Nj * w;
            jp.corners[2] = c + Tj * x1 + Nj * w;
            jp.corners[3] = c + Tj * x0 + Nj * w;
            b.jumps.push_back(jp);
            if (opt.meshes)
            {
                Piece piece;
                piece.name = std::format("Jump_{:02}", j);
                piece.mesh.worldUV = true;
                piece.mesh.tile = tile;
                Wear wear;
                wear.depth = opt.preview ? 0.0f : std::max(s.jumpWear, 0.0f);
                wear.size = std::max(s.jumpWearSize, 0.02f);
                wear.erode = IsDirt(s);
                wear.seed = Hash(relief.seed + 0x9E3779B9u * (j + 1));
                float jumpRes = wear.depth > 0.0f || !relief.Flat() ? fine : big;
                JumpMesh(piece.mesh, profiles, w, jumpRes, wear, relief, s.jumpTape[j], std::max(s.jumpTapeWidth[j], 0.005f), c, Tj, Nj);
                b.pieces.push_back(std::move(piece));
            }
        }

        // ---- validation and stats
        Validate(b, border, s.clearance, !cells, issues);
        for (V2 loc : cornerIssues)
            issues.Add(loc, issueCorner, "Opposite corners too close together - move the points apart");
        float minRadius = 9999.0f;
        for (float c : b.curv)
            if (fabsf(c) > 1e-9f) minRadius = std::min(minRadius, 1.0f / fabsf(c));
        b.minRadius = minRadius;
        b.ok = true;
        b.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        b.message = std::format("{:.1f} m, min radius {:.2f} m, {} issue(s){}", b.total, b.minRadius, b.issues.size(),
                                cyclic ? "" : " - open track");
        return out;
    }

    // =============================================================================================
    //  Gym (the add-on's build_gym). Local 2D (x, y) = hall length, hall width; height is up.
    // =============================================================================================
    enum GymMaterial : uint { gymFloor = 0, gymWall, gymCeiling, gymBeam, gymFrame, gymGlass, gymLineWhite, gymLineBlue, gymLineRed,
                              gymLineBlack, gymWood, gymBoard, gymMetal, gymRing, gymDoor, gymNet, gymLight, gymMatCount };
    static const char* gymMaterialNames[gymMatCount] = { "Floor", "Wall", "Ceiling", "Beam", "Frame", "Glass", "LineWhite", "LineBlue",
                                                         "LineRed", "LineBlack", "Wood", "Board", "Metal", "Ring", "Door", "Net", "Light" };

    // Placement of a piece on the floor plane: rotate by a (radians, counter-clockwise from above), then move to o.
    struct Xf
    {
        V2 o;
        float a = 0.0f;
        V2 P(V2 p) const { return o + Rot(p, a); }
        V2 D(V2 d) const { return Rot(d, a); }
    };

    // Box in (x, y across, z up) local to xf. UVs are box-projected from the local coordinates.
    static void Box(MeshSet& ms, float x0, float y0, float z0, float x1, float y1, float z1, uint mat, Xf xf = {}, float tile = 1.0f)
    {
        if (x0 > x1) std::swap(x0, x1);
        if (y0 > y1) std::swap(y0, y1);
        if (z0 > z1) std::swap(z0, z1);
        V3 v[8] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } };
        uint idx[8];
        for (int i = 0; i < 8; i++)
            idx[i] = ms.Add(Ground(xf.P({ v[i].x, v[i].y }), v[i].z));
        static const int faces[6][4] = { { 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 } };
        static const char axes[6] = { 'z', 'z', 'y', 'x', 'y', 'x' };
        V3 hints[6] = { -up, up, Flat(xf.D({ 0, -1 })), Flat(xf.D({ 1, 0 })), Flat(xf.D({ 0, 1 })), Flat(xf.D({ -1, 0 })) };
        for (int f = 0; f < 6; f++)
        {
            uint fi[4];
            V2 uv[4];
            for (int k = 0; k < 4; k++)
            {
                V3 p = v[faces[f][k]];
                fi[k] = idx[faces[f][k]];
                uv[k] = axes[f] == 'z' ? V2{ p.x / tile, p.y / tile } : axes[f] == 'y' ? V2{ p.x / tile, p.z / tile } : V2{ p.y / tile, p.z / tile };
            }
            ms.AddFace(fi, uv, 4, mat, 0, hints[f]);
        }
    }

    // Flat line of width w following an open 2D polyline.
    static void Strip(MeshSet& ms, const std::vector<V2>& pts, float w, float z, uint mat)
    {
        uint n = (uint)pts.size();
        if (n < 2)
            return;
        uint base = (uint)ms.pos.size();
        for (uint i = 0; i < n; i++)
        {
            V2 d = pts[std::min(i + 1, n - 1)] - pts[i > 0 ? i - 1 : 0];
            float L = Length(d);
            if (L < 1e-9f) L = 1.0f;
            V2 off = V2{ -d.y / L, d.x / L } * (w / 2);
            ms.Add(Ground(pts[i] + off, z));
            ms.Add(Ground(pts[i] - off, z));
        }
        for (uint i = 0; i + 1 < n; i++)
            ms.AddQuad(base + 2 * i, base + 2 * i + 1, base + 2 * i + 3, base + 2 * i + 2, { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, mat, 0, up);
    }

    static std::vector<V2> Arc(float cx, float cy, float r, float a0, float a1, float step = 0.15f)
    {
        int k = std::max(2, (int)(fabsf(a1 - a0) * r / step));
        std::vector<V2> out;
        for (int i = 0; i <= k; i++)
        {
            float a = a0 + (a1 - a0) * i / k;
            out.push_back({ cx + r * cosf(a), cy + r * sinf(a) });
        }
        return out;
    }

    // Court lines per colour (white, blue, red, black), roughly matching a school sports hall.
    static void GymCourtLines(const Components::Gym& g, std::vector<std::vector<V2>> out[4])
    {
        enum { white, blue, red, black };
        float L = g.length, W = g.width;
        auto seg = [&](int key, V2 a, V2 b) { out[key].push_back({ a, b }); };
        auto rect = [&](int key, float lx, float ly, float cx = 0.0f, float cy = 0.0f)
        {
            float x0 = cx - lx / 2, x1 = cx + lx / 2, y0 = cy - ly / 2, y1 = cy + ly / 2;
            seg(key, { x0, y0 }, { x1, y0 });
            seg(key, { x1, y0 }, { x1, y1 });
            seg(key, { x1, y1 }, { x0, y1 });
            seg(key, { x0, y1 }, { x0, y0 });
        };
        // handball (red): boundary, centre line, 6 m goal areas
        float Lh = std::min(40.0f, L - 1.0f), Wh = std::min(20.0f, W - 1.0f);
        if (Lh > 4 && Wh > 4)
        {
            rect(red, Lh, Wh);
            seg(red, { 0, -Wh / 2 }, { 0, Wh / 2 });
            float r = std::min({ 6.0f, Wh / 2 - 1.6f, Lh / 2 - 1.0f });
            if (r > 1.0f)
                for (int sx : { -1, 1 })
                {
                    float gx = sx * Lh / 2;
                    float aIn = sx > 0 ? pi : 0.0f;
                    for (int sy : { 1, -1 })
                        out[red].push_back(Arc(gx, sy * 1.5f, r, aIn, aIn + sy * (-sx) * pi / 2));
                    seg(red, { gx - sx * r, -1.5f }, { gx - sx * r, 1.5f });
                }
        }
        // basketball (blue)
        float Lb = std::min(28.0f, L - 2.0f), Wb = std::min(15.0f, W - 2.0f);
        if (Lb > 8 && Wb > 6)
        {
            rect(blue, Lb, Wb);
            seg(blue, { 0, -Wb / 2 }, { 0, Wb / 2 });
            out[blue].push_back(Arc(0, 0, 1.8f, 0, 2 * pi));
            for (int sx : { -1, 1 })
            {
                float bx = sx * Lb / 2, fx = bx - sx * 5.8f;
                seg(blue, { bx, 2.45f }, { fx, 2.45f });
                seg(blue, { bx, -2.45f }, { fx, -2.45f });
                seg(blue, { fx, -2.45f }, { fx, 2.45f });
                out[blue].push_back(Arc(fx, 0, 1.8f, 0, 2 * pi));
                float hx = bx - sx * 1.575f, R = 6.75f;
                float th = asinf(std::min(1.0f, (Wb / 2 - 0.9f) / R));
                float ac = sx > 0 ? pi : 0.0f;
                out[blue].push_back(Arc(hx, 0, R, ac - th, ac + th));
                float ex = hx - sx * R * cosf(th), ys = R * sinf(th);
                seg(blue, { bx, ys }, { ex, ys });
                seg(blue, { bx, -ys }, { ex, -ys });
            }
        }
        // volleyball (white)
        float Lv = std::min(18.0f, L - 2.0f), Wv = std::min(9.0f, W - 2.0f);
        if (Lv > 6 && Wv > 4)
        {
            rect(white, Lv, Wv);
            seg(white, { 0, -Wv / 2 }, { 0, Wv / 2 });
            for (int sx : { -1, 1 })
                seg(white, { sx * 3.0f, -Wv / 2 }, { sx * 3.0f, Wv / 2 });
        }
        // badminton (black), courts across the hall
        if (W >= 14.4f && L >= 7.0f)
        {
            std::vector<float> centres = L >= 16.0f ? std::vector<float>{ -L / 4, L / 4 } : std::vector<float>{ 0.0f };
            for (float cx : centres)
            {
                rect(black, 6.1f, 13.4f, cx);
                for (int sx : { -1, 1 })
                    seg(black, { cx + sx * 2.59f, -6.7f }, { cx + sx * 2.59f, 6.7f });
                for (int sy : { -1, 1 })
                {
                    seg(black, { cx - 3.05f, sy * 1.98f }, { cx + 3.05f, sy * 1.98f });
                    seg(black, { cx - 3.05f, sy * 5.94f }, { cx + 3.05f, sy * 5.94f });
                    seg(black, { cx, sy * 1.98f }, { cx, sy * 6.7f });
                }
            }
        }
    }

    // Basketball hoop, the wall at x = 0 facing +x.
    static void Hoop(MeshSet& ms, float d, Xf xf)
    {
        Box(ms, d, -0.9f, 2.9f, d + 0.03f, 0.9f, 3.95f, gymBoard, xf);
        Box(ms, 0.0f, -0.05f, 3.2f, d, 0.05f, 3.3f, gymMetal, xf);
        float r = 0.225f, cx = d + 0.03f + 0.15f + 0.225f, cz = 3.05f;
        Box(ms, d + 0.03f, -0.02f, cz - 0.02f, cx - r, 0.02f, cz + 0.02f, gymMetal, xf);
        const int segs = 10;
        V2 prof[4] = { { -0.01f, -0.01f }, { 0.01f, -0.01f }, { 0.01f, 0.01f }, { -0.01f, 0.01f } };
        uint base = (uint)ms.pos.size();
        for (int k = 0; k < segs; k++)
        {
            float a = 2 * pi * k / segs;
            for (V2 pr : prof)
                ms.Add(Ground(xf.P({ cx + (r + pr.x) * cosf(a), (r + pr.x) * sinf(a) }), cz + pr.y));
        }
        for (int k = 0; k < segs; k++)
        {
            int k2 = (k + 1) % segs;
            float am = 2 * pi * (k + 0.5f) / segs;
            V3 tube = Ground(xf.P({ cx + r * cosf(am), r * sinf(am) }), cz);
            for (int j = 0; j < 4; j++)
            {
                int j2 = (j + 1) % 4;
                uint q[4] = { base + k * 4 + j, base + k2 * 4 + j, base + k2 * 4 + j2, base + k * 4 + j2 };
                V3 centroid = (ms.pos[q[0]] + ms.pos[q[1]] + ms.pos[q[2]] + ms.pos[q[3]]) * 0.25f;
                ms.AddQuad(q[0], q[1], q[2], q[3], { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, gymRing, 0, centroid - tube);
            }
        }
    }

    // Handball goal (3 x 2 m inside), its back against a wall at x = 0, mouth facing +x.
    static void HandballGoal(MeshSet& ms, Xf xf, float depth = 0.9f)
    {
        float hw = 1.5f, hh = 2.0f, p = 0.08f;
        float x1 = depth, x0 = x1 - p;
        float band = 0.2f;
        uint bandMat[2] = { gymLineRed, gymLineWhite };
        // posts: 20 cm red / white bands, red at the ground
        for (int sy : { -1, 1 })
        {
            float ya = sy * hw, yb = sy * (hw + p);
            int nb = (int)ceilf((hh + p) / band);
            for (int k = 0; k < nb; k++)
                Box(ms, x0, ya, k * band, x1, yb, std::min((k + 1) * band, hh + p), bandMat[k % 2], xf);
        }
        // crossbar: bands from the corners, red at both ends like the posts' tops
        float span = 2 * (hw + p);
        int nb = (int)ceilf(span / band);
        int postBands = (int)ceilf((hh + p) / band);
        for (int k = 0; k < nb; k++)
        {
            float ya = -(hw + p) + k * band;
            float yb = std::min(ya + band, hw + p);
            Box(ms, x0, ya, hh, x1, yb, hh + p, bandMat[(k + postBands) % 2], xf);
        }
        // metal frame: ground rails to the wall, back uprights, top rails, back rails
        float r = 0.015f;
        for (int sy : { -1, 1 })
        {
            float y = sy * (hw + p / 2);
            Box(ms, 0.0f, y - r, 0.0f, x0, y + r, 2 * r, gymMetal, xf);
            Box(ms, 0.0f, y - r, hh + p - 2 * r, x0, y + r, hh + p, gymMetal, xf);
            Box(ms, 0.0f, y - r, 0.0f, 2 * r, y + r, hh + p, gymMetal, xf);
        }
        Box(ms, 0.0f, -hw - p, 0.0f, 2 * r, hw + p, 2 * r, gymMetal, xf);
        Box(ms, 0.0f, -hw - p, hh + p - 2 * r, 2 * r, hw + p, hh + p, gymMetal, xf);
        // net panels (thin)
        float n = 0.004f;
        Box(ms, 2 * r, -hw, 0.0f, 2 * r + n, hw, hh, gymNet, xf);
        Box(ms, 2 * r, -hw, hh - n, x0, hw, hh, gymNet, xf);
        for (int sy : { -1, 1 })
            Box(ms, 2 * r, sy * hw, 0.0f, x0, sy * (hw - n), hh, gymNet, xf);
    }

    static void Bench(MeshSet& ms, float length, Xf xf)
    {
        float h = length / 2;
        Box(ms, -h, -0.13f, 0.30f, h, 0.13f, 0.34f, gymWood, xf);              // seat
        Box(ms, -h + 0.2f, -0.03f, 0.12f, h - 0.2f, 0.03f, 0.30f, gymWood, xf); // beam
        Box(ms, -h + 0.15f, -0.15f, 0.0f, -h + 0.27f, 0.15f, 0.30f, gymWood, xf);
        Box(ms, h - 0.27f, -0.15f, 0.0f, h - 0.15f, 0.15f, 0.30f, gymWood, xf);
    }

    static std::shared_ptr<Build> GenerateGym(const Components::Gym& g)
    {
        ZoneScopedN("GymGenerate");
        auto start = std::chrono::steady_clock::now();
        auto out = std::make_shared<Build>();
        Build& b = *out;
        float L = std::max(g.length, 4.0f), W = std::max(g.width, 4.0f), H = std::max(g.height, 2.5f), t = std::max(g.wallThickness, 0.02f);
        b.pieces.reserve(16);   // piece() hands out references that must survive the next piece() call
        auto piece = [&](const char* name, bool collider) -> MeshSet&
        {
            b.pieces.push_back(Piece());
            b.pieces.back().name = name;
            b.pieces.back().collider = collider && g.colliders;
            return b.pieces.back().mesh;
        };

        // floor + court lines
        {
            MeshSet& ms = piece("Floor", true);
            V2 c[4] = { { -L / 2, -W / 2 }, { L / 2, -W / 2 }, { L / 2, W / 2 }, { -L / 2, W / 2 } };
            uint idx[4];
            for (int i = 0; i < 4; i++) idx[i] = ms.Add(Ground(c[i], -0.02f));
            ms.AddFace(idx, c, 4, gymFloor, 0, up);
        }
        if (g.lines)
        {
            MeshSet& ms = piece("Lines", false);
            std::vector<std::vector<V2>> lines[4];
            GymCourtLines(g, lines);
            const float zs[4] = { -0.018f, -0.0185f, -0.019f, -0.0195f };     // white, blue, red, black
            const uint mats[4] = { gymLineWhite, gymLineBlue, gymLineRed, gymLineBlack };
            for (int key = 0; key < 4; key++)
                for (auto& poly : lines[key])
                    Strip(ms, poly, std::max(g.lineWidth, 0.01f), zs[key], mats[key]);
        }

        // walls, with a window band on the long walls
        {
            MeshSet& ms = piece("Walls", true);
            Box(ms, -L / 2 - t, -W / 2 - t, 0, -L / 2, W / 2 + t, H, gymWall);
            Box(ms, L / 2, -W / 2 - t, 0, L / 2 + t, W / 2 + t, H, gymWall);
            MeshSet* glass = nullptr;
            for (int side : { -1, 1 })
            {
                float yIn = side * W / 2, yOut = side * (W / 2 + t);
                bool hasWin = (g.windowSide == 0 && side > 0) || (g.windowSide == 1 && side < 0) || g.windowSide == 2;
                float wb = std::min(std::max(0.2f, g.windowBottom), H - 0.4f);
                float wt = std::min(std::max(wb + 0.2f, g.windowTop), H - 0.05f);
                if (!hasWin)
                {
                    Box(ms, -L / 2, yIn, 0, L / 2, yOut, H, gymWall);
                    continue;
                }
                Box(ms, -L / 2, yIn, 0, L / 2, yOut, wb, gymWall);
                Box(ms, -L / 2, yIn, wt, L / 2, yOut, H, gymWall);
                int panes = std::max(1, (int)roundf(L / std::max(g.paneWidth, 0.5f)));
                for (int j = 0; j <= panes; j++)
                {
                    float x = -L / 2 + j * L / panes;
                    Box(ms, std::max(-L / 2, x - 0.06f), yIn, wb, std::min(L / 2, x + 0.06f), yOut, wt, gymFrame);
                }
                if (!glass)
                    glass = &piece("Glass", false);
                float ym = (yIn + yOut) / 2;
                Box(*glass, -L / 2, ym - 0.01f, wb, L / 2, ym + 0.01f, wt, gymGlass);
            }
        }

        // double door on the +x end wall
        if (g.doors)
            Box(piece("Doors", false), L / 2 - 0.03f, W / 4 - 1.0f, 0.0f, L / 2, W / 4 + 1.0f, 2.2f, gymDoor);

        // basketball hoops
        if (g.hoops || g.sideHoops)
        {
            MeshSet& ms = piece("Hoops", false);
            float Lb = std::min(28.0f, L - 2.0f);
            float d = std::max(0.3f, L / 2 - Lb / 2 + 1.2f);
            if (g.hoops)
            {
                Hoop(ms, d, Xf{ { -L / 2, 0 }, 0.0f });
                Hoop(ms, d, Xf{ { L / 2, 0 }, pi });
            }
            if (g.sideHoops)
                for (float x : { -L / 4, L / 4 })
                {
                    Hoop(ms, 0.6f, Xf{ { x, -W / 2 }, pi / 2 });
                    Hoop(ms, 0.6f, Xf{ { x, W / 2 }, -pi / 2 });
                }
        }

        // handball goals against the end walls, mouth to the court
        if (g.handballGoals)
        {
            MeshSet& ms = piece("Goals", true);
            HandballGoal(ms, Xf{ { -L / 2, 0 }, 0.0f });
            HandballGoal(ms, Xf{ { L / 2, 0 }, pi });
        }

        // benches along the long walls
        if (g.benches && g.benchesPerWall > 0)
        {
            uint n = std::min(g.benchesPerWall, 20u);
            float blen = std::min(3.5f, L / n - 0.5f);
            if (blen > 0.8f)
            {
                MeshSet& ms = piece("Benches", true);
                for (int side : { -1, 1 })
                    for (uint i = 0; i < n; i++)
                        Bench(ms, blen, Xf{ { -L / 2 + (i + 0.5f) * L / n, side * (W / 2 - 0.3f) }, 0.0f });
            }
        }

        // ceiling, beams and emissive light fixtures
        if (g.ceiling)
        {
            Box(piece("Ceiling", false), -L / 2 - t, -W / 2 - t, H, L / 2 + t, W / 2 + t, H + 0.15f, gymCeiling);
            int nb = std::max(1, (int)(L / std::max(g.beamSpacing, 1.0f)));
            MeshSet& beams = piece("Beams", false);
            MeshSet& fixtures = piece("Fixtures", false);
            for (int i = 0; i <= nb; i++)
            {
                float x = -L / 2 + i * L / nb;
                if (i > 0 && i < nb)
                    Box(beams, x - 0.12f, -W / 2, H - 0.6f, x + 0.12f, W / 2, H, gymBeam);
                if (i < nb)
                {
                    float xm = x + L / nb / 2;
                    for (float yy : { -W / 4, W / 4 })
                    {
                        Box(fixtures, xm - 0.6f, yy - 0.08f, H - 0.08f, xm + 0.6f, yy + 0.08f, H, gymLight);
                    }
                }
            }
        }

        // sun: a directional light coming in through the window band
        if (g.sun)
        {
            float side = g.windowSide == 1 ? -1.0f : 1.0f;     // both / none: from +y
            float el = g.sunElevation * pi / 180.0f, az = g.sunAzimuth * pi / 180.0f;
            // direction of travel: from outside the window wall, inwards and down
            V2 d2 = { sinf(az) * cosf(el), -side * cosf(az) * cosf(el) };
            LightSpec l;
            l.type = 0;
            l.dir = Normalize(V3{ d2.x, -sinf(el), d2.y });
            l.pos = Ground({ 0.0f, side * (W / 2 + 4.0f) }, H + 3.0f);
            l.color = { 1.0f, 0.96f, 0.88f };
            l.power = g.sunStrength;
            l.size = 0.53f * pi / 180.0f;
            b.lights.push_back(l);
        }

        b.ok = true;
        b.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        b.message = std::format("gym {:.1f} x {:.1f} x {:.1f} m, {} lights", L, W, H, b.lights.size());
        return out;
    }
}

// =================================================================================================
//  Builder: turns Components::Track / Components::Gym into transient child entities
// =================================================================================================
template<typename T>
static uint64_t ComponentHash(const T& t)
{
    // FNV-1a over the raw bytes: components are only ever copied with memcpy (pools, Entity::Copy),
    // so even their padding is stable between two frames.
    const uint8_t* p = (const uint8_t*)&t;
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < sizeof(T); i++)
    {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}
static uint64_t TrackHash(const Components::Track& t) { return ComponentHash(t); }

static Components::Handle<Components::Material> TrackMaterial(const Components::Track& t, uint material)
{
    switch (material)
    {
    case TrackGen::matRoad: return t.roadMaterial;
    case TrackGen::matBorder: return t.borderMaterial;
    case TrackGen::matRope: return t.ropeMaterial;
    case TrackGen::matCurbRed: return t.curbRedMaterial;
    case TrackGen::matCurbWhite: return t.curbWhiteMaterial;
    case TrackGen::matDisc: return t.discMaterial;
    case TrackGen::matTape: return t.tapeMaterial;
    }
    return Components::Handle<Components::Material>{ entityInvalid };
}

// The gym's 17 material handles are consecutive fields, in TrackGen::GymMaterial order.
static_assert(offsetof(Components::Gym, lightMaterial) - offsetof(Components::Gym, floorMaterial) == (TrackGen::gymMatCount - 1) * sizeof(Components::Handle<Components::Material>));
static Components::Handle<Components::Material>* GymMaterials(Components::Gym& g) { return &g.floorMaterial; }
static Components::Handle<Components::Material> GymMaterial(const Components::Gym& g, uint material)
{
    if (material >= TrackGen::gymMatCount)
        return Components::Handle<Components::Material>{ entityInvalid };
    return (&g.floorMaterial)[material];
}

// Local +Z along the 2D direction d (= local (d.x, 0, d.y)): a rotation about Y.
static quaternion TrackYaw(TrackGen::V2 d)
{
    float a = atan2f(d.x, d.y);
    return quaternion(0.0f, sinf(a * 0.5f), 0.0f, cosf(a * 0.5f));
}

// Local +Z along any direction (a directional light travels along its local +Z).
static quaternion TrackLookRotation(TrackGen::V3 dir)
{
    using namespace TrackGen;
    V3 z = Normalize(dir);
    V3 ref = fabsf(z.y) < 0.99f ? up : V3{ 1.0f, 0.0f, 0.0f };
    V3 x = Normalize(Cross(ref, z));       // left-handed: X = Y x Z
    V3 y = Cross(z, x);
    float3x3 m(x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z);
    return normalize(MatrixToQuaternion(m));
}

namespace Systems
{
    // Builds every Track and every Gym. An exclusive system: it creates and releases entities, so it
    // runs in the single-threaded chain, after the streaming systems and before the physics sync.
    struct TrackBuilder : SystemBase
    {

        struct Record
        {
            World::Entity track = entityInvalid;    // the owner: a Track or a Gym entity
            bool gym = false;
            uint64_t builtHash = 0;
            uint64_t pendingHash = 0;
            std::chrono::steady_clock::time_point pendingSince;
            std::vector<EntityBase> pieces;     // children with a Parent (instances, colliders, gates, lights)
            std::vector<EntityBase> hulls;      // child colliders below a piece's hull body (SpawnHulls)
            std::vector<EntityBase> meshes;     // their transient Mesh entities
            World::Entity carpet = entityInvalid;   // the piece colliding as the carpet height field (TrackCarpetShape)
            std::shared_ptr<TrackGen::Build> build;
            bool forceRebuild = false;
            bool builtPreview = false;
            bool fullRequested = false;     // the editor's Build button: full resolution until the track changes
        };
        std::unordered_map<uint64_t, Record> records;   // by RecordKey(owner, kind), the rev is checked

        // Set every frame by the track editors while the user drags or draws: no rebuild meanwhile,
        // the editors show the clicked points / their own 2D preview.
        bool interacting = false;       // 2D track editors (TrackCanvas), reset after each Update
        bool interacting3D = false;     // 3D point gizmo (TrackGizmo3D)
        // Set every frame by the 2D track editor while it is open: tracks rebuild in preview (TrackGen::Options).
        // Closing the editor rebuilds them at full resolution.
        bool previewRequested = false;
        bool preview = false;
        static constexpr double debounceSeconds = 0.25;
        std::mt19937 rng{ std::random_device{}() };

        TrackBuilder() { phase = Phase::exclusive; }
        void On() override;
        void Off() override;

        // One record per owner AND kind: an entity can carry both a Track and a Gym, and each keeps
        // its own pieces (sharing one record made them release and rebuild each other every frame).
        static uint64_t RecordKey(World::Entity owner, bool gym) { return ((uint64_t)owner.id << 1) | (gym ? 1u : 0u); }

        Record* Find(World::Entity owner, bool gym = false)
        {
            auto found = records.find(RecordKey(owner, gym));
            return found != records.end() && found->second.track == owner ? &found->second : nullptr;
        }
        void RequestRebuild(World::Entity owner, bool gym = false)
        {
            if (Record* rec = Find(owner, gym))
                rec->forceRebuild = true;
        }
        void RequestFullBuild(World::Entity owner)
        {
            if (Record* rec = Find(owner))
            {
                rec->forceRebuild = true;
                rec->fullRequested = true;
            }
        }

        void ReleasePieces(Record& rec)
        {
            // the slot may have been reused (scene reload): only release what is still ours
            auto isPiece = [&](uint id) { return std::any_of(rec.pieces.begin(), rec.pieces.end(), [&](EntityBase p) { return p.id == id; }); };
            for (EntityBase e : rec.hulls)
            {
                World::Entity ent = e;
                if (ent.IsValid() && ent.Has<Components::Parent>() && isPiece(ent.Get<Components::Parent>().entity.id))
                    ent.Release();
            }
            for (EntityBase e : rec.pieces)
            {
                World::Entity ent = e;
                if (ent.IsValid() && ent.Has<Components::Parent>() && World::Entity(ent.Get<Components::Parent>().entity) == rec.track)
                    ent.Release();
            }
            for (EntityBase e : rec.meshes)
            {
                World::Entity ent = e;
                if (ent.IsValid() && ent.Has<Components::Mesh>() && (ent.Get<Components::State>().flags & Components::State::Flags::transient))
                    ent.Release();
            }
            rec.pieces.clear();
            rec.hulls.clear();
            rec.meshes.clear();
            rec.carpet = entityInvalid;
        }

        // The pieces still exist and are still parented to their owner (a scene clear/reload can
        // release them behind our back, or hand their slots to someone else).
        bool PiecesAlive(const Record& rec)
        {
            for (EntityBase e : rec.pieces)
            {
                World::Entity ent = e;
                if (!ent.IsValid() || !ent.Has<Components::Parent>() || World::Entity(ent.Get<Components::Parent>().entity) != rec.track)
                    return false;
            }
            return true;
        }

        World::Entity MakeChild(World::Entity owner, Components::Mask mask, TrackGen::V3 position, quaternion rotation)
        {
            World::Entity e;
            e.Make(mask | Components::Transform::mask | Components::WorldMatrix::mask | Components::Parent::mask);
            auto& tr = e.Get<Components::Transform>();
            tr.position = float3(position.x, position.y, position.z);
            tr.rotation = rotation;
            tr.scale = float3(1.0f, 1.0f, 1.0f);
            tr.version = 0;
            auto& wm = e.Get<Components::WorldMatrix>();
            wm.matrix = float4x4::identity();
            wm.versionCache = ~0u;
            e.Get<Components::Parent>().entity.Set(owner);
            e.Get<Components::State>().flags |= Components::State::Flags::transient;
            return e;
        }

        // A mesh asset (Write) and its transient Mesh entity; invalid if the mesh came out empty.
        World::Entity WriteMesh(Record& rec, MeshLoader::MeshOriginal& original, String name)
        {
            MeshData meshData = assetLibrary.meshLoader.Process(original, 0, 0);
            if (meshData.LODs.empty())
                return World::Entity();
            assetID assetId = assetLibrary.meshLoader.Write(meshData, name);
            // same name, same id as last build: the physics cache would hand back the old shape
            world.GetSystem<Physics>().ForgetMeshShape(assetId);

            World::Entity meshEnt;
            meshEnt.Make(Components::Mesh::mask);
            meshEnt.Get<Components::Mesh>().id = assetId;
            meshEnt.Get<Components::Mesh>().noRayTracing = false;
            meshEnt.Get<Components::State>().flags |= Components::State::Flags::transient;
            rec.meshes.push_back(meshEnt);
            return meshEnt;
        }

        static void SetStaticBody(World::Entity e, float friction)
        {
            auto& body = e.Get<Components::RigidBody>();
            body.motionType = 0;    // static
            body.objectLayer = 0;
            body.mass = 1.0f;
            body.friction = friction;
            body.restitution = 0.0f;
            body.linearDamping = 0.05f;
            body.angularDamping = 0.05f;
            body.gravityFactor = 1.0f;
            body.allowSleeping = 1;
            body.isSensor = 0;
            e.Get<Components::State>().flags |= Components::State::Flags::physicsDirty;
        }

        // shapeType 4 = convex hull, 5 = mesh, 6 = none (the child colliders only), 7 = custom (the carpet)
        static void SetMeshShape(World::Entity e, uint shapeType, World::Entity meshEnt)
        {
            auto& shape = e.Get<Components::CollisionShape>();
            shape.shapeType = shapeType;
            shape.mesh = Components::Handle<Components::Mesh>{ meshEnt };
            shape.halfExtent = float3(0.5f, 0.5f, 0.5f);
            shape.offset = float3(0.0f, 0.0f, 0.0f);
            shape.convexRadius = shapeType == 4 ? 0.0f : 0.05f;     // a hull is a few mm tall
            shape.overrideCenterOfMass = 0;
            shape.centerOfMass = float3(0.0f, 0.0f, 0.0f);
        }

        // A piece's hull collider: one static body (shape None) with a child collider per hullAt, all
        // sharing one hull mesh, so Physics builds the hull once and the body is a compound of copies.
        void SpawnHulls(World::Entity owner, Record& rec, const TrackGen::Piece& piece, String name, float friction)
        {
            MeshLoader::MeshOriginal original;
            TrackGen::V3 centre;
            if (!piece.hull.ToMesh(0, original, centre))
                return;
            World::Entity meshEnt = WriteMesh(rec, original, name);
            if (!meshEnt.IsValid())
                return;

            World::Entity body = MakeChild(owner, Components::RigidBody::mask | Components::CollisionShape::mask, {}, quaternion::identity());
            SetStaticBody(body, friction);
            SetMeshShape(body, 6, World::Entity());
            rec.pieces.push_back(body);
            for (const TrackGen::V3& p : piece.hullAt)
            {
                World::Entity e = MakeChild(body, Components::CollisionShape::mask, p + centre, quaternion::identity());
                SetMeshShape(e, 4, meshEnt);
                rec.hulls.push_back(e);
            }
        }

        // Every piece x material -> a mesh asset (Write), and a child with an Instance and / or a static
        // mesh (or hull) collider. Then the lights.
        template<typename MaterialOf>
        uint SpawnPieces(World::Entity owner, Record& rec, const char* prefix, uint id, uint matCount, const char* const* matNames,
                         MaterialOf materialOf, bool colliders, float friction, uint visualOnlyMat = ~0u)
        {
            uint written = 0;
            for (const TrackGen::Piece& piece : rec.build->pieces)
            {
                for (uint mat = 0; mat < matCount; mat++)
                {
                    if (!piece.mesh.Uses(mat))
                        continue;
                    MeshLoader::MeshOriginal original;
                    TrackGen::V3 centre;
                    if (!piece.mesh.ToMesh(mat, original, centre))
                        continue;
                    World::Entity meshEnt = WriteMesh(rec, original, std::format("{}{:08X}_{}_{}", prefix, id, piece.name, matNames[mat]));
                    if (!meshEnt.IsValid())
                        continue;
                    written++;

                    Components::Handle<Components::Material> material = materialOf(mat);
                    bool render = material.IsValid() && World::Entity(material).IsValid();
                    // visualOnlyMat (the jump tape): its mm-thin slabs stand proud of the ramp, so a
                    // collider there catches the car's colliders on the edge and launches it
                    bool collide = colliders && piece.collider && piece.hullAt.empty() && mat != visualOnlyMat;
                    Components::Mask mask = 0;
                    if (render) mask |= Components::Instance::mask;
                    if (collide) mask |= Components::RigidBody::mask | Components::CollisionShape::mask;
                    if (mask == 0)
                        continue;

                    World::Entity e = MakeChild(owner, mask, centre, quaternion::identity());
                    if (render)
                    {
                        auto& inst = e.Get<Components::Instance>();
                        inst.mesh = Components::Handle<Components::Mesh>{ meshEnt };
                        inst.material = material;
                        inst.boundingSphereOverride = float4(0.0f, 0.0f, 0.0f, 0.0f);
                        e.Get<Components::State>().flags |= Components::State::Flags::instanceDirty;
                    }
                    if (collide)
                    {
                        SetStaticBody(e, friction);
                        SetMeshShape(e, 5, meshEnt);
                    }
                    rec.pieces.push_back(e);
                }
                if (colliders && piece.collider && !piece.hullAt.empty())
                    SpawnHulls(owner, rec, piece, std::format("{}{:08X}_{}_Hull", prefix, id, piece.name), friction);
            }

            for (const TrackGen::LightSpec& l : rec.build->lights)
            {
                World::Entity e = MakeChild(owner, Components::Light::mask, l.pos, l.type == 0 ? TrackLookRotation(l.dir) : quaternion::identity());
                auto& light = e.Get<Components::Light>();
                light.color = float4(l.color.x, l.color.y, l.color.z, l.power);
                light.size = l.size;
                light.range = 0.0f;
                light.angle = 0.0f;
                light.type = (HLSL::LightType)l.type;
                light.castShadow = l.shadow;
                rec.pieces.push_back(e);
            }
            return written;
        }

        void Rebuild(World* world, World::Entity owner, Record& rec)
        {
            ZoneScopedN("TrackRebuild");
            ReleasePieces(rec);
            world->StructureChanged();

            if (rec.gym)
            {
                Components::Gym g = owner.Get<Components::Gym>();     // copy: Make below moves pools around
                rec.build = TrackGen::GenerateGym(g);
                uint written = SpawnPieces(owner, rec, "Gym", g.gymId, TrackGen::gymMatCount, TrackGen::gymMaterialNames,
                                           [&](uint m) { return GymMaterial(g, m); }, g.colliders, 0.6f);
                IOs::Log("Gym {:08X}: {} ({} meshes, generated in {:.1f} ms)", g.gymId, rec.build->message.c_str(), written, rec.build->milliseconds);
                return;
            }

            Components::Track t = owner.Get<Components::Track>();
            TrackGen::Options opt;
            opt.preview = preview && !rec.fullRequested;
            rec.builtPreview = opt.preview;
            rec.build = TrackGen::Generate(t, opt);
            if (!rec.build->ok)
                return;
            uint written = SpawnPieces(owner, rec, "Track", t.trackId, TrackGen::matCount, TrackGen::materialNames,
                                       [&](uint m) { return TrackMaterial(t, m); }, t.colliders, t.friction, TrackGen::matTape);

            const TrackGen::Build& b = *rec.build;
            if (t.colliders && b.carpetSamples > 0)
            {
                rec.carpet = MakeChild(owner, Components::RigidBody::mask | Components::CollisionShape::mask, {}, quaternion::identity());
                SetStaticBody(rec.carpet, t.friction);
                SetMeshShape(rec.carpet, 7, World::Entity());
                rec.pieces.push_back(rec.carpet);
            }

            // the lap timer's gates (LapTimer.h): you drive through them along their local +Z
            // the gates reach under the floor: a car's reference point dips below it (suspension, jumps)
            const float gateBelow = 0.3f;
            if (b.hasStart)
            {
                World::Entity gate = MakeChild(owner, Components::StartLine::mask, TrackGen::Ground(b.startPos, 0.0f), TrackYaw(b.startDir));
                auto& line = gate.Get<Components::StartLine>();
                line.width = 2.0f * b.startHalfWidth;
                line.height = 1.0f;
                line.below = gateBelow;
                rec.pieces.push_back(gate);
            }
            for (uint k = 0; k < (uint)b.checkpoints.size(); k++)
            {
                const TrackGen::Gate& g = b.checkpoints[k];
                World::Entity gate = MakeChild(owner, Components::Checkpoint::mask, TrackGen::Ground(g.pos, 0.0f), TrackYaw(g.dir));
                auto& cp = gate.Get<Components::Checkpoint>();
                cp.index = k + 1;
                cp.width = 2.0f * g.halfWidth;
                cp.height = 1.0f;
                cp.below = gateBelow;
                rec.pieces.push_back(gate);
            }

            IOs::Log("Track {:08X}: {} ({} meshes, {} checkpoints, generated in {:.1f} ms{})", t.trackId, b.message.c_str(), written,
                     b.checkpoints.size(), b.milliseconds, opt.preview ? ", preview" : "");
        }

        // Debounced rebuild of one owner whose component hashes to `hash`.
        void Process(World* world, World::Entity owner, bool gym, uint64_t hash, std::chrono::steady_clock::time_point now)
        {
            Record& rec = records[RecordKey(owner, gym)];
            if (!(rec.track == owner) || rec.gym != gym)
            {
                ReleasePieces(rec);
                rec = Record();
                rec.track = owner;
                rec.gym = gym;
            }
            if (rec.builtHash != 0 && !PiecesAlive(rec))
            {
                rec.pieces.clear();
                rec.meshes.clear();
                rec.builtHash = 0;
            }
            if (hash != rec.builtHash && !rec.forceRebuild)
                rec.fullRequested = false;
            bool needsFull = !gym && rec.builtPreview && !preview;
            if (hash == rec.builtHash && !rec.forceRebuild && !needsFull)
                return;
            if (hash != rec.pendingHash)
            {
                rec.pendingHash = hash;
                rec.pendingSince = now;
            }
            bool settled = std::chrono::duration<double>(now - rec.pendingSince).count() >= debounceSeconds;
            bool firstBuild = rec.builtHash == 0;
            if (rec.forceRebuild || (!interacting && !interacting3D && (settled || firstBuild)))
            {
                rec.forceRebuild = false;
                rec.builtHash = hash;
                Rebuild(world, owner, rec);
            }
        }

        // Unique ids name the generated mesh assets: a duplicated owner would share, and fight over, them.
        uint UniqueId(uint id, std::unordered_set<uint>& ids)
        {
            while (id == 0 || ids.count(id))
                id = (uint)rng();
            ids.insert(id);
            return id;
        }

        void Update(World* world) override
        {
            ZoneScoped;
            auto now = std::chrono::steady_clock::now();
            preview = previewRequested;
            previewRequested = false;

            World::EntityList tracks = world->Query(Components::Track::mask | Components::Transform::mask);
            World::EntityList gyms = world->Query(Components::Gym::mask | Components::Transform::mask);

            // owners that are gone: drop their pieces
            for (auto it = records.begin(); it != records.end();)
            {
                bool alive = false;
                for (EntityBase e : it->second.gym ? gyms : tracks)
                    if (World::Entity(e) == it->second.track) { alive = true; break; }
                if (!alive)
                {
                    ReleasePieces(it->second);
                    world->StructureChanged();
                    it = records.erase(it);
                }
                else
                    ++it;
            }

            std::unordered_set<uint> ids;
            for (EntityBase base : tracks)
            {
                World::Entity owner = base;
                Components::Track& t = owner.Get<Components::Track>();
                t.trackId = UniqueId(t.trackId, ids);
                Process(world, owner, false, ComponentHash(t), now);
            }
            ids.clear();
            for (EntityBase base : gyms)
            {
                World::Entity owner = base;
                Components::Gym& g = owner.Get<Components::Gym>();
                g.gymId = UniqueId(g.gymId, ids);
                Process(world, owner, true, ComponentHash(g), now);
            }
            interacting = false;
        }

        // Track bounds (road edges and walls), track local XZ, from its last build.
        bool TrackBounds(World::Entity track, TrackGen::V2& mn, TrackGen::V2& mx)
        {
            Record* rec = Find(track);
            if (!rec || !rec->build || !rec->build->ok)
                return false;
            const TrackGen::Build& b = *rec->build;
            mn = { TrackGen::big, TrackGen::big };
            mx = { -TrackGen::big, -TrackGen::big };
            auto grow = [&](TrackGen::V2 p) { mn = { std::min(mn.x, p.x), std::min(mn.y, p.y) }; mx = { std::max(mx.x, p.x), std::max(mx.y, p.y) }; };
            for (uint i = 0; i < (uint)b.pts.size(); i++)
            {
                grow(b.pts[i] + b.nors[i] * b.hws[i]);
                grow(b.pts[i] - b.nors[i] * b.hws[i]);
            }
            for (const TrackGen::Polyline& w : b.walls)
                for (TrackGen::V2 p : w.pts)
                    grow(p);
            grow(b.areaMin);
            grow(b.areaMax);
            return mn.x < mx.x;
        }
    };
}

// Physics::shapeOverrides: a track's carpet collider, one height field over all its strips, so a tire
// never meets the seams between them (separate meshes leave active edges there).
static bool TrackCarpetShape(World::Entity ent, const Components::CollisionShape& shape, float, JPH::ShapeRefC& outShape)
{
    if (shape.shapeType != 7)
        return false;
    for (auto& [key, rec] : world.GetSystem<Systems::TrackBuilder>().records)
    {
        if (!(rec.carpet == ent) || !rec.build || rec.build->carpetSamples == 0)
            continue;
        const TrackGen::Build& b = *rec.build;
        float steps = (float)(b.carpetSamples - 1);
        JPH::Vec3 offset(b.areaMin.x, 0.0f, b.areaMin.y);
        JPH::Vec3 scale((b.areaMax.x - b.areaMin.x) / steps, 1.0f, (b.areaMax.y - b.areaMin.y) / steps);
        JPH::ShapeSettings::ShapeResult result = JPH::HeightFieldShapeSettings(b.carpetHeights.data(), offset, scale, b.carpetSamples).Create();
        if (result.HasError())
        {
            IOs::Log("Track: carpet height field failed ({})", result.GetError().c_str());
            return false;
        }
        outShape = result.Get();
        return true;
    }
    return false;
}

void Systems::TrackBuilder::On()
{
    world.GetSystem<Physics>().shapeOverrides.push_back(TrackCarpetShape);
}

void Systems::TrackBuilder::Off()
{
    world.GetSystem<Physics>().RemoveShapeOverride(TrackCarpetShape);
    records.clear();
}

// =================================================================================================
//  New track: entity + its materials
// =================================================================================================
static Components::Handle<Components::Material> MakeTrackMaterial(const char* name, Components::Handle<Components::Shader> shader,
                                                                  float3 color, float roughness, float metalness)
{
    World::Entity e;
    e.Make(Components::Material::mask | Components::Name::mask, name);
    auto& m = e.Get<Components::Material>();
    m.shader = shader;
    m.baseColor = color;
    m.specularRoughness = roughness;
    m.baseMetalness = metalness;
    return Components::Handle<Components::Material>{ e };
}

// The carpet textures the add-on wrote (Tools/TrackBuilder/RC_*_Albedo.png / _Normal.png), when they are
// somewhere in the project's import path. Otherwise the materials keep their flat colour.
static Components::Handle<Components::Texture> TrackTexture(const char* file)
{
    if (assetLibrary.FindInImportPath(file).empty())
        return Components::Handle<Components::Texture>{ entityInvalid };
    return assetLibrary.textureLoader.ImportByName(file);
}

// A new track on stripCount strips of carpet, stripWidth x stripLength each. Its materials are the ones
// tuned on the RC project's track (2026-12-18).
static World::Entity MakeTrack(uint stripCount, float stripWidth, float stripLength)
{
    World::Entity ent;
    ent.Make(Components::Track::mask | Components::Transform::mask, "Track");
    auto& tr = ent.Get<Components::Transform>();
    tr.position = float3(0.0f, 0.0f, 0.0f);
    tr.rotation = quaternion::identity();
    tr.scale = float3(1.0f, 1.0f, 1.0f);
    tr.version = 0;

    Components::Handle<Components::Shader> shader;
    {
        World::Entity shaderEnt;
        shaderEnt.Make(Components::Shader::mask);
        auto& sh = shaderEnt.Get<Components::Shader>();
        sh.id = assetLibrary.Add("src\\Shaders\\mesh.hlsl|DefaultG", "src\\Shaders\\mesh.hlsl|DefaultG");
        strcpy_s(sh.path, ECS_SHADER_PATH, "src\\Shaders\\mesh.hlsl|DefaultG");
        shader = Components::Handle<Components::Shader>{ shaderEnt };
    }

    // linear colours
    Components::Handle<Components::Material> road = MakeTrackMaterial("Track Road", shader, float3(0.665f, 0.665f, 0.665f), 0.959f, 0.0f);
    Components::Handle<Components::Material> border = MakeTrackMaterial("Track Border", shader, float3(0.90f, 0.90f, 0.88f), 0.15f, 0.0f);
    Components::Handle<Components::Material> rope = MakeTrackMaterial("Track Rope", shader, float3(0.106f, 0.085f, 0.0445f), 0.9f, 0.0f);
    Components::Handle<Components::Material> curbRed = MakeTrackMaterial("Track Curb Red", shader, float3(0.85f, 0.08f, 0.06f), 0.9f, 0.0f);
    Components::Handle<Components::Material> curbWhite = MakeTrackMaterial("Track Curb White", shader, float3(0.92f, 0.92f, 0.92f), 0.9f, 0.0f);
    Components::Handle<Components::Material> disc = MakeTrackMaterial("Track Disc", shader, float3(1.0f, 0.36f, 0.02f), 0.548f, 0.0f);
    Components::Handle<Components::Material> tape = MakeTrackMaterial("Track Tape", shader, float3(0.134f, 0.134f, 0.134f), 0.568f, 0.6f);

    // the carpet: the add-on's texture (Tools/TrackBuilder, when in the import path) darkened by the base
    // colour, rough fibres and a dark blue fuzz. Without the texture, its average colour instead.
    {
        auto& m = road.Get();
        Components::Handle<Components::Texture> albedo = TrackTexture("RC_Road_Albedo.png");
        Components::Handle<Components::Texture> normal = TrackTexture("RC_Road_Normal.png");
        if (albedo.IsValid())
            m.baseColorTexture = albedo;
        else
            m.baseColor = m.baseColor * float3(0.075f, 0.094f, 0.131f);
        if (normal.IsValid())
            m.normalTexture = normal;
        m.baseDiffuseRoughness = 1.0f;
        m.fuzzWeight = 0.88f;
        m.fuzzColor = float3(0.0f, 0.0342f, 0.0961f);
        m.fuzzRoughness = 0.368f;
    }
    {
        auto& m = disc.Get();
        m.baseDiffuseRoughness = 1.0f;
        m.subsurfaceWeight = 0.112f;
        m.subsurfaceColor = float3(1.0f, 0.743f, 0.498f);
    }
    {
        auto& m = tape.Get();
        m.specularColor = float3(0.115f, 0.115f, 0.115f);
        m.fuzzColor = float3(0.197f, 0.197f, 0.197f);
        m.fuzzRoughness = 0.656f;
    }

    auto& t = ent.Get<Components::Track>();
    t = Components::Track{};
    t.stripCount = stripCount;
    t.stripWidth = stripWidth;
    t.stripLength = stripLength;
    t.roadMaterial = road;
    t.borderMaterial = border;
    t.ropeMaterial = rope;
    t.curbRedMaterial = curbRed;
    t.curbWhiteMaterial = curbWhite;
    t.discMaterial = disc;
    t.tapeMaterial = tape;
    return ent;
}

// =================================================================================================
//  Track / gym files (.track, .gym): the component as text (ComponentTextFile.h)
// =================================================================================================
// One [Track] or [Gym] section: every setting, the centerline points and the jumps (arrays, their
// unused tails left out). Not saved: the materials, the reference image and trackId / gymId, which
// stay those of the entity loaded into. Loading is a FULL load: a key missing from the file goes
// back to its default (a file is a whole track, not a partial sheet like .rcsetup). A file with
// no matching section changes nothing. The builder sees the new hash and rebuilds.
namespace TrackFile
{
    static ComponentTextFile::Section TrackSection(Components::Track& t)
    {
        static const Components::Track defaults{};
        return { "Track", (char*)&t, (const char*)&defaults, { "trackId" } };
    }
    static ComponentTextFile::Section GymSection(Components::Gym& g)
    {
        static const Components::Gym defaults{};
        return { "Gym", (char*)&g, (const char*)&defaults, { "gymId" } };
    }
    static const char* Extension(bool gym) { return gym ? ".gym" : ".track"; }

    static bool Save(World::Entity ent, bool gym, const String& path, String& error)
    {
        if (!ent.IsValid() || (gym ? !ent.Has<Components::Gym>() : !ent.Has<Components::Track>()))
        {
            error = gym ? "no Gym on the entity" : "no Track on the entity";
            return false;
        }
        std::string out = std::format("# SeeD {} -- [section] then key = value, arrays as a list, '#' comments.\n"
                                      "# Loading is full: keys left out go back to their defaults.\n", gym ? "gym" : "track");
        if (ent.Has<Components::Name>())
            out += std::format("# {}: {}\n", gym ? "gym" : "track", (const char*)ent.Get<Components::Name>().name);
        ComponentTextFile::Write(out, { gym ? GymSection(ent.Get<Components::Gym>()) : TrackSection(ent.Get<Components::Track>()) }, true);
        std::ofstream f(std::filesystem::path(path.c_str()), std::ios::binary);
        if (!f)
        {
            error = std::format("cannot write {}", path.c_str());
            return false;
        }
        f << out;
        return true;
    }

    template<typename T>
    static bool LoadInto(T& target, ComponentTextFile::Section (*section)(T&), std::istream& f, std::string& skipped, int& applied)
    {
        T scratch = target;
        ComponentTextFile::Section s = section(scratch);
        ComponentTextFile::ResetSaveable(s, true);
        applied = ComponentTextFile::Read(f, { s }, true, skipped);
        if (applied == 0)
            return false;
        target = scratch;
        return true;
    }

    static bool Load(World::Entity ent, bool gym, const String& path, String& report)
    {
        if (!ent.IsValid() || (gym ? !ent.Has<Components::Gym>() : !ent.Has<Components::Track>()))
        {
            report = gym ? "no Gym on the entity" : "no Track on the entity";
            return false;
        }
        std::ifstream f(std::filesystem::path(path.c_str()), std::ios::binary);
        if (!f)
        {
            report = std::format("cannot read {}", path.c_str());
            return false;
        }
        std::string source = std::filesystem::path(path.c_str()).filename().string();
        std::string skipped;
        int applied = 0;
        bool ok = gym ? LoadInto(ent.Get<Components::Gym>(), GymSection, f, skipped, applied)
                      : LoadInto(ent.Get<Components::Track>(), TrackSection, f, skipped, applied);
        if (!ok)
            report = std::format("nothing loaded: no [{}] values in {}", gym ? "Gym" : "Track", source);
        else
            report = std::format("{} values from {}", applied, source);
        if (!skipped.empty())
            report += std::format(", skipped:{}", skipped);
        IOs::Log("{} file: {}", gym ? "Gym" : "Track", report.c_str());
        return ok;
    }

    // The file dialog lives in TrackEditor.h (included after Editor.h); <project>\Tracks or \Gyms.
    void Dialog(bool gym, bool save, const String& proposedFile, void (*result)(String));
    inline World::Entity pending[2];    // [gym] the entity the open dialog saves / loads
    inline String status[2];
    inline World::Entity statusEntity[2];

    // "Save track..." / "Load track..." (or gym) and the last result, for `ent`.
    void DrawButtons(World::Entity ent, bool gym);
}

// =================================================================================================
//  Track editor: top-down 2D view of the selected track
// =================================================================================================

// A screen rectangle showing the track's local XZ plane from above: x to the right, z up.
struct TrackView
{
    TrackGen::V2 centre = { 0.0f, 0.0f };   // track local (x, z) at the rectangle's centre
    float scale = 25.0f;                     // pixels per metre
    ImVec2 pos, size;

    ImVec2 ToScreen(TrackGen::V2 p) const
    {
        return ImVec2(pos.x + size.x * 0.5f + (p.x - centre.x) * scale,
                      pos.y + size.y * 0.5f - (p.y - centre.y) * scale);
    }
    TrackGen::V2 ToWorld(ImVec2 s) const
    {
        return { centre.x + (s.x - pos.x - size.x * 0.5f) / scale,
                 centre.y - (s.y - pos.y - size.y * 0.5f) / scale };
    }
    // Fits mn..mx inside the rectangle, `margin` pixels from its edges.
    void Frame(TrackGen::V2 mn, TrackGen::V2 mx, float margin)
    {
        centre = (mn + mx) * 0.5f;
        float w = std::max(mx.x - mn.x, 2.0f), h = std::max(mx.y - mn.y, 2.0f);
        scale = std::min((size.x - 2.0f * margin) / w, (size.y - 2.0f * margin) / h);
        scale = TrackGen::Clamp(scale, 0.5f, 2000.0f);
    }
};

// What the layout covers: the carpet, the road and the walls (the road may leave the carpet).
static void TrackLayoutBounds(const Components::Track& t, const TrackGen::Build* b, TrackGen::V2& mn, TrackGen::V2& mx)
{
    using namespace TrackGen;
    CarpetArea(t, mn, mx);
    auto grow = [&](V2 p) { mn = { std::min(mn.x, p.x), std::min(mn.y, p.y) }; mx = { std::max(mx.x, p.x), std::max(mx.y, p.y) }; };
    if (!b || !b->ok)
        return;
    for (size_t i = 0; i < b->pts.size(); i++)
    {
        grow(b->pts[i] + b->nors[i] * b->hws[i]);
        grow(b->pts[i] - b->nors[i] * b->hws[i]);
    }
    for (const TrackGen::Polyline& w : b->walls)
        for (V2 p : w.pts)
            grow(p);
}

// What the layout drawing highlights: the canvas's hovered and selected things. Nothing for a thumbnail.
struct TrackLayoutMarks
{
    bool removedWalls = false;      // draw the removed walls, dim
    bool gateNumbers = false;
    int wall = -1;
    int jumps[2] = { -1, -1 };
};

// The generated layout as the 2D editor shows it: carpet strips, road, borders, walls, curbs, discs,
// relief, start line, checkpoints and jumps.
static void TrackDrawLayout(ImDrawList* dl, const TrackView& v, const Components::Track& t, const TrackGen::Build* b, const TrackLayoutMarks& marks = {})
{
    using namespace TrackGen;
    V2 amn, amx;
    CarpetArea(t, amn, amx);
    dl->AddRectFilled(v.ToScreen({ amn.x, amx.y }), v.ToScreen({ amx.x, amn.y }), IM_COL32(70, 95, 140, 45));
    uint strips = std::max(t.stripCount, 1u);
    for (uint k = 1; k < strips; k++)
    {
        float y = amn.y + (amx.y - amn.y) * k / strips;
        dl->AddLine(v.ToScreen({ amn.x, y }), v.ToScreen({ amx.x, y }), IM_COL32(60, 70, 88, 255), 1.0f);
    }
    dl->AddRect(v.ToScreen({ amn.x, amx.y }), v.ToScreen({ amx.x, amn.y }), IM_COL32(90, 105, 130, 255));
    if (!b || !b->ok)
        return;

    uint n = (uint)b->pts.size();
    uint segs = b->cyclic ? n : n - 1;
    float edgePx = Clamp(v.scale * 0.08f, 1.0f, 2.0f);
    for (uint i = 0; i < segs; i++)
    {
        uint j = (i + 1) % n;
        V2 l0 = b->pts[i] + b->nors[i] * b->hws[i], r0 = b->pts[i] - b->nors[i] * b->hws[i];
        V2 l1 = b->pts[j] + b->nors[j] * b->hws[j], r1 = b->pts[j] - b->nors[j] * b->hws[j];
        dl->AddQuadFilled(v.ToScreen(l0), v.ToScreen(l1), v.ToScreen(r1), v.ToScreen(r0), IM_COL32(52, 62, 82, 255));
    }
    for (int side : { 1, -1 })
        for (uint i = 0; i < segs; i++)
        {
            uint j = (i + 1) % n;
            dl->AddLine(v.ToScreen(b->pts[i] + b->nors[i] * (side * b->hws[i])), v.ToScreen(b->pts[j] + b->nors[j] * (side * b->hws[j])), IM_COL32(255, 140, 15, 255), edgePx);
        }
    for (uint i = 0; i < segs; i++)
        dl->AddLine(v.ToScreen(b->pts[i]), v.ToScreen(b->pts[(i + 1) % n]), IM_COL32(255, 255, 255, 70));

    float wallPx = std::max(1.0f, t.borderWidth * v.scale);
    std::vector<ImVec2> sp;
    for (uint k = 0; k < (uint)b->walls.size(); k++)
    {
        const TrackGen::Polyline& w = b->walls[k];
        bool removed = k < (uint)b->wallRemoved.size() && b->wallRemoved[k];
        if (removed && !marks.removedWalls)
            continue;
        ImU32 col = (int)k == marks.wall ? IM_COL32(255, 230, 80, 255) : removed ? IM_COL32(235, 235, 225, 60) : IM_COL32(235, 235, 225, 255);
        sp.clear();
        for (V2 p : w.pts) sp.push_back(v.ToScreen(p));
        dl->AddPolyline(sp.data(), (int)sp.size(), col, w.closed ? ImDrawFlags_Closed : 0, wallPx);
    }
    for (const TrackGen::Polyline& c : b->curbLines)
    {
        sp.clear();
        for (V2 p : c.pts) sp.push_back(v.ToScreen(p));
        dl->AddPolyline(sp.data(), (int)sp.size(), IM_COL32(220, 40, 30, 255), 0, std::max(1.0f, t.curbWidth * v.scale));
    }
    for (const V3& d : b->discs)
        dl->AddCircle(v.ToScreen({ d.x, d.y }), d.z * v.scale, IM_COL32(255, 110, 10, 255), 16, std::min(1.5f, std::max(0.5f, d.z * v.scale)));
    for (const V3& f : b->relief)
        dl->AddCircle(v.ToScreen({ f.x, f.y }), fabsf(f.z) * v.scale, f.z < 0.0f ? IM_COL32(120, 80, 50, 255) : IM_COL32(200, 170, 110, 255), 12, 1.0f);
    if (b->hasStart)
    {
        V2 N = Left(b->startDir);
        dl->AddLine(v.ToScreen(b->startPos + N * b->startHalfWidth), v.ToScreen(b->startPos - N * b->startHalfWidth), IM_COL32(90, 255, 120, 255), 3.0f);
        dl->AddLine(v.ToScreen(b->startPos), v.ToScreen(b->startPos + b->startDir * 1.0f), IM_COL32(90, 255, 120, 255), 2.0f);
    }
    if (marks.gateNumbers)
        for (uint k = 0; k < (uint)b->checkpoints.size(); k++)
        {
            const Gate& g = b->checkpoints[k];
            V2 N = Left(g.dir);
            dl->AddLine(v.ToScreen(g.pos + N * g.halfWidth), v.ToScreen(g.pos - N * g.halfWidth), IM_COL32(80, 200, 255, 200), 2.0f);
            dl->AddText(v.ToScreen(g.pos + N * (g.halfWidth + 0.2f)), IM_COL32(80, 200, 255, 255), std::format("{}", k + 1).c_str());
        }
    for (const JumpPreview& jp : b->jumps)
    {
        bool sel = (int)jp.index == marks.jumps[0] || (int)jp.index == marks.jumps[1];
        ImU32 col = sel ? IM_COL32(255, 230, 80, 255) : IM_COL32(200, 170, 60, 255);
        float w = sel ? 3.0f : edgePx;
        dl->AddQuad(v.ToScreen(jp.corners[0]), v.ToScreen(jp.corners[1]), v.ToScreen(jp.corners[2]), v.ToScreen(jp.corners[3]), col, w);
        dl->AddLine(v.ToScreen(jp.centre), v.ToScreen(jp.centre + jp.dir * 0.5f), col, w);
    }
}

// The 2D editing canvas, shared by the editor's Track Editor window and the game's (GameTrackEditor.h):
// the view, the edit modes, the undo, the live 2D preview. Each window owns one.
class TrackCanvas
{
public:
    enum class Mode { edit, draw, jumps, walls, image, ruler };
    Mode mode = Mode::edit;
    World::Entity target = entityInvalid;
    int selectedJump = -1;

    // ruler: a measuring segment in track local XZ, editor-only (not saved)
    bool rulerValid = false, rulerDragging = false;
    TrackGen::V2 rulerA, rulerB;

    TrackView view;
    bool frameRequested = true;

    int hoverPoint = -1, dragPoint = -1;
    bool pickFirstPoint = false;    // "Make first point": the next point clicked becomes the first
    int hoverJump = -1, dragJump = -1;
    int hoverWall = -1;
    float dragJumpOffset = 0.0f;    // jump distance minus the mouse's arc when the drag started
    bool dragJumpMoved = false;     // false until the mouse passes the drag threshold
    int hoverSegment = -1;
    TrackGen::V2 hoverSegmentPoint;
    bool panning = false;
    bool escapeRequested = false;
    bool dragImage = false;
    TrackGen::V2 dragImageOffset;

    // reference image: its SRV lives in the ImGui descriptor heap, slot 2 (0 = font, 1 = GPU resources window)
    uint64_t referenceKey = 0;
    ImTextureID referenceTex = 0;
    float referenceAspect = 1.0f;       // width / height
    bool ReferenceTexture(const Components::Track& t)
    {
        World::Entity texEnt = t.referenceImage;
        if (!texEnt.IsValid() || !texEnt.Has<Components::Texture>())
            return false;
        Resource* res = assetLibrary.Get<Resource>(texEnt, 0, texEnt.Get<Components::Texture>().id);
        if (res == nullptr || res->GetResource() == nullptr)
            return false;
        ID3D12Resource* r = res->GetResource();
        uint64_t key = (uint64_t)(uintptr_t)r;
        if (key != referenceKey)
        {
            D3D12_RESOURCE_DESC desc = r->GetDesc();
            if (desc.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D)
                return false;
            D3D12_SHADER_RESOURCE_VIEW_DESC srv = {};
            srv.Format = desc.Format;
            srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srv.Texture2D.MostDetailedMip = 0;
            srv.Texture2D.MipLevels = desc.MipLevels;
            UINT64 inc = gpu.descriptorHeap.descriptorIncrementSize;
            D3D12_CPU_DESCRIPTOR_HANDLE cpu = ui.imgCPUHandle;
            cpu.ptr += (SIZE_T)inc;
            gpu.device->CreateShaderResourceView(r, &srv, cpu);
            referenceTex = (ImTextureID)(ui.imgGPUHandle.ptr + inc);
            referenceAspect = desc.Height > 0 ? (float)desc.Width / (float)desc.Height : 1.0f;
            referenceKey = key;
        }
        return true;
    }
    // The image's corners (top-left, top-right, bottom-right, bottom-left), track local XZ.
    void ReferenceCorners(const Components::Track& t, TrackGen::V2 out[4]) const
    {
        float hw = std::max(t.referenceSize, 0.01f) * 0.5f;
        float hh = hw / std::max(referenceAspect, 1e-3f);
        float a = t.referenceRotation * TrackGen::pi / 180.0f;
        TrackGen::V2 c = { t.referenceX, t.referenceZ };
        TrackGen::V2 local[4] = { { -hw, hh }, { hw, hh }, { hw, -hh }, { -hw, -hh } };
        for (int i = 0; i < 4; i++)
            out[i] = c + TrackGen::Rot(local[i], a);
    }

    std::shared_ptr<TrackGen::Build> preview;
    uint64_t previewHash = 0;
    bool previewHasWalls = false;

    std::vector<Components::Track> undo;    // whole-component snapshots, only the shape is restored
    std::string file;   // name of the .track last loaded or saved here; cleared by a new drawing or another track

    // The track this canvas edits: a new one starts with a fresh view, no undo, no selection.
    void SetTarget(World::Entity track)
    {
        if (track == target)
            return;
        target = track;
        file.clear();
        frameRequested = true;
        undo.clear();
        selectedJump = -1;
        preview = nullptr;
        previewHash = 0;
    }
    // The target, if it is still a track.
    Components::Track* TargetTrack()
    {
        if (!target.IsValid() || !target.Has<Components::Track>())
        {
            target = entityInvalid;
            return nullptr;
        }
        return &target.Get<Components::Track>();
    }

    // Esc ends a drawing (the track stays open) or a point pick. Returns whether it was used.
    bool KeyEvent()
    {
        if ((mode == Mode::draw || pickFirstPoint) && ios.keys.pressed[VK_ESCAPE])
        {
            escapeRequested = true;
            return true;
        }
        return false;
    }

    void SetMode(Components::Track& t, Mode m)
    {
        if (m == Mode::draw && mode != Mode::draw)
            t.closed = false;   // drawing continues from the last point, so the loop opens
        mode = m;
    }
    void NewDrawing(Components::Track& t)
    {
        file.clear();
        PushUndo(t);
        t.pointCount = 0;
        t.closed = false;
        mode = Mode::draw;
    }

    void PushUndo(const Components::Track& t)
    {
        if (undo.size() >= 64)
            undo.erase(undo.begin());
        undo.push_back(t);
    }
    void PopUndo(Components::Track& t)
    {
        if (undo.empty())
            return;
        const Components::Track& u = undo.back();
        t.pointCount = u.pointCount;
        memcpy(t.pointX, u.pointX, sizeof(t.pointX));
        memcpy(t.pointZ, u.pointZ, sizeof(t.pointZ));
        memcpy(t.pointWidth, u.pointWidth, sizeof(t.pointWidth));
        t.closed = u.closed;
        t.jumpCount = u.jumpCount;
        memcpy(t.jumpSegment, u.jumpSegment, sizeof(t.jumpSegment));
        memcpy(t.jumpAlong, u.jumpAlong, sizeof(t.jumpAlong));
        memcpy(t.jumpDistance, u.jumpDistance, sizeof(t.jumpDistance));
        memcpy(t.jumpOffset, u.jumpOffset, sizeof(t.jumpOffset));
        t.removedWallCount = u.removedWallCount;
        memcpy(t.removedWallX, u.removedWallX, sizeof(t.removedWallX));
        memcpy(t.removedWallZ, u.removedWallZ, sizeof(t.removedWallZ));
        undo.pop_back();
    }

    // The centre of the points' bounding box.
    static TrackGen::V2 PointsCentre(const Components::Track& t, uint count)
    {
        float mnx = t.pointX[0], mxx = mnx, mnz = t.pointZ[0], mxz = mnz;
        for (uint i = 1; i < count; i++)
        {
            mnx = std::min(mnx, t.pointX[i]); mxx = std::max(mxx, t.pointX[i]);
            mnz = std::min(mnz, t.pointZ[i]); mxz = std::max(mxz, t.pointZ[i]);
        }
        return { 0.5f * (mnx + mxx), 0.5f * (mnz + mxz) };
    }

    // Moves the whole track (points, removed walls, reference image) so the points are centred on the carpet.
    void CentreOnCarpet(Components::Track& t)
    {
        uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
        if (count == 0)
            return;
        PushUndo(t);
        TrackGen::V2 c = PointsCentre(t, count);
        for (uint i = 0; i < count; i++)
        {
            t.pointX[i] -= c.x;
            t.pointZ[i] -= c.y;
        }
        for (uint i = 0; i < std::min(t.removedWallCount, (uint)TRACK_MAX_REMOVED_WALLS); i++)
        {
            t.removedWallX[i] -= c.x;
            t.removedWallZ[i] -= c.y;
        }
        t.referenceX -= c.x;
        t.referenceZ -= c.y;
        frameRequested = true;
    }

    // Around the carpet's centre: turns the whole track 180 degrees (sx = sz = -1) or mirrors it left-right
    // (sx = -1, sz = 1). The reference image turns with it; a mirrored photo would no longer match, so it stays.
    void Flip(Components::Track& t, float sx, float sz)
    {
        uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
        if (count == 0)
            return;
        PushUndo(t);
        for (uint i = 0; i < count; i++)
        {
            t.pointX[i] *= sx;
            t.pointZ[i] *= sz;
        }
        for (uint i = 0; i < std::min(t.removedWallCount, (uint)TRACK_MAX_REMOVED_WALLS); i++)
        {
            t.removedWallX[i] *= sx;
            t.removedWallZ[i] *= sz;
        }
        if (sx == sz)
        {
            t.referenceX *= sx;
            t.referenceZ *= sz;
            t.referenceRotation = fmodf(t.referenceRotation + 180.0f, 360.0f);
        }
        frameRequested = true;
    }

    // Scales the point positions by `f` around the points' bounding-box centre, so the track
    // stays where it is. Jumps stay at their place on their segment. Road width does not scale.
    void ScalePoints(Components::Track& t, float f)
    {
        uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
        if (count == 0)
            return;
        PushUndo(t);
        TrackGen::V2 centre = PointsCentre(t, count);
        float cx = centre.x, cz = centre.y;
        for (uint i = 0; i < count; i++)
        {
            TrackGen::V2 p = TrackGen::InsideCarpet(t, { cx + (t.pointX[i] - cx) * f, cz + (t.pointZ[i] - cz) * f }, t.pointWidth[i]);
            t.pointX[i] = p.x;
            t.pointZ[i] = p.y;
        }
    }

    ImVec2 ToScreen(TrackGen::V2 p) const { return view.ToScreen(p); }
    TrackGen::V2 ToWorld(ImVec2 s) const { return view.ToWorld(s); }

    // The points, the carpet and the generated layout in view.
    void FrameView(const Components::Track& t)
    {
        TrackGen::V2 mn, mx;
        TrackLayoutBounds(t, preview.get(), mn, mx);
        for (uint i = 0; i < std::min(t.pointCount, (uint)TRACK_MAX_POINTS); i++)
        {
            mn = { std::min(mn.x, t.pointX[i]), std::min(mn.y, t.pointZ[i]) };
            mx = { std::max(mx.x, t.pointX[i]), std::max(mx.y, t.pointZ[i]) };
        }
        view.Frame(mn, mx, 20.0f);
    }

    // Replaces the target with a .track file; the old shape comes back with Undo.
    bool Load(const String& path, String& report)
    {
        if (Components::Track* t = TargetTrack())
            PushUndo(*t);
        frameRequested = true;
        bool ok = TrackFile::Load(target, false, path, report);
        if (ok)
            file = std::filesystem::path(path.c_str()).stem().string();
        return ok;
    }

    // The canvas, over the rest of the window's content region.
    void Draw(Components::Track& t);
};

class TrackEditorWindow : public EditorWindow
{
public:
    TrackEditorWindow() : EditorWindow("Track Editor") {}

    TrackCanvas canvas;

    // New > Track: asks for the carpet area first, then creates the track and starts drawing it.
    bool newTrackRequested = false;
    uint newStripCount = 9;
    float newStripWidth = 2.0f;
    float newStripLength = 30.0f;
    void AskNewTrack()
    {
        newTrackRequested = true;
        Open();
    }
    void DrawNewTrackDialog();

    void Edit(World::Entity track, TrackCanvas::Mode m)
    {
        canvas.SetTarget(track);
        canvas.mode = m;
        canvas.frameRequested = true;
        Open();
        ImGui::SetWindowFocus(name.c_str());
    }

    bool KeyEvent() override { return isOpen && canvas.KeyEvent(); }

    void Update() override;
    void DrawPanel(World::Entity trackEnt, Components::Track& t);
};
TrackEditorWindow trackEditorWindow;

// FileBrowserWindow results (plain function pointers: the entity rides on TrackFile::pending).
static void TrackFileSaveDone(bool gym, String path)
{
    using namespace TrackFile;
    if (path.empty() || !pending[gym].IsValid()) return;
    String error;
    bool saved = Save(pending[gym], gym, path, error);
    status[gym] = saved ? String(std::format("saved {}", std::filesystem::path(path.c_str()).filename().string()).c_str()) : error;
    if (saved && !gym && trackEditorWindow.canvas.target == pending[gym])
        trackEditorWindow.canvas.file = std::filesystem::path(path.c_str()).stem().string();
    statusEntity[gym] = pending[gym];
}
static void TrackFileLoadDone(bool gym, String path)
{
    using namespace TrackFile;
    World::Entity e = pending[gym];
    if (path.empty() || !e.IsValid()) return;
    if (!gym && trackEditorWindow.canvas.target == e)
        trackEditorWindow.canvas.Load(path, status[gym]);
    else
        Load(e, gym, path, status[gym]);
    statusEntity[gym] = e;
}

void TrackFile::DrawButtons(World::Entity ent, bool gym)
{
    const char* what = gym ? "gym" : "track";
    ImGui::PushID(gym ? "gymFile" : "trackFile");
    if (ImGui::Button(gym ? "Save gym..." : "Save track..."))
    {
        pending[gym] = ent;
        std::string file = std::string(ent.Has<Components::Name>() ? (const char*)ent.Get<Components::Name>().name : what) + Extension(gym);
        if (gym) Dialog(true, true, String(file.c_str()), [](String path) { TrackFileSaveDone(true, path); });
        else Dialog(false, true, String(file.c_str()), [](String path) { TrackFileSaveDone(false, path); });
    }
    ImGui::SetItemTooltip(gym ? "Write every gym setting to a .gym text file (not the materials)."
                              : "Write the whole track to a .track text file: the points, the jumps and every setting\n(not the materials nor the reference image).");
    ImGui::SameLine();
    if (ImGui::Button(gym ? "Load gym..." : "Load track..."))
    {
        pending[gym] = ent;
        if (gym) Dialog(true, false, String(), [](String path) { TrackFileLoadDone(true, path); });
        else Dialog(false, false, String(), [](String path) { TrackFileLoadDone(false, path); });
    }
    ImGui::SetItemTooltip(gym ? "Replace this gym's settings with a .gym file. Keys missing from the file go back to their defaults;\nthe materials stay. Save the world afterwards to keep it in the scene."
                              : "Replace this track with a .track file (points, jumps, settings). Keys missing from the file go back\nto their defaults; the materials and reference image stay. Save the world afterwards to keep it in the scene.");
    if (statusEntity[gym] == ent && !status[gym].empty())
        ImGui::TextDisabled("%s", status[gym].c_str());
    ImGui::PopID();
}

static void TrackDrawJumpParams(Components::Track& t, uint j)
{
    ImGui::PushID((int)j);
    int type = (int)std::min(t.jumpType[j], (uint)TrackGen::jumpTypeCount - 1);
    if (ImGui::Combo("type", &type, TrackGen::jumpTypeNames, TrackGen::jumpTypeCount) && (uint)type != t.jumpType[j])
    {
        t.jumpType[j] = (uint)type;
        t.ApplyJumpTypeDefaults(j);
    }
    if (t.jumpDistance[j] >= 0.0f)
        ImGui::TextDisabled("at %.2f m: open the track editor to place it on a segment", t.jumpDistance[j]);
    else
    {
        uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
        int segs = t.closed && count >= 3 ? (int)count : std::max((int)count - 1, 1);
        int segment = (int)t.jumpSegment[j];
        if (ImGui::SliderInt("segment", &segment, 0, segs - 1))
            t.jumpSegment[j] = (uint)segment;
        ImGui::SetItemTooltip("From point %d to point %d.", segment, (segment + 1) % std::max((int)count, 1));
        float percent = t.jumpAlong[j] * 100.0f;
        if (ImGui::DragFloat("position", &percent, 0.2f, 0.0f, 100.0f, "%.1f %%", ImGuiSliderFlags_AlwaysClamp))
            t.jumpAlong[j] = percent / 100.0f;
        ImGui::SetItemTooltip("Along the segment, from its first point.");
    }
    ImGui::DragFloat("offset", &t.jumpOffset[j], 0.01f, -50.0f, 50.0f, "%.2f m");
    ImGui::SetItemTooltip("To the left of the centerline.");
    ImGui::DragFloat("width", &t.jumpWidth[j], 0.01f, 0.0f, 50.0f, t.jumpWidth[j] > 0.0f ? "%.2f m" : "road width");
    ImGui::DragFloat("height", &t.jumpHeight[j], 0.005f, 0.01f, 5.0f, "%.3f m");
    uint type_ = t.jumpType[j];
    if (type_ == TrackGen::jumpBump || type_ == TrackGen::jumpWhoops)
    {
        ImGui::DragFloat("bump length", &t.jumpBumpLength[j], 0.01f, 0.05f, 20.0f, "%.2f m");
        if (type_ == TrackGen::jumpWhoops)
        {
            int count = (int)t.jumpBumpCount[j];
            if (ImGui::SliderInt("count", &count, 1, 6))
                t.jumpBumpCount[j] = (uint)count;
        }
    }
    else
    {
        ImGui::DragFloat("take-off length", &t.jumpUpLength[j], 0.01f, 0.05f, 20.0f, "%.2f m");
        if (type_ != TrackGen::jumpKicker)
        {
            ImGui::DragFloat("top length", &t.jumpTopLength[j], 0.01f, 0.0f, 20.0f, "%.2f m");
            ImGui::DragFloat(type_ == TrackGen::jumpSteps ? "stairs length" : "landing length", &t.jumpDownLength[j], 0.01f, 0.05f, 20.0f, "%.2f m");
        }
        if (type_ == TrackGen::jumpSteps)
        {
            int steps = (int)t.jumpBumpCount[j];
            if (ImGui::SliderInt("steps", &steps, 1, 50))
                t.jumpBumpCount[j] = (uint)steps;
            ImGui::SetItemTooltip("Number of risers down to the floor, each height / steps high. One step = a vertical drop at the end of the top.");
        }
        if (type_ == TrackGen::jumpDouble)
            ImGui::DragFloat("gap", &t.jumpGap[j], 0.01f, 0.0f, 20.0f, "%.2f m");
    }
    ImGui::Checkbox("smooth ramps", &t.jumpSmooth[j]);
    if (t.jumpSmooth[j])
    {
        int segs = (int)t.jumpSegments[j];
        ImGui::SameLine();
        ImGui::SetNextItemWidth(80.0f);
        if (ImGui::SliderInt("segments", &segs, 1, 64))
            t.jumpSegments[j] = (uint)segs;
    }
    ImGui::Checkbox("reverse", &t.jumpReverse[j]);
    ImGui::SameLine();
    ImGui::Checkbox("edge tape", &t.jumpTape[j]);
    if (t.jumpTape[j])
        ImGui::DragFloat("tape width", &t.jumpTapeWidth[j], 0.002f, 0.005f, 0.5f, "%.3f m");
    ImGui::PopID();
}

// Brings a wall back: drops every removal point that holds it.
static void TrackRestoreWall(Components::Track& t, const std::vector<TrackGen::Polyline>& walls, uint wall)
{
    uint kept = 0;
    for (uint j = 0; j < std::min(t.removedWallCount, (uint)TRACK_MAX_REMOVED_WALLS); j++)
    {
        TrackGen::V2 p = { t.removedWallX[j], t.removedWallZ[j] };
        if (TrackGen::NearestWall(walls, p, TrackGen::removedWallReach) == (int)wall)
            continue;
        t.removedWallX[kept] = p.x;
        t.removedWallZ[kept] = p.y;
        kept++;
    }
    t.removedWallCount = kept;
}

// The jump fields live in parallel arrays: removing one shifts them all.
static void TrackDeleteJump(Components::Track& t, uint index)
{
    for (uint j = index; j + 1 < t.jumpCount; j++)
    {
        t.jumpSegment[j] = t.jumpSegment[j + 1]; t.jumpAlong[j] = t.jumpAlong[j + 1];
        t.jumpDistance[j] = t.jumpDistance[j + 1]; t.jumpOffset[j] = t.jumpOffset[j + 1]; t.jumpType[j] = t.jumpType[j + 1];
        t.jumpWidth[j] = t.jumpWidth[j + 1]; t.jumpHeight[j] = t.jumpHeight[j + 1]; t.jumpUpLength[j] = t.jumpUpLength[j + 1];
        t.jumpTopLength[j] = t.jumpTopLength[j + 1]; t.jumpDownLength[j] = t.jumpDownLength[j + 1]; t.jumpGap[j] = t.jumpGap[j + 1];
        t.jumpBumpLength[j] = t.jumpBumpLength[j + 1]; t.jumpBumpCount[j] = t.jumpBumpCount[j + 1]; t.jumpSegments[j] = t.jumpSegments[j + 1];
        t.jumpSmooth[j] = t.jumpSmooth[j + 1]; t.jumpReverse[j] = t.jumpReverse[j + 1]; t.jumpTape[j] = t.jumpTape[j + 1];
        t.jumpTapeWidth[j] = t.jumpTapeWidth[j + 1];
    }
    if (t.jumpCount > 0)
        t.jumpCount--;
    t.ResetJump(t.jumpCount);
}

// Jumps keep their place when a point splits or merges their segment. The split is measured on the
// straight lines between the clicked points, close enough to the rounded centerline for an edit.
static float TrackChordFraction(TrackGen::V2 a, TrackGen::V2 p, TrackGen::V2 c)
{
    TrackGen::V2 d = c - a;
    float L2 = TrackGen::Dot(d, d);
    return L2 > 1e-12f ? TrackGen::Clamp(TrackGen::Dot(p - a, d) / L2, 0.01f, 0.99f) : 0.5f;
}
static void TrackSplitJumpSegment(Components::Track& t, uint at, TrackGen::V2 p)
{
    uint n = t.pointCount;
    if (n == 0)
        return;
    uint split = (at + n - 1) % n;
    float f = TrackChordFraction({ t.pointX[split], t.pointZ[split] }, p, { t.pointX[at % n], t.pointZ[at % n] });
    for (uint j = 0; j < t.jumpCount; j++)
    {
        if (at > 0 && t.jumpSegment[j] == split)
        {
            if (t.jumpAlong[j] < f)
                t.jumpAlong[j] /= f;
            else
            {
                t.jumpSegment[j]++;
                t.jumpAlong[j] = (t.jumpAlong[j] - f) / (1.0f - f);
            }
        }
        else if (t.jumpSegment[j] >= at)
            t.jumpSegment[j]++;
    }
}
// A closed loop starts at point `first` from now on (the start line moves there); jumps keep their place.
static void TrackMakeFirstPoint(Components::Track& t, uint first)
{
    uint n = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
    if (first == 0 || first >= n)
        return;
    std::rotate(t.pointX, t.pointX + first, t.pointX + n);
    std::rotate(t.pointZ, t.pointZ + first, t.pointZ + n);
    std::rotate(t.pointWidth, t.pointWidth + first, t.pointWidth + n);
    for (uint j = 0; j < std::min(t.jumpCount, (uint)TRACK_MAX_JUMPS); j++)
        t.jumpSegment[j] = (t.jumpSegment[j] + n - first) % n;
}
static void TrackMergeJumpSegments(Components::Track& t, uint at)
{
    uint n = t.pointCount;
    bool cyclic = t.closed && n >= 3;
    bool hasBefore = cyclic || at > 0, hasAfter = cyclic || at + 1 < n;
    uint before = (at + n - 1) % n;
    TrackGen::V2 a = { t.pointX[before], t.pointZ[before] }, p = { t.pointX[at], t.pointZ[at] }, c = { t.pointX[(at + 1) % n], t.pointZ[(at + 1) % n] };
    float la = TrackGen::Length(p - a), lc = TrackGen::Length(c - p);
    float f = la + lc > 1e-6f ? la / (la + lc) : 0.5f;
    for (uint j = 0; j < t.jumpCount; j++)
    {
        uint& seg = t.jumpSegment[j];
        float& along = t.jumpAlong[j];
        if (hasBefore && hasAfter && seg == before)
            along *= f;
        else if (hasBefore && hasAfter && seg == at)
        {
            seg = before;
            along = f + along * (1.0f - f);
        }
        else if (!hasBefore && seg == at)
            along = 0.0f;                                   // first point removed: onto the new start
        else if (!hasAfter && seg == before)
        {
            seg = before > 0 ? before - 1 : 0;              // last point removed: onto the new end
            along = 1.0f;
        }
        if (seg > at)
            seg--;
    }
}

static void TrackInsertPoint(Components::Track& t, uint at, TrackGen::V2 p, float width)
{
    if (t.pointCount >= TRACK_MAX_POINTS || at > t.pointCount)
        return;
    TrackSplitJumpSegment(t, at, p);
    for (uint i = t.pointCount; i > at; i--)
    {
        t.pointX[i] = t.pointX[i - 1];
        t.pointZ[i] = t.pointZ[i - 1];
        t.pointWidth[i] = t.pointWidth[i - 1];
    }
    t.pointX[at] = p.x;
    t.pointZ[at] = p.y;
    t.pointWidth[at] = width;
    t.pointCount++;
}

static void TrackDeletePoint(Components::Track& t, uint at)
{
    if (at >= t.pointCount)
        return;
    TrackMergeJumpSegments(t, at);
    for (uint i = at; i + 1 < t.pointCount; i++)
    {
        t.pointX[i] = t.pointX[i + 1];
        t.pointZ[i] = t.pointZ[i + 1];
        t.pointWidth[i] = t.pointWidth[i + 1];
    }
    t.pointCount--;
    t.pointWidth[t.pointCount] = 1.0f;
    if (t.pointCount < 3)
        t.closed = false;
}

void TrackEditorWindow::Update()
{
    // the selected track, else the one being edited
    World::Entity sel = editorState.selectedObject;
    if (sel.IsValid() && sel.Has<Components::Track>())
        canvas.SetTarget(sel);
    Components::Track* track = canvas.TargetTrack();

    ImGui::SetNextWindowSize(ImVec2(1100, 750), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin(name.c_str(), &isOpen))
    {
        ImGui::End();
        return;
    }
    DrawNewTrackDialog();
    if (track == nullptr)
    {
        ImGui::TextDisabled("Select a Track entity, or create one with New > Track.");
        ImGui::End();
        return;
    }

    Components::Track& t = *track;
    if (ImGui::BeginTable("trackEditor", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
    {
        ImGui::TableSetupColumn("panel", ImGuiTableColumnFlags_WidthFixed, 280.0f);
        ImGui::TableSetupColumn("canvas", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::BeginChild("panel");
        DrawPanel(canvas.target, t);
        ImGui::EndChild();
        ImGui::TableSetColumnIndex(1);
        canvas.Draw(t);
        ImGui::EndTable();
    }
    ImGui::End();
}

void TrackEditorWindow::DrawNewTrackDialog()
{
    if (newTrackRequested)
    {
        ImGui::OpenPopup("New track");
        newTrackRequested = false;
    }
    if (!ImGui::BeginPopupModal("New track", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextUnformatted("The carpet: strips laid side by side. The track is drawn on them.");
    uint one = 1, most = 64;
    ImGui::DragScalar("strips", ImGuiDataType_U32, &newStripCount, 0.1f, &one, &most);
    ImGui::DragFloat("strip width", &newStripWidth, 0.01f, 0.2f, 10.0f, "%.2f m");
    ImGui::DragFloat("strip length", &newStripLength, 0.1f, 1.0f, 200.0f, "%.1f m");
    ImGui::TextDisabled("Carpet area: %.1f x %.1f m", newStripLength, newStripCount * newStripWidth);
    if (ImGui::Button("Create"))
    {
        World::Entity track = MakeTrack(newStripCount, newStripWidth, newStripLength);
        editorState.selectedObject = track;
        editorState.dirtyHierarchy = true;
        Edit(track, TrackCanvas::Mode::draw);
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void TrackEditorWindow::DrawPanel(World::Entity trackEnt, Components::Track& t)
{
    if (trackEnt.Has<Components::Name>())
        ImGui::Text("%s", trackEnt.Get<Components::Name>().name);

    auto modeButton = [&](const char* label, TrackCanvas::Mode m)
    {
        bool active = canvas.mode == m;
        if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(label))
            canvas.SetMode(t, m);
        if (active) ImGui::PopStyleColor();
    };
    modeButton("Edit", TrackCanvas::Mode::edit);
    ImGui::SameLine();
    modeButton("Draw", TrackCanvas::Mode::draw);
    ImGui::SameLine();
    modeButton("Jumps##mode", TrackCanvas::Mode::jumps);   // "Jumps" alone clashes with the Jumps collapsing header
    ImGui::SameLine();
    modeButton("Walls", TrackCanvas::Mode::walls);
    ImGui::SameLine();
    modeButton("Image", TrackCanvas::Mode::image);
    ImGui::SameLine();
    modeButton("Ruler", TrackCanvas::Mode::ruler);
    if (ImGui::Button("New drawing"))
        canvas.NewDrawing(t);

    bool closed = t.closed;
    if (ImGui::Checkbox("closed loop", &closed))
    {
        canvas.PushUndo(t);
        t.closed = closed;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%u / %u points", t.pointCount, TRACK_MAX_POINTS);

    ImGui::BeginDisabled(!t.closed || t.pointCount < 3);
    if (ImGui::Button(canvas.pickFirstPoint ? "Click a point... (Esc)" : "Make first point"))
    {
        canvas.pickFirstPoint = !canvas.pickFirstPoint;
        canvas.mode = TrackCanvas::Mode::edit;
    }
    ImGui::SetItemTooltip("Then click a point: the loop starts there, so the start line moves to it. Jumps keep their place.");
    ImGui::EndDisabled();
    if (!t.closed)
        canvas.pickFirstPoint = false;

    ImGui::BeginDisabled(t.pointCount == 0);
    if (ImGui::Button("Scale -0.1"))
        canvas.ScalePoints(t, 0.9f);
    ImGui::SetItemTooltip("Shrinks the point positions by 10%% around the track's centre (jumps follow, road width stays).");
    ImGui::SameLine();
    if (ImGui::Button("Scale +0.1"))
        canvas.ScalePoints(t, 1.1f);
    ImGui::SetItemTooltip("Grows the point positions by 10%% around the track's centre (jumps follow, road width stays).");
    ImGui::SameLine();
    if (ImGui::Button("Centre on carpet"))
        canvas.CentreOnCarpet(t);
    ImGui::SetItemTooltip("Moves the whole track so its points are centred on the carpet strips.");
    ImGui::SameLine();
    if (ImGui::Button("Turn 180"))
        canvas.Flip(t, -1.0f, -1.0f);
    ImGui::SetItemTooltip("Turns the whole track half a turn around the carpet's centre (the reference image turns with it).");
    ImGui::SameLine();
    if (ImGui::Button("Mirror"))
        canvas.Flip(t, -1.0f, 1.0f);
    ImGui::SetItemTooltip("Mirrors the whole track left-right around the carpet's centre: left turns become right turns.\nThe reference image stays as it is.");
    ImGui::EndDisabled();

    if (ImGui::Button("Frame"))
        canvas.frameRequested = true;
    ImGui::SameLine();
    if (ImGui::Button("Build"))
        world.GetSystem<Systems::TrackBuilder>().RequestFullBuild(trackEnt);
    ImGui::SetItemTooltip("Builds the 3D track at full resolution, with its surface relief. While this window is open, edits rebuild a lighter preview.");
    ImGui::SameLine();
    ImGui::BeginDisabled(canvas.undo.empty());
    if (ImGui::Button("Undo"))
        canvas.PopUndo(t);
    ImGui::EndDisabled();
    TrackFile::DrawButtons(trackEnt, false);

    ImGui::Separator();
    if (canvas.preview && canvas.preview->ok)
    {
        ImGui::Text("Length %.1f m", canvas.preview->total);
        ImGui::Text("Min radius %.2f m", canvas.preview->minRadius);
        if (!canvas.preview->cyclic)
            ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f), "Open track (not a loop)");
    }
    else if (canvas.preview)
        ImGui::TextDisabled("%s", canvas.preview->message.c_str());
    Systems::TrackBuilder::Record* rec = world.GetSystem<Systems::TrackBuilder>().Find(trackEnt);
    if (rec && rec->build && rec->build->ok)
        ImGui::TextDisabled("3D: %zu pieces, %.0f ms%s%s", rec->pieces.size(), rec->build->milliseconds,
                            rec->builtPreview ? ", preview" : "", rec->builtHash == TrackHash(t) ? "" : " (pending)");

    ImGui::Separator();
    switch (canvas.mode)
    {
    case TrackCanvas::Mode::draw:
        ImGui::TextWrapped("LMB add a point, Ctrl snaps to 15 deg. Click the first point, Enter or RMB to close the loop. "
                           "Esc stops (the track stays open). Backspace removes the last point.");
        break;
    case TrackCanvas::Mode::edit:
        ImGui::TextWrapped("Drag a point to move it, drag a segment to insert one. RMB or Del deletes. "
                           "Shift+wheel on a point changes the road width there (%.2fx).",
                           canvas.hoverPoint >= 0 ? t.pointWidth[canvas.hoverPoint] : 1.0f);
        break;
    case TrackCanvas::Mode::jumps:
        ImGui::TextWrapped("LMB on the track adds a jump, drag it along the track, RMB deletes.");
        break;
    case TrackCanvas::Mode::walls:
        if (t.wallMode != TrackGen::wallCells)
            ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f), "Only shared cell walls can be removed.");
        ImGui::TextWrapped("LMB on a wall removes it, LMB on a removed (dim) wall brings it back.");
        ImGui::TextDisabled("%u / %u removed", t.removedWallCount, TRACK_MAX_REMOVED_WALLS);
        ImGui::BeginDisabled(t.removedWallCount == 0);
        if (ImGui::Button("Restore all walls"))
        {
            canvas.PushUndo(t);
            t.removedWallCount = 0;
        }
        ImGui::EndDisabled();
        break;
    case TrackCanvas::Mode::image:
        ImGui::TextWrapped("Place the reference image: LMB drag moves it, Shift+wheel scales it around the mouse, Ctrl+wheel rotates (Alt: finer).");
        break;
    case TrackCanvas::Mode::ruler:
        ImGui::TextWrapped("LMB drag measures a distance; the ends snap to track points, Ctrl snaps to 15 deg. RMB clears it.");
        if (canvas.rulerValid)
            ImGui::Text("Ruler %.2f m", TrackGen::Length(canvas.rulerB - canvas.rulerA));
        break;
    }
    ImGui::TextDisabled("MMB / RMB drag pans, wheel zooms, Ctrl+Z undoes.");

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Reference image", canvas.mode == TrackCanvas::Mode::image ? ImGuiTreeNodeFlags_DefaultOpen : 0))
    {
        ImGui::PushID("reference");
        UIHelpers::DrawHandle(*(EntityBase*)&t.referenceImage, Components::Texture::mask);
        ImGui::PopID();
        float c[2] = { t.referenceX, t.referenceZ };
        if (ImGui::DragFloat2("centre", c, 0.05f, -10000.0f, 10000.0f, "%.2f m"))
        {
            t.referenceX = c[0];
            t.referenceZ = c[1];
        }
        ImGui::DragFloat("width", &t.referenceSize, 0.05f, 0.1f, 10000.0f, "%.2f m");
        ImGui::SetItemTooltip("Width of the image in metres: scale it until a known distance on the photo matches the grid.");
        ImGui::DragFloat("rotation", &t.referenceRotation, 0.25f, -360.0f, 360.0f, "%.1f deg");
        ImGui::SliderFloat("opacity", &t.referenceOpacity, 0.0f, 1.0f);
        if (ImGui::Button("Centre on track") && canvas.preview && canvas.preview->ok)
        {
            t.referenceX = 0.5f * (canvas.preview->areaMin.x + canvas.preview->areaMax.x);
            t.referenceZ = 0.5f * (canvas.preview->areaMin.y + canvas.preview->areaMax.y);
        }
    }

    if (ImGui::CollapsingHeader("Jumps", ImGuiTreeNodeFlags_DefaultOpen))
    {
        for (uint j = 0; j < t.jumpCount; j++)
        {
            ImGui::PushID((int)j);
            char label[64];
            snprintf(label, sizeof(label), "%u %s, segment %u at %.0f%%", j, TrackGen::jumpTypeNames[std::min(t.jumpType[j], (uint)TrackGen::jumpTypeCount - 1)], t.jumpSegment[j], t.jumpAlong[j] * 100.0f);
            if (ImGui::Selectable(label, canvas.selectedJump == (int)j))
                canvas.selectedJump = (int)j;
            ImGui::PopID();
        }
        if (canvas.selectedJump >= 0 && canvas.selectedJump < (int)t.jumpCount)
        {
            ImGui::Separator();
            TrackDrawJumpParams(t, (uint)canvas.selectedJump);
            if (ImGui::Button("Delete jump"))
            {
                canvas.PushUndo(t);
                TrackDeleteJump(t, (uint)canvas.selectedJump);
                canvas.selectedJump = -1;
            }
        }
    }

    if (canvas.preview && !canvas.preview->issues.empty() && ImGui::CollapsingHeader("Issues", ImGuiTreeNodeFlags_DefaultOpen))
    {
        for (uint i = 0; i < (uint)canvas.preview->issues.size() && i < 300; i++)
        {
            ImGui::PushID((int)i);
            if (ImGui::Selectable(canvas.preview->issues[i].text.c_str()))
                canvas.view.centre = canvas.preview->issues[i].pos;
            ImGui::PopID();
        }
    }
}

void TrackCanvas::Draw(Components::Track& t)
{
    using namespace TrackGen;
    ImGuiIO& io = ImGui::GetIO();
    view.pos = ImGui::GetCursorScreenPos();
    view.size = ImGui::GetContentRegionAvail();
    view.size.x = std::max(view.size.x, 100.0f);
    view.size.y = std::max(view.size.y, 100.0f);
    ImGui::InvisibleButton("canvas", view.size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    bool hovered = ImGui::IsItemHovered();
    bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(view.pos, ImVec2(view.pos.x + view.size.x, view.pos.y + view.size.y), true);
    dl->AddRectFilled(view.pos, ImVec2(view.pos.x + view.size.x, view.pos.y + view.size.y), IM_COL32(28, 30, 34, 255));

    V2 mouse = ToWorld(io.MousePos);
    uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
    if (count == 0 && mode == Mode::edit)
        mode = Mode::draw;

    // ---- the point a click in draw mode would add (Ctrl: 15 degree steps from the last point)
    V2 drawPoint = mouse;
    if (mode == Mode::draw && io.KeyCtrl && count > 0)
    {
        V2 last = { t.pointX[count - 1], t.pointZ[count - 1] };
        V2 v = mouse - last;
        float L = Length(v);
        if (L > 1e-6f)
        {
            float st = 15.0f * pi / 180.0f;
            float a = roundf(atan2f(v.y, v.x) / st) * st;
            drawPoint = last + V2{ cosf(a), sinf(a) } * L;
        }
    }
    drawPoint = TrackGen::InsideCarpet(t, drawPoint, count > 0 ? t.pointWidth[count - 1] : 1.0f);
    bool nearFirst = false;
    if (mode == Mode::draw && count >= 3)
    {
        ImVec2 f = ToScreen({ t.pointX[0], t.pointZ[0] });
        nearFirst = fabsf(f.x - io.MousePos.x) < 9.0f && fabsf(f.y - io.MousePos.y) < 9.0f;
    }

    // ---- preview: the component as is, plus the point under the mouse while drawing
    bool showMousePoint = mode == Mode::draw && hovered && !nearFirst && count < TRACK_MAX_POINTS;
    bool dragging = dragPoint >= 0 || dragJump >= 0;
    {
        static Components::Track scratch;   // 3 KB: not on the stack every frame
        scratch = t;
        if (showMousePoint)
        {
            scratch.pointX[count] = drawPoint.x;
            scratch.pointZ[count] = drawPoint.y;
            scratch.pointWidth[count] = count > 0 ? t.pointWidth[count - 1] : 1.0f;
            scratch.pointCount = count + 1;
            scratch.closed = false;
        }
        uint64_t hash = TrackHash(scratch);
        bool wantWalls = !dragging && !showMousePoint;
        if (hash != previewHash || (wantWalls && !previewHasWalls))
        {
            TrackGen::Options opt;
            opt.meshes = false;
            opt.walls = wantWalls;
            preview = Generate(scratch, opt);
            previewHash = hash;
            previewHasWalls = wantWalls;
        }
    }
    if (frameRequested && view.size.x > 100.0f)
    {
        FrameView(t);
        frameRequested = false;
    }

    // ---- reference image, under everything
    if (t.referenceOpacity > 0.0f && ReferenceTexture(t))
    {
        V2 c[4];
        ReferenceCorners(t, c);
        ImU32 tint = IM_COL32(255, 255, 255, (int)(Clamp(t.referenceOpacity, 0.0f, 1.0f) * 255.0f));
        dl->AddImageQuad(referenceTex, ToScreen(c[0]), ToScreen(c[1]), ToScreen(c[2]), ToScreen(c[3]),
                         ImVec2(0, 0), ImVec2(1, 0), ImVec2(1, 1), ImVec2(0, 1), tint);
        if (mode == Mode::image)
            dl->AddQuad(ToScreen(c[0]), ToScreen(c[1]), ToScreen(c[2]), ToScreen(c[3]), IM_COL32(255, 255, 255, 160), 1.5f);
    }

    // ---- grid: 1 m (or coarser when zoomed out) with a brighter line every 5
    {
        float step = 1.0f;
        while (step * view.scale < 12.0f) step *= 5.0f;
        V2 a = ToWorld(view.pos), b = ToWorld(ImVec2(view.pos.x + view.size.x, view.pos.y + view.size.y));
        for (float x = floorf(a.x / step) * step; x <= b.x; x += step)
        {
            bool major = fabsf(fmodf(roundf(x / step), 5.0f)) < 0.5f;
            dl->AddLine(ToScreen({ x, a.y }), ToScreen({ x, b.y }), major ? IM_COL32(60, 64, 72, 255) : IM_COL32(42, 45, 50, 255));
        }
        for (float y = floorf(b.y / step) * step; y <= a.y; y += step)
        {
            bool major = fabsf(fmodf(roundf(y / step), 5.0f)) < 0.5f;
            dl->AddLine(ToScreen({ a.x, y }), ToScreen({ b.x, y }), major ? IM_COL32(60, 64, 72, 255) : IM_COL32(42, 45, 50, 255));
        }
        dl->AddText(ImVec2(view.pos.x + 6, view.pos.y + view.size.y - 20), IM_COL32(150, 150, 150, 255), std::format("grid {:g} m", step).c_str());
    }

    // ---- generated layout
    const Build* b = preview.get();
    // jumps saved in metres along the whole centerline move onto their segment
    if (b && b->ok && b->pointArc.size() == std::min(t.pointCount, (uint)TRACK_MAX_POINTS))
        for (uint j = 0; j < t.jumpCount; j++)
            if (t.jumpDistance[j] >= 0.0f)
            {
                ArcToSegment(*b, t.jumpDistance[j], t.jumpSegment[j], t.jumpAlong[j]);
                t.jumpDistance[j] = -1.0f;
            }
    TrackLayoutMarks marks;
    marks.removedWalls = mode == Mode::walls;
    marks.gateNumbers = true;
    marks.wall = hoverWall;
    marks.jumps[0] = selectedJump;
    marks.jumps[1] = hoverJump;
    TrackDrawLayout(dl, view, t, b, marks);
    if (b && b->ok)
        for (const Issue& is : b->issues)
        {
            ImVec2 sp = ToScreen(is.pos);
            dl->AddCircle(sp, 10.0f, IM_COL32(255, 40, 40, 255), 16, 2.0f);
            if (hovered && fabsf(io.MousePos.x - sp.x) < 10 && fabsf(io.MousePos.y - sp.y) < 10)
                ImGui::SetTooltip("%s", is.text.c_str());
        }

    // ---- clicked polygon (the closing segment only once the loop is closed)
    for (uint i = 0; i + 1 < count; i++)
        dl->AddLine(ToScreen({ t.pointX[i], t.pointZ[i] }), ToScreen({ t.pointX[i + 1], t.pointZ[i + 1] }), IM_COL32(50, 200, 255, 200), 1.5f);
    if (t.closed && count >= 3)
        dl->AddLine(ToScreen({ t.pointX[count - 1], t.pointZ[count - 1] }), ToScreen({ t.pointX[0], t.pointZ[0] }), IM_COL32(50, 200, 255, 200), 1.5f);
    if (showMousePoint && count > 0)
        dl->AddLine(ToScreen({ t.pointX[count - 1], t.pointZ[count - 1] }), ToScreen(drawPoint), IM_COL32(50, 200, 255, 120), 1.5f);

    // ---- hover
    hoverPoint = -1;
    hoverSegment = -1;
    hoverJump = -1;
    hoverWall = -1;
    if (hovered && !panning)
    {
        if (mode == Mode::walls && b)
            hoverWall = TrackGen::NearestWall(b->walls, mouse, 8.0f / view.scale);
        float bestD = 81.0f;
        for (uint i = 0; i < count; i++)
        {
            ImVec2 sp = ToScreen({ t.pointX[i], t.pointZ[i] });
            float dx = sp.x - io.MousePos.x, dy = sp.y - io.MousePos.y;
            if (dx * dx + dy * dy < bestD) { bestD = dx * dx + dy * dy; hoverPoint = (int)i; }
        }
        if (mode == Mode::edit && hoverPoint < 0 && count >= 2)
        {
            float bestS = 8.0f;
            uint segsP = t.closed && count >= 3 ? count : count - 1;
            for (uint i = 0; i < segsP; i++)
            {
                V2 a = { t.pointX[i], t.pointZ[i] }, c = { t.pointX[(i + 1) % count], t.pointZ[(i + 1) % count] };
                V2 d = c - a;
                float L2 = Dot(d, d);
                if (L2 < 1e-12f) continue;
                float u = Clamp(Dot(mouse - a, d) / L2, 0.05f, 0.95f);
                V2 q = a + d * u;
                float px = Length(q - mouse) * view.scale;
                if (px < bestS) { bestS = px; hoverSegment = (int)i; hoverSegmentPoint = q; }
            }
        }
        if (mode == Mode::jumps && b)
            for (const JumpPreview& jp : b->jumps)
            {
                // inside the footprint (convex quad), or near its centre
                bool in = true;
                for (int k = 0; k < 4; k++)
                    if (Cross(jp.corners[(k + 1) % 4] - jp.corners[k], mouse - jp.corners[k]) < 0.0f) { in = false; break; }
                if (in || Length(jp.centre - mouse) * view.scale < 10.0f)
                    hoverJump = (int)jp.index;
            }
    }

    // ---- points
    for (uint i = 0; i < count; i++)
    {
        ImVec2 sp = ToScreen({ t.pointX[i], t.pointZ[i] });
        bool hot = (int)i == hoverPoint || (int)i == dragPoint || (i == 0 && nearFirst);
        dl->AddCircleFilled(sp, hot ? 6.0f : 4.5f, i == 0 ? IM_COL32(90, 255, 120, 255) : IM_COL32(50, 200, 255, 255));
        if (fabsf(t.pointWidth[i] - 1.0f) > 1e-3f)
            dl->AddText(ImVec2(sp.x + 7, sp.y - 7), IM_COL32(180, 220, 255, 255), std::format("{:.2f}x", t.pointWidth[i]).c_str());
    }
    if (hoverSegment >= 0)
        dl->AddCircle(ToScreen(hoverSegmentPoint), 5.0f, IM_COL32(50, 200, 255, 200), 12, 1.5f);
    if (showMousePoint)
        dl->AddCircle(ToScreen(drawPoint), 5.0f, IM_COL32(50, 200, 255, 255), 12, 1.5f);

    // ---- ruler: dashed segment with its length in the middle (visible in every mode once drawn)
    if (rulerValid)
    {
        ImU32 col = IM_COL32(255, 235, 60, 255);
        ImVec2 sa = ToScreen(rulerA), sb = ToScreen(rulerB);
        float dx = sb.x - sa.x, dy = sb.y - sa.y;
        float lenPx = sqrtf(dx * dx + dy * dy);
        const float dash = 8.0f, gap = 5.0f;
        if (lenPx > 1e-3f)
        {
            float ux = dx / lenPx, uy = dy / lenPx;
            for (float s = 0.0f; s < lenPx; s += dash + gap)
            {
                float e = std::min(s + dash, lenPx);
                dl->AddLine(ImVec2(sa.x + ux * s, sa.y + uy * s), ImVec2(sa.x + ux * e, sa.y + uy * e), col, 2.0f);
            }
        }
        dl->AddCircleFilled(sa, 3.5f, col);
        dl->AddCircleFilled(sb, 3.5f, col);
        std::string label = std::format("{:.2f} m", Length(rulerB - rulerA));
        ImVec2 ts = ImGui::CalcTextSize(label.c_str());
        ImVec2 mid = ImVec2(0.5f * (sa.x + sb.x) - 0.5f * ts.x, 0.5f * (sa.y + sb.y) - 0.5f * ts.y);
        dl->AddRectFilled(ImVec2(mid.x - 3, mid.y - 1), ImVec2(mid.x + ts.x + 3, mid.y + ts.y + 1), IM_COL32(20, 20, 24, 210), 3.0f);
        dl->AddText(mid, col, label.c_str());
    }

    // ---- view: wheel zooms around the mouse, MMB / RMB drag pans
    if (hovered && io.MouseWheel != 0.0f && !(io.KeyShift && hoverPoint >= 0) && !(mode == Mode::image && (io.KeyShift || io.KeyCtrl)))
    {
        V2 before = mouse;
        view.scale = Clamp(view.scale * powf(1.15f, io.MouseWheel), 2.0f, 2000.0f);
        V2 after = ToWorld(io.MousePos);
        view.centre = view.centre + (before - after);
    }
    bool rmbDragged = ImGui::IsMouseDragging(ImGuiMouseButton_Right, 4.0f);
    if (hovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) || (rmbDragged && !panning && ImGui::IsMouseDown(ImGuiMouseButton_Right))))
        panning = true;
    if (panning)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Middle) || ImGui::IsMouseDown(ImGuiMouseButton_Right))
            view.centre = view.centre + V2{ -io.MouseDelta.x / view.scale, io.MouseDelta.y / view.scale };
        else
            panning = false;
    }
    bool rmbClick = hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && !rmbDragged && !panning;

    // ---- editing
    auto finishDrawing = [&](bool close)
    {
        if (close && count >= 3)
        {
            PushUndo(t);
            t.closed = true;
        }
        mode = Mode::edit;
    };
    switch (mode)
    {
    case Mode::draw:
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (nearFirst)
                finishDrawing(true);
            else if (count < TRACK_MAX_POINTS)
            {
                PushUndo(t);
                TrackInsertPoint(t, count, drawPoint, count > 0 ? t.pointWidth[count - 1] : 1.0f);
                t.closed = false;
            }
        }
        if (rmbClick || (focused && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))))
            finishDrawing(true);
        if (focused && ImGui::IsKeyPressed(ImGuiKey_Backspace) && count > 0)
        {
            PushUndo(t);
            TrackDeletePoint(t, count - 1);
        }
        if (escapeRequested)
            finishDrawing(false);
        break;

    case Mode::edit:
        if (escapeRequested)
            pickFirstPoint = false;
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (hoverPoint >= 0 && pickFirstPoint)
            {
                PushUndo(t);
                TrackMakeFirstPoint(t, (uint)hoverPoint);
                pickFirstPoint = false;
                hoverPoint = -1;
            }
            else if (hoverPoint >= 0)
            {
                PushUndo(t);
                dragPoint = hoverPoint;
            }
            else if (hoverSegment >= 0 && count < TRACK_MAX_POINTS)
            {
                PushUndo(t);
                uint at = (uint)hoverSegment + 1;
                float w = 0.5f * (t.pointWidth[hoverSegment] + t.pointWidth[(hoverSegment + 1) % count]);
                TrackInsertPoint(t, at, hoverSegmentPoint, w);
                dragPoint = (int)at;
            }
        }
        if (dragPoint >= 0)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && dragPoint < (int)t.pointCount)
            {
                V2 p = mouse;
                if (io.KeyCtrl)   // snap to 10 cm
                    p = { roundf(p.x * 10.0f) / 10.0f, roundf(p.y * 10.0f) / 10.0f };
                p = TrackGen::InsideCarpet(t, p, t.pointWidth[dragPoint]);
                t.pointX[dragPoint] = p.x;
                t.pointZ[dragPoint] = p.y;
            }
            else
                dragPoint = -1;
        }
        if (hoverPoint >= 0 && dragPoint < 0)
        {
            if (rmbClick || (focused && ImGui::IsKeyPressed(ImGuiKey_Delete)))
            {
                PushUndo(t);
                TrackDeletePoint(t, (uint)hoverPoint);
                hoverPoint = -1;
            }
            else if (hovered && io.KeyShift && io.MouseWheel != 0.0f)
                t.pointWidth[hoverPoint] = Clamp(t.pointWidth[hoverPoint] + 0.05f * io.MouseWheel, 0.3f, 3.0f);
        }
        break;

    case Mode::jumps:
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && b && b->ok)
        {
            if (hoverJump >= 0)
            {
                // selecting must not move it: the jump keeps its grab offset and only moves once the
                // mouse is really dragged (undo is pushed then, not for a plain selection click)
                selectedJump = hoverJump;
                dragJump = hoverJump;
                dragJumpOffset = JumpArc(*b, t, (uint)hoverJump) - NearestArc(*b, mouse);
                dragJumpMoved = false;
            }
            else if (t.jumpCount < TRACK_MAX_JUMPS)
            {
                PushUndo(t);
                uint j = t.jumpCount++;
                t.ResetJump(j);
                ArcToSegment(*b, NearestArc(*b, mouse), t.jumpSegment[j], t.jumpAlong[j]);
                selectedJump = (int)j;
                dragJump = (int)j;
                dragJumpOffset = 0.0f;
                dragJumpMoved = true;   // undo already pushed for the add
            }
        }
        if (dragJump >= 0)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && dragJump < (int)t.jumpCount && b && b->ok)
            {
                if (dragJumpMoved || ImGui::IsMouseDragging(ImGuiMouseButton_Left))
                {
                    if (!dragJumpMoved)
                    {
                        PushUndo(t);
                        dragJumpMoved = true;
                    }
                    float d = NearestArc(*b, mouse) + dragJumpOffset;
                    if (!b->cyclic)
                        d = Clamp(d, 0.0f, b->total);
                    ArcToSegment(*b, d, t.jumpSegment[dragJump], t.jumpAlong[dragJump]);
                    t.jumpDistance[dragJump] = -1.0f;
                }
            }
            else
                dragJump = -1;
        }
        if (rmbClick && hoverJump >= 0)
        {
            PushUndo(t);
            TrackDeleteJump(t, (uint)hoverJump);
            selectedJump = -1;
            hoverJump = -1;
        }
        break;

    case Mode::walls:
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && hoverWall >= 0)
        {
            PushUndo(t);
            if (b->wallRemoved[hoverWall])
                TrackRestoreWall(t, b->walls, (uint)hoverWall);
            else if (t.removedWallCount < TRACK_MAX_REMOVED_WALLS)
            {
                V2 q;
                TrackGen::PolylineDistance(b->walls[hoverWall], mouse, &q);
                t.removedWallX[t.removedWallCount] = q.x;
                t.removedWallZ[t.removedWallCount] = q.y;
                t.removedWallCount++;
            }
        }
        break;

    case Mode::image:
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            dragImage = true;
            dragImageOffset = V2{ t.referenceX, t.referenceZ } - mouse;
        }
        if (dragImage)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                t.referenceX = mouse.x + dragImageOffset.x;
                t.referenceZ = mouse.y + dragImageOffset.y;
            }
            else
                dragImage = false;
        }
        if (hovered && io.MouseWheel != 0.0f)
        {
            if (io.KeyShift)
            {
                // scale around the mouse
                float f = powf(1.05f, io.MouseWheel);
                V2 c = V2{ t.referenceX, t.referenceZ };
                c = mouse + (c - mouse) * f;
                t.referenceX = c.x;
                t.referenceZ = c.y;
                t.referenceSize = Clamp(t.referenceSize * f, 0.1f, 10000.0f);
            }
            else if (io.KeyCtrl)
                t.referenceRotation += io.MouseWheel * (io.KeyAlt ? 0.25f : 2.0f);
        }
        break;

    case Mode::ruler:
    {
        // ends snap to a hovered track point; Ctrl snaps the direction to 15 degree steps
        V2 p = hoverPoint >= 0 ? V2{ t.pointX[hoverPoint], t.pointZ[hoverPoint] } : mouse;
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            rulerA = rulerB = p;
            rulerValid = true;
            rulerDragging = true;
        }
        if (rulerDragging)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            {
                if (io.KeyCtrl && hoverPoint < 0)
                {
                    V2 v = p - rulerA;
                    float L = Length(v);
                    if (L > 1e-6f)
                    {
                        float st = 15.0f * pi / 180.0f;
                        float a = roundf(atan2f(v.y, v.x) / st) * st;
                        p = rulerA + V2{ cosf(a), sinf(a) } * L;
                    }
                }
                rulerB = p;
            }
            else
            {
                rulerDragging = false;
                if (Length(rulerB - rulerA) * view.scale < 2.0f)
                    rulerValid = false;   // a plain click clears it
            }
        }
        if (rmbClick)
            rulerValid = false;
        break;
    }
    }
    escapeRequested = false;

    if (focused && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
        PopUndo(t);

    world.GetSystem<Systems::TrackBuilder>().interacting |= dragPoint >= 0 || dragJump >= 0 || mode == Mode::draw;
    world.GetSystem<Systems::TrackBuilder>().previewRequested = true;

    dl->PopClipRect();
}

// =================================================================================================
//  3D gizmo: the selected track's points in the viewport (called by Editor.h's Guizmo window)
//  LMB drag a point to move it on the track's ground plane, drag a segment to insert one,
//  RMB or Del on a point deletes it. Shares the 2D editor's undo.
// =================================================================================================
struct TrackGizmo3D
{
    int hoverPoint = -1;
    int dragPoint = -1;
    int hoverSegment = -1;
    TrackGen::V2 hoverSegmentPoint;
    World::Entity dragTrack = entityInvalid;

    void Update(World::Entity ent, bool imguizmoOver)
    {
        using namespace TrackGen;
        Components::Track& t = ent.Get<Components::Track>();
        ImGuiIO& io = ImGui::GetIO();
        ImDrawList* dl = ImGui::GetBackgroundDrawList();

        float4x4 W = ComputeWorldMatrix(ent);
        float4x4 invW = inverse(W);
        float4x4 viewProj = mainViewCamera.viewProj;
        ImVec2 disp = io.DisplaySize;
        auto toWorld = [&](V2 p, float h) { float4 w = mul(float4(p.x, h, p.y, 1.0f), W); return float3(w.xyz); };
        auto W2S = [&](float3 p, ImVec2& out) -> bool
        {
            float4 cp = mul(float4(p, 1.0f), viewProj);
            float w = (float)cp.w;
            if (w <= 1e-4f) return false;
            out = ImVec2(((float)cp.x / w * 0.5f + 0.5f) * disp.x, (1.0f - ((float)cp.y / w * 0.5f + 0.5f)) * disp.y);
            return true;
        };
        auto line = [&](V2 a, V2 b, float h, ImU32 col, float thick)
        {
            ImVec2 sa, sb;
            if (W2S(toWorld(a, h), sa) && W2S(toWorld(b, h), sb))
                dl->AddLine(sa, sb, col, thick);
        };

        // the last built layout: road edges
        float h = 0.01f;
        if (auto* rec = world.GetSystem<Systems::TrackBuilder>().Find(ent); rec && rec->build && rec->build->ok && rec->build->pts.size() >= 2)
        {
            const Build& b = *rec->build;
            uint n = (uint)b.pts.size();
            uint segs = b.cyclic ? n : n - 1;
            for (int side : { 1, -1 })
                for (uint i = 0; i < segs; i++)
                {
                    uint j = (i + 1) % n;
                    line(b.pts[i] + b.nors[i] * (side * b.hws[i]), b.pts[j] + b.nors[j] * (side * b.hws[j]), h, IM_COL32(255, 140, 15, 160), 1.5f);
                }
        }

        // clicked polygon and points
        uint count = std::min(t.pointCount, (uint)TRACK_MAX_POINTS);
        auto P = [&](uint i) { return V2{ t.pointX[i], t.pointZ[i] }; };
        for (uint i = 0; i + 1 < count; i++)
            line(P(i), P(i + 1), h, IM_COL32(50, 200, 255, 220), 2.0f);
        if (t.closed && count >= 3)
            line(P(count - 1), P(0), h, IM_COL32(50, 200, 255, 220), 2.0f);

        // the mouse on the track's ground plane
        bool overUI = ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow) || ImGui::IsAnyItemActive();
        bool hit = false;
        V2 mouseLocal;
        {
            float nx = io.MousePos.x / disp.x * 2.0f - 1.0f;
            float ny = 1.0f - io.MousePos.y / disp.y * 2.0f;
            float4 q = mul(float4(nx, ny, 0.5f, 1.0f), inverse(viewProj));
            float3 far3 = float3(q.xyz) / (float)q.w;
            float3 cam = mainViewCamera.view_inv[3].xyz;
            float3 dir = normalize(far3 - cam);
            float3 n = normalize(W[1].xyz);
            float denom = (float)dot(dir, n);
            if (fabsf(denom) > 1e-6f)
            {
                float d = (float)dot(W[3].xyz - cam, n) / denom;
                if (d > 0.0f)
                {
                    float3 world = cam + dir * d;
                    float4 local = mul(float4(world, 1.0f), invW);
                    mouseLocal = { (float)local.x, (float)local.z };
                    hit = true;
                }
            }
        }

        hoverPoint = -1;
        hoverSegment = -1;
        if (!overUI && !imguizmoOver && dragPoint < 0)
        {
            float best = 100.0f;    // 10 px
            for (uint i = 0; i < count; i++)
            {
                ImVec2 s;
                if (!W2S(toWorld(P(i), h), s)) continue;
                float dx = s.x - io.MousePos.x, dy = s.y - io.MousePos.y;
                if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; hoverPoint = (int)i; }
            }
            if (hoverPoint < 0 && hit && count >= 2)
            {
                float bestS = 8.0f;
                uint segsP = t.closed && count >= 3 ? count : count - 1;
                for (uint i = 0; i < segsP; i++)
                {
                    ImVec2 sa, sb;
                    if (!W2S(toWorld(P(i), h), sa) || !W2S(toWorld(P((i + 1) % count), h), sb)) continue;
                    float ex = sb.x - sa.x, ey = sb.y - sa.y;
                    float L2 = ex * ex + ey * ey;
                    if (L2 < 1.0f) continue;
                    float u = Clamp(((io.MousePos.x - sa.x) * ex + (io.MousePos.y - sa.y) * ey) / L2, 0.05f, 0.95f);
                    float px = sa.x + ex * u - io.MousePos.x, py = sa.y + ey * u - io.MousePos.y;
                    float dpx = sqrtf(px * px + py * py);
                    if (dpx < bestS) { bestS = dpx; hoverSegment = (int)i; hoverSegmentPoint = mouseLocal; }
                }
            }
        }

        for (uint i = 0; i < count; i++)
        {
            ImVec2 s;
            if (!W2S(toWorld(P(i), h), s)) continue;
            bool hot = (int)i == hoverPoint || (int)i == dragPoint;
            dl->AddCircleFilled(s, hot ? 7.0f : 5.0f, i == 0 ? IM_COL32(90, 255, 120, 255) : IM_COL32(50, 200, 255, 255));
            dl->AddCircle(s, hot ? 7.0f : 5.0f, IM_COL32(0, 0, 0, 200), 12, 1.0f);
        }
        if (hoverSegment >= 0)
        {
            ImVec2 s;
            if (W2S(toWorld(hoverSegmentPoint, h), s))
                dl->AddCircle(s, 6.0f, IM_COL32(50, 200, 255, 220), 12, 2.0f);
        }

        // editing
        if (!overUI && !imguizmoOver && dragPoint < 0)
        {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                if (hoverPoint >= 0)
                {
                    trackEditorWindow.canvas.PushUndo(t);
                    dragPoint = hoverPoint;
                    dragTrack = ent;
                }
                else if (hoverSegment >= 0 && count < TRACK_MAX_POINTS)
                {
                    trackEditorWindow.canvas.PushUndo(t);
                    uint at = (uint)hoverSegment + 1;
                    TrackInsertPoint(t, at, hoverSegmentPoint, 0.5f * (t.pointWidth[hoverSegment] + t.pointWidth[(hoverSegment + 1) % count]));
                    dragPoint = (int)at;
                    dragTrack = ent;
                }
            }
            else if (hoverPoint >= 0 && (ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsKeyPressed(ImGuiKey_Delete)))
            {
                trackEditorWindow.canvas.PushUndo(t);
                TrackDeletePoint(t, (uint)hoverPoint);
                hoverPoint = -1;
            }
        }
        if (dragPoint >= 0)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && dragTrack == ent && dragPoint < (int)t.pointCount)
            {
                if (hit)
                {
                    V2 p = mouseLocal;
                    if (io.KeyCtrl)   // snap to 10 cm
                        p = { roundf(p.x * 10.0f) / 10.0f, roundf(p.y * 10.0f) / 10.0f };
                    p = TrackGen::InsideCarpet(t, p, t.pointWidth[dragPoint]);
                    t.pointX[dragPoint] = p.x;
                    t.pointZ[dragPoint] = p.y;
                }
            }
            else
            {
                dragPoint = -1;
                dragTrack = entityInvalid;
            }
        }

        // keep the click (and the drag) away from the editor camera, which rotates on LMB
        if (hoverPoint >= 0 || hoverSegment >= 0 || dragPoint >= 0)
            ImGui::SetNextFrameWantCaptureMouse(true);
        world.GetSystem<Systems::TrackBuilder>().interacting3D = dragPoint >= 0;
    }
};
TrackGizmo3D trackGizmo3D;

// =================================================================================================
//  Gym: new entity, property window
// =================================================================================================
static Components::Handle<Components::Shader> MakeDefaultMeshShader()
{
    World::Entity shaderEnt;
    shaderEnt.Make(Components::Shader::mask);
    auto& sh = shaderEnt.Get<Components::Shader>();
    sh.id = assetLibrary.Add("src\\Shaders\\mesh.hlsl|DefaultG", "src\\Shaders\\mesh.hlsl|DefaultG");
    strcpy_s(sh.path, ECS_SHADER_PATH, "src\\Shaders\\mesh.hlsl|DefaultG");
    return Components::Handle<Components::Shader>{ shaderEnt };
}

static World::Entity MakeGym()
{
    World::Entity ent;
    ent.Make(Components::Gym::mask | Components::Transform::mask, "Gym");
    auto& tr = ent.Get<Components::Transform>();
    tr.position = float3(0.0f, 0.0f, 0.0f);
    tr.rotation = quaternion::identity();
    tr.scale = float3(1.0f, 1.0f, 1.0f);
    tr.version = 0;

    Components::Handle<Components::Shader> shader = MakeDefaultMeshShader();
    // the add-on's colours (linear), in TrackGen::GymMaterial order
    struct Def { const char* name; float3 color; float roughness; };
    const Def defs[TrackGen::gymMatCount] =
    {
        { "Gym Floor", float3(0.10f, 0.42f, 0.32f), 0.5f },
        { "Gym Wall", float3(0.86f, 0.86f, 0.84f), 0.9f },
        { "Gym Ceiling", float3(0.78f, 0.78f, 0.76f), 0.9f },
        { "Gym Beam", float3(0.55f, 0.55f, 0.55f), 0.7f },
        { "Gym Frame", float3(0.06f, 0.06f, 0.06f), 0.5f },
        { "Gym Glass", float3(0.55f, 0.75f, 0.70f), 0.05f },
        { "Gym Line White", float3(0.95f, 0.95f, 0.95f), 0.5f },
        { "Gym Line Blue", float3(0.15f, 0.45f, 0.95f), 0.5f },
        { "Gym Line Red", float3(0.85f, 0.10f, 0.10f), 0.5f },
        { "Gym Line Black", float3(0.03f, 0.03f, 0.03f), 0.5f },
        { "Gym Wood", float3(0.62f, 0.45f, 0.28f), 0.6f },
        { "Gym Board", float3(0.95f, 0.95f, 0.95f), 0.3f },
        { "Gym Metal", float3(0.25f, 0.25f, 0.27f), 0.4f },
        { "Gym Ring", float3(0.95f, 0.35f, 0.05f), 0.5f },
        { "Gym Door", float3(0.50f, 0.52f, 0.55f), 0.5f },
        { "Gym Net", float3(0.92f, 0.92f, 0.90f), 0.9f },
        { "Gym Light", float3(1.0f, 1.0f, 0.95f), 0.5f },
    };
    Components::Handle<Components::Material> mats[TrackGen::gymMatCount];
    for (uint i = 0; i < TrackGen::gymMatCount; i++)
        mats[i] = MakeTrackMaterial(defs[i].name, shader, defs[i].color, defs[i].roughness, 0.0f);
    {
        // glass and net: see-through, and out of the ray tracing scene so the sun reaches the floor
        auto& glass = mats[TrackGen::gymGlass].Get();
        glass.geometryOpacity = 0.3f;
        glass.geometryThinWalled = true;
        glass.transmissionWeight = 1.0f;
        glass.noRayTracing = true;
        auto& net = mats[TrackGen::gymNet].Get();
        net.geometryOpacity = 0.35f;
        net.doubleSided = true;
        net.noRayTracing = true;
        auto& metal = mats[TrackGen::gymMetal].Get();
        metal.baseMetalness = 1.0f;
        auto& light = mats[TrackGen::gymLight].Get();
        light.emissionLuminance = 50000.0f;
        light.emissionColor = float3(1.0f, 0.97f, 0.90f);
    }

    auto& g = ent.Get<Components::Gym>();
    g = Components::Gym{};
    Components::Handle<Components::Material>* slots = GymMaterials(g);
    for (uint i = 0; i < TrackGen::gymMatCount; i++)
        slots[i] = mats[i];
    return ent;
}

// Sizes the gym to the track's bounds plus a margin, and centres it on the track (same rotation).
static bool FitGymAroundTrack(World::Entity gymEnt, World::Entity trackEnt, float margin)
{
    TrackGen::V2 mn, mx;
    if (!world.GetSystem<Systems::TrackBuilder>().TrackBounds(trackEnt, mn, mx))
        return false;
    auto& g = gymEnt.Get<Components::Gym>();
    g.length = (mx.x - mn.x) + 2.0f * margin;
    g.width = (mx.y - mn.y) + 2.0f * margin;
    float4x4 trackWorld = ComputeWorldMatrix(trackEnt);
    float4 centre = mul(float4(0.5f * (mn.x + mx.x), 0.0f, 0.5f * (mn.y + mx.y), 1.0f), trackWorld);
    auto& tr = gymEnt.Get<Components::Transform>();
    tr.position = float3(centre.xyz);
    tr.rotation = trackEnt.Get<Components::Transform>().rotation;
    tr.version++;
    gymEnt.Get<Components::State>().flags |= Components::State::Flags::instanceDirty;
    return true;
}

