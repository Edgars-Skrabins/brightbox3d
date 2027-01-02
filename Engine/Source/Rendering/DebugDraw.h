#pragma once

#include "Math/Color.h"
#include "Math/Geometry.h"

#include <cstdint>
#include <vector>

namespace DeimosForge::Rendering
{
    struct LineVertex
    {
        Math::Vector3 position;
        uint32_t color = 0xFFFFFFFF;
    };

    enum class DepthTest
    {
        On,
        Off
    };

    enum class LineVisibility
    {
        EveryView,
        EditorViews
    };

    class DebugDraw
    {
    public:
        static constexpr int CircleSegments = 32;

        static void Line(const Math::Vector3& from, const Math::Vector3& to, const Math::Color& color = Math::Color::White(), float duration = 0.0f, DepthTest depthTest = DepthTest::On);
        static void Ray(const Math::Vector3& origin, const Math::Vector3& direction, const Math::Color& color = Math::Color::White(), float duration = 0.0f);
        static void Box(const Math::Vector3& center, const Math::Vector3& extents, const Math::Color& color = Math::Color::White(), float duration = 0.0f);
        static void WireBox(const Math::Matrix4& transform, const Math::Vector3& extents, const Math::Color& color, float duration = 0.0f, DepthTest depthTest = DepthTest::On);
        static void Sphere(const Math::Vector3& center, float radius, const Math::Color& color = Math::Color::White(), float duration = 0.0f);
        static void Circle(const Math::Vector3& center, const Math::Vector3& normal, float radius, const Math::Color& color, int segments = CircleSegments, DepthTest depthTest = DepthTest::On, float duration = 0.0f);
        static void Cone(const Math::Vector3& apex, const Math::Vector3& direction, float length, float angleDegrees, const Math::Color& color, DepthTest depthTest = DepthTest::On);
        static void Frustum(const Math::Matrix4& inverseViewProjection, const Math::Color& color, DepthTest depthTest = DepthTest::On);

        static const std::vector<LineVertex>& GetLines(LineVisibility visibility, DepthTest depthTest) { return Lines(visibility, depthTest); }
        static void Advance(float deltaTime);
        static void Clear();

    private:
        static std::vector<LineVertex>& Lines(LineVisibility visibility, DepthTest depthTest);
    };

    class EditorLineScope
    {
    public:
        EditorLineScope();
        ~EditorLineScope();
        EditorLineScope(const EditorLineScope&) = delete;
        EditorLineScope& operator=(const EditorLineScope&) = delete;

    private:
        LineVisibility m_previous;
    };
}
