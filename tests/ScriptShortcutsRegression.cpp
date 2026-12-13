// Exercise the production shortcut helpers without modifying the real SendTo
// directory or running the user's scripts.
#define wWinMain ConsoleLoaderEntryNotUsedByTest
#include "../ConsoleLoader.cpp"
#undef wWinMain
#include <stdexcept>
#include <cstdio>

static void Require(bool ok, const char* reason)
{
    if (!ok) throw std::runtime_error(reason);
}

static void MakeEmptyFile(const std::wstring& path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    Require(h != INVALID_HANDLE_VALUE, "Unable to create fixture file");
    CloseHandle(h);
}

static void WriteScriptFile(const std::wstring& path)
{
    static const char script[] = "@echo off\r\necho ICON_CHANGED_LAUNCHED> \"%~dp0icon_launch_marker.txt\"\r\n";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    Require(h != INVALID_HANDLE_VALUE, "Unable to create executable script fixture");
    DWORD count = 0;
    const bool ok = WriteFile(h, script, static_cast<DWORD>(sizeof(script) - 1),
                              &count, nullptr) && count == sizeof(script) - 1;
    CloseHandle(h);
    Require(ok, "Unable to populate executable script fixture");
}

static void LaunchShortcutAndWait(const std::wstring& shortcut, const wchar_t* arguments)
{
    SHELLEXECUTEINFOW launch{};
    launch.cbSize = sizeof(launch);
    launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    launch.lpVerb = L"open";
    launch.lpFile = shortcut.c_str();
    launch.lpParameters = arguments;
    launch.nShow = SW_SHOWNORMAL;
    Require(ShellExecuteExW(&launch) && launch.hProcess,
            "ShellExecuteEx failed to open icon-modified shortcut");
    const DWORD status = WaitForSingleObject(launch.hProcess, 15000);
    CloseHandle(launch.hProcess);
    Require(status == WAIT_OBJECT_0, "Icon-modified shortcut process did not finish");
}

static void CheckLink(const std::wstring& linkPath, const std::wstring& target,
                      const std::wstring& arguments, const std::wstring& workingDir)
{
    IShellLinkW* link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void**>(&link));
    Require(SUCCEEDED(hr), "Cannot instantiate shell link");
    IPersistFile* file = nullptr;
    hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file));
    Require(SUCCEEDED(hr), "Cannot open shell link persistence interface");
    hr = file->Load(linkPath.c_str(), STGM_READ);
    Require(SUCCEEDED(hr), "Saved .lnk cannot be loaded");

    wchar_t readPath[32768]{}, readArgs[32768]{}, readDir[32768]{};
    WIN32_FIND_DATAW find{};
    Require(SUCCEEDED(link->GetPath(readPath, 32768, &find, SLGP_RAWPATH)),
            "GetPath failed");
    Require(SUCCEEDED(link->GetArguments(readArgs, 32768)), "GetArguments failed");
    Require(SUCCEEDED(link->GetWorkingDirectory(readDir, 32768)),
            "GetWorkingDirectory failed");
    Require(_wcsicmp(readPath, target.c_str()) == 0, "Target EXE mismatch");
    Require(std::wstring(readArgs) == arguments, "Shortcut arguments mismatch");
    Require(_wcsicmp(readDir, workingDir.c_str()) == 0, "WorkingDirectory mismatch");
    file->Release();
    link->Release();
}

// Emulate Explorer Properties > Shortcut > Change Icon > Apply.
static void ChangeShortcutIcon(const std::wstring& shortcutPath,
                               const std::wstring& iconPath, int index)
{
    IShellLinkW* link = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IShellLinkW, reinterpret_cast<void**>(&link));
    Require(SUCCEEDED(hr), "Cannot instantiate shell link for icon change");
    IPersistFile* file = nullptr;
    hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file));
    Require(SUCCEEDED(hr), "Cannot open shell link for icon change");
    hr = file->Load(shortcutPath.c_str(), STGM_READWRITE);
    Require(SUCCEEDED(hr), "Cannot load existing shortcut for icon change");
    hr = link->SetIconLocation(iconPath.c_str(), index);
    Require(SUCCEEDED(hr), "Cannot change ShellLink icon");
    hr = file->Save(shortcutPath.c_str(), TRUE);
    Require(SUCCEEDED(hr), "Cannot persist changed ShellLink icon");
    file->Release();
    link->Release();
}

int wmain()
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) return 2;
    wchar_t temp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp);
    std::wstring root = std::wstring(temp) + L"CL Shortcut 测试 & ( ) " +
                        std::to_wstring(GetCurrentProcessId()) + L"\\";
    std::wstring scriptA = root + L"Demo 影片 & test.cmd";
    std::wstring scriptB = root + L"Second.bAt";
    std::wstring scriptLaunch = root + L"Run After Icon Change.cmd";
    std::wstring marker = root + L"icon_launch_marker.txt";
    std::wstring launchShortcut = root + L"Run After Icon Change (ConsoleLoader).lnk";
    std::wstring fake = root + L"wrong.txt";
    std::wstring generatedA, generatedB, sendToShortcut;
    std::wstring sendTo = root + L"SendTo\\";
    std::wstring bareLink = sendTo + L"Bare ConsoleLoader.lnk";
    std::wstring configuredLink = sendTo + L"MediaInfo via ConsoleLoader.lnk";
    std::wstring otherLink = sendTo + L"Different target.lnk";
    try
    {
        Require(CreateDirectoryW(root.c_str(), nullptr), "CreateDirectory failed");
        MakeEmptyFile(scriptA);
        MakeEmptyFile(scriptB);
        MakeEmptyFile(fake);
        WriteScriptFile(scriptLaunch);

        const std::wstring loader = OwnExecutablePath();
        Require(!loader.empty(), "Cannot read executable path");
        Require(MakeScriptShortcut(scriptA, loader, generatedA),
                "First .cmd shortcut creation failed");
        Require(MakeScriptShortcut(scriptB, loader, generatedB),
                "Case-insensitive .bat shortcut creation failed");
        CheckLink(generatedA, loader, QuoteWinArg(scriptA) + L" 640x480", root);
        CheckLink(generatedB, loader, QuoteWinArg(scriptB) + L" 640x480", root);
        puts("PASS: .cmd/.bat target, 640x480 arguments, UTF-16 paths and working directory");

        Require(!MakeScriptShortcut(fake, loader, generatedB),
                "Unsupported file was accepted");
        Require(!MakeScriptShortcut(root, loader, generatedB),
                "Directory was accepted as a script");
        puts("PASS: invalid extensions and directories are rejected");

        const std::wstring description = L"User customization must survive";
        Require(MakeScriptShortcut(scriptA, loader, generatedA),
                "Idempotent regeneration failed");
        CheckLink(generatedA, loader, QuoteWinArg(scriptA) + L" 640x480", root);
        puts("PASS: existing generated shortcuts are never overwritten");

        Require(CreateDirectoryW(sendTo.c_str(), nullptr), "Create SendTo test dir failed");
        Require(InstallSendToShortcutAt(sendTo, loader, sendToShortcut),
                "Installing a SendTo link failed");
        CheckLink(sendToShortcut, loader, L"--create-shortcuts", ParentDirectory(loader));
        Require(InstallSendToShortcutAt(sendTo, loader, sendToShortcut),
                "Repeat SendTo installation failed");
        Require(IsLinkInSendToFolder(sendToShortcut, sendTo),
                "Shortcut inside SendTo not detected");
        Require(!IsLinkInSendToFolder(scriptA, sendTo),
                "Script misidentified as SendTo shortcut");
        Require(!IsLinkInSendToFolder(generatedA, sendTo),
                "Shortcut in script folder misidentified as SendTo shortcut");
        Require(!IsBareConsoleLoaderShortcut(sendToShortcut, loader),
                "Installer shortcut has parameters; must not trigger bare auto mode");

        Require(SaveShellShortcut(bareLink, loader, L"", ParentDirectory(loader),
                                  L"Direct bare ConsoleLoader shortcut"),
                "Could not save bare loader shortcut");
        Require(IsBareConsoleLoaderShortcut(bareLink, loader),
                "Bare ConsoleLoader target was not detected");

        // Protect existing SendTo utilities such as mediainfo-rust: although
        // they point to ConsoleLoader.exe, fixed arguments make them normal
        // launchers even when the selected input is another .cmd/.bat.
        const std::wstring mediaInfoArgs = L"\"E:\\Tools\\mediainfo.exe\" 650x400";
        Require(SaveShellShortcut(configuredLink, loader, mediaInfoArgs,
                                  ParentDirectory(loader), L"Run MediaInfo"),
                "Could not save configured MediaInfo shortcut");
        Require(!IsBareConsoleLoaderShortcut(configuredLink, loader),
                "PRESET ARGUMENTS MISDETECTED: MediaInfo SendTo entry was hijacked");
        CheckLink(configuredLink, loader, mediaInfoArgs, ParentDirectory(loader));

        wchar_t systemDir[MAX_PATH]{};
        Require(GetSystemDirectoryW(systemDir, MAX_PATH) != 0, "System directory missing");
        const std::wstring foreignExe = std::wstring(systemDir) + L"\\cmd.exe";
        Require(SaveShellShortcut(otherLink, foreignExe, L"", ParentDirectory(loader),
                                  L"Other tool"), "Could not save foreign tool shortcut");
        Require(!IsBareConsoleLoaderShortcut(otherLink, loader),
                "Different executable must not trigger auto shortcut creation");
        puts("PASS: bare SendTo entry identified; preset MediaInfo and other tools preserved");

        // User-reported regression: changing the icon of an auto-generated
        // script shortcut, a bare SendTo shortcut, or an existing MediaInfo
        // SendTo launcher must NOT change the meaning of the shortcut.
        const std::wstring customIcon = foreignExe; // cmd.exe is a valid, different icon source.
        ChangeShortcutIcon(generatedA, customIcon, 0);
        CheckLink(generatedA, loader, QuoteWinArg(scriptA) + L" 640x480", root);
        Require(MakeScriptShortcut(scriptA, loader, generatedA),
                "Existing custom-icon script shortcut was not preserved");
        CheckLink(generatedA, loader, QuoteWinArg(scriptA) + L" 640x480", root);

        ChangeShortcutIcon(bareLink, customIcon, 0);
        Require(IsBareConsoleLoaderShortcut(bareLink, loader),
                "Changed-icon bare SendTo link was no longer recognized");

        ChangeShortcutIcon(sendToShortcut, customIcon, 0);
        CheckLink(sendToShortcut, loader, L"--create-shortcuts", ParentDirectory(loader));
        Require(!IsBareConsoleLoaderShortcut(sendToShortcut, loader),
                "Changed-icon explicit-mode SendTo link was classified as bare");

        ChangeShortcutIcon(configuredLink, customIcon, 0);
        CheckLink(configuredLink, loader, mediaInfoArgs, ParentDirectory(loader));
        Require(!IsBareConsoleLoaderShortcut(configuredLink, loader),
                "Changed-icon MediaInfo shortcut was incorrectly hijacked");
        puts("PASS: changing icons preserves target, parameters, working directory and SendTo detection");

        // End-to-end: launch a real icon-customized script .lnk through the
        // Windows Shell and check that the BAT actually runs via CL.
        const std::wstring productionExe = ParentDirectory(loader) + L"ConsoleLoader.exe";
        Require(GetFileAttributesW(productionExe.c_str()) != INVALID_FILE_ATTRIBUTES,
                "Production ConsoleLoader.exe missing from test directory");
        Require(SaveShellShortcut(launchShortcut, productionExe,
                                 QuoteWinArg(scriptLaunch) + L" 640x480",
                                 root, L"Real launch with modified icon"),
                "Cannot create real launch shortcut");
        ChangeShortcutIcon(launchShortcut, customIcon, 0);
        CheckLink(launchShortcut, productionExe,
                  QuoteWinArg(scriptLaunch) + L" 640x480", root);
        Require(SetEnvironmentVariableW(L"CONSOLELOADER_CI_AUTOCLOSE", L"1"),
                "Cannot set CI autorun hook");
        LaunchShortcutAndWait(launchShortcut, nullptr);
        Require(GetFileAttributesW(marker.c_str()) != INVALID_FILE_ATTRIBUTES,
                "Edited-icon .lnk launched but script did NOT run through ConsoleLoader");
        puts("PASS: icon-modified script .lnk launches ConsoleLoader and executes the script");

        DeleteFileW(marker.c_str());
        DeleteFileW(launchShortcut.c_str());
        DeleteFileW(scriptLaunch.c_str());
        DeleteFileW(sendToShortcut.c_str());
        DeleteFileW(bareLink.c_str());
        DeleteFileW(configuredLink.c_str());
        DeleteFileW(otherLink.c_str());
        RemoveDirectoryW(sendTo.c_str());
        DeleteFileW(generatedA.c_str());
        DeleteFileW(generatedB.c_str());
        DeleteFileW(scriptA.c_str());
        DeleteFileW(scriptB.c_str());
        DeleteFileW(fake.c_str());
        RemoveDirectoryW(root.c_str());
        CoUninitialize();
        return 0;
    }
    catch (const std::exception& e)
    {
        fprintf(stderr, "FAIL: %s\n", e.what());
        if (!sendToShortcut.empty()) DeleteFileW(sendToShortcut.c_str());
        DeleteFileW(launchShortcut.c_str());
        DeleteFileW(scriptLaunch.c_str());
        DeleteFileW(marker.c_str());
        DeleteFileW(bareLink.c_str());
        DeleteFileW(configuredLink.c_str());
        DeleteFileW(otherLink.c_str());
        RemoveDirectoryW(sendTo.c_str());
        if (!generatedA.empty()) DeleteFileW(generatedA.c_str());
        if (!generatedB.empty()) DeleteFileW(generatedB.c_str());
        DeleteFileW(scriptA.c_str());
        DeleteFileW(scriptB.c_str());
        DeleteFileW(fake.c_str());
        RemoveDirectoryW(root.c_str());
        CoUninitialize();
        return 1;
    }
}
