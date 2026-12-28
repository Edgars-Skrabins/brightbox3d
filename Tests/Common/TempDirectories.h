#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace BrightBox3D::Tests
{
    class TempDirectories : public ::testing::EmptyTestEventListener
    {
    public:
        static TempDirectories& Get();

        std::filesystem::path Create(const std::string& name);
        void RemoveAll();
        void MarkRemaining() const;
        static void RemoveMarked();

        void OnTestEnd(const ::testing::TestInfo& test) override;
        void OnTestProgramEnd(const ::testing::UnitTest& tests) override;

    private:
        TempDirectories() = default;

        std::vector<std::filesystem::path> m_directories;
    };
}
