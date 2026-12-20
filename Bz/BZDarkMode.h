#pragma once

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>

enum BZThemeMode
{
  BZTHEME_SYSTEM = 0,
  BZTHEME_LIGHT  = 1,
  BZTHEME_DARK   = 2,
};

namespace BZDarkMode
{
  void Init(int themeMode);
  void SetThemeMode(int themeMode);
  int GetThemeMode();
  bool IsDarkMode();
  bool IsEnabled();
  bool HandleSettingChange(LPARAM lParam);

  void ApplyToMainFrame(HWND hWnd, HWND hToolbar = NULL, HWND hStatusBar = NULL);
  void RefreshMainFrame(HWND hWnd, HWND hStatusBar = NULL);
  void ApplyToDialog(HWND hDlg);
  void ApplyToDialogNoCtlColor(HWND hDlg);
  void ApplyToChildDialog(HWND hWnd);
  LRESULT OnCtlColorDlg(HDC hdc);
  LRESULT OnCtlColorStatic(HDC hdc, HWND hCtrl);
  LRESULT OnCtlColorListbox(WPARAM wParam, LPARAM lParam);
  LRESULT OnCtlColorCtrl(HDC hdc);
  void ApplyToScrollWindow(HWND hWnd);
  void ApplyToTreeListView(HWND hTree, HWND hHeader);
  void RefreshTreeListView(HWND hTree, HWND hHeader);
  void ApplyToTooltip(HWND hTooltip);
  void UpdateToolbarIcons(HWND hToolbar, HINSTANCE hResInst, UINT nBitmapId, int cx, int cy, HIMAGELIST* phNormalList, HIMAGELIST* phDisabledList);
  void RefreshWindowTheme(HWND hWnd);

  COLORREF GetSysColor(int nSysColor);
  COLORREF GetBackgroundColor();
  COLORREF GetDlgBackgroundColor();
  COLORREF GetCtrlBackgroundColor();
  COLORREF GetTextColor();
  COLORREF GetDarkerTextColor();
  COLORREF GetEdgeColor();
  COLORREF GetHighlightColor();
  COLORREF GetViewBackgroundColor();
  COLORREF GetViewTextColor();

  BOOL ChooseColorDark(LPCHOOSECOLORW cc);
  BOOL ChooseFontDark(LPCHOOSEFONTW cf, HINSTANCE hResInst, int tmplId);
  BOOL OpenFileDialog(HWND hOwner, LPCWSTR lpFilterName, LPCWSTR lpFilterSpec, LPWSTR lpOutPath, DWORD cchOutPath);
  BOOL SaveFileDialog(HWND hOwner, LPCWSTR lpDefExt, LPCWSTR lpInitialFileName, LPCWSTR lpFilterName, LPCWSTR lpFilterSpec, LPWSTR lpOutPath, DWORD cchOutPath);
  BOOL BrowseFolderDialog(HWND hOwner, LPWSTR lpOutPath, DWORD cchOutPath);
  int MessageBoxDark(HWND hWnd, LPCWSTR lpText, LPCWSTR lpCaption, UINT uType);
}
