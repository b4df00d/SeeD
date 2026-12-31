#pragma once

// A scene file read into SeeD's conventions (left-handed, metres, V down, clockwise front faces),
// before any entity exists. One reader per format fills it (ImportAssimp.h, ImportUSD.h);
// SceneBuilder turns it into entities, cached meshes and textures.
struct ImportedScene
{
    enum TextureSlot { baseColor, specularRoughness, baseMetalness, normal, emission,
                       coatWeight, coatColor, coatRoughness, fuzzWeight, fuzzColor, fuzzRoughness, textureSlotCount };

    struct Node
    {
        String name;
        float3 position;
        quaternion rotation;
        float3 scale;
        int parent = -1;              // index in nodes, -1 for the root
        std::vector<uint> meshes;     // indices in meshes
        String components;            // more components, as text (ComponentTextFile.h)
    };

    struct Mesh
    {
        String name;                  // unique in the file: names the cached .mesh. "shared:..." is one mesh for every file that has it
        MeshLoader::MeshOriginal geometry;  // triangles; the builder computes the bounding sphere
        uint material = 0;

        static bool IsShared(std::string_view name) { return name.starts_with("shared:"); }
    };

    struct Material
    {
        String name;
        Components::Material values;  // everything but the shader and texture handles
        String textures[textureSlotCount];  // files next to the scene's, or names looked up in the import path
        bool alphaTested = false;     // the base color alpha is a cutout mask: bake opacity micromaps
    };

    struct Light
    {
        uint node;                    // a node without meshes
        Components::Light light;
    };

    struct Camera
    {
        uint node;                    // a node without meshes
        Components::Camera camera;
    };

    std::vector<Node> nodes;          // nodes[0] is the root, parents come before their children
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    std::vector<Light> lights;
    std::vector<Camera> cameras;
};

class SceneBuilder
{
    AssetCatalog& catalog;
    MeshLoader& meshLoader;
    TextureLoader& textureLoader;

public:
    SceneBuilder(AssetCatalog& catalog, MeshLoader& meshLoader, TextureLoader& textureLoader)
        : catalog(catalog), meshLoader(meshLoader), textureLoader(textureLoader) {}

    // Returns the entity made for the root node.
    World::Entity Build(ImportedScene& scene, const String& path)
    {
        ZoneScoped;
        QualifyNames(scene, path);
        std::vector<World::Entity> meshEntities = CreateMeshes(scene);
        std::vector<World::Entity> materialEntities = CreateMaterials(scene, MaterialPriorities(scene, meshEntities));
        std::vector<World::Entity> nodeEntities = CreateNodes(scene, meshEntities, materialEntities);
        CreateLights(scene, nodeEntities);
        CreateCameras(scene, nodeEntities);
        AddComponents(scene, nodeEntities);
        world.StructureChanged();
        return nodeEntities.empty() ? World::Entity{ entityInvalid } : nodeEntities[0];
    }

private:
    // Asset ids hash these names: two files with a "Chassis0" mesh or a "body.png" texture must not share them.
    void QualifyNames(ImportedScene& scene, const String& path)
    {
        std::filesystem::path file((std::string)path);
        String fileName = catalog.ImportName(file);
        for (ImportedScene::Mesh& mesh : scene.meshes)
            if (!ImportedScene::Mesh::IsShared(mesh.name.c_str()))
                mesh.name = std::format("{}|{}", fileName.c_str(), mesh.name.c_str());
        for (ImportedScene::Material& material : scene.materials)
            for (String& texture : material.textures)
            {
                std::filesystem::path besideScene = file.parent_path() / (std::string)texture;
                std::error_code ec;
                if (!texture.empty() && std::filesystem::is_regular_file(besideScene, ec))
                {
                    texture = catalog.ImportName(besideScene);
                    catalog.IndexFile(besideScene);     // the scene may lie outside the import path
                }
            }
    }

    // One per mesh. The meshes are processed and written in parallel; the entities are made after.
    std::vector<World::Entity> CreateMeshes(ImportedScene& scene)
    {
        ZoneScoped;
        IOs::Log("  meshes : {}", (uint)scene.meshes.size());
        catalog.FindInImportPath(""); // builds the import path index before the workers read it

        std::vector<assetID> ids(scene.meshes.size(), assetID::Invalid);
        ParallelFor((uint)scene.meshes.size(), [&](uint i) { ids[i] = ImportMesh(scene, scene.meshes[i]); });

        std::vector<World::Entity> entities;
        for (uint i = 0; i < ids.size(); i++)
        {
            World::Entity ent;
            ent.Make(Components::Mesh::mask | Components::AssetPriority::mask);
            ent.Get<Components::Mesh>().id = ids[i];
            ent.Get<Components::AssetPriority>().value = Priority(scene.meshes[i].geometry.boundingSphere.w);
            entities.push_back(ent);
        }
        return entities;
    }

    // Bigger streams first: the bounding radius in millimetres.
    static int Priority(float radius)
    {
        return (int)std::min(radius * 1000.0f, (float)INT_MAX);
    }

    // A material streams its textures as early as its largest mesh.
    std::vector<int> MaterialPriorities(const ImportedScene& scene, std::vector<World::Entity>& meshEntities)
    {
        std::vector<int> priorities(scene.materials.size(), 0);
        for (uint i = 0; i < scene.meshes.size(); i++)
        {
            int& priority = priorities[scene.meshes[i].material];
            priority = std::max(priority, meshEntities[i].Get<Components::AssetPriority>().value);
        }
        return priorities;
    }

    // Runs on a frame worker: touches only its own mesh, the cache files and the catalog (locked).
    assetID ImportMesh(const ImportedScene& scene, ImportedScene::Mesh& m)
    {
        ZoneScoped;
        MeshLoader::MeshOriginal& original = m.geometry;
        float3 minBB = float3(FLT_MAX);
        float3 maxBB = float3(-FLT_MAX);
        for (const Vertex& v : original.vertices)
        {
            minBB = min(minBB, float3(v.px, v.py, v.pz));
            maxBB = max(maxBB, float3(v.px, v.py, v.pz));
        }
        original.boundingSphere = float4((minBB + maxBB) * 0.5f, length(minBB - maxBB) * 0.5f);

        if (original.indices.size() == 0)
            return assetID::Invalid;
        MeshData mesh = meshLoader.Process(original, 0, 3);
        assetID id = meshLoader.Write(mesh, m.name);
        BakeOMM(scene.materials[m.material], mesh, id);
        return id;
    }

    // Loads the albedo the same way CreateOrLoadTexture does (extension retries, Unity .srgb case).
    // texNameOut is the final name, whose std::hash matches Components::Texture.id.hash for the
    // DISABLE_OMMS mismatch check.
    bool LoadAlbedoImageForOMM(String texName, String& texNameOut, DirectX::ScratchImage& imageOut)
    {
        ZoneScoped;
        if (texName.size() == 0)
            return false;

        int extensionTested = 0;
        String exts[] = { "jpg", "jpeg", "tif", "png" };
        while (true)
        {
            String originalPath = catalog.FindInImportPath(texName);
            if (originalPath.size() > 0 && LoadImageFromDisk(originalPath, imageOut))
            {
                texNameOut = texName;
                return true;
            }
            if (extensionTested >= _countof(exts))
                return false;
            size_t unityStuff = texName.find(".srgb");
            if (unityStuff != std::string::npos)
                texName = texName.substr(0, unityStuff + 1);
            else
                texName = texName.substr(0, (uint)texName.find_last_of('.') + 1);
            texName += exts[extensionTested];
            extensionTested++;
        }
    }

    // Import-time OMM bake, for sources whose materials reference their albedo directly.
    // Sources with in-engine assigned textures (no texture in the file) are handled by the
    // runtime OMMBaker instead, which sees the live world's mesh<->material pairing.
    void BakeOMM(const ImportedScene::Material& material, MeshData& mesh, assetID meshId)
    {
        ZoneScoped;
        if (!material.alphaTested || material.values.noRayTracing)
            return;
        if (material.values.textureScale.x != 1.0f || material.values.textureScale.y != 1.0f)
            return; // micromaps are baked over the mesh uvs, unscaled

        String texName;
        DirectX::ScratchImage image;
        if (!LoadAlbedoImageForOMM(material.textures[ImportedScene::baseColor], texName, image))
            return;

        String meshPath = std::format("{}{}.mesh", catalog.assetsPath.c_str(), meshId.hash);
        OMMBake::BakeAndWrite(std::move(image), std::hash<std::string>{}(texName), mesh, meshPath);
    }

    Components::Handle<Components::Texture> CreateOrLoadTexture(const String& materialName, const char* slot, String texName, int priority)
    {
        ZoneScoped;
        World::Entity ent{ entityInvalid };
        if (texName.size() == 0)
            return Components::Handle<Components::Texture>{ ent };

        const String requested = texName;
        assetID id = assetID::Invalid;
        int extensionTested = 0;
        String exts[] = { "jpg", "jpeg", "tif", "png" };
        while (id == assetID::Invalid)
        {
            // if the texture is found id should stay the same
            // if not it will be assetID::invalid
            id = textureLoader.IsCached(texName);
            if (id == assetID::Invalid)
                id = textureLoader.Write(texName, extensionTested == 0);

            if (id != assetID::Invalid)
            {
                ent.Make(Components::Texture::mask | Components::Name::mask | Components::AssetPriority::mask);
                strcpy_s(ent.Get<Components::Name>().name, 256, texName.c_str());
                ent.Get<Components::Texture>().id = id;
                ent.Get<Components::AssetPriority>().value = priority;
                break;
            }
            if (extensionTested >= _countof(exts))
                break;

            size_t unityStuff = texName.find(".srgb");
            if (unityStuff != std::string::npos) // special unity case
                texName = texName.substr(0, unityStuff + 1);
            else
                texName = texName.substr(0, (uint)texName.find_last_of('.') + 1);
            texName += exts[extensionTested];
            extensionTested++;
        }
        if (id == assetID::Invalid)
            IOs::Log("  material '{}': failed to load {} texture '{}' (also tried .jpg .jpeg .tif .png)",
                     materialName.c_str(), slot, requested.c_str());

        return Components::Handle<Components::Texture>{ ent };
    }

    World::Entity CreateShader(const char* path)
    {
        World::Entity shader;
        shader.Make(Components::Shader::mask);
        auto& shaderCmp = shader.Get<Components::Shader>();
        shaderCmp.id = catalog.Add(path, path);
        strcpy_s(shaderCmp.path, ECS_SHADER_PATH, path);
        return shader;
    }

    std::vector<World::Entity> CreateMaterials(const ImportedScene& scene, const std::vector<int>& priorities)
    {
        ZoneScoped;
        // The generic multi-shader GBuffer draw buckets by Material::shader: a cutout material
        // has to point at the alpha-test PSO.
        World::Entity shader = CreateShader("src\\Shaders\\mesh.hlsl|DefaultG");
        World::Entity shaderCutout = CreateShader("src\\Shaders\\mesh.hlsl|DefaultGCutout");

        std::vector<World::Entity> entities;
        for (uint m = 0; m < scene.materials.size(); m++)
        {
            const ImportedScene::Material& source = scene.materials[m];
            int priority = priorities[m];
            World::Entity ent;
            ent.Make(Components::Material::mask | Components::Name::mask);
            strcpy_s(ent.Get<Components::Name>().name, 256, source.name.c_str());

            auto& material = ent.Get<Components::Material>();
            material = source.values;
            material.baseColorTexture = CreateOrLoadTexture(source.name, "base color", source.textures[ImportedScene::baseColor], priority);
            material.specularRoughnessTexture = CreateOrLoadTexture(source.name, "roughness", source.textures[ImportedScene::specularRoughness], priority);
            material.baseMetalnessTexture = CreateOrLoadTexture(source.name, "metalness", source.textures[ImportedScene::baseMetalness], priority);
            material.normalTexture = CreateOrLoadTexture(source.name, "normal", source.textures[ImportedScene::normal], priority);
            material.emissionTexture = CreateOrLoadTexture(source.name, "emission", source.textures[ImportedScene::emission], priority);
            material.coatWeightTexture = CreateOrLoadTexture(source.name, "coat weight", source.textures[ImportedScene::coatWeight], priority);
            material.coatColorTexture = CreateOrLoadTexture(source.name, "coat color", source.textures[ImportedScene::coatColor], priority);
            material.coatRoughnessTexture = CreateOrLoadTexture(source.name, "coat roughness", source.textures[ImportedScene::coatRoughness], priority);
            material.fuzzWeightTexture = CreateOrLoadTexture(source.name, "fuzz weight", source.textures[ImportedScene::fuzzWeight], priority);
            material.fuzzColorTexture = CreateOrLoadTexture(source.name, "fuzz color", source.textures[ImportedScene::fuzzColor], priority);
            material.fuzzRoughnessTexture = CreateOrLoadTexture(source.name, "fuzz roughness", source.textures[ImportedScene::fuzzRoughness], priority);
            material.shader = Components::Handle<Components::Shader>{ material.alphaCutoff != 0.0f ? shaderCutout : shader };

            entities.push_back(ent);
        }
        return entities;
    }

    World::Entity CreateNodeEntity(const ImportedScene::Node& node, Components::Mask mask, World::Entity parent)
    {
        World::Entity ent;
        ent.Make(mask);
        strcpy_s(ent.Get<Components::Name>().name, 256, node.name.c_str());

        auto& transform = ent.Get<Components::Transform>();
        transform.position = node.position;
        transform.rotation = node.rotation;
        transform.scale = node.scale;

        if (parent != entityInvalid)
            ent.Get<Components::Parent>().entity.Set(parent);
        return ent;
    }

    // One entity per node without meshes, one per mesh otherwise. A node's children hang under
    // its last entity: that is the node's entry in the returned list.
    std::vector<World::Entity> CreateNodes(const ImportedScene& scene, const std::vector<World::Entity>& meshEntities, const std::vector<World::Entity>& materialEntities)
    {
        ZoneScoped;
        std::vector<World::Entity> entities(scene.nodes.size(), World::Entity{ entityInvalid });
        for (uint i = 0; i < scene.nodes.size(); i++)
        {
            const auto& node = scene.nodes[i];
            World::Entity parent = node.parent >= 0 ? entities[node.parent] : World::Entity{ entityInvalid };
            Components::Mask mask = Components::Transform::mask | Components::WorldMatrix::mask | Components::Name::mask;
            if (parent != entityInvalid)
                mask |= Components::Parent::mask;

            if (node.meshes.empty())
                entities[i] = CreateNodeEntity(node, mask, parent);

            for (uint m : node.meshes)
            {
                entities[i] = CreateNodeEntity(node, mask | Components::Instance::mask, parent);
                auto& instance = entities[i].Get<Components::Instance>();
                instance.mesh = Components::Handle<Components::Mesh>{ meshEntities[m] };
                instance.material = Components::Handle<Components::Material>{ materialEntities[scene.meshes[m].material] };
                instance.boundingSphereOverride = float4(0); // no override: use the mesh-derived sphere
            }
        }
        return entities;
    }

    void CreateLights(const ImportedScene& scene, const std::vector<World::Entity>& nodeEntities)
    {
        for (const auto& l : scene.lights)
        {
            const auto& node = scene.nodes[l.node];
            if (!node.meshes.empty())
            {
                IOs::Log("  light '{}' skipped: its node carries a mesh too (lights need their own empty node)", node.name.c_str());
                continue;
            }
            World::Entity ent = nodeEntities[l.node];
            ent.Set(l.light);

            const float4& c = l.light.color;
            IOs::Log("  light '{}' type {} intensity {:.4f} colour {:.3f} {:.3f} {:.3f} size {:.5f} range {}",
                     node.name.c_str(), (uint)l.light.type, (float)c.w, (float)c.x, (float)c.y, (float)c.z,
                     l.light.size, l.light.range);
        }
    }

    // What the scene's own format cannot say: physics bodies, laps, render settings ...
    void AddComponents(const ImportedScene& scene, const std::vector<World::Entity>& nodeEntities)
    {
        InitKnownComponents();
        for (uint i = 0; i < scene.nodes.size(); i++)
        {
            const std::string text = scene.nodes[i].components;
            if (text.empty())
                continue;
            World::Entity ent = nodeEntities[i];
            std::vector<const ComponentInfo*> infos;
            for (const ComponentInfo& info : knownComponents)
                if (text.find(std::format("[{}]", info.name.c_str())) != std::string::npos)
                    infos.push_back(&info);
            for (const ComponentInfo* info : infos)
                ent.Add(info->mask);
            std::vector<ComponentTextFile::Section> sections;       // the pointers are taken once nothing moves any more
            for (const ComponentInfo* info : infos)
                sections.push_back({ info->name.c_str(), ent.Get(Components::MaskToBucket(info->mask)) });
            std::string skipped;
            std::istringstream stream(text);
            ComponentTextFile::Read(stream, sections, true, skipped);
            if (!skipped.empty())
                IOs::Log("  components of '{}': skipped{}", scene.nodes[i].name.c_str(), skipped);
            if (!ent.Has<Components::Instance>())
                continue;
            for (const ComponentInfo* info : infos)             // a component that wants a mesh takes the one its node draws
                for (const MemberInfo& member : info->members)
                    if (member.dataType == PropertyTypes::_Handle && member.dataTemplateType == Components::Mesh::mask)
                        memcpy(ent.Get(Components::MaskToBucket(info->mask)) + member.offset, &ent.Get<Components::Instance>().mesh, member.size);
        }
    }

    void CreateCameras(const ImportedScene& scene, const std::vector<World::Entity>& nodeEntities)
    {
        for (const auto& c : scene.cameras)
        {
            const auto& node = scene.nodes[c.node];
            if (!node.meshes.empty())
            {
                IOs::Log("  camera '{}' skipped: its node carries a mesh too (cameras need their own empty node)", node.name.c_str());
                continue;
            }
            World::Entity ent = nodeEntities[c.node];
            ent.Set(c.camera);
            IOs::Log("  camera '{}' fovY {:.3f} deg, clip {} .. {}", node.name.c_str(), c.camera.fovY, c.camera.nearClip, c.camera.farClip);
        }
    }
};
