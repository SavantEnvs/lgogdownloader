// Target: the game-details cache (<cache dir>/gamedetails.json), read by `lgogdownloader --list
// json --use-cache`. Drives the public Downloader::listGames() offline: loadGameDetailsCache ->
// Util::readJsonFile -> getGameDetailsFromJsonNode (recursive DLCs, filters) ->
// gameDetails::makeFilepaths (upstream fix 586b0b5177) -> getDetailsAsJson.
// Only jsoncpp type errors (Json::Exception) and boost date parse errors from the cache's "date"
// field are caught: lgogdownloader's main() catches neither, but both are input validation, not
// memory bugs. std::out_of_range from project code (e.g. substr) is deliberately NOT caught.
#include "fuzz_common.h"
#include "downloader.h"
#include <boost/date_time/gregorian/gregorian.hpp>
#include <boost/lexical_cast.hpp>
#include <curl/curl.h>
#include <sstream>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    curl_global_init(CURL_GLOBAL_ALL);
    fuzz_setup();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    write_file(g_tmp + "/gamedetails.json", data, size);
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::streambuf *olderr = std::cerr.rdbuf(sink.rdbuf());
    {
        Downloader downloader;
        try {
            downloader.listGames();
        } catch (const Json::Exception &) {
        } catch (const boost::gregorian::bad_year &) {
        } catch (const boost::gregorian::bad_month &) {
        } catch (const boost::gregorian::bad_day_of_month &) {
        } catch (const boost::bad_lexical_cast &) {
        }
    }
    std::cout.rdbuf(old);
    std::cerr.rdbuf(olderr);
    return 0;
}
