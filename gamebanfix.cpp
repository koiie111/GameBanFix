#include <stdio.h>
#include "gamebanfix.h"
#include "gameconfig.h"
#include "detours.h"
#include "convar.h"
#include "filesystem/ifilesystem.h"

IVEngineServer2* g_pEngineServer2 = nullptr;

GameBanFix g_Plugin;

void Message(const char* msg, ...)
{
    va_list args;
    va_start(args, msg);

    char buf[1024] = {};
    V_vsnprintf(buf, sizeof(buf) - 1, msg, args);

    ConColorMsg(Color(255, 0, 255, 255), "\n[GameBanFix] %s\n", buf);

    va_end(args);
}

void Panic(const char* msg, ...)
{
    va_list args;
    va_start(args, msg);

    char buf[1024] = {};
    V_vsnprintf(buf, sizeof(buf) - 1, msg, args);

    Warning("\n[GameBanFix] %s\n", buf);

    va_end(args);
}

PLUGIN_EXPOSE(GameBanFix, g_Plugin);
bool GameBanFix::Load(PluginId id, ISmmAPI* ismm, char* error, size_t maxlen, bool late)
{
    PLUGIN_SAVEVARS();

    if (!KHook::__exported__khook)
    {
        if (error && maxlen) snprintf(error, maxlen, "Metamod KHook interface is unavailable");
        return false;
    }

    GET_V_IFACE_ANY(GetFileSystemFactory, g_pFullFileSystem, IFileSystem, FILESYSTEM_INTERFACE_VERSION);
    GET_V_IFACE_CURRENT(GetEngineFactory, g_pEngineServer2, IVEngineServer2, SOURCE2ENGINETOSERVER_INTERFACE_VERSION);
    GET_V_IFACE_CURRENT(GetEngineFactory, g_pCVar, ICvar, CVAR_INTERFACE_VERSION);

    CBufferStringGrowable<256> gamedirpath;
    g_pEngineServer2->GetGameDir(gamedirpath);

    std::string gamedirname = CGameConfig::GetDirectoryName(gamedirpath.Get());

#ifdef _WIN32
    const char* gamedataPath = "addons/gamebanfix/bin/win64/gamedata/gamebanfix.games.txt";
#else
    const char* gamedataPath = "addons/gamebanfix/bin/linuxsteamrt64/gamedata/gamebanfix.games.txt";
#endif
#ifdef DEBUG
    Message("Loading %s for game: %s\n", gamedataPath, gamedirname.c_str());
#endif

    CGameConfig config(gamedirname, gamedataPath);
    char conf_error[255] = "";
    if (!config.Init(g_pFullFileSystem, conf_error, sizeof(conf_error)))
    {
        if (error && maxlen) snprintf(error, maxlen, "Could not read %s: %s", gamedataPath, conf_error);
        return false;
    }

    return InitBanHook(config, error, maxlen);
}

bool GameBanFix::Unload(char* error, size_t maxlen)
{
    SetBanHookActive(false);
    return true;
}

bool GameBanFix::Pause(char* error, size_t maxlen)
{
    SetBanHookActive(false);
    return true;
}

bool GameBanFix::Unpause(char* error, size_t maxlen)
{
    SetBanHookActive(true);
    return true;
}
