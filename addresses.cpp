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

#include "addresses.h"

#include <cstring>

BanMap* addresses::ResolveBanMap(CGameConfig& config, char* error, size_t maxlen)
{
    CModule* module = nullptr;
    auto* instruction = static_cast<const uint8_t*>(config.ResolveSignature(BanMapSignature, error, maxlen, &module));
    if (!instruction) return nullptr;

    // LEA r64, [RIP + disp32]. The displacement is relative to the next instruction.
    constexpr size_t instructionSize = 7;
    const auto address = reinterpret_cast<uintptr_t>(instruction);
    for (const auto& section : module->m_sections)
    {
        const auto start = reinterpret_cast<uintptr_t>(section.m_pBase);
        if (!section.m_bExecutable || section.m_iSize < instructionSize ||
            address < start || address - start > section.m_iSize - instructionSize)
            continue;

        if (instruction[0] != 0x48 || instruction[1] != 0x8D || (instruction[2] & 0xC7) != 0x05)
            break;

        int32_t displacement;
        std::memcpy(&displacement, instruction + 3, sizeof(displacement));
        const auto target = address + instructionSize + static_cast<intptr_t>(displacement);
        if (target % alignof(BanMap) == 0 && module->ContainsData(target, sizeof(BanMap)))
            return reinterpret_cast<BanMap*>(target);
        break;
    }

    if (error && maxlen)
        snprintf(error, maxlen, "Invalid map address for %s", BanMapSignature);
    return nullptr;
}
