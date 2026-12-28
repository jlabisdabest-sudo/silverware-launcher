SILVERWARE + DLLIUM — SINGLE-WINDOW NATIVE INTEGRATION
====================================================

This edition replaces the old cross-process DLLium window dock with a real
Injector page compiled into Silverware's main executable. There is no
DLLium.exe runtime dependency and no second program to open.

SILVERWARE FEATURES RETAINED
- Existing black/silver GDI+ theme and embedded Silverware logo
- Home screen and Steam CS2 launch button
- Profile chooser, open-folder actions, and local INI backup
- Appearance settings, confirm-launch preference and remember-page option
- Existing custom action edit point in RunCustomAction() within main.cpp

INTEGRATED DLLIUM FEATURES
- Native scrollable and searchable process browser (name, PID, architecture)
- Refresh process list; maintains selection by PID when possible
- Local DLL file picker
- Two load methods: LoadLibrary and manual map
- Execute using the original DLLium injection.cpp backend linked into EXE
- Asynchronous injection task so the UI does not block during operations
- Timestamped activity log and status messages
- CPU percentage and RAM usage trend charts

BUILD (WINDOWS)
1. Install Visual Studio 2022 Desktop Development with C++ and Windows SDK.
2. Open 'x64 Native Tools Command Prompt for VS 2022'.
3. cd /d "C:\path\to\Silverware_DLLium_Native"
4. Run build.bat.
5. Start Silverware_CPP_Launcher.exe, click Injector.

The build script compiles main.cpp AND the unmodified DLLium original
injection.cpp.  DLLium's original source, UI and MIT license are retained
in DLLium_Original_Source/ for reference and attribution. The original
DLLium.exe is no longer needed at runtime.

LIMITATIONS
- The target and injected DLL should match architectures and permissions.
- The supplied upstream backend uses Windows ANSI paths, so select a DLL
  whose path can be represented in the system codepage and is < MAX_PATH.
- The source was reviewed, but Windows compilation and runtime behaviour
  could not be tested in this Linux environment. An MSVC build is required.
- Use only on processes you own or have permission to modify. This package
  adds no anti-cheat bypass or stealth guarantees.

GITHUB RELEASE DOWNLOAD (OPTIONAL)
---------------------------------
1. Publish a DLL you own as an asset in a GitHub Release.
2. Compute its SHA-256 from the exact released binary. For example, in PowerShell:
     (Get-FileHash -Algorithm SHA256 "C:\path\Silverware.dll").Hash
3. Edit remote_dll_config.h to set the HTTPS Release asset URL and SHA-256.
4. Rebuild using build.bat. Share the built EXE, not the source.
5. In the Silverware Injector page click "Fetch verified GitHub DLL".
6. Confirm the download. Once verified, the local DLL path is populated in
   the existing DLL field. It is NOT automatically injected or run.

SECURITY NOTES
- Remote download and injection are separate user actions, by design.
- Files larger than 32 MB are rejected. HTTPS is required; downgrades to HTTP
  are disabled. The SHA-256 must exactly match before a DLL is saved.
- The GitHub Release URL and SHA-256 have been configured for V3/MenuDLL.dll.
  A future release requires verifying the new SHA-256 before changing the URL.
- Do not disable Windows security protections if the file is flagged.
- This source was reviewed, not compiled or tested on Windows.


CONFIGURED V3 RELEASE AND IDENTIFYING THIS VERSION
-------------------------------------------------
THIS IS THE NEWER DLLium-native, Win32/GDI+ Silverware launcher source,
not the older ImGui/MagesInjector package. Its window title is
"Silverware | DLLium Edition" and it has a 1360x820 window with the
integrated process browser, activity log, and resource charts.

GitHub asset:
https://github.com/jlabisdabest-sudo/silverware/releases/download/V3/MenuDLL.dll
Expected SHA-256:
5c1a665363c327e9bd336aecf0a3e170fc016fe01bcdef37d65b8565a5f845d1

This ZIP deliberately includes NO old prebuilt launcher .exe; build the new one:
  1) Open x64 Native Tools Command Prompt for VS 2022.
  2) cd /d "PATH_TO_EXTRACTED\Silverware_Latest_Launcher_GitHub_V3"
  3) build.bat
  4) Run Silverware_Launcher_NEW.exe (in this folder).

The downloaded file is saved in %%APPDATA%%\Silverware\downloads\Silverware_Release.dll
only after the checksum check succeeds; nothing runs automatically.

The environment used to package this ZIP does not have Visual Studio/MSVC;
compilation and runtime execution remain unverified on Windows.


AUTOMATIC LATEST RELEASE (UPDATED)
----------------------------------
- Click Fetch latest GitHub DLL; the launcher queries GitHub's /releases/latest API.
- The release must contain an asset named MenuDLL.dll and GitHub must publish
  its asset digest as sha256:<64 hexadecimal characters>.
- HTTPS download is verified against this digest before writing to AppData.
- Publishing a new standard GitHub Release updates what this button downloads,
  WITHOUT changing URLs in source or rebuilding the launcher.
- GitHub /releases/latest ignores drafts and prereleases.
- Each click checks latest; no automatic injection, loading or execution.
- If GitHub metadata does not contain a digest, the download is rejected.
- Public release metadata and assets are required; Windows build not verified here.
