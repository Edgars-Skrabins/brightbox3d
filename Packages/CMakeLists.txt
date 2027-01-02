include(${CMAKE_SOURCE_DIR}/cmake/ModuleDependencies.cmake)

deimos_add_engine_package(Physics LIBRARIES Jolt)
deimos_add_engine_package(UI LIBRARIES DeimosPugiXml DeimosYoga DeimosMsdf)
deimos_add_engine_package(Sprites)
deimos_add_engine_package(Tilemaps)
