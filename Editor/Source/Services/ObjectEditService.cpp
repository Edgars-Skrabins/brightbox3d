#include "Services/ObjectEditService.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "EditorContext.h"
#include "EditorText.h"
#include "Geometry/ModelAsset.h"
#include "Labels.h"
#include "Level/LevelFileSchema.h"
#include "Level/LevelSerializer.h"
#include "Physics/Collider.h"
#include "Reflection/ActiveModules.h"
#include "Rendering/Light.h"
#include "Rendering/MeshRenderer.h"
#include "Sprites/SpriteRenderer.h"
#include "Tilemaps/Tilemap.h"

#include <algorithm>
#include <iterator>

namespace DeimosForge::Editor
{
    using Level::LevelCollection;
    using Level::LevelObject;
    using Level::LevelSerializer;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;

    namespace
    {
        constexpr char SourceLinksKey[] = "$sourceLinks";
        constexpr float DirectionalLightIntensity = 2.5f;
        constexpr float LocalLightIntensity = 10.0f;
        constexpr Math::Vector3 DirectionalLightAngles{ 50.0f, -30.0f, 0.0f };
        constexpr Math::Vector3 LocalLightPosition{ 0.0f, 2.0f, 0.0f };
        constexpr Math::Vector3 SpotLightAngles{ 90.0f, 0.0f, 0.0f };

        EditorText LightName(Rendering::LightType type)
        {
            switch (type)
            {
            case Rendering::LightType::Directional:
                return EditorText::DirectionalLight;
            case Rendering::LightType::Point:
                return EditorText::PointLight;
            case Rendering::LightType::Spot:
                return EditorText::SpotLight;
            }
            return EditorText::PointLight;
        }

        bool IsInSubtree(const LevelObject& object, const LevelObject& root)
        {
            return &object == &root || object.IsDescendantOf(&root);
        }

        void WriteSourceLinks(const LevelObject& object, const LevelObject& root, JsonValue& links, Serialization::JsonAllocator& allocator)
        {
            const Level::LevelObjectLink& link = object.GetLink();
            const LevelObject* linkRoot = object.GetLinkRoot();
            if (!link.isRoot && link.sourceId.IsValid() && !(linkRoot && IsInSubtree(*linkRoot, root)))
            {
                Serialization::SetMember(links, object.GetId().ToString().c_str(), Serialization::MakeString(link.sourceId.ToString(), allocator), allocator);
            }
            for (const LevelObject* child : object.GetChildren())
            {
                WriteSourceLinks(*child, root, links, allocator);
            }
        }

        void ReadSourceLinks(Level::Level& level, const JsonValue& snapshot)
        {
            const JsonValue* links = Serialization::FindMember(snapshot, SourceLinksKey);
            if (!links || !links->IsObject())
            {
                return;
            }
            for (auto entry = links->MemberBegin(); entry != links->MemberEnd(); ++entry)
            {
                if (LevelObject* object = level.FindObject(Core::Guid::Parse(entry->name.GetString())))
                {
                    object->SetLink({ {}, Core::Guid::Parse(entry->value.GetString()), false });
                }
            }
        }
    }

    void ObjectEditService::Snapshot(const LevelObject& object, JsonDocument& document)
    {
        LevelSerializer::WriteObject(object, document, document.GetAllocator(), Level::LinkWriting::Preserve);
        JsonValue links(rapidjson::kObjectType);
        WriteSourceLinks(object, object, links, document.GetAllocator());
        if (!links.ObjectEmpty())
        {
            Serialization::SetMember(document, SourceLinksKey, std::move(links), document.GetAllocator());
        }
    }

    LevelObject* ObjectEditService::RestoreSnapshot(const JsonValue& snapshot, const Core::Guid& parentId, std::optional<size_t> collectionIndex, size_t siblingIndex)
    {
        Level::Level* level = m_context.GetLevelService().GetEditLevel();
        if (!level)
        {
            return nullptr;
        }
        Core::Guid id = Core::Guid::Parse(Serialization::GetString(snapshot, Level::LevelFileSchema::Id));
        if (LevelObject* existing = level->FindObject(id))
        {
            level->DestroyObjectImmediate(existing);
        }
        LevelObject* parent = parentId.IsValid() ? level->FindObject(parentId) : nullptr;
        LevelCollection* collection = m_context.GetLevelService().GetCollectionByIndex(collectionIndex);
        JsonDocument node;
        node.CopyFrom(snapshot, node.GetAllocator());
        node.RemoveMember(SourceLinksKey);
        LevelObject* restored = LevelSerializer::ReadObject(*level, collection, parent, node, Level::Initialization::Immediate);
        if (restored)
        {
            ReadSourceLinks(*level, snapshot);
            restored->SetSiblingIndex(siblingIndex);
            m_context.GetLevelService().MarkDirty(*restored);
        }
        m_context.GetLevelService().BumpLevelRevision();
        return restored;
    }

    bool ObjectEditService::ApplyPropertyToAsset(LevelObject& object, Level::LevelObjectComponent* component, const std::string& property)
    {
        LevelObject* linkRoot = object.GetLinkRoot();
        return linkRoot && ApplyUndoably(*linkRoot, [&] { return LevelSerializer::ApplyPropertyToAsset(object, component, property); });
    }

    bool ObjectEditService::ApplyAllToAsset(LevelObject& linkRoot)
    {
        return ApplyUndoably(linkRoot, [&] { return LevelSerializer::ApplyAllToAsset(linkRoot); });
    }

    bool ObjectEditService::ApplyUndoably(LevelObject& linkRoot, const std::function<bool()>& apply)
    {
        Assets::AssetDatabase& database = Assets::AssetDatabase::Get();
        Core::Guid asset = linkRoot.GetLink().asset;
        Core::Guid instance = linkRoot.GetId();
        const Assets::AssetRecord* record = database.FindRecord(asset);
        if (!record)
        {
            return false;
        }
        std::filesystem::path source = database.GetAbsolutePath(*record);
        std::optional<std::string> sourceBefore = Core::FileSystem::ReadText(source);
        Serialization::JsonDocument instanceBefore;
        Snapshot(linkRoot, instanceBefore);
        if (!sourceBefore || !apply())
        {
            return false;
        }
        if (std::optional<std::string> sourceAfter = Core::FileSystem::ReadText(source))
        {
            m_context.GetUndoService().RecordAppliedOverrides(asset, *sourceBefore, *sourceAfter, instance, instanceBefore);
        }
        return true;
    }

    LevelObject* ObjectEditService::ResolveParent(LevelObject* parent) const
    {
        return parent ? parent : m_context.GetLevelObjectEditService().GetEditedRoot();
    }

    LevelObject* ObjectEditService::CreateObject(const Reflection::TypeInfo& type, const std::string& name, LevelObject* parent)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        parent = ResolveParent(parent);
        Core::Result<LevelObject*> created = level->CreateObject(type, parent ? parent->GetCollection() : m_context.GetLevelService().GetActiveCollection(), parent);
        if (!created)
        {
            Core::Log::Error(created.GetError().GetText());
            return nullptr;
        }
        LevelObject* object = *created;
        object->SetName(name);
        m_context.GetUndoService().RecordCreation({ object }, Text(EditorText::UndoCreate, name));
        m_context.GetSelectionService().Select(object->GetId());
        return object;
    }

    LevelObject* ObjectEditService::CreateEmpty(const std::string& name, const Math::Vector3& position, LevelObject* parent)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        parent = ResolveParent(parent);
        LevelObject* object = *level->CreateObject(LevelObject::StaticType(), parent ? parent->GetCollection() : m_context.GetLevelService().GetActiveCollection(), parent);
        object->SetName(name);
        object->GetTransform().SetPosition(position);
        return object;
    }

    void ObjectEditService::FinishCreation(LevelObject& object)
    {
        m_context.GetUndoService().RecordCreation({ &object }, Text(EditorText::UndoCreate, object.GetName()));
        m_context.GetSelectionService().Select(object.GetId());
    }

    LevelObject* ObjectEditService::CreateSpriteObject(const Core::Guid& sheet, const std::string& name, const Math::Vector3& position, LevelObject* parent)
    {
        LevelObject* object = CreateEmpty(name, position, parent);
        if (object)
        {
            object->AddComponent<Sprites::SpriteRenderer>()->SetSheet(Assets::AssetReference<Sprites::SpriteSheet>(sheet));
            FinishCreation(*object);
        }
        return object;
    }

    LevelObject* ObjectEditService::CreateTilemapObject(const std::string& name, const Math::Vector3& position, LevelObject* parent)
    {
        LevelObject* object = CreateEmpty(name, position, parent);
        if (object)
        {
            Core::Result<Tilemaps::Tilemap*> tilemap = object->AddComponent<Tilemaps::Tilemap>();
            if (!tilemap)
            {
                Core::Log::Error(tilemap.GetError().GetText());
            }
            if (Reflection::ActiveModules::IsActive(Physics::Collider::StaticType().GetModuleName()))
            {
                object->AddComponent<Physics::Collider>()->SetShape(Physics::ColliderShape::Tilemap);
            }
            FinishCreation(*object);
        }
        return object;
    }

    LevelObject* ObjectEditService::CreateModelObject(const Core::Guid& model, const std::string& name, const Math::Vector3& position, LevelObject* parent)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        auto asset = Assets::AssetDatabase::Get().Load<Geometry::ModelAsset>(model);
        if (!asset)
        {
            Assets::ReportLoadFailure(asset.GetError());
            return nullptr;
        }
        parent = ResolveParent(parent);
        LevelCollection* collection = parent ? parent->GetCollection() : m_context.GetLevelService().GetActiveCollection();
        LevelObject* root = *level->CreateObject(LevelObject::StaticType(), collection, parent);
        root->SetName(name);
        root->GetTransform().SetPosition(position);
        const auto& nodes = asset->GetNodes();
        if (nodes.size() <= 1)
        {
            auto* renderer = *root->AddComponent<Rendering::MeshRenderer>();
            renderer->SetModel(Assets::AssetReference<Geometry::ModelAsset>(model));
            renderer->SetMeshIndex(nodes.empty() ? 0 : std::max(nodes[0].mesh, 0));
            if (!nodes.empty())
            {
                Level::Transform& transform = root->GetTransform();
                transform.SetLocalPosition(transform.GetLocalPosition() + nodes[0].position);
                transform.SetLocalRotation({ nodes[0].rotation.x, nodes[0].rotation.y, nodes[0].rotation.z, nodes[0].rotation.w });
                transform.SetLocalScale(nodes[0].scale);
            }
        }
        else
        {
            std::vector<LevelObject*> created(nodes.size(), nullptr);
            for (size_t i = 0; i < nodes.size(); ++i)
            {
                const Geometry::ModelNode& node = nodes[i];
                LevelObject* nodeParent = node.parent >= 0 && created[static_cast<size_t>(node.parent)] ? created[static_cast<size_t>(node.parent)] : root;
                LevelObject* object = *level->CreateObject(LevelObject::StaticType(), collection, nodeParent);
                object->SetName(node.name.empty() ? std::string(Text(EditorText::DefaultNodeName)) : node.name);
                object->GetTransform().SetLocalPosition(node.position);
                object->GetTransform().SetLocalRotation({ node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w });
                object->GetTransform().SetLocalScale(node.scale);
                if (node.mesh >= 0)
                {
                    auto* renderer = *object->AddComponent<Rendering::MeshRenderer>();
                    renderer->SetModel(Assets::AssetReference<Geometry::ModelAsset>(model));
                    renderer->SetMeshIndex(node.mesh);
                }
                created[i] = object;
            }
        }
        m_context.GetUndoService().RecordCreation({ root }, Text(EditorText::UndoCreate, name));
        m_context.GetSelectionService().Select(root->GetId());
        return root;
    }

    LevelObject* ObjectEditService::InstantiateLevelObject(const Core::Guid& asset, const Math::Vector3& position, LevelObject* parent)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        parent = ResolveParent(parent);
        Core::Result<LevelObject*> instantiated = LevelSerializer::Instantiate(*level, asset, parent ? parent->GetCollection() : m_context.GetLevelService().GetActiveCollection(), parent);
        if (!instantiated)
        {
            Core::Log::Error(instantiated.GetError().GetText());
            return nullptr;
        }
        LevelObject* object = *instantiated;
        object->GetTransform().SetPosition(position);
        m_context.GetUndoService().RecordCreation({ object }, Text(EditorText::UndoPlace, object->GetName()));
        m_context.GetSelectionService().Select(object->GetId());
        return object;
    }

    bool ObjectEditService::CanAddComponents(const LevelObject& object)
    {
        return object.GetMissingTypeName() != Level::LevelFileSchema::MissingLevelObjectType;
    }

    Core::Result<Level::LevelObjectComponent*> ObjectEditService::AddComponent(LevelObject& object, const Reflection::TypeInfo& type)
    {
        if (!CanAddComponents(object))
        {
            return Core::Error(Core::EngineText::MissingAssetNoComponents, TypeName<LevelObject>());
        }
        JsonDocument before;
        Snapshot(object, before);
        Core::Result<Level::LevelObjectComponent*> component = object.AddComponent(type);
        if (component)
        {
            m_context.GetUndoService().RecordObjectChange(object.GetId(), before, Text(EditorText::UndoAddComponent, type.GetName()));
            m_context.GetLevelService().MarkDirty(object);
        }
        return component;
    }

    LevelObject* ObjectEditService::CreateLight(Rendering::LightType type)
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return nullptr;
        }
        LevelObject* object = *level->CreateObject(LevelObject::StaticType(), m_context.GetLevelService().GetActiveCollection(), ResolveParent(nullptr));
        object->SetName(Text(LightName(type)));
        auto* light = *object->AddComponent<Rendering::Light>();
        light->SetLightType(type);
        if (type == Rendering::LightType::Directional)
        {
            light->SetIntensity(DirectionalLightIntensity);
            object->GetTransform().SetLocalEulerAngles(DirectionalLightAngles);
        }
        else
        {
            light->SetIntensity(LocalLightIntensity);
            object->GetTransform().SetLocalPosition(LocalLightPosition);
            if (type == Rendering::LightType::Spot)
            {
                object->GetTransform().SetLocalEulerAngles(SpotLightAngles);
            }
        }
        m_context.GetUndoService().RecordCreation({ object }, Text(EditorText::UndoCreate, object->GetName()));
        m_context.GetSelectionService().Select(object->GetId());
        return object;
    }

    bool ObjectEditService::IsInstanceChild(const LevelObject& object) const
    {
        return object.IsLinked() && !object.GetLink().isRoot && object.GetLinkRoot() && !m_context.GetLevelService().IsPlaying();
    }

    std::vector<LevelObject*> ObjectEditService::GetSelectedRoots() const
    {
        std::vector<LevelObject*> objects = m_context.GetSelectionService().GetSelectedObjects();
        if (m_context.GetLevelObjectEditService().IsEditingLevelObject())
        {
            std::erase_if(objects, [](const LevelObject* object) { return object->GetParent() == nullptr; });
        }
        std::vector<LevelObject*> roots;
        std::ranges::copy_if(objects, std::back_inserter(roots), [&](const LevelObject* object)
        {
            return std::ranges::none_of(objects, [&](const LevelObject* other) { return object->IsDescendantOf(other); });
        });
        return roots;
    }

    void ObjectEditService::DeleteSelection()
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return;
        }
        std::vector<LevelObject*> roots = GetSelectedRoots();
        if (roots.empty())
        {
            return;
        }
        if (std::ranges::any_of(roots, [this](const LevelObject* object) { return IsInstanceChild(*object); }))
        {
            Core::Log::Warning(Text(EditorText::CannotDeleteInstanceChild, TypeName<Level::LevelObject>(), TypeName<Level::LevelObject>()));
            return;
        }
        m_context.GetUndoService().RecordDeletion(roots);
        for (LevelObject* object : roots)
        {
            if (m_context.GetLevelService().IsPlaying())
            {
                level->DestroyObject(object);
            }
            else
            {
                level->DestroyObjectImmediate(object);
            }
        }
        m_context.GetSelectionService().ClearSelection();
        m_context.GetLevelService().BumpLevelRevision();
    }

    void ObjectEditService::DuplicateSelection()
    {
        Level::Level* level = m_context.GetLevelService().GetActiveLevel();
        if (!level)
        {
            return;
        }
        std::vector<LevelObject*> duplicates;
        for (LevelObject* object : GetSelectedRoots())
        {
            JsonDocument snapshot;
            LevelSerializer::WriteObject(*object, snapshot, snapshot.GetAllocator(), Level::LinkWriting::Preserve);
            LevelObject* copy = LevelSerializer::InstantiateNode(*level, snapshot, object->GetCollection(), object->GetParent(), Level::Initialization::Immediate);
            if (copy)
            {
                copy->SetName(object->GetName());
                copy->SetSiblingIndex(object->GetSiblingIndex() + 1);
                duplicates.push_back(copy);
            }
        }
        m_context.GetUndoService().RecordCreation(duplicates, Text(EditorText::Duplicate));
        m_context.GetSelectionService().ClearSelection();
        for (LevelObject* copy : duplicates)
        {
            m_context.GetSelectionService().Select(copy->GetId(), SelectionMode::Toggle);
        }
        m_context.GetLevelService().BumpLevelRevision();
    }

    void ObjectEditService::Reparent(LevelObject& object, LevelObject* parent, LevelCollection* collection, std::optional<size_t> siblingPosition)
    {
        parent = ResolveParent(parent);
        if (parent == &object || (parent && parent->IsDescendantOf(&object)))
        {
            return;
        }
        if (IsInstanceChild(object))
        {
            Core::Log::Warning(Text(EditorText::CannotMoveInstanceChild, TypeName<Level::LevelObject>(), TypeName<Level::LevelObject>()));
            return;
        }
        ObjectLocation from = LocateObject(m_context, object, LocationSnapshot::Skip);
        m_context.GetLevelService().MarkDirty(object);
        if (parent)
        {
            object.SetParent(parent, Level::ParentTransform::KeepWorld, siblingPosition);
        }
        else
        {
            object.SetParent(nullptr, Level::ParentTransform::KeepWorld);
            m_context.GetLevelService().GetActiveLevel()->SetRootCollection(object, collection ? collection : object.GetCollection(), siblingPosition);
        }
        m_context.GetLevelService().MarkDirty(object);
        m_context.GetUndoService().RecordReparent(object, from);
        m_context.GetLevelService().BumpLevelRevision();
    }
}
