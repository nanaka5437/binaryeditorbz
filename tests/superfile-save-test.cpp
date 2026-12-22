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

// Deletes temporary files of interrupted saves and returns their number.
static int DeleteTemps()
{
    WIN32_FIND_DATAW found;
    HANDLE find = FindFirstFileW(L"~bz*.tmp", &found);
    if(find == INVALID_HANDLE_VALUE)return 0;
    int count = 0;
    do { count += DeleteFileW(found.cFileName) != FALSE; } while(FindNextFileW(find, &found));
    FindClose(find);
    return count;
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
    const bool untouched = doc.IsProtectionFailed() && FileIs(SRC, original) && DocIs(doc, expected);
    const bool savedUnprotected = doc.Save(TRUE) != FALSE;
    const bool intact = DocIs(doc, expected);
    const bool modified = doc.IsModified() != FALSE;
    UnmapViewOfFile(view);
    CloseHandle(mapping);
    reader.Close();
    CHECK(!saved && untouched);
    CHECK(!savedUnprotected);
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
static bool RandomEdits(BOOL clearUndo, unsigned seed, UINT64 limit = 0)
{
    std::mt19937 random(seed);
    Bytes model = Pattern(random() % 3000);
    CHECK(WriteAll(SRC, model));
    DeleteFileW(DST);
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    CHECK(doc.Open(SRC));
    doc.SetHistoryLimit(limit);
    LPCWSTR current = SRC;
    Bytes savedModel = model;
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
            CHECK(op == 11 ? doc.SaveAs(current) : doc.Save(random() & 1));
            CHECK(!doc.IsModified() && FileIs(current, model) && !Exists(JOURNAL));
            if(clearUndo) { undo.clear(); redo.clear(); }
            savedModel = model;
        }
        if(limit)
        {
            // Only the oldest entries may be missing, or all of them after a save.
            CHECK(doc.GetUndoCount() <= undo.size() && (op >= 7 || doc.GetUndoCount() > 0));
            undo.erase(undo.begin(), undo.end() - doc.GetUndoCount());
            CHECK(doc.GetRedoCount() == redo.size() || (op >= 10 && !doc.GetRedoCount() && undo.empty()));
            redo.resize(doc.GetRedoCount());
            CHECK(op >= 7 && op < 10 || undo.size() < 2 || !redo.empty() || doc.GetHistoryMemory() <= limit);
        }
        CHECK(doc.IsModified() || model == savedModel);
        CHECK(DocIs(doc, model));
    }
    doc.Close();
    CHECK(doc.GetHistoryMemory() == 0); // Everything was counted and released.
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

static bool EditLength(CSuperFileCon& doc, Bytes& data, int kind);
static int CrashChild(int step, int kind)
{
    CSuperFileCon doc;
    Bytes data = Pattern(200000);
    g_crashStep = step;
    g_savePoint = CrashAt;
    if(doc.Open(SRC) && (kind < 0 ? EditTwice(doc, data) : EditLength(doc, data, kind)))doc.Save();
    return 1;
}

static bool RunCrashChild(int step, int kind = -1)
{
    WCHAR exe[MAX_PATH], command[MAX_PATH + 40];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    swprintf_s(command, L"\"%s\" crash-child %d %d", exe, step, kind);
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
    CHECK(!doc.Save() && !doc.IsProtectionFailed());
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
    CHECK(!doc.Save() && doc.IsProtectionFailed());
    CHECK(FileIs(SRC, original) && FileIs(JOURNAL, foreign) && doc.IsModified() && DocIs(doc, expected));
    CHECK(!doc.SaveAs(L"missing-folder\\x.tmp") && !doc.IsProtectionFailed());
    CHECK(doc.Save(TRUE) && !doc.IsModified() && FileIs(SRC, expected) && FileIs(JOURNAL, foreign));
    CHECK(doc.Undo() && doc.Undo() && DocIs(doc, original));
    return true;
}

enum { GROW, SHRINK, INSERT };
// GROW overwrites the last bytes and appends, SHRINK overwrites and removes the
// end, INSERT moves data.
static bool EditLength(CSuperFileCon& doc, Bytes& data, int kind)
{
    Bytes fill(3000, 0xC3);
    if(kind == INSERT)
    {
        CHECK(doc.Insert(fill.data(), 500, fill.size()));
        data.insert(data.begin() + 500, fill.begin(), fill.end());
        return true;
    }
    const size_t at = kind == GROW ? data.size() - 1000 : 2000;
    CHECK(doc.Write(fill.data(), at, 1000));
    std::copy(fill.begin(), fill.begin() + 1000, data.begin() + at);
    if(kind == GROW)
    {
        CHECK(doc.Insert(fill.data(), data.size(), fill.size()));
        data.insert(data.end(), fill.begin(), fill.end());
    }
    else
    {
        CHECK(doc.Delete(data.size() - 7000, 7000));
        data.resize(data.size() - 7000);
    }
    return true;
}

static bool LengthCrash()
{
    const Bytes original = Pattern(200000);
    for(int kind : { GROW, SHRINK })
    {
        Bytes expected = original;
        {
            CSuperFileCon doc;
            CHECK(WriteAll(SRC, original) && doc.Open(SRC) && EditLength(doc, expected, kind));
        }
        for(int step = 1; step <= 4; step++)
        {
            CHECK(WriteAll(SRC, original) && RunCrashChild(step, kind));
            const bool complete = kind == SHRINK && step == 4;
            if(step == 4)CHECK(FileIs(SRC, expected));
            CHECK((CSuperFileCon::HasInterruptedSave(SRC) != FALSE) == (step > 1 && !complete));
            if(step == 1 || complete)continue;
            CHECK(CSuperFileCon::RestoreInterruptedSave(SRC) && FileIs(SRC, original) && !Exists(JOURNAL));
        }
        DeleteFileW(JOURNAL);
    }
    Bytes expected = original;
    CHECK(WriteAll(SRC, original));
    {
        CSuperFileCon doc;
        CHECK(doc.Open(SRC) && EditLength(doc, expected, INSERT));
    }
    for(int step = 5; step <= 7; step++)
    {
        CHECK(WriteAll(SRC, original) && RunCrashChild(step, INSERT));
        CHECK(FileIs(SRC, step == 7 ? expected : original));
        CHECK(!CSuperFileCon::HasInterruptedSave(SRC));
    }
    CHECK(DeleteTemps() == 2);
    return true;
}

static HANDLE g_holder = INVALID_HANDLE_VALUE;
static int g_holdStep;
// Another program opens the file while no writable handle protects it.
static void HoldAt(int step)
{
    if(step == g_holdStep && g_holder == INVALID_HANDLE_VALUE)
        g_holder = CreateFileW(SRC, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

static bool ReplaceFailure(BOOL clearUndo)
{
    const Bytes original = Pattern(200000);
    Bytes expected = original;
    CHECK(WriteAll(SRC, original));
    const int files = CountFiles();
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    CHECK(doc.Open(SRC) && EditLength(doc, expected, INSERT));

    // No space for a second file.
    CHECK(InsertTooLarge(doc));
    CHECK(!doc.Save() && doc.IsProtectionFailed() && !doc.Save(TRUE));
    CHECK(FileIs(SRC, original) && CountFiles() == files && doc.GetUndoCount() == 2);
    CHECK(doc.Undo() && DocIs(doc, expected));

    // Neither the replacement nor opening the old file again succeeds.
    g_savePoint = HoldAt;
    g_holdStep = 6;
    CHECK(!doc.Save() && g_holder != INVALID_HANDLE_VALUE && !doc.IsProtectionFailed());
    CHECK(FileIs(SRC, original) && CountFiles() == files && doc.IsModified() && DocIs(doc, expected));
    CHECK(!doc.Save() && DocIs(doc, expected) && CountFiles() == files);
    CloseHandle(g_holder);
    g_holder = INVALID_HANDLE_VALUE;
    g_savePoint = NULL;
    CHECK(doc.Save() && !doc.IsModified() && FileIs(SRC, expected) && DocIs(doc, expected) && CountFiles() == files);

    // The file is replaced, but the new file cannot be opened.
    const Bytes saved = expected;
    CHECK(EditLength(doc, expected, INSERT));
    g_savePoint = HoldAt;
    g_holdStep = 7;
    CHECK(doc.Save() && g_holder != INVALID_HANDLE_VALUE && !doc.IsModified());
    g_savePoint = NULL;
    CHECK(FileIs(SRC, expected) && DocIs(doc, expected));
    CloseHandle(g_holder);
    g_holder = INVALID_HANDLE_VALUE;
    Bytes more = expected;
    CHECK(EditTwice(doc, more) && doc.Save() && FileIs(SRC, more) && DocIs(doc, more) && CountFiles() == files);
    if(!clearUndo)
    {
        CHECK(doc.Undo() && doc.Undo() && DocIs(doc, expected) && doc.Undo() && DocIs(doc, saved));
        CHECK(doc.Undo() && DocIs(doc, original) && doc.Save() && FileIs(SRC, original));
    }
    return true;
}

static bool ReplaceKeepsFile()
{
    const Bytes original = Pattern(200000);
    Bytes expected = original;
    CHECK(WriteAll(SRC, original) && WriteAll(L"bz-save-src.tmp:stream", Pattern(10)));
    CHECK(SetFileAttributesW(SRC, FILE_ATTRIBUTE_HIDDEN));
    {
        CSuperFileCon doc;
        CHECK(doc.Open(SRC) && EditLength(doc, expected, INSERT) && doc.Save());
    }
    const DWORD attributes = GetFileAttributesW(SRC);
    SetFileAttributesW(SRC, FILE_ATTRIBUTE_NORMAL);
    CHECK((attributes & FILE_ATTRIBUTE_HIDDEN) && FileIs(L"bz-save-src.tmp:stream", Pattern(10)) && FileIs(SRC, expected));

    // Both names of a hard-linked file must keep the same content.
    DeleteFileW(DST);
    CHECK(WriteAll(SRC, original) && CreateHardLinkW(DST, SRC, NULL));
    CSuperFileCon doc;
    expected = original;
    CHECK(doc.Open(SRC) && EditLength(doc, expected, INSERT));
    CHECK(!doc.Save() && doc.IsProtectionFailed() && FileIs(DST, original));
    CHECK(doc.Save(TRUE) && FileIs(DST, expected) && FileIs(SRC, expected));
    return true;
}

// Checks the reported values and cancels at a given call.
class Progress : public ISaveProgress
{
public:
    int calls = 0, cancelAt = 0;
    bool valid = true, locked = false;
    UINT64 last = 0, end = 0;
    virtual BOOL OnSaveProgress(UINT64 done, UINT64 total, BOOL canCancel)
    {
        valid = valid && done >= last && done <= total && (!locked || !canCancel);
        last = done;
        end = total;
        locked = !canCancel;
        return ++calls != cancelAt;
    }
    bool Complete() const { return valid && calls > 0 && last == end; }
};

static bool Cancel(BOOL clearUndo)
{
    const Bytes original = Pattern(20000000);
    CHECK(WriteAll(SRC, original));
    DeleteFileW(DST);
    const int files = CountFiles();
    for(int kind = 0; kind < 3; kind++) // journal, replacement, Save As
    {
        CSuperFileCon doc;
        doc.SetClearUndoRedoWhenSave(clearUndo);
        Bytes expected = original;
        CHECK(WriteAll(SRC, original) && doc.Open(SRC));
        if(kind == 0)
        {
            const Bytes fill(18000000, 0x77);
            CHECK(doc.Write((void*)fill.data(), 1000, fill.size()));
            std::copy(fill.begin(), fill.end(), expected.begin() + 1000);
        }
        else CHECK(EditLength(doc, expected, INSERT));
        for(int at = 1; at <= 3; at++)
        {
            Progress progress;
            progress.cancelAt = at;
            doc.SetSaveProgress(&progress);
            CHECK(!(kind == 2 ? doc.SaveAs(DST) : doc.Save()));
            CHECK(doc.IsSaveCanceled() && !doc.IsProtectionFailed() && progress.calls == at && progress.valid);
            CHECK(FileIs(SRC, original) && CountFiles() == files && doc.IsModified() && doc.GetUndoCount() == 1 && DocIs(doc, expected));
        }
        Progress progress;
        doc.SetSaveProgress(&progress);
        CHECK(kind == 2 ? doc.SaveAs(DST) : doc.Save());
        CHECK(progress.Complete() && !doc.IsSaveCanceled() && !doc.IsModified());
        CHECK(FileIs(kind == 2 ? DST : SRC, expected) && DocIs(doc, expected));
    }
    // Without protection there is progress, but a cancel request has no effect.
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(clearUndo);
    Bytes expected = original;
    CHECK(WriteAll(SRC, original) && doc.Open(SRC) && EditLength(doc, expected, INSERT));
    Progress progress;
    progress.cancelAt = 2;
    doc.SetSaveProgress(&progress);
    CHECK(doc.Save(TRUE) && progress.Complete() && progress.calls > 2 && !doc.IsSaveCanceled() && FileIs(SRC, expected));
    return true;
}

static HANDLE g_lock = INVALID_HANDLE_VALUE;

static void LockAfterReplace(int step)
{
    if(step == 7)g_lock = CreateFileW(SRC, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
}

// Hidden entries stay when the new file cannot be opened after a replacement.
// Dropping them must not lose a saved state that is not among them.
static bool HistoryLimitDetached()
{
    const Bytes original = Pattern(300000);
    CHECK(WriteAll(SRC, original));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(FALSE);
    CHECK(doc.Open(SRC));
    const Bytes fill(20000, 0x66);
    CHECK(doc.Write((void*)fill.data(), 0, fill.size()) && doc.Write((void*)fill.data(), 50000, fill.size()));
    CHECK(doc.Save() && doc.Undo() && doc.Insert((LPBYTE)fill.data(), 100, fill.size()) && doc.IsModified());
    g_savePoint = LockAfterReplace;
    const BOOL saved = doc.Save();
    g_savePoint = NULL;
    CHECK(g_lock != INVALID_HANDLE_VALUE);
    CloseHandle(g_lock);
    CHECK(saved && !doc.IsModified());
    doc.SetHistoryLimit(1000);
    CHECK(!doc.IsModified() && doc.GetUndoCount() == 1);
    CHECK(doc.Undo() && doc.IsModified() && doc.Redo() && !doc.IsModified());
    return true;
}

static bool HistoryLimit()
{
    const Bytes original = Pattern(3000000);
    CHECK(WriteAll(SRC, original));
    CSuperFileCon doc;
    doc.SetClearUndoRedoWhenSave(FALSE);
    CHECK(doc.Open(SRC));
    doc.SetHistoryLimit(100000);
    std::vector<Bytes> states(1, original);
    // Overwriting the same place turns the data of each edit into history.
    for(int i = 0; i < 50; i++)
    {
        const Bytes fill(10000, (BYTE)(i + 1));
        CHECK(doc.Write((void*)fill.data(), 5000, fill.size()));
        states.push_back(states.back());
        std::copy(fill.begin(), fill.end(), states.back().begin() + 5000);
        CHECK(doc.GetHistoryMemory() <= 100000);
    }
    const size_t kept = doc.GetUndoCount();
    CHECK(kept >= 7 && kept < 12);
    for(size_t i = 1; i <= kept; i++)CHECK(doc.Undo() && DocIs(doc, states[50 - i]));
    // The saved state is out of reach, so this must still count as modified.
    CHECK(!doc.Undo() && doc.IsModified());
    for(size_t i = kept; i-- > 0; )CHECK(doc.Redo() && DocIs(doc, states[50 - i]));
    CHECK(!doc.Redo() && doc.Save() && !doc.IsModified() && doc.Undo() && doc.IsModified() && doc.Redo() && !doc.IsModified());

    // Data that is still in the document is not history.
    doc.Close();
    CHECK(doc.Open(SRC));
    const Bytes large(1000000, 0x55);
    CHECK(doc.Insert((LPBYTE)large.data(), 0, large.size()));
    BYTE one = 1;
    for(int i = 0; i < 20; i++)CHECK(doc.Write(&one, 2000000 + i * 2, 1));
    CHECK(doc.GetUndoCount() == 21);
    // Deleting it makes it history. The latest edit is kept even above the limit.
    Bytes before((size_t)doc.GetSize());
    CHECK(doc.Read(before.data(), 0, before.size()));
    CHECK(doc.Delete(0, large.size()) && doc.GetUndoCount() == 1 && doc.GetHistoryMemory() > 100000);
    CHECK(doc.Undo() && DocIs(doc, before) && doc.Redo());

    doc.Close();
    // Entries hidden by an edit after undoing a save are dropped as well.
    CHECK(WriteAll(DST, original) && doc.Open(DST));
    const Bytes fill(20000, 0x66);
    for(int i = 0; i < 3; i++)CHECK(doc.Write((void*)fill.data(), i * 20000, 10000));
    CHECK(doc.Save() && doc.Undo() && doc.Undo());
    Bytes expected((size_t)doc.GetSize());
    CHECK(doc.Read(expected.data(), 0, expected.size()));
    for(int i = 0; i < 20; i++)
    {
        CHECK(doc.Write((void*)fill.data(), 500000, fill.size()) && doc.IsModified());
        CHECK(doc.GetUndoCount() < 2 || doc.GetHistoryMemory() <= 100000);
    }
    std::copy(fill.begin(), fill.end(), expected.begin() + 500000);
    CHECK(DocIs(doc, expected));
    while(doc.Undo())CHECK(doc.IsModified());

    doc.Close();
    // A save does not load deleted data above the limit, but keeps newer edits.
    CHECK(WriteAll(SRC, original) && doc.Open(SRC));
    CHECK(doc.Delete(1000, 1000000) && doc.Write(&one, 0, 1) && doc.Write(&one, 1, 1));
    CHECK(doc.Save() && doc.GetUndoCount() == 2 && doc.GetHistoryMemory() <= 100000 && !doc.IsModified());
    expected = original;
    expected.erase(expected.begin() + 1000, expected.begin() + 1001000);
    CHECK(doc.Undo() && doc.Undo() && DocIs(doc, expected) && !doc.Undo());
    // Without a limit everything can be undone.
    doc.Close();
    CHECK(WriteAll(SRC, original) && doc.Open(SRC));
    doc.SetHistoryLimit(0);
    CHECK(doc.Delete(1000, 1000000) && doc.Write(&one, 0, 1) && doc.Save() && doc.Undo() && doc.Undo() && DocIs(doc, original));
    doc.Close();
    CHECK(doc.GetHistoryMemory() == 0);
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
    if(argc == 4 && !wcscmp(argv[1], L"crash-child"))return CrashChild(_wtoi(argv[2]), _wtoi(argv[3]));
    DeleteFileW(JOURNAL); // from an earlier failed run
    DeleteTemps();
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
    else if(name == L"length-crash")ok = LengthCrash();
    else if(name == L"replace-fail")ok = ReplaceFailure(TRUE);
    else if(name == L"replace-fail-undo")ok = ReplaceFailure(FALSE);
    else if(name == L"replace-keep")ok = ReplaceKeepsFile();
    else if(name == L"cancel")ok = Cancel(TRUE);
    else if(name == L"cancel-undo")ok = Cancel(FALSE);
    else if(name == L"history")ok = HistoryLimit() && HistoryLimitDetached();
    else if(name == L"untitled")ok = Untitled();
    else if(name.compare(0, 7, L"random-") == 0) // one of four independent parts
    {
        ok = true;
        for(unsigned seed = _wtoi(name.c_str() + 7) * 10, end = seed + 10; ok && seed < end; seed++)
        {
            ok = RandomEdits(seed & 1, seed) && RandomEdits(seed % 5 == 0, seed + 1000, 1500 + seed * 100);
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
