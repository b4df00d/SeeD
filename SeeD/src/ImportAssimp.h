#pragma once

// Every format assimp reads (glTF, FBX, OBJ ...) into an ImportedScene. assimp's own steps put the
// data in SeeD's conventions: they have to run before it triangulates, which decides the diagonals.
namespace ImportAssimp
{
    // Reads one float out of a node's metadata, whatever numeric type it landed
    // as. glTF extras arrive as doubles (glTF2Importer.cpp ParseExtensions), but
    // other importers use float or int for the same thing.
    inline bool NodeMetaFloat(const aiNode* node, const char* key, float& out)
    {
        if (node == nullptr || node->mMetaData == nullptr)
            return false;
        double d = 0.0;
        if (node->mMetaData->Get(key, d)) { out = (float)d; return true; }
        float f = 0.0f;
        if (node->mMetaData->Get(key, f)) { out = f; return true; }
        int32_t i = 0;
        if (node->mMetaData->Get(key, i)) { out = (float)i; return true; }
        return false;
    }

    // Parents before children, in file order: depth first.
    inline void ReadNodes(const aiNode* node, int parent, ImportedScene& out, std::unordered_map<const aiNode*, uint>& nodeIndex)
    {
        aiVector3D pos;
        aiQuaternion rot;
        aiVector3D scale;
        node->mTransformation.Decompose(scale, rot, pos);

        uint index = (uint)out.nodes.size();
        nodeIndex[node] = index;
        ImportedScene::Node n;
        n.name = node->mName.C_Str();
        n.position = float3(pos.x, pos.y, pos.z);
        n.rotation = quaternion(rot.x, rot.y, rot.z, rot.w);
        n.scale = float3(scale.x, scale.y, scale.z);
        n.parent = parent;
        aiString components;
        if (node->mMetaData != nullptr && node->mMetaData->Get("seed_components", components))
            n.components = components.C_Str();
        n.meshes.assign(node->mMeshes, node->mMeshes + node->mNumMeshes);
        out.nodes.push_back(n);

        for (uint i = 0; i < node->mNumChildren; i++)
            ReadNodes(node->mChildren[i], index, out, nodeIndex);
    }

    inline void ReadMeshes(const aiScene* scene, ImportedScene& out)
    {
        for (uint i = 0; i < scene->mNumMeshes; i++)
        {
            const aiMesh* m = scene->mMeshes[i];
            ImportedScene::Mesh mesh;
            mesh.name = m->mName.C_Str();
            if (!ImportedScene::Mesh::IsShared(m->mName.C_Str()))
                mesh.name = std::format("{}{}", m->mName.C_Str(), i);
            mesh.material = m->mMaterialIndex;

            auto& vertices = mesh.geometry.vertices;
            vertices.resize(m->mNumVertices);
            for (uint j = 0; j < m->mNumVertices; j++)
            {
                Vertex& v = vertices[j];
                v.px = m->mVertices[j].x;
                v.py = m->mVertices[j].y;
                v.pz = m->mVertices[j].z;
                if (m->HasNormals())
                {
                    v.nx = m->mNormals[j].x;
                    v.ny = m->mNormals[j].y;
                    v.nz = m->mNormals[j].z;
                }
                if (m->HasTextureCoords(0))
                {
                    v.u = m->mTextureCoords[0][j].x;
                    v.v = m->mTextureCoords[0][j].y;
                }
                if (m->HasTextureCoords(1))
                {
                    v.u1 = m->mTextureCoords[1][j].x;
                    v.v1 = m->mTextureCoords[1][j].y;
                }
                if (m->HasTangentsAndBitangents())
                {
                    v.tx = m->mTangents[j].x;
                    v.ty = m->mTangents[j].y;
                    v.tz = m->mTangents[j].z;
                    // MakeLeftHanded turns the bitangent toward +v (green down); normal maps are green up
                    v.bx = -m->mBitangents[j].x;
                    v.by = -m->mBitangents[j].y;
                    v.bz = -m->mBitangents[j].z;
                }
            }

            // aiProcess_Triangulate leaves points and lines as they are: only triangles are kept.
            auto& indices = mesh.geometry.indices;
            for (uint j = 0; j < m->mNumFaces; j++)
                if (m->mFaces[j].mNumIndices == 3)
                    indices.insert(indices.end(), m->mFaces[j].mIndices, m->mFaces[j].mIndices + 3);

            out.meshes.push_back(std::move(mesh));
        }
    }

    // The first of `types` the material has a texture for. Embedded textures (glb / fbx) are
    // referenced as "*<index>": SeeD only loads image files from the import path, so this returns
    // the file name the exporter recorded for that image.
    inline String TextureName(const aiScene* scene, const aiMaterial* m, std::initializer_list<aiTextureType> types)
    {
        aiString aiName("");
        aiTextureType usedType = aiTextureType_NONE;
        for (aiTextureType t : types)
        {
            if (m->GetTextureCount(t))
            {
                m->GetTexture(t, 0, &aiName);
                usedType = t;
                break;
            }
        }

        String name(aiName.C_Str());
        if (name.size() == 0 || name[0] != '*')
            return name;

        const aiTexture* emb = scene->GetEmbeddedTexture(name.c_str());
        String embName = emb ? String(emb->mFilename.C_Str()) : String("");
        if (embName.size() == 0)
        {
            IOs::Log("  material '{}': {} texture is embedded ({}) with no file name: embedded images are not "
                     "loaded, export the textures as separate files", m->GetName().C_Str(),
                     aiTextureTypeToString(usedType), name.c_str());
            return String("");
        }
        if (embName.find('.') == std::string::npos)
            embName += emb->achFormatHint[0] ? String(".") + String(emb->achFormatHint) : String(".png");
        IOs::Log("  material '{}': {} texture is embedded ({}, original file '{}'): embedded images are "
                 "not loaded, looking for '{}' in the import path instead",
                 m->GetName().C_Str(), aiTextureTypeToString(usedType), name.c_str(),
                 emb->mFilename.C_Str(), embName.c_str());
        return embName;
    }

    inline void ReadMaterials(const aiScene* scene, ImportedScene& out)
    {
        // Blender's FBX exporter stores the Principled BSDF's Metallic in the Phong "ReflectionFactor", which assimp
        // hands over as AI_MATKEY_REFLECTIVITY (it only makes AI_MATKEY_METALLIC_FACTOR from Maya's PBR props). For
        // files Blender wrote, that IS the metalness; other tools' ReflectionFactor stays a Phong value.
        bool fromBlender = false;
        if (scene->mMetaData)
        {
            aiString gen;
            if (scene->mMetaData->Get("SourceAsset_Generator", gen) || scene->mMetaData->Get("Original_ApplicationName", gen))
                fromBlender = strstr(gen.C_Str(), "Blender") != nullptr;
        }
        IOs::Log("  materials : {} (writer {})", scene->mNumMaterials, fromBlender ? "Blender: metalness from ReflectionFactor" : "other");

        for (uint i = 0; i < scene->mNumMaterials; i++)
        {
            const aiMaterial* m = scene->mMaterials[i];
            ImportedScene::Material material;
            material.name = m->GetName().C_Str();
            Components::Material& newMat = material.values;

            // glTF metallic-roughness (+ KHR_materials_*) -> OpenPBR, after the mapping of the
            // OpenPBR spec's appendix / Khronos' glTF interop notes. FBX & co. go through the same
            // assimp keys, their legacy Phong values falling back where the PBR key is missing.
            auto& textures = material.textures;
            textures[ImportedScene::baseColor] = TextureName(scene, m, { aiTextureType_BASE_COLOR, aiTextureType_DIFFUSE });
            textures[ImportedScene::specularRoughness] = TextureName(scene, m, { aiTextureType_DIFFUSE_ROUGHNESS, aiTextureType_SHININESS });
            textures[ImportedScene::baseMetalness] = TextureName(scene, m, { aiTextureType_METALNESS, aiTextureType_SPECULAR });
            textures[ImportedScene::normal] = TextureName(scene, m, { aiTextureType_NORMAL_CAMERA, aiTextureType_NORMALS, aiTextureType_HEIGHT });
            textures[ImportedScene::emission] = TextureName(scene, m, { aiTextureType_EMISSION_COLOR, aiTextureType_EMISSIVE });

            // base
            aiColor4D baseColor(1, 1, 1, 1);
            if (m->Get(AI_MATKEY_BASE_COLOR, baseColor) != AI_SUCCESS)
                m->Get(AI_MATKEY_COLOR_DIFFUSE, baseColor);
            newMat.baseColor = float3(baseColor.r, baseColor.g, baseColor.b);

            // Textures multiply their factor: a format without a metallic factor (FBX) but with a
            // metalness map means "the map decides", i.e. factor 1.
            float metalness = textures[ImportedScene::baseMetalness].size() > 0 ? 1.0f : 0.0f;
            if (m->Get(AI_MATKEY_METALLIC_FACTOR, metalness) != AI_SUCCESS && fromBlender)
                m->Get(AI_MATKEY_REFLECTIVITY, metalness);   // Blender's FBX writes Principled Metallic as ReflectionFactor
            newMat.baseMetalness = metalness;

            // specular
            float roughness = 1.0f;
            if (m->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness) != AI_SUCCESS)
            {
                float shininess = 0.0f;
                if (m->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS && shininess > 0.0f)
                    roughness = 1.0f - sqrtf(shininess / 1024.0f); // perceptual remap
            }
            newMat.specularRoughness = roughness;
            m->Get(AI_MATKEY_ANISOTROPY_FACTOR, newMat.specularRoughnessAnisotropy); // KHR_materials_anisotropy
            m->Get(AI_MATKEY_REFRACTI, newMat.specularIor);                           // KHR_materials_ior
            if (newMat.specularIor < 1.0f) newMat.specularIor = 1.5f;                // FBX writes 0/1 for "unset"
            m->Get(AI_MATKEY_SPECULAR_FACTOR, newMat.specularWeight);                 // KHR_materials_specular

            // coat (KHR_materials_clearcoat: its IOR is fixed at 1.5, the coat is untinted). glTF's
            // layering has no darkening of the base by light trapped under the coat, and neither has
            // Blender's (5.4 Principled = OpenPBR, coat_darkening left out): match the authoring side.
            m->Get(AI_MATKEY_CLEARCOAT_FACTOR, newMat.coatWeight);
            m->Get(AI_MATKEY_CLEARCOAT_ROUGHNESS_FACTOR, newMat.coatRoughness);
            if (newMat.coatWeight > 0.0f)
                newMat.coatIor = 1.5f;
            newMat.coatDarkening = 0.0f;

            // fuzz (KHR_materials_sheen: the sheen colour carries the weight)
            aiColor4D sheenColor(0, 0, 0, 1);
            if (m->Get(AI_MATKEY_SHEEN_COLOR_FACTOR, sheenColor) == AI_SUCCESS)
            {
                float sheenMax = std::max(sheenColor.r, std::max(sheenColor.g, sheenColor.b));
                if (sheenMax > 0.0f)
                {
                    newMat.fuzzWeight = 1.0f;
                    newMat.fuzzColor = float3(sheenColor.r, sheenColor.g, sheenColor.b);
                    m->Get(AI_MATKEY_SHEEN_ROUGHNESS_FACTOR, newMat.fuzzRoughness);
                }
            }

            // transmission (KHR_materials_transmission + KHR_materials_volume). No volume
            // thickness means an infinitely thin surface. glTF (and Blender) tint the transmitted
            // light by the base colour, OpenPBR by transmission_color.
            m->Get(AI_MATKEY_TRANSMISSION_FACTOR, newMat.transmissionWeight);
            if (newMat.transmissionWeight > 0.0f)
            {
                newMat.transmissionColor = newMat.baseColor;
                float thickness = 0.0f;
                m->Get(AI_MATKEY_VOLUME_THICKNESS_FACTOR, thickness);
                newMat.geometryThinWalled = thickness <= 0.0f;
                float attenuationDistance = 0.0f;
                aiColor4D attenuationColor(1, 1, 1, 1);
                if (m->Get(AI_MATKEY_VOLUME_ATTENUATION_DISTANCE, attenuationDistance) == AI_SUCCESS && attenuationDistance > 0.0f && attenuationDistance < 1e30f
                    && m->Get(AI_MATKEY_VOLUME_ATTENUATION_COLOR, attenuationColor) == AI_SUCCESS)
                {
                    newMat.transmissionColor = newMat.baseColor * float3(attenuationColor.r, attenuationColor.g, attenuationColor.b);
                    newMat.transmissionDepth = attenuationDistance;
                }
            }

            // emission: glTF emissive * KHR_materials_emissive_strength is radiance in SeeD's
            // (Blender's) units, which OpenPBRNitsToRadiance (openpbr.hlsli) maps from 683 nits.
            aiColor4D emissive(0, 0, 0, 1);
            if (m->Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS && (emissive.r > 0.0f || emissive.g > 0.0f || emissive.b > 0.0f))
            {
                float emissiveStrength = 1.0f;
                m->Get(AI_MATKEY_EMISSIVE_INTENSITY, emissiveStrength);
                newMat.emissionColor = float3(emissive.r, emissive.g, emissive.b);
                newMat.emissionLuminance = 683.0f * emissiveStrength;
            }

            // geometry
            m->Get(AI_MATKEY_BUMPSCALING, newMat.normalScale);

            // Alpha test: AI_MATKEY_OPACITY 1 = opaque, 0 = transparent; AI_MATKEY_TRANSPARENCYFACTOR
            // is the inverse convention. Anything not opaque becomes a cutout at that threshold.
            float opacity = 1.0f;
            m->Get(AI_MATKEY_OPACITY, opacity);
            float transparency = 0.0f;
            m->Get(AI_MATKEY_TRANSPARENCYFACTOR, transparency);
            float effectiveOpacity = opacity * (1.0f - transparency);
            if (effectiveOpacity < 0.99f)
                newMat.alphaCutoff = effectiveOpacity;

            // glTF's alphaMode: assimp maps it only to AI_MATKEY_GLTF_ALPHAMODE, AI_MATKEY_OPACITY is just
            // baseColorFactor.a, which stays 1 for MASK foliage. MASK cuts at its alphaCutoff, BLEND (no
            // blending here) at 0.5, the same as the USD path.
            aiString alphaMode("");
            m->Get(AI_MATKEY_GLTF_ALPHAMODE, alphaMode);
            bool mask = strcmp(alphaMode.C_Str(), "MASK") == 0;
            bool blend = strcmp(alphaMode.C_Str(), "BLEND") == 0;
            if (newMat.alphaCutoff == 0.0f && (mask || blend))
            {
                float cutoff = 0.5f;
                if (mask)
                    m->Get(AI_MATKEY_GLTF_ALPHACUTOFF, cutoff);
                newMat.alphaCutoff = cutoff;
            }
            material.alphaTested = newMat.alphaCutoff != 0.0f;

            // Double-sided when the source says so, and for cutout materials (foliage cards are
            // usually single planes seen from both sides). Everything else is single-sided:
            // back-face culled and meshlet cone culled (culling.hlsl).
            int twoSided = 0;
            m->Get(AI_MATKEY_TWOSIDED, twoSided);
            newMat.doubleSided = twoSided != 0 || newMat.alphaCutoff != 0.0f;

            out.materials.push_back(material);
        }

        // What glTF has no word for is in extras of the root node, by material name: assimp drops a material's own extras
        auto extra = [scene](const char* key)
        {
            aiString text;
            if (scene->mRootNode->mMetaData != nullptr)
                scene->mRootNode->mMetaData->Get(key, text);
            return std::istringstream(text.C_Str());
        };
        std::string name;
        for (std::istringstream names = extra("seed_no_ray_tracing"); names >> name;)
            for (ImportedScene::Material& material : out.materials)
                if (material.name == name.c_str())
                    material.values.noRayTracing = true;
        uint layer = 0;                     // "name layer name layer...": see Components::HazeLayer
        for (std::istringstream names = extra("seed_haze_layers"); names >> name >> layer;)
            for (ImportedScene::Material& material : out.materials)
                if (material.name == name.c_str())
                    material.values.hazeLayer = layer;
    }

    inline void ReadLights(const aiScene* scene, const std::unordered_map<const aiNode*, uint>& nodeIndex, ImportedScene& out)
    {
        // glTF carries photometric intensities, while SeeD stores Blender's own
        // radiometric units (see Tools/Calibration/README.md): a sun is
        // W/m^2 and a point light is watts of radiant power. The exporter's SPEC
        // conversion is sun lux = W/m^2 * 683 and point cd = W / (4*pi) * 683, so
        // invert exactly that. These are the same two constants Blender's own
        // glTF importer uses (io_scene_gltf2 imp/light.py).
        const float wattsToLumens = 683.0f;

        IOs::Log("  lights : {}", scene->mNumLights);
        if (scene->mNumLights == 0)
            IOs::Log("  (no lights in the file - from Blender's glTF exporter, tick Include > Data > "
                     "'Punctual Lights', it is off by default)");

        for (uint i = 0; i < scene->mNumLights; i++)
        {
            const aiLight* l = scene->mLights[i];

            // assimp names the light after its node
            const aiNode* node = scene->mRootNode->FindNode(l->mName);
            if (node == nullptr)
            {
                IOs::Log("  light '{}' skipped: no node with that name in the file", l->mName.C_Str());
                continue;
            }

            Components::Light light{};

            // assimp folds the light's intensity into its colour
            // (glTF2Importer.cpp: colorWithIntensity), so split it back out --
            // SeeD keeps a normalised colour and the magnitude in .w.
            float3 colour = float3(l->mColorDiffuse.r, l->mColorDiffuse.g, l->mColorDiffuse.b);
            float intensity = max(max(colour.x, colour.y), colour.z);
            if (intensity > 0.0f)
                colour = colour / intensity;
            else
            {
                colour = float3(1, 1, 1);
                intensity = 0.0f;
            }

            switch (l->mType)
            {
            case aiLightSourceType::aiLightSource_DIRECTIONAL:
                light.type = HLSL::LightType::Directional;
                intensity /= wattsToLumens;                           // lux -> W/m^2
                break;
            case aiLightSourceType::aiLightSource_SPOT:
                light.type = HLSL::LightType::Spot;
                intensity *= 4.0f * 3.14159265358979f / wattsToLumens; // cd -> W
                break;
            case aiLightSourceType::aiLightSource_POINT:
            default:
                light.type = HLSL::LightType::Point;
                intensity *= 4.0f * 3.14159265358979f / wattsToLumens; // cd -> W
                break;
            }

            light.color = float4(colour.x, colour.y, colour.z, intensity);

            // Physical size. glTF cannot express it, so render_reference.py smuggles
            // it through node extras; without them a light is a mathematical point.
            light.size = 0.0f;
            const char* sizeKey = (light.type == HLSL::LightType::Directional)
                ? "seed_angular_radius" : "seed_radius";
            NodeMetaFloat(node, sizeKey, light.size);

            // 0 means no range cutoff. assimp parks KHR_lights_punctual's optional
            // range on the node because aiLight has nowhere for it.
            light.range = 0.0f;
            NodeMetaFloat(node, "PBR_LightRange", light.range);

            // Radians, like every other angle that reaches the shader. The cone is
            // the outer one; SeeD has no separate inner cone yet.
            light.angle = (light.type == HLSL::LightType::Spot) ? l->mAngleOuterCone : 0.0f;

            light.castShadow = true;

            out.lights.push_back({ nodeIndex.at(node), light });
        }
    }

    inline void ReadCameras(const aiScene* scene, const std::unordered_map<const aiNode*, uint>& nodeIndex, ImportedScene& out)
    {
        for (uint i = 0; i < scene->mNumCameras; i++)
        {
            const aiCamera* cam = scene->mCameras[i];
            const aiNode* node = scene->mRootNode->FindNode(cam->mName);
            if (node == nullptr)
            {
                IOs::Log("  camera '{}' has no matching node, ignoring it", cam->mName.C_Str());
                continue;
            }

            Components::Camera camera{};
            // assimp keeps only a horizontal fov and the aspect (glTF2Importer.cpp),
            // while Components::Camera wants vertical degrees.
            float aspect = cam->mAspect > 0.0f ? cam->mAspect : (16.0f / 9.0f);
            float fovY = 2.0f * atanf(tanf(cam->mHorizontalFOV * 0.5f) / aspect);
            camera.fovY = fovY * (180.0f / 3.14159265358979f);
            camera.nearClip = cam->mClipPlaneNear > 0.0f ? cam->mClipPlaneNear : 0.02f;
            camera.farClip = cam->mClipPlaneFar > 0.0f ? cam->mClipPlaneFar : 8000.0f;
            out.cameras.push_back({ nodeIndex.at(node), camera });
        }
    }

    inline bool Read(String path, ImportedScene& out)
    {
        ZoneScoped;
        Assimp::Importer importer;
        importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, true);
        importer.SetPropertyBool(AI_CONFIG_FBX_CONVERT_TO_M, true);
        const aiScene* scene = importer.ReadFile(path,
            // SeeD's conventions
            aiProcess_MakeLeftHanded
            | aiProcess_FlipWindingOrder
            | aiProcess_FlipUVs
            | aiProcess_Triangulate     // identical vertices are merged by MeshLoader::Process
            | aiProcess_FindInstances
            | aiProcess_GlobalScale);

        if (!scene)
        {
            IOs::Log("  import failed: {}", importer.GetErrorString());
            return false;
        }

        ai_real unitSize(0.0);
        scene->mMetaData->Get("UnitScaleFactor", unitSize);
        if (unitSize == 0)
            scene->mMetaData->Get("OriginalUnitScaleFactor", unitSize);
        if (unitSize != 0)
        {
            unitSize = 1 / unitSize;
            scene->mRootNode->mTransformation *= aiMatrix4x4(unitSize, 0, 0, 0,
                0, unitSize, 0, 0,
                0, 0, unitSize, 0,
                0, 0, 0, 1);
        }
        IOs::Log("  File unit scale : {}", unitSize);

        std::unordered_map<const aiNode*, uint> nodeIndex;
        ReadNodes(scene->mRootNode, -1, out, nodeIndex);
        ReadMeshes(scene, out);
        ReadMaterials(scene, out);
        ReadLights(scene, nodeIndex, out);
        ReadCameras(scene, nodeIndex, out);
        return true;
    }
}
