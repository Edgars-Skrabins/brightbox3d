#include "Framework/Camera.h"

#include "Level/Level.h"

namespace BrightBox3D::Framework
{
    namespace
    {
        constexpr float MinimumOrthographicSize = 0.001f;
    }

    Rendering::RenderView Camera::BuildRenderView(uint32_t width, uint32_t height, uint64_t viewId) const
    {
        Rendering::RenderView view;
        view.id = viewId;
        view.width = std::max<uint32_t>(width, 1);
        view.height = std::max<uint32_t>(height, 1);
        const Level::Transform& transform = GetTransform();
        view.position = transform.GetPosition();
        Math::Quaternion rotation = transform.GetRotation();
        view.view = Math::Matrix4::LookAtLH(view.position, view.position + rotation * Math::Vector3::Forward(), rotation * Math::Vector3::Up());
        view.verticalFov = m_fieldOfView;
        view.nearPlane = m_nearPlane;
        view.farPlane = m_farPlane;
        view.projectionMode = m_projection;
        view.orthographicSize = std::max(m_orthographicSize, MinimumOrthographicSize);
        float aspect = static_cast<float>(view.width) / static_cast<float>(view.height);
        view.projection = view.IsOrthographic()
            ? Math::Matrix4::OrthographicLH(view.orthographicSize * aspect, view.orthographicSize, m_nearPlane, m_farPlane)
            : Math::Matrix4::PerspectiveFovLH(m_fieldOfView * Math::DegreesToRadians, aspect, m_nearPlane, m_farPlane);

        Rendering::PostProcessSettings& post = view.post;
        post.tonemapping = m_tonemapping;
        post.exposure = m_exposure;
        post.autoExposure = m_autoExposure;
        post.autoExposureMin = m_autoExposureMin;
        post.autoExposureMax = m_autoExposureMax;
        post.bloomIntensity = m_bloomIntensity;
        post.bloomThreshold = m_bloomThreshold;
        post.ssao = m_ssao;
        post.ssaoRadius = m_ssaoRadius;
        post.ssaoIntensity = m_ssaoIntensity;
        post.colorGrading = m_colorGrading;
        post.saturation = m_saturation;
        post.contrast = m_contrast;
        post.tint = m_tint;
        post.lift = m_lift;
        post.gamma = m_gamma;
        post.gain = m_gain;
        post.vignetteIntensity = m_vignetteIntensity;
        post.vignetteRadius = m_vignetteRadius;
        post.vignetteSoftness = m_vignetteSoftness;
        post.antiAliasing = m_antiAliasing;

        view.environment.background = m_background;
        view.environment.backgroundColor = m_backgroundColor;
        view.environment.skyTop = m_skyTop;
        view.environment.skyHorizon = m_skyHorizon;
        view.environment.skyGround = m_skyGround;
        view.environment.skyIntensity = m_skyIntensity;
        view.environment.ambientDiffuse = m_ambientIntensity;
        view.shadows.distance = m_shadowDistance;
        view.shadows.localEnabled = m_localShadows;
        view.shadows.localAtlasSize = m_localShadowAtlasSize;
        view.shadows.localDistance = m_localShadowDistance;
        return view;
    }

    bool Camera::IsPropertyVisible(const Reflection::PropertyInfo& property) const
    {
        const void* value = property.GetValuePointer(this);
        if (value == &m_fieldOfView)
        {
            return m_projection == Rendering::ProjectionMode::Perspective;
        }
        if (value == &m_orthographicSize)
        {
            return m_projection == Rendering::ProjectionMode::Orthographic;
        }
        if (value == &m_backgroundColor)
        {
            return m_background == Rendering::BackgroundMode::SolidColor;
        }
        return LevelObject::IsPropertyVisible(property);
    }

    void Camera::ConfigureFor2D()
    {
        m_projection = Rendering::ProjectionMode::Orthographic;
        m_background = Rendering::BackgroundMode::SolidColor;
        m_tonemapping = false;
        m_autoExposure = false;
        m_bloomIntensity = 0.0f;
        m_ssao = false;
        m_antiAliasing = Rendering::AntiAliasing::None;
    }

    Camera* Camera::FindActive(const Level::Level& level)
    {
        Camera* best = nullptr;
        for (Camera* camera : level.FindObjectsOfType<Camera>())
        {
            if (!camera->IsActiveInHierarchy())
            {
                continue;
            }
            if (!best || camera->m_priority > best->m_priority)
            {
                best = camera;
            }
        }
        return best;
    }
}
