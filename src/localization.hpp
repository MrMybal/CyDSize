#pragma once
#include <cyui/Locale.h>
#include <string>

namespace app_locale {
inline std::string message(const std::string& value) {
    auto translated = cyui::tr(value.c_str());
    if (translated != value) return translated;
    // Shell diagnostics append a system message to an application-owned prefix.
    if (const auto colon = value.find(": "); colon != std::string::npos) {
        const auto prefix = value.substr(0, colon);
        translated = cyui::tr(prefix.c_str());
        if (translated != prefix) return translated + value.substr(colon);
    }
    const std::string prefix = "Cannot access ";
    if (value.rfind(prefix, 0) == 0) return cyui::tr("Cannot access") + " " + value.substr(prefix.size());
    return value;
}
}
