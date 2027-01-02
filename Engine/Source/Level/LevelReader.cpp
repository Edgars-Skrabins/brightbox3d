#include "Level/LevelReader.h"

#include "Assets/AssetDatabase.h"
#include "Core/EngineText.h"
#include "Core/Log.h"
#include "Level/Level.h"
#include "Level/LevelAssets.h"
#include "Level/LevelFileSchema.h"
#include "Level/LevelOverrides.h"
#include "Level/LevelSerializer.h"
#include "Level/MissingComponent.h"
#include "Level/ReferenceMapping.h"
#include "Reflection/ActiveModules.h"
#include "Reflection/TypeRegistry.h"
#include "Serialization/ObjectSerializer.h"

namespace DeimosForge::Level
{
    using Serialization::FindMember;
    using Serialization::GetBool;
    using Serialization::GetString;
    using Serialization::JsonDocument;
    using Serialization::JsonValue;

    namespace
    {
        constexpr const char* EmptyProperties = "{}";

        enum class LinkPlacement
        {
            Linked,
            Embedded
        };

        class InstantiationScope
        {
        public:
            explicit InstantiationScope(const Core::Guid& asset) : m_asset(asset), m_hasBegun(LevelObjectLibrary::Get().BeginInstantiation(asset)) {}
            InstantiationScope(const InstantiationScope&) = delete;
            InstantiationScope& operator=(const InstantiationScope&) = delete;

            ~InstantiationScope()
            {
                if (m_hasBegun)
                {
                    LevelObjectLibrary::Get().EndInstantiation(m_asset);
                }
            }

            bool HasBegun() const { return m_hasBegun; }

        private:
            Core::Guid m_asset;
            bool m_hasBegun;
        };

        void ReportMissingPackage(const std::string& typeName)
        {
            if (const Reflection::TypeInfo* type = Reflection::TypeRegistry::FindInactive(typeName))
            {
                Core::Log::Warning(Core::Text(Core::EngineText::MissingTypePackage, typeName, Reflection::ActiveModules::GetMissingPackage(type->GetModuleName())));
            }
        }

        std::unique_ptr<LevelObjectComponent> CreateComponent(const std::string& typeName, const JsonValue* properties)
        {
            const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(typeName);
            if (type && type->IsA(LevelObjectComponent::StaticType()) && !type->IsA(Transform::StaticType()) && !type->IsAbstract())
            {
                std::unique_ptr<LevelObjectComponent> component(static_cast<LevelObjectComponent*>(type->CreateInstance()));
                if (component && properties)
                {
                    Serialization::DeserializeProperties(*component, *properties);
                }
                if (component)
                {
                    return component;
                }
            }
            if (type && !type->IsA(LevelObjectComponent::StaticType()))
            {
                Core::Log::Info(Core::Text(Core::EngineText::ComponentDropped, typeName, type->GetName()));
                return nullptr;
            }
            auto missing = std::make_unique<MissingComponent>();
            missing->SetMissing(typeName, properties ? Serialization::WriteJson(*properties, Serialization::JsonFormat::Compact) : EmptyProperties);
            Core::Log::Warning(Core::Text(Core::EngineText::MissingComponentType, typeName));
            ReportMissingPackage(typeName);
            return missing;
        }

        std::unique_ptr<LevelObjectComponent> ReadComponent(const JsonValue& entry)
        {
            std::unique_ptr<LevelObjectComponent> component = CreateComponent(GetString(entry, Serialization::TypeKey), FindMember(entry, LevelFileSchema::Properties));
            if (!component)
            {
                return nullptr;
            }
            Core::Guid localId = Core::Guid::Parse(GetString(entry, LevelFileSchema::Id));
            component->SetLocalId(localId.IsValid() ? localId : Core::Guid::Generate());
            component->SetEnabled(GetBool(entry, LevelFileSchema::Enabled, true));
            return component;
        }

        void ReadTransform(LevelObject& object, const JsonValue& node)
        {
            if (const JsonValue* transform = FindMember(node, LevelFileSchema::Transform))
            {
                Serialization::DeserializeProperties(object.GetTransform(), *transform);
            }
        }

        struct MissingLinkedNode
        {
            JsonDocument saved;
            JsonDocument ownChildren;
        };

        MissingLinkedNode SplitMissingLinkedNode(const JsonValue& node)
        {
            MissingLinkedNode split;
            split.saved.CopyFrom(node, split.saved.GetAllocator());
            split.ownChildren.SetArray();
            const JsonValue* children = FindMember(node, LevelFileSchema::Children);
            if (!children || !children->IsArray())
            {
                return split;
            }
            JsonValue attached(rapidjson::kArrayType);
            for (const JsonValue& child : children->GetArray())
            {
                bool isAttached = child.IsObject() && FindMember(child, LevelFileSchema::AttachTo);
                JsonDocument& owner = isAttached ? split.saved : split.ownChildren;
                JsonValue& target = isAttached ? attached : split.ownChildren;
                JsonValue copy;
                copy.CopyFrom(child, owner.GetAllocator());
                target.PushBack(copy, owner.GetAllocator());
            }
            Serialization::SetMember(split.saved, LevelFileSchema::Children, std::move(attached), split.saved.GetAllocator());
            return split;
        }

        LevelObject* AdoptMissingLinkedNode(Level& level, LevelCollection* collection, LevelObject* parent, const JsonValue& node, const Core::Guid& id, const LevelReader::ReadContext& context, const Core::Error& error)
        {
            Core::Log::Warning(Core::Text(Core::EngineText::LinkedAssetMissing, LevelObject::StaticType().GetName(), GetString(node, LevelFileSchema::LevelObjectAsset), error.GetText()));
            Core::Guid savedId = Core::Guid::Parse(GetString(node, LevelFileSchema::Id));
            std::unique_ptr<LevelObject> placeholder = std::make_unique<LevelObject>();
            placeholder->SetName(GetString(node, LevelFileSchema::Name, Core::Text(Core::EngineText::MissingNamed, LevelObject::StaticType().GetName())));
            placeholder->SetActive(GetBool(node, LevelFileSchema::Active, true));
            MissingLinkedNode split = SplitMissingLinkedNode(node);
            placeholder->SetMissingType(LevelFileSchema::MissingLevelObjectType, Serialization::WriteJson(split.saved, Serialization::JsonFormat::Compact));
            ReadTransform(*placeholder, node);
            if (context.asset.IsValid())
            {
                placeholder->SetLink({ {}, savedId, false });
            }
            LevelObjectRuntimeState state = Level::GetRuntimeState(*placeholder);
            state.object.id = id.IsValid() ? id : Core::Guid::Generate();
            Level::SetRuntimeState(*placeholder, state);
            LevelObject* adopted = level.AdoptObject(std::move(placeholder), collection, parent, Initialization::Deferred);
            if (context.bySource && savedId.IsValid())
            {
                (*context.bySource)[savedId] = adopted;
            }
            LevelReader::ReadContext childContext = context;
            for (const JsonValue& child : split.ownChildren.GetArray())
            {
                LevelReader::ReadNode(level, collection, adopted, child, childContext, false);
            }
            return adopted;
        }

        void ReadForeignChildren(Level& level, LevelCollection* collection, LevelObject& root, const JsonValue& node, const LevelObjectLinking::SourceIndex& bySource, const LevelReader::ReadContext& context)
        {
            const JsonValue* children = FindMember(node, LevelFileSchema::Children);
            if (!children || !children->IsArray())
            {
                return;
            }
            for (const JsonValue& child : children->GetArray())
            {
                auto it = bySource.find(Core::Guid::Parse(GetString(child, LevelFileSchema::AttachTo)));
                LevelObject* attach = it == bySource.end() ? &root : it->second;
                LevelReader::ReadContext childContext = context;
                LevelReader::ReadNode(level, collection, attach, child, childContext, false);
            }
        }

        void RecordSavedIds(const LevelObject& root, const Core::Guid& savedRootId, const LevelObjectLinking::SourceIndex& linked, LevelObjectLinking::SourceIndex& bySavedId)
        {
            for (const auto& [sourceId, object] : linked)
            {
                bySavedId[object == &root ? savedRootId : LevelSerializer::DeriveId(savedRootId, sourceId)] = object;
            }
        }

        void EmbedLinked(Level& level, LevelObject& root, const Core::Guid& savedRootId, const LevelObjectLinking::SourceIndex& linked, const LevelReader::ReadContext& context)
        {
            LevelObjectLinking::SourceIndex byPreviousId;
            for (const auto& [innerSourceId, object] : linked)
            {
                Core::Guid sourceId = object == &root ? savedRootId : LevelSerializer::DeriveId(savedRootId, innerSourceId);
                byPreviousId[object->GetId()] = object;
                object->SetLink({ {}, sourceId, false });
                level.ReassignId(*object, LevelSerializer::DeriveId(context.derivedRoot, sourceId));
            }
            ReferenceMapping::Remap(root, byPreviousId);
        }

        LevelObject* ReadLinkedNode(Level& level, LevelCollection* collection, LevelObject* parent, const JsonValue& node, const Core::Guid& id, const LevelReader::ReadContext& context, LinkPlacement placement)
        {
            Core::Guid asset = Core::Guid::Parse(GetString(node, LevelFileSchema::LevelObjectAsset));
            LevelObjectLibrary::Get().GetPrototype(asset);
            Core::Result<LevelObject*> instantiated = LevelReader::InstantiateAsset(level, asset, collection, parent, id, Initialization::Deferred, TemplateAccess::Allow);
            if (!instantiated)
            {
                return AdoptMissingLinkedNode(level, collection, parent, node, id, context, instantiated.GetError());
            }
            LevelObject* root = *instantiated;
            root->SetName(GetString(node, LevelFileSchema::Name, root->GetName()));
            root->SetActive(GetBool(node, LevelFileSchema::Active, root->IsActiveSelf()));
            ReadTransform(*root, node);
            LevelObjectLinking::SourceIndex bySource = LevelObjectLinking::IndexLinkedBySource(*root);
            if (const JsonValue* overrides = FindMember(node, LevelFileSchema::Overrides); overrides && overrides->IsArray())
            {
                LevelOverrides::ApplyOverrides(*overrides, bySource);
            }
            Core::Guid savedId = Core::Guid::Parse(GetString(node, LevelFileSchema::Id));
            if (context.bySource)
            {
                RecordSavedIds(*root, savedId, bySource, *context.bySource);
            }
            if (placement == LinkPlacement::Embedded)
            {
                EmbedLinked(level, *root, savedId, bySource, context);
            }
            ReadForeignChildren(level, collection, *root, node, bySource, context);
            return root;
        }

        LevelObject* ReadVariantOfTemplate(Level& level, LevelCollection* collection, LevelObject* parent, const JsonValue& node, const LevelReader::ReadContext& context)
        {
            Core::Guid parentAsset = Core::Guid::Parse(GetString(node, LevelFileSchema::LevelObjectAsset));
            const Assets::AssetRecord* record = Assets::AssetDatabase::Get().FindRecord(parentAsset);
            if (!record || record->type != Assets::AssetType::LevelObjectTemplate)
            {
                Core::Log::Error(Core::Text(Core::EngineText::VariantParentInvalid, Assets::AssetTypeName(Assets::AssetType::LevelObjectVariant), Assets::AssetTypeName(Assets::AssetType::LevelObjectTemplate)));
                return nullptr;
            }
            LevelObject* root = ReadLinkedNode(level, collection, parent, node, context.derivedRoot, context, LinkPlacement::Linked);
            if (root && root->GetMissingTypeName() == LevelFileSchema::MissingLevelObjectType)
            {
                level.DestroyObjectImmediate(root);
                return nullptr;
            }
            if (root)
            {
                root->SetLink({ context.asset, root->GetLink().sourceId, true });
            }
            return root;
        }

        std::unique_ptr<LevelObject> CreateObject(const std::string& typeName, bool& missing)
        {
            const Reflection::TypeInfo* type = Reflection::TypeRegistry::Find(typeName);
            missing = !type || !type->IsA(LevelObject::StaticType()) || type->IsAbstract();
            std::unique_ptr<LevelObject> object(missing ? nullptr : static_cast<LevelObject*>(type->CreateInstance()));
            if (!object)
            {
                missing = true;
                object = std::make_unique<LevelObject>();
            }
            return object;
        }

        Core::Guid AssignIdentity(Level& level, LevelObject& object, const Core::Guid& sourceId, const LevelReader::ReadContext& context, bool isAssetRoot)
        {
            if (context.asset.IsValid())
            {
                object.SetLink({ isAssetRoot ? context.asset : Core::Guid{}, sourceId, isAssetRoot });
                return isAssetRoot ? context.derivedRoot : LevelSerializer::DeriveId(context.derivedRoot, sourceId);
            }
            return context.freshIds || !sourceId.IsValid() ? level.NewObjectId() : sourceId;
        }

        void ReadObjectFields(LevelObject& object, const JsonValue& node, const std::string& typeName, bool missing)
        {
            object.SetName(GetString(node, LevelFileSchema::Name, LevelObject::StaticType().GetName()));
            object.SetActive(GetBool(node, LevelFileSchema::Active, true));
            const JsonValue* properties = FindMember(node, LevelFileSchema::Properties);
            if (missing)
            {
                object.SetMissingType(typeName, properties ? Serialization::WriteJson(*properties, Serialization::JsonFormat::Compact) : EmptyProperties);
                Core::Log::Warning(Core::Text(Core::EngineText::MissingObjectType, LevelObject::StaticType().GetName(), typeName, object.GetName()));
                ReportMissingPackage(typeName);
            }
            else if (properties)
            {
                Serialization::DeserializeProperties(object, *properties);
            }
            ReadTransform(object, node);
        }

        void ReadComponents(LevelObject& object, const JsonValue& node)
        {
            const JsonValue* components = FindMember(node, LevelFileSchema::Components);
            if (!components || !components->IsArray())
            {
                return;
            }
            for (const JsonValue& entry : components->GetArray())
            {
                if (std::unique_ptr<LevelObjectComponent> component = ReadComponent(entry))
                {
                    Level::AttachComponent(object, std::move(component));
                }
            }
        }

        LevelObject* InitializeIfRequested(Level& level, LevelObject* object, Initialization initialization)
        {
            if (object && initialization == Initialization::Immediate)
            {
                level.InitializeHierarchy(*object);
            }
            return object;
        }
    }

    LevelObject* LevelReader::ReadNode(Level& level, LevelCollection* collection, LevelObject* parent, const JsonValue& node, ReadContext& context, bool isAssetRoot)
    {
        if (!node.IsObject())
        {
            return nullptr;
        }
        if (FindMember(node, LevelFileSchema::LevelObjectAsset))
        {
            if (isAssetRoot)
            {
                return ReadVariantOfTemplate(level, collection, parent, node, context);
            }
            Core::Guid savedId = Core::Guid::Parse(GetString(node, LevelFileSchema::Id));
            if (context.asset.IsValid())
            {
                return ReadLinkedNode(level, collection, parent, node, LevelSerializer::DeriveId(context.derivedRoot, savedId), context, LinkPlacement::Embedded);
            }
            return ReadLinkedNode(level, collection, parent, node, context.freshIds ? level.NewObjectId() : savedId, context, LinkPlacement::Linked);
        }

        std::string typeName = GetString(node, Serialization::TypeKey, LevelObject::StaticType().GetName());
        bool missing = false;
        std::unique_ptr<LevelObject> object = CreateObject(typeName, missing);
        Core::Guid sourceId = Core::Guid::Parse(GetString(node, LevelFileSchema::Id));
        Core::Guid id = AssignIdentity(level, *object, sourceId, context, isAssetRoot);
        ReadObjectFields(*object, node, typeName, missing);
        ReadComponents(*object, node);

        LevelObjectRuntimeState state = Level::GetRuntimeState(*object);
        state.object.id = id;
        Level::SetRuntimeState(*object, state);
        LevelObject* raw = level.AdoptObject(std::move(object), collection, parent, Initialization::Deferred);
        if (context.bySource && sourceId.IsValid())
        {
            (*context.bySource)[sourceId] = raw;
        }
        if (const JsonValue* children = FindMember(node, LevelFileSchema::Children); children && children->IsArray())
        {
            for (const JsonValue& child : children->GetArray())
            {
                ReadNode(level, collection, raw, child, context, false);
            }
        }
        return raw;
    }

    Core::Result<const JsonValue*> LevelReader::FindAssetRoot(const Core::Guid& asset, std::shared_ptr<Assets::Asset>& holder, TemplateAccess templates)
    {
        Core::Result<std::shared_ptr<Assets::Asset>> loaded = Assets::AssetDatabase::Get().LoadAsset(asset);
        if (!loaded)
        {
            return loaded.GetError();
        }
        holder = std::move(*loaded);
        const JsonValue* root = nullptr;
        if (auto* variant = Reflection::Cast<LevelObjectVariantAsset>(holder.get()))
        {
            root = variant->GetRoot();
        }
        else if (auto* templateAsset = Reflection::Cast<LevelObjectTemplateAsset>(holder.get()))
        {
            if (templates == TemplateAccess::Refuse)
            {
                return Core::Error(Core::EngineText::TemplateNotPlaceable, Assets::AssetTypeName(Assets::AssetType::LevelObjectTemplate));
            }
            root = templateAsset->GetRoot();
        }
        else
        {
            return Core::Error(Core::EngineText::NotLevelObjectAsset, holder->GetPath(), Assets::AssetTypeName(Assets::AssetType::LevelObjectVariant), Assets::AssetTypeName(Assets::AssetType::LevelObjectTemplate));
        }
        if (!root)
        {
            return Core::Error(Core::EngineText::LevelObjectAssetUnreadable, Assets::AssetTypeName(holder->GetAssetType()), asset.ToString());
        }
        return root;
    }

    Core::Result<LevelObject*> LevelReader::InstantiateAsset(Level& level, const Core::Guid& asset, LevelCollection* collection, LevelObject* parent, const Core::Guid& instanceId, Initialization initialization, TemplateAccess templates)
    {
        std::shared_ptr<Assets::Asset> holder;
        Core::Result<const JsonValue*> root = FindAssetRoot(asset, holder, templates);
        if (!root)
        {
            return root.GetError();
        }
        ReadContext context;
        context.asset = asset;
        context.derivedRoot = instanceId.IsValid() ? instanceId : level.NewObjectId();
        LevelObjectLinking::SourceIndex bySource;
        context.bySource = &bySource;
        LevelObject* object = nullptr;
        {
            InstantiationScope instantiation(asset);
            if (!instantiation.HasBegun())
            {
                return Core::Error(Core::EngineText::LevelObjectContainsItself, holder->GetPath());
            }
            object = ReadNode(level, collection, parent, **root, context, true);
        }
        if (!object)
        {
            return Core::Error(Core::EngineText::LevelObjectAssetUnreadable, Assets::AssetTypeName(holder->GetAssetType()), asset.ToString());
        }
        ReferenceMapping::Remap(*object, bySource);
        return InitializeIfRequested(level, object, initialization);
    }

    void LevelReader::TagForEditing(LevelObject& node)
    {
        LevelObjectLink link;
        link.sourceId = node.GetId();
        node.SetLink(link);
        for (LevelObject* child : node.GetChildren())
        {
            TagForEditing(*child);
        }
    }

    LevelObject* LevelSerializer::ReadObject(Level& level, LevelCollection* collection, LevelObject* parent, const JsonValue& node, Initialization initialization)
    {
        LevelReader::ReadContext context;
        return InitializeIfRequested(level, LevelReader::ReadNode(level, collection, parent, node, context, false), initialization);
    }

    LevelObject* LevelSerializer::InstantiateNode(Level& level, const JsonValue& root, LevelCollection* collection, LevelObject* parent, Initialization initialization)
    {
        LevelReader::ReadContext context;
        context.freshIds = true;
        LevelObjectLinking::SourceIndex bySource;
        context.bySource = &bySource;
        LevelObject* object = LevelReader::ReadNode(level, collection, parent, root, context, false);
        if (object)
        {
            ReferenceMapping::Remap(*object, bySource);
        }
        return InitializeIfRequested(level, object, initialization);
    }

    Core::Result<LevelObject*> LevelSerializer::Instantiate(Level& level, const Core::Guid& variant, LevelCollection* collection, LevelObject* parent, const Core::Guid& instanceId, Initialization initialization)
    {
        LevelObjectLibrary::Get().GetPrototype(variant);
        return LevelReader::InstantiateAsset(level, variant, collection, parent, instanceId, initialization, TemplateAccess::Refuse);
    }

    bool LevelSerializer::ReadCollection(Level& level, LevelCollection& collection, const JsonValue& document)
    {
        if (!document.IsObject())
        {
            return false;
        }
        std::string name = GetString(document, LevelFileSchema::Name);
        if (!name.empty())
        {
            collection.SetName(name);
        }
        std::vector<LevelObject*> roots;
        if (const JsonValue* objects = FindMember(document, LevelFileSchema::Objects); objects && objects->IsArray())
        {
            for (const JsonValue& node : objects->GetArray())
            {
                if (LevelObject* object = ReadObject(level, &collection, nullptr, node, Initialization::Deferred))
                {
                    roots.push_back(object);
                }
            }
        }
        for (LevelObject* root : roots)
        {
            level.InitializeHierarchy(*root);
        }
        return true;
    }

    bool LevelSerializer::LoadCollectionInto(Level& level, const Core::Guid& collectionAsset, LevelCollection** loaded)
    {
        level.GetFileStamps().Remember(collectionAsset);
        auto asset = Assets::AssetDatabase::Get().Load<LevelCollectionAsset>(collectionAsset);
        if (!asset)
        {
            Core::Log::Error(Core::Text(Core::EngineText::CollectionLoadFailed, Assets::AssetTypeName(Assets::AssetType::LevelCollection), collectionAsset.ToString(), asset.GetError().GetText()));
            return false;
        }
        if (!asset->GetDocument().IsObject())
        {
            Core::Log::Error(Core::Text(Core::EngineText::CollectionLoadFailed, Assets::AssetTypeName(Assets::AssetType::LevelCollection), collectionAsset.ToString(), Core::Text(Core::EngineText::CollectionNotObject)));
            return false;
        }
        LevelCollection* collection = level.AddCollection(GetString(asset->GetDocument(), LevelFileSchema::Name, asset->GetName()), collectionAsset);
        bool result = ReadCollection(level, *collection, asset->GetDocument());
        collection->SetDirty(false);
        if (loaded)
        {
            *loaded = collection;
        }
        return result;
    }

    Core::Result<std::unique_ptr<Level>> LevelSerializer::LoadLevel(const Core::Guid& levelAsset)
    {
        auto asset = Assets::AssetDatabase::Get().Load<LevelAsset>(levelAsset);
        if (!asset)
        {
            return asset.GetError();
        }
        auto level = std::make_unique<Level>(asset->GetName());
        level->SetAsset(levelAsset);
        level->GetFileStamps().Remember(levelAsset);
        const JsonValue& document = asset->GetDocument();
        if (const JsonValue* settings = FindMember(document, LevelFileSchema::Settings); settings && settings->IsObject())
        {
            level->GetSettings().CopyFrom(*settings, level->GetSettings().GetAllocator());
        }
        if (const JsonValue* collections = FindMember(document, LevelFileSchema::Collections); collections && collections->IsArray())
        {
            for (const JsonValue& entry : collections->GetArray())
            {
                Core::Guid guid = Core::Guid::Parse(GetString(entry, LevelFileSchema::Collection));
                if (!LoadCollectionInto(*level, guid))
                {
                    LevelCollection* missing = level->AddCollection(GetString(entry, LevelFileSchema::Name, Core::Text(Core::EngineText::MissingNamed, Assets::AssetTypeName(Assets::AssetType::LevelCollection))), guid);
                    missing->SetContent(CollectionContent::Unreadable);
                }
            }
        }
        return level;
    }
}
