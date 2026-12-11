/**
 * =============================================================================
 * CS2Fixes
 * Copyright (C) 2023-2026 Source2ZE
 * =============================================================================
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License, version 3.0, as published by the
 * Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "detours.h"
#include "convar.h"
#include "gameconfig.h"

#include <atomic>

namespace {
BanMap* banMap = nullptr;
std::atomic<BanMap*> activeBanMap{nullptr};

KHook::Return<void> Detour_GameSystem_Think_CheckSteamBan()
{
    auto* pMap = activeBanMap.load(std::memory_order_relaxed);
    if (!pMap || pMap->Count() == 0) return { KHook::Action::Ignore };
    static ConVarRefAbstract sv_kick_players_with_cooldown("sv_kick_players_with_cooldown");

    // Fix competitive cooldowns still being applied without sv_kick_players_with_cooldown 2
    if (sv_kick_players_with_cooldown.GetInt() < 2)
    {
        for (int i = pMap->FirstInorder(); i != pMap->InvalidIndex();)
        {
            int next = pMap->NextInorder(i);
            uint32_t reason = pMap->Element(i).m_uiReason;

            if (reason == 20 || reason == 22 || reason == 23) pMap->RemoveAt(i);

            i = next;
        }
    }

    return { KHook::Action::Ignore };
}

KHook::Return<void> Detour_GameSystem_Think_CheckSteamBan_Post()
{
    auto* pMap = activeBanMap.load(std::memory_order_relaxed);

    // After player has been kicked, remove any ban entries, to prevent spreading to all new joining players
    // Implementation shared by @aiolos1045
    if (pMap && pMap->Count() > 0) pMap->RemoveAll();

    return { KHook::Action::Ignore };
}

class CheckSteamBanHook : public KHook::Function<void>
{
  public:
    CheckSteamBanHook() : Function(Detour_GameSystem_Think_CheckSteamBan, Detour_GameSystem_Think_CheckSteamBan_Post) {}
    bool IsRegistered() const { return _associated_hook_id != KHook::INVALID_HOOK; }
};

// Metamod owns registered hook IDs and removes them before closing the plugin.
CheckSteamBanHook checkSteamBanHook;
} // namespace

bool InitBanHook(CGameConfig& config, char* error, size_t maxlen)
{
    auto* map = addresses::ResolveBanMap(config, error, maxlen);
    if (!map) return false;

    constexpr const char* signature = "GameSystem_Think_CheckSteamBan";
    auto* address = config.ResolveSignature(signature, error, maxlen);
    if (!address) return false;

    checkSteamBanHook.Configure(address);
    if (!checkSteamBanHook.IsRegistered())
    {
        if (error && maxlen) snprintf(error, maxlen, "KHook could not register %s", signature);
        return false;
    }

    banMap = map;
    SetBanHookActive(true);
    Message("Registered %s at %p", signature, address);
    return true;
}

void SetBanHookActive(bool active)
{
    activeBanMap.store(active ? banMap : nullptr, std::memory_order_relaxed);
}
