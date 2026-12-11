#pragma once

#include "keyvalues.h"
#include "utils/module.h"
#include <memory>

#include <cstdint>
#include <string>
#include <unordered_map>

class CModule;

class CGameConfig
{
  public:
    CGameConfig(const CGameConfig&) = delete;
    CGameConfig& operator=(const CGameConfig&) = delete;
    CGameConfig(const std::string& gameDir, const std::string& path);
    ~CGameConfig();

    bool Init(IFileSystem* filesystem, char* conf_error, int conf_error_size);
    const std::string GetPath();
    const char* GetLibrary(const std::string& name);
    const char* GetSignature(const std::string& name);
    int GetOffset(const std::string& name);
    void* ResolveSignature(const char* name, char* error, size_t maxlen, CModule** resolvedModule = nullptr);
    static std::string GetDirectoryName(const std::string& directoryPathInput);
    static std::string HexToPattern(const char* src);

  private:
    std::string m_szGameDir;
    std::string m_szPath;
    KeyValues* m_pKeyValues;
    std::unordered_map<std::string, int> m_umOffsets;
    std::unordered_map<std::string, std::string> m_umSignatures;
    std::unordered_map<std::string, std::unique_ptr<CModule>> m_modules;
    std::unordered_map<std::string, std::string> m_umLibraries;
};
