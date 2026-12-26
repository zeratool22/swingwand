#pragma once
#include <openvr_driver.h>

#include <atomic>
#include <mutex>
#include <string>

#include "arm_model.h"
#include "protocol.h"

float setting(const char* key, float fallback);
vr::DriverPose_t emptyPose();

// A headset that shows its picture in a desktop window and never moves.
class VirtualHeadset : public vr::ITrackedDeviceServerDriver, public vr::IVRDisplayComponent {
public:
    vr::EVRInitError Activate(uint32_t id) override;
    void Deactivate() override { id_ = vr::k_unTrackedDeviceIndexInvalid; }
    void EnterStandby() override {}
    void* GetComponent(const char* name) override;
    void DebugRequest(const char*, char* out, uint32_t size) override {
        if (size) out[0] = 0;
    }
    vr::DriverPose_t GetPose() override;
    void frame();

    void GetWindowBounds(int32_t* x, int32_t* y, uint32_t* w, uint32_t* h) override;
    bool IsDisplayOnDesktop() override { return true; }
    bool IsDisplayRealDisplay() override { return false; }
    void GetRecommendedRenderTargetSize(uint32_t* w, uint32_t* h) override;
    void GetEyeOutputViewport(vr::EVREye eye, uint32_t* x, uint32_t* y, uint32_t* w, uint32_t* h) override;
    void GetProjectionRaw(vr::EVREye eye, float* left, float* right, float* top, float* bottom) override;
    vr::DistortionCoordinates_t ComputeDistortion(vr::EVREye eye, float u, float v) override;
    bool ComputeInverseDistortion(vr::HmdVector2_t* result, vr::EVREye eye, uint32_t channel, float u,
                                  float v) override;

private:
    std::atomic<uint32_t> id_{vr::k_unTrackedDeviceIndexInvalid};
    vr::VRInputComponentHandle_t proximity_ = vr::k_ulInvalidInputComponentHandle;
};

// One phone, presented as a Vive wand so that games already have bindings for it.
class PhoneWand : public vr::ITrackedDeviceServerDriver {
public:
    explicit PhoneWand(bool right) : right_(right) {}

    vr::EVRInitError Activate(uint32_t id) override;
    void Deactivate() override { id_ = vr::k_unTrackedDeviceIndexInvalid; }
    void EnterStandby() override {}
    void* GetComponent(const char*) override { return nullptr; }
    void DebugRequest(const char*, char* out, uint32_t size) override {
        if (size) out[0] = 0;
    }
    vr::DriverPose_t GetPose() override;

    void update(const wire::State& state, double ageSeconds);
    void disconnect();
    void applySettings(const ArmSettings& arm, double extraPrediction);

    std::string serial() const { return right_ ? "SWINGWAND-RIGHT" : "SWINGWAND-LEFT"; }
    uint32_t id() const { return id_; }
    uint64_t haptic() const { return haptic_; }

private:
    enum Input { kTriggerValue, kTriggerClick, kMenu, kSystem, kGrip, kInputCount };

    const bool right_;
    std::atomic<uint32_t> id_{vr::k_unTrackedDeviceIndexInvalid};
    vr::VRInputComponentHandle_t input_[kInputCount] = {};
    vr::VRInputComponentHandle_t haptic_ = vr::k_ulInvalidInputComponentHandle;
    std::mutex mutex_; // Guards everything below.
    ArmModel arm_;
    double extraPrediction_ = 0;
    vr::DriverPose_t pose_ = emptyPose();
    bool centered_ = false;
    uint16_t recenter_ = 0;
    int battery_ = -1;
};
