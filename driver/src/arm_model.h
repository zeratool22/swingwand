#pragma once
#include "math3d.h"

// Turns the phone's orientation into a controller pose in OpenVR space (X right, Y up, Z back).
// The phone's top edge points along the saber and its screen faces up.
struct ArmSettings {
    double side = 0.18;     // Rest position of the hand, metres from the centre line.
    double height = 1.05;
    double forward = 0.35;  // In front of the head.
    double reach = 0.45;    // Distance from the pivot to the hand. 0 keeps the hand still.
    double pitchOffset = 0; // Radians; positive raises the saber tip.
};

struct WandPose {
    Quat rotation;
    Vec3 position;
    Vec3 velocity;
    Vec3 angularVelocity; // World axes.
};

class ArmModel {
public:
    // The controller's tracking origin sits this far in front of the hand on the Vive wand model.
    static constexpr double kGripToOrigin = 0.097;

    ArmSettings settings;

    // Makes the direction the phone's top edge points to now the forward direction.
    void recenter(Quat phone) {
        Vec3 f = rotate(toVr(phone), {0, 0, -1});
        // Pointing nearly straight up or down gives no heading; use the side the screen faces away from.
        if (std::hypot(f.x, f.z) < 0.2) f = rotate(toVr(phone), {0, f.y > 0 ? -1.0 : 1.0, 0});
        yaw_ = std::atan2(f.x, -f.z);
    }

    WandPose pose(Quat phone, Vec3 phoneRate, bool right) const {
        const Quat heading = aboutY(yaw_);
        const Quat arm = heading * toVr(phone);
        WandPose out;
        out.rotation = arm * aboutX(settings.pitchOffset);
        out.angularVelocity = rotate(arm, {phoneRate.x, phoneRate.z, -phoneRate.y});

        const Vec3 rest{right ? settings.side : -settings.side, settings.height, -settings.forward};
        const Vec3 pivot = rest + Vec3{0, 0, settings.reach};
        const Vec3 fromPivot = rotate(arm, {0, 0, -settings.reach}) + rotate(out.rotation, {0, 0, -kGripToOrigin});
        out.position = pivot + fromPivot;
        out.velocity = cross(out.angularVelocity, fromPivot);
        return out;
    }

private:
    // Sensor axes (X right, Y top edge, Z out of the screen; world Z up) to OpenVR axes, on both sides.
    static Quat toVr(Quat q) { return {q.w, q.x, q.z, -q.y}; }

    double yaw_ = 0;
};
