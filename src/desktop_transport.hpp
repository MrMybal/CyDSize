#pragma once

#include "automation.hpp"
#include <cymcp/http.hpp>
#include <array>
#include <functional>
#include <memory>

struct DesktopProfileOption {
    cymcp::LocalAccessProfile profile;
    const char* key;
    const char* label;
};
inline constexpr std::array<DesktopProfileOption, 4> desktop_profiles = {{
    {cymcp::LocalAccessProfile::free, "free", "Free"},
    {cymcp::LocalAccessProfile::local_controlled, "local_controlled", "Local controlled"},
    {cymcp::LocalAccessProfile::token_only, "token_only", "Token only"},
    {cymcp::LocalAccessProfile::protected_access, "protected", "Protected"},
}};

// Workers submit a request here. Only the desktop thread executes its handler.
class DesktopTransport {
public:
    using Handler = std::function<cymcp::Json(const std::string&, const cymcp::Json&, bool require_confirmation)>;
    explicit DesktopTransport(std::filesystem::path directory);
    ~DesktopTransport();
    std::shared_ptr<cydsize::Automation> automation() const;
    void dispatch(const Handler&);
    void listen(cymcp::LocalAccessProfile profile, int port = 0);
    void stop();
    void close();
    bool listening() const;
    std::string base_url() const;
    std::string token() const;
    cymcp::Json connection_info() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
