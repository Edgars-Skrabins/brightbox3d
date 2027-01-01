#pragma once

namespace DeimosForge::RHI
{
    class Device;
}

namespace DeimosForge::Rendering
{
    class GpuResourceCache;
}

namespace DeimosForge::UI
{
    class DrawList;
    class Element;
}

namespace DeimosForge::UI::DocumentPainter
{
    void Draw(const Element& root, DrawList& drawList, RHI::Device& device, Rendering::GpuResourceCache& resources);
}
