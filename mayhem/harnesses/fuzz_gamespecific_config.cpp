// Target: JSON config files: the per-game config (gamespecific/<game>.conf) read by
// Util::getGameSpecificConfig (option strings, priorities, directory overrides), and the same
// document loaded as transformations.json for Util::transformGamename (regex match/replace).
// The global transformations document is reset after every input.
#include "fuzz_common.h"
#include <boost/regex.hpp>
#include <memory>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz_setup();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    write_file(g_tmp + "/game.conf", data, size);
    gameSpecificConfig conf;
    conf.dlConf = Globals::globalConfig.dlConf;
    conf.dirConf = Globals::globalConfig.dirConf;
    try {
        Util::getGameSpecificConfig("game", &conf, g_tmp);
    } catch (const Json::Exception &) {
    }

    Json::CharReaderBuilder b;
    std::unique_ptr<Json::CharReader> r(b.newCharReader());
    Json::Value root;
    std::string errs;
    const char *begin = reinterpret_cast<const char *>(data);
    if (!r->parse(begin, begin + size, &root, &errs))
        return 0;
    Globals::globalConfig.transformationsJSON = root;
    try {
        Util::transformGamename("the_witcher_3_wild_hunt_game_of_the_year_edition");
    } catch (const Json::Exception &) {
    } catch (const boost::regex_error &) {
    } catch (const std::runtime_error &) {
    }
    Globals::globalConfig.transformationsJSON = Json::Value();
    return 0;
}
