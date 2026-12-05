#pragma once
#include <cymcp/insight.hpp>
#if CYMCP_INSIGHT_ENABLED
#include <CyInsightLib/CyInsight.hpp>
#include <cstdlib>
#include <cstdio>
#include <memory>
#endif

namespace cydsize {
// One application-owned session, declared before all producers and joined workers.
class InsightSession {
#if CYMCP_INSIGHT_ENABLED
    std::unique_ptr<cyi::Session> session_;
#endif
public:
    InsightSession() noexcept {
#if CYMCP_INSIGHT_ENABLED
        try {
            const auto* path = std::getenv("CYMCP_TRACE_FILE");
            if (!path || !*path) return;
            auto session = std::make_unique<cyi::Session>();
            cyi::Config config;
            config.file = path;
            config.live = false;
            config.max_threads = 128;
            config.events_per_thread = 4096;
            std::string error;
            if (session->Start(config, error)) session_ = std::move(session);
            else std::fputs("CyInsightLib: capture could not start\n", stderr);
        } catch (...) { std::fputs("CyInsightLib: capture could not start\n", stderr); }
#endif
    }
    ~InsightSession() {
#if CYMCP_INSIGHT_ENABLED
        if (session_) session_->Stop();
#endif
    }
    InsightSession(const InsightSession&) = delete;
    InsightSession& operator=(const InsightSession&) = delete;
};
}
