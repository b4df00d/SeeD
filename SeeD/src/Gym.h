#pragma once

// Sports hall generator, to put around a track. Components::Gym holds every setting; RCBuggy::TrackBuilder
// (Track.h) regenerates the hall whenever one changes, as transient children of the gym entity.
//
// A style (school, timber, arena, club) picks the structure of the roof, walls and lamps, and the materials.
// Every size comes from the component, and any equipment can be switched on in any style.
//
// Parts are built in 2D plus height like the track: (x, y) = hall length, hall width, z = height above
// the gym's floor. Wall equipment is written once, standing out of a wall along +x and centred on y = 0,
// then placed on any wall (OnWall).

namespace Components
{
    // One field per line: the metadata generator parses this. Local frame: origin = floor centre,
    // X = hall length, Z = hall width, Y up.
    struct Gym : ComponentBase<Gym>
    {
        uint style = 0;                             // roof, walls, lamps and materials. Picking one also sets its usual windows and equipment @enum(School, Timber, Arena, Club) @group(Hall)
        float length = 28.0f; // along the gym's local X @drag(0.05, 4, 200) @format(%.2f m)
        float width = 16.0f; // along the gym's local Z @drag(0.05, 4, 200) @format(%.2f m)
        float height = 7.0f; // of the walls. The timber hall's roof is an arch from 1 m below that up to 10% of the width above, the club's a low gable @drag(0.05, 2.5, 50) @format(%.2f m)
        float wallThickness = 0.25f; // @drag(0.01, 0.02, 2) @format(%.2f m)
        uint windowSide = 0;                        // @enum(+Z wall, -Z wall, Both, None)
        float windowBottom = 4.6f; // @drag(0.05, 0.2, 50) @format(%.2f m)
        float windowTop = 6.0f; // @drag(0.05, 0.5, 50) @format(%.2f m)
        float paneWidth = 2.0f; // @drag(0.05, 0.5, 20) @format(%.2f m)
        bool lines = true;                             // handball / basketball / volleyball / badminton court lines @group(Equipment)
        float lineWidth = 0.05f; // @drag(0.001, 0.01, 0.5) @format(%.3f m)
        bool hoops = true;                             // basketball hoops on the end walls
        bool sideHoops = true;                         // and on the long walls
        bool benches = true;                           // where the other equipment leaves room
        uint benchesPerWall = 4; // @range(0, 20)
        bool doors = true; // @group(Hall)
        bool handballGoals = true; // @group(Equipment)
        bool wallPads = true;                          // protective pads behind the goals
        bool wallBars = true;                          // climbing bars along the equipment wall: +Z in the club, -Z in the others
        bool radiators = true;                         // along the other one
        bool storage = true;                           // mats, vaulting box and ball cart along the equipment wall
        bool ropes = false;                            // climbing ropes, above the storage
        bool scoreboard = true;                        // on the +X wall
        bool climbingWall = false;                     // on both end walls, the -X one between two storage doors, and a small one along the equipment wall
        bool crashMats = false;                        // thick mats stood against the equipment wall
        bool curtains = false;                         // drawn back against the equipment wall
        uint standRows = 0;                            // rows of seats along the -Z wall, 0.75 m deep each @range(0, 8)
        bool ceiling = true;                           // ceiling, beams and light fixtures @group(Ceiling and lights)
        float beamSpacing = 4.0f; // @drag(0.05, 1, 50) @format(%.2f m)
        bool sun = false;                               // a directional light through the windows: the FIRST directional light also drives the sky
        float sunStrength = 5.0f; // @drag(0.05, 0, 1000) @format(%.2f)
        float sunElevation = 35.0f;                     // degrees @drag(0.25, 1, 89) @format(%.1f deg)
        float sunAzimuth = 30.0f;                       // degrees, along the window wall (0 = straight in) @drag(0.25, -80, 80) @format(%.1f deg)
        bool colliders = true; // @group(Hall)
        uint gymId = 0; // @hidden
        uint materialStyle = ~0u; // the style the materials below were made for @hidden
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
        Handle<Material> upperWallMaterial;
        Handle<Material> zoneMaterial;
        Handle<Material> padMaterial;
        Handle<Material> rubberMaterial;
        Handle<Material> leatherMaterial;
        Handle<Material> boardGlassMaterial;
        Handle<Material> exitMaterial;
        Handle<Material> ledMaterial;
        Handle<Material> rockMaterial;
        Handle<Material> curtainMaterial;
    };
}

// =================================================================================================
//  Generator (pure CPU, no ECS): Components::Gym -> TrackGen::Build
// =================================================================================================
namespace TrackGen
{
    enum GymStyle : uint { gymSchool = 0, gymTimber, gymArena, gymClub, gymStyleCount };

    // The gym's material handles, in order, then gymCollision: never drawn, it is what the cars hit.
    enum GymMaterial : uint { gymFloor = 0, gymWall, gymCeiling, gymBeam, gymFrame, gymGlass, gymLineWhite, gymLineBlue, gymLineRed,
                              gymLineBlack, gymWood, gymBoard, gymMetal, gymRing, gymDoor, gymNet, gymLight, gymUpperWall, gymZone,
                              gymPad, gymRubber, gymLeather, gymBoardGlass, gymExit, gymLed, gymRock, gymCurtain, gymCollision, gymMatCount };
    static const char* gymMaterialNames[gymMatCount] = { "Floor", "Wall", "Ceiling", "Beam", "Frame", "Glass", "LineWhite", "LineBlue",
                                                         "LineRed", "LineBlack", "Wood", "Board", "Metal", "Ring", "Door", "Net", "Light",
                                                         "UpperWall", "Zone", "Pad", "Rubber", "Leather", "BoardGlass", "Exit", "Led", "Rock", "Curtain", "Collision" };

    static const float gymFloorHeight = -0.02f;     // under the track's carpet

    // Placement of a part on the floor plane: rotate by a (radians, counter-clockwise from above), then move to o.
    struct Xf
    {
        V2 o;
        float a = 0.0f;
        V2 P(V2 p) const { return o + Rot(p, a); }
        V2 D(V2 d) const { return Rot(d, a); }
    };

    // Builds parts in the frame xf: what is drawn goes to ms, what is hit to solid.
    struct GymKit
    {
        MeshSet& ms;
        MeshSet& solid;
        Xf xf;

        uint Add(MeshSet& m, V3 p) const { return m.Add(Ground(xf.P({ p.x, p.y }), p.z + gymFloorHeight)); }
        V3 Dir(V3 d) const { return Ground(xf.D({ d.x, d.y }), d.z); }

        // UVs in metres, projected along the face's axis, u running along the grain axis when the face has it.
        static V2 FaceUV(V3 p, int axis, int grain)
        {
            const float c[3] = { p.x, p.y, p.z };
            int u = axis == 0 ? 1 : 0, v = axis == 2 ? 1 : 2;
            if (v == grain) std::swap(u, v);
            return { c[u], c[v] };
        }

        // Eight corners: the bottom face counter-clockwise, then the top one.
        void Hexa(MeshSet& m, const V3 (&v)[8], uint mat, int grain = 0) const
        {
            static const int quads[6][4] = { { 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 } };
            static const int axes[6] = { 2, 2, 1, 0, 1, 0 };
            uint idx[8];
            V3 centre;
            for (int i = 0; i < 8; i++)
            {
                idx[i] = Add(m, v[i]);
                centre = centre + v[i] * 0.125f;
            }
            for (int f = 0; f < 6; f++)
            {
                uint q[4];
                V2 uv[4];
                V3 middle;
                for (int k = 0; k < 4; k++)
                {
                    const V3& p = v[quads[f][k]];
                    q[k] = idx[quads[f][k]];
                    uv[k] = FaceUV(p, axes[f], grain);
                    middle = middle + p * 0.25f;
                }
                m.AddFace(q, uv, 4, mat, 0, Dir(middle - centre));
            }
        }
        void Hexa(const V3 (&v)[8], uint mat, int grain = 0) const { Hexa(ms, v, mat, grain); }

        static void Corners(V3 a, V3 b, V3 (&v)[8])
        {
            V3 lo = { std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z) }, hi = { std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z) };
            V3 c[8] = { lo, { hi.x, lo.y, lo.z }, { hi.x, hi.y, lo.z }, { lo.x, hi.y, lo.z }, { lo.x, lo.y, hi.z }, { hi.x, lo.y, hi.z }, hi, { lo.x, hi.y, hi.z } };
            std::copy(c, c + 8, v);
        }

        void Solid(V3 a, V3 b) const
        {
            V3 v[8];
            Corners(a, b, v);
            Hexa(solid, v, gymCollision);
        }

        // A box between two opposite corners. Its edges are chamfered by bevel and shaded round.
        void Box(V3 a, V3 b, uint mat, float bevel = 0.0f, int grain = 0) const
        {
            V3 v[8];
            Corners(a, b, v);
            if (bevel <= 0.0f)
                return Hexa(v, mat, grain);

            const float lo[3] = { v[0].x, v[0].y, v[0].z }, hi[3] = { v[6].x, v[6].y, v[6].z };
            bevel = std::min(bevel, 0.4f * std::min({ hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2] }));
            // corner c (bit per axis) has one vertex on each of its three faces
            V3 p[8][3];
            uint idx[8][3];
            for (int c = 0; c < 8; c++)
                for (int face = 0; face < 3; face++)
                {
                    float q[3];
                    for (int k = 0; k < 3; k++)
                        q[k] = (c >> k & 1) ? hi[k] - (k == face ? 0.0f : bevel) : lo[k] + (k == face ? 0.0f : bevel);
                    p[c][face] = { q[0], q[1], q[2] };
                    idx[c][face] = Add(ms, p[c][face]);
                }
            auto outward = [&](int c, int axes) { return Dir({ (axes & 1) ? (c & 1 ? 1.0f : -1.0f) : 0.0f, (axes & 2) ? (c & 2 ? 1.0f : -1.0f) : 0.0f, (axes & 4) ? (c & 4 ? 1.0f : -1.0f) : 0.0f }); };
            for (int k = 0; k < 3; k++)
            {
                int i = 1 << ((k + 1) % 3), j = 1 << ((k + 2) % 3);
                for (int s = 0; s < 2; s++)         // the two faces across axis k
                {
                    int c0 = s << k, cs[4] = { c0, c0 | i, c0 | i | j, c0 | j };
                    uint q[4];
                    V2 uv[4];
                    for (int n = 0; n < 4; n++) { q[n] = idx[cs[n]][k]; uv[n] = FaceUV(p[cs[n]][k], k, grain); }
                    ms.AddFace(q, uv, 4, mat, 1, outward(c0, 1 << k));
                }
                int fi = (k + 1) % 3, fj = (k + 2) % 3;
                for (int s = 0; s < 4; s++)         // the four edges along axis k
                {
                    int c0 = (s & 1 ? i : 0) | (s & 2 ? j : 0), c1 = c0 | 1 << k;
                    uint q[4] = { idx[c0][fi], idx[c1][fi], idx[c1][fj], idx[c0][fj] };
                    V2 uv[4] = { FaceUV(p[c0][fi], fi, grain), FaceUV(p[c1][fi], fi, grain), FaceUV(p[c1][fj], fi, grain), FaceUV(p[c0][fj], fi, grain) };
                    ms.AddFace(q, uv, 4, mat, 1, outward(c0, i | j));
                }
            }
            for (int c = 0; c < 8; c++)
            {
                V2 uv[3] = { FaceUV(p[c][0], 2, grain), FaceUV(p[c][1], 2, grain), FaceUV(p[c][2], 2, grain) };
                ms.AddFace(idx[c], uv, 3, mat, 1, outward(c, 7));
            }
        }

        // A convex (y, z) outline, from x0 to x1.
        void Plate(const std::vector<V2>& outline, float x0, float x1, uint mat) const
        {
            const uint n = (uint)outline.size();
            std::vector<uint> sides[2];
            V2 centre;
            for (V2 p : outline)
            {
                centre = centre + p * (1.0f / n);
                sides[0].push_back(Add(ms, { x0, p.x, p.y }));
                sides[1].push_back(Add(ms, { x1, p.x, p.y }));
            }
            ms.AddFace(sides[0].data(), outline.data(), n, mat, 0, Dir({ x0 - x1, 0, 0 }));
            ms.AddFace(sides[1].data(), outline.data(), n, mat, 0, Dir({ x1 - x0, 0, 0 }));
            for (uint i = 0; i < n; i++)
            {
                const uint j = (i + 1) % n;
                const V2 d = (outline[i] + outline[j]) * 0.5f - centre;
                ms.AddQuad(sides[0][i], sides[0][j], sides[1][j], sides[1][i], {}, {}, {}, {}, mat, 0, Dir({ 0, d.x, d.y }));
            }
        }

        // A round bar along a path, capped unless closed. u runs along it.
        void Tube(const std::vector<V3>& path, float r, uint mat, int sides = 8, bool closed = false) const
        {
            int n = (int)path.size();
            std::vector<uint> ring;
            std::vector<V3> radial;
            std::vector<float> along;
            V3 side;
            float length = 0.0f;
            for (int i = 0; i < n; i++)
            {
                V3 before = path[closed ? (i + n - 1) % n : std::max(i - 1, 0)], after = path[closed ? (i + 1) % n : std::min(i + 1, n - 1)];
                V3 t = Normalize(after - before);
                if (i == 0)
                    side = Cross(t, fabsf(t.z) < 0.9f ? V3{ 0, 0, 1 } : V3{ 1, 0, 0 });
                else
                    length += Length(path[i] - path[i - 1]);
                side = Normalize(side - t * Dot(side, t));      // carried along the path: no twist
                V3 other = Cross(t, side);
                along.push_back(length);
                for (int k = 0; k < sides; k++)
                {
                    float a = 2.0f * pi * k / sides;
                    V3 d = side * cosf(a) + other * sinf(a);
                    radial.push_back(d);
                    ring.push_back(Add(ms, path[i] + d * r));
                }
            }
            for (int i = 0; i < (closed ? n : n - 1); i++)
            {
                int j = (i + 1) % n;
                float u0 = along[i], u1 = j > i ? along[j] : length + Length(path[0] - path[n - 1]);
                for (int k = 0; k < sides; k++)
                {
                    int k1 = (k + 1) % sides;
                    float v0 = 2.0f * pi * r * k / sides, v1 = 2.0f * pi * r * (k + 1) / sides;
                    ms.AddQuad(ring[i * sides + k], ring[i * sides + k1], ring[j * sides + k1], ring[j * sides + k],
                               { u0, v0 }, { u0, v1 }, { u1, v1 }, { u1, v0 }, mat, 1, Dir(radial[i * sides + k] + radial[i * sides + k1]));
                }
            }
            if (closed)
                return;
            ms.AddFace(&ring[0], nullptr, sides, mat, 0, Dir(path[0] - path[1]));
            ms.AddFace(&ring[(n - 1) * sides], nullptr, sides, mat, 0, Dir(path[n - 1] - path[n - 2]));
        }

        // A net's strings through a grid of knots, rows x columns.
        void Net(const std::vector<std::vector<V3>>& knots) const
        {
            const float r = 0.003f;
            for (const std::vector<V3>& row : knots)
                Tube(row, r, gymNet, 3);
            for (size_t c = 0; c < knots[0].size(); c++)
            {
                std::vector<V3> column;
                for (const std::vector<V3>& row : knots)
                    column.push_back(row[c]);
                Tube(column, r, gymNet, 3);
            }
        }
    };

    // ---------------------------------------------------------------------------------------------
    //  Equipment. Everything stands out of its wall at x = 0 along +x, centred on y = 0.
    // ---------------------------------------------------------------------------------------------
    // The board stands d out of the wall, on arms, or hangs from the roof when that is too far.
    static const float hoopArmMax = 2.5f;
    static void Hoop(const GymKit& k, float d, uint board, float roof, bool halfMoon = false)
    {
        if (halfMoon)
        {
            std::vector<V2> outline = { { -0.42f, 2.88f }, { 0.42f, 2.88f } };
            for (int i = 0; i <= 20; i++)
                outline.push_back({ 0.62f * cosf(pi * i / 20), 3.3f + 0.65f * sinf(pi * i / 20) });
            k.Plate(outline, d, d + 0.02f, board);
        }
        else        // a framed rectangle, padded below
        {
            k.Box({ d, -0.9f, 2.9f }, { d + 0.02f, 0.9f, 3.95f }, board);
            for (float z : { 2.88f, 3.92f })
                k.Box({ d - 0.03f, -0.92f, z }, { d + 0.023f, 0.92f, z + 0.05f }, gymMetal);
            for (float y : { -0.92f, 0.87f })
                k.Box({ d - 0.03f, y, 2.93f }, { d + 0.023f, y + 0.05f, 3.92f }, gymMetal);
            k.Box({ d - 0.035f, -0.93f, 2.84f }, { d + 0.04f, 0.93f, 2.92f }, gymPad, 0.01f, 1);
        }
        // target
        uint mark = board == gymBoard ? gymRubber : gymBoard;
        for (float z : { 3.05f, 3.45f })
            k.Box({ d + 0.02f, -0.295f, z }, { d + 0.0225f, 0.295f, z + 0.05f }, mark);
        for (float y : { -0.295f, 0.245f })
            k.Box({ d + 0.02f, y, 3.1f }, { d + 0.0225f, y + 0.05f, 3.45f }, mark);
        const float arm = halfMoon ? 0.3f : 0.45f;
        for (float y : { -arm, arm })
        {
            if (d > hoopArmMax)
            {
                k.Tube({ { d - 0.05f, y, 2.9f }, { d - 0.05f, y, roof } }, 0.035f, gymMetal);
                k.Tube({ { d - 0.05f, y, 3.8f }, { d - 0.05f - 0.6f * (roof - 3.8f), y, roof } }, 0.03f, gymMetal);
                k.Tube({ { d - 0.05f, y, 3.9f }, { d - 0.05f, -y, roof } }, 0.015f, gymMetal);
                continue;
            }
            k.Box({ 0, y - 0.08f, 2.9f }, { 0.015f, y + 0.08f, 3.9f }, gymMetal);
            k.Tube({ { 0, y, 3.75f }, { d - 0.02f, y, 3.75f } }, 0.03f, gymMetal);
            k.Tube({ { 0, y, 3.05f }, { d - 0.02f, y, 3.05f } }, 0.03f, gymMetal);
            k.Tube({ { 0, y, 3.05f }, { d - 0.02f, y, 3.75f } }, 0.02f, gymMetal);
            k.Tube({ { 0.5f * d, y, 3.05f }, { 0.5f * d, -y, 3.75f } }, 0.015f, gymMetal);
        }
        // ring and net
        const float r = 0.225f, cx = d + 0.02f + 0.15f + r, z = 3.05f;
        std::vector<V3> ring;
        for (int i = 0; i < 32; i++)
            ring.push_back({ cx + r * cosf(2 * pi * i / 32), r * sinf(2 * pi * i / 32), z });
        k.Tube(ring, 0.01f, gymRing, 8, true);
        k.Box({ d + 0.02f, -0.09f, z - 0.06f }, { d + 0.035f, 0.09f, z + 0.06f }, gymRing);
        for (float y : { -0.07f, 0.07f })
            k.Tube({ { d + 0.02f, y, z - 0.05f }, { cx - 0.93f * r, 1.2f * y, z } }, 0.008f, gymRing);
        const int strings = 12, rows = 6;
        auto knot = [&](float i, int row)
        {
            float t = (float)row / rows, a = 2 * pi * i / strings, rr = r * (1.0f - 0.42f * powf(t, 0.7f));
            return V3{ cx + rr * cosf(a), rr * sinf(a), z - 0.42f * t };
        };
        for (int i = 0; i < strings; i++)
            for (float slant : { -0.5f, 0.5f })
            {
                std::vector<V3> path;
                for (int row = 0; row <= rows; row++)
                    path.push_back(knot(i + slant * (row % 2), row));
                k.Tube(path, 0.003f, gymNet, 3);
            }
    }

    // Handball goal, 3 x 2 m inside, its back against the wall.
    static void HandballGoal(const GymKit& k)
    {
        const float depth = 1.0f, hw = 1.5f, hh = 2.0f, p = 0.08f, band = 0.2f;
        const float front = depth - p, back = 0.05f, roof = 0.35f;
        // posts and crossbar in 20 cm bands, red at the ground and at the corners
        for (float s : { -1.0f, 1.0f })
            for (int i = 0; i * band < hh + p; i++)
                k.Box({ front, s * hw, i * band }, { depth, s * (hw + p), std::min((i + 1) * band, hh + p) }, i % 2 ? gymBoard : gymLineRed);
        const int bands = (int)roundf(2 * hw / band);
        for (int i = 0; i < bands; i++)
            k.Box({ front, -hw + i * band, hh }, { depth, -hw + (i + 1) * band, hh + p }, i % 2 ? gymLineRed : gymBoard);
        // back frame
        for (float s : { -1.0f, 1.0f })
        {
            float y = s * (hw + 0.5f * p);
            std::vector<V3> path = { { front, y, hh + 0.04f } };
            for (int i = 0; i <= 6; i++)
                path.push_back({ roof - 0.18f * sinf(0.5f * pi * i / 6), y, hh - 0.14f + 0.18f * cosf(0.5f * pi * i / 6) });
            path.push_back({ back, y, 0.12f });
            path.push_back({ back, y, 0.025f });
            path.push_back({ front, y, 0.025f });
            k.Tube(path, 0.018f, gymMetal);
        }
        k.Tube({ { back, -hw - 0.04f, 0.025f }, { back, hw + 0.04f, 0.025f } }, 0.018f, gymMetal);
        k.Tube({ { roof, -hw - 0.04f, hh + 0.04f }, { roof, hw + 0.04f, hh + 0.04f } }, 0.014f, gymMetal);
        // net: over the roof bar and down the back, hanging a little loose, then the two sides
        const int rows = 26, columns = 30;
        std::vector<std::vector<V3>> knots;
        for (int i = 0; i <= rows; i++)
        {
            float s = (front - roof + hh) * i / rows, down = s - (front - roof);
            V2 q = down < 0 ? V2{ front - s, hh + 0.02f } : V2{ roof - 0.28f * powf(down / hh, 0.6f), hh - down };
            std::vector<V3> row;
            for (int j = 0; j <= columns; j++)
            {
                float loose = sinf(pi * i / rows) * sinf(pi * j / columns);
                row.push_back({ q.x + 0.05f * loose, -hw + 2 * hw * j / columns, std::max(0.01f, q.y - 0.06f * loose) });
            }
            knots.push_back(row);
        }
        k.Net(knots);
        for (float s : { -1.0f, 1.0f })
        {
            knots.clear();
            for (int i = 0; i <= 20; i++)
            {
                float z = hh * i / 20, x0 = 0.08f + (roof - 0.08f) * z / hh;
                std::vector<V3> row;
                for (int j = 0; j <= 8; j++)
                    row.push_back({ x0 + (front - x0) * j / 8, s * hw, z });
                knots.push_back(row);
            }
            k.Net(knots);
            k.Solid({ front, s * hw, 0 }, { depth, s * (hw + p), hh + p });
            k.Solid({ 0, s * hw, 0 }, { front, s * (hw + 0.02f), hh });
        }
        k.Solid({ 0, -hw, 0 }, { 0.1f, hw, hh });
    }

    static void Bench(const GymKit& k, float length)
    {
        const float h = length / 2;
        for (float x : { -0.075f, 0.075f })
            k.Box({ x - 0.07f, -h, 0.30f }, { x + 0.07f, h, 0.335f }, gymWood, 0.006f, 1);
        k.Box({ -0.02f, -h + 0.2f, 0.14f }, { 0.02f, h - 0.2f, 0.24f }, gymWood, 0.0f, 1);
        for (float y : { -h + 0.3f, 0.0f, h - 0.3f })
        {
            k.Hexa({ { -0.17f, y - 0.02f, 0.02f }, { 0.17f, y - 0.02f, 0.02f }, { 0.17f, y + 0.02f, 0.02f }, { -0.17f, y + 0.02f, 0.02f },
                     { -0.12f, y - 0.02f, 0.3f }, { 0.12f, y - 0.02f, 0.3f }, { 0.12f, y + 0.02f, 0.3f }, { -0.12f, y + 0.02f, 0.3f } }, gymWood, 2);
            for (float x : { -0.14f, 0.14f })
                k.Box({ x - 0.035f, y - 0.03f, 0 }, { x + 0.035f, y + 0.03f, 0.025f }, gymRubber);
            k.Solid({ -0.17f, y - 0.03f, 0 }, { 0.17f, y + 0.03f, 0.3f });
        }
        k.Solid({ -0.145f, -h, 0.14f }, { 0.145f, h, 0.335f });
    }

    // Planks on white steel frames.
    static void SteelBench(const GymKit& k, float length)
    {
        const float h = length / 2;
        for (float x : { -0.12f, 0.0f, 0.12f })
            k.Box({ x - 0.05f, -h, 0.42f }, { x + 0.05f, h, 0.45f }, gymWood, 0.005f, 1);
        const int frames = std::max(2, (int)roundf(length / 1.2f) + 1);
        for (int i = 0; i < frames; i++)
        {
            float y = -h + 0.15f + i * (length - 0.3f) / (frames - 1);
            k.Tube({ { -0.16f, y, 0 }, { -0.16f, y, 0.4f }, { 0.16f, y, 0.4f }, { 0.16f, y, 0 } }, 0.018f, gymBoard);
        }
        k.Tube({ { 0, -h + 0.15f, 0.39f }, { 0, h - 0.15f, 0.39f } }, 0.015f, gymBoard);
        k.Solid({ -0.18f, -h, 0 }, { 0.18f, h, 0.45f });
    }

    static const float wallBarWidth = 0.95f;
    static void WallBars(const GymKit& k, int modules)
    {
        const float h = 0.5f * modules * wallBarWidth;
        const int rungs = 14;
        for (int i = 0; i <= modules; i++)
        {
            float y = -h + i * wallBarWidth;
            k.Box({ 0, y - 0.02f, 0.05f }, { 0.13f, y + 0.02f, 2.6f }, gymWood, 0.004f, 2);
        }
        for (int i = 0; i < rungs; i++)
        {
            float x = i < rungs - 1 ? 0.09f : 0.16f, z = 0.2f + 0.178f * i;     // the top one stands out
            k.Tube({ { x, -h, z }, { x, h, z } }, 0.018f, gymWood);
        }
        k.Solid({ 0, -h, 0 }, { 0.13f, h, 2.6f });
    }

    static const float doorHalfWidth = 1.06f, doorHeight = 2.24f;
    static void DoubleDoor(const GymKit& k)
    {
        const float w = doorHalfWidth, h = doorHeight;
        for (float s : { -1.0f, 1.0f })
            k.Box({ -0.02f, s * (w - 0.08f), 0 }, { 0.05f, s * w, h }, gymFrame);
        k.Box({ -0.02f, -w, h - 0.08f }, { 0.051f, w, h }, gymFrame);
        for (float s : { -1.0f, 1.0f })
        {
            auto at = [&](float y) { return s * y; };        // y from the middle of the door
            k.Box({ 0, at(0.004f), 0.01f }, { 0.03f, at(w - 0.08f), h - 0.085f }, gymDoor, 0.003f, 2);
            k.Box({ 0.03f, at(0.19f), 1.1f }, { 0.036f, at(0.45f), 1.95f }, gymFrame);
            k.Box({ 0.036f, at(0.22f), 1.13f }, { 0.038f, at(0.42f), 1.92f }, gymRubber);
            k.Box({ 0.03f, at(0.03f), 0.03f }, { 0.034f, at(w - 0.1f), 0.28f }, gymMetal);
            k.Tube({ { 0.09f, at(0.08f), 1.0f }, { 0.09f, at(w - 0.16f), 1.0f } }, 0.016f, gymMetal);
            for (float y : { 0.12f, w - 0.2f })
                k.Box({ 0.03f, at(y - 0.03f), 0.96f }, { 0.1f, at(y + 0.03f), 1.04f }, gymMetal, 0.004f);
        }
        k.Box({ 0, -0.22f, h + 0.18f }, { 0.06f, 0.22f, h + 0.38f }, gymExit);
    }

    // Two plain sheet metal leaves, with vents.
    static void StorageDoor(const GymKit& k)
    {
        const float w = doorHalfWidth, h = doorHeight;
        for (float s : { -1.0f, 1.0f })
        {
            k.Box({ 0, s * (w - 0.06f), 0 }, { 0.05f, s * w, h }, gymDoor, 0.004f);
            k.Box({ 0, s * 0.004f, 0.01f }, { 0.03f, s * (w - 0.065f), h - 0.065f }, gymDoor, 0.004f);
            for (float z : { 0.25f, h - 0.45f })
                for (int i = 0; i < 5; i++)
                    k.Box({ 0.03f, s * 0.3f, z + 0.035f * i }, { 0.038f, s * 0.7f, z + 0.035f * i + 0.018f }, gymDoor);
        }
        k.Box({ 0, -w, h - 0.06f }, { 0.051f, w, h }, gymDoor, 0.004f);
        k.Box({ 0.03f, 0.06f, 0.95f }, { 0.036f, 0.11f, 1.15f }, gymMetal);
        k.Tube({ { 0.036f, 0.085f, 1.08f }, { 0.08f, 0.085f, 1.08f }, { 0.08f, 0.2f, 1.08f } }, 0.009f, gymMetal);
    }

    static void WallPads(const GymKit& k, float width)
    {
        const int n = std::max(1, (int)roundf(width / 0.6f));
        for (int i = 0; i < n; i++)
            k.Box({ 0, -width / 2 + i * width / n + 0.002f, 0.1f }, { 0.06f, -width / 2 + (i + 1) * width / n - 0.002f, 2.0f }, gymPad, 0.012f);
        k.Solid({ 0, -width / 2, 0 }, { 0.06f, width / 2, 2.0f });
    }

    static const float radiatorWidth = 1.5f;
    static void Radiator(const GymKit& k)
    {
        const int n = 25;
        for (int i = 0; i < n; i++)
        {
            float y = -0.5f * radiatorWidth + i * radiatorWidth / n;
            k.Box({ 0.03f, y, 0.15f }, { 0.11f, y + 0.045f, 0.75f }, gymBoard, 0.012f);
        }
        k.Tube({ { 0.07f, -0.5f * radiatorWidth - 0.1f, 0.2f }, { 0.07f, 0.5f * radiatorWidth, 0.2f } }, 0.015f, gymBoard);
        k.Solid({ 0, -0.5f * radiatorWidth, 0.15f }, { 0.11f, 0.5f * radiatorWidth, 0.75f });
    }

    static void Mats(const GymKit& k)
    {
        const int n = 6;
        for (int i = 0; i < n; i++)
        {
            float dx = 0.03f * Lattice(i, 0, 7), dy = 0.03f * Lattice(i, 1, 7);     // stacked by hand
            k.Box({ 0.05f + dx, -1.0f + dy, i * 0.065f }, { 1.25f + dx, 1.0f + dy, i * 0.065f + 0.06f }, gymPad, 0.015f, 1);
        }
        k.Solid({ 0.03f, -1.02f, 0 }, { 1.27f, 1.02f, n * 0.065f });
    }

    static void VaultingBox(const GymKit& k)
    {
        const float cx = 0.4f, step = 0.19f;
        const int sections = 5;
        for (int i = 0; i < sections; i++)
        {
            float a = 0.36f - 0.03f * i, b = 0.78f - 0.04f * i, a1 = a - 0.03f, b1 = b - 0.04f, z = i * step, z1 = z + step - 0.005f;
            k.Hexa({ { cx - a, -b, z }, { cx + a, -b, z }, { cx + a, b, z }, { cx - a, b, z },
                     { cx - a1, -b1, z1 }, { cx + a1, -b1, z1 }, { cx + a1, b1, z1 }, { cx - a1, b1, z1 } }, gymWood, 1);
            k.Box({ cx - a, -0.12f, z + 0.08f }, { cx + a, 0.12f, z + 0.12f }, gymRubber, 0.01f);     // hand holes
        }
        k.Box({ cx - 0.23f, -0.6f, sections * step }, { cx + 0.23f, 0.6f, sections * step + 0.12f }, gymLeather, 0.03f, 1);
        k.Solid({ cx - 0.36f, -0.78f, 0 }, { cx + 0.36f, 0.78f, sections * step + 0.12f });
    }

    static void Ball(const GymKit& k, V3 c, float r)
    {
        const int rows = 12, columns = 20;
        std::vector<uint> idx;
        std::vector<V3> dirs;
        for (int i = 0; i <= rows; i++)
            for (int j = 0; j < columns; j++)
            {
                float a = pi * i / rows, b = 2 * pi * j / columns;
                dirs.push_back({ sinf(a) * cosf(b), sinf(a) * sinf(b), cosf(a) });
                idx.push_back(k.Add(k.ms, c + dirs.back() * r));
            }
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < columns; j++)
            {
                int q[4] = { i * columns + j, i * columns + (j + 1) % columns, (i + 1) * columns + (j + 1) % columns, (i + 1) * columns + j };
                V3 middle = dirs[q[0]] + dirs[q[1]] + dirs[q[2]] + dirs[q[3]];
                k.ms.AddQuad(idx[q[0]], idx[q[1]], idx[q[2]], idx[q[3]], {}, {}, {}, {}, gymLeather, 1, k.Dir(middle));
            }
    }

    static void BallCart(const GymKit& k)
    {
        const float cx = 0.3f, w = 0.22f, h = 0.5f;
        for (float x : { cx - w, cx + w })
        {
            for (float y : { -h, h })
            {
                k.Tube({ { x, y, 0.08f }, { x, y, 0.95f } }, 0.012f, gymMetal);
                k.Box({ x - 0.03f, y - 0.02f, 0 }, { x + 0.03f, y + 0.02f, 0.08f }, gymRubber, 0.01f);
            }
            for (float z : { 0.18f, 0.52f, 0.86f })
                k.Tube({ { x, -h, z }, { x, h, z } }, 0.01f, gymMetal);
        }
        for (float z : { 0.18f, 0.52f, 0.86f })
            for (int i = 0; i < 4; i++)
                Ball(k, { cx, -0.37f + 0.25f * i, z + 0.07f }, 0.12f);
        k.Solid({ cx - w, -h, 0 }, { cx + w, h, 1.05f });
    }

    // A climbing hold: a flattened, uneven lump on the panel at p, turned by angle.
    static void Hold(const GymKit& k, V3 p, V2 radius, float angle, uint mat)
    {
        const int sides = 7;
        const float rings[2] = { 1.0f, 0.6f }, out[2] = { -0.01f, 0.45f * radius.y };
        std::vector<uint> idx;
        for (int ring = 0; ring < 2; ring++)
            for (int i = 0; i < sides; i++)
            {
                const float a = 2 * pi * i / sides, uneven = i % 3 == 0 ? 0.75f : 1.0f;
                const V2 q = Rot(V2{ radius.x * cosf(a), radius.y * sinf(a) } * (rings[ring] * uneven), angle);
                idx.push_back(k.Add(k.ms, p + V3{ out[ring], q.x, q.y }));
            }
        for (int i = 0; i < sides; i++)
        {
            const int j = (i + 1) % sides;
            const float a = 2 * pi * (i + 0.5f) / sides;
            const V2 d = Rot({ cosf(a), sinf(a) }, angle);
            k.ms.AddQuad(idx[i], idx[j], idx[sides + j], idx[sides + i], {}, {}, {}, {}, mat, 1, k.Dir({ 0.7f, d.x, d.y }));
        }
        k.ms.AddFace(&idx[sides], nullptr, sides, mat, 1, k.Dir({ 1, 0, 0 }));
    }

    // One column of climbing panels from y0 to y1, its holds bolted on. out: how far it stands out at
    // the ground, halfway up and at the top.
    static void ClimbingColumn(const GymKit& k, float y0, float y1, float z0, float height, const float (&out)[3], float holdSize, uint seed)
    {
        const float middle = 0.55f * height;
        auto face = [&](float z) { return z < middle ? out[0] + (out[1] - out[0]) * z / middle : out[1] + (out[2] - out[1]) * (z - middle) / (height - middle); };
        for (V2 part : { V2{ z0, middle }, V2{ std::max(z0, middle), height } })
        {
            if (part.y <= part.x)
                continue;
            const float a = face(part.x), b = face(part.y);
            k.Hexa({ { 0, y0, part.x }, { a, y0, part.x }, { a, y1, part.x }, { 0, y1, part.x },
                     { 0, y0, part.y }, { b, y0, part.y }, { b, y1, part.y }, { 0, y1, part.y } }, gymRock);
        }
        static const uint colours[] = { gymLineRed, gymPad, gymLineBlue, gymRing, gymCurtain, gymBoard, gymRubber };
        const int holds = (int)(2.5f * (y1 - y0) * (height - z0));
        for (int i = 0; i < holds; i++)
        {
            auto random = [&](uint n) { return Random01(i * 6 + n, seed); };
            const float r = holdSize * (0.6f + 0.8f * random(0));
            const float y = y0 + 0.1f + (y1 - y0 - 0.2f) * random(1), z = z0 + 0.15f + (height - z0 - 0.3f) * random(2);
            Hold(k, { face(z), y, z }, { r * (1.0f + random(4)), r }, pi * random(5), colours[(int)(random(3) * 6.99f)]);
        }
        k.Solid({ 0, y0, z0 }, { std::min(out[0], out[1]), y1, height });
    }

    static const float climbingDepth = 0.35f;       // at the ground
    // The big wall. doorY: the middle of the passage left through it.
    static void ClimbingWall(const GymKit& k, float width, float height, bool door, float doorY)
    {
        static const float shapes[8][3] = { { 0.25f, 0.25f, 0.25f }, { 0.35f, 0.35f, 0.65f }, { 0.28f, 0.28f, 0.28f }, { 0.35f, 0.30f, 0.30f },
                                            { 0.30f, 0.45f, 0.95f }, { 0.25f, 0.35f, 0.30f }, { 0.32f, 0.60f, 0.50f }, { 0.35f, 0.75f, 1.15f } };
        const float half = width / 2, passage = doorHalfWidth + 0.08f;
        uint column = 0;
        auto columns = [&](float a, float b)
        {
            const int n = (int)roundf((b - a) / 1.9f);
            for (int i = 0; i < n; i++, column++)
                ClimbingColumn(k, a + (b - a) * i / n + 0.005f, a + (b - a) * (i + 1) / n - 0.005f, 0, height, shapes[column % 8], 0.055f, 100 + column);
        };
        if (!door)
            return columns(-half, half);
        columns(std::min(-half, doorY - passage), doorY - passage);
        ClimbingColumn(k, doorY - passage + 0.005f, doorY + passage - 0.005f, doorHeight + 0.45f, height, shapes[column % 8], 0.055f, 99);
        column++;
        columns(doorY + passage, half);
    }

    static const float crashMatWidth = 2.8f;
    static void CrashMat(const GymKit& k)
    {
        const float h = crashMatWidth / 2, lean = 0.18f, thick = 0.4f, top = 2.0f;
        auto slab = [&](float y0, float y1, uint mat)
        {
            k.Hexa({ { lean, y0, 0 }, { lean + thick, y0, 0 }, { lean + thick, y1, 0 }, { lean, y1, 0 },
                     { 0.02f, y0, top }, { 0.02f + thick, y0, top }, { 0.02f + thick, y1, top }, { 0.02f, y1, top } }, mat);
        };
        slab(-h + 0.03f, h - 0.03f, gymPad);
        slab(-h, -h + 0.03f, gymLineRed);
        slab(h - 0.03f, h, gymLineRed);
        k.Solid({ 0, -h, 0 }, { lean + thick, h, top });
    }

    // Gathered in pleats, tighter towards the floor.
    static void Curtain(const GymKit& k, float top)
    {
        const int rows = 14, columns = 64;
        const float bottom = 0.35f;
        std::vector<uint> idx;
        std::vector<V3> dirs;
        for (int i = 0; i <= rows; i++)
            for (int j = 0; j < columns; j++)
            {
                const float t = (float)i / rows, a = 2 * pi * j / columns, z = bottom + (top - bottom) * t;
                const float r = (0.17f + 0.13f * t) * (1.0f + 0.2f * cosf(8 * a + 1.5f * sinf(2.0f * z)));
                dirs.push_back({ cosf(a), sinf(a), 0 });
                idx.push_back(k.Add(k.ms, { 0.3f + 0.8f * r * cosf(a), r * sinf(a), z }));
            }
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < columns; j++)
            {
                const int a = i * columns + j, b = i * columns + (j + 1) % columns;
                k.ms.AddQuad(idx[a], idx[b], idx[b + columns], idx[a + columns], {}, {}, {}, {}, gymCurtain, 1, k.Dir(dirs[a] + dirs[b]));
            }
        k.ms.AddFace(idx.data(), nullptr, columns, gymCurtain, 0, V3{ 0, 0, -1 });
        k.Solid({ 0.1f, -0.2f, bottom }, { 0.5f, 0.2f, 2.5f });
    }

    // Seven-segment digits and a stick alphabet, as strokes on a 2 x 4 grid: x right, y up.
    static void Glyph(const GymKit& k, char c, V3 at, float height, float thickness, uint mat)
    {
        static const std::unordered_map<char, std::vector<std::vector<V2>>> strokes =
        {
            { '0', { { { 0, 0 }, { 2, 0 }, { 2, 4 }, { 0, 4 }, { 0, 0 } } } },
            { '1', { { { 2, 0 }, { 2, 4 } } } },
            { '2', { { { 0, 4 }, { 2, 4 }, { 2, 2 }, { 0, 2 }, { 0, 0 }, { 2, 0 } } } },
            { '8', { { { 0, 0 }, { 2, 0 }, { 2, 4 }, { 0, 4 }, { 0, 0 } }, { { 0, 2 }, { 2, 2 } } } },
            { ':', { { { 0.8f, 1 }, { 1.2f, 1 } }, { { 0.8f, 3 }, { 1.2f, 3 } } } },
            { 'H', { { { 0, 0 }, { 0, 4 } }, { { 2, 0 }, { 2, 4 } }, { { 0, 2 }, { 2, 2 } } } },
            { 'O', { { { 0, 0 }, { 2, 0 }, { 2, 4 }, { 0, 4 }, { 0, 0 } } } },
            { 'M', { { { 0, 0 }, { 0, 4 }, { 1, 2 }, { 2, 4 }, { 2, 0 } } } },
            { 'E', { { { 2, 0 }, { 0, 0 }, { 0, 4 }, { 2, 4 } }, { { 0, 2 }, { 1.6f, 2 } } } },
            { 'G', { { { 1, 2 }, { 2, 2 }, { 2, 0 }, { 0, 0 }, { 0, 4 }, { 2, 4 } } } },
            { 'U', { { { 0, 4 }, { 0, 0 }, { 2, 0 }, { 2, 4 } } } },
            { 'S', { { { 0, 0 }, { 2, 0 }, { 2, 2 }, { 0, 2 }, { 0, 4 }, { 2, 4 } } } },
            { 'T', { { { 1, 0 }, { 1, 4 } }, { { 0, 4 }, { 2, 4 } } } },
        };
        auto found = strokes.find(c);
        if (found == strokes.end())
            return;
        for (const std::vector<V2>& stroke : found->second)
            for (size_t i = 0; i + 1 < stroke.size(); i++)
            {
                V2 a = stroke[i] * (height / 4), b = stroke[i + 1] * (height / 4);
                k.Tube({ { at.x, at.y + a.x, at.z + a.y }, { at.x, at.y + b.x, at.z + b.y } }, thickness, mat, 6);
            }
    }
    // Text centred on y, its base at z.
    static void Text(const GymKit& k, const char* text, V3 at, float height, float thickness, uint mat)
    {
        const float advance = 0.75f * height;
        float y = at.y - 0.5f * (strlen(text) * advance - 0.25f * height);
        for (; *text; text++, y += advance)
            Glyph(k, *text, { at.x, y, at.z }, height, thickness, mat);
    }

    static void Scoreboard(const GymKit& k, float z)
    {
        k.Box({ 0, -1.33f, z }, { 0.09f, 1.33f, z + 1.31f }, gymMetal, 0.01f);
        k.Box({ 0.05f, -1.3f, z + 0.03f }, { 0.1f, 1.3f, z + 1.28f }, gymRubber);
        Text(k, "12:00", { 0.1f, 0, z + 0.82f }, 0.32f, 0.018f, gymLed);
        Text(k, "HOME", { 0.1f, -0.85f, z + 0.68f }, 0.15f, 0.010f, gymBoard);
        Text(k, "GUEST", { 0.1f, 0.85f, z + 0.68f }, 0.15f, 0.010f, gymBoard);
        Text(k, "08", { 0.1f, -0.85f, z + 0.2f }, 0.38f, 0.02f, gymLed);
        Text(k, "11", { 0.1f, 0.85f, z + 0.2f }, 0.38f, 0.02f, gymLed);
    }

    static const float standRowDepth = 0.75f, standRowHeight = 0.32f;
    static void Stand(const GymKit& k, int rows, float width)
    {
        const float h = width / 2;
        for (int i = 0; i < rows; i++)
        {
            float x0 = (rows - 1 - i) * standRowDepth, x1 = x0 + standRowDepth, z = (i + 1) * standRowHeight;
            k.Box({ x0, -h, 0 }, { x1 - 0.02f, h, z - 0.04f }, gymFrame);
            k.Box({ x0, -h, z - 0.04f }, { x1, h, z }, gymWood, 0.0f, 1);
            k.Solid({ x0, -h, 0 }, { x1, h, z });
            const int seats = std::max(1, (int)(width / 0.5f));
            for (int s = 0; s < seats; s++)
            {
                float y = -h + (s + 0.5f) * width / seats;
                k.Box({ x0 + 0.12f, y - 0.22f, z + 0.36f }, { x0 + 0.5f, y + 0.22f, z + 0.4f }, gymPad, 0.012f);
                k.Box({ x0 + 0.06f, y - 0.22f, z + 0.38f }, { x0 + 0.1f, y + 0.22f, z + 0.68f }, gymPad, 0.012f);
                if (s % 3 == 0)
                    k.Box({ x0 + 0.26f, y - 0.02f, z }, { x0 + 0.3f, y + 0.02f, z + 0.36f }, gymMetal);
            }
            k.Box({ x0 + 0.24f, -h, z + 0.33f }, { x0 + 0.32f, h, z + 0.36f }, gymMetal);
        }
        const float top = rows * standRowHeight, depth = rows * standRowDepth;
        for (float y : { -h, h })
        {
            k.Tube({ { 0.1f, y, top }, { 0.1f, y, top + 1.0f }, { depth - 0.03f, y, 1.2f }, { depth - 0.03f, y, standRowHeight } }, 0.02f, gymMetal);
            for (int i = 1; i < rows; i++)
                k.Tube({ { i * standRowDepth, y, (rows - i) * standRowHeight }, { i * standRowDepth, y, 1.2f + (top - 0.2f) * (1.0f - i * standRowDepth / depth) } }, 0.015f, gymMetal);
        }
    }

    // ---------------------------------------------------------------------------------------------
    //  The hall
    // ---------------------------------------------------------------------------------------------
    enum GymWallSide : uint { wallMinusX = 0, wallPlusX, wallMinusY, wallPlusY };

    // The gym's settings made safe, and what follows from them.
    struct Hall
    {
        uint style;
        float L, W, H, t;
        int bays;               // between the beams, along the length
        float bay;
        float panel;            // wall panelling thickness: where wall equipment starts
        float post;             // how far the structure stands out of the long walls
        float split;            // height where the lower wall material ends
        float eave;             // height where the roof meets the long walls

        Hall(const Components::Gym& g)
        {
            style = std::min(g.style, (uint)gymStyleCount - 1);
            L = std::max(g.length, 4.0f);
            W = std::max(g.width, 4.0f);
            H = std::max(g.height, 2.5f);
            t = std::max(g.wallThickness, 0.02f);
            bays = std::max(1, (int)(L / std::max(g.beamSpacing, 1.0f)));
            bay = L / bays;
            panel = style == gymArena ? 0.035f : 0.0f;
            post = !g.ceiling ? 0.0f : style == gymTimber ? 0.22f : style == gymClub ? 0.3f : 0.0f;
            split = std::min(style == gymSchool ? 2.6f : style == gymArena ? 2.9f : 3.0f, H - 0.3f);
            eave = style == gymTimber ? H - 1.0f : H;
        }

        // The long wall with the bars, mats and scoreboard.
        uint EquipmentWall() const { return style == gymClub ? wallPlusY : wallMinusY; }
        // The roof: flat, an arch (timber) or a gable (club).
        float Rise() const { return style == gymTimber ? 1.0f + 0.1f * W : style == gymClub ? 0.05f * W : 0.0f; }
        float RoofAt(float y) const
        {
            const float side = 2.0f * fabsf(y) / W;
            return eave + Rise() * (1.0f - (style == gymClub ? side : side * side));
        }
        float BayCentre(int i) const { return -L / 2 + (i + 0.5f) * bay; }
        float NearestBay(float x) const { return BayCentre(std::clamp((int)((x + L / 2) / bay), 0, bays - 1)); }
        float DoorY() const { return std::max(0.0f, std::min(W / 4 + 0.6f, W / 2 - doorHalfWidth - 0.1f)); }

        // The frame of equipment on a wall, at s along it.
        Xf OnWall(uint wall, float s) const
        {
            switch (wall)
            {
            case wallMinusX: return { { -L / 2, s }, 0.0f };
            case wallPlusX: return { { L / 2, s }, pi };
            case wallMinusY: return { { s, -W / 2 }, pi / 2 };
            default: return { { s, W / 2 }, -pi / 2 };
            }
        }
    };

    // What already stands along a long wall, so that benches only fill the gaps.
    struct WallSpans
    {
        std::vector<V2> taken;      // from, to
        void Take(float centre, float width) { taken.push_back({ centre - width / 2, centre + width / 2 }); }
        bool Free(float centre, float width) const
        {
            for (V2 s : taken)
                if (centre + width / 2 > s.x && centre - width / 2 < s.y)
                    return false;
            return true;
        }
    };

    // Flat line of width w following an open 2D polyline.
    static void Strip(MeshSet& ms, const std::vector<V2>& pts, float w, float z, uint mat)
    {
        uint n = (uint)pts.size();
        if (n < 2)
            return;
        uint base = (uint)ms.pos.size();
        std::vector<float> along(n, 0.0f);
        for (uint i = 0; i < n; i++)
        {
            if (i > 0)
                along[i] = along[i - 1] + Length(pts[i] - pts[i - 1]);
            V2 d = pts[std::min(i + 1, n - 1)] - pts[i > 0 ? i - 1 : 0];
            float L = Length(d);
            if (L < 1e-9f) L = 1.0f;
            V2 off = V2{ -d.y / L, d.x / L } * (w / 2);
            ms.Add(Ground(pts[i] + off, z));
            ms.Add(Ground(pts[i] - off, z));
        }
        for (uint i = 0; i + 1 < n; i++)
            ms.AddQuad(base + 2 * i, base + 2 * i + 1, base + 2 * i + 3, base + 2 * i + 2, { along[i], 0 }, { along[i], w }, { along[i + 1], w }, { along[i + 1], 0 }, mat, 0, up);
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

    // The arena's painted areas: the keys and everything around the basketball court.
    static void PaintedZones(const GymKit& k, const Hall& hall)
    {
        const float z = 0.0005f, x1 = hall.L / 2, y1 = hall.W / 2;
        const float cx = 0.5f * std::min(28.0f, hall.L - 2.0f), cy = 0.5f * std::min(15.0f, hall.W - 2.0f);
        auto rect = [&](float ax, float ay, float bx, float by)
        {
            V2 c[4] = { { ax, ay }, { bx, ay }, { bx, by }, { ax, by } };
            uint idx[4];
            for (int i = 0; i < 4; i++) idx[i] = k.Add(k.ms, { c[i].x, c[i].y, z });
            k.ms.AddFace(idx, c, 4, gymZone, 0, up);
        };
        for (float s : { -1.0f, 1.0f })
        {
            rect(-x1, s * cy, x1, s * y1);
            rect(s * cx, -cy, s * x1, cy);
            if (cx > 6.0f && cy > 3.0f)
                rect(s * cx, -2.45f, s * (cx - 5.8f), 2.45f);
        }
    }

    // One wall slab in two materials, split at hall.split.
    static void WallSlab(const GymKit& k, const Hall& hall, V2 a, V2 b, float z0, float z1)
    {
        if (z0 < hall.split)
            k.Box({ a.x, a.y, z0 }, { b.x, b.y, std::min(z1, hall.split) }, gymWall);
        if (z1 > hall.split)
            k.Box({ a.x, a.y, std::max(z0, hall.split) }, { b.x, b.y, z1 }, gymUpperWall);
    }

    static void AcousticSlats(const GymKit& k, const Hall& hall, bool doors)
    {
        const float pitch = 0.11f, half = 0.03f;
        for (uint wall = 0; wall < 4; wall++)
        {
            const float length = wall < wallMinusY ? hall.W : hall.L;
            const int n = (int)(length / pitch);
            for (int i = 0; i < n; i++)
            {
                float s = -length / 2 + (i + 0.5f) * length / n;
                bool overDoor = doors && wall == wallPlusX && fabsf(s - hall.DoorY()) < doorHalfWidth + half;
                GymKit at = { k.ms, k.solid, hall.OnWall(wall, s) };
                at.Box({ 0, -half, overDoor ? doorHeight : 0.1f }, { hall.panel, half, hall.split }, gymWood, 0.0f, 2);
            }
        }
    }

    static void Walls(const GymKit& k, MeshSet& glass, const Hall& hall, const Components::Gym& g)
    {
        const float L = hall.L, W = hall.W, H = hall.H, t = hall.t;
        const bool club = hall.style == gymClub;
        const float gable = g.ceiling ? hall.eave + hall.Rise() + 0.1f : H;      // the end walls reach the top of the roof
        for (float s : { -1.0f, 1.0f })
        {
            if (club)
                k.Box({ s * L / 2, -W / 2 - t, 0 }, { s * (L / 2 + t), W / 2 + t, std::max(H, gable) }, gymBeam);
            else
                WallSlab(k, hall, { s * L / 2, -W / 2 - t }, { s * (L / 2 + t), W / 2 + t }, 0, std::max(H, gable));
            k.Solid({ s * L / 2, -W / 2 - t, 0 }, { s * (L / 2 + t), W / 2 + t, H });
            k.Solid({ -L / 2, s * W / 2, 0 }, { L / 2, s * (W / 2 + t), H });

            const float in = s * W / 2;
            auto depth = [&](float f) { return s * (W / 2 + f * t); };      // 0 = inside face, 1 = outside
            const bool window = g.windowSide == 2 || g.windowSide == (s > 0 ? 0u : 1u);
            if (!window)
            {
                WallSlab(k, hall, { -L / 2, in }, { L / 2, depth(1) }, 0, H);
                continue;
            }
            const float sill = std::min(std::max(0.2f, g.windowBottom), hall.eave - 0.4f);
            const float wt = std::min(std::max(sill + 0.2f, g.windowTop), hall.eave - 0.05f);
            const bool equipped = hall.EquipmentWall() == (s > 0 ? wallPlusY : wallMinusY);
            const float wb = club && equipped ? sill + 0.4f * (wt - sill) : sill;      // a lower band over the club's equipment
            // the club's mullions stand proud of the wall, from the rail up on the other side
            const float front = club ? -0.12f : 0.45f, foot = club && !equipped ? std::min(hall.split, wb) : wb, mullion = club ? 0.045f : 0.03f;
            WallSlab(k, hall, { -L / 2, in }, { L / 2, depth(1) }, 0, wb);
            WallSlab(k, hall, { -L / 2, in }, { L / 2, depth(1) }, wt, H);
            const int panes = std::max(1, (int)roundf(L / std::max(g.paneWidth, 0.5f)));
            for (int j = 0; j <= panes; j++)
            {
                float x = Clamp(-L / 2 + j * L / panes, -L / 2 + 0.03f, L / 2 - 0.03f);
                k.Box({ x - mullion, depth(front), foot }, { x + mullion, depth(0.8f), wt }, gymFrame);
            }
            std::vector<float> rails = { wb + 0.025f, wt - 0.025f };
            if (hall.style != gymArena)
                rails.push_back(wb + (club ? 0.5f : 0.68f) * (wt - wb));
            for (float z : rails)
                k.Box({ -L / 2, depth(front + 0.01f), z - 0.025f }, { L / 2, depth(0.79f), z + 0.025f }, gymFrame);
            if (!club)
                k.Box({ -L / 2, s * (W / 2 - 0.05f), wb - 0.04f }, { L / 2, depth(0.45f), wb + 0.002f }, gymBoard, 0.005f);
            GymKit pane = { glass, k.solid };
            pane.Box({ -L / 2, depth(0.6f), wb }, { L / 2, depth(0.6f) + 0.01f, wt }, gymGlass);
        }
        // skirting
        const uint skirting = hall.style == gymTimber ? gymWood : gymRubber;
        for (float s : { -1.0f, 1.0f })
        {
            k.Box({ -L / 2, s * W / 2, 0 }, { L / 2, s * (W / 2 - 0.02f), 0.1f }, skirting);
            k.Box({ s * L / 2, -W / 2, 0 }, { s * (L / 2 - 0.02f), W / 2, 0.1f }, skirting, 0.0f, 1);
        }
        if (club)                           // the white rail over the plaster
            for (float s : { -1.0f, 1.0f })
                k.Box({ -L / 2, s * W / 2, hall.split - 0.1f }, { L / 2, s * (W / 2 - 0.06f), hall.split }, gymBoard, 0.005f);
        if (hall.style == gymTimber)        // the rail over the bricks
            for (float s : { -1.0f, 1.0f })
            {
                k.Box({ -L / 2, s * W / 2, hall.split }, { L / 2, s * (W / 2 - 0.04f), hall.split + 0.1f }, gymWood);
                k.Box({ s * L / 2, -W / 2, hall.split }, { s * (L / 2 - 0.04f), W / 2, hall.split + 0.1f }, gymWood, 0.0f, 1);
            }
        if (hall.style == gymArena)
            AcousticSlats(k, hall, g.doors);
    }

    // Ribbed steel sheets from y0 to y1, over the whole length.
    static void SteelDeck(const GymKit& k, const Hall& hall, float y0, float y1)
    {
        const float x1 = hall.L / 2 + hall.t, z0 = hall.RoofAt(y0), z1 = hall.RoofAt(y1);
        auto slab = [&](float a, float b, float low, float high, float flare)
        {
            k.Hexa({ { a, y0, z0 + low }, { b, y0, z0 + low }, { b, y1, z1 + low }, { a, y1, z1 + low },
                     { a - flare, y0, z0 + high }, { b + flare, y0, z0 + high }, { b + flare, y1, z1 + high }, { a - flare, y1, z1 + high } }, gymCeiling);
        };
        slab(-x1, x1, 0.0f, 0.15f, 0.0f);
        const int ribs = (int)(hall.L / 0.28f);
        for (int i = 0; i < ribs; i++)
        {
            const float x = -hall.L / 2 + (i + 0.5f) * hall.L / ribs;
            slab(x - 0.05f, x + 0.05f, -0.07f, 0.0f, 0.04f);
        }
    }

    // School and arena: a flat deck on trusses.
    static void SteelRoof(const GymKit& ceiling, const GymKit& beams, const Hall& hall)
    {
        const float L = hall.L, W = hall.W, H = hall.H;
        SteelDeck(ceiling, hall, -W / 2 - hall.t, W / 2 + hall.t);
        const float high = H - 0.15f, low = H - (hall.style == gymArena ? 0.95f : 0.85f), half = 0.05f;
        const int panels = 2 * std::max(1, (int)roundf(W / 2.7f));
        for (int i = 1; i < hall.bays; i++)
        {
            float x = -L / 2 + i * hall.bay;
            for (float z : { low, high })
                beams.Box({ x - half, -W / 2, z - half }, { x + half, W / 2, z + half }, gymBeam);
            for (int j = 0; j < panels; j++)
                beams.Tube({ { x, -W / 2 + j * W / panels, j % 2 ? low : high }, { x, -W / 2 + (j + 1) * W / panels, j % 2 ? high : low } }, 0.032f, gymBeam);
        }
        // ventilation
        const float r = hall.style == gymArena ? 0.32f : 0.27f, z = H - 0.18f - r;
        std::vector<float> ducts = { -W / 2 + 0.5f + r };
        if (hall.style == gymArena)
            ducts.push_back(-ducts[0]);
        for (float y : ducts)
        {
            beams.Tube({ { -L / 2, y, z }, { L / 2, y, z } }, r, gymMetal, 32);
            const int joints = std::max(1, (int)(L / 1.2f));
            for (int i = 0; i < joints; i++)
            {
                float x = -L / 2 + (i + 0.5f) * L / joints;
                beams.Tube({ { x - 0.02f, y, z }, { x + 0.02f, y, z } }, r + 0.012f, gymMetal, 32);
                if (i % 4 == 2)
                    beams.Box({ x + 0.2f, y - 0.06f, z - r - 0.03f }, { x + 0.8f, y + 0.06f, z - r + 0.02f }, gymFrame);
            }
        }
    }

    // Club: a low gable of steel sheets on purlins, carried by I-section portal frames.
    static void PortalRoof(const GymKit& ceiling, const GymKit& beams, const Hall& hall)
    {
        const float L = hall.L, W = hall.W, half = 0.1f, web = 0.012f, flange = 0.02f;
        const float under = 0.2f, depth = 0.36f;        // the rafters: how far below the sheets, how deep
        const float knee = W / 2 - hall.post;
        for (float s : { -1.0f, 1.0f })
        {
            SteelDeck(ceiling, hall, 0.0f, s * (W / 2 + hall.t));
            const int purlins = std::max(2, (int)roundf(W / 2 / 1.7f));
            for (int i = 0; i < purlins; i++)
            {
                const float y = s * (0.12f + i * (W / 2 - 0.2f) / purlins), z = hall.RoofAt(y);
                beams.Box({ -L / 2, y - 0.035f, z - under }, { L / 2, y + 0.035f, z - 0.06f }, gymBeam);
            }
            beams.Box({ -L / 2, s * W / 2, hall.eave - 0.3f }, { L / 2, s * (W / 2 - 0.12f), hall.eave - 0.05f }, gymBeam);
        }
        for (int b = 0; b <= hall.bays; b++)
        {
            const float x = Clamp(-L / 2 + b * hall.bay, -L / 2 + half, L / 2 - half);
            for (float s : { -1.0f, 1.0f })
            {
                // along the slope, between two distances under the sheets at each end
                auto rafter = [&](float ya, float yb, V2 a, V2 b, float w)
                {
                    const float za = hall.RoofAt(ya), zb = hall.RoofAt(yb);
                    beams.Hexa({ { x - w, s * ya, za - a.y }, { x + w, s * ya, za - a.y }, { x + w, s * yb, zb - b.y }, { x - w, s * yb, zb - b.y },
                                 { x - w, s * ya, za - a.x }, { x + w, s * ya, za - a.x }, { x + w, s * yb, zb - b.x }, { x - w, s * yb, zb - b.x } }, gymBeam);
                };
                const float low = under + depth, haunch = std::min(2.2f, 0.4f * knee), start = knee - haunch, deep = low + 0.35f;
                rafter(0.0f, W / 2, { under, under + flange }, { under, under + flange }, half);
                rafter(0.0f, W / 2, { under, low }, { under, low }, web);
                rafter(0.0f, start, { low - flange, low }, { low - flange, low }, half);
                rafter(start, knee, { low - flange, low }, { deep - flange, deep }, half);
                rafter(start, knee, { low - flange, low }, { low - flange, deep }, web);

                const float wall = s * W / 2, face = s * knee, top = hall.eave - 0.1f;
                beams.Box({ x - half, face, 0 }, { x + half, face + s * flange, top }, gymBeam);
                beams.Box({ x - half, wall, 0 }, { x + half, wall - s * flange, top }, gymBeam);
                beams.Box({ x - web, wall, 0 }, { x + web, face, top }, gymBeam);
                beams.Box({ x - half - 0.03f, wall, 0 }, { x + half + 0.03f, face - s * 0.03f, 2.1f }, gymZone, 0.008f);       // padding
                beams.Solid({ x - half, wall, 0 }, { x + half, face, 2.5f });
            }
        }
        // braces across the windows of the first and last bays
        const float y = W / 2 - 0.1f, foot = hall.split, top = hall.eave - 0.3f;
        for (float s : { -1.0f, 1.0f })
        {
            const float x0 = s * (L / 2 - half), x1 = s * (L / 2 - hall.bay);
            beams.Tube({ { x0, y, foot }, { x1, y, top } }, 0.025f, gymMetal);
            beams.Tube({ { x1, y - 0.03f, foot }, { x0, y - 0.03f, top } }, 0.025f, gymMetal);
        }
    }

    // Timber: planks on arched glued beams, standing on posts along the long walls.
    static void TimberRoof(const GymKit& ceiling, const GymKit& beams, const Hall& hall)
    {
        const float L = hall.L, W = hall.W, half = 0.1f;
        const int steps = 28;
        auto segment = [&](const GymKit& k, float x0, float x1, int i, float below, float above, uint mat, int grain)
        {
            float a = -W / 2 + i * W / steps, b = a + W / steps, za = hall.RoofAt(a), zb = hall.RoofAt(b);
            k.Hexa({ { x0, a, za - below }, { x1, a, za - below }, { x1, b, zb - below }, { x0, b, zb - below },
                     { x0, a, za + above }, { x1, a, za + above }, { x1, b, zb + above }, { x0, b, zb + above } }, mat, grain);
        };
        for (int i = 0; i < steps; i++)
            segment(ceiling, -L / 2, L / 2, i, 0.0f, 0.12f, gymCeiling, 0);
        for (int b = 0; b <= hall.bays; b++)
        {
            float x = Clamp(-L / 2 + b * hall.bay, -L / 2 + half, L / 2 - half);
            for (int i = 0; i < steps; i++)
                segment(beams, x - half, x + half, i, 0.5f, 0.02f, gymBeam, 1);
            for (float s : { -1.0f, 1.0f })
            {
                float wall = s * W / 2, face = s * (W / 2 - hall.post);
                beams.Box({ x - half, wall, 0 }, { x + half, face, hall.eave }, gymBeam, 0.006f, 2);
                beams.Box({ x - half - 0.008f, wall, 0 }, { x + half + 0.008f, face - s * 0.008f, 0.25f }, gymMetal);
                beams.Solid({ x - half, wall, 0 }, { x + half, face, 2.5f });
            }
        }
    }

    // Lamps hung under the roof, rows of them along the hall, one per bay.
    static void Lamps(const GymKit& k, const Hall& hall)
    {
        std::vector<float> rows = { -0.25f * hall.W, 0.25f * hall.W };
        if (hall.style == gymArena)
            rows = { -0.325f * hall.W, -0.11f * hall.W, 0.11f * hall.W, 0.325f * hall.W };
        if (hall.style == gymClub)          // end to end in two lines
            rows = { -0.2f * hall.W, 0.2f * hall.W };
        for (int i = 0; i < hall.bays; i++)
            for (float y : rows)
            {
                const float x = hall.BayCentre(i), roof = hall.RoofAt(y);
                if (hall.style == gymTimber)        // enamel shades
                {
                    const float z = std::max(hall.H - 0.7f, 2.2f), r = 0.24f;
                    k.Tube({ { x, y, z }, { x, y, z + 0.02f } }, r, gymLight, 24);
                    for (int j = 0; j < 6; j++)
                        k.Tube({ { x, y, z + 0.012f + 0.035f * j }, { x, y, z + 0.052f + 0.035f * j } }, r + 0.03f - 0.035f * j, gymFrame, 24);
                    k.Tube({ { x, y, z + 0.2f }, { x, y, roof } }, 0.01f, gymFrame);
                    continue;
                }
                float z = hall.H - 0.6f, a = 0.6f, b = 0.16f;
                if (hall.style == gymArena)
                    z = hall.H - 1.2f, a = 0.375f * hall.bay, b = 0.08f;
                if (hall.style == gymClub)
                    z = roof - 0.85f, a = 0.5f * hall.bay, b = 0.14f;
                k.Box({ x - a, y - b, z }, { x + a, y + b, z + 0.06f }, gymMetal);
                k.Box({ x - a + 0.03f, y - b + 0.03f, z - 0.006f }, { x + a - 0.03f, y + b - 0.03f, z + 0.001f }, gymLight);
                for (float s : { -0.8f, 0.8f })
                    k.Tube({ { x + s * a, y, z + 0.06f }, { x + s * a, y, roof } }, 0.006f, gymMetal, 4);
            }
    }

    static std::shared_ptr<Build> GenerateGym(const Components::Gym& g)
    {
        ZoneScopedN("GymGenerate");
        auto start = std::chrono::steady_clock::now();
        auto out = std::make_shared<Build>();
        Build& b = *out;
        const Hall hall(g);
        const float L = hall.L, W = hall.W, H = hall.H;
        b.pieces.reserve(16);   // piece() hands out references that must survive the next piece() call
        auto piece = [&](const char* name, bool collider = false) -> MeshSet&
        {
            b.pieces.push_back(Piece());
            b.pieces.back().name = name;
            b.pieces.back().collider = collider;
            return b.pieces.back().mesh;
        };
        MeshSet& solid = piece("Solid", true);      // everything's collision, plain boxes
        MeshSet& ground = piece("Floor");
        MeshSet& walls = piece("Walls");
        MeshSet& glass = piece("Glass");
        MeshSet& roof = piece("Ceiling");
        MeshSet& beams = piece("Beams");
        MeshSet& lamps = piece("Fixtures");
        MeshSet& equipment = piece("Equipment");
        auto on = [&](uint wall, float s, float out = 0.0f)
        {
            Xf xf = hall.OnWall(wall, s);
            xf.o = xf.P({ out, 0 });
            return GymKit{ equipment, solid, xf };
        };

        // floor and court lines
        {
            V2 c[4] = { { -L / 2, -W / 2 }, { L / 2, -W / 2 }, { L / 2, W / 2 }, { -L / 2, W / 2 } };
            for (MeshSet* ms : { &ground, &solid })
            {
                uint idx[4];
                for (int i = 0; i < 4; i++) idx[i] = ms->Add(Ground(c[i], gymFloorHeight));
                ms->AddFace(idx, c, 4, ms == &solid ? gymCollision : gymFloor, 0, up);
            }
        }
        if (hall.style == gymArena)
            PaintedZones({ ground, solid }, hall);
        if (g.lines)
        {
            std::vector<std::vector<V2>> lines[4];
            GymCourtLines(g, lines);
            const float zs[4] = { 0.0025f, 0.002f, 0.0015f, 0.001f };     // white, blue, red, black
            const uint mats[4] = { gymLineWhite, gymLineBlue, gymLineRed, gymLineBlack };
            const int colors = hall.style == gymArena ? 3 : 4;            // the arena has no badminton courts
            for (int key = 0; key < colors; key++)
                for (auto& poly : lines[key])
                    Strip(ground, poly, std::max(g.lineWidth, 0.01f), zs[key] + gymFloorHeight, mats[key]);
        }

        Walls({ walls, solid }, glass, hall, g);
        if (g.ceiling)
        {
            if (hall.style == gymTimber)
                TimberRoof({ roof, solid }, { beams, solid }, hall);
            else if (hall.style == gymClub)
                PortalRoof({ roof, solid }, { beams, solid }, hall);
            else
                SteelRoof({ roof, solid }, { beams, solid }, hall);
            Lamps({ lamps, solid }, hall);
        }

        // end walls
        const bool hoopsFit = hall.eave > 4.0f;
        if (g.hoops && hoopsFit)
        {
            float d = std::max(0.3f, L / 2 - 0.5f * std::min(28.0f, L - 2.0f) + 1.2f);
            for (uint wall : { wallMinusX, wallPlusX })
                Hoop(on(wall, 0), g.ceiling ? d : std::min(d, hoopArmMax), hall.style == gymTimber ? gymBoard : gymBoardGlass, hall.RoofAt(0));
        }
        const float padWidth = std::min({ 7.2f, W - 0.2f, g.doors ? 2 * (hall.DoorY() - doorHalfWidth - 0.05f) : W });
        const float climbHeight = std::min(6.8f, hall.eave - 0.4f);
        const bool climbing = g.climbingWall && climbHeight > 3.5f && W > 8.0f;
        if (climbing)
        {
            const float storageDoor = W / 2 - hall.post - doorHalfWidth - 0.1f;
            ClimbingWall(on(wallPlusX, 0), 0.8f * W, climbHeight, g.doors, -hall.DoorY());
            ClimbingWall(on(wallMinusX, 0), std::min(0.8f * W, g.doors ? 2 * (storageDoor - doorHalfWidth - 0.1f) : W), climbHeight, false, 0);
            if (g.doors)
                for (float s : { -1.0f, 1.0f })
                    StorageDoor(on(wallMinusX, s * storageDoor));
        }
        for (uint wall : { wallMinusX, wallPlusX })
        {
            const bool pads = g.wallPads && !climbing;
            if (g.handballGoals)
                HandballGoal(on(wall, 0, climbing ? climbingDepth : pads ? hall.panel + 0.06f : hall.panel));
            if (pads && padWidth > 0.6f)
                WallPads(on(wall, 0, hall.panel), padWidth);
        }
        if (g.doors)
            DoubleDoor(on(wallPlusX, hall.DoorY()));
        if (g.scoreboard && W > 8.5f && H > 5.0f)
            Scoreboard(climbing ? on(hall.EquipmentWall(), hall.NearestBay(0)) : on(wallPlusX, -W / 4 - 0.6f), std::min(3.6f, H - 2.4f));

        // long walls: the big equipment first, then hoops and benches where there is room
        WallSpans spans[2];     // -y, +y
        auto along = [&](uint wall) -> WallSpans& { return spans[wall - wallMinusY]; };
        const uint equipmentWall = hall.EquipmentWall();
        const float furniture = hall.panel + hall.post;
        if (g.standRows > 0)
        {
            const float width = 0.48f * L;
            Stand(on(wallMinusY, 0, furniture), (int)std::min(g.standRows, 8u), width);
            along(wallMinusY).Take(0, width);
        }
        const float store = L / 2 - 1.4f;      // the corner where things are put away
        if (g.storage && L > 16.0f)
        {
            Mats(on(equipmentWall, store, furniture));
            VaultingBox(on(equipmentWall, store - 2.2f, furniture));
            BallCart(on(equipmentWall, store - 3.9f, furniture));
            along(equipmentWall).Take(store - 1.7f, 6.2f);
        }
        if (g.ropes)
            for (int i = 0; i < 4; i++)
            {
                GymKit k = { equipment, solid };
                float x = store + (i - 1.5f) * 0.6f, y = (equipmentWall == wallPlusY ? 1.0f : -1.0f) * (W / 2 - 1.0f), bottom = 0.5f;
                k.Tube({ { x, y, bottom }, { x, y, hall.RoofAt(y) } }, 0.017f, gymWood);
                k.Tube({ { x, y, bottom - 0.08f }, { x, y, bottom + 0.06f } }, 0.027f, gymRubber);
            }
        std::vector<float> hoopAt = { hall.NearestBay(-L / 4), hall.NearestBay(L / 4) };
        const bool halfMoon = hall.style == gymClub;
        if (g.crashMats)
            for (float x : { hall.NearestBay(-L / 4), hall.NearestBay(0) })
                if (along(equipmentWall).Free(x, crashMatWidth) && hall.bay > crashMatWidth + 0.4f)
                {
                    CrashMat(on(equipmentWall, x, hall.panel));
                    along(equipmentWall).Take(x, crashMatWidth);
                }
        if (climbing)
        {
            const float x = hall.NearestBay(L / 4 + hall.bay), width = std::min(2.6f, hall.bay - 0.5f);
            if (along(equipmentWall).Free(x, width))
            {
                const GymKit k = on(equipmentWall, x, hall.panel);
                ClimbingColumn(k, -width / 2, -0.005f, 0, 2.7f, { 0.1f, 0.2f, 0.35f }, 0.09f, 90);
                ClimbingColumn(k, 0.005f, width / 2, 0, 2.7f, { 0.15f, 0.15f, 0.45f }, 0.09f, 91);
                along(equipmentWall).Take(x, width);
            }
        }
        if (g.curtains)
            for (int i : { hall.bays / 3, hall.bays - hall.bays / 3 })
            {
                const float x = -L / 2 + i * hall.bay;
                if (!along(equipmentWall).Free(x, 0.5f))
                    continue;
                Curtain(on(equipmentWall, x, furniture), hall.eave - 0.3f);
                along(equipmentWall).Take(x, 0.5f);
            }
        if (g.sideHoops && hoopsFit)
            for (float x : hoopAt)
                for (uint wall : { wallMinusY, wallPlusY })
                    if (wall == wallPlusY || g.standRows == 0 || along(wall).Free(x, 1.9f))
                        Hoop(on(wall, x), halfMoon ? 0.9f : 0.6f, gymBoard, hall.RoofAt(0), halfMoon);
        const int barModules = (int)((hall.bay - 0.4f) / wallBarWidth);
        if (g.wallBars && barModules > 0 && hall.eave > 2.7f)
            for (int i = 0; i < hall.bays; i++)
            {
                float x = hall.BayCentre(i), width = barModules * wallBarWidth;
                if (fabsf(x) >= L / 4 || !along(equipmentWall).Free(x, width))
                    continue;
                WallBars(on(equipmentWall, x, hall.panel), barModules);
                along(equipmentWall).Take(x, width);
            }
        const uint benches = std::min(g.benchesPerWall, 20u);
        const float slot = L / std::max(benches, 1u), benchLength = std::min(3.5f, slot - 0.5f);
        if (g.benches && benchLength > 0.8f)
            for (uint wall : { wallMinusY, wallPlusY })
                for (uint i = 0; i < benches; i++)
                {
                    float x = -L / 2 + (i + 0.5f) * slot;
                    if (!along(wall).Free(x, benchLength))
                        continue;
                    const GymKit k = on(wall, x, furniture + 0.22f);
                    if (hall.style == gymClub)
                        SteelBench(k, benchLength);
                    else
                        Bench(k, benchLength);
                    along(wall).Take(x, benchLength);
                }
        if (g.radiators)
        {
            const uint otherWall = equipmentWall == wallPlusY ? wallMinusY : wallPlusY;
            const int n = benches > 1 ? (int)benches : (int)roundf(L / 7.0f);      // between the benches
            for (int i = 1; i < n; i++)
            {
                float x = -L / 2 + i * L / n;
                if (along(otherWall).Free(x, radiatorWidth + 0.3f))
                    Radiator(on(otherWall, x, hall.panel));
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
        size_t triangles = 0;
        for (const Piece& p : b.pieces)
            triangles += p.mesh.corners.size() - 2 * p.mesh.faces.size();
        b.message = std::format("{:.1f} x {:.1f} x {:.1f} m, {} triangles", L, W, H, triangles);
        return out;
    }
}

// =================================================================================================
//  Materials: one look per style, and the patterns their textures are drawn from
// =================================================================================================
static_assert(offsetof(Components::Gym, curtainMaterial) - offsetof(Components::Gym, floorMaterial) == (TrackGen::gymCollision - 1) * sizeof(Components::Handle<Components::Material>));
static Components::Handle<Components::Material>* GymMaterials(Components::Gym& g) { return &g.floorMaterial; }
static Components::Handle<Components::Material> GymMaterial(const Components::Gym& g, uint material)
{
    if (material >= TrackGen::gymCollision)
        return Components::Handle<Components::Material>{ entityInvalid };
    return (&g.floorMaterial)[material];
}

// Tiles of columns x rows cells: boards, bricks, blocks, panels. Drawn once per project into its
// source folder (Gym_<name>_Albedo.png / _Normal.png), where they can be edited or replaced.
struct GymPattern
{
    const char* name;
    float cellWidth, cellHeight;        // metres
    int columns, rows;
    float shift;                        // of every other row, in cells; < 0: a random one per row
    float gap, depth;                   // the joints, metres
    float3 color, color2, joint;        // cells range from color to color2
    int grainX, grainY;                 // noise cells across the tile
    float grain, bump;                  // how much it darkens, and its relief in metres
    bool tinted;                        // greyscale: the material gives the colour
    float folds = 0.0f;                 // turns the noise into this many winding ridges
    // wear
    float dirt = 0.0f;                  // grey-brown patches
    float foot = 0.0f;                  // grime rising from the bottom of the tile, where the wall meets the floor
    float streaks = 0.0f;               // running down
    float chips = 0.0f;                 // knocked off paint
    float scuffs = 0.0f;                // black marks per square metre
    int size = 1024;                    // pixels
    // cloth
    float lint = 0.0f;                  // white specks per square metre
    float creases = 0.0f;               // their height, metres
    int holes = 0;                      // around the rim of a disc that fills the tile
};
enum GymPatternId : uint { patternNone = 0, patternBoards, patternBricks, patternBlocks, patternPanels, patternWood, patternRock,
                            patternPlaster, patternStains, patternPaint, patternScuffs, patternWornWood,
                            patternCarpet, patternFelt, patternRope, patternDisc, patternCount };
static const GymPattern gymPatterns[patternCount] =
{
    {},
    { "Boards", 1.2f, 0.075f, 2, 16, -1.0f, 0.0016f, 0.0004f, float3(0.95f), float3(0.72f), float3(0.25f), 12, 192, 0.18f, 0.0f, true },
    { "Bricks", 0.23f, 0.077f, 8, 24, 0.5f, 0.010f, 0.004f, float3(0.40f, 0.125f, 0.065f), float3(0.23f, 0.068f, 0.04f), float3(0.42f, 0.38f, 0.33f), 128, 128, 0.30f, 0.0008f, false },
    { "Blocks", 0.4f, 0.2f, 4, 8, 0.5f, 0.010f, 0.003f, float3(0.97f), float3(0.94f), float3(0.84f), 64, 64, 0.03f, 0.0005f, true },
    { "Panels", 2.4f, 1.2f, 1, 2, 0.0f, 0.012f, 0.004f, float3(0.95f), float3(0.88f), float3(0.35f), 6, 6, 0.16f, 0.0f, true },
    { "Wood", 4.0f, 0.5f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 16, 48, 0.30f, 0.0f, true },
    { "Rock", 1.0f, 1.0f, 2, 2, 0.0f, 0.012f, 0.01f, float3(0.95f), float3(0.85f), float3(0.30f), 7, 7, 0.30f, 0.014f, true, 2.5f, 0.5f, 0.0f, 0.3f },
    { "Plaster", 4.0f, 3.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 40, 30, 0.04f, 0.0008f, true, 0.0f, 0.32f, 0.8f, 0.15f, 0.12f, 9.0f },
    { "Stains", 6.0f, 4.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 60, 40, 0.04f, 0.0005f, true, 0.0f, 0.28f, 0.0f, 0.5f, 0.05f, 0.4f },
    { "Paint", 3.0f, 3.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 48, 48, 0.08f, 0.0f, true, 0.0f, 0.55f, 0.0f, 0.2f, 0.35f, 14.0f },
    { "Scuffs", 8.0f, 8.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 80, 80, 0.06f, 0.0f, true, 0.0f, 0.45f, 0.0f, 0.0f, 0.0f, 9.0f, 2048 },
    { "WornWood", 4.0f, 0.5f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.95f), float3(0.95f), float3(0.95f), 16, 48, 0.35f, 0.0f, true, 0.0f, 0.6f, 0.0f, 0.0f, 0.3f, 14.0f },
    { "Carpet", 2.0f, 2.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.025f, 0.0245f, 0.024f), float3(0.025f, 0.0245f, 0.024f), float3(0.0f), 512, 512, 0.5f, 0.0004f, false, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 1.0f, 2048, 2.0f },
    { "Felt", 1.5f, 1.5f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.98f), float3(0.98f), float3(0.98f), 384, 384, 0.65f, 0.0003f, true, 0.0f, 0.35f, 0.0f, 0.0f, 0.0f, 5.0f, 1024, 3.0f, 0.006f },
    { "Rope", 1.0f, 0.25f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.98f), float3(0.98f), float3(0.98f), 16, 64, 0.45f, 0.0012f, true, 0.0f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 512 },
    { "Disc", 1.0f, 1.0f, 1, 1, 0.0f, 0.0f, 0.0f, float3(0.98f), float3(0.98f), float3(0.98f), 24, 24, 0.08f, 0.0f, true, 0.0f, 0.55f, 0.0f, 0.0f, 0.0f, 16.0f, 512, 0.0f, 0.0f, 12 },
};

// Short bent strokes, fading at both ends. 0..1 per pixel, wrapping around the tile. Lengths and widths in metres.
static std::vector<float> DrawGymStrokes(const GymPattern& p, float perSquareMetre, uint seed, float minLength, float maxLength, float minWidth, float maxWidth)
{
    using namespace TrackGen;
    const int size = p.size;
    const float width = p.columns * p.cellWidth, height = p.rows * p.cellHeight, pixel = std::max(width, height) / size;
    std::vector<float> marks((size_t)size * size, 0.0f);
    const int count = (int)(perSquareMetre * width * height);
    for (int i = 0; i < count; i++)
    {
        auto random = [&](uint n) { return Random01(i * 8 + n, seed); };
        V2 at = { width * random(0), height * random(1) };
        if (p.foot > 0.0f)
            at.y = 0.75f * height * random(1) * random(2);     // mostly low on a wall
        const float length = std::lerp(minLength, maxLength, random(3) * random(3)), thick = std::max(std::lerp(minWidth, maxWidth, random(4)), 0.7f * pixel);
        const float strength = 0.2f + 0.6f * random(5), bend = 3.0f * (random(6) - 0.5f);
        float angle = 2 * pi * random(7);
        const int steps = std::max(2, (int)(length / (0.5f * pixel)));
        for (int k = 0; k < steps; k++)
        {
            const float t = (k + 0.5f) / steps, ink = strength * sinf(pi * t);
            angle += bend / steps;
            at = at + V2{ cosf(angle), sinf(angle) } * (length / steps);
            const int x0 = (int)floorf((at.x - thick) / width * size), x1 = (int)ceilf((at.x + thick) / width * size);
            const int y0 = (int)floorf((at.y - thick) / height * size), y1 = (int)ceilf((at.y + thick) / height * size);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++)
                {
                    const V2 d = { (x + 0.5f) * width / size - at.x, (y + 0.5f) * height / size - at.y };
                    float& mark = marks[(size_t)((y % size + size) % size) * size + (x % size + size) % size];
                    mark = std::max(mark, ink * Clamp(1.5f - 1.5f * Length(d) / thick, 0.0f, 1.0f));
                }
        }
    }
    return marks;
}

// What dirt leaves of a pattern's colour at (u, v), v going up.
static float3 GymWear(const GymPattern& p, float u, float v)
{
    using namespace TrackGen;
    const float width = p.columns * p.cellWidth, height = p.rows * p.cellHeight;
    // cellX x cellY metres of noise, 0..1, a whole number of times in the tile
    auto noise = [&](float cellX, float cellY, uint seed, int octaves)
    {
        const int nx = std::max(2, (int)roundf(width / cellX)), ny = std::max(2, (int)roundf(height / cellY));
        float sum = 0.0f, total = 0.0f;
        for (int o = 0; o < octaves; o++)
        {
            const float amplitude = 1.0f / (1 << o);
            sum += amplitude * Noise({ u * (nx << o), v * (ny << o) }, seed + o, nx << o, ny << o);
            total += amplitude;
        }
        return 0.5f + 0.5f * sum / total;
    };
    auto step = [](float a, float b, float x) { x = Clamp((x - a) / (b - a), 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };

    const float patches = noise(0.7f, 0.7f, 300, 5);
    float grime = p.dirt * (0.55f * step(0.42f, 0.75f, patches) + 0.25f * step(0.55f, 0.8f, noise(0.05f, 0.05f, 310, 2)));
    if (p.foot > 0.0f)
    {
        const float z = v * height, reach = 0.12f + 0.5f * noise(0.5f, 10.0f, 320, 3);
        grime += p.foot * (0.75f * expf(-z / reach) + 0.22f * expf(-(z - 1.1f) * (z - 1.1f) / 0.3f) * step(0.35f, 0.7f, patches));   // and where hands and backs rub
    }
    if (p.streaks > 0.0f)
        grime += p.streaks * 0.6f * step(0.58f, 0.85f, noise(0.09f, 2.0f, 330, 2)) * noise(0.6f, 1.0f, 340, 2);
    grime = Clamp(grime, 0.0f, 0.9f);

    float3 kept = lerp(float3(1.0f), float3(0.30f, 0.25f, 0.18f), grime);
    if (p.chips > 0.0f)
        kept = lerp(kept, float3(0.32f, 0.30f, 0.28f), p.chips * step(0.77f, 0.80f, noise(0.06f, 0.06f, 350, 5) + 0.3f * (patches - 0.5f)));
    return kept;
}

static void DrawGymPattern(const GymPattern& p, const String& albedoPath, const String& normalPath)
{
    using namespace TrackGen;
    const int size = p.size;
    const float width = p.columns * p.cellWidth, height = p.rows * p.cellHeight;
    const std::vector<float> scuffs = DrawGymStrokes(p, p.scuffs, 77, 0.04f, 0.44f, 0.002f, 0.009f);      // rubber marks of shoes, balls and tyres
    const std::vector<float> lint = DrawGymStrokes(p, p.lint, 78, 0.003f, 0.02f, 0.0008f, 0.002f);
    std::vector<float> albedo(4 * size * size), normal(4 * size * size), relief(size * size);
    ParallelFor(size, [&](uint y)
    {
        for (int x = 0; x < size; x++)
        {
            float u = (x + 0.5f) / size, v = (y + 0.5f) / size;
            int row = (int)(v * p.rows);
            float shift = p.shift < 0.0f ? Random01(row, 11) : p.shift * (row % 2);
            float cx = u * p.columns + shift, cy = v * p.rows;
            int column = (int)cx % p.columns;
            uint cell = row * p.columns + column;
            float fx = cx - floorf(cx), fy = cy - floorf(cy);
            float edge = std::min(std::min(fx, 1.0f - fx) * p.cellWidth, std::min(fy, 1.0f - fy) * p.cellHeight);
            float inside = p.gap > 0.0f ? Clamp(edge / (0.5f * p.gap), 0.0f, 1.0f) : 1.0f;
            inside = inside * inside * (3.0f - 2.0f * inside);

            // two octaves that wrap around the tile, a different patch in every cell
            float noise = 0.0f;
            for (int o = 1; o <= 2; o++)
                noise += Noise({ u * p.grainX * o, v * p.grainY * o }, 40 + cell * 7 + o, p.grainX * o, p.grainY * o) / o;
            noise = Clamp(0.5f + 0.5f * noise, 0.0f, 1.0f);
            if (p.folds > 0.0f)
                noise = 0.5f - 0.5f * cosf(2 * pi * p.folds * noise);

            float3 c = lerp(p.color, p.color2, Random01(cell, 5)) * (1.0f - p.grain * noise);
            c = lerp(p.joint, c, inside);
            size_t i = (size_t)y * size + x;
            if (p.dirt > 0.0f)
                c = lerp(c * GymWear(p, u, v), float3(0.03f), scuffs[i]);
            c = lerp(c, float3(0.6f), lint[i]);
            if (p.holes > 0)
            {
                const float step = 2 * pi / p.holes, a = atan2f(v - 0.5f, u - 0.5f);
                const float nearest = roundf(a / step) * step;
                if (Length(V2{ u - 0.5f - 0.43f * cosf(nearest), v - 0.5f - 0.43f * sinf(nearest) }) < 0.018f)
                    c = float3(0.03f);
            }
            float rgb[3] = { (float)c.x, (float)c.y, (float)c.z };
            for (int k = 0; k < 3; k++)
                albedo[4 * i + k] = rgb[k] <= 0.0031308f ? 12.92f * rgb[k] : 1.055f * powf(rgb[k], 1.0f / 2.4f) - 0.055f;
            albedo[4 * i + 3] = 1.0f;
            relief[i] = p.depth * inside - p.bump * noise * inside + p.creases * powf(1.0f - fabsf(Noise({ u * 4, v * 3 }, 90, 4, 3)), 12.0f);
        }
    });
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
        {
            auto at = [&](int i, int j) { return relief[(size_t)((j + size) % size) * size + (i + size) % size]; };
            V3 n = Normalize(V3{ -(at(x + 1, y) - at(x - 1, y)) * size / (2 * width), -(at(x, y + 1) - at(x, y - 1)) * size / (2 * height), 1.0f });
            float rgba[4] = { 0.5f + 0.5f * n.x, 0.5f + 0.5f * n.y, 0.5f + 0.5f * n.z, 1.0f };
            memcpy(&normal[4 * ((size_t)y * size + x)], rgba, sizeof(rgba));
        }
    ImageWriter::WriteImage(albedoPath, size, size, albedo.data());
    ImageWriter::WriteImage(normalPath, size, size, normal.data());
    IOs::Log("Gym: drew {} and its normal map", albedoPath.c_str());
}

// The file of a pattern's texture, drawn if the project does not have it.
static String GymTextureFile(const GymPattern& p, bool normal)
{
    String albedoFile = std::format("Gym_{}_Albedo.png", p.name), normalFile = std::format("Gym_{}_Normal.png", p.name);
#ifndef SEED_DEPLOY     // a deployed game only has the Cache
    if (assetLibrary.FindInImportPath(albedoFile).empty() || assetLibrary.FindInImportPath(normalFile).empty())
        DrawGymPattern(p, assetLibrary.importPath + albedoFile, assetLibrary.importPath + normalFile);
#endif
    return normal ? normalFile : albedoFile;
}

// Lists the textures of every style in a .seed. A world only lists those of its own style, and
// Tools\CleanCache drops what no .seed lists: a deployed game could not change style.
static void SaveGymTextures()
{
#ifndef SEED_DEPLOY
    String seed = project.GeneratedDirAbs() + "GymTextures.seed";
    std::ifstream file(seed.c_str(), std::ios::binary);
    const std::string listed((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    file.close();
    if (listed.find(std::format("Gym_{}_Normal.png", gymPatterns[patternCount - 1].name)) != std::string::npos)
        return;     // up to the last pattern
    std::vector<EntityBase> textures;
    for (uint i = patternNone + 1; i < patternCount; i++)
        for (bool normal : { false, true })
            textures.push_back(assetLibrary.textureLoader.ImportByName(GymTextureFile(gymPatterns[i], normal)));
    world.SaveEntities(seed, textures);
    for (World::Entity texture : textures)
        if (texture.IsValid())
            texture.Release();
#endif
}

static Components::Handle<Components::Texture> GymTexture(const GymPattern& p, bool normal)
{
    String file = GymTextureFile(p, normal);
    for (World::Entity e : world.Query(Components::Texture::mask | Components::Name::mask))
        if (file == e.Get<Components::Name>().name)
            return Components::Handle<Components::Texture>{ e };
    return assetLibrary.textureLoader.ImportByName(file);
}

struct GymLook
{
    float3 color = float3(0.8f);
    float roughness = 0.5f;
    float coat = 0.0f;
    GymPatternId pattern = patternNone;
    float metalness = 0.0f;
    float luminance = 0.0f;     // nits
};

static Components::Material LookMaterial(const GymLook& look, Components::Handle<Components::Shader> shader)
{
    Components::Material m;
    m.shader = shader;
    m.baseColor = look.color;
    m.specularRoughness = look.roughness;
    m.baseMetalness = look.metalness;
    m.coatWeight = look.coat;
    m.coatRoughness = 0.12f;
    if (look.pattern != patternNone)
    {
        const GymPattern& pattern = gymPatterns[look.pattern];
        m.baseColorTexture = GymTexture(pattern, false);
        m.normalTexture = GymTexture(pattern, true);
        m.textureScale = float2(1.0f / (pattern.columns * pattern.cellWidth), 1.0f / (pattern.rows * pattern.cellHeight));
        if (m.baseColorTexture.IsValid() && !pattern.tinted)
            m.baseColor = float3(1.0f);
    }
    if (look.luminance > 0.0f)
    {
        m.emissionLuminance = look.luminance;
        m.emissionColor = look.color;
    }
    return m;
}

// Linear colours, in TrackGen::GymMaterial order: the school's, then what the other styles change.
static std::array<GymLook, TrackGen::gymCollision> GymLooks(uint style)
{
    using namespace TrackGen;
    std::array<GymLook, gymCollision> l;
    l[gymFloor] = { float3(0.055f, 0.23f, 0.165f), 0.34f, 0.25f };
    l[gymWall] = { float3(0.72f, 0.68f, 0.56f), 0.5f, 0.0f, patternBlocks };
    l[gymUpperWall] = { float3(0.83f, 0.82f, 0.78f), 0.6f, 0.0f, patternBlocks };
    l[gymCeiling] = { float3(0.72f, 0.73f, 0.73f), 0.5f };
    l[gymBeam] = { float3(0.75f, 0.76f, 0.77f), 0.45f };
    l[gymFrame] = { float3(0.05f, 0.055f, 0.06f), 0.4f };
    l[gymGlass] = { float3(0.55f, 0.75f, 0.70f), 0.05f };
    l[gymLineWhite] = { float3(0.85f), 0.45f };
    l[gymLineBlue] = { float3(0.85f, 0.55f, 0.04f), 0.45f };
    l[gymLineRed] = { float3(0.62f, 0.035f, 0.03f), 0.4f };
    l[gymLineBlack] = { float3(0.02f), 0.5f };
    l[gymZone] = { float3(0.035f, 0.10f, 0.21f), 0.3f, 0.4f };
    l[gymWood] = { float3(0.68f, 0.42f, 0.19f), 0.4f, 0.3f, patternWood };
    l[gymBoard] = { float3(0.82f, 0.82f, 0.80f), 0.35f };
    l[gymBoardGlass] = { float3(0.62f, 0.70f, 0.72f), 0.06f };
    l[gymMetal] = { float3(0.50f, 0.51f, 0.53f), 0.35f, 0.0f, patternNone, 1.0f };
    l[gymRing] = { float3(0.85f, 0.16f, 0.02f), 0.35f };
    l[gymDoor] = { float3(0.07f, 0.20f, 0.36f), 0.4f };
    l[gymNet] = { float3(0.8f, 0.8f, 0.78f), 0.9f };
    l[gymPad] = { float3(0.05f, 0.16f, 0.36f), 0.5f };
    l[gymRubber] = { float3(0.02f), 0.8f };
    l[gymLeather] = { float3(0.50f, 0.17f, 0.05f), 0.6f };
    // lamp luminances: about 950 lux on the floor whatever the lamps' area
    l[gymLight] = { float3(1.0f, 0.97f, 0.90f), 0.5f, 0.0f, patternNone, 0.0f, 33000.0f };
    l[gymExit] = { float3(0.02f, 0.55f, 0.16f), 0.5f, 0.0f, patternNone, 0.0f, 500.0f };
    l[gymLed] = { float3(1.0f, 0.12f, 0.02f), 0.5f, 0.0f, patternNone, 0.0f, 1500.0f };

    l[gymRock] = { float3(0.74f, 0.60f, 0.40f), 0.85f, 0.0f, patternRock };
    l[gymCurtain] = { float3(0.045f, 0.065f, 0.04f), 0.95f };

    if (style == gymTimber)
    {
        l[gymFloor] = { float3(0.66f, 0.39f, 0.18f), 0.28f, 0.5f, patternBoards };
        l[gymWall] = { float3(0.32f, 0.10f, 0.055f), 0.8f, 0.0f, patternBricks };
        l[gymUpperWall] = { float3(0.80f, 0.76f, 0.68f), 0.85f };
        l[gymCeiling] = { float3(0.66f, 0.41f, 0.19f), 0.6f, 0.0f, patternBoards };
        l[gymBeam] = { float3(0.62f, 0.35f, 0.14f), 0.5f, 0.15f, patternWood };
        l[gymFrame] = { float3(0.03f, 0.07f, 0.05f), 0.4f };
        l[gymLineBlue] = { float3(0.04f, 0.17f, 0.55f), 0.45f };
        l[gymDoor] = { float3(0.42f, 0.21f, 0.08f), 0.4f, 0.4f, patternWood };
        l[gymPad] = { float3(0.30f, 0.05f, 0.04f), 0.5f };
        l[gymLight].luminance = 54000.0f;
    }
    if (style == gymArena)
    {
        l[gymFloor] = { float3(0.60f, 0.41f, 0.235f), 0.25f, 0.5f, patternBoards };
        l[gymWall] = { float3(0.05f, 0.05f, 0.055f), 0.7f };
        l[gymUpperWall] = { float3(0.66f, 0.67f, 0.68f), 0.75f, 0.0f, patternPanels };
        l[gymCeiling] = { float3(0.10f, 0.105f, 0.11f), 0.6f };
        l[gymBeam] = { float3(0.05f, 0.055f, 0.06f), 0.5f };
        l[gymWood] = { float3(0.66f, 0.43f, 0.23f), 0.5f, 0.0f, patternWood };
        l[gymLineWhite] = { float3(0.85f, 0.55f, 0.04f), 0.45f };
        l[gymLineBlue] = { float3(0.85f), 0.45f };
        l[gymDoor] = { float3(0.12f, 0.13f, 0.14f), 0.4f };
        l[gymPad] = { float3(0.03f, 0.10f, 0.24f), 0.5f };
        l[gymLight].color = float3(0.93f, 0.97f, 1.0f);
        l[gymLight].luminance = 17000.0f;
    }
    if (style == gymClub)
    {
        l[gymFloor] = { float3(0.20f, 0.40f, 0.15f), 0.38f, 0.15f, patternScuffs };
        l[gymWall] = { float3(0.82f, 0.77f, 0.67f), 0.85f, 0.0f, patternPlaster };
        l[gymUpperWall] = { float3(0.82f, 0.75f, 0.63f), 0.8f, 0.0f, patternStains };
        l[gymCeiling] = { float3(0.78f, 0.76f, 0.71f), 0.6f, 0.0f, patternStains };
        l[gymBeam] = { float3(0.015f, 0.03f, 0.10f), 0.55f, 0.0f, patternPaint };
        l[gymFrame] = { float3(0.014f, 0.026f, 0.08f), 0.5f, 0.0f, patternPaint };
        l[gymLineWhite] = l[gymLineBlack] = { float3(0.85f), 0.5f, 0.0f, patternPaint };
        l[gymLineBlue] = { float3(0.85f, 0.55f, 0.04f), 0.5f, 0.0f, patternPaint };
        l[gymLineRed] = { float3(0.62f, 0.035f, 0.03f), 0.5f, 0.0f, patternPaint };
        l[gymRing] = { float3(0.75f, 0.13f, 0.02f), 0.5f, 0.0f, patternPaint };
        l[gymZone] = { float3(0.11f, 0.045f, 0.028f), 0.7f, 0.0f, patternPaint };
        l[gymWood] = { float3(0.78f, 0.52f, 0.21f), 0.5f, 0.1f, patternWornWood };
        l[gymBoard] = { float3(0.86f, 0.84f, 0.78f), 0.5f, 0.0f, patternPaint };
        l[gymMetal] = { float3(0.52f, 0.51f, 0.50f), 0.5f, 0.0f, patternPaint, 1.0f };
        l[gymDoor] = { float3(0.025f, 0.12f, 0.38f), 0.5f, 0.0f, patternPaint };
        l[gymPad] = { float3(0.02f, 0.14f, 0.46f), 0.6f, 0.0f, patternPaint };
        l[gymLight] = { float3(1.0f, 0.95f, 0.84f), 0.5f, 0.0f, patternNone, 0.0f, 17000.0f };
    }
    return l;
}

// Whether MakeGymMaterials has work: another style, or a gym from before the last materials existed.
static bool NeedsGymMaterials(Components::Gym& g) { return g.materialStyle != g.style || !g.curtainMaterial.IsValid(); }

// Gives the gym the materials of its style: written over the ones it has, unless another gym uses them too.
// In the same style only the missing ones are made.
static void MakeGymMaterials(World::Entity gymEnt)
{
    using Handle = Components::Handle<Components::Material>;
    Handle slots[TrackGen::gymCollision];
    std::copy_n(GymMaterials(gymEnt.Get<Components::Gym>()), TrackGen::gymCollision, slots);
    const uint style = gymEnt.Get<Components::Gym>().style;
    const bool restyle = gymEnt.Get<Components::Gym>().materialStyle != style;

    Components::Handle<Components::Shader> shader{ entityInvalid };
    for (Handle& slot : slots)
    {
        if (!slot.IsValid())
            continue;
        shader = slot.Get().shader;
        if (!restyle)
            continue;
        for (World::Entity other : world.Query(Components::Gym::mask))
            if (!(other == gymEnt))
                for (uint i = 0; i < TrackGen::gymCollision; i++)
                    if (World::Entity(GymMaterials(other.Get<Components::Gym>())[i]) == World::Entity(slot))
                    {
                        slot = Handle{ entityInvalid };
                        break;
                    }
    }
    if (!shader.IsValid())
        shader = MakeDefaultMeshShader();

    const auto looks = GymLooks(style);
    for (uint i = 0; i < TrackGen::gymCollision; i++)
    {
        if (!restyle && slots[i].IsValid())
            continue;
        const GymLook& look = looks[i];
        if (!slots[i].IsValid())
            slots[i] = MakeTrackMaterial(std::format("Gym {}", TrackGen::gymMaterialNames[i]).c_str(), shader, look.color, look.roughness, look.metalness);

        Components::Material m = LookMaterial(look, shader);
        if (i == TrackGen::gymGlass)
        {
            m.geometryOpacity = 0.3f;
            m.geometryThinWalled = true;
            m.transmissionWeight = 1.0f;
        }
        // out of the ray tracing scene: the sun goes through the glass, and strings are too thin to matter
        m.noRayTracing = i == TrackGen::gymGlass || i == TrackGen::gymNet;
        slots[i].Get() = m;
    }

    Components::Gym& g = gymEnt.Get<Components::Gym>();
    std::copy_n(slots, TrackGen::gymCollision, GymMaterials(g));
    g.materialStyle = style;
}

// The windows and equipment each style usually has. The free floor stays where it is: the hall gets
// wider on the stand's side when there is one, and narrower when it goes.
static void SetGymStyle(World::Entity gymEnt, uint style)
{
    auto& g = gymEnt.Get<Components::Gym>();
    const uint rows = g.standRows;
    const bool club = style == TrackGen::gymClub;
    g.style = style;
    g.windowSide = club ? 2 : 0;
    g.windowBottom = style == TrackGen::gymSchool ? 4.6f : club ? 3.9f : 3.6f;
    g.windowTop = style == TrackGen::gymTimber ? 5.7f : club ? 6.7f : 6.0f;
    g.paneWidth = style == TrackGen::gymSchool ? 2.0f : style == TrackGen::gymTimber ? 1.0f : club ? 1.3f : 1.75f;
    g.wallBars = style != TrackGen::gymArena;
    g.storage = style == TrackGen::gymSchool || style == TrackGen::gymTimber;
    g.hoops = g.wallPads = !club;
    g.climbingWall = g.crashMats = g.curtains = club;
    g.radiators = style == TrackGen::gymSchool;
    g.ropes = style == TrackGen::gymTimber;
    g.scoreboard = style != TrackGen::gymTimber;
    g.standRows = style == TrackGen::gymArena ? 3 : 0;
    if (g.standRows == rows)
        return;
    const float added = ((float)g.standRows - (float)rows) * TrackGen::standRowDepth;
    g.width += added;
    auto& tr = gymEnt.Get<Components::Transform>();
    tr.position = float3(mul(float4(0.0f, 0.0f, -0.5f * added, 1.0f), ComputeWorldMatrix(gymEnt)).xyz);
    tr.version++;
    gymEnt.Get<Components::State>().flags |= Components::State::Flags::instanceDirty;
}

// A new gym. The builder makes its materials.
static World::Entity MakeGym(uint style)
{
    World::Entity ent;
    ent.Make(Components::Gym::mask | Components::Transform::mask, "Gym");
    auto& tr = ent.Get<Components::Transform>();
    tr.position = float3(0.0f, 0.0f, 0.0f);
    tr.rotation = quaternion::identity();
    tr.scale = float3(1.0f, 1.0f, 1.0f);
    tr.version = 0;
    ent.Get<Components::Gym>() = Components::Gym{};
    SetGymStyle(ent, style);
    return ent;
}
