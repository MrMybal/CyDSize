#pragma once

#include "automation.hpp"
#include <functional>
#include <memory>

// Workers submit a request here. Only the desktop thread executes its handler.
class DesktopTransport {
public:
    using Handler = std::function<cymcp::Json(const std::string&, const cymcp::Json&)>;
    explicit DesktopTransport(std::filesystem::path directory);
    ~DesktopTransport();
    std::shared_ptr<cydsize::Automation> automation() const;
    void dispatch(const Handler&);
    void listen();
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
