#include "shell/tray_pin.h"

#include <gtest/gtest.h>

namespace atrium {
namespace {

TrayIcon MakeIcon(std::wstring exe, std::wstring family, bool trusted = true)
{
    TrayIcon icon;
    icon.exe = std::move(exe);
    icon.packageFamily = std::move(family);
    icon.trustedIdentity = trusted;
    return icon;
}

TEST(TrayPin, KeyPrefersPackageFamily)
{
    TrayIcon icon = MakeIcon(L"C:\\Apps\\foo.exe", L"foo_abc123");
    EXPECT_EQ(TrayPinKey(icon), L"pkg:foo_abc123");
}

TEST(TrayPin, KeyUsesFoldedExeWhenNoFamily)
{
    TrayIcon icon = MakeIcon(L"C:\\Apps\\Foo.EXE", L"");
    EXPECT_EQ(TrayPinKey(icon), L"exe:c:\\apps\\foo.exe");
}

TEST(TrayPin, KeyEmptyWithoutTrustedIdentity)
{
    EXPECT_EQ(TrayPinKey(MakeIcon(L"C:\\Apps\\foo.exe", L"", false)), L"");
    EXPECT_EQ(TrayPinKey(MakeIcon(L"", L"")), L"");
}

TEST(TrayPin, MatchRequiresExactKey)
{
    TrayIcon icon = MakeIcon(L"C:\\Apps\\Foo.EXE", L"");
    EXPECT_TRUE(TrayMatchesPin(icon, L"exe:c:\\apps\\foo.exe"));
    EXPECT_FALSE(TrayMatchesPin(icon, L"exe:c:\\apps\\other.exe"));
    EXPECT_FALSE(TrayMatchesPin(icon, L""));
}

TEST(TrayPin, PinnedIconsFollowSavedOrderAndSkipMissing)
{
    const TrayIcon a = MakeIcon(L"C:\\Apps\\a.exe", L"");
    const TrayIcon b = MakeIcon(L"C:\\Apps\\b.exe", L"");
    const std::vector<TrayIcon> icons{a, b};
    const std::vector<std::wstring> keys{L"exe:c:\\apps\\b.exe", L"exe:c:\\apps\\gone.exe", L"exe:c:\\apps\\a.exe"};
    const auto pinned = PinnedTrayIcons(icons, keys);
    ASSERT_EQ(pinned.size(), size_t(2));
    EXPECT_EQ(pinned[0]->exe, L"C:\\Apps\\b.exe");
    EXPECT_EQ(pinned[1]->exe, L"C:\\Apps\\a.exe");
}

TEST(TrayPin, MatchSurvivesExePathChange)
{
    // The app moved from D: to C: after reinstall; the saved full path no longer
    // matches but the pin must still bind to the live (hosted) icon so its own
    // context menu opens instead of falling back to Explorer's UIA click.
    const TrayIcon moved = MakeIcon(L"C:\\Program Files\\Nectarlink\\nectarlink-desktop.exe", L"");
    EXPECT_TRUE(TrayMatchesPin(moved, L"exe:d:\\program files\\nectarlink\\nectarlink-desktop.exe"));
    EXPECT_TRUE(TrayMatchesPin(moved, L"exe:c:\\program files\\nectarlink\\nectarlink-desktop.exe"));

    // Different program with the same file name must not cross-match when both
    // keys are live; exact matching still wins first.
    const TrayIcon other = MakeIcon(L"D:\\Other\\nectarlink-desktop.exe", L"");
    EXPECT_TRUE(TrayMatchesPin(other, L"exe:d:\\other\\nectarlink-desktop.exe"));

    // Package identities and untrusted (borrowed-exe) icons stay exact.
    TrayIcon untrusted = MakeIcon(L"C:\\Program Files\\Nectarlink\\nectarlink-desktop.exe", L"");
    untrusted.trustedIdentity = false;
    EXPECT_FALSE(TrayMatchesPin(untrusted, L"exe:d:\\program files\\nectarlink\\nectarlink-desktop.exe"));
    EXPECT_FALSE(TrayMatchesPin(moved, L"pkg:40459file-new-project.eartrumpet"));
}

TEST(TrayPin, FlashingIconWinsForSameIdentity)
{
    TrayIcon plain = MakeIcon(L"C:\\Apps\\a.exe", L"");
    TrayIcon flash = MakeIcon(L"C:\\Apps\\a.exe", L"");
    flash.flashing = true;
    const std::vector<TrayIcon> icons{plain, flash};
    const std::vector<std::wstring> keys{L"exe:c:\\apps\\a.exe"};
    const auto pinned = PinnedTrayIcons(icons, keys);
    ASSERT_EQ(pinned.size(), size_t(1));
    EXPECT_TRUE(pinned[0]->flashing);
}

TEST(TrayPin, AddRemove)
{
    std::vector<std::wstring> keys;
    EXPECT_TRUE(AddTrayPin(keys, L"k1"));
    EXPECT_FALSE(AddTrayPin(keys, L"k1")); // no duplicates
    EXPECT_FALSE(AddTrayPin(keys, L""));   // no empty keys
    EXPECT_TRUE(AddTrayPin(keys, L"k2"));
    EXPECT_TRUE(RemoveTrayPin(keys, L"k1"));
    EXPECT_FALSE(RemoveTrayPin(keys, L"k1"));
    EXPECT_EQ(keys, std::vector<std::wstring>{L"k2"});
}

TEST(TrayPin, AddRespectsMaxCount)
{
    std::vector<std::wstring> keys;
    for (int i = 0; i < 32; ++i)
        EXPECT_TRUE(AddTrayPin(keys, L"k" + std::to_wstring(i), 32));
    EXPECT_FALSE(AddTrayPin(keys, L"overflow", 32));
}

TEST(TrayPin, NamePrefersProgramMetadataOverVolatileTip)
{
    // CopyQ's tip is its live clipboard text; a copied "Nectalink" must never name it.
    EXPECT_EQ(TrayPinName(L"CopyQ clipboard manager", L"CopyQ", L"C:\\Apps\\copyq.exe", L"Nectarlink"), L"CopyQ clipboard manager");
    EXPECT_EQ(TrayPinName(L"", L"NectarLink", L"D:\\Apps\\nectarlink.exe", L"NectarLink · phone 45%"), L"NectarLink");
}

TEST(TrayPin, NameFallsBackToFileThenTip)
{
    EXPECT_EQ(TrayPinName(L"", L"", L"C:\\Apps\\copyq.exe", L"Nectarlink"), L"copyq.exe");
    EXPECT_EQ(TrayPinName(L"", L"", L"C:\\Apps\\copyq.exe", L""), L"copyq.exe");
    EXPECT_EQ(TrayPinName(L"", L"", L"", L"网易邮箱大师\nsecond line"), L"网易邮箱大师");
}

TEST(TrayPin, NameStripsNewlinesFromMetadata)
{
    EXPECT_EQ(TrayPinName(L"NectarLink\nbuild 2", L"", L"D:\\Apps\\n.exe", L""), L"NectarLink");
}

TEST(TrayPin, SystemStatusIconsGetStableKeysAndNames)
{
    TrayIcon speaker;
    speaker.tip = L"扬声器: 80%";
    EXPECT_EQ(TrayPinKey(speaker), L"sys:speaker");
    speaker.tip = L"Speakers: 12%";
    EXPECT_EQ(TrayPinKey(speaker), L"sys:speaker");

    TrayIcon wifi;
    wifi.automationId = L"{7820AE74-23E3-4229-82C1-E41CB67D5B9C}";
    wifi.tip = L"XD22 3";
    EXPECT_EQ(TrayPinKey(wifi), L"sys:wifi");

    TrayIcon bluetooth;
    bluetooth.tip = L"蓝牙设备";
    EXPECT_EQ(TrayPinKey(bluetooth), L"sys:bluetooth");

    TrayIcon eject;
    eject.tip = L"安全删除硬件并弹出媒体";
    EXPECT_EQ(TrayPinKey(eject), L"sys:eject");

    EXPECT_EQ(SystemStatusPinName(L"sys:speaker"), L"System speaker");
    EXPECT_EQ(SystemStatusPinName(L"sys:wifi"), L"System Wi-Fi");
    EXPECT_EQ(SystemStatusPinName(L"sys:bluetooth"), L"Bluetooth Devices");
    EXPECT_EQ(SystemStatusPinName(L"sys:eject"), L"Safely Remove Hardware");
    EXPECT_EQ(SystemStatusPinName(L"exe:c:\\apps\\foo.exe"), L"");
}

TEST(TrayPin, SystemStatusIconsCanBePinnedAndOrderedWithApps)
{
    TrayIcon speaker;
    speaker.tip = L"扬声器: 80%";
    const TrayIcon app = MakeIcon(L"C:\\Apps\\EarTrumpet.exe", L"");
    const std::vector<TrayIcon> icons{app, speaker};
    const std::vector<std::wstring> keys{L"sys:speaker", L"exe:c:\\apps\\eartrumpet.exe"};
    const auto pinned = PinnedTrayIcons(icons, keys);
    ASSERT_EQ(pinned.size(), size_t(2));
    EXPECT_EQ(pinned[0]->tip, L"扬声器: 80%");
    EXPECT_EQ(pinned[1]->exe, L"C:\\Apps\\EarTrumpet.exe");
    EXPECT_TRUE(TrayMatchesPin(speaker, L"sys:speaker"));
    EXPECT_FALSE(TrayMatchesPin(speaker, L"sys:wifi"));
}

} // namespace
} // namespace atrium
