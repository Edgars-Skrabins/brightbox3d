#pragma once

#include "Framework/PlayerStart.h"
#include "Level/LevelObject.h"

#include <cstddef>
#include <cstdint>
#include <new>

namespace DeimosForge::Tests
{
    BrightClass()
    class TestSpawnPoint : public Framework::PlayerStart
    {
        BrightBody()
    };

    BrightClass()
    class TestGameObject : public Level::LevelObject
    {
        BrightBody()
    };

    BrightClass()
    class UnreadableOnceDeleted : public Level::LevelObject
    {
        BrightBody()
    public:
        static void operator delete(void* memory, std::size_t size)
        {
            constexpr std::uintptr_t InvalidAddress = 0xDDDD000000000000;
            volatile std::uintptr_t* words = static_cast<std::uintptr_t*>(memory);
            for (std::size_t index = 0; index < size / sizeof(std::uintptr_t); ++index)
            {
                words[index] = InvalidAddress + index * sizeof(std::uintptr_t);
            }
            ::operator delete(memory);
        }
    };
}
