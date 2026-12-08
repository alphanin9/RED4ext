#include "LoadScriptBlob.hpp"
#include "App.hpp"
#include "Detail/AddressHashes.hpp"
#include "Hook.hpp"
#include "Systems/ScriptCompilationSystem.hpp"
#include "Utils.hpp"

#include <fmt/format.h>
#include <fmt/std.h>

#include <optional>

namespace
{
bool isAttached = false;

// The game loads script blobs through two script loader entry points: a plain one (base blob + patch blob) and one
// that also loads mod.io script mods. Besides the initial load, the game calls them when reloading scripts in-game
// (when the blob changes on disk, or for mod.io script mods), passing the engine's scripts blob path.
//
// That path deliberately still points at the unmodified blob, because the game matches mod blobs to it by file name.
// The catch is that the reload would then load the vanilla scripts and throw away everything scc compiled.
//
// So when the unmodified blob is requested, these hooks load the modded one instead. Up to 2.5 both loaders read the
// base blob through ScriptBundle::LoadFromFile; since 2.51 that read is inlined into the loaders, so the loaders
// themselves are hooked too. Their initial load already receives the modded blob from the LoadScripts hook.

bool _ScriptBundle_LoadFromFile(void* aBundle, const RED4ext::CString& aPath);
Hook<decltype(&_ScriptBundle_LoadFromFile)> ScriptBundle_LoadFromFile(Hashes::ScriptBundle_LoadFromFile,
                                                                      &_ScriptBundle_LoadFromFile);

bool _ScriptLoader_LoadBlob(void* aLoader, const RED4ext::CString& aPath, const RED4ext::CString& aPatchPath,
                            void* aReport);
Hook<decltype(&_ScriptLoader_LoadBlob)> ScriptLoader_LoadBlob(Hashes::ScriptLoader_LoadBlob, &_ScriptLoader_LoadBlob);

bool _ScriptLoader_LoadBlobWithMods(void* aLoader, const RED4ext::CString& aPath, const RED4ext::CString& aModsPath,
                                    void* a4, void* aReport);
Hook<decltype(&_ScriptLoader_LoadBlobWithMods)> ScriptLoader_LoadBlobWithMods(Hashes::ScriptLoader_LoadBlobWithMods,
                                                                              &_ScriptLoader_LoadBlobWithMods);

bool IsUnmodifiedScriptsBlob(const std::filesystem::path& aPath)
{
    auto scriptCompilationSystem = App::Get()->GetScriptCompilationSystem();
    const auto unmodified = scriptCompilationSystem->HasScriptsBlob() ? scriptCompilationSystem->GetScriptsBlob()
                                                                      : App::Get()->GetPaths()->GetDefaultScriptsBlob();

    std::error_code error;
    if (std::filesystem::equivalent(aPath, unmodified, error))
    {
        return true;
    }

    if (!error)
    {
        return false;
    }

    return aPath.lexically_normal() == unmodified.lexically_normal();
}

std::optional<RED4ext::CString> GetRedirectedPath(const RED4ext::CString& aPath)
{
    auto scriptCompilationSystem = App::Get()->GetScriptCompilationSystem();
    if (!scriptCompilationSystem->HasModdedScriptsBlob() || !IsUnmodifiedScriptsBlob(aPath.c_str()))
    {
        return std::nullopt;
    }

    const auto& moddedBlob = scriptCompilationSystem->GetModdedScriptsBlob();
    spdlog::info("Redirecting script blob load from '{}' to '{}'", aPath.c_str(), moddedBlob);

    return RED4ext::CString(fmt::format("{}", moddedBlob));
}

bool _ScriptBundle_LoadFromFile(void* aBundle, const RED4ext::CString& aPath)
{
    spdlog::trace("Loading script blob '{}'", aPath.c_str());

    const auto redirected = GetRedirectedPath(aPath);
    return ScriptBundle_LoadFromFile(aBundle, redirected ? *redirected : aPath);
}

bool _ScriptLoader_LoadBlob(void* aLoader, const RED4ext::CString& aPath, const RED4ext::CString& aPatchPath,
                            void* aReport)
{
    spdlog::trace("Loading scripts from '{}'", aPath.c_str());

    const auto redirected = GetRedirectedPath(aPath);
    return ScriptLoader_LoadBlob(aLoader, redirected ? *redirected : aPath, aPatchPath, aReport);
}

bool _ScriptLoader_LoadBlobWithMods(void* aLoader, const RED4ext::CString& aPath, const RED4ext::CString& aModsPath,
                                    void* a4, void* aReport)
{
    spdlog::trace("Loading scripts with mods from '{}'", aPath.c_str());

    const auto redirected = GetRedirectedPath(aPath);
    return ScriptLoader_LoadBlobWithMods(aLoader, redirected ? *redirected : aPath, aModsPath, a4, aReport);
}

template<typename T>
bool AttachHook(T& aHook, const char* aName)
{
    spdlog::trace("Trying to attach the hook for {} at {:#x}...", aName, aHook.GetAddress());

    auto result = aHook.Attach();
    if (result != NO_ERROR)
    {
        spdlog::error("Could not attach the hook for {}. Detour error code: {}", aName, result);
        return false;
    }

    spdlog::trace("The hook for {} was attached", aName);
    return true;
}

template<typename T>
bool DetachHook(T& aHook, const char* aName)
{
    spdlog::trace("Trying to detach the hook for {} at {:#x}...", aName, aHook.GetAddress());

    auto result = aHook.Detach();
    if (result != NO_ERROR)
    {
        spdlog::error("Could not detach the hook for {}. Detour error code: {}", aName, result);
        return false;
    }

    spdlog::trace("The hook for {} was detached", aName);
    return true;
}
} // namespace

bool Hooks::LoadScriptBlob::Attach()
{
    isAttached = AttachHook(ScriptBundle_LoadFromFile, "load script blob") &&
                 AttachHook(ScriptLoader_LoadBlob, "script loader") &&
                 AttachHook(ScriptLoader_LoadBlobWithMods, "script loader with mods");
    return isAttached;
}

bool Hooks::LoadScriptBlob::Detach()
{
    if (!isAttached)
    {
        return false;
    }

    // Hook::Detach is a no-op for hooks that were never attached.
    const auto detached = DetachHook(ScriptBundle_LoadFromFile, "load script blob") &
                          DetachHook(ScriptLoader_LoadBlob, "script loader") &
                          DetachHook(ScriptLoader_LoadBlobWithMods, "script loader with mods");

    isAttached = !detached;
    return detached;
}
