// Save regression tests for CSuperFileCon. Run from a writable temporary
// directory: superfile-save-test.exe <case>. Each case needs its own process,
// because an unrecoverable save error terminates the process.
#include <windows.h>
#include <atlbase.h>
#include <atlstr.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

static void (*g_savePoint)(int step);
#define SFC_SAVE_TEST_POINT(step) do { if(g_savePoint)g_savePoint(step); } while(0)
#include "../Bz/SuperFileCon.h"

typedef std::vector<BYTE> Bytes;

static const WCHAR SRC[] = L"bz-save-src.tmp";
static const WCHAR DST[] = L"bz-save-dst.tmp";
static const WCHAR JOURNAL[] = L"bz-save-src.tmp.bz-journal";

#define CHECK(expr) do { if(!(expr)) { printf("FAIL line %d: %s\n", __LINE__, #expr); return false; } } while(0)

static bool WriteAll(LPCWSTR name, const Bytes& data)
{
    CAtlFile file;
    if(FAILED(file.Create(name, GENERIC_WRITE, 0, CREATE_ALWAYS)))return false;
    return data.empty() || SUCCEEDED(file.Write(data.data(), (DWORD)data.size()));
}

static bool FileIs(LPCWSTR name, const Bytes& expected)
{
    CAtlFile file;
    ULONGLONG size = 0;
    if(FAILED(file.Create(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, OPEN_EXISTING))
       || FAILED(file.GetSize(size)) || size != expected.size())return false;
    Bytes data((size_t)size);
    return data.empty() || (SUCCEEDED(file.Read(data.data(), (DWORD)size)) && data == expected);
}

static bool DocIs(CSuperFileCon& doc, const Bytes& expected)
{
    if(doc.GetSize() != expected.size())return false;
    Bytes data(expected.size());
    return data.empty() || (doc.Read(data.data(), 0, data.size()) && data == expected);
}

static int CountFiles()
{
    WIN32_FIND_DATAW found;
    HANDLE find = FindFirstFileW(L"*", &found);
    if(find == INVALID_HANDLE_VALUE)return -1;
    int count = 0;
    do { if(!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))count++; } while(FindNextFileW(find, &found));
    FindClose(find);
    return count;
}

static Bytes Pattern(size_t size)
{
    Bytes data(size);
    for(size_t i = 0; i < size; i++)data[i] = (BYTE)(i * 7 + i / 251);
    return data;
}

// Claims an impossible length for a small buffer. SetEndOfFile rejects it
// before the buffer is read, which stands in for a full disk.
static bool InsertTooLarge(CSuperFileCon& doc)
{
    LPBYTE data = (LPBYTE)malloc(1);
    return data && doc.InsertAssign(data, doc.GetSize(), 1ULL << 62);
}

static bool GrowFailure(BOOL clearUndo)
{
    const Bytes original = Pattern(5000);
    CHECK(WriteAll(SRC, original));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    CHECK(doc.Open(SRC) && InsertTooLarge(doc));
    CHECK(!doc.Save());
    CHECK(FileIs(SRC, original));
    CHECK(doc.IsModified() && doc.GetUndoCount() == 1);
    CHECK(doc.Undo() && DocIs(doc, original));
    BYTE extra = 0x5A;
    CHECK(doc.Insert(&extra, 0, 1) && doc.Save() && !doc.IsModified());
    Bytes expected = original;
    expected.insert(expected.begin(), extra);
    CHECK(FileIs(SRC, expected) && DocIs(doc, expected));
    return true;
}

static bool TruncateFailure(BOOL clearUndo)
{
    const Bytes original = Pattern(200000);
    CHECK(WriteAll(SRC, original));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    CHECK(doc.Open(SRC) && doc.Delete(100, 70000));
    Bytes expected = original;
    expected.erase(expected.begin() + 100, expected.begin() + 70100);

    // A mapped view makes SetEndOfFile fail with ERROR_USER_MAPPED_FILE.
    CAtlFile reader;
    CHECK(SUCCEEDED(reader.Create(SRC, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING)));
    HANDLE mapping = CreateFileMappingW(reader, NULL, PAGE_READONLY, 0, 0, NULL);
    void* view = mapping ? MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0) : NULL;
    CHECK(view);
    const bool saved = doc.Save() != FALSE;
    const bool intact = DocIs(doc, expected);
    const bool modified = doc.IsModified() != FALSE;
    UnmapViewOfFile(view);
    CloseHandle(mapping);
    reader.Close();
    CHECK(!saved);
    CHECK(intact);
    CHECK(modified);
    CHECK(doc.Save() && !doc.IsModified());
    CHECK(FileIs(SRC, expected) && DocIs(doc, expected));
    if(!clearUndo)CHECK(doc.Undo() && DocIs(doc, original) && doc.Save() && FileIs(SRC, original));
    return true;
}

static bool SaveAsFailure()
{
    const Bytes original = Pattern(5000), target = Pattern(300);
    CHECK(WriteAll(SRC, original) && WriteAll(DST, target));
    const int files = CountFiles();
    CSuperFileCon doc;
    CHECK(doc.Open(SRC) && InsertTooLarge(doc));
    CHECK(!doc.SaveAs(DST));
    CHECK(FileIs(DST, target));
    CHECK(FileIs(SRC, original));
    CHECK(CountFiles() == files);
    CHECK(doc.GetFilePath() == SRC && doc.IsModified());
    CHECK(doc.Undo() && DocIs(doc, original));
    return true;
}

static bool SaveAsLocked()
{
    const Bytes original = Pattern(5000), target = Pattern(300);
    CHECK(WriteAll(SRC, original) && WriteAll(DST, target));
    const int files = CountFiles();
    CSuperFileCon doc;
    BYTE change = 1;
    CHECK(doc.Open(SRC) && doc.Write(&change, 0, 1));
    {
        CAtlFile other;
        CHECK(SUCCEEDED(other.Create(DST, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING)));
        CHECK(!doc.SaveAs(DST));
    }
    // Another spelling of the open file must not replace that file.
    CHECK(!doc.SaveAs(L".\\bz-save-src.tmp"));
    CHECK(SetFileAttributesW(DST, FILE_ATTRIBUTE_READONLY));
    const bool readOnlySaved = doc.SaveAs(DST) != FALSE;
    SetFileAttributesW(DST, FILE_ATTRIBUTE_NORMAL);
    CHECK(!readOnlySaved);
    CHECK(FileIs(DST, target) && FileIs(SRC, original) && CountFiles() == files);
    CHECK(doc.IsModified() && doc.SaveAs(DST) && !doc.IsModified());
    Bytes expected = original;
    expected[0] = change;
    CHECK(FileIs(DST, expected) && FileIs(SRC, original) && CountFiles() == files);
    return true;
}

// Compares edits, undo/redo and both kinds of save with a plain byte array.
static bool Exists(LPCWSTR name);
static bool RandomEdits(BOOL clearUndo, unsigned seed)
{
    std::mt19937 random(seed);
    Bytes model = Pattern(random() % 3000);
    CHECK(WriteAll(SRC, model));
    DeleteFileW(DST);
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    CHECK(doc.Open(SRC));
    LPCWSTR current = SRC;
    std::vector<Bytes> undo, redo;
    for(int step = 0; step < 150; step++)
    {
        const unsigned op = random() % 12;
        const Bytes before = model;
        if(op < 7)
        {
            const size_t at = model.empty() ? 0 : random() % model.size();
            Bytes data(1 + random() % 400);
            for(BYTE& b : data)b = (BYTE)random();
            if(op < 3 || model.empty())
            {
                CHECK(doc.Insert(data.data(), at, data.size()));
                model.insert(model.begin() + at, data.begin(), data.end());
            }
            else
            {
                const size_t size = min(data.size(), model.size() - at);
                if(op < 5)
                {
                    CHECK(doc.Write(data.data(), at, size));
                    std::copy(data.begin(), data.begin() + size, model.begin() + at);
                }
                else
                {
                    CHECK(doc.Delete(at, size));
                    model.erase(model.begin() + at, model.begin() + at + size);
                }
            }
            undo.push_back(before);
            redo.clear();
        }
        else if(op < 9)
        {
            CHECK((doc.Undo() != FALSE) == !undo.empty());
            if(!undo.empty()) { redo.push_back(model); model = undo.back(); undo.pop_back(); }
        }
        else if(op == 9)
        {
            CHECK((doc.Redo() != FALSE) == !redo.empty());
            if(!redo.empty()) { undo.push_back(model); model = redo.back(); redo.pop_back(); }
        }
        else
        {
            if(op == 11)current = current == SRC ? DST : SRC;
            CHECK(op == 11 ? doc.SaveAs(current) : doc.Save());
            CHECK(!doc.IsModified() && FileIs(current, model) && !Exists(JOURNAL));
            if(clearUndo) { undo.clear(); redo.clear(); }
        }
        CHECK(DocIs(doc, model));
    }
    return true;
}

// Replacing the target must keep its attributes and any symbolic link to it.
static bool SaveAsKeepsTarget()
{
    static const WCHAR LINK[] = L"bz-save-link.tmp";
    DeleteFileW(LINK);
    const Bytes original = Pattern(5000);
    CHECK(WriteAll(SRC, original) && WriteAll(DST, Pattern(300)));
    CHECK(SetFileAttributesW(DST, FILE_ATTRIBUTE_HIDDEN));
    {
        CSuperFileCon doc;
        CHECK(doc.Open(SRC) && doc.SaveAs(DST) && FileIs(DST, original));
    }
    const DWORD attributes = GetFileAttributesW(DST);
    SetFileAttributesW(DST, FILE_ATTRIBUTE_NORMAL);
    CHECK(attributes & FILE_ATTRIBUTE_HIDDEN);
    if(!CreateSymbolicLinkW(LINK, DST, 2 /*SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE*/))
    {
        puts("SKIP: symbolic link (not permitted)");
        return true;
    }
    CHECK(WriteAll(DST, Pattern(300)));
    {
        CSuperFileCon doc;
        CHECK(doc.Open(SRC) && doc.SaveAs(LINK));
    }
    const DWORD link = GetFileAttributesW(LINK);
    DeleteFileW(LINK);
    CHECK((link & FILE_ATTRIBUTE_REPARSE_POINT) && FileIs(DST, original));
    return true;
}

static bool Exists(LPCWSTR name) { return GetFileAttributesW(name) != INVALID_FILE_ATTRIBUTES; }

// Two separate changes, so that a save has two writes. Returns the new content.
static bool EditTwice(CSuperFileCon& doc, Bytes& data)
{
    const Bytes first(3000, 0xA1), second(500, 0xB2);
    CHECK(doc.Write((void*)first.data(), 1000, first.size()) && doc.Write((void*)second.data(), 150000, second.size()));
    std::copy(first.begin(), first.end(), data.begin() + 1000);
    std::copy(second.begin(), second.end(), data.begin() + 150000);
    return true;
}

static int g_crashStep;
static void CrashAt(int step) { if(step == g_crashStep)TerminateProcess(GetCurrentProcess(), 77); }

static int CrashChild(int step)
{
    CSuperFileCon doc;
    Bytes data = Pattern(200000);
    g_crashStep = step;
    g_savePoint = CrashAt;
    if(doc.Open(SRC) && EditTwice(doc, data))doc.Save();
    return 1;
}

static bool RunCrashChild(int step)
{
    WCHAR exe[MAX_PATH], command[MAX_PATH + 40];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    swprintf_s(command, L"\"%s\" crash-child %d", exe, step);
    STARTUPINFOW start = { sizeof start };
    PROCESS_INFORMATION process;
    CHECK(CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &start, &process));
    DWORD code = 0;
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CHECK(code == 77);
    return true;
}

static bool JournalCrash()
{
    const Bytes original = Pattern(200000);
    CHECK(WriteAll(SRC, original));
    // 1: the journal is incomplete, so the file is unchanged.
    CHECK(RunCrashChild(1) && Exists(JOURNAL) && FileIs(SRC, original));
    CHECK(!CSuperFileCon::HasInterruptedSave(SRC));
    // 2: nothing written, 3: one of two writes done, 4: all writes done.
    for(int step = 2; step <= 4; step++)
    {
        CHECK(RunCrashChild(step) && CSuperFileCon::HasInterruptedSave(SRC));
        CHECK(FileIs(SRC, original) == (step == 2));
        CHECK(CSuperFileCon::RestoreInterruptedSave(SRC));
        CHECK(FileIs(SRC, original) && !Exists(JOURNAL));
    }

    // A damaged journal or a file of another size must never be used.
    CHECK(RunCrashChild(3));
    Bytes partial = original, journal;
    std::fill(partial.begin() + 1000, partial.begin() + 4000, (BYTE)0xA1);
    CHECK(FileIs(SRC, partial));
    {
        CAtlFile file;
        ULONGLONG size = 0;
        CHECK(SUCCEEDED(file.Create(JOURNAL, GENERIC_READ, 0, OPEN_EXISTING)) && SUCCEEDED(file.GetSize(size)));
        journal.resize((size_t)size);
        CHECK(SUCCEEDED(file.Read(journal.data(), (DWORD)size)));
    }
    for(size_t at : { (size_t)8, (size_t)20, (size_t)100, journal.size() - 1 })
    {
        Bytes damaged = journal;
        damaged[at] ^= 1;
        CHECK(WriteAll(JOURNAL, damaged));
        CHECK(!CSuperFileCon::HasInterruptedSave(SRC) && !CSuperFileCon::RestoreInterruptedSave(SRC) && FileIs(SRC, partial));
    }
    CHECK(WriteAll(JOURNAL, Bytes(journal.begin(), journal.end() - 4)) && !CSuperFileCon::HasInterruptedSave(SRC));
    CHECK(WriteAll(JOURNAL, journal) && WriteAll(SRC, Pattern(199999)) && !CSuperFileCon::HasInterruptedSave(SRC));
    CHECK(WriteAll(SRC, partial) && CSuperFileCon::HasInterruptedSave(SRC));

    // Save As over the interrupted file makes its journal obsolete.
    CHECK(WriteAll(DST, original));
    {
        CSuperFileCon doc;
        CHECK(doc.Open(DST) && doc.SaveAs(SRC));
    }
    CHECK(!Exists(JOURNAL) && FileIs(SRC, original));

    CHECK(RunCrashChild(3));
    CSuperFileCon::DiscardInterruptedSave(SRC);
    CHECK(!Exists(JOURNAL) && FileIs(SRC, partial));
    return true;
}

// A shared byte-range lock lets the save read the range but not write it.
static HANDLE g_locker;
static bool Lock(DWORD at, DWORD size)
{
    OVERLAPPED range = {};
    range.Offset = at;
    return LockFileEx(g_locker, LOCKFILE_FAIL_IMMEDIATELY, 0, size, 0, &range) != FALSE;
}
static bool Unlock(DWORD at, DWORD size)
{
    OVERLAPPED range = {};
    range.Offset = at;
    return UnlockFileEx(g_locker, 0, size, 0, &range) != FALSE;
}
static bool g_firstLocked;
static void LockFirstWrite(int step) { if(step == 3)g_firstLocked = Lock(1000, 3000); }

static bool JournalWriteFailure(BOOL clearUndo)
{
    const Bytes original = Pattern(200000);
    CHECK(WriteAll(SRC, original));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    Bytes expected = original;
    CHECK(doc.Open(SRC) && EditTwice(doc, expected));
    CAtlFile locker;
    CHECK(SUCCEEDED(locker.Create(SRC, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING)));
    g_locker = locker;

    // The second write fails and the first is rolled back.
    CHECK(Lock(150000, 500));
    CHECK(!doc.Save() && !doc.IsJournalFailed());
    CHECK(FileIs(SRC, original) && !Exists(JOURNAL));
    CHECK(doc.IsModified() && DocIs(doc, expected) && doc.GetUndoCount() == 2);

    // The rollback fails too: the journal must survive until it succeeds.
    g_savePoint = LockFirstWrite;
    CHECK(!doc.Save() && g_firstLocked);
    g_savePoint = NULL;
    CHECK(!FileIs(SRC, original) && CSuperFileCon::HasInterruptedSave(SRC));
    CHECK(doc.IsModified() && DocIs(doc, expected));
    CHECK(!doc.Save() && CSuperFileCon::HasInterruptedSave(SRC) && DocIs(doc, expected));
    CHECK(Unlock(1000, 3000) && Unlock(150000, 500));
    CHECK(doc.Save() && !doc.IsModified() && !Exists(JOURNAL));
    CHECK(FileIs(SRC, expected) && DocIs(doc, expected));
    return true;
}

static bool JournalBlocked()
{
    const Bytes original = Pattern(200000), foreign = Pattern(50);
    Bytes expected = original;
    CHECK(WriteAll(SRC, original) && WriteAll(JOURNAL, foreign));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(FALSE);
    CHECK(doc.Open(SRC) && EditTwice(doc, expected));
    // Another program's file with the journal name is neither used nor lost.
    CHECK(!doc.Save() && doc.IsJournalFailed());
    CHECK(FileIs(SRC, original) && FileIs(JOURNAL, foreign) && doc.IsModified() && DocIs(doc, expected));
    CHECK(!doc.SaveAs(L"missing-folder\\x.tmp") && !doc.IsJournalFailed());
    CHECK(doc.Save(TRUE) && !doc.IsModified() && FileIs(SRC, expected) && FileIs(JOURNAL, foreign));
    CHECK(doc.Undo() && doc.Undo() && DocIs(doc, original));
    return true;
}

static bool Untitled()
{
    DeleteFileW(DST);
    CSuperFileCon doc;
    Bytes data = Pattern(1000);
    CHECK(doc.Insert(data.data(), 0, data.size()) && doc.SaveAs(DST));
    CHECK(FileIs(DST, data) && DocIs(doc, data) && doc.IsOpen() && !doc.IsModified());
    CHECK(doc.Delete(0, data.size()) && doc.Save() && FileIs(DST, Bytes()));
    return true;
}

int wmain(int argc, wchar_t** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if(argc == 3 && !wcscmp(argv[1], L"crash-child"))return CrashChild(_wtoi(argv[2]));
    DeleteFileW(JOURNAL); // from an earlier failed run
    const std::wstring name = argc == 2 ? argv[1] : L"";
    bool ok = false;
    if(name == L"grow")ok = GrowFailure(TRUE);
    else if(name == L"grow-undo")ok = GrowFailure(FALSE);
    else if(name == L"truncate")ok = TruncateFailure(TRUE);
    else if(name == L"truncate-undo")ok = TruncateFailure(FALSE);
    else if(name == L"saveas-fail")ok = SaveAsFailure();
    else if(name == L"saveas-locked")ok = SaveAsLocked();
    else if(name == L"saveas-keep")ok = SaveAsKeepsTarget();
    else if(name == L"journal-crash")ok = JournalCrash();
    else if(name == L"journal-fail")ok = JournalWriteFailure(TRUE);
    else if(name == L"journal-fail-undo")ok = JournalWriteFailure(FALSE);
    else if(name == L"journal-blocked")ok = JournalBlocked();
    else if(name == L"untitled")ok = Untitled();
    else if(name == L"random")
    {
        ok = true;
        for(unsigned seed = 0; ok && seed < 40; seed++)
        {
            ok = RandomEdits(seed & 1, seed);
            if(!ok)printf("seed %u\n", seed);
        }
    }
    else { puts("unknown case"); return 2; }
    DeleteFileW(SRC);
    DeleteFileW(DST);
    DeleteFileW(JOURNAL);
    printf("%s: %ls\n", ok ? "PASS" : "FAIL", name.c_str());
    return ok ? 0 : 1;
}
