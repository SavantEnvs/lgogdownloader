// Target: galaxyAPI's public JSON converters for GOG Galaxy API responses (product info, depot
// manifests, CDN secure links): productInfoJsonToGameDetails (installers/extras/patches/DLC ->
// gameFile, platform/language filters), then gameDetails::makeFilepaths (upstream fix 586b0b5177:
// the "logo" image extension) and getDetailsAsJson; getFilteredDepotItemsVectorFromJson and
// cdnUrlTemplatesFromJson on the same document. Only Json::Exception (jsoncpp type errors) is caught.
// Inputs that are not JSON are rejected (-1): the app parses every response with jsoncpp first.
#include "fuzz_common.h"
#include "galaxyapi.h"
#include "gamedetails.h"
#include <curl/curl.h>
#include <memory>

static galaxyAPI *g_api;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    curl_global_init(CURL_GLOBAL_ALL);
    fuzz_setup();
    g_api = new galaxyAPI(Globals::globalConfig.curlConf);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    Json::CharReaderBuilder b;
    std::unique_ptr<Json::CharReader> r(b.newCharReader());
    Json::Value root;
    std::string errs;
    const char *begin = reinterpret_cast<const char *>(data);
    if (!r->parse(begin, begin + size, &root, &errs))
        return -1;
    try {
        gameDetails gd = g_api->productInfoJsonToGameDetails(root, Globals::globalConfig.dlConf);
        gd.makeFilepaths(Globals::globalConfig.dirConf);
        Json::Value out = gd.getDetailsAsJson();
        (void)out;
    } catch (const Json::Exception &) {
    }
    try {
        g_api->getFilteredDepotItemsVectorFromJson(root, "en", "64");
    } catch (const Json::Exception &) {
    }
    try {
        std::vector<std::string> prio = {"edgecast", "akamai_edgecast_proxy", "fastly"};
        g_api->cdnUrlTemplatesFromJson(root, prio);
    } catch (const Json::Exception &) {
    }
    return 0;
}
