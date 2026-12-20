#include "../Bz/StdAfx.h"
#include <cstring>

// Run from a writable temporary directory. Never overwrite an existing file.
int wmain()
{
    const WCHAR name[] = L"bz-read-regression.tmp";
    const BYTE data[] = { 'A', 0, 'C', 'D' };
    CAtlFile file;
    if (FAILED(file.Create(name, GENERIC_WRITE, 0, CREATE_NEW))) return 1;
    bool success = SUCCEEDED(file.Write(data, sizeof data));
    file.Close();
    {
        CSuperFileCon doc;
        BYTE first[sizeof data] = {}, second[sizeof data] = {};
        success = success && doc.Open(name)
            && doc.ReadTwin(first, second, 0, sizeof data)
            && !memcmp(first, data, sizeof data) && !memcmp(second, data, sizeof data);
        const BYTE* cached = success ? doc.CacheForce(0, sizeof data) : nullptr;
        success = cached && !memcmp(cached, data, sizeof data);
    }
    if (!DeleteFileW(name)) return 2;
    puts(success ? "PASS: ReadTwin and CacheForce" : "FAIL: ReadTwin or CacheForce");
    return success ? 0 : 3;
}
