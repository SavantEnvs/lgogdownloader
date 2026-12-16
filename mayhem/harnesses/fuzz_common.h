// Shared setup for the lgogdownloader harnesses. main.cpp (not linked) defines these two globals;
// the rest live in src/. fuzz_setup() mirrors main.cpp's defaults: all platforms/languages/types
// enabled, game regex ".*", and every directory lgogdownloader reads or writes pointed at a private
// scratch dir under $TMPDIR so no input touches the user's real config or cache. Nothing in it
// changes between inputs except the one input file each harness rewrites.
#pragma once
#include "config.h"
#include "globals.h"
#include "globalconstants.h"
#include "util.h"
#include <cstdlib>
#include <string>
#include <unistd.h>

Config Globals::globalConfig;
std::atomic<bool> Globals::bWindowProgress{false};

static std::string g_tmp;

static void write_file(const std::string &path, const uint8_t *data, size_t size)
{
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) abort();
    if (size) fwrite(data, 1, size, f);
    fclose(f);
}

static void fuzz_setup()
{
    const char *t = getenv("TMPDIR");
    std::string tmpl = std::string(t && *t ? t : "/tmp") + "/lgogfuzz.XXXXXX";
    char *d = mkdtemp(&tmpl[0]);
    if (!d) abort();
    g_tmp = d;
    setenv("HOME", d, 1);
    setenv("XDG_CONFIG_HOME", d, 1);
    setenv("XDG_CACHE_HOME", d, 1);
    // galaxyAPI::productInfoJsonToGameDetails fetches each file's downlink over HTTPS. Point libcurl
    // at a closed local proxy port so those requests fail at once and deterministically, offline.
    for (const char *v : {"ALL_PROXY", "all_proxy", "HTTPS_PROXY", "https_proxy", "http_proxy"})
        setenv(v, "http://127.0.0.1:9", 1);
    unsetenv("NO_PROXY");
    unsetenv("no_proxy");

    Config &c = Globals::globalConfig;
    c.bLogin = false;
    c.bRespectUmask = true;
    c.bUseCache = true;
    c.bUpdateCache = false;
    c.iCacheValid = 1 << 30;
    c.iRetries = 0;
    c.sGameRegex = ".*";
    c.sCacheDirectory = g_tmp;
    c.sXMLDirectory = g_tmp + "/xml";
    c.sConfigDirectory = g_tmp;
    c.curlConf.sCookiePath = g_tmp + "/cookies.txt";
    c.curlConf.iTimeout = 1;
    c.curlConf.bVerifyPeer = false;
    c.iListFormat = GlobalConstants::LIST_FORMAT_DETAILS_JSON;
    Globals::galaxyConf.setFilepath(g_tmp + "/galaxy_tokens.json");

    c.dlConf.iInstallerPlatform = Util::getOptionValue("all", GlobalConstants::PLATFORMS);
    c.dlConf.iInstallerLanguage = Util::getOptionValue("all", GlobalConstants::LANGUAGES);
    c.dlConf.iInclude = Util::getOptionValue("all", GlobalConstants::INCLUDE_OPTIONS);
    c.dlConf.iGalaxyPlatform = Util::getOptionValue("all", GlobalConstants::PLATFORMS);
    c.dlConf.iGalaxyLanguage = Util::getOptionValue("all", GlobalConstants::LANGUAGES);
    c.dlConf.iGalaxyArch = Util::getOptionValue("all", GlobalConstants::GALAXY_ARCHS, false);

    c.dirConf.bSubDirectories = true;
    c.dirConf.sDirectory = g_tmp + "/dl/";
    c.dirConf.sWinePrefix = "./";
    c.dirConf.sGameSubdir = "%gamename%";
    c.dirConf.sInstallersSubdir = "";
    c.dirConf.sExtrasSubdir = "extras";
    c.dirConf.sPatchesSubdir = "patches";
    c.dirConf.sLanguagePackSubdir = "languagepacks";
    c.dirConf.sDLCSubdir = "dlc/%dlcname%";
    c.dirConf.sGalaxyInstallSubdir = "%install_dir%";
}
