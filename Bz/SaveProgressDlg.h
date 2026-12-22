#pragma once

#include <shlwapi.h>

// Shows the progress of a save that takes longer than a moment. The save runs on
// the UI thread, so only messages of this dialog are handled meanwhile: nothing
// else may use the document.
class CSaveProgressDlg : public CDialogImpl<CSaveProgressDlg>, public ISaveProgress
{
public:
  enum { IDD = IDD_SAVE_PROGRESS };

  CSaveProgressDlg(HWND hOwner, LPCTSTR lpszPathName)
    : m_hOwner(hOwner ? ::GetAncestor(hOwner, GA_ROOT) : NULL), m_path(lpszPathName), m_dwStart(::GetTickCount()),
      m_dwLastUpdate(0), m_bCanCancel(TRUE), m_bCanceled(FALSE), m_bOwnerDisabled(FALSE) {}
  ~CSaveProgressDlg() { Close(); }

  void Close()
  {
    if(!m_hWnd)return;
    PumpMessages(); // Drops input for the disabled owner.
    // Enable the owner first, otherwise another application gets the focus.
    if(m_bOwnerDisabled)::EnableWindow(m_hOwner, TRUE);
    DestroyWindow();
  }

  virtual BOOL OnSaveProgress(UINT64 dwDone, UINT64 dwTotal, BOOL bCanCancel)
  {
    const DWORD dwNow = ::GetTickCount();
    if(!m_hWnd)
    {
      if(dwNow - m_dwStart < 500 || !Create(m_hOwner))return TRUE;
      m_bOwnerDisabled = m_hOwner && !::EnableWindow(m_hOwner, FALSE);
      ShowWindow(SW_SHOW);
    }
    if(m_bCanCancel != bCanCancel)
    {
      m_bCanCancel = bCanCancel;
      GetDlgItem(IDCANCEL).EnableWindow(bCanCancel);
      m_dwLastUpdate = dwNow - 100;
    }
    if(dwNow - m_dwLastUpdate >= 100)
    {
      m_dwLastUpdate = dwNow;
      SendDlgItemMessage(IDC_SAVE_PROGRESS, PBM_SETPOS, dwTotal ? (WPARAM)((double)dwDone / dwTotal * 1000) : 0);
      WCHAR done[32], total[32];
      ::StrFormatByteSizeW(dwDone, done, _countof(done));
      ::StrFormatByteSizeW(dwTotal, total, _countof(total));
      SetDlgItemText(IDC_SAVE_TEXT, CString(done) + _T(" / ") + total);
    }
    PumpMessages();
    return !m_bCanceled;
  }

  BEGIN_MSG_MAP(CSaveProgressDlg)
    MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
    COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  END_MSG_MAP()

private:
  LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&)
  {
    SetDlgItemText(IDC_SAVE_FILE, m_path);
    SendDlgItemMessage(IDC_SAVE_PROGRESS, PBM_SETRANGE32, 0, 1000);
    BZDarkMode::ApplyToDialog(m_hWnd);
    CenterWindow(m_hOwner);
    m_dwLastUpdate = ::GetTickCount() - 100;
    return TRUE;
  }
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&)
  {
    if(m_bCanCancel)
    {
      m_bCanceled = TRUE;
      GetDlgItem(IDCANCEL).EnableWindow(FALSE);
    }
    return 0;
  }

  void Handle(MSG& msg)
  {
    if(IsDialogMessage(&msg))return;
    ::TranslateMessage(&msg);
    ::DispatchMessage(&msg);
  }
  void PumpMessages()
  {
    MSG msg;
    while(::PeekMessage(&msg, m_hWnd, 0, 0, PM_REMOVE))Handle(msg);
    // Input for other windows must not take effect after the save.
    static const UINT ranges[][2] = { { WM_KEYFIRST, WM_KEYLAST }, { WM_MOUSEFIRST, WM_MOUSELAST }, { WM_NCMOUSEMOVE, WM_NCXBUTTONDBLCLK } };
    for(const auto& range : ranges)
    {
      while(::PeekMessage(&msg, NULL, range[0], range[1], PM_REMOVE))
      {
        if(msg.hwnd == m_hWnd || IsChild(msg.hwnd))Handle(msg);
      }
    }
    // Windows reports "not responding" after 5 seconds with only filtered calls.
    // This leaves the messages of other windows in the queue.
    ::PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE);
  }

  HWND m_hOwner;
  CString m_path;
  DWORD m_dwStart, m_dwLastUpdate;
  BOOL m_bCanCancel, m_bCanceled, m_bOwnerDisabled;
};
