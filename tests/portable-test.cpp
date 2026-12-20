// Build after preparing WTL. Uses the same generated scanner and parser as BZOption.cpp.
#include "../Bz/portableCfg.cpp"

CBZOptions options;

static bool Check(const char* input, const wchar_t* expected)
{
    uchar buffer[512] = {};
    size_t n = strlen(input);
    memcpy(buffer, input, n);
    Scanner s = {};
    s.cur = buffer;
    s.lim = buffer + sizeof(buffer);
    s.eof = buffer + n;
    g_cfgVer = 0;
    options.sDumpHeader.Empty();
    void* parser = ParseAlloc(malloc);
    while (unsigned type = scan(&s))
        Parse(parser, type, s.val);
    Parse(parser, 0, s.val);
    ParseFree(parser, free);
    if (options.sDumpHeader == expected) return true;
    fprintf(stderr, "Incorrect DumpHeader in %s", input);
    return false;
}

int main()
{
    bool ok = Check("PortableVersion = 1\nDumpHeader = \"C:\\new\\report 100%\"\n", L"C:\\new\\report 100%");
    ok &= Check("DumpHeader = \"\\\\nas\\new\"\n", L"\\\\nas\\new");
    ok &= Check("PortableVersion = 2\nDumpHeader = \"C:\\\\new\\r\\n\\\"100%\\\"\"\n", L"C:\\new\r\n\"100%\"");
    if (!ok) return 1;
    puts("PASS: portable settings v0/v1 literal backslashes and v2 escapes");
}
