#pragma once

#include <vector>

namespace splitmix::ui
{
struct LicenseEntry
{
    const char* name;
    const char* note;
    const char* license;
};

// Every shipped third-party part from THIRD_PARTY.md (tested against THIRD_PARTY.md by UiTests).
const std::vector<LicenseEntry>& codeLicenses();

// Built-in sounds and their makers, from design/content-permissions.md.
const std::vector<LicenseEntry>& soundLicenses();
} // namespace splitmix::ui
