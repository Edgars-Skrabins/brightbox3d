#include "Widgets/ClickSelection.h"

#include <imgui.h>

namespace DeimosForge::Editor
{
    SelectionMode ClickSelectionMode()
    {
        const ImGuiIO& io = ImGui::GetIO();
        return io.KeyShift || io.KeyCtrl || io.KeySuper ? SelectionMode::Toggle : SelectionMode::Replace;
    }
}
