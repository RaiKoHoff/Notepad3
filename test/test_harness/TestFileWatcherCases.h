static WIN32_FILE_ATTRIBUTE_DATA Snapshot(DWORD size) {
    WIN32_FILE_ATTRIBUTE_DATA snapshot = {};
    snapshot.nFileSizeLow = size;
    return snapshot;
}

static DWORD fileSize;
static bool fileExists = true;
static DWORD queryError;
static bool registrationFails;
static bool rearmFails;
static bool waitFails;
static bool changeOnPoll;
static DWORD firstTimeout;
static bool replaceBaselineDuringProbe;
static unsigned queries;
static unsigned attempts;
static UINT postedMessage;
static WPARAM postedGeneration;
static LPARAM postedVersion;
static unsigned failedPosts;
static unsigned waits;
static HANDLE observedCancel;
static HANDLE queryStarted;
static HANDLE releaseQuery;
static UINT timerInterval;
static bool failThreadStart;
static void* startedRun;
static int diagnostics;
static int eventCalls;
static int failEventAt;
static HANDLE createdEvents[2];
static LPCWSTR expectedDirectory = L"directory";

static uintptr_t TestBeginThread(void*, unsigned, unsigned (__stdcall*)(void*), void* run, unsigned, unsigned*) {
    if (failThreadStart) { return 0; }
    startedRun = run;
    return reinterpret_cast<uintptr_t>(CreateEventW(NULL, FALSE, FALSE, NULL));
}

static HANDLE TestCreateEvent(LPSECURITY_ATTRIBUTES attributes, BOOL manual, BOOL initial, LPCWSTR name) {
    ++eventCalls;
    if (failEventAt && eventCalls == failEventAt) { return NULL; }
    HANDLE const event = CreateEventW(attributes, manual, initial, name);
    if (eventCalls <= 2) { createdEvents[eventCalls - 1] = event; }
    return event;
}

static void DiagLog(const wchar_t*, ...) { ++diagnostics; }
static void FatalTerminateHandler() noexcept {}
static int resets, installs, uninstalls, commands, saveNeeded;
static void ResetFileObservationData(bool) { ++resets; }
static void InstallFileWatching(bool install) { ++(install ? installs : uninstalls); }
static void PostWMCommand(HWND, int command) { if (command == IDM_VIEW_CHASING_DOCTAIL) { ++commands; } }
static bool IsYesOkay(LONG answer) { return answer == IDYES; }
static LONG InfoBoxLng(UINT, LPCWSTR, UINT) { return IDNO; }
static bool FileSave(int) { return true; }
static void SetSaveNeeded(bool) { ++saveNeeded; }

static DWORD TestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    ++queries;
    DWORD const size = fileSize;
    if (replaceBaselineDuringProbe) {
        replaceBaselineDuringProbe = false;
        fileSize = 20;
        auto const baseline = Snapshot(20);
        SetFileObservationData(true, &baseline);
    }
    if (queryStarted) {
        assert(wcscmp(path, L"owned") == 0);
        SetEvent(queryStarted);
        assert(WaitForSingleObject(releaseQuery, 5000) == WAIT_OBJECT_0);
        assert(wcscmp(path, L"owned") == 0);
    }
    *data = Snapshot(size);
    if (queryError) { return queryError; }
    if (!fileExists) { data->dwFileAttributes = INVALID_FILE_ATTRIBUTES; }
    return ERROR_SUCCESS;
}

static HANDLE TestFindFirst(LPCWSTR path, BOOL, DWORD) {
    assert(wcscmp(path, expectedDirectory) == 0);
    return registrationFails ? INVALID_HANDLE_VALUE : CreateEvent(NULL, FALSE, rearmFails, NULL);
}
static BOOL TestFindNext(HANDLE) { return !rearmFails; }
static BOOL TestPostMessage(HWND hwnd, UINT message, WPARAM generation, LPARAM version) {
    assert(hwnd == Globals.hwndMain);
    ++attempts;
    if (failedPosts) {
        --failedPosts;
        return FALSE;
    }
    postedMessage = message;
    postedGeneration = generation;
    postedVersion = version;
    if (observedCancel) { SetEvent(observedCancel); }
    return TRUE;
}
static UINT_PTR TestSetTimer(HWND, UINT_PTR id, UINT interval, TIMERPROC) {
    timerInterval = interval;
    return id;
}
static BOOL TestKillTimer(HWND, UINT_PTR id) {
    if (id == ID_WATCHTIMER) { timerInterval = 0; }
    return TRUE;
}
#undef WaitForMultipleObjects
static DWORD TestWaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL all, DWORD timeout) {
    assert(++waits < 20);
    if (waits == 1) { firstTimeout = timeout; }
    if (waitFails) { return WAIT_FAILED; }
    if (changeOnPoll && timeout != INFINITE) {
        fileSize = 11;
        changeOnPoll = false;
    }
    return WaitForMultipleObjects(count, handles, all, timeout == INFINITE ? 250 : timeout);
}

static FileWatchRun* NewRun(bool immediate, bool periodic = false) {
    auto* const run = new FileWatchRun{};
    assert(run && !s_fileWatch.run);
    run->refs = 2;
    run->hwnd = Globals.hwndMain;
    run->file = L"owned";
    run->directory = L"directory";
    run->cancel = CreateEvent(NULL, TRUE, FALSE, NULL);
    run->baselineChanged = CreateEvent(NULL, FALSE, FALSE, NULL);
    assert(!run->file.empty() && run->cancel && run->baselineChanged);
    run->generation = s_fileWatch.generation;
    run->immediate = immediate;
    run->periodic = periodic;
    run->interval = 10;
    s_fileWatch.run = run;
    attempts = waits = 0;
    postedMessage = 0;
    return run;
}

static DWORD WINAPI RunObserver(LPVOID run) { return FileChangeObserver(run); }

static void AssertEventsClosed() {
    DWORD flags = 0;
    for (HANDLE event : createdEvents) {
        assert(!event || !GetHandleInformation(event, &flags));
    }
}

int main() {
    StopFileWatch(Globals.hwndMain);
    auto const baseline = Snapshot(10);
    fileSize = 11;
    SetFileObservationData(true, &baseline);
    replaceBaselineDuringProbe = true;
    ProbeFileWatch(L"owned", s_fileWatch.generation);
    assert(queries == 2 && !IsFileChangedFlagSet());

    // A failed query is not a deletion: it keeps the previous state either way.
    queryError = ERROR_ACCESS_DENIED;
    ProbeFileWatch(L"owned", s_fileWatch.generation);
    assert(queries == 3 && !IsFileChangedFlagSet() && !IsFileDeletedFlagSet());
    queryError = 0;
    fileExists = false;
    ProbeFileWatch(L"owned", s_fileWatch.generation);
    assert(IsFileChangedFlagSet() && IsFileDeletedFlagSet());
    fileExists = true;
    queryError = ERROR_ACCESS_DENIED;
    ProbeFileWatch(L"owned", s_fileWatch.generation);
    assert(queries == 5 && IsFileChangedFlagSet() && IsFileDeletedFlagSet());
    queryError = 0;
    auto const replaced = Snapshot(20);
    SetFileObservationData(true, &replaced);

    // A blocked probe may outlive Stop; it must not reassert discarded flags.
    fileExists = false;
    queryStarted = CreateEvent(NULL, TRUE, FALSE, NULL);
    releaseQuery = CreateEvent(NULL, TRUE, FALSE, NULL);
    auto* run = NewRun(true);
    ULONG const retired = run->generation;
    HANDLE const worker = CreateThread(NULL, 0, RunObserver, run, 0, NULL);
    assert(worker && WaitForSingleObject(queryStarted, 5000) == WAIT_OBJECT_0);
    StopFileWatch(Globals.hwndMain);
    SetFileObservationData(true, &baseline);
    assert(WaitForSingleObject(worker, 0) == WAIT_TIMEOUT);
    SetEvent(releaseQuery);
    assert(WaitForSingleObject(worker, 5000) == WAIT_OBJECT_0);
    assert(!IsFileChangedFlagSet() && !IsFileDeletedFlagSet() && !postedMessage);
    assert(IsStaleFileWatchMessage(retired, s_fileWatch.baselineVersion));
    CloseHandle(worker);
    CloseHandle(queryStarted);
    CloseHandle(releaseQuery);
    queryStarted = NULL;

    // The disk has diverged from the loaded snapshot before registration.
    // Reject the first wakeup and retry with no directory event.
    fileExists = true;
    fileSize = 11;
    run = NewRun(true);
    observedCancel = run->cancel;
    failedPosts = 1;
    assert(FileChangeObserver(run) == 0);
    assert(attempts == 2 && firstTimeout == 100 && postedMessage == WM_FILECHANGEDNOTIFY);
    assert(!IsStaleFileWatchMessage(postedGeneration, postedVersion));
    assert(!IsFileChangedFlagSet());
    StopFileWatch(Globals.hwndMain);
    assert(IsStaleFileWatchMessage(postedGeneration, postedVersion));

    // A file already missing when the watcher starts is still observed.
    SetFileObservationData(true, &baseline);
    fileExists = false;
    run = NewRun(true);
    observedCancel = run->cancel;
    assert(FileChangeObserver(run) == 0);
    assert(postedMessage == WM_FILECHANGEDNOTIFY && IsFileDeletedFlagSet());
    StopFileWatch(Globals.hwndMain);
    fileExists = true;

    // BOTH and registration/rearm failure still poll on the worker.
    for (int mode = 0; mode < 3; ++mode) {
        registrationFails = mode == 1;
        rearmFails = mode == 2;
        changeOnPoll = true;
        fileSize = 10;
        SetFileObservationData(true, &baseline);
        run = NewRun(false, mode == 0);
        observedCancel = run->cancel;
        assert(FileChangeObserver(run) == 0);
        assert(postedMessage == WM_FILECHANGEDNOTIFY && timerInterval == 0);
        StopFileWatch(Globals.hwndMain);
    }
    registrationFails = rearmFails = false;

    // A wait failure hands off to the UI only after its wakeup is queued.
    fileSize = 10;
    SetFileObservationData(true, &baseline);
    run = NewRun(true);
    observedCancel = run->cancel;
    waitFails = true;
    failedPosts = 1;
    assert(FileChangeObserver(run) == 1);
    assert(attempts == 2 && firstTimeout == INFINITE && postedMessage == WM_FILEWATCHFAILED);
    HandleFileWatchFailure(postedGeneration - 1, 0);
    assert(timerInterval == 0);
    HandleFileWatchFailure(postedGeneration, 0);
    assert(timerInterval == 500 && !s_fileWatch.run);
    StopFileWatch(Globals.hwndMain);

    // Startup owns its file and directory independently of the caller.
    waitFails = false;
    wchar_t currentPath[] = L"C:\\long-watcher-directory-name\\owned";
    Paths.CurrentFile = currentPath;
    FileWatching.FileCheckInterval = 10;
    eventCalls = 0;
    assert(StartFileWatch());
    run = s_fileWatch.run;
    assert(run && startedRun == run && run->refs == 2);
    Paths.CurrentFile[3] = L'X';
    assert(run->file == L"C:\\long-watcher-directory-name\\owned");
    assert(run->directory == L"C:\\long-watcher-directory-name");
    expectedDirectory = L"C:\\long-watcher-directory-name";
    fileSize = 11;
    SetFileObservationData(true, &baseline);
    observedCancel = run->cancel;
    assert(FileChangeObserver(run) == 0);
    expectedDirectory = L"directory";
    StopFileWatch(Globals.hwndMain);
    AssertEventsClosed();
    Paths.CurrentFile[3] = L'l';

    // Run allocation, event, file preparation and thread failures clean up fully.
    failNewKind = 1;
    failNewAt = 1;
    assert(!StartFileWatch() && !s_fileWatch.run && failNewAt == 0);
    for (int failure = 1; failure <= 2; ++failure) {
        eventCalls = 0;
        createdEvents[0] = createdEvents[1] = NULL;
        failEventAt = failure;
        assert(!StartFileWatch() && !s_fileWatch.run);
        AssertEventsClosed();
    }
    failEventAt = 0;
    for (int failure = 0; failure < 2; ++failure) {
        eventCalls = 0;
        createdEvents[0] = createdEvents[1] = NULL;
        failNewKind = failure + 1;
        failNewAt = 2;
        int const before = diagnostics;
        assert(!StartFileWatch() && !s_fileWatch.run);
        assert(!failNewAt && diagnostics == before + 1);
        AssertEventsClosed();
    }
    Paths.CurrentFile = L"";
    eventCalls = 0;
    assert(!StartFileWatch() && !s_fileWatch.run);
    AssertEventsClosed();
    Paths.CurrentFile = currentPath;
    eventCalls = 0;
    failThreadStart = true;
    assert(!StartFileWatch() && !s_fileWatch.run);
    AssertEventsClosed();
    failThreadStart = false;

    // An unallocatable directory falls back to worker polling.
    for (int failure = 0; failure < 2; ++failure) {
        eventCalls = waits = attempts = 0;
        postedMessage = 0;
        failNewKind = failure + 1;
        failNewAt = 3;
        int const before = diagnostics;
        assert(StartFileWatch());
        run = s_fileWatch.run;
        assert(run && run->directory.empty() && !failNewAt);
        assert(diagnostics == before + 1);
        fileSize = 10;
        SetFileObservationData(true, &baseline);
        changeOnPoll = true;
        observedCancel = run->cancel;
        assert(FileChangeObserver(run) == 0);
        assert(attempts == 1 && postedMessage == WM_FILECHANGEDNOTIFY);
        StopFileWatch(Globals.hwndMain);
        AssertEventsClosed();
    }

    // The timers read a failed query as unknown: no deletion handling, and log rotation keeps retrying.
    fileExists = true;
    queryError = ERROR_ACCESS_DENIED;
    int diagnosticsBefore = diagnostics;
    postedMessage = 0;
    AtomicSaveTimerProc(Globals.hwndMain, 0, ID_ATOMICSAVETIMER, 0);
    assert(diagnostics == diagnosticsBefore + 1 && uninstalls == 0 && saveNeeded == 0 && resets == 0 && postedMessage == 0);
    diagnosticsBefore = diagnostics;
    for (int retry = 1; retry < LOG_ROTATE_MAX_RETRIES; ++retry) {
        LogRotateTimerProc(Globals.hwndMain, 0, ID_LOGROTATETIMER, 0);
    }
    assert(diagnostics == diagnosticsBefore + LOG_ROTATE_MAX_RETRIES - 1 && installs == 0 && commands == 0);
    LogRotateTimerProc(Globals.hwndMain, 0, ID_LOGROTATETIMER, 0);
    assert(commands == 1 && FileWatching.LogRotateRetryCount == 0);
    queryError = 0;
    LogRotateTimerProc(Globals.hwndMain, 0, ID_LOGROTATETIMER, 0);
    assert(installs == 1 && resets == 1 && postedMessage == WM_FILECHANGEDNOTIFY);
    postedMessage = 0;
    AtomicSaveTimerProc(Globals.hwndMain, 0, ID_ATOMICSAVETIMER, 0);
    assert(resets == 2 && postedMessage == WM_FILECHANGEDNOTIFY && uninstalls == 0);
    fileExists = false;
    AtomicSaveTimerProc(Globals.hwndMain, 0, ID_ATOMICSAVETIMER, 0);
    assert(uninstalls == 1 && saveNeeded == 1);
    fileExists = true;

    puts("File watcher tests passed");
    return 0;
}
