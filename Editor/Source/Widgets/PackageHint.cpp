#include "Widgets/PackageHint.h"

#include "EditorText.h"

#include <imgui.h>

namespace DeimosForge::Editor::PackageHint
{
    bool Draw(const std::string& missingPackage)
    {
        if (missingPackage.empty())
        {
            return false;
        }
        ImGui::TextWrapped("%s", Text(EditorText::PackageMissingHint, missingPackage).c_str());
        return true;
    }
}
