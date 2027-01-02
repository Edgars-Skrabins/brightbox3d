#include "EditorCreateMenu.h"

#include "Commands/CommandRegistry.h"
#include "CreateMenuRegistry.h"
#include "EditorContext.h"
#include "Framework/Camera.h"
#include "Framework/PlayerStart.h"
#include "Labels.h"
#include "ObjectIcons.h"
#include "Rendering/BuiltinAssets.h"
#include "Rendering/Light.h"
#include "Rendering/MeshRenderer.h"
#include "Sprites/SpriteRenderer.h"
#include "Tilemaps/Tilemap.h"

#include <iterator>

namespace DeimosForge::Editor
{
    namespace
    {
        constexpr float CameraSpawnHeight = 1.5f;

        template <Rendering::BuiltinPrimitive Primitive>
        const char* PrimitiveName()
        {
            return Rendering::BuiltinAssets::PrimitiveName(Primitive);
        }

        constexpr const char* (*PrimitiveNames[])() = {
            &PrimitiveName<Rendering::BuiltinPrimitive::Cube>,
            &PrimitiveName<Rendering::BuiltinPrimitive::Sphere>,
            &PrimitiveName<Rendering::BuiltinPrimitive::Plane>,
            &PrimitiveName<Rendering::BuiltinPrimitive::Quad>,
            &PrimitiveName<Rendering::BuiltinPrimitive::Cylinder>,
            &PrimitiveName<Rendering::BuiltinPrimitive::Capsule>
        };

        static_assert(std::size(PrimitiveNames) == static_cast<size_t>(Rendering::BuiltinPrimitive::Count));

        constexpr Rendering::BuiltinPrimitive MenuPrimitives[] = { Rendering::BuiltinPrimitive::Cube, Rendering::BuiltinPrimitive::Sphere, Rendering::BuiltinPrimitive::Capsule, Rendering::BuiltinPrimitive::Cylinder, Rendering::BuiltinPrimitive::Plane, Rendering::BuiltinPrimitive::Quad };

        struct LightEntry
        {
            EditorText name;
            Rendering::LightType type;
        };

        bool Is2D(const CreateMenuContext& context)
        {
            return context.editor.GetProjectService().GetProject().Is2D();
        }

        void RegisterEmptyObject(CreateMenuRegistry& registry)
        {
            registry.Register({
                .label = EditorText::EmptyLevelObject,
                .labelSubject = &TypeName<Level::LevelObject>,
                .icon = ObjectIcons::TypeIcon(Level::LevelObject::StaticType()),
                .create = [](const CreateMenuContext& context)
                {
                    context.editor.GetObjectEditService().CreateObject(Level::LevelObject::StaticType(), Level::LevelObject::StaticType().GetName(), context.parent);
                },
            });
        }

        void RegisterPrimitives(CreateMenuRegistry& registry)
        {
            for (Rendering::BuiltinPrimitive primitive : MenuPrimitives)
            {
                registry.Register({
                    .submenu = EditorText::CreateMenu3DObject,
                    .label = EditorText::PrimitiveLabel,
                    .labelSubject = PrimitiveNames[static_cast<size_t>(primitive)],
                    .icon = ObjectIcons::TypeIcon(Rendering::MeshRenderer::StaticType()),
                    .create = [primitive](const CreateMenuContext& context)
                    {
                        context.editor.GetObjectEditService().CreateModelObject(Rendering::BuiltinAssets::PrimitiveGuid(primitive), Rendering::BuiltinAssets::PrimitiveName(primitive), context.spawn, context.parent);
                    },
                });
            }
        }

        void RegisterSprites(CreateMenuRegistry& registry)
        {
            registry.Register({
                .submenu = EditorText::CreateMenu2DObject,
                .label = EditorText::SpriteName,
                .icon = ObjectIcons::TypeIcon(Sprites::SpriteRenderer::StaticType()),
                .component = &Sprites::SpriteRenderer::StaticType(),
                .create = [](const CreateMenuContext& context)
                {
                    context.editor.GetObjectEditService().CreateSpriteObject({}, Text(EditorText::SpriteName), context.spawn, context.parent);
                },
            });
            registry.Register({
                .submenu = EditorText::CreateMenu2DObject,
                .label = EditorText::TilemapName,
                .icon = ObjectIcons::TypeIcon(Tilemaps::Tilemap::StaticType()),
                .component = &Tilemaps::Tilemap::StaticType(),
                .create = [](const CreateMenuContext& context)
                {
                    context.editor.GetObjectEditService().CreateTilemapObject(Text(EditorText::TilemapName), context.parent ? context.parent->GetTransform().GetPosition() : Math::Vector3(), context.parent);
                },
            });
        }

        void RegisterLights(CreateMenuRegistry& registry)
        {
            const LightEntry lights[] = {
                { EditorText::DirectionalLight, Rendering::LightType::Directional },
                { EditorText::PointLight, Rendering::LightType::Point },
                { EditorText::SpotLight, Rendering::LightType::Spot }
            };
            for (const LightEntry& light : lights)
            {
                registry.Register({
                    .submenu = EditorText::CreateMenuLight,
                    .label = light.name,
                    .icon = ObjectIcons::TypeIcon(Rendering::Light::StaticType()),
                    .create = [type = light.type](const CreateMenuContext& context)
                    {
                        context.editor.GetObjectEditService().CreateLight(type);
                    },
                });
            }
        }

        void RegisterScript(CreateMenuRegistry& registry)
        {
            registry.Register({
                .label = EditorText::ScriptEntryLabel,
                .icon = Icon::FileCode,
                .create = [](const CreateMenuContext&) { CommandRegistry::Get().Execute(CommandId::NewScript); },
            });
        }

        void RegisterPlacements(CreateMenuRegistry& registry)
        {
            registry.RegisterPlacement(Framework::PlayerStart::StaticType(), [](Level::LevelObject& object, const CreateMenuContext& context)
            {
                if (Is2D(context))
                {
                    object.GetTransform().SetPosition({ context.spawn.x, context.spawn.y, 0.0f });
                    return;
                }
                object.GetTransform().SetPosition({ context.spawn.x, 0.0f, context.spawn.z });
            });
            registry.RegisterPlacement(Framework::Camera::StaticType(), [](Level::LevelObject& object, const CreateMenuContext& context)
            {
                if (Is2D(context))
                {
                    static_cast<Framework::Camera&>(object).ConfigureFor2D();
                    object.GetTransform().SetPosition({ context.spawn.x, context.spawn.y, Framework::Camera::Default2DDepth });
                    return;
                }
                object.GetTransform().SetPosition(context.spawn + Math::Vector3(0.0f, CameraSpawnHeight, 0.0f));
            });
        }
    }

    void RegisterEditorCreateMenu()
    {
        CreateMenuRegistry& registry = CreateMenuRegistry::Get();
        registry.Clear();
        RegisterEmptyObject(registry);
        RegisterPrimitives(registry);
        RegisterSprites(registry);
        RegisterLights(registry);
        RegisterScript(registry);
        RegisterPlacements(registry);
    }
}
