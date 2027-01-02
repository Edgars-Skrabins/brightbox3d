#include "Reflection/GameCall.h"

#include "Core/EngineText.h"
#include "Core/Profiler.h"

#include <exception>
#include <optional>

namespace DeimosForge::Reflection
{
    namespace
    {
        struct RunningCall
        {
            const EngineObject* object = nullptr;
            const TypeInfo* type = nullptr;
            GameCallback callback = GameCallback::Count;
        };

        thread_local RunningCall s_running;

        class RunningScope
        {
        public:
            explicit RunningScope(const RunningCall& call) : m_previous(s_running) { s_running = call; }
            ~RunningScope() { s_running = m_previous; }

            RunningScope(const RunningScope&) = delete;
            RunningScope& operator=(const RunningScope&) = delete;

        private:
            RunningCall m_previous;
        };

        GameError Describe(const RunningCall& call)
        {
            GameError error;
            error.callback = call.callback;
            std::optional<Core::Fault> unreadable = Core::FaultGuard::Run([&]
            {
                if (call.type)
                {
                    error.typeName = call.type->GetName();
                }
                else if (call.object)
                {
                    error.typeName = call.object->GetType().GetName();
                    error.object = call.object->GetIdentity();
                }
            });
            if (unreadable)
            {
                error.object = {};
            }
            return error;
        }

        void ReportFault(const Core::Fault& fault, const RunningCall& call)
        {
            GameErrors::ReportFault(fault, Describe(call));
        }

        void ReportException(const RunningCall& call, const std::string& message)
        {
            GameError error = Describe(call);
            error.message = message;
            GameErrors::ReportException(Core::FaultGuard::CurrentExceptionFrames(), std::move(error));
        }
    }

    bool GameCall::InvokeCatching(EngineObject& object, GameCallback callback, Step step, void* context)
    {
        RunningScope scope({ &object, nullptr, callback });
        try
        {
            step(context);
            return true;
        }
        catch (const std::exception& exception)
        {
            Fail(object, callback, exception.what());
        }
        catch (...)
        {
            Fail(object, callback, Core::Text(Core::EngineText::UnknownException));
        }
        return false;
    }

    void GameCall::Fail(EngineObject& object, GameCallback callback, const std::string& message)
    {
        if (DisablesObjectOnFailure(callback))
        {
            object.m_engineState.hasFailed = true;
        }
        ReportException({ &object, nullptr, callback }, message);
    }

    bool GameCall::InvokeStep(EngineObject& object, GameCallback callback, Step step, void* context)
    {
        if (object.m_engineState.hasFailed && !RunsAfterFailure(callback))
        {
            return false;
        }
        if (Core::FaultGuard::IsActive())
        {
            return InvokeCatching(object, callback, step, context);
        }
        RunningCall previous = s_running;
        bool succeeded = false;
        std::optional<Core::Fault> fault = Core::FaultGuard::Run([&] { succeeded = InvokeCatching(object, callback, step, context); });
        if (fault)
        {
            RunningCall interrupted = s_running;
            s_running = previous;
            object.m_engineState.hasFailed = true;
            ReportFault(*fault, interrupted);
        }
        return succeeded;
    }

    void GameCall::ReportStepFault(const Core::Fault& fault)
    {
        RunningCall interrupted = s_running;
        s_running = {};
        ReportFault(fault, interrupted);
    }

    EngineObject* GameCall::Create(const TypeInfo& type, TypeInfo::Factory factory)
    {
        RunningCall previous = s_running;
        RunningCall call{ nullptr, &type, GameCallback::Constructor };
        EngineObject* created = nullptr;
        auto construct = [&]
        {
            RunningScope scope(call);
            try
            {
                created = factory();
            }
            catch (const std::exception& exception)
            {
                ReportException(call, exception.what());
            }
            catch (...)
            {
                ReportException(call, Core::Text(Core::EngineText::UnknownException));
            }
        };
        if (Core::FaultGuard::IsActive())
        {
            construct();
            return created;
        }
        if (std::optional<Core::Fault> fault = Core::FaultGuard::Run(construct))
        {
            RunningCall interrupted = s_running;
            s_running = previous;
            ReportFault(*fault, interrupted);
            return nullptr;
        }
        return created;
    }

    void GameCall::Delete(std::unique_ptr<EngineObject> object)
    {
        if (!object)
        {
            return;
        }
        RunningCall previous = s_running;
        RunningCall call{ nullptr, &object->GetType(), GameCallback::Destructor };
        EngineObject* released = object.release();
        auto destroy = [&]
        {
            RunningScope scope(call);
            delete released;
        };
        if (Core::FaultGuard::IsActive())
        {
            destroy();
            return;
        }
        if (std::optional<Core::Fault> fault = Core::FaultGuard::Run(destroy))
        {
            RunningCall interrupted = s_running;
            s_running = previous;
            ReportFault(*fault, interrupted);
        }
    }

    bool GameCall::Run(EngineObject& object, GameCallback callback)
    {
        return Invoke(object, callback, [&]
        {
            switch (callback)
            {
            case GameCallback::Initialize:
                object.OnInitialize();
                break;
            case GameCallback::GameLoad:
                object.OnGameLoad();
                break;
            case GameCallback::GameStart:
                object.OnGameStart();
                break;
            case GameCallback::Enable:
                object.OnEnable();
                break;
            case GameCallback::Disable:
                object.OnDisable();
                break;
            case GameCallback::GameEnd:
                object.OnGameEnd();
                break;
            case GameCallback::Destroy:
                object.OnDestroy();
                break;
            case GameCallback::PropertiesChanged:
                object.OnPropertiesChanged();
                break;
            default:
                break;
            }
        });
    }

    void GameCall::CallUpdate(EngineObject& object, GameCallback callback, float deltaTime)
    {
        switch (callback)
        {
        case GameCallback::GameUpdate:
            object.OnGameUpdate(deltaTime);
            break;
        case GameCallback::GameUpdateFixed:
            object.OnGameUpdateFixed(deltaTime);
            break;
        case GameCallback::GameUpdateLate:
            object.OnGameUpdateLate(deltaTime);
            break;
        default:
            break;
        }
    }

    bool GameCall::RunUpdate(EngineObject& object, GameCallback callback, float deltaTime)
    {
        return Invoke(object, callback, [&]
        {
            if (Core::Profiler::IsRecording() && object.GetType().UsesCallback(callback))
            {
                Core::ProfileScope scope(Core::ProfileMarker{ object.GetType().GetName().c_str() });
                CallUpdate(object, callback, deltaTime);
                return;
            }
            CallUpdate(object, callback, deltaTime);
        });
    }

    bool GameCall::RunContact(EngineObject& object, GameCallback callback, const Physics::CollisionInfo& collision)
    {
        return Invoke(object, callback, [&]
        {
            switch (callback)
            {
            case GameCallback::CollisionEnter:
                object.OnCollisionEnter(collision);
                break;
            case GameCallback::CollisionExit:
                object.OnCollisionExit(collision);
                break;
            case GameCallback::TriggerEnter:
                object.OnTriggerEnter(collision);
                break;
            case GameCallback::TriggerExit:
                object.OnTriggerExit(collision);
                break;
            default:
                break;
            }
        });
    }
}
