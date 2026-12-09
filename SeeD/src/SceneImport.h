#pragma once

// A scene file read into SeeD's conventions (left-handed, metres, V down, clockwise front faces),
// before any entity exists. One reader per format fills it (ImportAssimp.h, ImportUSD.h);
// SceneBuilder turns it into entities, cached meshes and textures.
struct ImportedScene
{
    enum TextureSlot { baseColor, specularRoughness, baseMetalness, normal, emission, textureSlotCount };

    struct Node
    {
        String name;
        float3 position;
        quaternion rotation;
        float3 scale;
        int parent = -1;              // index in nodes, -1 for the root
        std::vector<uint> meshes;     // indices in meshes
    };

    struct Mesh
    {
        String name;                  // unique in the file: names the cached .mesh
        MeshLoader::MeshOriginal geometry;  // triangles; the builder computes the bounding sphere
        uint material = 0;
    };

    struct Material
    {
        String name;
        Components::Material values;  // everything but the shader and texture handles
        String textures[textureSlotCount];  // file names, looked up in the import path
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
    World::Entity Build(ImportedScene& scene)
    {
        ZoneScoped;
        std::vector<World::Entity> meshEntities = CreateMeshes(scene);
        std::vector<World::Entity> materialEntities = CreateMaterials(scene);
        std::vector<World::Entity> nodeEntities = CreateNodes(scene, meshEntities, materialEntities);
        CreateLights(scene, nodeEntities);
        CreateCameras(scene, nodeEntities);
        world.StructureChanged();
        return nodeEntities.empty() ? World::Entity{ entityInvalid } : nodeEntities[0];
    }

private:
    // Two per mesh: [2 * i] the LOD chain, [2 * i + 1] the ray tracing mesh.
    std::vector<World::Entity> CreateMeshes(ImportedScene& scene)
    {
        ZoneScoped;
        IOs::Log("  meshes : {}", (uint)scene.meshes.size());
        std::vector<World::Entity> entities;
        for (auto& m : scene.meshes)
        {
            MeshLoader::MeshOriginal& original = m.geometry;
            float3 minBB = float3(FLT_MAX);
            float3 maxBB = float3(-FLT_MAX);
            for (const Vertex& v : original.vertices)
            {
                minBB = min(minBB, float3(v.px, v.py, v.pz));
                maxBB = max(maxBB, float3(v.px, v.py, v.pz));
            }
            original.boundingSphere = float4((minBB + maxBB) * 0.5f, length(minBB - maxBB) * 0.5f);

            assetID id = assetID::Invalid;
            assetID idRT = assetID::Invalid;
            if (original.indices.size() != 0)
            {
                MeshData mesh = meshLoader.Process(original, 0, 3);
                id = meshLoader.Write(mesh, m.name);

                MeshData meshRT = meshLoader.Process(original, 2, 2);
                idRT = meshLoader.Write(meshRT, m.name + "_RTMesh");

                BakeOMM(scene.materials[m.material], mesh, id);
            }
            World::Entity ent;
            ent.Make(Components::Mesh::mask);
            ent.Get<Components::Mesh>().id = id;
            entities.push_back(ent);

            World::Entity entRT;
            entRT.Make(Components::Mesh::mask);
            entRT.Get<Components::Mesh>().id = idRT;
            entities.push_back(entRT);
        }
        return entities;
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
        if (!material.alphaTested)
            return;

        String texName;
        DirectX::ScratchImage image;
        if (!LoadAlbedoImageForOMM(material.textures[ImportedScene::baseColor], texName, image))
            return;

        String meshPath = std::format("{}{}.mesh", catalog.assetsPath.c_str(), meshId.hash);
        OMMBake::BakeAndWrite(std::move(image), std::hash<std::string>{}(texName), mesh, meshPath);
    }

    Components::Handle<Components::Texture> CreateOrLoadTexture(const String& materialName, const char* slot, String texName)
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
                ent.Make(Components::Texture::mask | Components::Name::mask);
                strcpy_s(ent.Get<Components::Name>().name, 256, texName.c_str());
                ent.Get<Components::Texture>().id = id;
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

    std::vector<World::Entity> CreateMaterials(const ImportedScene& scene)
    {
        ZoneScoped;
        // The generic multi-shader GBuffer draw buckets by Material::shader: a cutout material
        // has to point at the alpha-test PSO.
        World::Entity shader = CreateShader("src\\Shaders\\mesh.hlsl|DefaultG");
        World::Entity shaderCutout = CreateShader("src\\Shaders\\mesh.hlsl|DefaultGCutout");

        std::vector<World::Entity> entities;
        for (const auto& source : scene.materials)
        {
            World::Entity ent;
            ent.Make(Components::Material::mask | Components::Name::mask);
            strcpy_s(ent.Get<Components::Name>().name, 256, source.name.c_str());

            auto& material = ent.Get<Components::Material>();
            material = source.values;
            material.baseColorTexture = CreateOrLoadTexture(source.name, "base color", source.textures[ImportedScene::baseColor]);
            material.specularRoughnessTexture = CreateOrLoadTexture(source.name, "roughness", source.textures[ImportedScene::specularRoughness]);
            material.baseMetalnessTexture = CreateOrLoadTexture(source.name, "metalness", source.textures[ImportedScene::baseMetalness]);
            material.normalTexture = CreateOrLoadTexture(source.name, "normal", source.textures[ImportedScene::normal]);
            material.emissionTexture = CreateOrLoadTexture(source.name, "emission", source.textures[ImportedScene::emission]);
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
                instance.mesh = Components::Handle<Components::Mesh>{ meshEntities[m * 2 + 0] };
                instance.meshRT = Components::Handle<Components::Mesh>{ meshEntities[m * 2 + 1] };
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
