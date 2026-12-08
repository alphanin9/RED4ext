#include "CollectSaveableSystems.hpp"
#include "Addresses.hpp"
#include "Detail/AddressHashes.hpp"
#include "Hook.hpp"
#include "stdafx.hpp"

#include <array>
#include <cstddef>
#include <cstring>

namespace
{
bool isAttached = false;

using GameSystems = RED4ext::DynArray<RED4ext::Handle<RED4ext::IScriptable>>;

// Since 2.51 the systems collection is inlined into this function, which reads the systems from aThis + 0x38.
uint64_t _GameInstance_SaveSystems(void* aThis, void* a2, void* a3, void* a4, void* a5);
Hook<decltype(&_GameInstance_SaveSystems)> GameInstance_SaveSystems(Hashes::GameInstance_SaveSystems,
                                                                    &_GameInstance_SaveSystems);

uint64_t _GameInstance_SaveSystems(void* aThis, void* a2, void* a3, void* a4, void* a5)
{
    static constexpr auto SystemsOffset = 0x38;
    static constexpr auto MaxSaveableSystems = 160;
    static constexpr auto PreSaveVFuncIndex = 0x130 / sizeof(uintptr_t);

    static RED4ext::UniversalRelocFunc<void (*)()> DefaultPreSaveVFunc(Hashes::IGameSystem_DefaultPreSave);
    static const auto defaultPreSave = reinterpret_cast<uintptr_t>(static_cast<void (*)()>(DefaultPreSaveVFunc));

    auto& allSystems = *reinterpret_cast<GameSystems*>(reinterpret_cast<uintptr_t>(aThis) + SystemsOffset);

    GameSystems saveableSystems;
    for (const auto& system : allSystems)
    {
        if (!system.instance)
            continue;

        auto systemVFT = *reinterpret_cast<uintptr_t**>(system.instance);

        if (systemVFT[PreSaveVFuncIndex] == defaultPreSave)
            continue;

        saveableSystems.PushBack(system);

        if (saveableSystems.size() == MaxSaveableSystems)
            break;
    }

    // The game only reads the array to collect the systems, so swap it for the duration of the call.
    std::array<std::byte, sizeof(GameSystems)> backup;
    std::memcpy(backup.data(), &allSystems, sizeof(GameSystems));
    std::memcpy(&allSystems, &saveableSystems, sizeof(GameSystems));

    auto result = GameInstance_SaveSystems(aThis, a2, a3, a4, a5);

    std::memcpy(&saveableSystems, &allSystems, sizeof(GameSystems));
    std::memcpy(&allSystems, backup.data(), sizeof(GameSystems));

    return result;
}
} // namespace

bool Hooks::CollectSaveableSystems::Attach()
{
    spdlog::trace("Trying to attach the hook for collect saveable systems at {:#x}...",
                  GameInstance_SaveSystems.GetAddress());

    auto result = GameInstance_SaveSystems.Attach();
    if (result != NO_ERROR)
    {
        spdlog::error("Could not attach the hook for collect saveable systems. Detour error code: {}", result);
    }
    else
    {
        spdlog::trace("The hook for collect saveable systems was attached");
    }

    isAttached = result == NO_ERROR;
    return isAttached;
}

bool Hooks::CollectSaveableSystems::Detach()
{
    if (!isAttached)
    {
        return false;
    }

    spdlog::trace("Trying to detach the hook for collect saveable systems at {:#x}...",
                  GameInstance_SaveSystems.GetAddress());

    auto result = GameInstance_SaveSystems.Detach();
    if (result != NO_ERROR)
    {
        spdlog::error("Could not detach the hook for collect saveable systems. Detour error code: {}", result);
    }
    else
    {
        spdlog::trace("The hook for collect saveable systems was detached");
    }

    isAttached = result != NO_ERROR;
    return !isAttached;
}
