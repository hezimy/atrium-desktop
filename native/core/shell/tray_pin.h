// Stable identity for tray icons the user pinned to the bar (`trayOnBar`).
// A tray icon's RuntimeId, PID, HWND and tooltip change between runs and even
// between refreshes; the program's exe path (or an MSIX package family) is what
// survives and is what the menu bar already uses to keep an app's icon. This is
// a pure header (no Windows types) so it can be unit tested.
#pragma once

#include "tray_model.h"

#include <algorithm>
#include <string>
#include <vector>

namespace atrium {

// Display names MUST come from the program, not the live tooltip: a tooltip is arbitrary
// status text. CopyQ mirrors the current clipboard selection into its tip, so a copied
// word ("Nectarlink") shows up as that program's name and a user can pin the wrong app.
// Use the exe's FileDescription/ProductName, then its file name; only fall back to the
// tip when the icon has no trustworthy exe at all (such an icon has no pin key anyway).
inline std::wstring TrayPinNameField(std::wstring value)
{
    if (const size_t newline = value.find_first_of(L"\r\n"); newline != std::wstring::npos)
        value.resize(newline);
    return value;
}

inline std::wstring TrayPinName(const std::wstring& description, const std::wstring& product, const std::wstring& exe, const std::wstring& tip)
{
    if (!description.empty())
        return TrayPinNameField(description);
    if (!product.empty())
        return TrayPinNameField(product);
    const size_t slash = exe.find_last_of(L"\\/");
    const std::wstring file = slash == std::wstring::npos ? exe : exe.substr(slash + 1);
    if (!file.empty())
        return TrayPinNameField(file);
    return TrayPinNameField(tip);
}

// Stable pin key for built-in Windows status icons that have no exe/package identity,
// such as the system speaker, Wi-Fi and Bluetooth glyphs. Their tooltip changes with
// volume / SSID, so they use the same stable rules as the native icon loader in
// tray_model.cpp. Giving them a key lets the settings page offer them as independent
// pins that can be toggled and ordered like any application icon.
inline std::wstring SystemStatusPinKey(const TrayIcon& icon)
{
    switch (tray::KnownShellStatusGlyph(icon.automationId, icon.tip)) {
        case tray::ShellGlyph::WiFi:
            return L"sys:wifi";
        case tray::ShellGlyph::Speaker:
            return L"sys:speaker";
        default:
            break;
    }
    if (const auto dll = tray::KnownShellIconForTip(icon.tip)) {
        if (dll->dll == L"bthprops.cpl")
            return L"sys:bluetooth";
        if (dll->dll == L"hotplug.dll")
            return L"sys:eject";
    }
    return {};
}

inline std::wstring SystemStatusPinName(const std::wstring& key)
{
    if (key == L"sys:speaker")
        return L"System speaker";
    if (key == L"sys:wifi")
        return L"System Wi-Fi";
    if (key == L"sys:bluetooth")
        return L"Bluetooth Devices";
    if (key == L"sys:eject")
        return L"Safely Remove Hardware";
    return {};
}

// The key saved in Settings::trayOnBar, lower case. Empty when the icon has no
// trustworthy identity: such an icon cannot be pinned (a display-only exe is
// deliberately rejected, as elsewhere in the tray code).
inline std::wstring TrayPinKey(const TrayIcon& icon)
{
    if (!icon.packageFamily.empty())
        return L"pkg:" + icon.packageFamily;
    if (icon.trustedIdentity && !icon.exe.empty())
        return L"exe:" + FoldCase(icon.exe);
    return SystemStatusPinKey(icon);
}

// A saved pin stores the exe's full path. Programs get reinstalled to a different
// drive or moved (e.g. NectarLink D:\ -> C:\), which leaves the saved key pointing at
// a path that no longer exists. Fall back to matching the exe file name so the pin
// still binds to the live icon (and, importantly, to its hosted callback so a right
// click opens the app's own menu instead of Explorer's). The saved key must be an
// exe key on both sides; pkg keys are exact and never fuzzy-matched.
inline bool ExeFileName(std::wstring path, std::wstring& name)
{
    const size_t slash = path.find_last_of(L"\\/");
    name = FoldCase(slash == std::wstring::npos ? path : path.substr(slash + 1));
    return !name.empty();
}

inline bool TrayMatchesPin(const TrayIcon& icon, const std::wstring& key)
{
    if (key.empty())
        return false;
    const std::wstring live = TrayPinKey(icon);
    if (live == key)
        return true;
    // Only relax exe keys, and only when both sides have a trustworthy exe identity.
    if (!key.starts_with(L"exe:") || !live.starts_with(L"exe:") || !icon.trustedIdentity)
        return false;
    std::wstring wanted, current;
    if (!ExeFileName(key.substr(4), wanted) || !ExeFileName(live.substr(4), current))
        return false;
    return wanted == current;
}

// The icons currently on the bar, in the user's saved order. Keys with no live
// icon are skipped (a program that exited simply has no slot until it comes
// back). `attention` icons win when a program has more than one.
inline std::vector<const TrayIcon*> PinnedTrayIcons(const std::vector<TrayIcon>& icons, const std::vector<std::wstring>& keys)
{
    std::vector<const TrayIcon*> out;
    out.reserve(keys.size());
    for (const std::wstring& key : keys) {
        const TrayIcon* chosen = nullptr;
        for (const TrayIcon& icon : icons) {
            if (!TrayMatchesPin(icon, key))
                continue;
            if (!chosen || (!chosen->flashing && icon.flashing))
                chosen = &icon;
        }
        if (chosen)
            out.push_back(chosen);
    }
    return out;
}

// Remove a key from a pin list; true when something was removed.
inline bool RemoveTrayPin(std::vector<std::wstring>& keys, const std::wstring& key)
{
    const size_t before = keys.size();
    std::erase_if(keys, [&](const std::wstring& k) { return k == key; });
    return keys.size() != before;
}

// Add a key at the end, unless it is already there or there is no room.
inline bool AddTrayPin(std::vector<std::wstring>& keys, const std::wstring& key, size_t maxCount = 32)
{
    if (key.empty() || keys.size() >= maxCount || std::ranges::find(keys, key) != keys.end())
        return false;
    keys.push_back(key);
    return true;
}

} // namespace atrium
