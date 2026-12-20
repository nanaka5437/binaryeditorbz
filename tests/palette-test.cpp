#include "../Bz/CustomPallet.cpp"

int main()
{
    DWORD entries[256] = {};
    pPalletTxt256 = entries;
    CAtlArray<palletcmd_t> commands;
    palletcmd_t bg = {};
    bg.type = palletcmd_t::PCMD_BG;
    bg.c.type = color_t::RGBA;
    bg.c.rgba = SetRGB(255,255,255);
    commands.Add(bg);
    ProcPalletCmdArr(&commands);
    printf("white=%08lx\n", g_bgBmpView);
    if (g_bgBmpView != RGB(255,255,255)) return 2;
    RGBQUAD colors[3] = {{0,0,0,255},{0,0,0,255},{0,0,0,255}};
    color_t red = {};
    red.type = color_t::RGBA;
    red.rgba = SetRGBA(255,0,0,128);
    ColorInterpolation(colors, 0, 1, red, red);
    ColorInterpolation(colors, 1, 2, red, red, true);
    printf("red=%d,%d,%d\n", colors[0].rgbRed, colors[1].rgbRed, colors[2].rgbRed);
    for (auto c : colors)
        if (c.rgbRed != 128 || c.rgbReserved != 255) return 1;
    return 0;
}
CBZOptions options;
