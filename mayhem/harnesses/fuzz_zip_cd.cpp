// Target: MojoSetup installer / zip tail parsing, in the order Downloader::mojoSetupGetFileVector
// uses the public ZipUtil API on bytes downloaded from GOG: script/installer size scan, EOCD and
// zip64 EOCD search and decode, then the central-directory entry loop (extra fields, timestamps).
// The entry loop also stops when the stream fails: the app trusts the EOCD count, and a huge count
// over an exhausted stream would only spin.
#include "fuzz_common.h"
#include "ziputil.h"
#include <sstream>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz_setup();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    std::string bytes(reinterpret_cast<const char *>(data), size);

    std::stringstream head(bytes);
    ZipUtil::getMojoSetupScriptSize(&head);
    head.clear();
    head.seekg(0, head.beg);
    ZipUtil::getMojoSetupInstallerSize(&head);

    std::stringstream tail(bytes);
    off_t eocd_off = ZipUtil::getZipEOCDOffset(&tail);
    tail.clear();
    off_t eocd64_off = ZipUtil::getZip64EOCDOffset(&tail);
    tail.clear();
    if (eocd_off < 0)
        return 0;
    zipEOCD eocd = ZipUtil::readZipEOCDStruct(&tail, eocd_off);
    tail.clear();
    uint64_t cd_offset = eocd.cd_start_offset;
    uint64_t cd_total = eocd.total_cd_records;
    if (eocd64_off >= 0) {
        zip64EOCD eocd64 = ZipUtil::readZip64EOCDStruct(&tail, eocd64_off);
        tail.clear();
        if (cd_offset == UINT32_MAX)
            cd_offset = eocd64.cd_offset;
        if (cd_total == UINT16_MAX)
            cd_total = eocd64.cd_total;
    }
    if (cd_offset >= bytes.size())
        return 0;
    tail.seekg(cd_offset, tail.beg);
    if (ZipUtil::readUInt32(&tail) != ZIP_CD_HEADER_SIGNATURE)
        return 0;
    tail.seekg(cd_offset, tail.beg);
    for (uint64_t i = 0; i < cd_total && tail.good(); ++i) {
        zipCDEntry cd = ZipUtil::readZipCDEntry(&tail);
        ZipUtil::getBoostFilePermission(cd.external_file_attr >> 16);
        ZipUtil::isSymlink(cd.external_file_attr >> 16);
        struct tm t = ZipUtil::date_time_to_tm(cd.mod_date, cd.mod_time);
        ZipUtil::isValidDate(t);
    }
    return 0;
}
