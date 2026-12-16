// Target: ZipUtil::extractStream — the zip local-file-header parse + raw-deflate inflate used on
// MojoSetup installer entries (galaxyInstallGame_MojoSetupHack, symlink targets).
// boost::iostreams zlib_error (a corrupt deflate stream) is caught: a failed extraction, not a
// memory bug.
#include "fuzz_common.h"
#include "ziputil.h"
#include <boost/iostreams/filter/zlib.hpp>
#include <sstream>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz_setup();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    std::istringstream in(std::string(reinterpret_cast<const char *>(data), size));
    std::ostringstream out;
    try {
        ZipUtil::extractStream(&in, &out);
    } catch (const boost::iostreams::zlib_error &) {
    }
    return 0;
}
