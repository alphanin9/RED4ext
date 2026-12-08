#pragma once
#include <cstdint>

namespace Hashes
{
constexpr std::uint32_t WinMain = 240386859ul;
constexpr std::uint32_t QuickExit = 388826167ul;

constexpr std::uint32_t AssertionFailed = 4285205681UL;

constexpr std::uint32_t CBaseEngine_InitScripts = 4154533426UL;
constexpr std::uint32_t CBaseEngine_LoadScripts = 280894982UL;

constexpr std::uint32_t CGameApplication_AddState = 4223801011UL;

// Inlines CollectSaveableSystems since 2.51.
constexpr std::uint32_t GameInstance_SaveSystems = 2463049284UL;
constexpr std::uint32_t Global_ExecuteProcess = 2203918127UL;
constexpr std::uint32_t GsmState_SessionActive_ReportErrorCode = 2141394294UL;

constexpr std::uint32_t IGameSystem_DefaultPreSave = 2323793228UL;
constexpr std::uint32_t ScriptBundle_LoadFromFile = 3339589204UL;
constexpr std::uint32_t ScriptLoader_LoadBlob = 488317325UL;
constexpr std::uint32_t ScriptLoader_LoadBlobWithMods = 2083532749UL;
constexpr std::uint32_t ScriptValidator_Validate = 898639042UL;
} // namespace Hashes
