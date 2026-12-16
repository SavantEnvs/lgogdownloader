// Known-answer functional checks for lgogdownloader's offline parsers (upstream ships no test
// suite). Linked against the project objects built with the project's NORMAL flags; prints one
// "PASS <name>" / "FAIL <name>" line per check, which mayhem/test.sh counts.
#include "blacklist.h"
#include "config.h"
#include "gamedetails.h"
#include "globalconstants.h"
#include "globals.h"
#include "util.h"
#include "ziputil.h"

#include <boost/filesystem.hpp>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unistd.h>

Config Globals::globalConfig;
std::atomic<bool> Globals::bWindowProgress{false};

static int failures = 0;
static void check(const char *name, bool ok)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static bool ends_with(const std::string &s, const std::string &suf)
{
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

static void put16(std::string &s, uint16_t v) { s += char(v & 0xff); s += char(v >> 8); }
static void put32(std::string &s, uint32_t v) { put16(s, v & 0xffff); put16(s, v >> 16); }

int main()
{
    const char *t = getenv("TMPDIR");
    std::string tmpl = std::string(t && *t ? t : "/tmp") + "/lgogselftest.XXXXXX";
    std::string tmp = mkdtemp(&tmpl[0]);
    setenv("XDG_CONFIG_HOME", tmp.c_str(), 1);

    // Blacklist: Perl regex lines, comments, unknown expression types.
    {
        Blacklist bl;
        bl.initialize({"# comment", "Rp setup_.*\\.exe$", "Rp ^extras/.*\\.pdf"});
        check("blacklist_size", bl.size() == 2);
        check("blacklist_match", bl.isBlacklisted("setup_game_1.0.exe"));
        check("blacklist_match_extras", bl.isBlacklisted("extras/manual.pdf"));
        check("blacklist_nomatch", !bl.isBlacklisted("setup_game_1.0.bin"));
    }

    // ZipUtil::extractStream on a stored (uncompressed) local file entry.
    {
        std::string z;
        put32(z, ZIP_LOCAL_HEADER_SIGNATURE);
        put16(z, 20); put16(z, 0); put16(z, 0);   // version, flag, method=stored
        put16(z, 0); put16(z, 0x21);              // time, date
        put32(z, 0); put32(z, 5); put32(z, 5);    // crc, comp, uncomp
        put16(z, 5); put16(z, 0);                 // name len, extra len
        z += "a.txt";
        z += "hello";
        std::istringstream in(z);
        std::ostringstream out;
        int rc = ZipUtil::extractStream(&in, &out);
        check("zip_extract_stored_rc", rc == 0);
        check("zip_extract_stored_data", out.str() == "hello");

        std::string bad = z;
        bad[8] = 99;  // unsupported compression method
        std::istringstream in2(bad);
        std::ostringstream out2;
        check("zip_extract_bad_method", ZipUtil::extractStream(&in2, &out2) == 2);
    }

    // ZipUtil EOCD search + decode.
    {
        std::string z(64, 'x');
        put32(z, ZIP_EOCD_HEADER_SIGNATURE);
        put16(z, 0); put16(z, 0); put16(z, 3); put16(z, 3);
        put32(z, 138); put32(z, 17); put16(z, 0);
        std::stringstream s(z);
        off_t off = ZipUtil::getZipEOCDOffset(&s);
        check("zip_eocd_offset", off == 64);
        s.clear();
        zipEOCD e = ZipUtil::readZipEOCDStruct(&s, off);
        check("zip_eocd_fields", e.total_cd_records == 3 && e.cd_size == 138 && e.cd_start_offset == 17);
        struct tm tm = ZipUtil::date_time_to_tm(0x5821, 0x6000);  // 2024-01-01 12:00:00
        check("zip_dos_date", tm.tm_year == 124 && tm.tm_mon == 0 && tm.tm_mday == 1 && tm.tm_hour == 12);
    }

    // gameDetails::makeFilepaths: logo/icon extensions (upstream fix 586b0b5177).
    {
        DirectoryConfig dc;
        dc.bSubDirectories = true;
        dc.sDirectory = "/dl/";
        dc.sGameSubdir = "%gamename%";
        gameDetails gd;
        gd.gamename = "mygame";
        gd.logo = "logo_without_extension";
        gd.icon = "https://images.gog.com/icon.webp";
        gd.makeFilepaths(dc);
        check("logo_default_jpg", ends_with(gd.getLogoFilepath(), "logo_mygame.jpg"));
        check("icon_keeps_ext", ends_with(gd.getIconFilepath(), "icon_mygame.webp"));
        gd.logo = "https://images.gog.com/logo.png";
        gd.makeFilepaths(dc);
        check("logo_keeps_ext", ends_with(gd.getLogoFilepath(), "logo_mygame.png"));
    }

    // Util::getLocalFileHash fast path: <file md5=...> XML; fallback: real MD5 of the file.
    {
        boost::filesystem::create_directories(tmp + "/xml/game");
        std::string f = tmp + "/setup.exe";
        { std::ofstream o(f); o << "abc"; }
        check("local_hash_md5_file", Util::getLocalFileHash(tmp + "/xml", f, "game", true) == "900150983cd24fb0d6963f7d28e17f72");
        { std::ofstream o(tmp + "/xml/game/setup.exe.xml"); o << "<file name=\"setup.exe\" md5=\"0123456789abcdef\" chunks=\"1\"/>"; }
        check("local_hash_xml", Util::getLocalFileHash(tmp + "/xml", f, "game", true) == "0123456789abcdef");
    }

    // Option strings + game-specific config.
    {
        unsigned int all = Util::getOptionValue("all", GlobalConstants::PLATFORMS);
        unsigned int lin = Util::getOptionValue("l", GlobalConstants::PLATFORMS);
        check("option_value", lin != 0 && (all & lin) == lin && all != lin);
        check("tokenize", Util::tokenize("a,b,c", ",").size() == 3);
        { std::ofstream o(tmp + "/game.conf"); o << "{\"language\": \"en\", \"platform\": \"l\"}"; }
        gameSpecificConfig conf;
        conf.dlConf.iInstallerPlatform = all;
        int rc = Util::getGameSpecificConfig("game", &conf, tmp);
        check("gamespecific_platform", rc > 0 && conf.dlConf.iInstallerPlatform == lin);
    }

    // Util::transformGamename with a transformations.json document.
    {
        std::istringstream js("{\"^the_witcher_(.*)$\": {\"regex\": \"^the_witcher_(.*)$\", \"replacement\": \"witcher_\\\\1\"}}");
        Json::Value root;
        js >> root;
        Globals::globalConfig.transformationsJSON = root;
        std::string out = Util::transformGamename("the_witcher_3");
        check("transform_gamename", out == "witcher_3");
        check("transform_gamename_unmatched", Util::transformGamename("cyberpunk") == "cyberpunk");
        Globals::globalConfig.transformationsJSON = Json::Value();
    }

    boost::filesystem::remove_all(tmp);
    printf("SELFTEST_DONE failures=%d\n", failures);
    return failures ? 1 : 0;
}
