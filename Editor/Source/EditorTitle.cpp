#include "EditorTitle.h"

#include "Core/EngineInfo.h"
#include "EditorContext.h"
#include "EditorText.h"

namespace BrightBox3D::Editor::EditorTitle
{
    std::string Make(const EditorContext& context)
    {
        std::string title = Core::EngineName;
        if (!context.GetProjectService().HasProject())
        {
            return title;
        }
        const LevelService& levels = context.GetLevelService();
        title += " - " + context.GetProjectService().GetProject().GetName();
        if (const Level::Level* level = levels.GetEditLevel())
        {
            title += " - " + level->GetName() + (levels.IsDirty() ? "*" : "");
        }
        if (levels.IsPlaying())
        {
            title += Text(EditorText::PlayModeTitleSuffix);
        }
        return title;
    }
}
