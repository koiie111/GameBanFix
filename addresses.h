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

#pragma once
#include "platform.h"
#include "stdint.h"
#include "utils/module.h"
#include "utlstring.h"
#include "utlmap.h"
#include "variant.h"
#include "gameconfig.h"

#ifdef _WIN32
#define ROOTBIN "/bin/win64/"
#define GAMEBIN "/csgo/bin/win64/"
#else
#define ROOTBIN "/bin/linuxsteamrt64/"
#define GAMEBIN "/csgo/bin/linuxsteamrt64/"
#endif

// Can't be forward-declared, can't include cgamerules.h.. just define it here
struct CGcBanInformation_t
{
    uint32_t m_uiReason;
    double m_dblUnk;
    double m_dblExpiration;
    uint32_t m_uiAccountId;
};

using BanMap = CUtlOrderedMap<uint32, CGcBanInformation_t, uint32>;

namespace addresses {
constexpr const char* BanMapSignature = "CCSGameRules__sm_mapGcBanInformation";
BanMap* ResolveBanMap(CGameConfig& config, char* error, size_t maxlen);
} // namespace addresses
