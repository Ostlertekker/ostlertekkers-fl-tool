#include "Platform.h"       // JUCE zuerst, dann Windows
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <map>

namespace
{
    // Merkt sich pro Prozess-ID, ob es FL Studio ist (FL64.exe / FL.exe)
    bool isFLProcess (DWORD pid)
    {
        static std::map<DWORD, bool> cache;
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
                isFL = (name == "fl64.exe" || name == "fl.exe");
            }
            CloseHandle (h);
        }
        if (cache.size() > 512) cache.clear();
        cache[pid] = isFL;
        return isFL;
    }

    struct Search
    {
        Platform::FLWindow result;
        HWND best = nullptr;
        long long bestArea = 0;
    };

    BOOL CALLBACK visit (HWND hwnd, LPARAM param)
    {
        auto* s = reinterpret_cast<Search*> (param);
        if (GetWindow (hwnd, GW_OWNER) != nullptr)
            return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId (hwnd, &pid);
        if (! isFLProcess (pid))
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
        s.result.frontmost = isFLProcess (fgPid);
    }
    return s.result;
}

bool Platform::makeOverlayWindow (juce::Component&)
{
    // Klick-Durchlass und "immer oben" erledigt JUCE ueber die Fenster-Flags
    return true;
}
