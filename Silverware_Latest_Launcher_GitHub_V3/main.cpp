#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <tlhelp32.h>
#include <uxtheme.h>
#include <winhttp.h>
#include <bcrypt.h>
#include "DLLium_Original_Source/DLLium/injection.h"
#include <shellapi.h>
#include <shlobj.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>
#include <ctime>
#include <cstring>
#include <cwctype>
#include <limits>
#include <cctype>
#include <cstdio>


#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")

using namespace Gdiplus;
namespace fs = std::filesystem;

namespace {
constexpr int kWidth = 1360;
constexpr int kHeight = 820;
constexpr int kSidebarWidth = 258;
constexpr wchar_t kWindowClass[] = L"SilverwareCppLauncherWindow";
constexpr wchar_t kTitle[] = L"Silverware | DLLium Edition";
constexpr int kLogoResourceId = 101;

struct Hitbox {
    std::wstring id;
    RectF bounds;
};

struct LauncherState {
    HWND hwnd = nullptr;
    HINSTANCE instance = nullptr;
    int page = 4; // 0=Home, 1=Profiles, 2=Preferences, 3=About, 4=DLLium
    int selectedProfile = 0;
    bool blueAccent = false;
    bool confirmLaunch = false;
    bool rememberPage = true;
    std::wstring hovered;
    std::wstring pressed;
    std::wstring status = L"Ready  |  Steam integration available";
    std::vector<Hitbox> hitboxes;
    fs::path appdataDir;
    fs::path prefsFile;
    std::unique_ptr<Bitmap> logo;
    IStream* logoStream = nullptr;
    // Native controls: one Windows process, one Silverware window.
    HWND processList = nullptr;
    HWND processSearch = nullptr;
    HWND dllPath = nullptr;
    HWND activityLog = nullptr;
    HFONT controlFont = nullptr;
    HBRUSH inputBrush = nullptr;
    HWND authKey = nullptr;
    HWND authButton = nullptr;
    bool authenticated = false;
    int authMode = 0; // 0 = 24 HOUR screen (free key), 1 = LIFETIME screen (account login)
    HWND authEmail = nullptr;
    HWND authPassword = nullptr;
    std::wstring authPlan;
    std::wstring deviceToken;
    std::wstring deviceHwid;
    bool authBusy = false;
    std::wstring authMessage = L"Enter your Silverware access key to continue.";
    bool injectorBusy = false;
    bool downloadBusy = false;
    bool currentDllIsPrivateDownload = false;
    bool injectAfterDownload = false;
    DWORD pendingInjectPid = 0;
    std::wstring pendingInjectName;
    bool pendingInjectManualMap = false;
    std::wstring downloadStatus = L"Not downloaded";
    bool manualMap = false; // conventional loading is the default
    std::wstring injectorStatus = L"Ready";
    struct ProcessItem { DWORD pid; std::wstring name; std::wstring architecture; };
    std::vector<ProcessItem> processes;
    std::array<float, 50> cpuHistory{};
    std::array<float, 50> memoryHistory{};
    unsigned int metricsSamples = 0;
    float cpuPercent = 0.0f;
    float memoryUsedMb = 0.0f;
    float memoryTotalMb = 1.0f;
} g;

constexpr UINT_PTR kMetricsTimer = 0xD11;
constexpr UINT kInjectionFinished = WM_APP + 82;
constexpr UINT kRemoteDownloadFinished = WM_APP + 83;
constexpr int kIdProcessList = 5001;
constexpr int kIdSearch = 5002;
constexpr int kIdDllPath = 5003;
constexpr int kIdActivityLog = 5004;
constexpr int kIdAuthKey = 5101;
constexpr int kIdAuthButton = 5102;
constexpr int kIdAuthEmail = 5103;
constexpr int kIdAuthPassword = 5104;
constexpr UINT kAuthFinished = WM_APP + 84;
constexpr wchar_t kAuthHost[] = L"silverware-auth.jlabisdabest.workers.dev"; // must match your deployed Worker
// Public website (GitHub Pages). Used by the "get a key" / "create account" links on the login screens.
constexpr wchar_t kSiteUrl[] = L"https://jlabisdabest-sudo.github.io/silverware-website";

struct AuthResult { bool valid = false; std::wstring plan; std::wstring deviceToken; std::wstring deviceHwid; std::wstring message; };
struct AuthJob { HWND hwnd = nullptr; int mode = 0; std::wstring hwid; std::wstring key; std::wstring email; std::wstring password; };

Color RgbColor(BYTE r, BYTE green, BYTE b) { return Color(255, r, green, b); }
Color bg() { return RgbColor(10, 12, 16); }
Color sidebar() { return RgbColor(14, 17, 21); }
Color panel() { return RgbColor(20, 24, 30); }
Color panelAlt() { return RgbColor(25, 30, 37); }
Color border() { return RgbColor(43, 50, 58); }
Color titleColor() { return RgbColor(233, 238, 242); }
Color muted() { return RgbColor(148, 160, 170); }
Color dimmed() { return RgbColor(107, 118, 131); }
Color accent() { return g.blueAccent ? RgbColor(116, 177, 224) : RgbColor(205, 215, 223); }
Color subtleGreen() { return RgbColor(102, 196, 155); }

void Rounded(Graphics& canvas, const RectF& r, REAL radius, const Color& fill, const Color& stroke = Color(0, 0, 0, 0)) {
    GraphicsPath path;
    REAL diameter = std::min(radius * 2.0f, std::min(r.Width, r.Height));
    if (diameter < 1.0f) diameter = 1.0f;
    path.AddArc(r.X, r.Y, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(r.GetRight() - diameter, r.Y, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(r.GetRight() - diameter, r.GetBottom() - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(r.X, r.GetBottom() - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();
    SolidBrush brush(fill);
    canvas.FillPath(&brush, &path);
    if (stroke.GetA() != 0) {
        Pen pen(stroke, 1.0f);
        canvas.DrawPath(&pen, &path);
    }
}

void Fill(Graphics& canvas, const RectF& rect, const Color& c) {
    SolidBrush br(c);
    canvas.FillRectangle(&br, rect);
}
void Stroke(Graphics& canvas, const RectF& rect, const Color& c) {
    Pen pen(c, 1.0f);
    canvas.DrawRectangle(&pen, rect.X, rect.Y, rect.Width, rect.Height);
}

void Text(Graphics& canvas, const std::wstring& s, REAL x, REAL y, REAL width, REAL height,
          REAL size, const Color& color, bool bold = false,
          StringAlignment alignment = StringAlignmentNear) {
    Font font(L"Segoe UI", size, bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    StringFormat format;
    format.SetAlignment(alignment);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush br(color);
    canvas.DrawString(s.c_str(), -1, &font, RectF(x, y, width, height), &format, &br);
}

void AddHit(const std::wstring& id, const RectF& r) { g.hitboxes.push_back({id, r}); }

void Button(Graphics& canvas, const std::wstring& id, const std::wstring& caption,
            const RectF& r, bool primary = false, bool quiet = false) {
    bool hot = g.hovered == id;
    bool down = g.pressed == id;
    Color surface = quiet ? panel() : panelAlt();
    Color label = titleColor();
    if (primary) {
        surface = accent();
        label = RgbColor(14, 19, 24);
    } else if (hot) {
        surface = RgbColor(40, 47, 57);
    }
    if (hot && primary) surface = RgbColor(240, 244, 247);
    if (down) surface = RgbColor(99, 111, 122);
    Rounded(canvas, r, 8.0f, surface, primary ? Color(0, 0, 0, 0) : border());
    Text(canvas, caption, r.X + 8, r.Y, r.Width - 16, r.Height, 13.0f, label, true, StringAlignmentCenter);
    AddHit(id, r);
}

void Nav(Graphics& canvas, int page, const wchar_t* name, const wchar_t* subtitle, REAL y) {
    const std::wstring id = L"nav:" + std::to_wstring(page);
    const RectF r(20.0f, y, 216.0f, 61.0f);
    bool active = g.page == page;
    if (active || g.hovered == id) {
        Rounded(canvas, r, 10.0f, active ? RgbColor(33, 39, 47) : RgbColor(25, 31, 38));
        if (active) Fill(canvas, RectF(20.0f, y + 16, 3.0f, 28.0f), accent());
    }
    Text(canvas, name, 40.0f, y + 8, 183.0f, 22.0f, 14.0f, active ? titleColor() : muted(), true);
    Text(canvas, subtitle, 40.0f, y + 32, 183.0f, 17.0f, 11.0f, dimmed());
    AddHit(id, r);
}

void Panel(Graphics& canvas, const RectF& r) { Rounded(canvas, r, 12.0f, panel(), border()); }
void Rule(Graphics& canvas, REAL x, REAL y, REAL width) { Fill(canvas, RectF(x, y, width, 1.0f), border()); }

void SectionLabel(Graphics& canvas, const wchar_t* heading, const wchar_t* description) {
    Text(canvas, heading, 299.0f, 35.0f, 655.0f, 37.0f, 27.0f, titleColor(), true);
    Text(canvas, description, 301.0f, 75.0f, 680.0f, 23.0f, 13.0f, muted());
}

std::array<fs::path, 3> ProfilePaths() {
    return {g.appdataDir / L"default.ini", g.appdataDir / L"profile1.ini", g.appdataDir / L"profile2.ini"};
}
std::array<const wchar_t*, 3> ProfileNames() { return {L"Default", L"Profile 1", L"Profile 2"}; }

void Graph(Graphics& canvas, const RectF& frame, const wchar_t* label,
           const std::array<float, 50>& history, float scale, float latest,
           bool percentage) {
    Rounded(canvas, frame, 8, panelAlt(), border());
    Text(canvas, label, frame.X + 13, frame.Y + 8, frame.Width - 26, 18, 12, accent(), true);
    std::wstring reading = percentage ?
        std::to_wstring(static_cast<int>(latest + 0.5f)) + L"%" :
        std::to_wstring(static_cast<int>(latest + 0.5f)) + L" MB";
    Text(canvas, reading, frame.X + 13, frame.Y + 29, frame.Width - 26, 20, 14, titleColor(), true);
    if (g.metricsSamples < 2 || scale <= 0) return;
    const float x0 = frame.X + 15, y0 = frame.Y + 51;
    const float w = frame.Width - 30, h = frame.Height - 60;
    if (h <= 0) return;
    std::vector<PointF> points;
    size_t start = g.metricsSamples < history.size() ?
        history.size() - g.metricsSamples : 0;
    for (size_t i = start; i < history.size(); ++i) {
        const float t = static_cast<float>(i - start) /
            static_cast<float>(history.size() - start - 1);
        const float normalized = std::clamp(history[i] / scale, 0.0f, 1.0f);
        points.emplace_back(x0 + w * t, y0 + h * (1.0f - normalized));
    }
    if (points.size() > 1) {
        Pen line(accent(), 2.0f);
        canvas.DrawLines(&line, points.data(), static_cast<INT>(points.size()));
    }
}

void InjectorPage(Graphics& canvas) {
    SectionLabel(canvas, L"DLLium injector", L"Integrated native controls inside the Silverware menu.");
    Panel(canvas, RectF(298, 123, 628, 453));
    Text(canvas, L"RUNNING PROCESSES", 321, 136, 400, 22, 12, accent(), true);
    Button(canvas, L"injector_cs2", L"Select CS2", RectF(744, 164, 103, 33));
    Button(canvas, L"injector_refresh", L"Refresh", RectF(853, 164, 51, 33));
    Text(canvas, L"Select a process in the scrollable list above", 322, 544, 582, 24, 12, muted());

    Panel(canvas, RectF(298, 591, 628, 145));
    Text(canvas, L"SYSTEM MONITOR", 321, 603, 420, 19, 11, accent(), true);
    Graph(canvas, RectF(322, 628, 277, 95), L"CPU", g.cpuHistory, 100.0f, g.cpuPercent, true);
    Graph(canvas, RectF(611, 628, 290, 95), L"RAM", g.memoryHistory, g.memoryTotalMb,
          g.memoryUsedMb, false);

    Panel(canvas, RectF(942, 123, 370, 390));
    Text(canvas, L"DLL SETTINGS", 965, 142, 324, 25, 12, accent(), true);
    Rule(canvas, 965, 178, 322);
    Text(canvas, L"DLL file", 966, 187, 320, 20, 13, titleColor(), true);
    Button(canvas, L"injector_browse", L"Browse", RectF(1212, 213, 82, 33));
    Button(canvas, L"remote_fetch", g.downloadBusy ? L"Fetching private build..." : L"Fetch private Silverware DLL",
           RectF(965, 254, 329, 32));
    Text(canvas, L"Load method", 966, 293, 320, 21, 13, titleColor(), true);
    Button(canvas, L"mode_normal", L"LoadLibrary", RectF(964, 318, 157, 38), !g.manualMap);
    Button(canvas, L"mode_manual", L"Manual map", RectF(1130, 318, 163, 38), g.manualMap);
    Text(canvas, g.downloadStatus, 965, 361, 329, 24, 11, muted());
    Button(canvas, L"injector_inject", (g.injectorBusy || g.downloadBusy) ? L"Working..." : L"INJECT DLL",
           RectF(965, 390, 329, 49), true);
    Text(canvas, L"STATUS", 965, 454, 86, 20, 11, dimmed(), true);
    Text(canvas, g.injectorStatus, 1046, 454, 247, 20, 12, (g.injectorBusy || g.downloadBusy) ? accent() : muted());
    Text(canvas, L"Verify DLL source before using it.", 966, 480, 325, 21, 10, dimmed());

    Panel(canvas, RectF(942, 529, 370, 207));
    Text(canvas, L"ACTIVITY LOG", 965, 544, 312, 21, 12, accent(), true);
    Button(canvas, L"injector_clear", L"Clear", RectF(1211, 540, 81, 31));
}

void Home(Graphics& canvas) {
    SectionLabel(canvas, L"Welcome back", L"Your Silverware workspace, all in one place.");
    Panel(canvas, RectF(298, 123, 728, 295));
    Rounded(canvas, RectF(325, 150, 70, 5), 2, accent());
    Text(canvas, L"COUNTER-STRIKE 2", 325, 174, 500, 28, 13, accent(), true);
    Text(canvas, L"Ready to launch", 325, 210, 590, 51, 33, titleColor(), true);
    Text(canvas, L"Start CS2 through Steam using its normal launch handler.", 326, 274, 640, 24, 14, muted());
    Text(canvas, L"Steam and Counter-Strike 2 must already be installed.", 326, 301, 640, 22, 12, dimmed());
    Button(canvas, L"launch", L"Launch CS2", RectF(326, 354, 176, 43), true);
    Button(canvas, L"nav:1", L"Manage configs", RectF(514, 354, 180, 43));

    Panel(canvas, RectF(298, 440, 352, 163));
    Text(canvas, L"LOCAL PROFILES", 321, 459, 289, 25, 12, accent(), true);
    const auto profiles = ProfilePaths();
    int existing = 0;
    for (const auto& profile : profiles) {
        std::error_code ec;
        if (fs::exists(profile, ec)) ++existing;
    }
    Text(canvas, std::to_wstring(existing) + L" of 3 profiles found", 321, 489, 300, 34, 21, titleColor(), true);
    Text(canvas, L"Stored in your AppData folder", 321, 542, 305, 25, 12, muted());

    Panel(canvas, RectF(669, 440, 357, 163));
    Text(canvas, L"DLLIUM INTEGRATION", 692, 453, 309, 25, 12, accent(), true);
    Text(canvas, L"Injector workspace", 692, 481, 307, 30, 17, titleColor(), true);
    Text(canvas, L"Integrated process and DLL tools", 692, 510, 307, 21, 12, muted());
    Button(canvas, L"nav:4", L"Open injector", RectF(692, 549, 148, 39), true);
    Button(canvas, L"custom_action", L"Custom action", RectF(852, 549, 148, 39));
}

void Profiles(Graphics& canvas) {
    SectionLabel(canvas, L"Config profiles", L"Browse and back up your existing Silverware configuration files.");
    Panel(canvas, RectF(298, 123, 728, 375));
    Text(canvas, L"SELECT A PROFILE", 323, 143, 300, 25, 12, accent(), true);
    const auto names = ProfileNames();
    const auto paths = ProfilePaths();
    for (int i = 0; i < 3; ++i) {
        const REAL y = 184.0f + static_cast<REAL>(i) * 78.0f;
        const RectF r(323, y, 674, 65);
        const bool selected = g.selectedProfile == i;
        Rounded(canvas, r, 9.0f, selected ? RgbColor(39, 45, 52) : panelAlt(), selected ? accent() : border());
        Text(canvas, names[i], 341, y + 7, 320, 26, 16, titleColor(), true);
        std::error_code ec;
        const bool exists = fs::exists(paths[i], ec);
        Text(canvas, exists ? L"Available  |  INI profile" : L"Not created yet", 342, y + 35, 355, 19, 12, exists ? subtleGreen() : muted());
        if (selected) Text(canvas, L"SELECTED", 812, y + 17, 159, 30, 11, accent(), true, StringAlignmentFar);
        AddHit(L"profile:" + std::to_wstring(i), r);
    }
    Button(canvas, L"open_profile", L"Open selected INI", RectF(323, 434, 210, 43), true);
    Button(canvas, L"folder", L"Open config folder", RectF(544, 434, 204, 43));
    Button(canvas, L"backup", L"Back up profiles", RectF(761, 434, 236, 43));

    Panel(canvas, RectF(298, 520, 728, 94));
    Text(canvas, L"Profiles are managed locally", 319, 531, 664, 25, 15, titleColor(), true);
    Text(canvas, L"Profiles are local INI files; opening them does not apply game settings.",
         320, 560, 657, 39, 12, muted());
}

void Toggle(Graphics& canvas, const std::wstring& id, const wchar_t* heading,
            const wchar_t* hint, REAL y, bool active) {
    Text(canvas, heading, 332, y, 525, 24, 16, titleColor(), true);
    Text(canvas, hint, 333, y + 30, 525, 22, 12, muted());
    const RectF slider(923, y + 4, 73, 33);
    Rounded(canvas, slider, 17, active ? accent() : RgbColor(56, 63, 71));
    Rounded(canvas, RectF(active ? 964.0f : 928.0f, y + 9, 23, 23), 12, active ? RgbColor(21, 25, 29) : RgbColor(215, 222, 228));
    AddHit(id, RectF(331, y - 3, 667, 60));
}

void Preferences(Graphics& canvas) {
    SectionLabel(canvas, L"Launcher settings", L"Make the launcher yours. Preferences save automatically.");
    Panel(canvas, RectF(298, 123, 728, 390));
    Text(canvas, L"APPEARANCE", 327, 146, 320, 25, 12, accent(), true);
    Text(canvas, L"Accent colour", 329, 184, 320, 27, 16, titleColor(), true);
    Button(canvas, L"silver", L"Silver" , RectF(724, 179, 130, 39), !g.blueAccent);
    Button(canvas, L"blue", L"Ice blue", RectF(866, 179, 133, 39), g.blueAccent);
    Rule(canvas, 329, 241, 665);
    Text(canvas, L"STARTUP", 327, 259, 330, 22, 12, accent(), true);
    Toggle(canvas, L"confirm", L"Confirm game launch", L"Ask before opening CS2 through Steam", 293, g.confirmLaunch);
    Rule(canvas, 329, 364, 665);
    Toggle(canvas, L"remember", L"Remember current page", L"Reopen the launcher at your last page", 391, g.rememberPage);
    Text(canvas, L"Saved to launcher_cpp.ini in %APPDATA%\\Silverware", 329, 467, 667, 25, 12, dimmed());
    Panel(canvas, RectF(298, 532, 728, 81));
    Text(canvas, L"Windows 10 / 11   |   Native Win32 + GDI+   |   Embedded logo", 323, 548, 654, 46, 13, muted());
}

void About(Graphics& canvas) {
    SectionLabel(canvas, L"About Silverware", L"A lightweight Windows launcher for the Silverware workspace.");
    Panel(canvas, RectF(298, 123, 728, 360));
    Text(canvas, L"SILVERWARE", 327, 153, 622, 48, 36, titleColor(), true);
    Text(canvas, L"Native C++ Launcher", 329, 214, 600, 34, 20, accent(), true);
    Rule(canvas, 330, 271, 655);
    Text(canvas, L"Built with Win32 and GDI+; no external GUI framework or runtime.", 329, 291, 649, 35, 14, muted());
    Text(canvas, L"Starts CS2 through Steam and manages existing local INI profiles.", 329, 340, 649, 35, 14, muted());
    Text(canvas, L"Integrated DLLium source and process tools; custom action stays available.", 329, 388, 649, 35, 14, muted());
    Button(canvas, L"folder", L"Open profile folder", RectF(329, 440, 222, 36));
}

void WorkspaceRail(Graphics& canvas) {
    Panel(canvas, RectF(1046, 123, 266, 480));
    Text(canvas, L"WORKSPACE", 1067, 143, 220, 22, 12, accent(), true);
    Rule(canvas, 1067, 178, 222);
    Text(canvas, L"DLLium", 1067, 192, 220, 31, 20, titleColor(), true);
    Text(canvas, L"Built into Silverware", 1067, 227, 222, 24, 13, subtleGreen());
    Text(canvas, L"Single native application", 1067, 255, 222, 23, 12, muted());
    Button(canvas, L"nav:4", L"Open injector", RectF(1067, 294, 222, 42), true);
    Rule(canvas, 1067, 359, 222);
    Text(canvas, L"QUICK ACTIONS", 1067, 375, 222, 22, 12, accent(), true);
    Button(canvas, L"folder", L"Open config folder", RectF(1067, 413, 222, 38));
    Button(canvas, L"backup", L"Back up profiles", RectF(1067, 462, 222, 38));
    Text(canvas, L"Windows 10 / 11  |  x64", 1067, 555, 220, 24, 11, dimmed());
}

void DrawLoginUI(Graphics& canvas) {
    g.hitboxes.clear();
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kWidth), static_cast<REAL>(kHeight)), bg());
    if (g.logo && g.logo->GetLastStatus() == Ok)
        canvas.DrawImage(g.logo.get(), RectF(578, 150, 204, 55));
    else
        Text(canvas, L"SILVERWARE", 420, 145, 520, 60, 34, titleColor(), true, StringAlignmentCenter);

    // Two separate screens: 24 HOUR (free key) and LIFETIME (account login).
    Button(canvas, L"auth_tab:0", L"24 HOUR", RectF(420, 240, 255, 44), g.authMode == 0);
    Button(canvas, L"auth_tab:1", L"LIFETIME", RectF(685, 240, 255, 44), g.authMode == 1);
    Rounded(canvas, RectF(420, 295, 520, 420), 16, panel(), border());

    const std::wstring status = g.authBusy
        ? (g.authMode == 0 ? L"Checking key with Silverware servers..." : L"Signing in...")
        : g.authMessage;
    if (g.authMode == 0) {
        Text(canvas, L"24-hour access", 465, 320, 430, 44, 29, titleColor(), true, StringAlignmentCenter);
        Text(canvas, L"Enter the free key from the Silverware website", 465, 368, 430, 27, 14, muted(), false, StringAlignmentCenter);
        Text(canvas, L"ACCESS KEY", 480, 408, 400, 22, 11, accent(), true);
        Text(canvas, status, 465, 556, 430, 42, 12, g.authBusy ? accent() : muted(), false, StringAlignmentCenter);
        Button(canvas, L"link_free", L"GET A FREE 24-HOUR KEY", RectF(560, 612, 240, 34), false, true);
        Text(canvas, L"Keys are validated securely over HTTPS", 465, 685, 430, 22, 11, dimmed(), false, StringAlignmentCenter);
    } else {
        Text(canvas, L"Lifetime login", 465, 320, 430, 44, 29, titleColor(), true, StringAlignmentCenter);
        Text(canvas, L"Sign in with your Silverware username", 465, 368, 430, 27, 14, muted(), false, StringAlignmentCenter);
        Text(canvas, L"USERNAME", 480, 400, 400, 22, 11, accent(), true);
        Text(canvas, L"PASSWORD", 480, 468, 400, 22, 11, accent(), true);
        Text(canvas, status, 465, 600, 430, 42, 12, g.authBusy ? accent() : muted(), false, StringAlignmentCenter);
        Button(canvas, L"link_account", L"CREATE ACCOUNT / BUY LIFETIME", RectF(540, 648, 280, 34), false, true);
        Text(canvas, L"Your password is sent over HTTPS only and is never saved", 465, 688, 430, 22, 11, dimmed(), false, StringAlignmentCenter);
    }
}

void DrawUI(Graphics& canvas) {
    g.hitboxes.clear();
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kWidth), static_cast<REAL>(kHeight)), bg());
    Fill(canvas, RectF(0, 0, static_cast<REAL>(kSidebarWidth), static_cast<REAL>(kHeight)), sidebar());
    Fill(canvas, RectF(static_cast<REAL>(kSidebarWidth - 1), 0, 1, static_cast<REAL>(kHeight)), border());
    Fill(canvas, RectF(20, 20, 218, 1), border());

    if (g.logo && g.logo->GetLastStatus() == Ok) {
        canvas.DrawImage(g.logo.get(), RectF(26, 49, 203, 55));
    } else {
        Text(canvas, L"SILVERWARE", 32, 53, 205, 50, 24, titleColor(), true, StringAlignmentCenter);
    }
    Text(canvas, L"DLLIUM EDITION", 38, 111, 192, 18, 10, dimmed(), true, StringAlignmentCenter);
    Fill(canvas, RectF(20, 149, 216, 1), border());
    Nav(canvas, 0, L"Home", L"Launch your game", 181);
    Nav(canvas, 4, L"Injector", L"DLLium tools", 250);
    Nav(canvas, 1, L"Profiles", L"Configs and backup", 319);
    Nav(canvas, 2, L"Settings", L"Personalise the launcher", 388);
    Nav(canvas, 3, L"About", L"Version and information", 457);
    Fill(canvas, RectF(20, 717, 216, 1), border());
    Text(canvas, L"LOCAL WORKSPACE", 35, 730, 193, 23, 11, subtleGreen(), true);
    Text(canvas, L"Silverware  /  DLLium Edition", 35, 756, 208, 23, 11, muted());

    switch (g.page) {
        case 0: Home(canvas); break;
        case 1: Profiles(canvas); break;
        case 2: Preferences(canvas); break;
        case 3: About(canvas); break;
        case 4: InjectorPage(canvas); break;
        default: Home(canvas); break;
    }
    if (g.page != 4) WorkspaceRail(canvas);
    Fill(canvas, RectF(280, 748, 1032, 1), border());
    Text(canvas, g.status, 299, 760, 1013, 23, 12, muted());
}

bool OpenWithShell(const std::wstring& target) {
    HINSTANCE value = ShellExecuteW(g.hwnd, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(value) > 32;
}

void SavePreferences() {
    if (g.prefsFile.empty()) return;
    WritePrivateProfileStringW(L"Launcher", L"Accent", g.blueAccent ? L"blue" : L"silver", g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"ConfirmLaunch", g.confirmLaunch ? L"1" : L"0", g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"RememberPage", g.rememberPage ? L"1" : L"0", g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"Page", std::to_wstring(g.page).c_str(), g.prefsFile.c_str());
    WritePrivateProfileStringW(L"Launcher", L"AuthMode", std::to_wstring(g.authMode).c_str(), g.prefsFile.c_str());
    if (g.authEmail) { // remember the email only; the password is never stored
        wchar_t email[260] = {};
        GetWindowTextW(g.authEmail, email, 260);
        WritePrivateProfileStringW(L"Launcher", L"LifetimeUsername", email, g.prefsFile.c_str());
    }
}

void LoadPreferences() {
    wchar_t color[32] = {};
    GetPrivateProfileStringW(L"Launcher", L"Accent", L"silver", color, 32, g.prefsFile.c_str());
    g.blueAccent = _wcsicmp(color, L"blue") == 0;
    g.confirmLaunch = GetPrivateProfileIntW(L"Launcher", L"ConfirmLaunch", 0, g.prefsFile.c_str()) != 0;
    g.rememberPage = GetPrivateProfileIntW(L"Launcher", L"RememberPage", 1, g.prefsFile.c_str()) != 0;
    int page = static_cast<int>(GetPrivateProfileIntW(L"Launcher", L"Page", 4, g.prefsFile.c_str()));
    g.page = g.rememberPage ? std::clamp(page, 0, 4) : 4;
    g.authMode = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Launcher", L"AuthMode", 0, g.prefsFile.c_str())), 0, 1);
}

void InitPaths() {
    wchar_t base[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, base))) {
        g.appdataDir = fs::path(base) / L"Silverware";
    } else {
        g.appdataDir = fs::current_path() / L"Silverware";
    }
    std::error_code ec;
    fs::create_directories(g.appdataDir, ec);
    g.prefsFile = g.appdataDir / L"launcher_cpp.ini";
}

void LoadEmbeddedLogo() {
    HRSRC resource = FindResourceW(g.instance, MAKEINTRESOURCEW(kLogoResourceId), RT_RCDATA);
    if (!resource) return;
    HGLOBAL dataHandle = LoadResource(g.instance, resource);
    DWORD n = SizeofResource(g.instance, resource);
    if (!dataHandle || !n) return;
    void* src = LockResource(dataHandle);
    if (!src) return;
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, n);
    if (!block) return;
    void* dst = GlobalLock(block);
    if (!dst) { GlobalFree(block); return; }
    std::memcpy(dst, src, n);
    GlobalUnlock(block);
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(block, TRUE, &stream))) { GlobalFree(block); return; }
    std::unique_ptr<Bitmap> bitmap(Bitmap::FromStream(stream));
    if (!bitmap || bitmap->GetLastStatus() != Ok) { stream->Release(); return; }
    g.logoStream = stream;
    g.logo = std::move(bitmap);
}

void BackupProfiles() {
    const auto paths = ProfilePaths();
    std::vector<fs::path> found;
    for (const auto& p : paths) {
        std::error_code ec;
        if (fs::is_regular_file(p, ec)) found.push_back(p);
    }
    if (found.empty()) { g.status = L"No existing profiles to back up."; return; }
    std::time_t now = std::time(nullptr);
    std::tm calendar = {};
    localtime_s(&calendar, &now);
    wchar_t stamp[40] = {};
    std::wcsftime(stamp, sizeof(stamp) / sizeof(*stamp), L"%Y-%m-%d_%H-%M-%S", &calendar);
    const fs::path dest = g.appdataDir / L"backups" / stamp;
    std::error_code ec;
    fs::create_directories(dest, ec);
    if (ec) { g.status = L"Could not create backup folder."; return; }
    int copied = 0;
    for (const auto& p : found) {
        ec.clear();
        if (fs::copy_file(p, dest / p.filename(), fs::copy_options::none, ec)) ++copied;
    }
    g.status = std::to_wstring(copied) + L" profile(s) backed up to AppData\\Silverware\\backups.";
}

void Refresh();
void AppendInjectorLog(const std::wstring& message);
std::string JsonEscape(const std::wstring& w);

// Private DLL retrieval is separate from all other launcher actions. The authenticated
// Worker streams the R2 object only after validating a short-lived device token and HWID.
struct RemoteDownloadResult {
    bool success = false;
    std::wstring path;
    std::wstring message;
    size_t byteCount = 0;
};

std::wstring LowerHex(const unsigned char* data, size_t length) {
    static const wchar_t* digits = L"0123456789abcdef";
    std::wstring hex;
    hex.reserve(length * 2);
    for (size_t i = 0; i < length; ++i) {
        hex.push_back(digits[data[i] >> 4]);
        hex.push_back(digits[data[i] & 0x0f]);
    }
    return hex;
}

std::wstring NormalizeExpectedHash(const wchar_t* raw) {
    std::wstring hash(raw ? raw : L"");
    std::transform(hash.begin(), hash.end(), hash.begin(), [](wchar_t c) { return std::towlower(c); });
    if (hash.size() != 64 || hash.find_first_not_of(L"0123456789abcdef") != std::wstring::npos)
        return L"";
    return hash;
}

std::wstring Sha256(const std::vector<unsigned char>& data) {
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE handle = nullptr;
    std::wstring out;
    do {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            break;
        if (BCryptCreateHash(algorithm, &handle, nullptr, 0, nullptr, 0, 0) < 0)
            break;
        if (data.size() > static_cast<size_t>(std::numeric_limits<ULONG>::max())) break;
        if (BCryptHashData(handle, const_cast<PUCHAR>(data.data()),
                           static_cast<ULONG>(data.size()), 0) < 0)
            break;
        unsigned char digest[32]{};
        if (BCryptFinishHash(handle, digest, sizeof(digest), 0) < 0) break;
        out = LowerHex(digest, sizeof(digest));
    } while (false);
    if (handle) BCryptDestroyHash(handle);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    return out;
}

// Minimal JSON string-field reader used for the authenticated Worker response.
std::string JsonStringField(const std::string& object, const std::string& key) {
    const std::string token = "\"" + key + "\"";
    size_t pos = object.find(token);
    if (pos == std::string::npos) return {};
    pos = object.find(':', pos + token.size());
    if (pos == std::string::npos) return {};
    pos = object.find_first_not_of(" \t\r\n", pos + 1);
    if (pos == std::string::npos || object[pos] != '"') return {};
    std::string out;
    for (++pos; pos < object.size(); ++pos) {
        char c = object[pos];
        if (c == '"') return out;
        if (c == '\\') {
            if (++pos >= object.size()) return {};
            char escaped = object[pos];
            switch (escaped) {
                case '"': case '\\': case '/': out += escaped; break;
                default: return {}; // URLs and digest should need no other escapes.
            }
        } else out += c;
    }
    return {};
}

RemoteDownloadResult FetchAuthenticatedDll(const std::wstring& appdataPath,
                                                const std::wstring& deviceToken,
                                                const std::wstring& hwid) {
    RemoteDownloadResult result;
    if (deviceToken.size() != 64 || hwid.size() < 8) {
        result.message = L"Your secure download session is missing. Sign in again.";
        return result;
    }
    HINTERNET session = WinHttpOpen(L"Silverware-Launcher/2.0",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET connection = session ? WinHttpConnect(session, kAuthHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"POST", L"/api/dll", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (!session || !connection || !request) {
        result.message = L"Could not initialise the private Silverware download connection.";
        if (request) WinHttpCloseHandle(request);
        if (connection) WinHttpCloseHandle(connection);
        if (session) WinHttpCloseHandle(session);
        return result;
    }
    WinHttpSetTimeouts(request, 12000, 12000, 20000, 45000);
    std::wstring authHeader = L"Authorization: Bearer " + deviceToken + L"\r\n";
    const std::string body = "{\"hwid\":\"" + JsonEscape(hwid) + "\"}";
    const std::wstring headers = L"Content-Type: application/json\r\n" + authHeader;
    BOOL sent = WinHttpSendRequest(request, headers.c_str(), static_cast<DWORD>(headers.size()),
        const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
        static_cast<DWORD>(body.size()), 0);
    std::vector<unsigned char> bytes;
    DWORD status = 0, statusSize = sizeof(status);
    if (!sent || !WinHttpReceiveResponse(request, nullptr) ||
        !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        result.message = L"The private DLL download request failed.";
    } else if (status != 200) {
        result.message = status == 401 ? L"Download session expired. Sign in again." :
                         status == 403 ? L"This device is not authorised to download the DLL." :
                         status == 404 ? L"No Silverware DLL build has been uploaded yet." :
                         L"Private DLL server returned HTTP " + std::to_wstring(status) + L".";
    } else {
        wchar_t expectedBuffer[80]{};
        DWORD expectedSize = sizeof(expectedBuffer);
        if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_CUSTOM, L"X-Content-SHA256",
            expectedBuffer, &expectedSize, WINHTTP_NO_HEADER_INDEX)) {
            result.message = L"The server did not provide a SHA-256 digest.";
        } else {
            const std::wstring expected = NormalizeExpectedHash(expectedBuffer);
            unsigned char buffer[16384];
            bool readOk = true;
            while (true) {
                DWORD got = 0;
                if (!WinHttpReadData(request, buffer, sizeof(buffer), &got)) { readOk = false; break; }
                if (!got) break;
                if (bytes.size() > 32 * 1024 * 1024 - got) { readOk = false; break; }
                bytes.insert(bytes.end(), buffer, buffer + got);
            }
            if (!readOk || bytes.empty()) result.message = L"The DLL download was interrupted or exceeded 32 MB.";
            else if (expected.empty() || Sha256(bytes) != expected)
                result.message = L"DLL integrity verification failed. The file was not saved.";
            else {
                const fs::path folder = fs::path(appdataPath) / L"downloads";
                std::error_code error;
                fs::create_directories(folder, error);
                if (error) result.message = L"Could not create the Silverware download folder.";
                else {
                    const fs::path output = folder / L"MenuDLL.dll";
                    const fs::path temporary = folder / L"MenuDLL.dll.part";
                    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                    if (file == INVALID_HANDLE_VALUE) result.message = L"Could not create the DLL file.";
                    else {
                        DWORD written = 0;
                        const bool saved = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()),
                            &written, nullptr) && written == bytes.size() && FlushFileBuffers(file);
                        CloseHandle(file);
                        if (!saved || !MoveFileExW(temporary.c_str(), output.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                            DeleteFileW(temporary.c_str());
                            result.message = L"Could not finish saving the verified DLL.";
                        } else {
                            result.success = true;
                            result.path = output.wstring();
                            result.byteCount = bytes.size();
                            result.message = L"Private Silverware DLL fetched and SHA-256 verified.";
                        }
                    }
                }
            }
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return result;
}

struct RemoteDownloadJob {
    HWND owner = nullptr;
    std::wstring appdataPath;
    std::wstring deviceToken;
    std::wstring hwid;
};

DWORD WINAPI RemoteDownloadWorker(LPVOID raw) {
    std::unique_ptr<RemoteDownloadJob> job(static_cast<RemoteDownloadJob*>(raw));
    auto* result = new RemoteDownloadResult(FetchAuthenticatedDll(
        job->appdataPath, job->deviceToken, job->hwid));
    if (!PostMessageW(job->owner, kRemoteDownloadFinished, 0,
                      reinterpret_cast<LPARAM>(result))) delete result;
    return 0;
}

void StartRemoteDownload(bool injectAfterDownload = false, DWORD targetPid = 0,
                         const std::wstring& targetName = L"", bool manualMap = false) {
    if (g.downloadBusy || g.injectorBusy) return;
    if (!g.authenticated || g.deviceToken.empty() || g.deviceHwid.empty()) {
        AppendInjectorLog(L"Sign in again before fetching the private DLL.");
        return;
    }
    // Manual fetch remains available from the existing button. When Fetch is started
    // by INJECT, the same verified download is handed to the existing injection path.
    if (!injectAfterDownload && MessageBoxW(g.hwnd,
        L"Fetch the latest private Silverware DLL from the authenticated server?\n\n"
        L"The launcher will verify its SHA-256 and save the file.",
        L"Confirm private download", MB_ICONQUESTION | MB_YESNO) != IDYES) return;

    g.injectAfterDownload = injectAfterDownload;
    g.pendingInjectPid = injectAfterDownload ? targetPid : 0;
    g.pendingInjectName = injectAfterDownload ? targetName : L"";
    g.pendingInjectManualMap = injectAfterDownload ? manualMap : false;

    auto* job = new RemoteDownloadJob{g.hwnd, g.appdataDir.wstring(), g.deviceToken, g.deviceHwid};
    HANDLE thread = CreateThread(nullptr, 0, RemoteDownloadWorker, job, 0, nullptr);
    if (!thread) {
        delete job;
        g.injectAfterDownload = false;
        g.pendingInjectPid = 0;
        g.pendingInjectName.clear();
        AppendInjectorLog(L"Could not start the private download worker.");
        return;
    }
    CloseHandle(thread);
    g.downloadBusy = true;
    g.downloadStatus = L"Fetching private build...";
    g.injectorStatus = injectAfterDownload ? L"Downloading verified build..." : L"Fetching private build...";
    AppendInjectorLog(injectAfterDownload
        ? L"INJECT requested: fetching the private DLL, checking SHA-256, then continuing automatically..."
        : L"Requesting the private DLL from Silverware authentication...");
    Refresh();
}

// The UI and the original DLLium injection backend are linked into this EXE.
// No extra DLLium.exe, child process, SetParent, or window docking is involved.
void Refresh();

void AppendInjectorLog(const std::wstring& message) {
    if (!g.activityLog) return;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t prefix[32]{};
    swprintf_s(prefix, L"[%02u:%02u:%02u] ", now.wHour, now.wMinute, now.wSecond);
    const std::wstring row = std::wstring(prefix) + message + L"\r\n";
    if (GetWindowTextLengthW(g.activityLog) > 48000) SetWindowTextW(g.activityLog, L"");
    const int length = GetWindowTextLengthW(g.activityLog);
    SendMessageW(g.activityLog, EM_SETSEL, length, length);
    SendMessageW(g.activityLog, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(row.c_str()));
    SendMessageW(g.activityLog, EM_SCROLLCARET, 0, 0);
}

std::wstring GetControlText(HWND control) {
    if (!control) return L"";
    const int length = GetWindowTextLengthW(control);
    std::wstring result(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, result.data(), length + 1);
    result.resize(static_cast<size_t>(length));
    return result;
}

std::wstring ProcessArchitecture(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return L"?";
    BOOL wow64 = FALSE;
    if (!IsWow64Process(process, &wow64)) {
        CloseHandle(process);
        return L"?";
    }
    CloseHandle(process);
    SYSTEM_INFO sys{};
    GetNativeSystemInfo(&sys);
    if (sys.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64 ||
        sys.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64)
        return wow64 ? L"x86" : L"x64";
    return L"x86";
}

void PopulateProcessList() {
    if (!g.processList) return;
    const std::wstring filter = GetControlText(g.processSearch);
    std::wstring needle = filter;
    std::transform(needle.begin(), needle.end(), needle.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    ListView_DeleteAllItems(g.processList);
    int row = 0;
    for (size_t i = 0; i < g.processes.size(); ++i) {
        const auto& process = g.processes[i];
        std::wstring lower = process.name;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        if (!needle.empty() && lower.find(needle) == std::wstring::npos &&
            std::to_wstring(process.pid).find(needle) == std::wstring::npos) continue;
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = row;
        item.pszText = const_cast<LPWSTR>(process.name.c_str());
        item.lParam = static_cast<LPARAM>(i);
        ListView_InsertItem(g.processList, &item);
        std::wstring pid = std::to_wstring(process.pid);
        ListView_SetItemText(g.processList, row, 1, const_cast<LPWSTR>(pid.c_str()));
        ListView_SetItemText(g.processList, row, 2, const_cast<LPWSTR>(process.architecture.c_str()));
        ++row;
    }
}

void RefreshProcessList() {
    const DWORD previousPid = [&]() -> DWORD {
        if (!g.processList) return 0;
        int selected = ListView_GetNextItem(g.processList, -1, LVNI_SELECTED);
        if (selected < 0) return 0;
        LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = selected;
        if (!ListView_GetItem(g.processList, &item) ||
            item.lParam < 0 || static_cast<size_t>(item.lParam) >= g.processes.size()) return 0;
        return g.processes[static_cast<size_t>(item.lParam)].pid;
    }();
    g.processes.clear();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        AppendInjectorLog(L"Could not enumerate running processes.");
        PopulateProcessList();
        return;
    }
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            g.processes.push_back({entry.th32ProcessID, entry.szExeFile,
                                   ProcessArchitecture(entry.th32ProcessID)});
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    std::sort(g.processes.begin(), g.processes.end(),
              [](const LauncherState::ProcessItem& a, const LauncherState::ProcessItem& b) {
        int cmp = _wcsicmp(a.name.c_str(), b.name.c_str());
        return cmp ? cmp < 0 : a.pid < b.pid;
    });
    PopulateProcessList();
    if (previousPid != 0) {
        for (int i = 0, n = ListView_GetItemCount(g.processList); i < n; ++i) {
            LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = i;
            if (ListView_GetItem(g.processList, &item) && item.lParam >= 0 &&
                static_cast<size_t>(item.lParam) < g.processes.size() &&
                g.processes[static_cast<size_t>(item.lParam)].pid == previousPid) {
                ListView_SetItemState(g.processList, i, LVIS_SELECTED | LVIS_FOCUSED,
                                      LVIS_SELECTED | LVIS_FOCUSED);
                break;
            }
        }
    }
    g.injectorStatus = L"Ready";
    g.status = std::to_wstring(g.processes.size()) + L" processes found.";
}

// Select a running Counter-Strike 2 process without starting injection.
void SelectCs2Process() {
    if (g.injectorBusy || g.downloadBusy) return;
    if (g.processSearch) SetWindowTextW(g.processSearch, L"");
    RefreshProcessList();
    for (int row = 0, n = ListView_GetItemCount(g.processList); row < n; ++row) {
        LVITEMW item{};
        item.mask = LVIF_PARAM;
        item.iItem = row;
        if (!ListView_GetItem(g.processList, &item) || item.lParam < 0 ||
            static_cast<size_t>(item.lParam) >= g.processes.size()) continue;
        const auto& proc = g.processes[static_cast<size_t>(item.lParam)];
        if (_wcsicmp(proc.name.c_str(), L"cs2.exe") != 0) continue;
        ListView_SetItemState(g.processList, row, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(g.processList, row, FALSE);
        g.injectorStatus = L"CS2 selected";
        g.status = L"Selected cs2.exe (PID " + std::to_wstring(proc.pid) + L").";
        AppendInjectorLog(g.status);
        return;
    }
    g.injectorStatus = L"CS2 not running";
    g.status = L"cs2.exe not found. Launch CS2, then select it again.";
    AppendInjectorLog(g.status);
}

void BrowseInjectorDll() {
    wchar_t path[32768]{};
    std::wstring old = GetControlText(g.dllPath);
    if (old.size() < std::size(path)) wcscpy_s(path, old.c_str());
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g.hwnd;
    dialog.lpstrFile = path;
    dialog.nMaxFile = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));
    dialog.lpstrFilter = L"Dynamic Link Libraries (*.dll)\0*.dll\0All Files (*.*)\0*.*\0\0";
    dialog.nFilterIndex = 1;
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&dialog)) {
        g.currentDllIsPrivateDownload = false;
        SetWindowTextW(g.dllPath, path);
        AppendInjectorLog(L"Selected DLL: " + std::wstring(path));
        g.status = L"DLL file selected.";
    }
}

struct NativeInjectJob {
    HWND owner = nullptr;
    DWORD pid = 0;
    std::wstring name;
    std::string path;
    bool manualMap = false;
    std::wstring cleanupPath; // non-empty only for a launcher-fetched private build
};
struct NativeInjectResult {
    bool success = false;
    DWORD pid = 0;
    std::wstring name;
    bool manualMap = false;
    std::wstring cleanupPath;
    bool cleanupAttempted = false;
    bool cleanupSucceeded = false;
};

DWORD WINAPI NativeInjectionWorker(LPVOID parameter) {
    std::unique_ptr<NativeInjectJob> job(static_cast<NativeInjectJob*>(parameter));
    bool ok = job->manualMap ? Memory::InjectDLL(job->pid, job->path.c_str()) :
                               Memory::InjectLoadLibrary(job->pid, job->path.c_str());
    auto* result = new NativeInjectResult{};
    result->success = ok;
    result->pid = job->pid;
    result->name = job->name;
    result->manualMap = job->manualMap;
    result->cleanupPath = job->cleanupPath;
    if (ok && !job->cleanupPath.empty()) {
        result->cleanupAttempted = true;
        // This is best-effort cleanup after the backend reports success. Windows may
        // keep an image section open; in that case we report that deletion did not occur.
        result->cleanupSucceeded = DeleteFileW(job->cleanupPath.c_str()) != FALSE ||
                                   GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    if (!PostMessageW(job->owner, kInjectionFinished, 0, reinterpret_cast<LPARAM>(result)))
        delete result;
    return 0;
}

bool StartNativeInjection(DWORD pid, const std::wstring& name, const std::wstring& dll,
                          bool manualMap, const std::wstring& cleanupPath = L"") {
    if (dll.empty()) {
        AppendInjectorLog(L"Choose a DLL file first.");
        return false;
    }
    const DWORD attr = GetFileAttributesW(dll.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        AppendInjectorLog(L"Selected DLL file does not exist.");
        return false;
    }
    if (dll.size() >= MAX_PATH) {
        AppendInjectorLog(L"DLL path is too long for this version of the DLLium backend.");
        return false;
    }
    BOOL fallbackUsed = FALSE;
    const int count = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS,
        dll.c_str(), -1, nullptr, 0, nullptr, &fallbackUsed);
    if (count <= 0 || fallbackUsed) {
        AppendInjectorLog(L"DLL path contains characters not supported by this backend.");
        return false;
    }
    std::string ansi(static_cast<size_t>(count), '\0');
    if (!WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS,
            dll.c_str(), -1, ansi.data(), count, nullptr, &fallbackUsed) || fallbackUsed) {
        AppendInjectorLog(L"Could not convert DLL file path.");
        return false;
    }
    auto* job = new NativeInjectJob{g.hwnd, pid, name, std::move(ansi), manualMap, cleanupPath};
    HANDLE worker = CreateThread(nullptr, 0, NativeInjectionWorker, job, 0, nullptr);
    if (!worker) {
        delete job;
        AppendInjectorLog(L"Failed to start injection worker.");
        return false;
    }
    CloseHandle(worker);
    g.injectorBusy = true;
    g.injectorStatus = L"In progress";
    g.status = L"Injection started for " + name + L" (PID " + std::to_wstring(pid) + L")";
    AppendInjectorLog(g.status + (manualMap ? L" [Manual map]" : L" [LoadLibrary]"));
    Refresh();
    return true;
}

void InjectFromNativePage() {
    if (g.injectorBusy || g.downloadBusy || !g.processList) return;
    int selected = ListView_GetNextItem(g.processList, -1, LVNI_SELECTED);
    if (selected < 0) { AppendInjectorLog(L"Select a process first."); return; }
    LVITEMW item{}; item.mask = LVIF_PARAM; item.iItem = selected;
    if (!ListView_GetItem(g.processList, &item) || item.lParam < 0 ||
        static_cast<size_t>(item.lParam) >= g.processes.size()) {
        AppendInjectorLog(L"The selected process is no longer available. Refresh the list.");
        return;
    }
    const auto process = g.processes[static_cast<size_t>(item.lParam)];
    const std::wstring dll = GetControlText(g.dllPath);

    // Empty path means the user wants the private build. Fetch it now, verify the
    // server's SHA-256, and continue into the existing injection worker automatically.
    if (dll.empty()) {
        if (!g.authenticated || g.deviceToken.empty() || g.deviceHwid.empty()) {
            AppendInjectorLog(L"Sign in again before downloading the private DLL.");
            return;
        }
        StartRemoteDownload(true, process.pid, process.name, g.manualMap);
        return;
    }

    const DWORD attr = GetFileAttributesW(dll.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        // If the path was the previous private download and cleanup removed it,
        // transparently fetch a fresh copy. User-browsed paths still report an error.
        if (g.currentDllIsPrivateDownload && g.authenticated &&
            !g.deviceToken.empty() && !g.deviceHwid.empty()) {
            SetWindowTextW(g.dllPath, L"");
            StartRemoteDownload(true, process.pid, process.name, g.manualMap);
        } else {
            AppendInjectorLog(L"Selected DLL file does not exist.");
        }
        return;
    }

    const std::wstring cleanup = g.currentDllIsPrivateDownload ? dll : L"";
    StartNativeInjection(process.pid, process.name, dll, g.manualMap, cleanup);
}

float ReadCpuPercent() {
    static ULARGE_INTEGER lastIdle{}, lastKernel{}, lastUser{};
    static bool initialized = false;
    FILETIME idle{}, kernel{}, user{};
    if (!GetSystemTimes(&idle, &kernel, &user)) return g.cpuPercent;
    ULARGE_INTEGER a{}, b{}, c{};
    a.LowPart = idle.dwLowDateTime; a.HighPart = idle.dwHighDateTime;
    b.LowPart = kernel.dwLowDateTime; b.HighPart = kernel.dwHighDateTime;
    c.LowPart = user.dwLowDateTime; c.HighPart = user.dwHighDateTime;
    float usage = 0;
    if (initialized) {
        ULONGLONG idleDelta = a.QuadPart - lastIdle.QuadPart;
        ULONGLONG total = (b.QuadPart - lastKernel.QuadPart) +
                          (c.QuadPart - lastUser.QuadPart);
        if (total) usage = 100.0f * (1.0f - static_cast<float>(idleDelta) / static_cast<float>(total));
    }
    lastIdle = a; lastKernel = b; lastUser = c;
    initialized = true;
    return std::clamp(usage, 0.0f, 100.0f);
}

void UpdateSystemMetrics() {
    g.cpuPercent = ReadCpuPercent();
    MEMORYSTATUSEX memory{}; memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        g.memoryTotalMb = static_cast<float>(memory.ullTotalPhys / (1024 * 1024));
        g.memoryUsedMb = static_cast<float>((memory.ullTotalPhys - memory.ullAvailPhys) / (1024 * 1024));
    }
    std::move(g.cpuHistory.begin() + 1, g.cpuHistory.end(), g.cpuHistory.begin());
    g.cpuHistory.back() = g.cpuPercent;
    std::move(g.memoryHistory.begin() + 1, g.memoryHistory.end(), g.memoryHistory.begin());
    g.memoryHistory.back() = g.memoryUsedMb;
    ++g.metricsSamples;
    if (g.page == 4) InvalidateRect(g.hwnd, nullptr, FALSE);
}

void SetInjectorPageVisibility() {
    const int mode = (g.authenticated && g.page == 4) ? SW_SHOW : SW_HIDE;
    for (HWND control : {g.processList, g.processSearch, g.dllPath, g.activityLog})
        if (control) ShowWindow(control, mode);
}

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

// UTF-8 encodes and JSON-escapes user text so quotes, backslashes and non-ASCII
// characters in passwords can't break (or inject into) the request body.
std::string JsonEscape(const std::wstring& w) {
    std::string in = Utf8(w), out;
    out.reserve(in.size() + 8);
    for (const unsigned char c : in) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof(buf), "\\u%04x", c); out += buf; }
            else out += static_cast<char>(c);
        }
    }
    if (!in.empty()) SecureZeroMemory(in.data(), in.size());
    return out;
}

// Stable per-PC id (Windows MachineGuid). The server only stores a hash of it.
std::wstring DeviceId() {
    HKEY key = nullptr;
    std::wstring id;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", 0,
                      KEY_READ | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS) {
        wchar_t buffer[128] = {};
        DWORD size = sizeof(buffer) - sizeof(wchar_t), type = 0;
        if (RegQueryValueExW(key, L"MachineGuid", nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size) == ERROR_SUCCESS &&
            type == REG_SZ) id = buffer;
        RegCloseKey(key);
    }
    return id.size() >= 8 ? L"sw-" + id : L"";
}

DWORD WINAPI ValidateKeyThread(LPVOID parameter) {
    std::unique_ptr<AuthJob> job(static_cast<AuthJob*>(parameter));
    auto result = std::make_unique<AuthResult>();
    const bool lifetime = job->mode == 1;
    HINTERNET session = WinHttpOpen(L"Silverware-Launcher/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) result->message = L"Could not initialise secure networking.";
    HINTERNET connection = session ? WinHttpConnect(session, kAuthHost, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    if (session && !connection) result->message = L"Could not connect to the authentication server.";
    // LIFETIME = account login. 24 HOUR = key check that only accepts 24-hour keys.
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"POST",
        lifetime ? L"/api/login" : L"/api/validate", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (connection && !request) result->message = L"Could not create the secure request.";
    if (request) {
        DWORD timeout = 12000;
        WinHttpSetTimeouts(request, timeout, timeout, timeout, timeout);
        std::string body = lifetime
            ? "{\"username\":\"" + JsonEscape(job->email) + "\",\"password\":\"" + JsonEscape(job->password) +
              "\",\"client\":\"launcher\",\"hwid\":\"" + JsonEscape(job->hwid) + "\"}"
            : "{\"key\":\"" + JsonEscape(job->key) + "\",\"expect\":\"free24\",\"hwid\":\"" + JsonEscape(job->hwid) + "\"}";
        const wchar_t* headers = L"Content-Type: application/json\r\n";
        BOOL sent = WinHttpSendRequest(request, headers, static_cast<DWORD>(-1L),
            const_cast<char*>(body.c_str()), static_cast<DWORD>(body.size()),
            static_cast<DWORD>(body.size()), 0);
        if (!body.empty()) SecureZeroMemory(body.data(), body.size());
        if (sent && WinHttpReceiveResponse(request, nullptr)) {
            DWORD status = 0, size = sizeof(status);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
            std::string responseBody;
            char buffer[1024]; DWORD got = 0;
            while (WinHttpReadData(request, buffer, sizeof(buffer), &got) && got)
                responseBody.append(buffer, got);
            const auto has = [&](const char* needle) { return responseBody.find(needle) != std::string::npos; };
            const bool valid = status == 200 && has("\"valid\":true");
            const bool planOk = has(lifetime ? "\"plan\":\"lifetime\"" : "\"plan\":\"free24\"");
            const std::string token = JsonStringField(responseBody, "deviceToken");
            const bool tokenOk = token.size() == 64 &&
                token.find_first_not_of("0123456789abcdef") == std::string::npos;
            if (valid && planOk && tokenOk) {
                result->valid = true;
                result->plan = lifetime ? L"lifetime" : L"free24";
                result->deviceToken.assign(token.begin(), token.end());
                result->deviceHwid = job->hwid;
                result->message = L"Access granted. Private DLL downloads enabled.";
            } else if (valid && planOk && !tokenOk) {
                result->message = L"Sign-in succeeded but the server did not issue a device download token. Check the Worker deployment.";
            } else if (status == 429 || has("rate_limited")) {
                result->message = L"Too many attempts. Wait a few minutes and try again.";
            } else if (has("hwid_mismatch")) {
                result->message = L"This licence is already activated on another PC. Ask support to reset it.";
            } else if (has("wrong_plan")) {
                result->message = L"That is not a 24-hour key. Lifetime access uses the LIFETIME screen.";
            } else if (has("no_license")) {
                result->message = L"Signed in, but this account has no active lifetime licence.";
            } else if (lifetime && (status == 401 || has("bad_credentials"))) {
                result->message = L"Incorrect username or password.";
            } else if (!lifetime && status == 200) {
                result->message = L"That key is invalid, expired or revoked.";
            } else {
                result->message = L"Authentication failed. Please try again.";
            }
        } else result->message = L"Could not reach the authentication server. Check your connection.";
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    if (!job->password.empty()) SecureZeroMemory(job->password.data(), job->password.size() * sizeof(wchar_t));
    PostMessageW(job->hwnd, kAuthFinished, 0, reinterpret_cast<LPARAM>(result.release()));
    return 0;
}

std::wstring ControlText(HWND control) {
    if (!control) return L"";
    const int length = GetWindowTextLengthW(control);
    if (length < 1) return L"";
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    text.resize(static_cast<size_t>(length));
    return text;
}

void StartKeyValidation() {
    if (g.authBusy || g.authenticated || !g.authButton) return;
    auto job = std::make_unique<AuthJob>();
    job->hwnd = g.hwnd;
    job->mode = g.authMode;
    job->hwid = DeviceId();
    if (job->hwid.empty()) { g.authMessage = L"Could not read this PC's device ID."; Refresh(); return; }
    if (g.authMode == 0) {
        std::wstring key = ControlText(g.authKey);
        if (key.empty() || key.size() > 100) { g.authMessage = L"Enter your 24-hour key."; Refresh(); return; }
        for (wchar_t ch : key) {
            if (!((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z') ||
                  (ch >= L'0' && ch <= L'9') || ch == L'-')) {
                g.authMessage = L"The key contains unsupported characters."; Refresh(); return;
            }
        }
        job->key = std::move(key);
    } else {
        std::wstring email = ControlText(g.authEmail);
        while (!email.empty() && iswspace(email.front())) email.erase(email.begin());
        while (!email.empty() && iswspace(email.back())) email.pop_back();
        std::wstring password = ControlText(g.authPassword);
        if (email.size() < 3 || email.size() > 254) {
            g.authMessage = L"Enter your Silverware username."; Refresh(); return;
        }
        if (password.empty() || password.size() > 200) { g.authMessage = L"Enter your password."; Refresh(); return; }
        job->email = std::move(email);
        job->password = std::move(password);
    }
    HANDLE thread = CreateThread(nullptr, 0, ValidateKeyThread, job.get(), 0, nullptr);
    if (!thread) { g.authMessage = L"Could not start the login request."; Refresh(); return; }
    job.release(); CloseHandle(thread);
    g.authBusy = true;
    g.authMessage = L"";
    EnableWindow(g.authButton, FALSE);
    Refresh();
}

// Shows only the controls that belong to the current login screen (or the injector once signed in).
void SetAuthenticatedVisibility() {
    const bool login = !g.authenticated;
    const bool keyScreen = login && g.authMode == 0;
    const bool accountScreen = login && g.authMode == 1;
    if (g.authKey) ShowWindow(g.authKey, keyScreen ? SW_SHOW : SW_HIDE);
    if (g.authEmail) ShowWindow(g.authEmail, accountScreen ? SW_SHOW : SW_HIDE);
    if (g.authPassword) ShowWindow(g.authPassword, accountScreen ? SW_SHOW : SW_HIDE);
    if (g.authButton) {
        MoveWindow(g.authButton, 480, g.authMode == 0 ? 500 : 550, 400, 46, TRUE);
        SetWindowTextW(g.authButton, g.authMode == 0 ? L"ACTIVATE" : L"SIGN IN");
        ShowWindow(g.authButton, login ? SW_SHOW : SW_HIDE);
    }
    const int mode = (g.authenticated && g.page == 4) ? SW_SHOW : SW_HIDE;
    for (HWND control : {g.processList, g.processSearch, g.dllPath, g.activityLog})
        if (control) ShowWindow(control, mode);
}

void SetAuthMode(int mode) {
    if (g.authBusy || g.authenticated) return;
    g.authMode = std::clamp(mode, 0, 1);
    g.authMessage = g.authMode == 0 ? L"Enter your 24-hour key to continue."
                                    : L"Sign in to use your lifetime licence.";
    SetAuthenticatedVisibility();
    HWND focus = g.authMode == 0 ? g.authKey : (ControlText(g.authEmail).empty() ? g.authEmail : g.authPassword);
    if (focus) SetFocus(focus);
    SavePreferences();
    Refresh();
}

// Enter submits; Tab moves between email and password.
LRESULT CALLBACK AuthEditProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR) {
    if (message == WM_CHAR && wparam == VK_RETURN) { StartKeyValidation(); return 0; }
    if (message == WM_CHAR && wparam == VK_TAB) return 0;
    if (message == WM_KEYDOWN && wparam == VK_TAB) {
        if (hwnd == g.authEmail && g.authPassword) SetFocus(g.authPassword);
        else if (hwnd == g.authPassword && g.authEmail) SetFocus(g.authEmail);
        return 0;
    }
    return DefSubclassProc(hwnd, message, wparam, lparam);
}

void CreateInjectorNativeControls() {
    g.controlFont = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g.inputBrush = CreateSolidBrush(RGB(25, 30, 37));
    const auto makeAuthEdit = [&](int id, DWORD style, int x, int y, int w, int h) -> HWND {
        HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | style,
            x, y, w, h, g.hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.instance, nullptr);
        if (edit) {
            SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(g.controlFont), TRUE);
            SetWindowSubclass(edit, AuthEditProc, static_cast<UINT_PTR>(id), 0);
        }
        return edit;
    };
    g.authKey = makeAuthEdit(kIdAuthKey, 0, 480, 435, 400, 40);
    g.authEmail = makeAuthEdit(kIdAuthEmail, 0, 480, 424, 400, 36);
    g.authPassword = makeAuthEdit(kIdAuthPassword, ES_PASSWORD, 480, 492, 400, 36);
    g.authButton = CreateWindowExW(0, L"BUTTON", L"ACTIVATE",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 480, 500, 400, 46, g.hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdAuthButton)), g.instance, nullptr);
    if (g.authKey) { SendMessageW(g.authKey, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"SILVERWARE-XXXXXX-XXXXXX-XXXXXX-XXXXXX")); SendMessageW(g.authKey, EM_LIMITTEXT, 100, 0); }
    if (g.authEmail) {
        SendMessageW(g.authEmail, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Your username"));
        SendMessageW(g.authEmail, EM_LIMITTEXT, 254, 0); // holds the username
        wchar_t saved[260] = {};
        GetPrivateProfileStringW(L"Launcher", L"LifetimeUsername", L"", saved, 260, g.prefsFile.c_str());
        SetWindowTextW(g.authEmail, saved);
    }
    if (g.authPassword) { SendMessageW(g.authPassword, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Password")); SendMessageW(g.authPassword, EM_LIMITTEXT, 200, 0); }
    if (g.authButton) SendMessageW(g.authButton, WM_SETFONT, reinterpret_cast<WPARAM>(g.controlFont), TRUE);
    g.authMessage = g.authMode == 0 ? L"Enter your 24-hour key to continue." : L"Sign in to use your lifetime licence.";
    const auto addEdit = [&](int id, DWORD style, int x, int y, int w, int h) -> HWND {
        HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | style, x, y, w, h, g.hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.instance, nullptr);
        if (control) SendMessageW(control, WM_SETFONT,
                                reinterpret_cast<WPARAM>(g.controlFont), TRUE);
        return control;
    };
    g.processSearch = addEdit(kIdSearch, ES_AUTOHSCROLL, 322, 165, 402, 33);
    g.dllPath = addEdit(kIdDllPath, ES_AUTOHSCROLL, 965, 213, 240, 33);
    g.activityLog = addEdit(kIdActivityLog,
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
        965, 580, 329, 139);
    g.processList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | LVS_REPORT | LVS_SINGLESEL |
        LVS_SHOWSELALWAYS, 322, 208, 581, 329, g.hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdProcessList)), g.instance, nullptr);
    if (g.processList) {
        SendMessageW(g.processList, WM_SETFONT,
                     reinterpret_cast<WPARAM>(g.controlFont), TRUE);
        ListView_SetExtendedListViewStyle(g.processList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        ListView_SetBkColor(g.processList, RGB(25, 30, 37));
        ListView_SetTextBkColor(g.processList, RGB(25, 30, 37));
        ListView_SetTextColor(g.processList, RGB(225, 232, 239));
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        column.pszText = const_cast<LPWSTR>(L"Process"); column.cx = 344;
        ListView_InsertColumn(g.processList, 0, &column);
        column.pszText = const_cast<LPWSTR>(L"PID"); column.cx = 106;
        ListView_InsertColumn(g.processList, 1, &column);
        column.pszText = const_cast<LPWSTR>(L"Arch"); column.cx = 109;
        ListView_InsertColumn(g.processList, 2, &column);
        SetWindowTheme(g.processList, L"Explorer", nullptr);
    }
    if (g.processSearch) SendMessageW(g.processSearch, EM_SETCUEBANNER,
                                     TRUE, reinterpret_cast<LPARAM>(L"Search processes or PID..."));
    if (g.dllPath) SendMessageW(g.dllPath, EM_SETCUEBANNER,
                               TRUE, reinterpret_cast<LPARAM>(L"C:\\Path\\YourModule.dll"));
    RefreshProcessList();
    AppendInjectorLog(L"DLLium native panel initialized.");
    SetInjectorPageVisibility();
    SetAuthenticatedVisibility();
}

// ============================================================================
//                  YOUR CUSTOM CODE AREA (SAFE PLACEHOLDER)
// ============================================================================
// This function runs when you click "Run custom action" on the Home screen.
// Silverware does not modify DLLium's pre-existing injection implementation.
// Keep the closing brace below when adding your own launcher functionality.
void RunCustomAction() {
    g.status = L"No custom action configured. Edit RunCustomAction() in main.cpp.";

    // ====================== YOUR CODE STARTS HERE ==========================

    // Add your custom launcher action here.
    // Keep this code inside RunCustomAction().

    // ======================= YOUR CODE ENDS HERE ===========================
}

void Activate(const std::wstring& id) {
    // Login-screen actions work before sign-in.
    if (id.rfind(L"auth_tab:", 0) == 0) { SetAuthMode(id.back() == L'1' ? 1 : 0); return; }
    if (id == L"link_free") { OpenWithShell(std::wstring(kSiteUrl) + L"/sponsor.html"); return; }
    if (id == L"link_account") { OpenWithShell(std::wstring(kSiteUrl) + L"/login.html?mode=register"); return; }
    if (!g.authenticated) return;
    if (id.rfind(L"nav:", 0) == 0) {
        try { g.page = std::clamp(std::stoi(id.substr(4)), 0, 4); }
        catch (...) { g.page = 0; }
        SetInjectorPageVisibility();
        SavePreferences();
    } else if (id.rfind(L"profile:", 0) == 0) {
        try { g.selectedProfile = std::clamp(std::stoi(id.substr(8)), 0, 2); }
        catch (...) { g.selectedProfile = 0; }
        g.status = std::wstring(ProfileNames()[g.selectedProfile]) + L" selected.";
    } else if (id == L"launch") {
        if (g.confirmLaunch && MessageBoxW(g.hwnd, L"Launch Counter-Strike 2 through Steam?", kTitle,
                                           MB_ICONQUESTION | MB_YESNO) != IDYES) return;
        const bool ok = OpenWithShell(L"steam://rungameid/730");
        g.status = ok ? L"Launch request sent to Steam." : L"Couldn't open Steam. Is Steam installed?";
    } else if (id == L"injector_cs2") {
        SelectCs2Process();
    } else if (id == L"injector_refresh") {
        RefreshProcessList();
    } else if (id == L"injector_browse") {
        BrowseInjectorDll();
    } else if (id == L"remote_fetch") {
        StartRemoteDownload();
    } else if (id == L"mode_normal" || id == L"mode_manual") {
        if (!g.injectorBusy) g.manualMap = id == L"mode_manual";
    } else if (id == L"injector_inject") {
        InjectFromNativePage();
    } else if (id == L"injector_clear") {
        if (g.activityLog) SetWindowTextW(g.activityLog, L"");
    } else if (id == L"custom_action") {
        RunCustomAction();
    } else if (id == L"folder") {
        g.status = OpenWithShell(g.appdataDir.wstring()) ? L"Opened Silverware config folder." : L"Could not open config folder.";
    } else if (id == L"open_profile") {
        const fs::path profile = ProfilePaths()[g.selectedProfile];
        std::error_code ec;
        if (!fs::is_regular_file(profile, ec)) {
            g.status = L"Selected INI does not exist yet. Save a profile from your menu first.";
        } else {
            g.status = OpenWithShell(profile.wstring()) ? L"Opening selected profile." : L"Unable to open profile in its default editor.";
        }
    } else if (id == L"backup") {
        BackupProfiles();
    } else if (id == L"silver" || id == L"blue") {
        g.blueAccent = (id == L"blue");
        g.status = L"Accent colour saved.";
        SavePreferences();
    } else if (id == L"confirm") {
        g.confirmLaunch = !g.confirmLaunch;
        g.status = L"Launch confirmation preference saved.";
        SavePreferences();
    } else if (id == L"remember") {
        g.rememberPage = !g.rememberPage;
        g.status = L"Remember-page preference saved.";
        SavePreferences();
    }
}

std::wstring HitAt(int x, int y) {
    for (auto it = g.hitboxes.rbegin(); it != g.hitboxes.rend(); ++it) {
        const RectF& r = it->bounds;
        if (x >= r.X && x < r.GetRight() && y >= r.Y && y < r.GetBottom()) return it->id;
    }
    return L"";
}
void Refresh() { if (g.hwnd) InvalidateRect(g.hwnd, nullptr, FALSE); }

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CREATE:
        g.hwnd = hwnd;
        InitPaths();
        LoadPreferences();
        LoadEmbeddedLogo();
        CreateInjectorNativeControls();
        UpdateSystemMetrics();
        SetTimer(hwnd, kMetricsTimer, 1000, nullptr);
        return 0;
    case WM_TIMER:
        if (wparam == kMetricsTimer) UpdateSystemMetrics();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wparam) == kIdAuthButton && HIWORD(wparam) == BN_CLICKED) {
            StartKeyValidation();
            return 0;
        }
        if ((LOWORD(wparam) == kIdAuthKey || LOWORD(wparam) == kIdAuthEmail || LOWORD(wparam) == kIdAuthPassword) &&
            HIWORD(wparam) == EN_UPDATE) {
            if (!g.authBusy) g.authMessage = g.authMode == 0 ? L"Press ACTIVATE to validate your key."
                                                             : L"Press SIGN IN to log in.";
            Refresh();
            return 0;
        }
        if (LOWORD(wparam) == kIdSearch && HIWORD(wparam) == EN_CHANGE) {
            PopulateProcessList();
            return 0;
        }
        break;
    case WM_NOTIFY:
        if (lparam && reinterpret_cast<NMHDR*>(lparam)->idFrom == kIdProcessList &&
            reinterpret_cast<NMHDR*>(lparam)->code == LVN_ITEMCHANGED) {
            auto* notification = reinterpret_cast<NMLISTVIEW*>(lparam);
            if ((notification->uChanged & LVIF_STATE) &&
                (notification->uNewState & LVIS_SELECTED) && notification->lParam >= 0 &&
                static_cast<size_t>(notification->lParam) < g.processes.size()) {
                const auto& process = g.processes[static_cast<size_t>(notification->lParam)];
                g.status = L"Selected " + process.name + L" (PID " +
                           std::to_wstring(process.pid) + L")";
                Refresh();
            }
            return 0;
        }
        break;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        const HWND control = reinterpret_cast<HWND>(lparam);
        if (control == g.processSearch || control == g.dllPath || control == g.activityLog ||
            control == g.authKey || control == g.authEmail || control == g.authPassword) {
            HDC dc = reinterpret_cast<HDC>(wparam);
            SetTextColor(dc, RGB(228, 233, 240));
            SetBkColor(dc, RGB(25, 30, 37));
            return reinterpret_cast<LRESULT>(g.inputBrush);
        }
        break;
    }
    case kAuthFinished: {
        std::unique_ptr<AuthResult> result(reinterpret_cast<AuthResult*>(lparam));
        g.authBusy = false;
        g.authenticated = result->valid;
        g.authPlan = result->plan;
        g.deviceToken = result->deviceToken;
        g.deviceHwid = result->deviceHwid;
        if (g.authenticated && g.authPassword) SetWindowTextW(g.authPassword, L""); // never keep the password around
        g.authMessage = result->message; // set after clearing: clearing the box fires EN_UPDATE
        if (g.authButton) EnableWindow(g.authButton, TRUE);
        if (g.authenticated) {
            g.status = g.authPlan == L"lifetime" ? L"Signed in  |  Lifetime access" : L"Signed in  |  24-hour pass";
            SetAuthenticatedVisibility();
            SetFocus(g.hwnd);
        }
        Refresh();
        return 0;
    }
    case kRemoteDownloadFinished: {
        std::unique_ptr<RemoteDownloadResult> result(reinterpret_cast<RemoteDownloadResult*>(lparam));
        const bool continueToInject = g.injectAfterDownload;
        const DWORD targetPid = g.pendingInjectPid;
        const std::wstring targetName = g.pendingInjectName;
        const bool targetManualMap = g.pendingInjectManualMap;
        g.injectAfterDownload = false;
        g.pendingInjectPid = 0;
        g.pendingInjectName.clear();
        g.pendingInjectManualMap = false;
        g.downloadBusy = false;
        g.downloadStatus = result->success ? L"Verified download ready" : L"Download failed";
        if (result->success && g.dllPath) {
            g.currentDllIsPrivateDownload = true;
            SetWindowTextW(g.dllPath, result->path.c_str());
            if (continueToInject) {
                AppendInjectorLog(L"SHA-256 verification passed. Continuing automatically to injection...");
                if (!StartNativeInjection(targetPid, targetName, result->path,
                                          targetManualMap, result->path)) {
                    g.injectorStatus = L"Ready - injection not started";
                    g.status = L"The DLL downloaded and verified, but injection could not be started.";
                }
            } else {
                g.status = L"Private DLL downloaded and SHA-256 verified.";
            }
        } else {
            g.currentDllIsPrivateDownload = false;
            g.status = result->message;
            if (continueToInject) g.injectorStatus = L"Download failed";
        }
        AppendInjectorLog(result->message);
        Refresh();
        return 0;
    }
    case kInjectionFinished: {
        std::unique_ptr<NativeInjectResult> result(reinterpret_cast<NativeInjectResult*>(lparam));
        g.injectorBusy = false;
        g.injectorStatus = result->success ? L"Success" : L"Failed";
        g.status = result->success ? L"DLL operation completed successfully." :
                                    L"DLL operation failed; check permissions, architecture and file.";
        AppendInjectorLog(std::wstring(result->success ? L"SUCCESS: " : L"FAILED: ") +
            result->name + L" (PID " + std::to_wstring(result->pid) + L")");
        if (result->success && result->cleanupAttempted) {
            if (result->cleanupSucceeded) {
                const std::wstring currentPath = GetControlText(g.dllPath);
                if (_wcsicmp(currentPath.c_str(), result->cleanupPath.c_str()) == 0)
                    SetWindowTextW(g.dllPath, L"");
                g.currentDllIsPrivateDownload = false;
                g.downloadStatus = L"Temporary DLL deleted";
                AppendInjectorLog(L"Temporary downloaded DLL deleted from disk.");
            } else {
                AppendInjectorLog(L"Injection succeeded, but Windows did not allow the temporary DLL to be deleted. Remove it manually after closing the target process.");
            }
        }
        Refresh();
        return 0;
    }
    case WM_ERASEBKGND: return 1; // double buffered WM_PAINT
    case WM_MOUSEMOVE: {
        const std::wstring now = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        if (now != g.hovered) { g.hovered = now; Refresh(); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        g.pressed = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        SetCapture(hwnd);
        Refresh();
        return 0;
    case WM_LBUTTONUP: {
        const std::wstring released = HitAt(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        const std::wstring clicked = (released == g.pressed) ? released : L"";
        g.pressed.clear();
        if (GetCapture() == hwnd) ReleaseCapture();
        if (!clicked.empty()) Activate(clicked);
        Refresh();
        return 0;
    }
    case WM_KEYDOWN:
        if (!g.authenticated) { if (wparam == VK_RETURN) StartKeyValidation(); return 0; }
        if (wparam == VK_ESCAPE && g.page != 0) { g.page = 0; SetInjectorPageVisibility(); SavePreferences(); Refresh(); }
        else if (wparam == VK_F5) { if (g.page == 4) RefreshProcessList(); Refresh(); }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC screen = BeginPaint(hwnd, &ps);
        if (!screen) return 0;
        RECT r;
        GetClientRect(hwnd, &r);
        const int w = r.right - r.left, h = r.bottom - r.top;
        HDC mem = CreateCompatibleDC(screen);
        HBITMAP surface = CreateCompatibleBitmap(screen, w, h);
        if (mem && surface) {
            HGDIOBJ old = SelectObject(mem, surface);
            {
                Graphics canvas(mem);
                canvas.SetSmoothingMode(SmoothingModeAntiAlias);
                canvas.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                if (g.authenticated) DrawUI(canvas); else DrawLoginUI(canvas);
                canvas.Flush(FlushIntentionSync);
            }
            BitBlt(screen, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
        }
        if (surface) DeleteObject(surface);
        if (mem) DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY:
        SavePreferences();
        KillTimer(hwnd, kMetricsTimer);
        if (g.authKey) { DestroyWindow(g.authKey); g.authKey = nullptr; }
        if (g.authButton) { DestroyWindow(g.authButton); g.authButton = nullptr; }
        if (g.authEmail) { DestroyWindow(g.authEmail); g.authEmail = nullptr; }
        if (g.authPassword) { DestroyWindow(g.authPassword); g.authPassword = nullptr; }
        if (g.controlFont) { DeleteObject(g.controlFont); g.controlFont = nullptr; }
        if (g.inputBrush) { DeleteObject(g.inputBrush); g.inputBrush = nullptr; }
        g.logo.reset();
        if (g.logoStream) { g.logoStream->Release(); g.logoStream = nullptr; }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    ULONG_PTR gdiplusToken = 0;
    GdiplusStartupInput gdiplusStartup;
    if (GdiplusStartup(&gdiplusToken, &gdiplusStartup, nullptr) != Ok) {
        MessageBoxW(nullptr, L"Could not initialise Windows graphics.", kTitle, MB_ICONERROR);
        return 1;
    }
    g.instance = instance;
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) { GdiplusShutdown(gdiplusToken); return 1; }
    RECT rect = {0, 0, kWidth, kHeight};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&rect, style, FALSE, 0);
    HWND hwnd = CreateWindowExW(0, kWindowClass, kTitle, style,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) { GdiplusShutdown(gdiplusToken); return 1; }
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    GdiplusShutdown(gdiplusToken);
    return static_cast<int>(msg.wParam);
}
