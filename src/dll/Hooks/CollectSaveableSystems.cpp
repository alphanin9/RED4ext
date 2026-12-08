#include "CollectSaveableSystems.hpp"
#include "Addresses.hpp"
#include "Detail/AddressHashes.hpp"
#include "Hook.hpp"
#include "stdafx.hpp"

#include <cstddef>

namespace
{
bool isAttached = false;

using GameSystems = RED4ext::DynArray<RED4ext::Handle<RED4ext::IScriptable>>;

// Since 2.51 the systems collection is inlined into this function. The only game instance state it reads is the
// systems array (data and size, at the very start), so the filtered systems are passed through a stand-in object
// instead of modifying the game instance, which other code may read meanwhile.
struct SaveSystemsView
{
    uint8_t unk00[0x38];
    GameSystems systemInstances;
};
static_assert(offsetof(SaveSystemsView, systemInstances) == offsetof(RED4ext::GameInstance, systemInstances));

uint64_t _GameInstance_SaveSystems(RED4ext::GameInstance* aThis, void* a2, void* a3, void* a4, void* a5);
Hook<decltype(&_GameInstance_SaveSystems)> GameInstance_SaveSystems(Hashes::GameInstance_SaveSystems,
                                                                    &_GameInstance_SaveSystems);

uint64_t _GameInstance_SaveSystems(RED4ext::GameInstance* aThis, void* a2, void* a3, void* a4, void* a5)
{
    static constexpr auto MaxSaveableSystems = 160;
    static constexpr auto PreSaveVFuncIndex = 0x130 / sizeof(uintptr_t);

    static RED4ext::UniversalRelocFunc<void (*)()> DefaultPreSaveVFunc(Hashes::IGameSystem_DefaultPreSave);
    static const auto defaultPreSave = reinterpret_cast<uintptr_t>(static_cast<void (*)()>(DefaultPreSaveVFunc));

    SaveSystemsView view{};
    for (const auto& system : aThis->systemInstances)
    {
        if (!system.instance)
            continue;

        auto systemVFT = *reinterpret_cast<uintptr_t**>(system.instance);

        if (systemVFT[PreSaveVFuncIndex] == defaultPreSave)
            continue;

        view.systemInstances.PushBack(system);

        if (view.systemInstances.size() == MaxSaveableSystems)
            break;
    }

    return GameInstance_SaveSystems(reinterpret_cast<RED4ext::GameInstance*>(&view), a2, a3, a4, a5);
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
