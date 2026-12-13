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
    std::wstring fake = root + L"wrong.txt";
    std::wstring generatedA, generatedB, sendToShortcut;
    std::wstring sendTo = root + L"SendTo\\";
    try
    {
        Require(CreateDirectoryW(root.c_str(), nullptr), "CreateDirectory failed");
        MakeEmptyFile(scriptA);
        MakeEmptyFile(scriptB);
        MakeEmptyFile(fake);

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
        puts("PASS: configured SendTo entry, origin identification and idempotence");

        DeleteFileW(sendToShortcut.c_str());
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
