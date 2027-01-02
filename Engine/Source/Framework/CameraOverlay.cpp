#include "Framework/CameraOverlay.h"

namespace DeimosForge::Framework
{
    CameraOverlay::Factories& CameraOverlay::GetFactories()
    {
        static Factories* factories = new Factories();
        return *factories;
    }
}
