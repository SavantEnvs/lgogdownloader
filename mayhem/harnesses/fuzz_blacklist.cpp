// Target: blacklist.txt / ignorelist.txt parsing (Blacklist::initialize: per-line flags, Perl/
// wildcard boost::regex compile) and Blacklist::isBlacklisted matching.
// Input: first line = the path to test, remaining lines = the list file.
// Blacklist::initialize is only called inside main()'s try block (main.cpp), whose
// catch (std::exception&) prints "Error: ..." and exits 1, so every std::exception from
// initialize (boost::regex_error for a bad regex, std::out_of_range from substr on a flags-only
// line such as "R") is a handled config error and is caught here the same way.
// isBlacklisted runs on a successfully parsed list; there only boost::regex_error and
// std::runtime_error (boost::regex complexity / recursion limits) are caught.
#include "fuzz_common.h"
#include "blacklist.h"
#include <sstream>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz_setup();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    std::istringstream in(std::string(reinterpret_cast<const char *>(data), size));
    std::string path, line;
    std::getline(in, path);
    std::vector<std::string> lines;
    while (std::getline(in, line))
        lines.push_back(line);
    Blacklist bl;
    try {
        bl.initialize(lines);
    } catch (const std::exception &) {
        return 0;  // main() reports this as "Error: ..." and exits 1
    }
    try {
        bl.isBlacklisted(path);
    } catch (const boost::regex_error &) {
    } catch (const std::runtime_error &) {
    }
    return 0;
}
