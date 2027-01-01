#pragma once

#include "Core/Assert.h"

#include <array>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace DeimosForge::Core
{
    enum class EngineText
    {
        PlayerCannotOpenProject,
        PlayerCannotReadManifest,
        PlayerModuleLoadFailed,
        PlayerModuleOutdated,
        PlayerStartupLevelFailed,
        SavedScreenshot,
        RunResultsFailed,
        InputFileFailed,
        InputFileNotAList,
        InputEntryInvalid,
        InputFramesOutOfOrder,
        InputUnknownKey,
        InputUnknownMouseButton,
        InputEntryWithoutAction,
        CssUnknownPseudoClass,
        CssUnsupportedSelector,
        CssMissingBrace,
        CorruptCookedFont,
        BindingNeedsRootAndProperty,
        BindingUnknownSource,
        BindingNotUIProperty,
        BindingReadOnly,
        BindingCannotResolve,
        DefaultFontMissing,
        DefaultFontFailed,
        FontNotFound,
        CssUnknownProperty,
        CssInvalidValue,
        UIStyleWarning,
        UIAssetNotFound,
        StyleSheetFailed,
        UINestingTooDeep,
        WidgetParseFailed,
        UnknownUIElement,
        UnknownUIAttribute,
        UIControllerNotLoaded,
        UIXmlError,
        UIEmptyScreen,
        UIBindingError,
        FreeTypeInitFailed,
        FontLoadFailed,
        GlyphPackingFailed,
        UIScreenLoadFailed,
        AssertionFailed,
        LoadLibraryFailed,
        DlopenFailed,
        DlopenError,
        CommandLineUnknownOption,
        CommandLineMissingValue,
        CommandLineInvalidNumber,
        CommandLineExtraArgument,
        CommandLineUsage,
        CommandLineNumberValue,
        CommandLinePathValue,
        CommandLineTextValue,
        LogLevelInfo,
        LogLevelWarning,
        LogLevelError,
        JsonParseError,
        CannotReadFile,
        CannotWriteFile,
        UnknownType,
        TypeNotInstantiable,
        GameStarted,
        ClassNotLoadedFallback,
        NoDefaultPlayable,
        DefaultPlayableWrongType,
        PlayableSpawnFailed,
        GlfwError,
        PlatformInitFailed,
        WindowCreateFailed,
        GameModeMigrated,
        ModuleCopyFailed,
        TrashFailed,
        GameModuleLoaded,
        ModuleRestored,
        ModuleRestoreFailed,
        GameModuleReloaded,
        MissingAssetNoComponents,
        ModuleMissing,
        ProjectExists,
        ProjectFoldersFailed,
        ProjectWriteFailed,
        ProjectInvalid,
        ManifestInvalid,
        UnknownEngineVersion,
        ProjectNeedsUpgrade,
        ProjectNeedsNewerEngine,
        ProjectUpgradeInterrupted,
        ProjectAlreadyUpgraded,
        ProjectBackupFolder,
        ProjectReplacedFolder,
        ProjectCopyFailed,
        ProjectMoveFailed,
        ProjectBackupFailed,
        ProjectBackupMissing,
        ProjectUpgradeFailed,
        ProjectRestoreFailed,
        GameModeMigrationFailed,
        VariantMigrationFailed,
        VariantMigrated,
        ShaderIncludeDepth,
        ShaderMalformedInclude,
        ShaderIncludeMissing,
        ShaderFileMissing,
        SpirvCrossError,
        GlslangError,
        MetalOnlyOnApple,
        ShaderLoadFailed,
        ShaderCompileFailed,
        PipelineFailed,
        CorruptCookedTexture,
        StbImageError,
        ModelHasNoMeshes,
        UfbxError,
        CorruptCookedModel,
        ConvexHullFallback,
        ConvexHullFailed,
        MeshColliderFailed,
        StreamingFailed,
        ReloadComponentMissing,
        ReloadObjectTypeMissing,
        ReloadTypeFallback,
        ReloadTypeRemoved,
        ObjectIdCollision,
        ParentCycle,
        ParentOtherLevel,
        ComponentAbstract,
        ComponentDropped,
        MissingComponentType,
        LinkedAssetMissing,
        VariantParentInvalid,
        MissingObjectType,
        TemplateNotPlaceable,
        NotLevelObjectAsset,
        LevelObjectAssetUnreadable,
        CollectionLoadFailed,
        CollectionNotObject,
        LevelWriteFailed,
        CorruptCookedJson,
        DuplicateAssetGuid,
        AssetMetaDamaged,
        AssetScanIncomplete,
        NoImporter,
        CookedWriteFailed,
        AssetLoadFailed,
        AssetCookFailed,
        MissingCookedData,
        AssetNotSet,
        AssetNotFound,
        AssetWrongType,
        CookedManifestMissing,
        AssetWriteFailed,
        TypeRegisteredTwice,
        MetalTextureFailed,
        MslCompileFailed,
        UnknownError,
        EntryPointMissing,
        PipelineCreateFailed,
        MetalUnavailable,
        DX11BufferFailed,
        DX11TextureFailed,
        D3DCompileFailed,
        D3DCompileError,
        InputLayoutFailed,
        DX11DeviceFailed,
        DX11DebugLayerMissing,
        ModelTextureAmbiguous,
        GraphicsDeviceLost,
        SwapchainFailed,
        TooManyLights,
        BindingNotPropertyOrComponent,
        BindingNoProperty,
        ClassNotLoaded,
        NotLevelObjectType,
        WorldTypeAsEngineObject,
        TypeAbstract,
        NotAComponent,
        ProcessStartFailed,
        TextFileNotObject,
        NewFolderName,
        NewLevelName,
        NewCollectionName,
        NewTemplateName,
        NewMaterialName,
        NewScreenName,
        NewWidgetName,
        NewStyleSheetName,
        CameraName,
        MissingNamed,
        MainLevelName,
        MainCollectionName,
        FaultMemoryAccess,
        FaultStackOverflow,
        FaultArithmetic,
        FaultIllegalInstruction,
        FaultAssertion,
        FaultPureVirtualCall,
        FaultInvalidParameter,
        FaultTerminate,
        FaultAbort,
        FaultException,
        FaultUnknown,
        FaultAtAddress,
        FaultWithDetail,
        FaultInFunction,
        GameCodeFailed,
        GameTypeFailed,
        GameObjectFailed,
        UnknownException,
        ConstructorFailed,
        LibraryStartFailed,
        PlayerCrashed,
        PlayerCrashedMessage,
        ModuleKeptAfterFault,
        DefaultSortingLayer,
        TileChunksUnreadable,
        NewSpriteSheetName,
        NewSpriteAnimationName,
        NewTileSetName,
        Count
    };

    struct EngineTextInfo
    {
        const char* key;
        const char* english;
        int argumentCount;
    };

    const EngineTextInfo& GetTextInfo(EngineText text);
    std::optional<EngineText> FindEngineText(std::string_view key);

    class EngineTextTable
    {
    public:
        static EngineTextTable& Get();

        const std::string& Lookup(EngineText text) const { return m_texts[static_cast<size_t>(text)]; }
        bool SetOverride(EngineText text, std::string value);
        void Reset();

    private:
        EngineTextTable();

        std::array<std::string, static_cast<size_t>(EngineText::Count)> m_texts;
    };

    inline const char* Text(EngineText text)
    {
        return EngineTextTable::Get().Lookup(text).c_str();
    }

    template <typename... Args>
    std::string Text(EngineText text, const Args&... arguments)
    {
        DeimosAssert(GetTextInfo(text).argumentCount == static_cast<int>(sizeof...(Args)), "EngineText used with the wrong number of arguments");
        return std::vformat(EngineTextTable::Get().Lookup(text), std::make_format_args(arguments...));
    }
}
