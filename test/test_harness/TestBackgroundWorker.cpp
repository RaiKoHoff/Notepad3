#include <cstdio>
#include <cstdlib>
#include <cwchar>

extern "C" {
#include "Helpers.h"
void TestFailNextNew(void);
bool TestWaitFailure(void (*cancel)(void*), void* worker);
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

struct WorkerContext {
    BackgroundWorker* worker;
    HANDLE started;
    HANDLE delay;
    DWORD waitResult;
    bool pathValidAfterCancel;
};

static unsigned int __stdcall WaitForCancellation(void* parameter)
{
    auto* context = static_cast<WorkerContext*>(parameter);
    SetEvent(context->started);
    context->waitResult = WaitForSingleObject(context->worker->eventCancel, 5000);
    if (context->delay && WaitForSingleObject(context->delay, 10000) != WAIT_OBJECT_0) std::abort();
    context->pathValidAfterCancel = context->worker->filePath == L"C:\\worker\\file.txt";
    return 0;
}

static unsigned int __stdcall UnexpectedSecondStart(void*)
{
    std::abort();
}

static void CancelWorker(void* worker)
{
    BackgroundWorker_Cancel(static_cast<BackgroundWorker*>(worker));
}

extern "C" int TestBackgroundWorker(void)
{
    BackgroundWorker worker;
    WorkerContext context{ &worker, CreateEventW(NULL, TRUE, FALSE, NULL), NULL, WAIT_FAILED, false };
    CHECK(context.started);
    if (!context.started) return 1;
    WCHAR input[] = L"C:\\worker\\file.txt";
    BackgroundWorker_Init(&worker, NULL, input);
    CHECK(BackgroundWorker_Continue(&worker));
    input[0] = L'D';
    CHECK(worker.filePath == L"C:\\worker\\file.txt");
    BackgroundWorker_Init(&worker, NULL, L"ignored");
    CHECK(worker.filePath == L"C:\\worker\\file.txt");
    BackgroundWorker_Start(&worker, WaitForCancellation, &context);
    CHECK(WaitForSingleObject(context.started, 5000) == WAIT_OBJECT_0);
    HANDLE const firstThread = worker.workerThread;
    BackgroundWorker_Start(&worker, UnexpectedSecondStart, NULL);
    CHECK(worker.workerThread == firstThread);
    BackgroundWorker_Cancel(&worker);
    CHECK(context.waitResult == WAIT_OBJECT_0 && context.pathValidAfterCancel);
    CHECK(!BackgroundWorker_Continue(&worker));

    CHECK(ResetEvent(context.started));
    context.delay = CreateEventW(NULL, TRUE, FALSE, NULL);
    CHECK(context.delay != NULL);
    if (!context.delay) return 1;
    BackgroundWorker_Start(&worker, WaitForCancellation, &context);
    CHECK(WaitForSingleObject(context.started, 5000) == WAIT_OBJECT_0);
    HANDLE const thread = worker.workerThread;
    CHECK(TestWaitFailure(CancelWorker, &worker));
    CHECK(worker.workerThread == thread);
    CHECK(SetEvent(context.delay));
    BackgroundWorker_Cancel(&worker);
    CloseHandle(context.delay);
    context.delay = NULL;

    CHECK(ResetEvent(context.started));
    context.waitResult = WAIT_FAILED;
    context.pathValidAfterCancel = false;
    BackgroundWorker_Start(&worker, WaitForCancellation, &context);
    CHECK(WaitForSingleObject(context.started, 5000) == WAIT_OBJECT_0);
    BackgroundWorker_Destroy(&worker);
    CHECK(context.waitResult == WAIT_OBJECT_0 && context.pathValidAfterCancel);
    CHECK(worker.filePath.empty());
    CloseHandle(context.started);

    BackgroundWorker_Init(&worker, NULL, NULL);
    CHECK(BackgroundWorker_Continue(&worker) && worker.filePath.empty());
    BackgroundWorker_Destroy(&worker);
    WCHAR largePath[256];
    wmemset(largePath, L'x', 255);
    largePath[255] = L'\0';
    TestFailNextNew();
    BackgroundWorker_Init(&worker, NULL, largePath);
    CHECK(!BackgroundWorker_Continue(&worker) && worker.filePath.empty());
    CHECK(!IS_VALID_HANDLE(worker.eventCancel));
    BackgroundWorker_Destroy(&worker);
    return failures;
}
