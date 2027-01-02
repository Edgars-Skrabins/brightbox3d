#pragma once

#include "Common/TestUtilities.h"
#include "EditorContext.h"
#include "Runtime/EnginePackages.h"
#include "Runtime/Project.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace DeimosForge::Tests
{
    class ProjectFixture : public ::testing::Test
    {
    protected:
        void SetUp() override
        {
            m_root = MakeTempDirectory("Editor");
            ASSERT_TRUE(Succeeded(Runtime::Project::Create(m_root, "EditorTest")));
            ASSERT_TRUE(Succeeded(Runtime::EnginePackages::AllPackages().Save(m_root)));
            ASSERT_TRUE(Succeeded(m_context.GetProjectService().OpenProject(m_root)));
        }

        void TearDown() override
        {
            m_context.GetProjectService().CloseProject();
            std::error_code error;
            std::filesystem::remove_all(m_root, error);
        }

        std::filesystem::path m_root;
        Editor::EditorContext m_context;
    };
}
