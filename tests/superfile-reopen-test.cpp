#include "../Bz/StdAfx.h"

// Re-open the same disk file without losing the first document on failure.
int wmain()
{
    const WCHAR name[] = L"bz-reopen-regression.tmp";
    CAtlFile file;
    if (FAILED(file.Create(name, GENERIC_WRITE, 0, CREATE_NEW))) return 1;
    bool success = SUCCEEDED(file.Write("A", 1));
    file.Close();
    {
        CSuperFileCon next;
        BYTE change = 'B', actual = 0;
        {
            CSuperFileCon current;
            success = success && current.Open(name) && !current.IsReadOnly()
                && current.Write(&change, 0, 1)
                && !next.Open(L"invalid?name", &current)
                && current.Read(&actual, 0, 1) && actual == change
                && next.Open(L".\\bz-reopen-regression.tmp", &current);
        }
        success = success && !next.IsReadOnly() && next.Read(&actual, 0, 1) && actual == 'A';
    }
    if (!DeleteFileW(name)) return 2;
    puts(success ? "PASS: reopen and failed-open preservation" : "FAIL: reopen");
    return success ? 0 : 3;
}
