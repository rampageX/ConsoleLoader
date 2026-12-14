// Native regression checks for per-shortcut compact mode.
#define wWinMain ConsoleLoaderEntryNotUsedByTest
#include "../ConsoleLoader.cpp"
#undef wWinMain
#include <cstdio>
#include <initializer_list>
#include <stdexcept>

static void Require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

static DisplayOptions Parse(std::initializer_list<const wchar_t*> cmdline)
{
    std::vector<LPWSTR> argv;
    for (const wchar_t* argument : cmdline)
        argv.push_back(const_cast<LPWSTR>(argument));
    return ParseDisplayOptions(static_cast<int>(argv.size()), argv.data());
}

static void CheckCompactOptions()
{
    const auto basic = Parse({L"ConsoleLoader.exe", L"C:\\Scripts\\file.cmd",
                              L"500x100", L"--compact"});
    Require(basic.compact && basic.width == 500 && basic.height == 100 &&
            basic.sizeIndex == 2 && basic.compactIndex == 3,
            "500x100 --compact not recognized");

    const auto previousFailure = Parse({L"ConsoleLoader.exe", L"file.cmd",
                                        L"553x111", L"--compact", L"input.mp4"});
    Require(previousFailure.compact && previousFailure.width == 553 &&
            previousFailure.height == 111 &&
            previousFailure.sizeIndex == 2 && previousFailure.compactIndex == 3,
            "553x111 --compact in SendTo position was not recognized");

    const auto last = Parse({L"ConsoleLoader.exe", L"tool.exe", L"-v", L"input.mkv",
                             L"500x100", L"--compact"});
    Require(last.compact && last.sizeIndex == 4 && last.compactIndex == 5,
            "final size --compact pair not recognized");

    const auto minimum = Parse({L"ConsoleLoader.exe", L"tool.exe", L"320x80", L"--compact"});
    Require(minimum.compact && minimum.width == 320 && minimum.height == 80,
            "compact minimum size rejected");

    const auto invalid = Parse({L"ConsoleLoader.exe", L"file.cmd", L"500x79", L"--compact"});
    Require(invalid.invalidCompactSize && !invalid.compact, "invalid compact height was accepted");

    const auto legacy = Parse({L"ConsoleLoader.exe", L"file.cmd", L"640x480"});
    Require(!legacy.compact && legacy.sizeIndex == 2 &&
            legacy.width == 640 && legacy.height == 480,
            "legacy dimensions broken");

    const auto sendTo = Parse({L"ConsoleLoader.exe", L"tool.exe", L"650x400", L"input.mp4"});
    Require(!sendTo.compact && sendTo.sizeIndex == 2 &&
            sendTo.width == 650 && sendTo.height == 400,
            "legacy SendTo dimensions broken");

    const auto normalSmall = Parse({L"ConsoleLoader.exe", L"file.cmd", L"500x100"});
    Require(!normalSmall.compact && normalSmall.sizeIndex == -1,
            "compact dimensions accidentally enabled for ordinary window");

    const auto passthrough = Parse({L"ConsoleLoader.exe", L"tool.exe", L"--compact"});
    Require(!passthrough.compact && passthrough.compactIndex == -1 &&
            passthrough.sizeIndex == -1, "program's own compact option was consumed");

    const auto initial = Parse({L"ConsoleLoader.exe", L"file.cmd"});
    Require(!initial.compact && initial.width == 1280 && initial.height == 720,
            "default dimensions changed");

    Require(MainWindowStyle(false) == WS_OVERLAPPEDWINDOW, "legacy window style changed");
    const DWORD compact = MainWindowStyle(true);
    Require((compact & WS_POPUP) != 0 && (compact & WS_CAPTION) == 0 &&
            (compact & WS_THICKFRAME) != 0 && (compact & WS_SYSMENU) != 0,
            "compact style still has caption or lost native resize/system menu");
    puts("PASS: compact syntax, dimensions, SendTo position and legacy options");
}

static void CheckCompactWindowMessages()
{
    HWND test = CreateWindowExW(0, L"STATIC", L"", WS_POPUP,
                                 100, 100, 500, 100, nullptr, nullptr,
                                 GetModuleHandleW(nullptr), nullptr);
    Require(test != nullptr, "could not create hit-test fixture");
    g_compactMode = true;
    g_hWnd = test;

    Require(WndProc(test, WM_NCCALCSIZE, TRUE, 0) == 0,
            "compact nonclient space not removed");
    Require(WndProc(test, WM_NCHITTEST, 0, MAKELPARAM(350, 110)) == HTCAPTION,
            "top compact strip is not draggable");
    Require(WndProc(test, WM_NCHITTEST, 0, MAKELPARAM(101, 101)) == HTTOPLEFT,
            "compact top-left corner cannot resize");
    Require(WndProc(test, WM_NCHITTEST, 0, MAKELPARAM(598, 198)) == HTBOTTOMRIGHT,
            "compact bottom-right corner cannot resize");
    Require(WndProc(test, WM_NCHITTEST, 0, MAKELPARAM(350, 150)) == HTCLIENT,
            "compact editor region is not interactive");

    MINMAXINFO track{};
    Require(WndProc(test, WM_GETMINMAXINFO, 0, reinterpret_cast<LPARAM>(&track)) == 0 &&
            track.ptMinTrackSize.x == 320 && track.ptMinTrackSize.y == 80,
            "compact resize minimum dimensions wrong");

    // Both the main window and the focused RichEdit forward Esc to WM_CLOSE.
    Require(WndProc(test, WM_KEYDOWN, VK_ESCAPE, 0) == 0,
            "Esc was not handled by the compact main window");
    MSG msg{};
    Require(PeekMessageW(&msg, test, WM_CLOSE, WM_CLOSE, PM_REMOVE) != FALSE,
            "Esc on main window failed to post close");
    Require(EditSubclassProc(test, WM_KEYDOWN, VK_ESCAPE, 0) == 0,
            "Esc was not handled by compact editor");
    Require(PeekMessageW(&msg, test, WM_CLOSE, WM_CLOSE, PM_REMOVE) != FALSE,
            "Esc on editor failed to post close");

    g_compactMode = false;
    g_hWnd = nullptr;
    DestroyWindow(test);
    puts("PASS: borderless layout, drag, resizing and Esc close");
}

int wmain()
{
    try
    {
        CheckCompactOptions();
        CheckCompactWindowMessages();
        return 0;
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
