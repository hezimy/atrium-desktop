// Value-only notification-area reconciliation. No Windows headers or calls.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace atrium::tray {
inline constexpr size_t kNone = static_cast<size_t>(-1);
struct Rect {
    long left = 0, top = 0, right = 0, bottom = 0;
    bool operator==(const Rect&) const = default;
    bool Valid() const { return right > left && bottom > top; }
};
struct Button {
    std::wstring tip;
    bool promoted = false;
    Rect bounds;
};
struct Record {
    std::wstring id, exe, tip;
    // GUID, or the HWND/PID/uID that actually passed the shell probe. Never exe/rect.
    std::wstring identity;
    bool live = false, promoted = false;
    size_t order = kNone;
    Rect bounds;
    std::vector<std::wstring> names;
    size_t firstTitle = kNone;
};
struct Program {
    std::wstring exe;
    std::vector<std::wstring> names;
    size_t firstTitle = kNone;
};
enum class Method { Unknown, Geometry, Name, Order, Running, Record };
const wchar_t* MethodName(Method method);
struct Pair {
    size_t button = kNone, record = kNone, program = kNone;
    Method method = Method::Unknown;
};
struct Result {
    std::vector<Pair> items; // UIA order, then unmatched live records in UIOrderList order
    std::vector<size_t> aliases; // canonical record index; none for dead/unprobeable records
    std::vector<bool> sharedPlace;
};
struct ShellTrayKnown {
    std::vector<std::wstring> aliases;
    const wchar_t* iconDll = nullptr;
};
struct HostedEntry {
    std::wstring key;
    std::wstring exe;
    std::wstring tip;
    std::wstring fallbackTip;
    std::wstring productName;
    uint64_t uid = 0;
    bool hasUid = false;
    uint32_t pid = 0;
};
struct ExplorerEntry {
    std::wstring recordId;
    std::wstring exe;
    std::wstring tip;
    bool hasImage = false;
};
struct MergedTrayView {
    std::vector<size_t> hostedFallback; // display metadata (icon/tip/order); may be weak/shared
    std::vector<size_t> hostedTarget;   // 1-to-1 strict identity-compatible Explorer action target
    std::vector<size_t> extraExplorer;
};
bool IsShellExplorerExe(const std::wstring& exe);
bool IsBuiltInShellStatusGuid(const std::wstring& exe, const std::wstring& guidOrId);
std::optional<ShellTrayKnown> KnownShellTray(const std::wstring& guidOrId);
// System icon resource for a built-in shell status icon identified only by its tooltip,
// when no NotifyIconSettings record exists (e.g. Bluetooth Devices after an Explorer restart).
struct ShellStatusIcon {
    std::wstring dll;
    int index = 0;
};
std::optional<ShellStatusIcon> KnownShellIconForTip(const std::wstring& tip);
// Built-in status glyphs whose icon Windows draws from XAML rather than a DLL resource.
// The tooltip is dynamic (Wi-Fi SSID, volume percent), so identification uses the stable
// UIA AutomationId GUID where present and otherwise a stable tooltip prefix.
enum class ShellGlyph { None, WiFi, Speaker };
ShellGlyph KnownShellStatusGlyph(const std::wstring& automationId, const std::wstring& tip);
std::wstring RepairMojibakeTip(const std::wstring& tip);
std::wstring FallbackRecordTip(const Record& r);
std::wstring Title(const std::wstring& tip);
std::wstring Key(const std::wstring& text);
// Explorer's record id "uid:<pid>:<hwnd>:<uid>": the icon's owner window and process.
bool ParseExplorerRecordId(std::wstring_view recordId, uint32_t& pid, uint64_t& hwnd, uint64_t& uid);
Result Match(const std::vector<Button>& buttons, const std::vector<Record>& records, const std::vector<Program>& programs = {});
// Programs inferred from tooltips remembered while hosting. Explorer rebuilds
// NotifyIconSettings on a shell restart, so a tray-only app with no visible window
// (Doubao) can lose both its record and its running-program match; its remembered
// tooltip still identifies the exe. Only buttons that matched nothing are considered,
// and only an exact tooltip match with an existing exe is inferred. `exeExists` keeps
// this value-only (no Windows calls) and lets callers reject stale paths.
std::vector<Program> CachedTipPrograms(const std::vector<Button>& buttons, const Result& initial,
                                       const std::vector<std::pair<std::wstring, std::wstring>>& cached,
                                       bool (*exeExists)(const std::wstring&));
MergedTrayView MergeHostedIcons(const std::vector<HostedEntry>& hosted, const std::vector<ExplorerEntry>& explorer);
} // namespace atrium::tray
