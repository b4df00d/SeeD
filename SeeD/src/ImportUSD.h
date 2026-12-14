#pragma once

// USD (.usd .usda .usdc .usdz) into an ImportedScene, on LightUSD's core (Third\LightUSD-1.0.0):
// transforms, meshes (GeomSubsets for per-face materials), materials (MaterialX OpenPBR, else
// UsdPreviewSurface), sphere / distant lights and cameras. Other prims, and guide / proxy /
// invisible ones, are skipped.
// USD is right-handed with V up, like glTF: SeeD's conventions come from the same mirror along Z
// that assimp's MakeLeftHanded + FlipWindingOrder + FlipUVs apply, plus a root rotation for Z-up.
namespace ImportUSD
{
    namespace usd = lightusd::next;

    inline bool Handles(String path)
    {
        String ext = String(std::filesystem::path((std::string)path).extension().string()).ToLower();
        return ext == ".usd" || ext == ".usda" || ext == ".usdc" || ext == ".usdz";
    }

    // "/Looks/Mat/Shader.outputs:surface" -> "/Looks/Mat/Shader"
    inline std::string PrimPath(const std::string& path)
    {
        size_t dot = path.find('.', path.find_last_of('/') + 1);
        return dot == std::string::npos ? path : path.substr(0, dot);
    }

    // A mesh attribute, possibly indexed, spread over the faces as its interpolation says.
    struct Primvar
    {
        std::vector<float> values;
        std::vector<int> indices;
        std::string interpolation;
        uint width = 1;               // floats per element

        // The element of a face corner: corner counts across all faces, point is its point index.
        const float* At(uint face, uint corner, uint point) const
        {
            uint element = interpolation == "faceVarying" ? corner
                         : interpolation == "uniform" ? face
                         : interpolation == "constant" ? 0
                         : point;     // vertex, varying
            if (!indices.empty())
                element = element < indices.size() ? (uint)indices[element] : UINT_MAX;
            return (uint64_t)(element + 1) * width <= values.size() ? &values[element * width] : nullptr;
        }
    };

    inline Primvar ReadPrimvar(const usd::UsdPrim& prim, const std::string& name, uint width, const char* defaultInterpolation)
    {
        Primvar p;
        p.width = width;
        if (const usd::Value* v = prim.GetPropertyValueOrEarliestTimeSample(name))
        {
            auto a = v->as_float_array();
            p.values.assign(a.begin(), a.end());
        }
        if (const usd::Value* v = prim.GetPropertyValueOrEarliestTimeSample(name + ":indices"))
        {
            auto a = v->as_int_array();
            p.indices.assign(a.begin(), a.end());
        }
        const usd::PropMeta* meta = prim.GetPropertyMeta(name);
        p.interpolation = meta && !meta->interpolation.empty() ? meta->interpolation : defaultInterpolation;
        return p;
    }

    inline std::vector<int> ReadInts(const usd::UsdPrim& prim, const std::string& name)
    {
        std::vector<int> out;
        if (const usd::Value* v = prim.GetPropertyValueOrEarliestTimeSample(name))
        {
            auto a = v->as_int_array();
            out.assign(a.begin(), a.end());
        }
        return out;
    }

    // "specularRoughness" -> "specular_roughness": a Components::Material field as an OpenPBR input
    inline std::string SnakeCase(const char* name)
    {
        std::string out;
        for (const char* c = name; *c; c++)
        {
            if (isupper((unsigned char)*c))
                out += '_';
            out += (char)tolower((unsigned char)*c);
        }
        return out;
    }

    // m: a USD row-major matrix (rows: the transformed X, Y, Z axes, then the translation).
    // Mirroring along Z on both sides negates the Z of the X and Y rows and of the translation,
    // and the X and Y of the Z row.
    inline void SetTransform(ImportedScene::Node& node, const float* m)
    {
        float3 x = float3(m[0], m[1], -m[2]);
        float3 y = float3(m[4], m[5], -m[6]);
        float3 z = float3(-m[8], -m[9], m[10]);
        float sx = length(x);
        float sy = length(y);
        float sz = length(z);
        if ((float)dot(cross(x, y), z) < 0.0f)
            sx = -sx;   // a mirrored node
        node.position = float3(m[12], m[13], -m[14]);
        node.scale = float3(sx, sy, sz);
        node.rotation = MatrixToQuaternion(float3x3(x / sx, y / sy, z / sz));
    }

    // What a file multiplies each texture slot by (UsdUVTexture scale, MaterialX multiply): the
    // slot's factor in SeeD, 1 when the file says nothing
    struct TextureFactors
    {
        float3 slot[ImportedScene::textureSlotCount];
        TextureFactors() { std::fill(slot, slot + ImportedScene::textureSlotCount, float3(1, 1, 1)); }
    };

    class Reader
    {
        const usd::Stage& stage;
        usd::AttributeEval eval;
        ImportedScene& out;
        float metersPerUnit = 1.0f;
        uint notRendered = 0;                                    // guide, proxy or invisible subtrees skipped
        std::unordered_map<std::string, uint> materialIndex;    // material prim path ("" = none) -> out.materials

    public:
        Reader(const usd::Stage& stage, ImportedScene& out) : stage(stage), eval(&stage), out(out) {}

        void Read(String fileName)
        {
            metersPerUnit = (float)stage.GetMetersPerUnit();
            bool zUp = stage.GetUpAxis() == "Z";
            IOs::Log("  up axis {}, {} m per unit", zUp ? "Z" : "Y", metersPerUnit);

            // The root turns a Z-up stage to Y-up and scales its units to metres.
            float u = metersPerUnit;
            float root[16] = { u, 0, 0, 0,  0, u, 0, 0,  0, 0, u, 0,  0, 0, 0, 1 };
            if (zUp)
            {
                float zToY[16] = { u, 0, 0, 0,  0, 0, -u, 0,  0, u, 0, 0,  0, 0, 0, 1 };
                std::copy(zToY, zToY + 16, root);
            }
            ImportedScene::Node node;
            node.name = fileName;
            SetTransform(node, root);
            out.nodes.push_back(node);

            for (const usd::UsdPrim& prim : stage.GetRootPrims())
                ReadPrim(prim, 0);

            IOs::Log("  nodes {}, meshes {}, materials {}, lights {}, cameras {}, {} guide/proxy/invisible prims skipped", (uint)out.nodes.size(),
                     (uint)out.meshes.size(), (uint)out.materials.size(), (uint)out.lights.size(), (uint)out.cameras.size(), notRendered);
        }

    private:
        // A node per prim that holds geometry, a light or a camera, or has one below it.
        // Returns whether the prim made a node.
        bool ReadPrim(const usd::UsdPrim& prim, uint parent)
        {
            const std::string& type = prim.GetTypeName();
            if (!prim.IsActive() || type == "Material" || type == "Shader" || type == "NodeGraph" || type == "GeomSubset")
                return false;
            if (!Rendered(prim))
            {
                notRendered++;
                return false;
            }

            uint index = (uint)out.nodes.size();
            ImportedScene::Node node;
            node.name = prim.GetName();
            node.parent = (int)parent;
            float local[16];
            usd::ComputeLocalTransform(prim, local);
            SetTransform(node, local);
            out.nodes.push_back(node);

            bool content = true;
            if (type == "Mesh")
                ReadMesh(prim, index);
            else if (type == "SphereLight" || type == "DistantLight")
                ReadLight(prim, index);
            else if (type == "Camera")
                ReadCamera(prim, index);
            else
                content = false;
#ifdef _DEBUG
            if (!content && type != "Xform" && type != "Scope" && !type.empty())
                IOs::Log("  {}: {} prims are not imported", prim.GetPath().str().c_str(), type.c_str());
#endif

            bool kept = content;
            for (const usd::UsdPrim& child : prim.GetChildren())
                kept |= ReadPrim(child, index);

            if (!kept)
                out.nodes.pop_back();   // nothing below it was kept either, so it is the last node
            return kept;
        }

        // What a renderer draws: guide (annotations, collision, triggers, volumes) and proxy
        // (stand-ins for the render geometry) purposes are not, nor invisible prims. Both
        // inherit, so the prim's whole subtree goes with it.
        bool Rendered(const usd::UsdPrim& prim)
        {
            std::string purpose = eval.EvalToken(prim, "purpose").value_or("default");
            return purpose != "guide" && purpose != "proxy" && eval.EvalToken(prim, "visibility").value_or("inherited") != "invisible";
        }

        // The material bound to a prim (or inherited from its ancestors), read on first use.
        uint MaterialOf(const usd::UsdPrim& prim)
        {
            std::string path = usd::GetInheritedBoundMaterialPath(stage, prim.GetPath().str());
            auto it = materialIndex.find(path);
            if (it != materialIndex.end())
                return it->second;

            ImportedScene::Material material;
            material.name = path.empty() ? "default" : path.substr(path.find_last_of('/') + 1);
            TextureFactors factors;
            if (!path.empty())
            {
                usd::UsdPrim materialPrim = stage.GetPrimAtPath(path);
                ReadPreviewSurface(materialPrim, material, factors);
                ReadOpenPBR(materialPrim, material, factors);
            }
            TexturesMultiply(material, factors);

            uint index = (uint)out.materials.size();
            out.materials.push_back(material);
            materialIndex[path] = index;
            return index;
        }

        // The image file a UsdUVTexture connected to `connection` reads, "" when not connected,
        // and the scale it multiplies the texture by.
        String TextureFile(const std::string& connection, float3& factor)
        {
            if (connection.empty())
                return String("");
            usd::UVTextureData texture;
            usd::UsdPrim shader = stage.GetPrimAtPath(PrimPath(connection));
            if (!usd::IsUVTexture(shader) || !usd::GetUVTextureData(stage, shader, &texture))
                return String("");
            factor = float3(texture.scale[0], texture.scale[1], texture.scale[2]);
            return String(texture.file);
        }

        // The scale of the UsdTransform2d a UsdUVTexture connected to `connection` reads its st through
        void ReadTextureScale(const std::string& connection, Components::Material& m)
        {
            if (connection.empty())
                return;
            usd::UsdPrim transform = Upstream(stage.GetPrimAtPath(PrimPath(connection)), "inputs:st");
            float scale[2];
            if (transform.IsValid() && eval.EvalToken(transform, "info:id").value_or("") == "UsdTransform2d"
                && eval.EvalFloat2(transform, "inputs:scale", scale))
                m.textureScale = float2(scale[0], scale[1]);
        }

        // UsdPreviewSurface -> OpenPBR, the same way the glTF path maps metallic-roughness.
        void ReadPreviewSurface(const usd::UsdPrim& materialPrim, ImportedScene::Material& material, TextureFactors& factors)
        {
            usd::UsdPrim shader = stage.GetPrimAtPath(PrimPath(usd::GetSurfaceShader(stage, materialPrim)));
            usd::PreviewSurfaceData s;
            if (!usd::IsPreviewSurface(shader) || !usd::GetPreviewSurfaceData(stage, shader, &s))
            {
                IOs::Log("  material '{}': no UsdPreviewSurface, using defaults", material.name.c_str());
                return;
            }

            Components::Material& m = material.values;
            m.baseColor = float3(s.diffuse_color[0], s.diffuse_color[1], s.diffuse_color[2]);
            m.baseMetalness = s.metallic;
            m.specularRoughness = s.roughness;
            m.specularIor = s.ior;

            // Blender's (5.4 Principled = OpenPBR) coat has no darkening, like the glTF path
            m.coatWeight = s.clearcoat;
            m.coatRoughness = s.clearcoat_roughness;
            if (m.coatWeight > 0.0f)
                m.coatIor = 1.5f;
            m.coatDarkening = 0.0f;

            // emissiveColor is radiance in SeeD's (Blender's) units, which OpenPBRNitsToRadiance maps from 683 nits
            if (s.emissive_color[0] > 0.0f || s.emissive_color[1] > 0.0f || s.emissive_color[2] > 0.0f)
            {
                m.emissionColor = float3(s.emissive_color[0], s.emissive_color[1], s.emissive_color[2]);
                m.emissionLuminance = 683.0f;
            }

            // With opacityThreshold, opacity is a cutout mask (the base color alpha). Without it, the spec
            // makes a surface below 1 translucent, refracting with its ior: Blender writes Principled
            // transmission that way. Like the glTF path, the base colour tints it and it is solid.
            if (s.opacity_threshold > 0.0f)
                m.alphaCutoff = s.opacity_threshold;
            else if (s.opacity < 1.0f)
            {
                m.transmissionWeight = 1.0f - s.opacity;
                m.transmissionColor = m.baseColor;
            }
            material.alphaTested = m.alphaCutoff != 0.0f;
            m.doubleSided = m.alphaCutoff != 0.0f;

            float3 unused;  // a normal map's scale and bias decode it, they are no factor
            material.textures[ImportedScene::baseColor] = TextureFile(s.diffuse_texture, factors.slot[ImportedScene::baseColor]);
            material.textures[ImportedScene::specularRoughness] = TextureFile(s.roughness_texture, factors.slot[ImportedScene::specularRoughness]);
            material.textures[ImportedScene::baseMetalness] = TextureFile(s.metallic_texture, factors.slot[ImportedScene::baseMetalness]);
            material.textures[ImportedScene::normal] = TextureFile(s.normal_texture, unused);
            material.textures[ImportedScene::emission] = TextureFile(s.emissive_texture, factors.slot[ImportedScene::emission]);
            ReadTextureScale(s.diffuse_texture, m);
        }

        // The shader a connected input reads from, through NodeGraph outputs; an invalid prim when
        // the input is not connected.
        usd::UsdPrim Upstream(usd::UsdPrim prim, std::string input)
        {
            while (eval.HasConnection(prim, input))
            {
                std::string target = eval.GetConnectionPath(prim, input);
                prim = stage.GetPrimAtPath(PrimPath(target));
                if (prim.GetTypeName() != "NodeGraph")
                    return prim;
                input = target.substr(PrimPath(target).size() + 1);   // the NodeGraph's output
            }
            return usd::UsdPrim();
        }

        // The image node at the end of an input's MaterialX graph: Blender puts converts, channel
        // extracts and the normal map between the image and the shader, each reading "in". A
        // multiply reads the image in "in1" and its constant "in2" becomes the factor.
        // Invalid when the input is not an image (unconnected, or procedural).
        usd::UsdPrim ImageNode(const usd::UsdPrim& shader, const std::string& input, float3& factor)
        {
            usd::UsdPrim node = Upstream(shader, input);
            for (int depth = 0; depth < 8 && node.IsValid(); depth++)
            {
                std::string id = eval.EvalToken(node, "info:id").value_or("");
                if (id.rfind("ND_image_", 0) == 0)
                    return node;
                if (id.rfind("ND_multiply_", 0) == 0)
                {
                    float v[3];
                    if (eval.EvalFloat3(node, "inputs:in2", v))
                        factor *= float3(v[0], v[1], v[2]);
                    else if (eval.EvalFloat(node, "inputs:in2"))
                        factor *= *eval.EvalFloat(node, "inputs:in2");
                    node = Upstream(node, "inputs:in1");
                }
                else
                    node = Upstream(node, "inputs:in");
            }
            return usd::UsdPrim();
        }

        // The MaterialX OpenPBR shader Blender writes next to the UsdPreviewSurface (outputs:mtlx:surface,
        // its export option "MaterialX"). Its inputs are Components::Material's fields in snake_case,
        // so the reflection table maps them. An input connected to anything but an image (procedural)
        // keeps the UsdPreviewSurface value.
        void ReadOpenPBR(const usd::UsdPrim& materialPrim, ImportedScene::Material& material, TextureFactors& factors)
        {
            usd::UsdPrim shader = Upstream(materialPrim, "outputs:mtlx:surface");
            if (!shader.IsValid() || eval.EvalToken(shader, "info:id").value_or("") != "ND_open_pbr_surface_surfaceshader")
                return;

            Components::Material& m = material.values;
            char* fields = (char*)&m;
            InitKnownComponents();
            const ComponentInfo& info = *std::find_if(knownComponents.begin(), knownComponents.end(),
                                                      [](const ComponentInfo& c) { return c.name == "Material"; });
            for (const MemberInfo& field : info.members)
            {
                std::string input = "inputs:" + SnakeCase(field.name.c_str());
                if (eval.HasConnection(shader, input))
                    continue;
                float v[3];
                if (field.dataType == PropertyTypes::_float && eval.EvalFloat(shader, input))
                    *(float*)(fields + field.offset) = *eval.EvalFloat(shader, input);
                else if (field.dataType == PropertyTypes::_float3 && eval.EvalFloat3(shader, input, v))
                    *(float3*)(fields + field.offset) = float3(v[0], v[1], v[2]);
                else if (field.dataType == PropertyTypes::_bool && eval.EvalBool(shader, input))
                    *(bool*)(fields + field.offset) = *eval.EvalBool(shader, input);
            }

            // Blender writes its Emission Strength, a radiance, where OpenPBR wants nits
            m.emissionLuminance *= 683.0f;
            // Blender leaves coat_darkening unauthored but does not darken, like the glTF path
            if (!eval.EvalFloat(shader, "inputs:coat_darkening"))
                m.coatDarkening = 0.0f;

            // Opacity becomes a cutout, as on the assimp path: at that value, or at 0.5 for an alpha texture
            bool alphaTexture = eval.HasConnection(shader, "inputs:geometry_opacity");
            if (m.geometryOpacity < 0.99f)
                m.alphaCutoff = m.geometryOpacity;
            else if (alphaTexture)
                m.alphaCutoff = 0.5f;
            m.geometryOpacity = 1.0f;
            material.alphaTested = m.alphaCutoff != 0.0f;
            m.doubleSided = m.alphaCutoff != 0.0f;

            const char* slotInputs[ImportedScene::textureSlotCount] = { "inputs:base_color", "inputs:specular_roughness",
                "inputs:base_metalness", "inputs:geometry_normal", "inputs:emission_color", "inputs:coat_weight", "inputs:coat_color",
                "inputs:coat_roughness", "inputs:fuzz_weight", "inputs:fuzz_color", "inputs:fuzz_roughness" };
            for (uint slot = 0; slot < ImportedScene::textureSlotCount; slot++)
            {
                float3 factor = float3(1, 1, 1);
                usd::UsdPrim image = ImageNode(shader, slotInputs[slot], factor);
                if (image.IsValid())
                {
                    material.textures[slot] = String(eval.EvalAssetPath(image, "inputs:file").value_or("").c_str());
                    factors.slot[slot] = factor;
                    float tiling[2];
                    if (slot == ImportedScene::baseColor && eval.EvalFloat2(image, "inputs:uvtiling", tiling))
                        m.textureScale = float2(tiling[0], tiling[1]);
                }
#ifdef _DEBUG
                else if (eval.HasConnection(shader, slotInputs[slot]))
                    IOs::Log("  material '{}': {} is procedural, keeps its UsdPreviewSurface value", material.name.c_str(), slotInputs[slot]);
#endif
            }
            usd::UsdPrim normalMap = Upstream(shader, "inputs:geometry_normal");
            if (normalMap.IsValid() && eval.EvalToken(normalMap, "info:id").value_or("") == "ND_normalmap_float")
                m.normalScale = eval.EvalOr(normalMap, "inputs:scale", 1.0f);
        }

        // A textured input's value is ignored (USD and MaterialX): its factor is what the file
        // multiplies the texture by
        static void TexturesMultiply(ImportedScene::Material& material, const TextureFactors& factors)
        {
            Components::Material& m = material.values;
            auto textured = [&](ImportedScene::TextureSlot slot) { return material.textures[slot].size() > 0; };
            auto f = [&](ImportedScene::TextureSlot slot) { return factors.slot[slot]; };
            if (textured(ImportedScene::baseColor)) m.baseColor = f(ImportedScene::baseColor);
            if (textured(ImportedScene::specularRoughness)) m.specularRoughness = f(ImportedScene::specularRoughness).x;
            if (textured(ImportedScene::baseMetalness)) m.baseMetalness = f(ImportedScene::baseMetalness).x;
            if (textured(ImportedScene::emission)) { m.emissionColor = f(ImportedScene::emission); m.emissionLuminance = 683.0f; }
            if (textured(ImportedScene::coatWeight)) m.coatWeight = f(ImportedScene::coatWeight).x;
            if (textured(ImportedScene::coatColor)) m.coatColor = f(ImportedScene::coatColor);
            if (textured(ImportedScene::coatRoughness)) m.coatRoughness = f(ImportedScene::coatRoughness).x;
            if (textured(ImportedScene::fuzzWeight)) m.fuzzWeight = f(ImportedScene::fuzzWeight).x;
            if (textured(ImportedScene::fuzzColor)) m.fuzzColor = f(ImportedScene::fuzzColor);
            if (textured(ImportedScene::fuzzRoughness)) m.fuzzRoughness = f(ImportedScene::fuzzRoughness).x;
        }

        // A USD mesh is polygons whose attributes may live per point, face or face corner. It becomes
        // one ImportedScene mesh per material (GeomSubsets), fan-triangulated, one vertex per corner.
        void ReadMesh(const usd::UsdPrim& prim, uint nodeIndex)
        {
            std::vector<int> counts = ReadInts(prim, "faceVertexCounts");
            std::vector<int> corners = ReadInts(prim, "faceVertexIndices");
            Primvar points = ReadPrimvar(prim, "points", 3, "vertex");
            Primvar normals = ReadPrimvar(prim, "primvars:normals", 3, "vertex");
            if (normals.values.empty())
                normals = ReadPrimvar(prim, "normals", 3, "vertex");
            Primvar uvs = ReadPrimvar(prim, "primvars:st", 2, "constant");
            bool leftHanded = eval.EvalToken(prim, "orientation").value_or("rightHanded") == "leftHanded";
            bool doubleSided = eval.EvalBool(prim, "doubleSided").value_or(false);
#ifdef _DEBUG
            if (eval.EvalToken(prim, "subdivisionScheme").value_or("catmullClark") != "none")
                IOs::Log("  {}: subdivision surface, imported as its control cage", prim.GetPath().str().c_str());
#endif

            std::vector<uint> faceStart(counts.size() + 1, 0);
            for (uint f = 0; f < counts.size(); f++)
                faceStart[f + 1] = faceStart[f] + (uint)std::max(counts[f], 0);
            if (faceStart.back() > corners.size())
            {
                IOs::Log("  {}: faceVertexCounts asks for {} corners, faceVertexIndices has {}: skipped",
                         prim.GetPath().str().c_str(), faceStart.back(), (uint)corners.size());
                return;
            }

            std::vector<uint> faceMaterial(counts.size(), MaterialOf(prim));
            for (const usd::UsdPrim& child : prim.GetChildren())
                if (child.GetTypeName() == "GeomSubset" && eval.EvalToken(child, "familyName").value_or("") == "materialBind")
                {
                    uint material = MaterialOf(child);
                    for (int f : ReadInts(child, "indices"))
                        if (f >= 0 && f < (int)faceMaterial.size())
                            faceMaterial[f] = material;
                }

            std::vector<uint> materials;    // in order of first use
            for (uint material : faceMaterial)
                if (std::find(materials.begin(), materials.end(), material) == materials.end())
                    materials.push_back(material);

            for (uint material : materials)
            {
                if (doubleSided)
                    out.materials[material].values.doubleSided = true;

                ImportedScene::Mesh mesh;
                mesh.name = materials.size() == 1 ? prim.GetPath().str() : prim.GetPath().str() + ":" + out.materials[material].name;
                mesh.material = material;
                auto& vertices = mesh.geometry.vertices;
                for (uint f = 0; f < counts.size(); f++)
                    if (faceMaterial[f] == material)
                        AddFace(f, faceStart[f], counts[f], corners, points, normals, uvs, !leftHanded, vertices);
                mesh.geometry.indices.resize(vertices.size());
                std::iota(mesh.geometry.indices.begin(), mesh.geometry.indices.end(), 0u);  // MeshLoader::Process welds them

                out.nodes[nodeIndex].meshes.push_back((uint)out.meshes.size());
                out.meshes.push_back(std::move(mesh));
            }
        }

        // Appends a face as a triangle fan of corners, in SeeD's space. The mirror along Z turns
        // USD's counter-clockwise front faces (orientation rightHanded) into SeeD's clockwise ones.
        static void AddFace(uint face, uint start, int count, const std::vector<int>& corners, const Primvar& points,
                            const Primvar& normals, const Primvar& uvs, bool reverse, std::vector<Vertex>& out)
        {
            if (count < 3)
                return;
            std::vector<Vertex> v(count);
            for (int i = 0; i < count; i++)
            {
                uint corner = start + i;
                uint point = (uint)corners[corner];
                if (const float* p = points.At(face, corner, point))
                    v[i].px = p[0], v[i].py = p[1], v[i].pz = p[2];
                if (const float* n = normals.At(face, corner, point))
                    v[i].nx = n[0], v[i].ny = n[1], v[i].nz = n[2];
                if (const float* t = uvs.At(face, corner, point))
                    v[i].u = t[0], v[i].v = t[1];
            }

            if (normals.values.empty())
            {
                // flat, from the first triangle (counter-clockwise in USD's right-handed space)
                float3 p0 = float3(v[0].px, v[0].py, v[0].pz);
                float3 n = normalize(cross(float3(v[1].px, v[1].py, v[1].pz) - p0, float3(v[2].px, v[2].py, v[2].pz) - p0));
                if (!reverse)
                    n = -n;
                for (Vertex& c : v)
                    c.nx = n.x, c.ny = n.y, c.nz = n.z;
            }

            for (Vertex& c : v)
            {
                c.pz = -c.pz;
                c.nz = -c.nz;
                c.v = 1.0f - c.v;
            }

            for (int i = 1; i + 1 < count; i++)
            {
                out.push_back(v[0]);
                out.push_back(v[reverse ? i + 1 : i]);
                out.push_back(v[reverse ? i : i + 1]);
            }
        }

        void ReadLight(const usd::UsdPrim& prim, uint nodeIndex)
        {
            usd::LightData data;
            usd::GetLightData(stage, prim, &data);
            float intensity = data.intensity * exp2f(data.exposure);

            Components::Light light{};
            // The factors Blender 5.4's USD writer uses, inverted (measured on the calibration scenes:
            // a 2600 W point light is written 827.6, a 5 W/m^2 sun 1.25, its angle as the angular radius).
            if (prim.GetTypeName() == "DistantLight")
            {
                light.type = HLSL::LightType::Directional;
                intensity *= 4.0f;                                          // -> W/m^2
                light.size = eval.EvalOr(prim, "inputs:angle", 0.53f) * (3.14159265358979f / 180.0f);
            }
            else
            {
                float radius = eval.EvalOr(prim, "inputs:radius", 0.5f);
                float cone = eval.EvalOr(prim, "inputs:shaping:cone:angle", 180.0f);
                light.type = cone < 90.0f ? HLSL::LightType::Spot : HLSL::LightType::Point;
                light.angle = light.type == HLSL::LightType::Spot ? cone * (3.14159265358979f / 180.0f) : 0.0f;
                intensity *= 3.14159265358979f;                             // -> W
                if (!data.normalize)
                    intensity *= 4.0f * 3.14159265358979f * radius * radius; // the intensity is per unit area
                light.size = radius * metersPerUnit;
            }

            // SeeD keeps a normalised colour and the magnitude in .w
            float3 colour = float3(data.color[0], data.color[1], data.color[2]);
            float peak = max(max(colour.x, colour.y), colour.z);
            colour = peak > 0.0f ? colour / peak : float3(1, 1, 1);
            light.color = float4(colour.x, colour.y, colour.z, intensity * peak);
            light.range = 0.0f;
            light.castShadow = data.shadow_enable;

            out.lights.push_back({ nodeIndex, light });
        }

        void ReadCamera(const usd::UsdPrim& prim, uint nodeIndex)
        {
            usd::CameraData data;
            usd::GetCameraData(stage, prim, &data);
            Components::Camera camera{};
            camera.fovY = 2.0f * atanf(data.vertical_aperture / (2.0f * data.focal_length)) * (180.0f / 3.14159265358979f);
            camera.nearClip = data.clipping_near * metersPerUnit;
            camera.farClip = data.clipping_far * metersPerUnit;
            out.cameras.push_back({ nodeIndex, camera });
        }
    };

    inline bool Read(String path, ImportedScene& out)
    {
        ZoneScoped;
        usd::Stage stage;
        std::string warn, err;
        bool loaded = usd::LoadUSDComposed(path, &stage, &warn, &err);
#ifdef _DEBUG
        if (!warn.empty())
            IOs::Log("  USD warnings: {}", warn.c_str());
#endif
        if (!loaded)
        {
            IOs::Log("  import failed: {}", err.c_str());
            return false;
        }
        Reader(stage, out).Read(String(std::filesystem::path((std::string)path).stem().string()));
        return true;
    }
}
