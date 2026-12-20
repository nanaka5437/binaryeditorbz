#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <strsafe.h>

#include "Darkmodelib.h"
#include "BZDarkMode.h"

namespace
{
  int g_themeMode = BZTHEME_SYSTEM;

  int NormalizeThemeMode(int themeMode)
  {
    if (themeMode < BZTHEME_SYSTEM || themeMode > BZTHEME_DARK)
    {
      return BZTHEME_SYSTEM;
    }
    return themeMode;
  }

  bool g_highContrast = false;

  bool IsHighContrast()
  {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (!::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0))
      return g_highContrast;
    return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
  }

  void ApplyThemeConfig(int themeMode, bool highContrast)
  {
    g_themeMode = NormalizeThemeMode(themeMode);
    g_highContrast = highContrast;
    // Preserve the selected mode so we can restore it when high contrast ends.
    switch (highContrast ? BZTHEME_LIGHT : g_themeMode)
    {
      case BZTHEME_LIGHT:
        dmlib::setDarkModeConfigEx(static_cast<UINT>(dmlib::DarkModeType::classic));
        break;
      case BZTHEME_DARK:
        dmlib::setDarkModeConfigEx(static_cast<UINT>(dmlib::DarkModeType::dark));
        break;
      case BZTHEME_SYSTEM:
      default:
        dmlib::setDarkModeConfig();
        break;
    }
    dmlib::setDefaultColors(true);
    dmlib::calculateTreeViewStyle();
  }
}

namespace BZDarkMode
{
  void Init(int themeMode)
  {
    dmlib::initDarkMode();
    ApplyThemeConfig(themeMode, IsHighContrast());
  }

  void SetThemeMode(int themeMode)
  {
    ApplyThemeConfig(themeMode, IsHighContrast());
  }

  int GetThemeMode()
  {
    return g_themeMode;
  }

  bool IsDarkMode()
  {
    return dmlib::isEnabled() && dmlib::isExperimentalActive();
  }

  bool IsEnabled()
  {
    return dmlib::isEnabled();
  }

  bool HandleSettingChange(LPARAM lParam)
  {
    const bool highContrast = IsHighContrast();
    const bool handled = g_themeMode == BZTHEME_SYSTEM && dmlib::handleSettingChange(lParam);
    if (!handled && highContrast == g_highContrast)
      return false;
    ApplyThemeConfig(g_themeMode, highContrast);
    return true;
  }

  void ApplyToMainFrame(HWND hWnd, HWND hToolbar, HWND hStatusBar)
  {
    if (!hWnd || !::IsWindow(hWnd))
    {
      return;
    }
    dmlib::setColorizeTitleBarConfig(true);
    dmlib::setDarkWndNotifySafeEx(hWnd, false, true);
    dmlib::setWindowEraseBgSubclass(hWnd);
    dmlib::setWindowMenuBarSubclass(hWnd);
    if (hToolbar && ::IsWindow(hToolbar))
    {
      dmlib::setWindowCtlColorSubclass(hToolbar);
    }
    if (hStatusBar && ::IsWindow(hStatusBar))
    {
      dmlib::setStatusBarCtrlSubclass(hStatusBar);
    }
    ::DrawMenuBar(hWnd);
  }

  void RefreshMainFrame(HWND hWnd, HWND hStatusBar)
  {
    if (!hWnd || !::IsWindow(hWnd))
    {
      return;
    }
    dmlib::setDarkTitleBarEx(hWnd, true);
    dmlib::setChildCtrlsTheme(hWnd);
    if (hStatusBar && ::IsWindow(hStatusBar))
    {
      ::InvalidateRect(hStatusBar, nullptr, TRUE);
    }
    ::DrawMenuBar(hWnd);
    dmlib::redrawWindowFrame(hWnd);
    ::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_FRAME);
  }

  void ApplyToDialog(HWND hDlg)
  {
    if (!hDlg || !::IsWindow(hDlg))
    {
      return;
    }
    dmlib::setDarkWndNotifySafeEx(hDlg, false, true);
  }

  void ApplyToDialogNoCtlColor(HWND hDlg)
  {
    if (!hDlg || !::IsWindow(hDlg))
    {
      return;
    }
    dmlib::setDarkTitleBarEx(hDlg, true);
    dmlib::setChildCtrlsSubclassAndTheme(hDlg);
    dmlib::setWindowNotifyCustomDrawSubclass(hDlg);
  }

  LRESULT OnCtlColorDlg(HDC hdc)
  {
    return dmlib::onCtlColorDlg(hdc);
  }

  LRESULT OnCtlColorStatic(HDC hdc, HWND hCtrl)
  {
    const bool enabled = (hCtrl == nullptr) || (::IsWindowEnabled(hCtrl) != FALSE);
    return dmlib::onCtlColorDlgStaticText(hdc, enabled);
  }

  LRESULT OnCtlColorListbox(WPARAM wParam, LPARAM lParam)
  {
    return dmlib::onCtlColorListbox(wParam, lParam);
  }

  LRESULT OnCtlColorCtrl(HDC hdc)
  {
    return dmlib::onCtlColorCtrl(hdc);
  }

  void ApplyToChildDialog(HWND hWnd)
  {
    if (!hWnd || !::IsWindow(hWnd))
    {
      return;
    }
    dmlib::setDarkWndNotifySafeEx(hWnd, false, false);
    dmlib::setWindowEraseBgSubclass(hWnd);
  }

  void ApplyToScrollWindow(HWND hWnd)
  {
    if (!hWnd || !::IsWindow(hWnd))
    {
      return;
    }
    dmlib::setDarkScrollBar(hWnd);
  }

  void ApplyToTreeListView(HWND hTree, HWND hHeader)
  {
    if (hHeader && ::IsWindow(hHeader))
    {
      dmlib::setHeaderCtrlSubclass(hHeader);
    }
    RefreshTreeListView(hTree, hHeader);
  }

  void RefreshTreeListView(HWND hTree, HWND hHeader)
  {
    if (hTree && ::IsWindow(hTree))
    {
      dmlib::setTreeViewWindowThemeEx(hTree, true);
      dmlib::setDarkScrollBar(hTree);
      if (IsDarkMode())
      {
        TreeView_SetBkColor(hTree, dmlib::getViewBackgroundColor());
        TreeView_SetTextColor(hTree, dmlib::getViewTextColor());
      }
      else
      {
        TreeView_SetBkColor(hTree, CLR_NONE);
        TreeView_SetTextColor(hTree, CLR_NONE);
      }
      ::InvalidateRect(hTree, nullptr, TRUE);
    }
    if (hHeader && ::IsWindow(hHeader))
    {
      dmlib::setDarkExplorerTheme(hHeader);
      ::InvalidateRect(hHeader, nullptr, TRUE);
    }
  }

  void ApplyToTooltip(HWND hTooltip)
  {
    if (!hTooltip || !::IsWindow(hTooltip))
    {
      return;
    }
    dmlib::setDarkTooltips(hTooltip, static_cast<UINT>(dmlib::ToolTipsType::tooltip));
  }

  static COLORREF MapToolbarColorDark(COLORREF c)
  {
    switch (c)
    {
      case RGB(0, 0, 0):       return RGB(0xDC, 0xDC, 0xDC); // Black -> Light Gray
      case RGB(0, 0, 128):     return RGB(0x6C, 0xB4, 0xFF); // Navy -> Bright Sky Blue
      case RGB(128, 0, 0):     return RGB(0xFF, 0x6B, 0x6B); // Maroon -> Coral Red
      case RGB(128, 128, 0):   return RGB(0xC8, 0xB8, 0x48); // Olive -> Warm Gold
      case RGB(128, 128, 128): return RGB(0xA8, 0xA8, 0xA8); // Mid Gray -> Lighter Gray
      case RGB(255, 255, 255): return RGB(0xE0, 0xE0, 0xE0); // White -> Soft White
      case RGB(255, 255, 0):   return RGB(0xFF, 0xE0, 0x40); // Yellow
      case RGB(255, 0, 0):     return RGB(0xFF, 0x55, 0x55); // Red
      case RGB(0, 255, 255):   return RGB(0x4C, 0xE0, 0xE0); // Cyan
      default:                 return c;
    }
  }

  static HIMAGELIST BuildToolbarImageListFromBitmap(HBITMAP hSrcBmp, int cx, int cy, bool bDark, bool bDisabled)
  {
    BITMAP bm{};
    if (::GetObjectW(hSrcBmp, sizeof(bm), &bm) == 0 || bm.bmWidth <= 0 || bm.bmHeight <= 0)
    {
      return nullptr;
    }

    const int w = bm.bmWidth;
    const int h = bm.bmHeight;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    DWORD* pBits = nullptr;
    HDC hScreenDC = ::GetDC(nullptr);
    HBITMAP hDib = ::CreateDIBSection(hScreenDC, &bmi, DIB_RGB_COLORS, reinterpret_cast<void**>(&pBits), nullptr, 0);
    if (!hDib || !pBits)
    {
      ::ReleaseDC(nullptr, hScreenDC);
      return nullptr;
    }

    HDC hSrcDC = ::CreateCompatibleDC(hScreenDC);
    HDC hDstDC = ::CreateCompatibleDC(hScreenDC);
    HGDIOBJ hOldSrc = ::SelectObject(hSrcDC, hSrcBmp);
    HGDIOBJ hOldDst = ::SelectObject(hDstDC, hDib);
    ::BitBlt(hDstDC, 0, 0, w, h, hSrcDC, 0, 0, SRCCOPY);
    ::SelectObject(hSrcDC, hOldSrc);
    ::SelectObject(hDstDC, hOldDst);
    ::DeleteDC(hSrcDC);
    ::DeleteDC(hDstDC);
    ::ReleaseDC(nullptr, hScreenDC);

    const DWORD maskBgr = pBits[0] & 0x00FFFFFF;
    const COLORREF clrMask = RGB((maskBgr >> 16) & 0xFF, (maskBgr >> 8) & 0xFF, maskBgr & 0xFF);

    if (bDark)
    {
      const int total = w * h;
      for (int i = 0; i < total; ++i)
      {
        const DWORD bgr = pBits[i] & 0x00FFFFFF;
        if (bgr == maskBgr)
        {
          continue;
        }
        const COLORREF orig = RGB((bgr >> 16) & 0xFF, (bgr >> 8) & 0xFF, bgr & 0xFF);
        COLORREF mapped = MapToolbarColorDark(orig);
        if (bDisabled)
        {
          const int lum = (GetRValue(mapped) * 30 + GetGValue(mapped) * 59 + GetBValue(mapped) * 11) / 100;
          const int dim = 0x38 + (lum * 0x40) / 255;
          mapped = RGB(dim, dim, dim);
        }
        pBits[i] = (static_cast<DWORD>(GetRValue(mapped)) << 16)
                 | (static_cast<DWORD>(GetGValue(mapped)) << 8)
                 | static_cast<DWORD>(GetBValue(mapped));
      }
    }

    const int nCount = (cx > 0) ? (w / cx) : 1;
    HIMAGELIST hImgList = ::ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, nCount, 0);
    if (hImgList)
    {
      ::ImageList_AddMasked(hImgList, hDib, clrMask);
    }
    ::DeleteObject(hDib);
    return hImgList;
  }

  void UpdateToolbarIcons(HWND hToolbar, HINSTANCE hResInst, UINT nBitmapId, int cx, int cy, HIMAGELIST* phNormalList, HIMAGELIST* phDisabledList)
  {
    if (!hToolbar || !::IsWindow(hToolbar))
    {
      return;
    }

    HBITMAP hSrcBmp = static_cast<HBITMAP>(::LoadImageW(
      hResInst ? hResInst : ::GetModuleHandleW(nullptr),
      MAKEINTRESOURCEW(nBitmapId),
      IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
    if (!hSrcBmp)
    {
      return;
    }

    const bool bDark = IsDarkMode();
    HIMAGELIST hNewNormal = BuildToolbarImageListFromBitmap(hSrcBmp, cx, cy, bDark, false);
    HIMAGELIST hNewDisabled = bDark ? BuildToolbarImageListFromBitmap(hSrcBmp, cx, cy, true, true) : nullptr;
    ::DeleteObject(hSrcBmp);

    if (hNewNormal)
    {
      ::SendMessageW(hToolbar, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(hNewNormal));
      if (phNormalList)
      {
        if (*phNormalList)
        {
          ::ImageList_Destroy(*phNormalList);
        }
        *phNormalList = hNewNormal;
      }
    }

    ::SendMessageW(hToolbar, TB_SETDISABLEDIMAGELIST, 0, reinterpret_cast<LPARAM>(hNewDisabled));
    if (phDisabledList)
    {
      if (*phDisabledList)
      {
        ::ImageList_Destroy(*phDisabledList);
      }
      *phDisabledList = hNewDisabled;
    }

    ::InvalidateRect(hToolbar, nullptr, TRUE);
  }

  void RefreshWindowTheme(HWND hWnd)
  {
    if (!hWnd || !::IsWindow(hWnd))
    {
      return;
    }
    dmlib::setChildCtrlsTheme(hWnd);
  }

  COLORREF GetSysColor(int nSysColor)
  {
    if (!IsDarkMode())
    {
      return ::GetSysColor(nSysColor);
    }
    switch (nSysColor)
    {
      case COLOR_WINDOW:
        return dmlib::getViewBackgroundColor();
      case COLOR_WINDOWTEXT:
        return dmlib::getViewTextColor();
      case COLOR_3DLIGHT:
      case COLOR_3DFACE:
        return dmlib::getCtrlBackgroundColor();
      case COLOR_BTNTEXT:
        return dmlib::getTextColor();
      case COLOR_HIGHLIGHT:
        return dmlib::getHighlightColor();
      case COLOR_HIGHLIGHTTEXT:
        return RGB(255, 255, 255);
      case COLOR_GRAYTEXT:
        return dmlib::getDisabledTextColor();
      case COLOR_3DSHADOW:
      case COLOR_WINDOWFRAME:
        return dmlib::getEdgeColor();
      default:
        return ::GetSysColor(nSysColor);
    }
  }

  COLORREF GetBackgroundColor()
  {
    return IsDarkMode() ? dmlib::getBackgroundColor() : ::GetSysColor(COLOR_WINDOW);
  }

  COLORREF GetDlgBackgroundColor()
  {
    return IsDarkMode() ? dmlib::getDlgBackgroundColor() : ::GetSysColor(COLOR_BTNFACE);
  }

  COLORREF GetCtrlBackgroundColor()
  {
    return IsDarkMode() ? dmlib::getCtrlBackgroundColor() : ::GetSysColor(COLOR_BTNFACE);
  }

  COLORREF GetTextColor()
  {
    return IsDarkMode() ? dmlib::getTextColor() : ::GetSysColor(COLOR_WINDOWTEXT);
  }

  COLORREF GetDarkerTextColor()
  {
    return IsDarkMode() ? dmlib::getDarkerTextColor() : ::GetSysColor(COLOR_GRAYTEXT);
  }

  COLORREF GetEdgeColor()
  {
    return IsDarkMode() ? dmlib::getEdgeColor() : ::GetSysColor(COLOR_3DSHADOW);
  }

  COLORREF GetHighlightColor()
  {
    return IsDarkMode() ? dmlib::getHighlightColor() : ::GetSysColor(COLOR_HIGHLIGHT);
  }

  COLORREF GetViewBackgroundColor()
  {
    return IsDarkMode() ? dmlib::getViewBackgroundColor() : ::GetSysColor(COLOR_WINDOW);
  }

  COLORREF GetViewTextColor()
  {
    return IsDarkMode() ? dmlib::getViewTextColor() : ::GetSysColor(COLOR_WINDOWTEXT);
  }

  BOOL ChooseColorDark(LPCHOOSECOLORW cc)
  {
    return dmlib::darkChooseColorW(cc);
  }

  BOOL ChooseFontDark(LPCHOOSEFONTW cf, HINSTANCE hResInst, int tmplId)
  {
    if (dmlib::isEnabled() && tmplId > 0)
    {
      cf->Flags |= CF_ENABLETEMPLATE;
      cf->hInstance = hResInst ? hResInst : ::GetModuleHandleW(nullptr);
      cf->lpTemplateName = MAKEINTRESOURCEW(tmplId);
    }
    return dmlib::darkChooseFontW(cf, tmplId);
  }

  BOOL OpenFileDialog(HWND hOwner, LPCWSTR lpFilterName, LPCWSTR lpFilterSpec, LPWSTR lpOutPath, DWORD cchOutPath)
  {
    if (!lpOutPath || cchOutPath == 0)
    {
      return FALSE;
    }
    lpOutPath[0] = L'\0';
    if (!hOwner)
    {
      hOwner = ::GetActiveWindow();
    }

    IFileOpenDialog* pDlg = nullptr;
    HRESULT hr = ::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDlg));
    if (SUCCEEDED(hr) && pDlg)
    {
      DWORD dwOptions = 0;
      if (SUCCEEDED(pDlg->GetOptions(&dwOptions)))
      {
        pDlg->SetOptions(dwOptions | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_NOVALIDATE);
      }
      if (lpFilterName && lpFilterSpec)
      {
        COMDLG_FILTERSPEC spec{ lpFilterName, lpFilterSpec };
        pDlg->SetFileTypes(1, &spec);
        pDlg->SetFileTypeIndex(1);
      }
      hr = pDlg->Show(hOwner);
      BOOL bOk = FALSE;
      if (SUCCEEDED(hr))
      {
        IShellItem* pItem = nullptr;
        if (SUCCEEDED(pDlg->GetResult(&pItem)) && pItem)
        {
          PWSTR pszPath = nullptr;
          if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath)
          {
            bOk = SUCCEEDED(::StringCchCopyExW(lpOutPath, cchOutPath, pszPath,
                                                nullptr, nullptr, STRSAFE_NULL_ON_FAILURE));
            ::CoTaskMemFree(pszPath);
          }
          pItem->Release();
        }
      }
      pDlg->Release();
      return bOk;
    }
    return FALSE;
  }

  BOOL SaveFileDialog(HWND hOwner, LPCWSTR lpDefExt, LPCWSTR lpInitialFileName, LPCWSTR lpFilterName, LPCWSTR lpFilterSpec, LPWSTR lpOutPath, DWORD cchOutPath)
  {
    if (!lpOutPath || cchOutPath == 0)
    {
      return FALSE;
    }
    lpOutPath[0] = L'\0';
    if (!hOwner)
    {
      hOwner = ::GetActiveWindow();
    }

    IFileSaveDialog* pDlg = nullptr;
    HRESULT hr = ::CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDlg));
    if (SUCCEEDED(hr) && pDlg)
    {
      DWORD dwOptions = 0;
      if (SUCCEEDED(pDlg->GetOptions(&dwOptions)))
      {
        pDlg->SetOptions(dwOptions | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT | FOS_NOVALIDATE);
      }
      if (lpFilterName && lpFilterSpec)
      {
        COMDLG_FILTERSPEC spec{ lpFilterName, lpFilterSpec };
        pDlg->SetFileTypes(1, &spec);
        pDlg->SetFileTypeIndex(1);
      }
      if (lpDefExt && lpDefExt[0] != L'\0')
      {
        pDlg->SetDefaultExtension(lpDefExt);
      }
      if (lpInitialFileName && lpInitialFileName[0] != L'\0')
      {
        pDlg->SetFileName(lpInitialFileName);
      }
      hr = pDlg->Show(hOwner);
      BOOL bOk = FALSE;
      if (SUCCEEDED(hr))
      {
        IShellItem* pItem = nullptr;
        if (SUCCEEDED(pDlg->GetResult(&pItem)) && pItem)
        {
          PWSTR pszPath = nullptr;
          if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath)
          {
            bOk = SUCCEEDED(::StringCchCopyExW(lpOutPath, cchOutPath, pszPath,
                                                nullptr, nullptr, STRSAFE_NULL_ON_FAILURE));
            ::CoTaskMemFree(pszPath);
          }
          pItem->Release();
        }
      }
      pDlg->Release();
      return bOk;
    }
    return FALSE;
  }

  BOOL BrowseFolderDialog(HWND hOwner, LPWSTR lpOutPath, DWORD cchOutPath)
  {
    if (!lpOutPath || cchOutPath == 0)
    {
      return FALSE;
    }
    lpOutPath[0] = L'\0';
    if (!hOwner)
    {
      hOwner = ::GetActiveWindow();
    }

    IFileOpenDialog* pDlg = nullptr;
    HRESULT hr = ::CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDlg));
    if (SUCCEEDED(hr) && pDlg)
    {
      DWORD dwOptions = 0;
      if (SUCCEEDED(pDlg->GetOptions(&dwOptions)))
      {
        pDlg->SetOptions(dwOptions | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
      }
      hr = pDlg->Show(hOwner);
      BOOL bOk = FALSE;
      if (SUCCEEDED(hr))
      {
        IShellItem* pItem = nullptr;
        if (SUCCEEDED(pDlg->GetResult(&pItem)) && pItem)
        {
          PWSTR pszPath = nullptr;
          if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath)
          {
            bOk = SUCCEEDED(::StringCchCopyExW(lpOutPath, cchOutPath, pszPath,
                                                nullptr, nullptr, STRSAFE_NULL_ON_FAILURE));
            ::CoTaskMemFree(pszPath);
          }
          pItem->Release();
        }
      }
      pDlg->Release();
      return bOk;
    }
    return FALSE;
  }

  int MessageBoxDark(HWND hWnd, LPCWSTR lpText, LPCWSTR lpCaption, UINT uType)
  {
    return dmlib::darkMessageBoxW(hWnd, lpText, lpCaption, uType);
  }
}
