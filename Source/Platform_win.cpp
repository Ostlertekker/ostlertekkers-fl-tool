#include "Platform.h"       // JUCE zuerst, dann Windows
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <map>

namespace
{
    // Ist der Prozess FL Studio (FL64.exe / FL.exe)? Der Zwischenspeicher gilt nur fuer EINE Suche,
    // denn Windows vergibt Prozess-IDs neu - ein dauerhafter Speicher haelt sonst ein anderes
    // Programm fuer FL (dann kaeme das FL Tool nach dem Beenden von FL nicht zurueck).
    using PidCache = std::map<DWORD, bool>;

    bool isFLProcess (DWORD pid, PidCache& cache)
    {
        auto it = cache.find (pid);
        if (it != cache.end()) return it->second;

        bool isFL = false;
        if (HANDLE h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid))
        {
            wchar_t path[MAX_PATH];
            DWORD size = MAX_PATH;
            if (QueryFullProcessImageNameW (h, 0, path, &size))
            {
                auto name = juce::File (juce::String (path)).getFileName().toLowerCase();
                isFL = (name == "fl.exe" || (name.startsWith ("fl64") && name.endsWith (".exe")))      /* auch "FL64 (scaled).exe", Beta */;
            }
            CloseHandle (h);
        }
        cache[pid] = isFL;
        return isFL;
    }

    struct Search
    {
        Platform::FLWindow result;
        HWND best = nullptr;
        long long bestArea = 0;
        PidCache cache;
    };

    BOOL CALLBACK visit (HWND hwnd, LPARAM param)
    {
        auto* s = reinterpret_cast<Search*> (param);
        if (GetWindow (hwnd, GW_OWNER) != nullptr)
            return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId (hwnd, &pid);
        if (! isFLProcess (pid, s->cache))
            return TRUE;
        s->result.running = true;
        if (! IsWindowVisible (hwnd) || IsIconic (hwnd))
            return TRUE;
        RECT r;
        if (! GetWindowRect (hwnd, &r))
            return TRUE;
        long long area = (long long) (r.right - r.left) * (r.bottom - r.top);
        if (area > s->bestArea && (r.right - r.left) > 300 && (r.bottom - r.top) > 200)
        {
            s->bestArea = area;
            s->best = hwnd;
            s->result.bounds = { (int) r.left, (int) r.top, (int) (r.right - r.left), (int) (r.bottom - r.top) };
        }
        return TRUE;
    }
}

Platform::FLWindow Platform::findFL()
{
    Search s;
    EnumWindows (visit, reinterpret_cast<LPARAM> (&s));
    if (s.best != nullptr)
    {
        s.result.found = true;
        s.result.bounds = juce::Desktop::getInstance().getDisplays().physicalToLogical (s.result.bounds);
        DWORD fgPid = 0;
        GetWindowThreadProcessId (GetForegroundWindow(), &fgPid);
        s.result.frontmost = isFLProcess (fgPid, s.cache);
    }
    return s.result;
}

bool Platform::makeOverlayWindow (juce::Component&)
{
    // Klick-Durchlass und "immer oben" erledigt JUCE ueber die Fenster-Flags
    return true;
}

void Platform::setPinned (juce::Component&, bool) {}
void Platform::matchTitleBar (juce::Component& w, juce::Colour c)
{
    auto h = (HWND) w.getWindowHandle();
    if (h == nullptr) return;
    static const HMODULE dwm = LoadLibraryExW (L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using Set = HRESULT (WINAPI*) (HWND, DWORD, LPCVOID, DWORD);
    static const auto set = dwm != nullptr ? reinterpret_cast<Set> (reinterpret_cast<void*> (GetProcAddress (dwm, "DwmSetWindowAttribute"))) : nullptr;
    if (set == nullptr) return;
    const BOOL dark = TRUE; const COLORREF col = RGB (c.getRed(), c.getGreen(), c.getBlue());
    set (h, 20, &dark, sizeof (dark));          // DWMWA_USE_IMMERSIVE_DARK_MODE, aeltere Windows-Versionen lehnen es einfach ab
    set (h, 35, &col, sizeof (col));            // DWMWA_CAPTION_COLOR (Windows 11)
}
bool Platform::isOnTop (juce::Component& w)
{
    auto h = (HWND) w.getWindowHandle();
    return h != nullptr && (GetWindowLongPtr (h, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

void Platform::attachChildWindow (juce::Component& child, juce::Component& parent)
{
    // Besitzer-Fenster: liegt immer ueber dem Hauptfenster, wird mit ihm verdeckt und minimiert
    auto c = (HWND) child.getWindowHandle();
    auto p = (HWND) parent.getWindowHandle();
    if (c == nullptr || p == nullptr || c == p) return;
    if ((HWND) GetWindowLongPtrW (c, GWLP_HWNDPARENT) != p)
        SetWindowLongPtrW (c, GWLP_HWNDPARENT, (LONG_PTR) p);
}

namespace Platform
{
    juce::StringArray regSubKeys (const juce::String& path)
    {
        juce::StringArray out;
        HKEY k = nullptr;
        if (RegOpenKeyExW (HKEY_CURRENT_USER, path.toWideCharPointer(), 0, KEY_READ, &k) != ERROR_SUCCESS) return out;
        for (DWORD i = 0;; ++i)
        {
            wchar_t name[512]; DWORD len = 512;
            if (RegEnumKeyExW (k, i, name, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            out.add (juce::String (name, (size_t) len));
        }
        RegCloseKey (k);
        return out;
    }

    bool regRead (const juce::String& path, const juce::String& name, juce::String& value, juce::uint32& type)
    {
        HKEY k = nullptr;
        if (RegOpenKeyExW (HKEY_CURRENT_USER, path.toWideCharPointer(), 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
        DWORD t = 0, size = 0;
        bool ok = RegQueryValueExW (k, name.toWideCharPointer(), nullptr, &t, nullptr, &size) == ERROR_SUCCESS;
        if (ok)
        {
            juce::HeapBlock<BYTE> buf (size + 4, true);
            ok = RegQueryValueExW (k, name.toWideCharPointer(), nullptr, &t, buf, &size) == ERROR_SUCCESS;
            if (ok)
            {
                type = (juce::uint32) t;
                if (t == REG_DWORD && size >= 4) value = juce::String ((int) *reinterpret_cast<DWORD*> (buf.get()));
                else if (t == REG_SZ || t == REG_EXPAND_SZ) value = juce::String (reinterpret_cast<const wchar_t*> (buf.get()));
                else value = {};
            }
        }
        RegCloseKey (k);
        return ok;
    }

    bool regWrite (const juce::String& path, const juce::String& name, const juce::String& value, juce::uint32 type)
    {
        HKEY k = nullptr;
        if (RegCreateKeyExW (HKEY_CURRENT_USER, path.toWideCharPointer(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
        LONG res;
        if (type == REG_DWORD)
        {
            DWORD d = (DWORD) value.getIntValue();
            res = RegSetValueExW (k, name.toWideCharPointer(), 0, REG_DWORD, reinterpret_cast<const BYTE*> (&d), sizeof (d));
        }
        else
        {
            auto w = value.toWideCharPointer();
            res = RegSetValueExW (k, name.toWideCharPointer(), 0, type == REG_EXPAND_SZ ? REG_EXPAND_SZ : REG_SZ,
                                  reinterpret_cast<const BYTE*> (w), (DWORD) ((wcslen (w) + 1) * sizeof (wchar_t)));
        }
        RegCloseKey (k);
        return res == ERROR_SUCCESS;
    }

    bool regDelete (const juce::String& path, const juce::String& name)
    {
        HKEY k = nullptr;
        if (RegOpenKeyExW (HKEY_CURRENT_USER, path.toWideCharPointer(), 0, KEY_WRITE, &k) != ERROR_SUCCESS) return false;
        const LONG res = RegDeleteValueW (k, name.toWideCharPointer());
        RegCloseKey (k);
        return res == ERROR_SUCCESS;
    }

    void hapticTap() {}
    bool reduceMotion() { BOOL on = TRUE; return SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &on, 0) && ! on; }

    void onReopen (std::function<void()>) {}
}

#include "FLAudio_win.h"
