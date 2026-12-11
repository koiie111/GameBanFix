#include "gameconfig.h"
#include "addresses.h"
#include "khook.hpp"
#include <cctype>
#include <sstream>

CGameConfig::CGameConfig(const std::string& gameDir, const std::string& path)
{
    this->m_szGameDir = gameDir;
    this->m_szPath = path;
    this->m_pKeyValues = new KeyValues("Games");
}

CGameConfig::~CGameConfig() { delete m_pKeyValues; }

bool CGameConfig::Init(IFileSystem* filesystem, char* conf_error, int conf_error_size)
{
    if (!m_pKeyValues->LoadFromFile(filesystem, m_szPath.c_str(), nullptr))
    {
        snprintf(conf_error, conf_error_size, "Failed to load gamedata file");
        return false;
    }

    KeyValues* game = m_pKeyValues->FindKey(m_szGameDir.c_str(), false);
    if (game)
    {
#if defined _LINUX
        const char* platform = "linux";
#else
        const char* platform = "windows";
#endif

        KeyValues* offsets = game->FindKey("Offsets", false);
        if (offsets)
        {
            FOR_EACH_SUBKEY(offsets, it) { m_umOffsets[it->GetName()] = it->GetInt(platform, -1); }
        }

        KeyValues* signatures = game->FindKey("Signatures", false);
        if (signatures)
        {
            FOR_EACH_SUBKEY(signatures, it)
            {
                m_umLibraries[it->GetName()] = std::string(it->GetString("library"));
                m_umSignatures[it->GetName()] = std::string(it->GetString(platform));
            }
        }
    }
    else
    {
        snprintf(conf_error, conf_error_size, "Failed to find game: %s", m_szGameDir.c_str());
        return false;
    }
    return true;
}

const std::string CGameConfig::GetPath() { return m_szPath; }

const char* CGameConfig::GetSignature(const std::string& name)
{
    auto it = m_umSignatures.find(name);
    if (it == m_umSignatures.end())
    {
        return nullptr;
    }
    return it->second.c_str();
}

int CGameConfig::GetOffset(const std::string& name)
{
    auto it = m_umOffsets.find(name);
    if (it == m_umOffsets.end())
    {
        return -1;
    }
    return it->second;
}

const char* CGameConfig::GetLibrary(const std::string& name)
{
    auto it = m_umLibraries.find(name);
    if (it == m_umLibraries.end())
    {
        return nullptr;
    }
    return it->second.c_str();
}

void* CGameConfig::ResolveSignature(const char* name, char* error, size_t maxlen, CModule** resolvedModule)
{
    const char* signature = GetSignature(name);
    if (!signature || !signature[0] || (signature[0] == '@' && !signature[1]))
    {
        if (error && maxlen) snprintf(error, maxlen, "Missing signature or symbol: %s", name);
        return nullptr;
    }

    const char* library = GetLibrary(name);
    const char* path = ROOTBIN;
    const char* moduleName = library;
    if (library && strcmp(library, "server") == 0) path = GAMEBIN;
    else if (library && strcmp(library, "client") == 0 && !CommandLine()->HasParm("-dedicated")) path = GAMEBIN;
    else if (library && strcmp(library, "engine") == 0) moduleName = "engine2";
#ifdef _WIN32
    else if (library && strcmp(library, "hammer") == 0 && CommandLine()->HasParm("-tools")) moduleName = "tools/hammer";
#endif
    else if (!library || (strcmp(library, "tier0") != 0 && strcmp(library, "vscript") != 0 &&
                          strcmp(library, "networksystem") != 0))
    {
        if (error && maxlen) snprintf(error, maxlen, "Unsupported library '%s' for %s", library ? library : "", name);
        return nullptr;
    }

    auto& module = m_modules[library];
    if (!module) module = std::make_unique<CModule>(path, moduleName);
    if (!module->IsValid())
    {
        if (error && maxlen) snprintf(error, maxlen, "Could not read module '%s' for %s", moduleName, name);
        return nullptr;
    }

    void* address = nullptr;
    if (signature[0] == '@')
    {
        address = dlsym(module->m_hModule, signature + 1);
        // An export can be data, or on Linux come from a dependency.
        if (address && !module->ContainsCode(reinterpret_cast<uintptr_t>(address), 1))
        {
            if (error && maxlen) snprintf(error, maxlen, "Invalid code address for %s in %s", name, moduleName);
            return nullptr;
        }
    }
    else
    {
        std::istringstream tokens(HexToPattern(signature));
        std::string pattern;
        size_t width = 0;
        bool hasFixedByte = false;
        for (std::string token; tokens >> token; ++width)
        {
            const bool wildcard = token == "?" || token == "??";
            const bool byte = token.size() == 2 &&
                std::isxdigit(static_cast<unsigned char>(token[0])) && std::isxdigit(static_cast<unsigned char>(token[1]));
            if (!wildcard && !byte)
            {
                if (error && maxlen) snprintf(error, maxlen, "Malformed signature: %s", name);
                return nullptr;
            }
            if (width != 0) pattern += ' ';
            pattern += wildcard ? "?" : token;
            hasFixedByte |= byte;
        }
        if (hasFixedByte)
        {
            for (const auto& section : module->m_sections)
            {
                if (!section.m_bExecutable || section.m_iSize < width) continue;
                // KHook takes the number of candidate starts, including the last full match.
                auto* cursor = static_cast<uint8_t*>(section.m_pBase);
                size_t remaining = section.m_iSize - width + 1;
                while (remaining)
                {
                    auto* match = static_cast<uint8_t*>(KHook::LookupSignature(cursor, remaining, pattern.c_str()));
                    if (!match) break;
                    if (address)
                    {
                        if (error && maxlen) snprintf(error, maxlen, "Ambiguous signature: %s in %s", name, moduleName);
                        return nullptr;
                    }
                    address = match;
                    // Include overlapping matches and keep checking later sections.
                    remaining -= static_cast<size_t>(match - cursor) + 1;
                    cursor = match + 1;
                }
            }
        }
    }

    if (!address)
    {
        if (error && maxlen) snprintf(error, maxlen, "Could not resolve %s in %s", name, moduleName);
        return nullptr;
    }

    if (resolvedModule) *resolvedModule = module.get();
    return address;
}

// Static functions
std::string CGameConfig::GetDirectoryName(const std::string& directoryPathInput)
{
    std::string directoryPath = std::string(directoryPathInput);

    const auto end = directoryPath.find_last_not_of("/\\");
    if (end == std::string::npos) return {};
    const auto separator = directoryPath.find_last_of("/\\", end);
    const auto start = separator == std::string::npos ? 0 : separator + 1;
    return directoryPath.substr(start, end - start + 1);
}

std::string CGameConfig::HexToPattern(const char* src)
{
    std::string pattern;

    for (const char* p = src; *p;)
    {
        if (p[0] == '\\' && (p[1] == 'x' || p[1] == 'X') && p[2] && p[3])
        {
            char byteStr[3] = { p[2], p[3], '\0' };

            if (!pattern.empty()) pattern += ' ';

            if (strcmp(byteStr, "2A") == 0 || strcmp(byteStr, "2a") == 0) pattern += '?';
            else
                pattern += byteStr;

            p += 4;
        }
        else
        {
            pattern += *p;
            p++;
        }
    }

    return pattern;
}
