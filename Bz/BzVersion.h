// Version shown in the About box and the properties of the exe and the DLL.
// tools/New-Release.ps1 overrides it with the version of the release tag.
#ifndef BZ_VERSION_1
#define BZ_VERSION_1 2026
#define BZ_VERSION_2 12
#define BZ_VERSION_3 22
#define BZ_VERSION_4 0
#endif

#define BZ_VERSION_QUOTE2(text) #text
#define BZ_VERSION_QUOTE(text) BZ_VERSION_QUOTE2(text)
#define BZ_VERSION_NUMBER BZ_VERSION_1,BZ_VERSION_2,BZ_VERSION_3,BZ_VERSION_4
#define BZ_VERSION_STRING BZ_VERSION_QUOTE(BZ_VERSION_1.BZ_VERSION_2.BZ_VERSION_3.BZ_VERSION_4)
#define BZ_VERSION_ABOUT BZ_VERSION_QUOTE(Binary Editor BZ Version BZ_VERSION_1.BZ_VERSION_2.BZ_VERSION_3.BZ_VERSION_4)
