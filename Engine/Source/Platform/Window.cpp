#include "Platform/Window.h"

#include "Core/EngineText.h"
#include "Core/Log.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#if defined(_WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__APPLE__)
#define GLFW_EXPOSE_NATIVE_COCOA
#endif
#include <GLFW/glfw3native.h>

namespace DeimosForge::Platform
{
    namespace
    {
        bool s_initialized = false;
        bool s_isInBackground = false;

        Window* FromHandle(GLFWwindow* handle)
        {
            return static_cast<Window*>(glfwGetWindowUserPointer(handle));
        }

        void ErrorCallback(int code, const char* description)
        {
            Core::Log::Error(Core::Text(Core::EngineText::GlfwError, code, description));
        }
    }

    void Window::KeepInBackground()
    {
        s_isInBackground = true;
    }

    bool Window::IsInBackground()
    {
        return s_isInBackground;
    }

    bool Window::InitializePlatform()
    {
        if (s_initialized)
        {
            return true;
        }
        glfwSetErrorCallback(&ErrorCallback);
        glfwInitHint(GLFW_COCOA_MENUBAR, s_isInBackground ? GLFW_FALSE : GLFW_TRUE);
        if (!glfwInit())
        {
            return false;
        }
        s_initialized = true;
        return true;
    }

    void Window::ShutdownPlatform()
    {
        if (s_initialized)
        {
            glfwTerminate();
            s_initialized = false;
        }
    }

    void Window::PollEvents()
    {
        glfwPollEvents();
    }

    void Window::WaitEvents(double timeoutSeconds)
    {
        glfwWaitEventsTimeout(timeoutSeconds);
    }

    double Window::GetTime()
    {
        return glfwGetTime();
    }

    std::string Window::GetClipboardText()
    {
        const char* text = glfwGetClipboardString(nullptr);
        return text ? text : "";
    }

    void Window::SetClipboardText(const std::string& text)
    {
        glfwSetClipboardString(nullptr, text.c_str());
    }

    Window::Window(const WindowDesc& desc)
    {
        if (!InitializePlatform())
        {
            Core::Log::Error(Core::Text(Core::EngineText::PlatformInitFailed));
            return;
        }

        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_VISIBLE, desc.visible && !s_isInBackground ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_MAXIMIZED, desc.maximized ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, desc.decorated ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
        m_window = glfwCreateWindow(desc.width, desc.height, desc.title.c_str(), nullptr, nullptr);
        if (!m_window)
        {
            Core::Log::Error(Core::Text(Core::EngineText::WindowCreateFailed, desc.title));
            return;
        }
        glfwSetWindowUserPointer(m_window, this);

        glfwSetKeyCallback(m_window, [](GLFWwindow* handle, int key, int scancode, int action, int modifiers)
        {
            KeyEvent event;
            event.key = static_cast<Key>(key);
            event.scancode = scancode;
            event.down = action != GLFW_RELEASE;
            event.repeat = action == GLFW_REPEAT;
            event.modifiers = modifiers;
            FromHandle(handle)->ReceiveKey(event);
        });

        glfwSetMouseButtonCallback(m_window, [](GLFWwindow* handle, int button, int action, int modifiers)
        {
            MouseButtonEvent event;
            event.button = static_cast<MouseButton>(button);
            event.down = action == GLFW_PRESS;
            event.modifiers = modifiers;
            FromHandle(handle)->ReceiveMouseButton(event);
        });

        glfwSetCursorPosCallback(m_window, [](GLFWwindow* handle, double x, double y)
        {
            FromHandle(handle)->ReceiveMouseMove({ static_cast<float>(x), static_cast<float>(y) });
        });

        glfwSetScrollCallback(m_window, [](GLFWwindow* handle, double x, double y)
        {
            FromHandle(handle)->ReceiveScroll({ static_cast<float>(x), static_cast<float>(y) });
        });

        glfwSetCharCallback(m_window, [](GLFWwindow* handle, unsigned int codepoint)
        {
            FromHandle(handle)->ReceiveCharacter(codepoint);
        });

        glfwSetWindowFocusCallback(m_window, [](GLFWwindow* handle, int focused)
        {
            FromHandle(handle)->ReceiveFocus(focused != 0);
        });

        glfwSetFramebufferSizeCallback(m_window, [](GLFWwindow* handle, int width, int height)
        {
            FromHandle(handle)->OnFramebufferResize.Broadcast(Math::Vector2(static_cast<float>(width), static_cast<float>(height)));
        });

        glfwSetDropCallback(m_window, [](GLFWwindow* handle, int count, const char** paths)
        {
            std::vector<std::filesystem::path> files;
            for (int i = 0; i < count; ++i)
            {
                files.emplace_back(paths[i]);
            }
            FromHandle(handle)->OnFileDrop.Broadcast(files);
        });

        glfwSetWindowCloseCallback(m_window, [](GLFWwindow* handle)
        {
            FromHandle(handle)->OnCloseRequested.Broadcast();
        });

        int shapes[9] = { GLFW_ARROW_CURSOR, GLFW_IBEAM_CURSOR, GLFW_RESIZE_ALL_CURSOR, GLFW_RESIZE_EW_CURSOR, GLFW_RESIZE_NS_CURSOR, GLFW_RESIZE_NESW_CURSOR, GLFW_RESIZE_NWSE_CURSOR, GLFW_POINTING_HAND_CURSOR, GLFW_NOT_ALLOWED_CURSOR };
        for (int i = 0; i < 9; ++i)
        {
            m_cursors[i] = glfwCreateStandardCursor(shapes[i]);
        }
    }

    Window::~Window()
    {
        for (void* cursor : m_cursors)
        {
            if (cursor)
            {
                glfwDestroyCursor(static_cast<GLFWcursor*>(cursor));
            }
        }
        if (m_window)
        {
            glfwDestroyWindow(m_window);
        }
    }

    void Window::ReceiveKey(const KeyEvent& event)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        m_input.SetKey(event.key, event.down);
        OnKey.Broadcast(event);
    }

    void Window::ReceiveMouseButton(const MouseButtonEvent& event)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        m_input.SetMouseButton(event.button, event.down);
        OnMouseButton.Broadcast(event);
    }

    void Window::ReceiveMouseMove(const Math::Vector2& position)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        m_input.SetMousePosition(position);
        OnMouseMove.Broadcast(position);
    }

    void Window::ReceiveScroll(const Math::Vector2& scroll)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        m_input.AddScroll(scroll);
        OnScroll.Broadcast(scroll);
    }

    void Window::ReceiveCharacter(uint32_t codepoint)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        m_input.AddText(codepoint);
        OnCharacter.Broadcast(codepoint);
    }

    void Window::ReceiveFocus(bool focused)
    {
        if (m_inputSource == InputSource::Script)
        {
            return;
        }
        if (!focused)
        {
            m_input.Reset();
        }
        OnFocus.Broadcast(focused);
    }

    void Window::UpdateGamepads()
    {
        if (m_inputSource == InputSource::Devices && IsFocused())
        {
            m_gamepads.Update(m_input);
        }
    }

    bool Window::ShouldClose() const
    {
        return !m_window || glfwWindowShouldClose(m_window);
    }

    void Window::SetShouldClose(bool shouldClose)
    {
        glfwSetWindowShouldClose(m_window, shouldClose ? GLFW_TRUE : GLFW_FALSE);
    }

    void Window::SetTitle(const std::string& title)
    {
        glfwSetWindowTitle(m_window, title.c_str());
    }

    void Window::Show()
    {
        if (!s_isInBackground)
        {
            glfwShowWindow(m_window);
        }
    }

    void Window::Restore()
    {
        if (IsMinimized())
        {
            glfwRestoreWindow(m_window);
        }
    }

    void Window::Hide()
    {
        glfwHideWindow(m_window);
    }

    void Window::Focus()
    {
        if (!s_isInBackground)
        {
            glfwFocusWindow(m_window);
        }
    }

    bool Window::IsFocused() const
    {
        return glfwGetWindowAttrib(m_window, GLFW_FOCUSED) != 0;
    }

    bool Window::IsMinimized() const
    {
        return glfwGetWindowAttrib(m_window, GLFW_ICONIFIED) != 0;
    }

    bool Window::IsVisible() const
    {
        return glfwGetWindowAttrib(m_window, GLFW_VISIBLE) != 0;
    }

    Math::Vector2 Window::GetSize() const
    {
        int width = 0;
        int height = 0;
        glfwGetWindowSize(m_window, &width, &height);
        return { static_cast<float>(width), static_cast<float>(height) };
    }

    Math::Vector2 Window::GetFramebufferSize() const
    {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(m_window, &width, &height);
        return { static_cast<float>(width), static_cast<float>(height) };
    }

    Math::Vector2 Window::GetContentScale() const
    {
        float x = 1.0f;
        float y = 1.0f;
        glfwGetWindowContentScale(m_window, &x, &y);
        return { x, y };
    }

    Math::Vector2 Window::GetPosition() const
    {
        int x = 0;
        int y = 0;
        glfwGetWindowPos(m_window, &x, &y);
        return { static_cast<float>(x), static_cast<float>(y) };
    }

    void Window::SetPosition(const Math::Vector2& position)
    {
        glfwSetWindowPos(m_window, static_cast<int>(position.x), static_cast<int>(position.y));
    }

    void Window::SetSize(const Math::Vector2& size)
    {
        if (IsFullscreen())
        {
            m_windowedSize = size;
            return;
        }
        glfwSetWindowSize(m_window, static_cast<int>(size.x), static_cast<int>(size.y));
    }

    bool Window::IsFullscreen() const
    {
        return glfwGetWindowMonitor(m_window) != nullptr;
    }

    void Window::EnterFullscreen()
    {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        if (!monitor || IsFullscreen())
        {
            return;
        }
        m_windowedPosition = GetPosition();
        m_windowedSize = GetSize();
        const GLFWvidmode* desktop = glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(m_window, monitor, 0, 0, desktop->width, desktop->height, desktop->refreshRate);
    }

    void Window::LeaveFullscreen()
    {
        if (IsFullscreen())
        {
            glfwSetWindowMonitor(m_window, nullptr, static_cast<int>(m_windowedPosition.x), static_cast<int>(m_windowedPosition.y), static_cast<int>(m_windowedSize.x), static_cast<int>(m_windowedSize.y), GLFW_DONT_CARE);
        }
    }

    void Window::SetCursorMode(CursorMode mode)
    {
        m_cursorMode = mode;
        int value = GLFW_CURSOR_NORMAL;
        if (mode == CursorMode::Hidden)
        {
            value = GLFW_CURSOR_HIDDEN;
        }
        else if (mode == CursorMode::Locked)
        {
            value = GLFW_CURSOR_DISABLED;
        }
        glfwSetInputMode(m_window, GLFW_CURSOR, value);
        if (mode == CursorMode::Locked && glfwRawMouseMotionSupported())
        {
            glfwSetInputMode(m_window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }
    }

    void Window::SetCursorShape(CursorShape shape)
    {
        glfwSetCursor(m_window, static_cast<GLFWcursor*>(m_cursors[static_cast<int>(shape)]));
    }

    void* Window::GetNativeHandle() const
    {
#if defined(_WIN32)
        return glfwGetWin32Window(m_window);
#elif defined(__APPLE__)
        return glfwGetCocoaWindow(m_window);
#else
        return nullptr;
#endif
    }

    void* Window::GetNativeView() const
    {
#if defined(__APPLE__)
        return glfwGetCocoaView(m_window);
#else
        return GetNativeHandle();
#endif
    }
}
