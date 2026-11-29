//
//  LatencyStats.hpp
//  Moonlight
//
//  Small collector for latency diagnostics shown in the stats overlay.
//  Every metric is averaged over a one second window; the overlay shows the
//  last completed window so the numbers are stable enough to read.
//

#pragma once

#include "Singleton.hpp"
#include <algorithm>
#include <cstdint>
#include <mutex>

struct LatencyMetric {
    double avgMs = 0.0;
    double maxMs = 0.0;
    uint32_t samples = 0;
};

struct LatencySnapshot {
    LatencyMetric hostProcessing; // PC capture + encode, reported by the host
    LatencyMetric receiveToDraw;  // first packet received -> frame picked for drawing
    LatencyMetric drawInterval;   // time between two UI draws (16.7 ms at 60 Hz)
    LatencyMetric imageWait;      // CPU blocked waiting for a free swapchain image
    uint32_t repeatedDraws = 0;   // draws that had no new frame and showed the old one
};

class LatencyStats : public Singleton<LatencyStats> {
  public:
    enum Metric { HostProcessing = 0, ReceiveToDraw, DrawInterval, ImageWait, MetricCount };

    void add(Metric metric, double ms, uint64_t nowUs) {
        std::lock_guard<std::mutex> lock(m_mutex);
        rollWindowLocked(nowUs);
        Acc& acc = m_current[metric];
        acc.sum += ms;
        acc.max = std::max(acc.max, ms);
        acc.count++;
    }

    void addRepeatedDraw(uint64_t nowUs) {
        std::lock_guard<std::mutex> lock(m_mutex);
        rollWindowLocked(nowUs);
        m_currentRepeated++;
    }

    LatencySnapshot snapshot(uint64_t nowUs) {
        std::lock_guard<std::mutex> lock(m_mutex);
        rollWindowLocked(nowUs);
        return m_last;
    }

    void reset() {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& acc : m_current) acc = {};
        m_currentRepeated = 0;
        m_windowStartUs = 0;
        m_last = {};
    }

  private:
    struct Acc {
        double sum = 0.0;
        double max = 0.0;
        uint32_t count = 0;
    };

    static LatencyMetric finish(const Acc& acc) {
        LatencyMetric metric;
        metric.samples = acc.count;
        if (acc.count) {
            metric.avgMs = acc.sum / acc.count;
            metric.maxMs = acc.max;
        }
        return metric;
    }

    void rollWindowLocked(uint64_t nowUs) {
        if (m_windowStartUs == 0) {
            m_windowStartUs = nowUs;
            return;
        }
        if (nowUs - m_windowStartUs < kWindowUs) {
            return;
        }

        m_last.hostProcessing = finish(m_current[HostProcessing]);
        m_last.receiveToDraw = finish(m_current[ReceiveToDraw]);
        m_last.drawInterval = finish(m_current[DrawInterval]);
        m_last.imageWait = finish(m_current[ImageWait]);
        m_last.repeatedDraws = m_currentRepeated;

        for (auto& acc : m_current) acc = {};
        m_currentRepeated = 0;
        m_windowStartUs = nowUs;
    }

    static constexpr uint64_t kWindowUs = 1000000;

    std::mutex m_mutex;
    Acc m_current[MetricCount];
    uint32_t m_currentRepeated = 0;
    uint64_t m_windowStartUs = 0;
    LatencySnapshot m_last;
};
