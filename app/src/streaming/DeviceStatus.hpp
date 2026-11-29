//
//  DeviceStatus.hpp
//  Moonlight
//
//  Battery level and chip temperature for the stats overlay. Values are cached
//  and refreshed every two seconds, so reading them every frame costs nothing.
//

#pragma once

#include "Singleton.hpp"
#include <borealis.hpp>
#include <chrono>
#include <cmath>

#ifdef __SWITCH__
#include <switch.h>
#endif

struct DeviceStatusSnapshot {
    int batteryPercent = -1;   // -1 when unknown
    bool charging = false;
    float socTemperatureC = NAN; // NAN when unknown
};

class DeviceStatus : public Singleton<DeviceStatus> {
  public:
    DeviceStatusSnapshot get() {
        const auto now = std::chrono::steady_clock::now();
        if (m_hasValue && now - m_lastUpdate < std::chrono::seconds(2)) {
            return m_cached;
        }
        m_lastUpdate = now;
        m_hasValue = true;

        DeviceStatusSnapshot status;
        auto* platform = brls::Application::getPlatform();
        if (platform && platform->canShowBatteryLevel()) {
            status.batteryPercent = platform->getBatteryLevel();
            status.charging = platform->isBatteryCharging();
        }
        status.socTemperatureC = readSocTemperature();

        m_cached = status;
        return m_cached;
    }

    ~DeviceStatus() {
#ifdef __SWITCH__
        if (m_tsSessionOpen) tsSessionClose(&m_tsSession);
        if (m_tsReady) tsExit();
#endif
    }

  private:
    float readSocTemperature() {
#ifdef __SWITCH__
        if (!m_tsTried) {
            m_tsTried = true;
            m_tsReady = R_SUCCEEDED(tsInitialize());
            if (m_tsReady && hosversionAtLeast(10, 0, 0)) {
                m_tsSessionOpen =
                    R_SUCCEEDED(tsOpenSession(&m_tsSession, TsDeviceCode_LocationExternal));
            }
        }
        if (!m_tsReady) return NAN;

        if (m_tsSessionOpen) {
            float temperature = 0.0f;
            if (R_SUCCEEDED(tsSessionGetTemperature(&m_tsSession, &temperature)))
                return temperature;
            return NAN;
        }

        s32 temperature = 0;
        if (R_SUCCEEDED(tsGetTemperature(TsLocation_External, &temperature)))
            return (float)temperature;
#endif
        return NAN;
    }

    DeviceStatusSnapshot m_cached;
    std::chrono::steady_clock::time_point m_lastUpdate{};
    bool m_hasValue = false;
#ifdef __SWITCH__
    bool m_tsTried = false;
    bool m_tsReady = false;
    bool m_tsSessionOpen = false;
    TsSession m_tsSession{};
#endif
};
