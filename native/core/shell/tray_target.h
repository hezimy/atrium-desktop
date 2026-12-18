// Value-only click identity checks. UIA runtime IDs are not permanent icon identities.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <cstddef>

namespace atrium::tray {
struct ShellSession {
    uint32_t pid = 0;
    uint64_t started = 0, window = 0;
    bool operator==(const ShellSession&) const = default;
    bool Valid() const { return pid && started && window; }
};
struct TargetKey {
    ShellSession shell;
    std::vector<int> runtime;
    std::wstring identity, exe, tip; // adapter supplies normalized full exe paths
    bool operator==(const TargetKey&) const = default;
};
enum class Resolution { Runtime, Record, Program, Missing, Ambiguous, Conflict, ShellChanged };
inline const wchar_t* ResolutionName(Resolution value)
{
    switch (value) {
    case Resolution::Runtime: return L"runtime";
    case Resolution::Record: return L"record";
    case Resolution::Program: return L"program";
    case Resolution::Ambiguous: return L"ambiguous";
    case Resolution::Conflict: return L"identity-conflict";
    case Resolution::ShellChanged: return L"shell-changed";
    default: return L"missing";
    }
}
struct ResolvedTarget {
    size_t index = static_cast<size_t>(-1);
    Resolution reason = Resolution::Missing;
};
inline ResolvedTarget ResolveTarget(const TargetKey& request, const ShellSession& current, const std::vector<TargetKey>& candidates)
{
    const bool runtime = !request.runtime.empty(), record = !request.identity.empty();
    if ((runtime || record) && (!current.Valid() || request.shell != current))
        return {static_cast<size_t>(-1), Resolution::ShellChanged};
    ResolvedTarget result;
    for (size_t i = 0; i < candidates.size(); ++i) {
        const auto& candidate = candidates[i];
        if (candidate.shell != current)
            continue;
        const bool same = runtime ? candidate.runtime == request.runtime :
                          record  ? candidate.identity == request.identity :
                                    !request.exe.empty() && candidate.exe == request.exe;
        if (!same)
            continue;
        if (result.index != static_cast<size_t>(-1))
            return {static_cast<size_t>(-1), Resolution::Ambiguous};
        result = {i, runtime ? Resolution::Runtime : record ? Resolution::Record : Resolution::Program};
    }
    if (result.index == static_cast<size_t>(-1))
        return result;
    const auto& candidate = candidates[result.index];
    // Runtime and record evidence must agree. Never jump to a different runtime because
    // name/order matching has moved a cached registration there during this click.
    if ((record && candidate.identity != request.identity) || (!request.exe.empty() && candidate.exe != request.exe) ||
        (runtime && !record && candidate.tip != request.tip))
        return {static_cast<size_t>(-1), Resolution::Conflict};
    return result;
}
inline bool ShouldAllowExeForegroundFallback(bool allowProgramWake) { return allowProgramWake; }
// A read-mode icon (not hosted by Atrium, read back from Explorer's tray) cannot be
// clicked reliably when the system taskbar is hidden: UIA often reports success
// without the app acting. When no response was observed, focusing/raising the app's
// existing window is a safe last resort for a left/double click. Right clicks are
// excluded (there is no menu to raise), as are hosted icons (their callback already
// went straight to the app) and shell icons.
inline bool ShouldWakeOnUnconfirmedClick(bool hosted, bool right, bool exeEmpty, bool shellExe)
{
    return !hosted && !right && !exeEmpty && !shellExe;
}
// A hosted icon's callback can be accepted into the app's window queue while its UI
// thread never acts on it (apps that ignore TaskbarCreated, or whose tray window went
// stale after the app was closed to its icon). "sent" only means the message was
// delivered, not that the app opened anything. When no window, menu or foreground
// change follows, raising the app's window gives the same result as its Start-menu
// shortcut. Shell icons are excluded so the system tray area keeps its own behaviour.
inline bool ShouldWakeOnStalledHostClick(bool exeEmpty, bool shellExe)
{
    return !exeEmpty && !shellExe;
}
// Waking a stalled icon may raise an existing window, but forcing a *hidden* main window
// open is only safe for plain Win32 apps closed to the tray. Packaged (MSIX) apps like
// EarTrumpet keep a hidden window that is a live volume-mixer popup: showing it wedges the
// UI thread and closing it exits the app. Never force those open.
inline bool ShouldShowHiddenMainWindowOnWake(bool packageFamilyEmpty)
{
    return packageFamilyEmpty;
}
// A read-mode icon whose click was accepted but produced no visible response can be
// recovered by launching its exe: single-instance tray apps (Everything, NectarLink)
// treat a second launch as "show my window". Only plain exe apps qualify - packaged
// apps launch through their AUMID and shell icons must never be re-launched.
// `consoleExe` is a PE console-subsystem (CUI) program. Relaunching one cannot show a
// window: it creates a fresh process, a fresh console window and, for tray tools that
// live only in the notification area, a duplicate icon. Single-instance GUI apps
// (Everything, NectarLink) are the only ones a second launch can bring back.
inline bool ShouldRelaunchOnUnconfirmedClick(bool wakeFailed, bool exeEmpty, bool shellExe, bool plainExe, bool right, bool selfExe,
                                             bool consoleExe = false)
{
    return wakeFailed && !right && !exeEmpty && !shellExe && plainExe && !selfExe && !consoleExe;
}
inline bool SameGestureTarget(const TargetKey& a, const TargetKey& b)
{
    if (!a.shell.Valid() || a.shell != b.shell || a.exe != b.exe || a.identity != b.identity)
        return false;
    if (!a.runtime.empty() || !b.runtime.empty())
        return !a.runtime.empty() && a.runtime == b.runtime && (!a.identity.empty() || a.tip == b.tip);
    return !a.identity.empty();
}
inline std::vector<size_t> StableOrder(const std::vector<TargetKey>& previous, const std::vector<TargetKey>& fresh)
{
    std::vector<size_t> order;
    std::vector<bool> used(fresh.size());
    for (const auto& old : previous) {
        size_t found = static_cast<size_t>(-1), count = 0;
        for (size_t i = 0; i < fresh.size(); ++i) {
            const auto& next = fresh[i];
            if (used[i] || !old.shell.Valid() || old.shell != next.shell)
                continue;
            const bool same =
                !old.identity.empty() && !next.identity.empty() ? old.identity == next.identity : !old.runtime.empty() && old.runtime == next.runtime;
            if (same) {
                found = i;
                ++count;
            }
        }
        if (count == 1) {
            used[found] = true;
            order.push_back(found);
        }
    }
    for (size_t i = 0; i < fresh.size(); ++i)
        if (!used[i])
            order.push_back(i);
    return order;
}
} // namespace atrium::tray
