#include "shell/update_checker.h"

// Personal fork: upstream release checks are disabled. Checking
// wynter-yaxley/atrium-desktop would offer to overwrite this fork's tray fixes
// with the original build, so the checker stays inert (no network, no downloads,
// no update notices). The class is kept to preserve the core/settings protocol.

namespace atrium {

UpdateChecker::UpdateChecker(HWND notify, UINT message, bool autoCheck)
    : notify_(notify),
      message_(message),
      stop_(nullptr),
      wake_(nullptr),
      autoCheck_(autoCheck)
{
}

UpdateChecker::~UpdateChecker() = default;

void UpdateChecker::SetAutoCheck(bool) {}

void UpdateChecker::CheckNow() {}

void UpdateChecker::OnPowerResume() {}

void UpdateChecker::Run() {}

void UpdateChecker::NotifyPrepared(const std::function<bool(std::optional<Notice> card, bool silent)>&) {}

void UpdateChecker::AcknowledgePreparedUpdate() {}

} // namespace atrium
