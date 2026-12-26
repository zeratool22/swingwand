#include "devices.h"

#include <windows.h>

#include <algorithm>
#include <cstring>

namespace {
const char* kSection = "driver_swingwand";

vr::HmdQuaternion_t toOpenVr(Quat q) { return {q.w, q.x, q.y, q.z}; }

struct Monitor {
    uint32_t width = 1920, height = 1080, hz = 60;
};

Monitor mainMonitor() {
    Monitor m;
    DEVMODEW mode = {};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) || mode.dmPelsWidth == 0) return m;
    m.width = mode.dmPelsWidth;
    m.height = mode.dmPelsHeight;
    if (mode.dmDisplayFrequency > 1) m.hz = mode.dmDisplayFrequency; // 0 and 1 mean "default".
    return m;
}

void put(double (&out)[3], Vec3 v) {
    out[0] = v.x;
    out[1] = v.y;
    out[2] = v.z;
}
} // namespace

float setting(const char* key, float fallback) {
    vr::EVRSettingsError error = vr::VRSettingsError_None;
    const float v = vr::VRSettings()->GetFloat(kSection, key, &error);
    return error == vr::VRSettingsError_None ? v : fallback;
}

vr::DriverPose_t emptyPose() {
    vr::DriverPose_t p = {};
    p.qWorldFromDriverRotation.w = 1;
    p.qDriverFromHeadRotation.w = 1;
    p.qRotation.w = 1;
    p.result = vr::TrackingResult_Running_OutOfRange;
    return p;
}

// ---- VirtualHeadset ----

vr::EVRInitError VirtualHeadset::Activate(uint32_t id) {
    const auto c = vr::VRProperties()->TrackedDeviceToPropertyContainer(id);
    auto* p = vr::VRProperties();
    p->SetStringProperty(c, vr::Prop_ModelNumber_String, "SwingWand Virtual Headset");
    p->SetStringProperty(c, vr::Prop_ManufacturerName_String, "SwingWand");
    p->SetStringProperty(c, vr::Prop_TrackingSystemName_String, "swingwand");
    p->SetFloatProperty(c, vr::Prop_UserIpdMeters_Float, 0.001f); // Both eyes share one picture.
    p->SetFloatProperty(c, vr::Prop_UserHeadToEyeDepthMeters_Float, 0);
    // A rate that does not match the monitor makes SteamVR's window drop to about half of it.
    const float hz = setting("displayFrequency", 0);
    p->SetFloatProperty(c, vr::Prop_DisplayFrequency_Float, hz > 0 ? hz : static_cast<float>(mainMonitor().hz));
    p->SetFloatProperty(c, vr::Prop_SecondsFromVsyncToPhotons_Float, 0.011f);
    p->SetBoolProperty(c, vr::Prop_IsOnDesktop_Bool, false); // Avoids a "headset is not fullscreen" warning.
    p->SetBoolProperty(c, vr::Prop_DisplayDebugMode_Bool, true); // Gives the window a normal frame.
    // Without a proximity sensor that reports a wearer, SteamVR puts a motionless headset on standby.
    p->SetBoolProperty(c, vr::Prop_ContainsProximitySensor_Bool, true);
    vr::VRDriverInput()->CreateBooleanComponent(c, "/proximity", &proximity_);
    vr::VRDriverInput()->UpdateBooleanComponent(proximity_, true, 0);
    // A fixed floor and play area, so SteamVR does not ask for a room setup.
    p->SetUint64Property(c, vr::Prop_CurrentUniverseId_Uint64, 28461);
    p->SetStringProperty(c, vr::Prop_DriverProvidedChaperoneJson_String,
                         R"({"jsonid":"chaperone_info","version":5,"time":"2026-12-26T00:00:00Z","universes":[{)"
                         R"("collision_bounds":[[[-1.5,0,-1.5],[-1.5,2.4,-1.5],[1.5,2.4,-1.5],[1.5,0,-1.5]],)"
                         R"([[1.5,0,-1.5],[1.5,2.4,-1.5],[1.5,2.4,1.5],[1.5,0,1.5]],)"
                         R"([[1.5,0,1.5],[1.5,2.4,1.5],[-1.5,2.4,1.5],[-1.5,0,1.5]],)"
                         R"([[-1.5,0,1.5],[-1.5,2.4,1.5],[-1.5,2.4,-1.5],[-1.5,0,-1.5]]],)"
                         R"("play_area":[3,3],"seated":{"translation":[0,1.6,0],"yaw":0},)"
                         R"("standing":{"translation":[0,0,0],"yaw":0},"universeID":"28461"}]})");
    p->SetBoolProperty(c, vr::Prop_DriverProvidedChaperoneVisibility_Bool, false);
    id_ = id;
    return vr::VRInitError_None;
}

void* VirtualHeadset::GetComponent(const char* name) {
    if (std::strcmp(name, vr::IVRDisplayComponent_Version) == 0) return static_cast<vr::IVRDisplayComponent*>(this);
    return nullptr;
}

vr::DriverPose_t VirtualHeadset::GetPose() {
    vr::DriverPose_t p = emptyPose();
    p.vecPosition[1] = setting("headHeight", 1.6f);
    p.poseIsValid = true;
    p.deviceIsConnected = true;
    p.result = vr::TrackingResult_Running_OK;
    return p;
}

void VirtualHeadset::frame() {
    const uint32_t id = id_;
    if (id != vr::k_unTrackedDeviceIndexInvalid) {
        vr::VRServerDriverHost()->TrackedDevicePoseUpdated(id, GetPose(), sizeof(vr::DriverPose_t));
        vr::VRDriverInput()->UpdateBooleanComponent(proximity_, true, 0);
    }
}

void VirtualHeadset::GetWindowBounds(int32_t* x, int32_t* y, uint32_t* w, uint32_t* h) {
    *x = 0;
    *y = 0;
    *w = static_cast<uint32_t>(setting("windowWidth", 0));
    *h = static_cast<uint32_t>(setting("windowHeight", 0));
    if (*w > 0 && *h > 0) return;
    // SteamVR's window has no frame to drag or resize, so by default it covers the main monitor.
    const Monitor m = mainMonitor();
    *w = m.width;
    *h = m.height;
}

void VirtualHeadset::GetRecommendedRenderTargetSize(uint32_t* w, uint32_t* h) {
    *w = static_cast<uint32_t>(setting("renderWidth", 1920));
    *h = static_cast<uint32_t>(setting("renderHeight", 1080));
}

// Both eyes fill the whole window. They see practically the same picture, so it looks like an ordinary game.
void VirtualHeadset::GetEyeOutputViewport(vr::EVREye, uint32_t* x, uint32_t* y, uint32_t* w, uint32_t* h) {
    int32_t windowX, windowY;
    GetWindowBounds(&windowX, &windowY, w, h);
    *x = 0;
    *y = 0;
}

void VirtualHeadset::GetProjectionRaw(vr::EVREye, float* left, float* right, float* top, float* bottom) {
    int32_t x, y;
    uint32_t width, height;
    GetWindowBounds(&x, &y, &width, &height);
    const float vertical = std::tan(std::clamp(setting("viewAngle", 80), 30.f, 120.f) * 3.14159265f / 360);
    const float horizontal = vertical * width / height;
    *left = -horizontal;
    *right = horizontal;
    *top = -vertical;
    *bottom = vertical;
}

vr::DistortionCoordinates_t VirtualHeadset::ComputeDistortion(vr::EVREye, float u, float v) {
    return {{u, v}, {u, v}, {u, v}};
}

bool VirtualHeadset::ComputeInverseDistortion(vr::HmdVector2_t*, vr::EVREye, uint32_t, float, float) {
    return false; // SteamVR derives it from ComputeDistortion.
}

// ---- PhoneWand ----

vr::EVRInitError PhoneWand::Activate(uint32_t id) {
    const auto c = vr::VRProperties()->TrackedDeviceToPropertyContainer(id);
    auto* p = vr::VRProperties();
    p->SetStringProperty(c, vr::Prop_TrackingSystemName_String, "swingwand");
    p->SetStringProperty(c, vr::Prop_ManufacturerName_String, "HTC");
    p->SetStringProperty(c, vr::Prop_ModelNumber_String, "VIVE Controller Pro MV");
    p->SetStringProperty(c, vr::Prop_RenderModelName_String, "vr_controller_vive_1_5");
    p->SetStringProperty(c, vr::Prop_ControllerType_String, "vive_controller");
    p->SetStringProperty(c, vr::Prop_InputProfilePath_String, "{htc}/input/vive_controller_profile.json");
    p->SetInt32Property(c, vr::Prop_ControllerRoleHint_Int32,
                        right_ ? vr::TrackedControllerRole_RightHand : vr::TrackedControllerRole_LeftHand);
    p->SetBoolProperty(c, vr::Prop_DeviceProvidesBatteryStatus_Bool, true);

    auto* in = vr::VRDriverInput();
    in->CreateScalarComponent(c, "/input/trigger/value", &input_[kTriggerValue], vr::VRScalarType_Absolute,
                              vr::VRScalarUnits_NormalizedOneSided);
    in->CreateBooleanComponent(c, "/input/trigger/click", &input_[kTriggerClick]);
    in->CreateBooleanComponent(c, "/input/application_menu/click", &input_[kMenu]);
    in->CreateBooleanComponent(c, "/input/system/click", &input_[kSystem]);
    in->CreateBooleanComponent(c, "/input/grip/click", &input_[kGrip]);
    in->CreateHapticComponent(c, "/output/haptic", &haptic_);
    id_ = id;
    return vr::VRInitError_None;
}

vr::DriverPose_t PhoneWand::GetPose() {
    std::lock_guard lock(mutex_);
    return pose_;
}

void PhoneWand::applySettings(const ArmSettings& arm, double extraPrediction) {
    std::lock_guard lock(mutex_);
    arm_.settings = arm;
    extraPrediction_ = extraPrediction;
}

void PhoneWand::update(const wire::State& s, double ageSeconds) {
    const uint32_t id = id_;
    if (id == vr::k_unTrackedDeviceIndexInvalid) return;
    const Quat phone{s.q[3], s.q[0], s.q[1], s.q[2]};
    const double norm = phone.w * phone.w + phone.x * phone.x + phone.y * phone.y + phone.z * phone.z;
    if (!(norm > 0.98 && norm < 1.02)) return; // Also rejects NaN.

    vr::DriverPose_t p = emptyPose();
    bool batteryChanged;
    {
        std::lock_guard lock(mutex_);
        if (!centered_ || s.recenter != recenter_) {
            arm_.recenter(phone);
            recenter_ = s.recenter;
            centered_ = true;
        }
        const WandPose w = arm_.pose(phone, {s.rate[0], s.rate[1], s.rate[2]}, right_);
        p.qRotation = toOpenVr(w.rotation);
        put(p.vecPosition, w.position);
        put(p.vecVelocity, w.velocity);
        put(p.vecAngularVelocity, w.angularVelocity);
        p.poseTimeOffset = -(ageSeconds + extraPrediction_);
        p.poseIsValid = true;
        p.deviceIsConnected = true;
        p.result = vr::TrackingResult_Running_OK;
        pose_ = p;
        batteryChanged = battery_ != s.battery;
        battery_ = s.battery;
    }
    vr::VRServerDriverHost()->TrackedDevicePoseUpdated(id, p, sizeof(p));

    auto* in = vr::VRDriverInput();
    const double at = -ageSeconds;
    in->UpdateScalarComponent(input_[kTriggerValue], s.trigger / 255.f, at);
    in->UpdateBooleanComponent(input_[kTriggerClick], s.trigger > 200, at);
    in->UpdateBooleanComponent(input_[kMenu], s.h.buttons & wire::kMenu, at);
    in->UpdateBooleanComponent(input_[kSystem], s.h.buttons & wire::kSystem, at);
    in->UpdateBooleanComponent(input_[kGrip], s.h.buttons & wire::kGrip, at);
    if (batteryChanged) {
        const auto c = vr::VRProperties()->TrackedDeviceToPropertyContainer(id);
        vr::VRProperties()->SetFloatProperty(c, vr::Prop_DeviceBatteryPercentage_Float,
                                             std::clamp(static_cast<int>(s.battery), 0, 100) / 100.f);
    }
}

void PhoneWand::disconnect() {
    const uint32_t id = id_;
    if (id == vr::k_unTrackedDeviceIndexInvalid) return;
    vr::DriverPose_t p = emptyPose();
    {
        std::lock_guard lock(mutex_);
        pose_ = p;
        centered_ = false;
    }
    vr::VRServerDriverHost()->TrackedDevicePoseUpdated(id, p, sizeof(p));
    auto* in = vr::VRDriverInput();
    in->UpdateScalarComponent(input_[kTriggerValue], 0, 0);
    for (int i = kTriggerClick; i < kInputCount; i++) in->UpdateBooleanComponent(input_[i], false, 0);
}
