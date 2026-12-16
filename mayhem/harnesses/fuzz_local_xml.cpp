// Target: the local chunk-hash XML (<xml dir>/<game>/<file>.xml) that lgogdownloader writes for
// every download and reads back on `--status` and fast checks.
//   1. `lgogdownloader --status --use-cache` is the public Downloader::checkStatus(): it loads a
//      fixed game-details cache (one game, one extra file that exists on disk), then reads the
//      input as that file's XML: `total_size` (std::stoull), then the `md5` attribute through
//      Util::getFileHashFromLocalXML, compared against the file's real MD5. It runs once in the
//      normal mode and once with --size-only (bSizeOnly), which is reset afterwards.
//   2. Util::getLocalFileHash(..., useFastCheck=true), the fast-check helper used by downloads.
// Extras need no remote hash, so nothing goes to the network. Nothing is caught: main() does not
// wrap checkStatus(), so an exception thrown here ends `lgogdownloader --status` too.
// State kept across inputs: the cache file and the extra's content, both rewritten per input.
#include "fuzz_common.h"
#include "downloader.h"
#include <boost/filesystem.hpp>
#include <curl/curl.h>
#include <sstream>

static std::string g_file, g_xml;

static const char kCache[] =
    "{\"gamedetails-cache-version\": 7, \"games\": [{\"gamename\": \"game\", \"title\": \"Game\","
    " \"icon\": \"\", \"product_id\": \"1\", \"serials\": \"\", \"changelog\": \"\","
    " \"installers\": [], \"patches\": [], \"languagepacks\": [], \"dlcs\": [],"
    " \"extras\": [{\"updated\": 0, \"id\": \"1\", \"name\": \"manual.pdf\","
    " \"path\": \"/downloads/game/manual.pdf\", \"size\": \"1 MB\", \"platform\": 1,"
    " \"language\": 1, \"silent\": 0, \"gamename\": \"game\", \"title\": \"Manual\","
    " \"type\": 2, \"version\": \"1.0\"}]}]}";
static const uint8_t kContent[] = "lgog";

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    curl_global_init(CURL_GLOBAL_ALL);
    fuzz_setup();
    boost::filesystem::create_directories(g_tmp + "/xml/game");
    boost::filesystem::create_directories(g_tmp + "/dl/game/extras");
    // gameDetails::makeFilepath: <sDirectory>/<%gamename%>/<sExtrasSubdir>/<basename of path>; type 2
    // is GFTYPE_BASE_EXTRA (no remote hash, so checkStatus never goes to the network).
    g_file = g_tmp + "/dl/game/extras/manual.pdf";
    g_xml = g_tmp + "/xml/game/manual.pdf.xml";
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    write_file(g_tmp + "/gamedetails.json", reinterpret_cast<const uint8_t *>(kCache), sizeof(kCache) - 1);
    write_file(g_file, kContent, sizeof(kContent) - 1);
    write_file(g_xml, data, size);

    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::streambuf *olderr = std::cerr.rdbuf(sink.rdbuf());
    {
        Downloader downloader;
        Globals::globalConfig.bSizeOnly = false;
        downloader.checkStatus();
        Globals::globalConfig.bSizeOnly = true;
        downloader.checkStatus();
        Globals::globalConfig.bSizeOnly = false;
    }
    std::string h = Util::getLocalFileHash(g_tmp + "/xml", g_file, "game", true);
    (void)h;
    std::cout.rdbuf(old);
    std::cerr.rdbuf(olderr);
    return 0;
}
