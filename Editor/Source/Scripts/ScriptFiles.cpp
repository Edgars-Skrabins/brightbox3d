#include "Scripts/ScriptFiles.h"

#include "Assets/AssetType.h"
#include "Core/FileSystem.h"
#include "Core/StringUtils.h"
#include "Platform/Shell.h"
#include "Reflection/TypeRegistry.h"
#include "Services/ScriptLibrary.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <regex>
#include <string_view>
#include <system_error>
#include <vector>

namespace BrightBox3D::Editor::ScriptFiles
{
    namespace
    {
        constexpr std::string_view ReservedWords[] = {
            "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor", "bool", "break",
            "case", "catch", "char", "char8_t", "char16_t", "char32_t", "class", "compl", "concept", "const",
            "consteval", "constexpr", "constinit", "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype", "default",
            "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "export", "extern", "false",
            "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace",
            "new", "noexcept", "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private", "protected",
            "public", "register", "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static", "static_assert",
            "static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef",
            "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "wchar_t", "while",
            "xor", "xor_eq"
        };

        Core::Result<void, EditorError> MovePath(const std::filesystem::path& from, const std::filesystem::path& to)
        {
            std::error_code error;
            if (std::filesystem::exists(to, error) && !Core::FileSystem::IsSameFile(from, to))
            {
                return EditorError(EditorText::ScriptPathExists, to.filename().string());
            }
            std::filesystem::create_directories(to.parent_path(), error);
            std::filesystem::rename(from, to, error);
            if (error)
            {
                return EditorError(EditorText::ScriptFileFailed, from.filename().string(), error.message());
            }
            return {};
        }

        struct FileMove
        {
            std::filesystem::path from;
            std::filesystem::path to;
        };

        void UndoMoves(const std::vector<FileMove>& moves)
        {
            std::error_code error;
            for (const FileMove& move : moves)
            {
                std::filesystem::rename(move.to, move.from, error);
            }
        }

        struct FileChange
        {
            std::filesystem::path from;
            std::filesystem::path to;
            std::string before;
            std::string after;

            bool IsMoved() const { return to != from; }
            bool IsCaseChange() const { return IsMoved() && Core::FileSystem::IsSameFile(from, to); }
        };

        void UndoChanges(const std::vector<FileChange>& changes)
        {
            std::error_code error;
            for (const FileChange& change : changes)
            {
                if (change.IsCaseChange())
                {
                    std::filesystem::rename(change.to, change.from, error);
                }
                else if (change.IsMoved())
                {
                    std::filesystem::remove(change.to, error);
                }
                if (!change.from.empty())
                {
                    Core::FileSystem::WriteText(change.from, change.before);
                }
            }
        }

        Core::Result<void, EditorError> ApplyChanges(const std::vector<FileChange>& changes)
        {
            std::error_code error;
            for (const FileChange& change : changes)
            {
                if (change.IsMoved() && !change.IsCaseChange() && std::filesystem::exists(change.to, error))
                {
                    return EditorError(EditorText::ScriptPathExists, change.to.filename().string());
                }
            }
            for (const FileChange& change : changes)
            {
                if (change.IsCaseChange() && (std::filesystem::rename(change.from, change.to, error), error))
                {
                    UndoChanges(changes);
                    return EditorError(EditorText::ScriptFileFailed, change.from.filename().string(), error.message());
                }
                if (!Core::FileSystem::WriteText(change.to, change.after))
                {
                    UndoChanges(changes);
                    return EditorError(EditorText::ScriptWriteFailed, change.to.filename().string());
                }
            }
            for (const FileChange& change : changes)
            {
                if (change.IsMoved() && !change.IsCaseChange() && !change.from.empty() && !std::filesystem::remove(change.from, error))
                {
                    UndoChanges(changes);
                    return EditorError(EditorText::ScriptFileFailed, change.from.filename().string(), error.message());
                }
            }
            return {};
        }

        bool IsWordCharacter(char character)
        {
            return std::isalnum(static_cast<unsigned char>(character)) || character == '_';
        }

        std::string ReplaceWordOutsideStrings(const std::string& text, const std::string& oldWord, const std::string& newWord)
        {
            std::string result;
            bool isQuoted = false;
            for (size_t index = 0; index < text.size();)
            {
                size_t end = index;
                while (end < text.size() && IsWordCharacter(text[end]))
                {
                    ++end;
                }
                if (end > index)
                {
                    std::string word = text.substr(index, end - index);
                    result += word == oldWord && !isQuoted ? newWord : word;
                    index = end;
                    continue;
                }
                bool isEscape = isQuoted && text[index] == '\\' && index + 1 < text.size();
                if (text[index] == '"' && (isQuoted || index == 0 || text[index - 1] != '\''))
                {
                    isQuoted = !isQuoted;
                }
                else if (text[index] == '\n')
                {
                    isQuoted = false;
                }
                size_t length = isEscape ? 2 : 1;
                result += text.substr(index, length);
                index += length;
            }
            return result;
        }

        std::string RenameClassIn(const std::string& text, const std::string& oldName, const std::string& newName)
        {
            std::regex include("(#[ \\t]*include[ \\t]*\"(?:[^\"\\n]*/)?)" + oldName + "(\\" + ScriptLibrary::HeaderExtension + "\")");
            return ReplaceWordOutsideStrings(std::regex_replace(text, include, "$1" + newName + "$2"), oldName, newName);
        }

        Core::Result<std::vector<FileChange>, EditorError> PlanRename(const ScriptEntry& script, const std::string& newName, ScriptLibrary& library)
        {
            std::vector<FileChange> changes;
            for (const ScriptEntry& other : library.GetScripts())
            {
                for (const std::filesystem::path& file : { other.header, other.source })
                {
                    if (file.empty())
                    {
                        continue;
                    }
                    std::optional<std::string> text = Core::FileSystem::ReadText(file);
                    if (!text)
                    {
                        return EditorError(EditorText::ScriptReadFailed, file.filename().string());
                    }
                    bool isRenamed = file == script.header || file == script.source;
                    FileChange change{ file, isRenamed ? file.parent_path() / (newName + file.extension().string()) : file, *text, RenameClassIn(*text, script.className, newName) };
                    if (change.to != change.from || change.after != change.before)
                    {
                        changes.push_back(std::move(change));
                    }
                }
            }
            return changes;
        }

        std::string LastLine(const std::string& text)
        {
            std::string trimmed = Core::Trim(text);
            return trimmed.substr(trimmed.rfind('\n') + 1);
        }

        std::string WithoutLine(std::string text, const std::string& line)
        {
            for (size_t start = text.find(line); start != std::string::npos; start = text.find(line, start))
            {
                size_t end = text.find('\n', start);
                text.erase(start, end == std::string::npos ? std::string::npos : end + 1 - start);
            }
            return text;
        }

        std::string WithRedirect(const std::string& text, const std::string& redirect, const std::string& selfRedirect)
        {
            std::string result = WithoutLine(text, LastLine(selfRedirect));
            std::string statement = LastLine(redirect);
            if (result.find(statement) != std::string::npos)
            {
                return result;
            }
            std::string include = Core::Trim(redirect.substr(0, redirect.find(statement)));
            return result + (result.find(include) == std::string::npos ? redirect : statement + "\n");
        }

        Core::Result<void, EditorError> AddRedirect(std::vector<FileChange>& changes, const ScriptEntry& script, const std::string& newName)
        {
            Core::Result<std::string, EditorError> redirect = RenderTypeRedirect(newName, script.className);
            if (!redirect)
            {
                return redirect.GetError();
            }
            Core::Result<std::string, EditorError> selfRedirect = RenderTypeRedirect(newName, newName);
            if (!selfRedirect)
            {
                return selfRedirect.GetError();
            }
            if (script.source.empty())
            {
                std::string include = std::string("#include \"") + newName + ScriptLibrary::HeaderExtension + "\"\n";
                changes.push_back({ {}, script.header.parent_path() / (newName + ScriptLibrary::SourceExtension), {}, include + *redirect });
                return {};
            }
            for (FileChange& change : changes)
            {
                if (change.from == script.source)
                {
                    change.after = WithRedirect(change.after, *redirect, *selfRedirect);
                }
            }
            return {};
        }

        bool IsInside(const std::string& folder, const std::string& candidate)
        {
            return candidate == folder || candidate.starts_with(folder + "/");
        }
    }

    std::string JoinFolder(const std::string& parent, const std::string& name)
    {
        return parent.empty() ? name : parent + "/" + name;
    }

    std::string FolderName(const std::string& folder)
    {
        return std::filesystem::path(folder).filename().string();
    }

    std::string ParentFolder(const std::string& folder)
    {
        return std::filesystem::path(folder).parent_path().generic_string();
    }

    Core::Result<std::string, EditorError> CreateFolder(const std::filesystem::path& root, const std::string& parent)
    {
        std::string base = Assets::NewAssetName(Assets::AssetType::Folder);
        std::string folder = JoinFolder(parent, base);
        std::error_code error;
        for (int suffix = 1; std::filesystem::exists(root / folder, error); ++suffix)
        {
            folder = JoinFolder(parent, base + " " + std::to_string(suffix));
        }
        std::filesystem::create_directories(root / folder, error);
        if (error)
        {
            return EditorError(EditorText::ScriptFileFailed, folder, error.message());
        }
        return folder;
    }

    Core::Result<std::string, EditorError> RenameFolder(const std::filesystem::path& root, const std::string& folder, const std::string& name)
    {
        if (!Core::FileSystem::IsValidFileName(name))
        {
            return EditorError(EditorText::FileNameInvalid, name);
        }
        std::string target = JoinFolder(ParentFolder(folder), name);
        if (target == folder)
        {
            return target;
        }
        if (Core::Result<void, EditorError> moved = MovePath(root / folder, root / target); !moved)
        {
            return moved.GetError();
        }
        return target;
    }

    Core::Result<std::string, EditorError> MoveFolder(const std::filesystem::path& root, const std::string& folder, const std::string& targetParent)
    {
        std::string target = JoinFolder(targetParent, FolderName(folder));
        if (IsInside(folder, targetParent) || target == folder)
        {
            return folder;
        }
        if (Core::Result<void, EditorError> moved = MovePath(root / folder, root / target); !moved)
        {
            return moved.GetError();
        }
        return target;
    }

    Core::Result<void, EditorError> MoveScript(const std::filesystem::path& root, const ScriptEntry& script, const std::string& targetFolder)
    {
        if (script.folder == targetFolder)
        {
            return {};
        }
        std::vector<FileMove> finished;
        for (const std::filesystem::path& file : { script.header, script.source })
        {
            if (file.empty())
            {
                continue;
            }
            FileMove move{ file, root / JoinFolder(targetFolder, file.filename().string()) };
            if (Core::Result<void, EditorError> moved = MovePath(move.from, move.to); !moved)
            {
                UndoMoves(finished);
                return moved;
            }
            finished.push_back(std::move(move));
        }
        return {};
    }

    bool IsClassName(const std::string& name)
    {
        if (name.empty() || std::isdigit(static_cast<unsigned char>(name.front())))
        {
            return false;
        }
        for (char character : name)
        {
            if (!std::isalnum(static_cast<unsigned char>(character)) && character != '_')
            {
                return false;
            }
        }
        return std::ranges::find(ReservedWords, name) == std::end(ReservedWords);
    }

    Core::Result<void, EditorError> ValidateNewClassName(const std::string& name, ScriptLibrary& library)
    {
        if (!IsClassName(name))
        {
            return EditorError(EditorText::ScriptNameInvalid, name);
        }
        if (Reflection::TypeRegistry::Find(name) || library.FindByClass(name))
        {
            return EditorError(EditorText::ScriptNameTaken, name);
        }
        return {};
    }

    Core::Result<std::filesystem::path, EditorError> CreateScript(const std::filesystem::path& root, const std::string& folder, const std::string& className, ScriptTemplate scriptTemplate)
    {
        Core::Result<ScriptSources, EditorError> sources = RenderScriptTemplate(scriptTemplate, className);
        if (!sources)
        {
            return sources.GetError();
        }
        std::filesystem::path directory = folder.empty() ? root : root / folder;
        std::filesystem::path header = directory / (className + ScriptLibrary::HeaderExtension);
        std::filesystem::path source = directory / (className + ScriptLibrary::SourceExtension);
        std::error_code error;
        for (const std::filesystem::path& file : { header, source })
        {
            if (std::filesystem::exists(file, error))
            {
                return EditorError(EditorText::ScriptPathExists, file.filename().string());
            }
        }
        if (!Core::FileSystem::WriteText(header, sources->header) || !Core::FileSystem::WriteText(source, sources->source))
        {
            return EditorError(EditorText::ScriptWriteFailed, source.filename().string());
        }
        return source;
    }

    Core::Result<void, EditorError> RenameScript(const ScriptEntry& script, const std::string& newName, ScriptLibrary& library)
    {
        if (newName == script.className)
        {
            return {};
        }
        if (Core::Result<void, EditorError> valid = ValidateNewClassName(newName, library); !valid)
        {
            return valid;
        }
        Core::Result<std::vector<FileChange>, EditorError> changes = PlanRename(script, newName, library);
        if (!changes)
        {
            return changes.GetError();
        }
        if (Core::Result<void, EditorError> redirected = AddRedirect(*changes, script, newName); !redirected)
        {
            return redirected;
        }
        return ApplyChanges(*changes);
    }

    Core::Result<void, EditorError> DeleteScript(const ScriptEntry& script)
    {
        for (const std::filesystem::path& file : { script.header, script.source })
        {
            if (file.empty())
            {
                continue;
            }
            if (Core::Result<void> trashed = Platform::Shell::MoveToTrash(file); !trashed)
            {
                return EditorError(EditorText::ScriptFileFailed, file.filename().string(), trashed.GetError().GetText());
            }
        }
        return {};
    }
}
