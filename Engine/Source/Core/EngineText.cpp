#include "Core/EngineText.h"

#include "Core/StringUtils.h"

#include <iterator>

namespace DeimosForge::Core
{
    namespace
    {
        const EngineTextInfo TextInfos[] = {
            { "PlayerCannotOpenProject", "Cannot open project: {}", 1 },
            { "PlayerCannotReadManifest", "Cannot read {}: {}", 2 },
            { "PlayerModuleLoadFailed", "Game module failed to load: {}", 1 },
            { "PlayerPackageLoadFailed", "Cannot load the package library '{}': {}", 2 },
            { "PlayerModuleOutdated", "The game code was compiled with another build of the engine. Open the project in the editor to compile it again", 0 },
            { "PlayerScriptsNotCompiled", "The scripts have changed since they were last compiled, or were never compiled. Compile them in the editor, or with its '--compile' option", 0 },
            { "PlayerStartupLevelFailed", "Startup level could not be loaded: {}", 1 },
            { "SavedScreenshot", "Saved screenshot '{}'", 1 },
            { "ScreenshotFailed", "The screenshot '{}' could not be saved", 1 },
            { "RunClosedEarly", "The window was closed before the run was finished", 0 },
            { "RunResultsFailed", "The run's results could not be written to '{}'", 1 },
            { "NoGameTests", "The project has no game tests", 0 },
            { "UnknownGameTest", "There is no game test '{}'", 1 },
            { "GameTestPassed", "Game test '{}' passed after {} frames", 2 },
            { "GameTestFailed", "Game test '{}' failed: {}", 2 },
            { "GameTestTimedOut", "not finished after {} s", 1 },
            { "GameTestLoggedErrors", "an error was logged while it ran", 0 },
            { "GameTestLevelMissing", "there is no Level '{}'", 1 },
            { "InputFileFailed", "Cannot use the input file '{}': {}", 2 },
            { "InputFileNotAList", "expected a list of events", 0 },
            { "InputEntryInvalid", "entry {}: {}", 2 },
            { "InputFramesOutOfOrder", "'frame' must be a whole number from 1 up, and no smaller than in the entry before", 0 },
            { "InputUnknownKey", "'{}' is not a key", 1 },
            { "InputUnknownMouseButton", "'{}' is not a mouse button", 1 },
            { "InputEntryWithoutAction", "needs exactly one of 'key' with 'down', 'mouseButton' with 'down', 'mousePosition', 'scroll' or 'text'", 0 },
            { "CssUnknownPseudoClass", "unknown CSS pseudo-class ':{}'", 1 },
            { "CssUnsupportedSelector", "unsupported CSS selector '{}'", 1 },
            { "CssMissingBrace", "missing '}'", 0 },
            { "CorruptCookedFont", "corrupt cooked font", 0 },
            { "BindingNeedsRootAndProperty", "binding '{}' must start with one of {} and name a property", 2 },
            { "BindingUnknownSource", "unknown binding source '{}' (use one of {})", 2 },
            { "BindingNotUIProperty", "'{}' is not a DeimosUIProperty", 1 },
            { "BindingReadOnly", "'{}' is a Read DeimosUIProperty and cannot be written by the UI", 1 },
            { "BindingCannotResolve", "cannot resolve '{}' in '{}'", 2 },
            { "DefaultFontMissing", "Default UI font is missing: {}", 1 },
            { "DefaultFontFailed", "Default UI font generation failed: {}", 1 },
            { "FontNotFound", "UI font '{}' was not found; using the default font", 1 },
            { "CssUnknownProperty", "unknown CSS property '{}'", 1 },
            { "CssInvalidValue", "invalid value '{}' for CSS property '{}'", 2 },
            { "UIStyleWarning", "UI style '{}': {}", 2 },
            { "UIAssetNotFound", "UI {} '{}' was not found", 2 },
            { "StyleSheetFailed", "Stylesheet '{}': {}", 2 },
            { "UINestingTooDeep", "UI nesting is too deep (recursive widget?)", 0 },
            { "WidgetParseFailed", "Widget '{}': {}", 2 },
            { "UnknownUIElement", "Unknown UI element <{}>; treating it as a Panel", 1 },
            { "UnknownUIAttribute", "Unknown UI attribute '{}' on <{}>", 2 },
            { "UIControllerNotLoaded", "UI controller class '{}' is not loaded", 1 },
            { "UIXmlError", "XML error: {} at offset {}", 2 },
            { "UIEmptyScreen", "empty screen", 0 },
            { "UIBindingError", "UI binding: {}", 1 },
            { "FreeTypeInitFailed", "FreeType initialization failed", 0 },
            { "FontLoadFailed", "cannot load font '{}'", 1 },
            { "GlyphPackingFailed", "glyph packing failed", 0 },
            { "UIScreenLoadFailed", "UI Screen failed to load: {}", 1 },
            { "AssertionFailed", "Assertion failed: {} {}", 2 },
            { "LoadLibraryFailed", "LoadLibrary failed with error {}", 1 },
            { "DlopenFailed", "dlopen failed", 0 },
            { "DlopenError", "{}", 1 },
            { "CommandLineUnknownOption", "unknown option '{}'", 1 },
            { "CommandLineMissingValue", "option '{}' needs a value", 1 },
            { "CommandLineInvalidNumber", "option '{}' expects a number, got '{}'", 2 },
            { "CommandLineExtraArgument", "unexpected argument '{}'", 1 },
            { "CommandLineUsage", "Usage: {}{}", 2 },
            { "CommandLineNumberValue", "number", 0 },
            { "CommandLinePathValue", "path", 0 },
            { "CommandLineTextValue", "text", 0 },
            { "CommandLineNeedsOption", "option '{}' needs one of: {}", 2 },
            { "CommandLineConflict", "option '{}' cannot be combined with: {}", 2 },
            { "LogLevelInfo", "Info", 0 },
            { "LogLevelWarning", "Warning", 0 },
            { "LogLevelError", "Error", 0 },
            { "JsonParseError", "{} (line {})", 2 },
            { "CannotReadFile", "cannot read file", 0 },
            { "CannotWriteFile", "cannot write file", 0 },
            { "UnknownType", "Unknown type '{}'", 1 },
            { "TypeNotInstantiable", "Type '{}' cannot be instantiated", 1 },
            { "GameStarted", "Game started with GameMode '{}'", 1 },
            { "ClassNotLoadedFallback", "{} class '{}' is not loaded; using {}", 3 },
            { "NoDefaultPlayable", "GameMode has no DefaultPlayable; player {} was not spawned", 1 },
            { "DefaultPlayableWrongType", "The DefaultPlayable {} must be a {}", 2 },
            { "PlayableSpawnFailed", "Could not spawn the default playable: {}", 1 },
            { "GlfwError", "GLFW error {}: {}", 2 },
            { "PlatformInitFailed", "Failed to initialize the platform layer", 0 },
            { "WindowCreateFailed", "Failed to create window '{}'", 1 },
            { "GameModeMigrated", "Moved the GameMode setting into level '{}'", 1 },
            { "ModuleCopyFailed", "cannot copy module: {}", 1 },
            { "TrashFailed", "cannot move '{}' to the Trash: {}", 2 },
            { "GameModuleLoaded", "Loaded game module '{}' ({} reflected types)", 2 },
            { "ModuleRestored", "Hot reload failed to load the new module; the previous module was restored", 0 },
            { "ModuleRestoreFailed", "Hot reload failed to load the new module, and the previous module could not be restored: {}", 1 },
            { "GameModuleReloaded", "Hot reloaded '{}' (generation {}, {} objects preserved)", 3 },
            { "MissingAssetNoComponents", "The {} asset is missing. Components can be added when it returns", 1 },
            { "ModuleMissing", "module '{}' does not exist", 1 },
            { "PackageFileInvalid", "Cannot use '{}': {}", 2 },
            { "PackageNameInvalid", "'{}' is not a valid package or feature name. A name has only letters, digits and '_', and starts with a letter", 1 },
            { "PackageListInvalid", "'{}' must be a list of packages or features", 1 },
            { "PackageFormatUnknown", "it was not written by this version of the engine", 0 },
            { "PackageFieldInvalid", "'{}' of '{}' is missing or not valid", 2 },
            { "PackageUnknown", "There is no engine package '{}'", 1 },
            { "PackageListedTwice", "The package '{}' is listed more than once", 1 },
            { "PackageNameTaken", "'{}' is the name of an engine package, so no other package can use it", 1 },
            { "PackageNameDiffers", "The package '{}' calls itself '{}'", 2 },
            { "PackageFeatureUnknown", "The package '{}' has no feature '{}'", 2 },
            { "PackageEngineVersion", "The package '{}' is for engine version '{}', but this is version {}", 3 },
            { "PackageNeeded", "The package '{}' needs the package '{}', which the project doesn't have", 2 },
            { "PackageVersionNeeded", "The package '{}' needs '{}' in version {} or a later one with the same major version, but the project has {}", 4 },
            { "PackageConflict", "The packages '{}' and '{}' need different versions of '{}': {} and {}", 5 },
            { "PackageVersionChanged", "The folder of the package '{}' holds version {}, but the project was set up with {}. Add it again to use the new version", 3 },
            { "MissingTypePackage", "'{}' is from the package '{}', which the project doesn't have", 2 },
            { "PackageAssetsSkipped", "Assets of the package '{}' are left out, because the project doesn't have it", 1 },
            { "ProjectExists", "A project already exists in this folder", 0 },
            { "ProjectFoldersFailed", "Cannot create the project folders", 0 },
            { "ProjectWriteFailed", "Cannot write the project file", 0 },
            { "ProjectInvalid", "Invalid project file", 0 },
            { "ManifestInvalid", "invalid game manifest", 0 },
            { "UnknownEngineVersion", "unknown", 0 },
            { "ProjectNeedsUpgrade", "The project was made with engine version {} and must be upgraded to {} first", 2 },
            { "ProjectNeedsNewerEngine", "The project needs engine version {}, but this is version {}", 2 },
            { "ProjectUpgradeInterrupted", "The last upgrade of the project did not finish. Its backup is in '{}'", 1 },
            { "ProjectAlreadyUpgraded", "The project already uses engine version {}", 1 },
            { "ProjectBackupFolder", "{} Backup {}", 2 },
            { "ProjectReplacedFolder", "{} Replaced {}", 2 },
            { "ProjectCopyFailed", "cannot copy '{}': {}", 2 },
            { "ProjectMoveFailed", "cannot move '{}': {}", 2 },
            { "ProjectBackupFailed", "The project was not upgraded, because its backup could not be made: {}", 1 },
            { "ProjectBackupMissing", "There is no backup to restore", 0 },
            { "ProjectUpgradeFailed", "The upgrade failed: {}", 1 },
            { "ProjectRestoreFailed", "The backup could not be restored: {}", 1 },
            { "GameModeMigrationFailed", "Could not move the GameMode setting into level '{}'", 1 },
            { "VariantMigrationFailed", "Could not convert '{}' into a {}: {}", 3 },
            { "VariantMigrated", "Converted '{}' into the {} '{}'", 3 },
            { "ShaderIncludeDepth", "include depth limit exceeded", 0 },
            { "ShaderMalformedInclude", "malformed include: {}", 1 },
            { "ShaderIncludeMissing", "cannot open include '{}'", 1 },
            { "ShaderFileMissing", "cannot open shader '{}'", 1 },
            { "SpirvCrossError", "SPIRV-Cross: {}", 1 },
            { "GlslangError", "glslang: {}", 1 },
            { "MetalOnlyOnApple", "Metal shader compilation is only available on Apple platforms", 0 },
            { "ShaderLoadFailed", "Shader '{}': {}", 2 },
            { "ShaderCompileFailed", "Shader compile failed for {}:\n{}", 2 },
            { "PipelineFailed", "Pipeline '{}': {}", 2 },
            { "CorruptCookedTexture", "corrupt cooked texture", 0 },
            { "StbImageError", "stb_image: {}", 1 },
            { "ModelHasNoMeshes", "the file contains no meshes", 0 },
            { "UfbxError", "ufbx: {}", 1 },
            { "CorruptCookedModel", "corrupt cooked model", 0 },
            { "ConvexHullFallback", "Dynamic bodies need convex mesh colliders; using a convex hull for '{}'", 1 },
            { "ConvexHullFailed", "Convex hull creation failed: {}", 1 },
            { "MeshColliderFailed", "Mesh collider creation failed: {}", 1 },
            { "StreamingFailed", "Streaming failed: {} {} could not be loaded: {}", 3 },
            { "ReloadComponentMissing", "Component type '{}' no longer exists after reload; its data is preserved", 1 },
            { "ReloadObjectTypeMissing", "Type '{}' no longer exists after reload; '{}' keeps its data as a missing type", 2 },
            { "ReloadTypeFallback", "Type '{}' no longer exists after reload; it continues as '{}'", 2 },
            { "ReloadTypeRemoved", "Type '{}' no longer exists after reload and has no loaded base class; it was removed", 1 },
            { "ObjectIdCollision", "Object id collision for '{}'; assigning a new id", 1 },
            { "ParentCycle", "Cannot parent '{}' to itself or one of its descendants", 1 },
            { "ParentOtherLevel", "Cannot parent '{}' to an object in another level", 1 },
            { "ComponentAbstract", "Component type '{}' is abstract", 1 },
            { "ComponentDropped", "Dropped the '{}' component: '{}' is no longer a component", 2 },
            { "MissingComponentType", "Missing component type '{}'; its data is preserved", 1 },
            { "LinkedAssetMissing", "{} asset {} is missing ({}); the instance is preserved as a placeholder", 3 },
            { "VariantParentInvalid", "A {} can only be based on a {}", 2 },
            { "MissingObjectType", "Missing {} type '{}' for '{}'; its data is preserved", 3 },
            { "TemplateNotPlaceable", "{} assets cannot be placed or spawned; create a Variant from this Template first", 1 },
            { "NotLevelObjectAsset", "'{}' is not a {} or {}", 3 },
            { "LevelObjectAssetUnreadable", "{} asset {} could not be read", 2 },
            { "CollectionLoadFailed", "{} {} could not be loaded: {}", 3 },
            { "CollectionNotObject", "the file does not contain a JSON object", 0 },
            { "LevelWriteFailed", "could not write level asset", 0 },
            { "CorruptCookedJson", "corrupt cooked JSON data", 0 },
            { "DuplicateAssetGuid", "Duplicate asset guid in '{}'; assigning a new guid", 1 },
            { "AssetMetaDamaged", "'{}' is damaged, so its asset is unavailable; repair the file, or delete it to assign a new guid", 1 },
            { "AssetScanIncomplete", "Some assets could not be read, so none were removed: {}", 1 },
            { "NoImporter", "no importer for asset type {}", 1 },
            { "CookedWriteFailed", "cannot write cooked file", 0 },
            { "AssetLoadFailed", "Failed to load asset '{}': {}", 2 },
            { "AssetCookFailed", "{}: {}", 2 },
            { "MissingCookedData", "missing cooked data", 0 },
            { "AssetNotSet", "no asset is set", 0 },
            { "AssetNotFound", "asset {} is not in the asset database", 1 },
            { "AssetWrongType", "asset '{}' is not a {}", 2 },
            { "CookedManifestMissing", "Cooked asset manifest is missing", 0 },
            { "AssetWriteFailed", "Failed to write asset '{}'", 1 },
            { "TypeRegisteredTwice", "Reflected type '{}' is registered twice; the newest registration wins", 1 },
            { "MetalTextureFailed", "Metal: failed to create texture '{}'", 1 },
            { "MslCompileFailed", "MSL compile failed: {}\n{}", 2 },
            { "UnknownError", "unknown", 0 },
            { "EntryPointMissing", "entry point '{}' not found", 1 },
            { "PipelineCreateFailed", "pipeline '{}' failed: {}", 2 },
            { "MetalUnavailable", "Metal is not available on this machine", 0 },
            { "DX11BufferFailed", "DX11: failed to create buffer '{}'", 1 },
            { "DX11TextureFailed", "DX11: failed to create texture '{}'", 1 },
            { "D3DCompileFailed", "D3DCompile failed", 0 },
            { "D3DCompileError", "D3DCompile: {}", 1 },
            { "InputLayoutFailed", "input layout creation failed for '{}'", 1 },
            { "DX11DeviceFailed", "DirectX 11 device creation failed", 0 },
            { "DX11DebugLayerMissing", "The DirectX 11 debug layer is not installed; starting without it", 0 },
            { "ModelTextureAmbiguous", "{}: several textures named '{}' fit equally well ('{}', '{}'); none is used. Put the right one next to the model or assign a material", 4 },
            { "GraphicsDeviceLost", "The graphics card was reset or removed and drawing cannot continue. Start again to go on", 0 },
            { "SwapchainFailed", "DX11: drawing to the window failed (error 0x{:08X})", 1 },
            { "TooManyLights", "The level has {} lights but only {} can be drawn at once; the ones farthest from the camera are skipped", 2 },
            { "BindingNotPropertyOrComponent", "'{}' is neither a property nor a component in '{}'", 2 },
            { "BindingNoProperty", "'{}' does not name a property", 1 },
            { "ClassNotLoaded", "'{}' is not a loaded {} class", 2 },
            { "NotLevelObjectType", "'{}' is not a {} type", 2 },
            { "WorldTypeAsEngineObject", "'{}' lives in the world; create it as a {} or component instead", 2 },
            { "TypeAbstract", "'{}' is abstract and cannot be created", 1 },
            { "NotAComponent", "'{}' cannot be added as a component", 1 },
            { "ProcessStartFailed", "Failed to start process: {}", 1 },
            { "TextFileNotObject", "the text file is not a JSON object", 0 },
            { "NewFolderName", "New Folder", 0 },
            { "NewLevelName", "New Level", 0 },
            { "NewCollectionName", "New Collection", 0 },
            { "NewTemplateName", "New Template", 0 },
            { "NewMaterialName", "New Material", 0 },
            { "NewScreenName", "New Screen", 0 },
            { "NewWidgetName", "New Widget", 0 },
            { "NewStyleSheetName", "New Style", 0 },
            { "CameraName", "{} Camera", 1 },
            { "MissingNamed", "Missing {}", 1 },
            { "MainLevelName", "Main", 0 },
            { "MainCollectionName", "Main", 0 },
            { "FaultMemoryAccess", "invalid memory access", 0 },
            { "FaultStackOverflow", "stack overflow", 0 },
            { "FaultArithmetic", "invalid arithmetic, such as a division by zero", 0 },
            { "FaultIllegalInstruction", "illegal instruction or breakpoint", 0 },
            { "FaultAssertion", "failed assertion", 0 },
            { "FaultPureVirtualCall", "pure virtual function call", 0 },
            { "FaultInvalidParameter", "invalid parameter passed to a library function", 0 },
            { "FaultTerminate", "std::terminate was called", 0 },
            { "FaultAbort", "abort was called", 0 },
            { "FaultException", "unhandled exception", 0 },
            { "FaultUnknown", "unknown fault", 0 },
            { "FaultAtAddress", "{} at address {:#x}", 2 },
            { "FaultWithDetail", "{}: {}", 2 },
            { "FaultInFunction", "{} in {}", 2 },
            { "GameCodeFailed", "Game code failed: {}", 1 },
            { "GameTypeFailed", "{}::{} failed: {}", 3 },
            { "GameObjectFailed", "{}::{} failed on '{}': {}", 4 },
            { "UnknownException", "unknown exception", 0 },
            { "ConstructorFailed", "'{}' could not be created because its constructor failed", 1 },
            { "LibraryStartFailed", "The library failed while starting. Check the global and static variables of the game code (error {})", 1 },
            { "PlayerCrashed", "The game crashed and has to close. Details: {}", 1 },
            { "PlayerCrashedMessage", "{} has stopped working and has to close.\n\nDetails were written to:\n{}", 2 },
            { "ModuleKeptAfterFault", "Game code crashed earlier, so its old library stays loaded. Restarting is the safest way to continue", 0 },
            { "DefaultSortingLayer", "Default", 0 },
            { "TileChunksUnreadable", "{} tile chunks of '{}' cannot be read; their data is preserved", 2 },
            { "NewSpriteSheetName", "New Sprite Sheet", 0 },
            { "NewSpriteAnimationName", "New Sprite Animation", 0 },
            { "NewTileSetName", "New Tile Set", 0 },
        };

        static_assert(std::size(TextInfos) == static_cast<size_t>(EngineText::Count));
    }

    const EngineTextInfo& GetTextInfo(EngineText text)
    {
        return TextInfos[static_cast<size_t>(text)];
    }

    std::optional<EngineText> FindEngineText(std::string_view key)
    {
        for (size_t index = 0; index < std::size(TextInfos); ++index)
        {
            if (key == TextInfos[index].key)
            {
                return static_cast<EngineText>(index);
            }
        }
        return std::nullopt;
    }

    EngineTextTable& EngineTextTable::Get()
    {
        static EngineTextTable* table = new EngineTextTable();
        return *table;
    }

    EngineTextTable::EngineTextTable()
    {
        Reset();
    }

    bool EngineTextTable::SetOverride(EngineText text, std::string value)
    {
        if (CountFormatPlaceholders(value) != GetTextInfo(text).argumentCount)
        {
            return false;
        }
        m_texts[static_cast<size_t>(text)] = std::move(value);
        return true;
    }

    void EngineTextTable::Reset()
    {
        for (size_t index = 0; index < m_texts.size(); ++index)
        {
            m_texts[index] = TextInfos[index].english;
        }
    }
}
