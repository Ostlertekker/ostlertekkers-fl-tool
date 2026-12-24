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
                isFL = (name == "fl64.exe" || name == "fl.exe" || name == "fl64 (scaled).exe");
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

void Platform::attachChildWindow (juce::Component& child, juce::Component& parent)
{
    // Besitzer-Fenster: liegt immer ueber dem Hauptfenster, wird mit ihm verdeckt und minimiert
    auto c = (HWND) child.getWindowHandle();
    auto p = (HWND) parent.getWindowHandle();
    if (c == nullptr || p == nullptr || c == p) return;
    if ((HWND) GetWindowLongPtrW (c, GWLP_HWNDPARENT) != p)
        SetWindowLongPtrW (c, GWLP_HWNDPARENT, (LONG_PTR) p);
}
