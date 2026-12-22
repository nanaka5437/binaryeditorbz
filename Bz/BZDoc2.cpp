// BZDoc2.cpp : 実装ファイル
//

#include "stdafx.h"
#include "BZ.h"
#include "BZDoc2.h"
#include "SaveProgressDlg.h"



CBZDoc2::CBZDoc2()
{
  m_dwBase = 0;

  //ReCreate restore
  m_restoreCaret = 0;
  //m_restoreScroll = {0};
  m_bReadOnly = FALSE;
  m_pSFC = NULL;
  DeleteContents();
}

void CBZDoc2::DeleteContents(BOOL bRecreateSFC)
{
  m_dwBase = 0;
  m_restoreCaret = 0;
  //m_restoreScroll = {0};
  m_bReadOnly = FALSE;

  ReleaseSFC();
  if(bRecreateSFC)
  {
    m_pSFC = new CSuperFileCon();
    m_pSFC->SetClearUndoRedoWhenSave(options.bClearUndoRedoWhenSave);
    m_pSFC->SetHistoryLimit(options.GetUndoMemoryLimit());
  }
  m_arrMarks.RemoveAll();
}

CBZDoc2::~CBZDoc2()
{
  ReleaseSFC();
}

/*
void CBZDoc2::PreCloseFrame(CFrameWnd* pFrameArg)
{
  if(m_pSFC && m_pSFC->IsModified())
  {
    CString filePath = m_pSFC->GetFilePath();
    if(filePath == "")filePath.LoadString(AFX_IDS_UNTITLED);
    CString msgAskSave;
    AfxFormatString1(msgAskSave, AFX_IDP_ASK_TO_SAVE, filePath);
    UINT nResult = AfxMessageBox(msgAskSave, MB_YESNOCANCEL, AFX_IDP_ASK_TO_SAVE);
    if(nResult==IDYES)
    {
      OnFileSave();
    }
  }
}*/


void CBZDoc2::ToggleReadOnly()
{
  if(m_pSFC && !m_pSFC->IsReadOnly()) m_bReadOnly = !m_bReadOnly;	
}



void CBZDoc2::OnUpdateEditReadOnly(BOOL *bEnable, BOOL *bChecked)
{
  *bChecked = m_bReadOnly;
  *bEnable = m_pSFC && !m_pSFC->IsReadOnly();
}


BOOL CBZDoc2::OnUpdateEditUndo()
{
  return m_pSFC && m_pSFC->GetUndoCount()!=0;
}
BOOL CBZDoc2::OnUpdateEditRedo()
{
  return m_pSFC && m_pSFC->GetRedoCount()!=0;
}

BOOL CBZDoc2::OnUpdateFileSave() 
{
  return !m_bReadOnly && m_pSFC && m_pSFC->IsModified();
}
BOOL CBZDoc2::OnUpdateFileSaveAs()
{
  return !m_bReadOnly && m_pSFC;
}




UINT64 CBZDoc2::PasteFromClipboard(UINT64 dwStart, BOOL bIns)
{
  if(!m_pSFC || !OpenClipboard(NULL))goto ERR_PASTECLIP1;//AfxGetMainWnd()->OpenClipboard();
  HGLOBAL hMem = NULL;
  size_t dwSize = 0;
  LPBYTE pMem = NULL;
  if(hMem = ::GetClipboardData(RegisterClipboardFormat(_T("BinaryData2")))) {
    SIZE_T dwMemSize = ::GlobalSize(hMem);
    if(dwMemSize < sizeof(DWORD))goto ERR_PASTECLIP2;
    pMem = (LPBYTE)::GlobalLock(hMem);
    if(!pMem)goto ERR_PASTECLIP2;
    dwSize = *((DWORD*)(pMem));
    if(dwSize > dwMemSize - sizeof(DWORD))goto ERR_PASTECLIP3;
    pMem += sizeof(DWORD);
  } else if(hMem = GetClipboardData(CF_TEXT)) {
    SIZE_T dwMemSize = ::GlobalSize(hMem);
    pMem = (LPBYTE)::GlobalLock(hMem);
    if(!pMem)goto ERR_PASTECLIP2;
    dwSize = strnlen_s((LPCSTR)pMem, dwMemSize);
  } else {
    hMem = ::GetClipboardData(::EnumClipboardFormats(0));
    if(!hMem)goto ERR_PASTECLIP2;
    pMem = (LPBYTE)::GlobalLock(hMem);
    if(!pMem)goto ERR_PASTECLIP2;
    dwSize = ::GlobalSize(hMem);
  }
  if(!dwSize)goto ERR_PASTECLIP3;
  {
    UINT64 dwTotal = m_pSFC->GetSize();
    BOOL bOk = FALSE;
    if(bIns || dwStart == dwTotal)
    {
      bOk = m_pSFC->Insert(pMem, dwStart, dwSize);
    } else {
      bOk = m_pSFC->Write(pMem, dwStart, dwSize);
    }
    ::GlobalUnlock(hMem);
    ::CloseClipboard();
    return bOk ? (dwStart + dwSize) : 0;
  }

ERR_PASTECLIP3:
  ::GlobalUnlock(hMem);
ERR_PASTECLIP2:
  ::CloseClipboard();
ERR_PASTECLIP1:
  return 0;
}

BOOL CBZDoc2::CopyToClipboard(HWND owner, UINT64 dwStart, DWORD dwSize)
{
  if(!m_pSFC)return FALSE;
  if((SIZE_T)dwSize > SIZE_MAX - sizeof(dwSize))
  {
    ErrorResMessageBox(IDS_ERR_COPY);
    return FALSE;
  }
  HGLOBAL hMemTxt = ::GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)dwSize + 1);
  HGLOBAL hMemBin = ::GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)dwSize + sizeof(dwSize));
  if(!hMemTxt || !hMemBin)
  {
    ErrorResMessageBox(IDS_ERR_COPY);
    goto CClip_ERR2;
  }
  LPBYTE pMemTxt  = (LPBYTE)::GlobalLock(hMemTxt);
  LPBYTE pMemBin  = (LPBYTE)::GlobalLock(hMemBin);
  if(!pMemTxt || !pMemBin)
  {
    ErrorResMessageBox(IDS_ERR_COPY);
    if(pMemTxt)::GlobalUnlock(hMemTxt);
    if(pMemBin)::GlobalUnlock(hMemBin);
    goto CClip_ERR2;
  }

  if(!m_pSFC->ReadTwin(pMemTxt, pMemBin + sizeof(dwSize), dwStart, dwSize))
  {
    ErrorResMessageBox(IDS_ERR_COPY);
    goto CClip_ERR1;
  }
  *(pMemTxt + dwSize) = '\0';
  *((DWORD*)(pMemBin)) = dwSize;

  ::GlobalUnlock(hMemTxt);
  ::GlobalUnlock(hMemBin);
  // A cut may delete its source only after the complete binary payload
  // has transferred to the clipboard. Text is an optional second format.
  {
    UINT format = ::RegisterClipboardFormat(_T("BinaryData2"));
    if(!owner || !format || !::OpenClipboard(owner))goto CClip_ERR2;
    if(!::EmptyClipboard() || !::SetClipboardData(format, hMemBin))
    {
      ::CloseClipboard();
      goto CClip_ERR2;
    }
    if(!::SetClipboardData(CF_TEXT, hMemTxt))::GlobalFree(hMemTxt);
    ::CloseClipboard();
    return TRUE;
  }

CClip_ERR1:
  ::GlobalUnlock(hMemTxt);
  ::GlobalUnlock(hMemBin);
CClip_ERR2:
  if(hMemTxt)::GlobalFree(hMemTxt);
  if(hMemBin)::GlobalFree(hMemBin);
  return FALSE;
}

//BOOL CBZDoc2::OnNewDocument()
//{
//  if (!CDocument::OnNewDocument())
//    return FALSE;
//  return TRUE;
//}

BOOL CBZDoc2::OpenDocument(LPCTSTR lpszPathName, HWND hWnd)
{
  if(CSuperFileCon::HasInterruptedSave(lpszPathName))
  {
    CString msg;
    msg.LoadString(IDS_ASK_RESTORE_SAVE);
    switch(BZDarkMode::MessageBoxDark(hWnd, msg, lpszPathName, MB_YESNOCANCEL | MB_ICONWARNING))
    {
    case IDYES:
      if(!CSuperFileCon::RestoreInterruptedSave(lpszPathName))
      {
        ErrorResMessageBox(IDS_ERR_RESTORE_SAVE, hWnd);
        return FALSE;
      }
      break;
    case IDNO:
      CSuperFileCon::DiscardInterruptedSave(lpszPathName);
      break;
    default:
      return FALSE;
    }
  }
  CSuperFileCon *pSFC = new CSuperFileCon();
  pSFC->SetClearUndoRedoWhenSave(options.bClearUndoRedoWhenSave);
  pSFC->SetHistoryLimit(options.GetUndoMemoryLimit());
  if(!pSFC || !pSFC->Open(lpszPathName, m_pSFC))
  {
//    ATLASSERT(FALSE);
    CString mes;
    mes.LoadString(AFX_IDP_INVALID_FILENAME);
    BZDarkMode::MessageBoxDark(hWnd, mes, lpszPathName, MB_OK);
    if(pSFC)delete pSFC;
    return FALSE;
  }
  DeleteContents(FALSE);
  m_bReadOnly = pSFC->IsReadOnly() | options.bReadOnlyOpen;
  m_pSFC = pSFC;

  CMainFrame *pMainFrame = GetMainFrame();
  if(pMainFrame)pMainFrame->AddRecentList(lpszPathName);
  return TRUE;
}

//BOOL CBZDoc2::OnSaveDocument(LPCTSTR lpszPathName)
//{
//  return TRUE;
//  //return CDocument::OnSaveDocument(lpszPathName);
//}

BOOL CBZDoc2::AskSave(HWND hWnd)
{
  if(m_pSFC && m_pSFC->IsModified())
  {
    CString msgAskSave;
    CString docName = GetDocName();
    msgAskSave.FormatMessage(AFX_IDP_ASK_TO_SAVE, docName);
    UINT nResult = BZDarkMode::MessageBoxDark(hWnd, msgAskSave, docName, MB_YESNOCANCEL);
    switch(nResult)
    {
    case IDYES:
      if(!OnFileSave())return FALSE;
      return TRUE;
    case IDNO:
      return TRUE;
    case IDCANCEL:
    default:
      return FALSE;
    }
  }
  return TRUE;
}

BOOL CBZDoc2::CloseDocument(HWND hWnd)
{
  if(AskSave(hWnd)==FALSE)return FALSE; //Cancel
  DeleteContents();
  return TRUE;
}

BOOL CBZDoc2::OnFileOpen(LPCTSTR lpszPathName, HWND hWnd)
{
  //CWaitCursor wait;
  BOOL bRet = FALSE;
  if(AskSave(hWnd)==FALSE)return FALSE; //Cancel

  if(lpszPathName==NULL)
  {
    WCHAR szFileName[MAX_PATH] = {0};
    if(BZDarkMode::OpenFileDialog(hWnd, L"\u3059\u3079\u3066\u306e\u30d5\u30a1\u30a4\u30eb (*)", L"*.*", szFileName, MAX_PATH))
    {
      bRet = OpenDocument(szFileName, hWnd);
    } else return FALSE;
  } else {
    bRet = OpenDocument(lpszPathName, hWnd);
  }

  if(!bRet)
  {
    //MessageBox(hWnd, _T("Open Error"), _T("Error"), MB_OK);
    return FALSE;
  }
  return TRUE;
}

// lpszPathName: NULL saves to the open file.
BOOL CBZDoc2::SaveDocument(LPCTSTR lpszPathName, HWND hWnd)
{
  if(!hWnd && GetMainFrame())hWnd = GetMainFrame()->m_hWnd;
  auto save = [&](BOOL bAllowUnprotected)
  {
    CSaveProgressDlg progress(hWnd, lpszPathName ? lpszPathName : m_pSFC->GetFilePath());
    m_pSFC->SetSaveProgress(&progress);
    BOOL bRet = lpszPathName && !bAllowUnprotected ? m_pSFC->SaveAs(lpszPathName) : m_pSFC->Save(bAllowUnprotected);
    m_pSFC->SetSaveProgress(NULL);
    return bRet;
  };
  if(save(FALSE))return TRUE;
  if(!m_pSFC->IsProtectionFailed())return FALSE;
  CString msg;
  msg.LoadString(IDS_ASK_SAVE_UNPROTECTED);
  return BZDarkMode::MessageBoxDark(hWnd, msg, m_pSFC->GetFilePath(), MB_YESNO | MB_ICONWARNING) == IDYES && save(TRUE);
}

BOOL CBZDoc2::OnFileSave(HWND hWnd)
{
  //CWaitCursor wait;
  if(!m_pSFC)
  {
    BZDarkMode::MessageBoxDark(hWnd, _T("Save Error"), _T("Error"), MB_OK);
    return FALSE;
  }
  BOOL bRet = FALSE;
  if(m_pSFC->IsOpen())
  {
    bRet = SaveDocument(NULL, hWnd);
  } else {
    WCHAR szFileName[MAX_PATH] = {0};
    if(BZDarkMode::SaveFileDialog(hWnd, NULL, NULL, L"\u3059\u3079\u3066\u306e\u30d5\u30a1\u30a4\u30eb (*)", L"*.*", szFileName, MAX_PATH) && m_pSFC)
      bRet = SaveDocument(szFileName, hWnd);
    else return FALSE;
  }
  if(!bRet)
  {
    if(m_pSFC->IsSaveCanceled())return FALSE;
    BZDarkMode::MessageBoxDark(hWnd, _T("Save Error"), _T("Error"), MB_OK);
    return FALSE;
  }
  return TRUE;
}

void CBZDoc2::OnFileSaveAs(HWND hWnd) // MFC fallback
{
  //CWaitCursor wait;
  if(!m_pSFC)
  {
    BZDarkMode::MessageBoxDark(hWnd, _T("SaveAs Error"), _T("Error"), MB_OK);
    return;
  }
  WCHAR szFileName[MAX_PATH] = {0};
  if(BZDarkMode::SaveFileDialog(hWnd, NULL, NULL, L"\u3059\u3079\u3066\u306e\u30d5\u30a1\u30a4\u30eb (*)", L"*.*", szFileName, MAX_PATH)){
    if(!m_pSFC || !SaveDocument(szFileName, hWnd))
    {
      if(m_pSFC && m_pSFC->IsSaveCanceled())return;
      BZDarkMode::MessageBoxDark(hWnd, _T("SaveAs Error"), _T("Error"), MB_OK);
      return;
    }
  }
}





/////////////////////////////////////////////////////////////////////////////
// CBZDoc2 Mark


void CBZDoc2::CleanInvalidMark()
{
  UINT64 dwTotal = GetDocSize();
  while(m_arrMarks.GetCount() > 0)
  {
    UINT64 dwCurrent = m_arrMarks.GetTail();
    if(dwCurrent >= dwTotal)m_arrMarks.RemoveTailNoReturn();
    else break;
  }
}

void CBZDoc2::SetMark(UINT64 dwPtr)
{
  CleanInvalidMark();
  POSITION posCur = m_arrMarks.GetHeadPosition();
  UINT64 dwTotal = GetDocSize();
  while(posCur != NULL)
  {
    UINT64 dwCurrent = m_arrMarks.GetAt(posCur);
    if(dwCurrent == dwPtr) {
      m_arrMarks.RemoveAt(posCur);
      CleanInvalidMark();
      return;
    } else if(dwCurrent > dwPtr) {
      posCur = m_arrMarks.InsertBefore(posCur, dwPtr);
      CleanInvalidMark();
      return;
    }
    m_arrMarks.GetNext(posCur);
  }
  m_arrMarks.AddTail(dwPtr);
}

BOOL CBZDoc2::CheckMark(UINT64 dwPtr)
{
  return m_arrMarks.Find(dwPtr)!=NULL;
}

UINT64 CBZDoc2::JumpToMark(UINT64 dwStart)
{
  CleanInvalidMark();
  POSITION posCur = m_arrMarks.GetHeadPosition();
  UINT64 dwTotal = GetDocSize();
  while(posCur != NULL)
  {
    UINT64 dwCurrent = m_arrMarks.GetAt(posCur);
    if(dwCurrent > dwStart)return dwCurrent;
    m_arrMarks.GetNext(posCur);
  }
  if(m_arrMarks.GetCount() > 0)return m_arrMarks.GetHead();
  return INVALID;
}