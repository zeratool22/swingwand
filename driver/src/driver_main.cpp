#include <openvr_driver.h>

#include <algorithm>
#include <cstring>
#include <memory>

#include "devices.h"
#include "phone_link.h"

namespace {
constexpr double kDegrees = 3.14159265358979323846 / 180;

void log(const std::string& text) { vr::VRDriverLog()->Log(text.c_str()); }

class Provider : public vr::IServerTrackedDeviceProvider {
public:
    vr::EVRInitError Init(vr::IVRDriverContext* context) override {
        VR_INIT_SERVER_DRIVER_CONTEXT(context);
        auto* host = vr::VRServerDriverHost();
        if (vr::VRSettings()->GetBool("driver_swingwand", "virtualHeadset")) {
            headset_ = std::make_unique<VirtualHeadset>();
            if (!host->TrackedDeviceAdded("SWINGWAND-HMD", vr::TrackedDeviceClass_HMD, headset_.get())) {
                log("another headset is active; running without the virtual one");
                headset_.reset();
            }
        }
        for (int hand = 0; hand < 2; hand++) wands_[hand] = std::make_unique<PhoneWand>(hand == 1);
        readSettings();

        char address[64] = {};
        vr::EVRSettingsError error = vr::VRSettingsError_None;
        vr::VRSettings()->GetString("driver_swingwand", "phoneAddress", address, sizeof(address), &error);
        PhoneLink::Callbacks callbacks;
        callbacks.onState = [this](const wire::State& s, double age) {
            const int hand = s.h.hand;
            // Registered on first contact, so SteamVR does not list a hand that has no phone.
            if (!added_[hand]) {
                added_[hand] = true;
                vr::VRServerDriverHost()->TrackedDeviceAdded(
                    wands_[hand]->serial().c_str(), vr::TrackedDeviceClass_Controller, wands_[hand].get());
            }
            wands_[hand]->update(s, age);
        };
        callbacks.onLost = [this](int hand) { wands_[hand]->disconnect(); };
        callbacks.log = log;
        if (!link_.start(error == vr::VRSettingsError_None ? address : "", wire::kPhonePort, callbacks)) {
            log("could not open a network socket");
            return vr::VRInitError_Driver_Failed;
        }
        return vr::VRInitError_None;
    }

    void Cleanup() override {
        link_.stop();
        VR_CLEANUP_SERVER_DRIVER_CONTEXT();
    }

    const char* const* GetInterfaceVersions() override { return vr::k_InterfaceVersions; }

    void RunFrame() override {
        if (headset_) headset_->frame();
        vr::VREvent_t e;
        while (vr::VRServerDriverHost()->PollNextEvent(&e, sizeof(e))) {
            if (e.eventType == vr::VREvent_Input_HapticVibration) {
                haptic(e.data.hapticVibration);
            } else if (e.eventType == vr::VREvent_OtherSectionSettingChanged) {
                readSettings();
            }
        }
    }

    bool ShouldBlockStandbyMode() override { return false; }
    void EnterStandby() override {}
    void LeaveStandby() override {}

private:
    void readSettings() {
        ArmSettings a;
        a.side = setting("handSide", 0.18f);
        a.height = setting("handHeight", 1.05f);
        a.forward = setting("handForward", 0.35f);
        a.reach = setting("reach", 0.45f);
        a.pitchOffset = setting("pitchOffset", 0) * kDegrees;
        const double prediction = std::clamp(setting("extraPrediction", 0), 0.f, 0.1f);
        for (auto& w : wands_) w->applySettings(a, prediction);
    }

    void haptic(const vr::VREvent_HapticVibration_t& v) {
        for (int hand = 0; hand < 2; hand++) {
            if (!added_[hand] || v.componentHandle != wands_[hand]->haptic() || v.fAmplitude <= 0) continue;
            // Phone motors need about 20 ms to be felt; games send much shorter pulses.
            const int millis = static_cast<int>(std::max(20.f, v.fDurationSeconds * 1000));
            link_.haptic(hand, millis, static_cast<int>(std::lround(std::min(v.fAmplitude, 1.f) * 255)));
        }
    }

    std::unique_ptr<VirtualHeadset> headset_;
    std::unique_ptr<PhoneWand> wands_[2];
    std::atomic<bool> added_[2] = {};
    PhoneLink link_;
};

Provider provider;
} // namespace

extern "C" __declspec(dllexport) void* HmdDriverFactory(const char* name, int* error) {
    if (std::strcmp(name, vr::IServerTrackedDeviceProvider_Version) == 0) return &provider;
    if (error) *error = vr::VRInitError_Init_InterfaceNotFound;
    return nullptr;
}
