#include "ArenaGameMode.h"

#include "ArenaGameState.h"
#include "Core/Debug.h"

ArenaGameMode::ArenaGameMode()
{
    m_gameStateClass.Set<ArenaGameState>();
}

void ArenaGameMode::OnGameStart()
{
    DeimosForge::Debug::Log("Arena started");
}

void ArenaGameMode::OnGameUpdate(float deltaTime)
{
    m_timeRemaining = m_timeRemaining > deltaTime ? m_timeRemaining - deltaTime : 0.0f;
    if (m_restartRequested)
    {
        m_restartRequested = false;
        m_timeRemaining = m_roundLength;
        if (auto* state = DeimosForge::Reflection::Cast<ArenaGameState>(GetGameState()))
        {
            state->ResetScore();
        }
    }
}
