#include "Widgets/ClickSelection.h"

#include <imgui.h>

namespace BrightBox3D::Editor
{
    SelectionMode ClickSelectionMode()
    {
        const ImGuiIO& io = ImGui::GetIO();
        return io.KeyShift || io.KeyCtrl || io.KeySuper ? SelectionMode::Toggle : SelectionMode::Replace;
    }
}
