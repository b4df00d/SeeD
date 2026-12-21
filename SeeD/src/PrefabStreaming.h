#pragma once

namespace Components
{
    // A placeholder: PrefabStreaming loads `file` under it while the camera is within loadDistance.
    struct Prefab : ComponentBase<Prefab>
    {
        #define ECS_PREFAB_PATH 256
        char file[ECS_PREFAB_PATH] = {}; // @text
        float loadDistance = 50.0f; // @drag(0.5, 0, 100000)
    };
}

namespace Systems
{
    struct PrefabStreaming : SystemBase
    {
        struct Instance { World::LoadResult load; bool loaded = false; };
        std::unordered_map<uint, Instance> instances; // key = placeholder entity id
        float3 cameraPos = float3(0);

        PrefabStreaming(Engine& engine) : SystemBase(engine, SystemTypeId<PrefabStreaming>(), {}, Phase::exclusive) {}
        void Off() override { UnloadAll(); }

        bool FindCamera(World* world)
        {
            uint camBucket = Components::MaskToBucket(Components::Camera::mask);
            uint trBucket = Components::MaskToBucket(Components::Transform::mask);
            for (uint pi = 0; pi < world->components.size(); pi++)
            {
                World::Pool& pool = world->components[pi];
                if (pool.count == 0 || !pool.mask[camBucket] || !pool.mask[trBucket]) continue;
                World::EntitySlot slot{ 0, 0, pi, 0 };
                cameraPos = slot.Get<Components::Transform>().position;
                return true;
            }
            return false;
        }

        void Unload(Instance& inst)
        {
            world.Unload(inst.load);
            inst.loaded = false;
        }

        void UnloadAll()
        {
            for (auto& kv : instances)
                if (kv.second.loaded) Unload(kv.second);
        }

        static void ParentUnder(World::Entity child, World::Entity parent)
        {
            if (!child.IsValid() || !child.Has<Components::Transform>()) return;
            if (!child.Has<Components::Parent>()) child.Add(Components::Parent::mask);
            child.Get<Components::Parent>().entity.Set(parent);
        }

        void Update(World* world) override
        {
            ZoneScoped;
            if (!playing) { UnloadAll(); return; }
            if (!FindCamera(world)) return;

            uint prefabBucket = Components::MaskToBucket(Components::Prefab::mask);
            uint trBucket = Components::MaskToBucket(Components::Transform::mask);

            World::EntityList placeholders = world->Query(Components::Prefab::mask, 0, true);
            for (auto& eb : placeholders)
            {
                World::Entity e = eb;
                if (!e.IsValid()) continue;
                auto& pf = e.Get<Components::Prefab>();
                auto& tr = e.Get<Components::Transform>();
                float d = length(tr.position - cameraPos);
                Instance& inst = instances[e.id];
                if (!inst.loaded && pf.file[0] != 0 && d < pf.loadDistance)
                {
                    inst.load = world->Load(String(pf.file));
                    World::Entity root = inst.load.root;
                    if (root.IsValid())
                    {
                        ParentUnder(root, e);
                    }
                    else
                    {
                        std::unordered_set<uint> createdIds;
                        for (auto& ceb : inst.load.created) createdIds.insert(ceb.id);
                        for (auto& ceb : inst.load.created)
                        {
                            World::Entity child = ceb;
                            if (!child.IsValid() || !child.Has<Components::Transform>()) continue;
                            if (child.Has<Components::Parent>())
                            {
                                auto& pe = child.Get<Components::Parent>().entity;
                                if (pe.IsValid() && createdIds.count(pe.id)) continue; // child of another loaded entity
                            }
                            ParentUnder(child, e);
                        }
                    }
                    inst.loaded = true;
                    world->StructureChanged();
                }
                else if (inst.loaded && d > pf.loadDistance * 1.1f)
                {
                    Unload(inst);
                }
            }
        }
    };

}
