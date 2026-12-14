# ConsoleLoader

Lightweight native Win32 GUI wrapper for Windows console applications and batch scripts. Runs the command in the background, displays stdout/stderr, and highlights common Windows command status messages.

![Screenshot](ConsoleLoader.png)

## Run

```text
ConsoleLoader.exe "D:\Scripts\Start.cmd"
ConsoleLoader.exe "D:\Scripts\Start.cmd" 430x220
ConsoleLoader.exe "D:\Scripts\FileInfo.cmd" 500x100 --compact
ConsoleLoader.exe "C:\Windows\System32\ping.exe" 8.8.8.8 -t 640x360
ConsoleLoader.exe "E:\PotPlayer+\Tools\mediainfo\mediainfo.exe" 650x400 "D:\Videos\example.mp4"
```

- Optional `WIDTHxHEIGHT`: outer window size in pixels, from 320x160 through 8192x8192. Place it **last** (original syntax) or **immediately after the target executable** (for Windows Explorer **Send to** shortcuts that append selected file paths). Other arguments are passed through unchanged.
- Without the size parameter, the window uses the original 1280x720 default.
- **Per-shortcut compact mode:** add `--compact` **immediately after** a window size, for example `ConsoleLoader.exe "D:\Scripts\FileInfo.cmd" 500x100 --compact`. Removes the title bar **for this invocation only**, allows height down to **80px** (ordinary windows still require at least 160px), and never stores this preference in the registry. Drag the **top 16px blank strip** to move; drag any edge to resize; press **Esc** to close. Right-click the top strip to access the existing system menu (fonts, copy settings, and size). The flag and preceding dimensions are not forwarded to the script. `--compact` without a preceding valid size remains an ordinary target-program argument. Existing Send To tool shortcuts continue to behave normally.

- **Send to setup:** press Win+R, run `shell:sendto`, and create a shortcut whose **Target** is `"D:\BaiduSync\Public\CMD\ConsoleLoader.exe" "E:\PotPlayer+\Tools\mediainfo\mediainfo.exe" 650x400`. Explorer automatically appends the selected video file path(s); no intermediary `.cmd` and no console flash.
- Resize a window by dragging its borders, right-click the **title bar**, select **复制窗口尺寸: WIDTHxHEIGHT**, then paste that dimension into the shortcut target.
- **Auto-copy text:** right-click the title bar and check **选中后自动复制** (off by default). Selecting text with the mouse and releasing the button copies the selection as plain Unicode text; completing Shift-selection or Ctrl+A also copies it. Unchecking the option restores normal behavior.
- **Font and font size:** title bar right-click > **字体与字号...** opens the native Windows font dialog. Changes take effect in the currently displayed report and future output without discarding existing colored highlights.
- **Experimental grayscale antialiasing:** title bar right-click > **灰度抗锯齿（实验）**. Off = original Windows font smoothing; on = request `ANTIALIASED_QUALITY` instead of ClearType for the RichEdit host font. **RichEdit may override this request**; real pixel output must be checked visually. This does not modify the Windows-wide ClearType setting. Persisted as `GrayscaleAA` (DWORD) in the same user registry key; turn off to revert.
- Both settings persist per Windows user under `HKEY_CURRENT_USER\\Software\\rampageX\\ConsoleLoader` (`AutoCopy`, `FontName`, `FontSize`, `FontWeight`, `FontItalic`); no extra INI/config files or administrator rights needed. Default font is Consolas 9pt.
- Closing ConsoleLoader stops its directly launched process. Applications launched independently by a script (for example `start "" "C:\Program Files (x86)\Proxifier\Proxifier.exe"`) are not killed.
- stdout/stderr output is decoded as UTF-8 when valid, otherwise with the system OEM code page. Windows status lines and numerical latency values are colored.
- The scroll bar is custom-painted to match Windows light/dark mode.

## Create script shortcuts from Windows Send To

- Press `Win + R`, run `shell:sendto`, then place a **new shortcut directly to ConsoleLoader.exe with no preconfigured arguments** there.
- Right-click one or more existing `.cmd` / `.bat` files and choose this bare ConsoleLoader entry in **Send to**. It creates a `<script name> (ConsoleLoader).lnk` next to each script, using **640x480** and setting **Start in** to that script's own folder.
- **Existing Send To utilities are untouched**, including shortcuts whose target looks like `ConsoleLoader.exe mediainfo.exe 650x400`: the automatic shortcut mode checks that the originating Send To link points to ConsoleLoader itself **and has no fixed arguments**.
- Alternatively, start ConsoleLoader normally, right-click its title bar and select **安装到「发送到」菜单**. This creates a dedicated Send To entry that uses the explicit `--create-shortcuts` mode; it also works if Windows does not expose the originating shortcut path to the application.
- You can run `ConsoleLoader.exe --create-shortcuts "D:\\Scripts\\job.cmd"` or `ConsoleLoader.exe --install-sendto` manually.
- Existing shortcut files are **never overwritten**. The selected scripts are **not executed** during shortcut creation. Normal ConsoleLoader windows, Send To tool arguments and all legacy dimensions remain unchanged.

## Build (MSYS2 UCRT64)

```sh
windres ConsoleLoader.rc -O coff -o ConsoleLoader_res.o
g++ -std=c++17 -O2 -pipe -municode -mwindows ConsoleLoader.cpp ConsoleLoader_res.o -o ConsoleLoader.exe -static-libstdc++ -static-libgcc -lole32 -luuid -lcomctl32 -ldwmapi -lgdi32 -lshell32 -lcomdlg32
```

Windows x64 builds run in GitHub Actions on `master` and the test branch. Test executables are available as Actions artifacts; official versioned binaries are published in [Releases](https://github.com/rampageX/ConsoleLoader/releases).

## Compatibility

Use `"path\to\script.cmd" WIDTHxHEIGHT` when launching a batch script. Exact behavior of command-line special characters in batch arguments follows `cmd.exe /D /S /C` rules.
