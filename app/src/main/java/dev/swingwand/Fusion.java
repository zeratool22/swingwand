package dev.swingwand;

/**
 * Turns gyroscope and accelerometer samples into an orientation, without a camera or magnetometer.
 *
 * <p>The gyroscope is integrated directly, so swings are followed without lag. Gravity only corrects
 * slow tilt drift: accelerations are rotated into the gyro frame and averaged there over a few seconds,
 * which cancels the accelerations of a swing (the idea behind the VQF filter by Laidig and Seel).
 * Heading has no reference and drifts slowly; the PC side recenters it on request.
 *
 * <p>World frame: Z up. Quaternions are x, y, z, w and map the phone's sensor axes to the world.
 * Not thread safe: feed and read it from one thread.
 */
final class Fusion {
    private static final double GRAVITY_TAU = 3.0;
    private static final double REST_TAU = 0.5;
    private static final double REST_SECONDS = 1.5;
    private static final double REST_GYRO = Math.toRadians(1.5);
    private static final double REST_ACCEL = 0.25;
    private static final double MAX_BIAS = Math.toRadians(3);

    private final double[] gyroQ = {0, 0, 0, 1};
    private final double[] tiltQ = {0, 0, 0, 1};
    private final double[] bias = new double[3];
    private final double[] stage1 = new double[3];
    private final double[] stage2 = new double[3];
    private final double[] restGyro = new double[3];
    private final double[] restAccel = new double[3];
    private final double[] rate = new double[3];
    private final double[] lastRaw = new double[3];
    private long lastGyroNs;
    private long lastAccelNs;
    private double gravitySeconds;
    private double stillSeconds;

    void setBias(double x, double y, double z) {
        if (Math.sqrt(x * x + y * y + z * z) > MAX_BIAS) return;
        bias[0] = x;
        bias[1] = y;
        bias[2] = z;
    }

    double[] bias() {
        return bias.clone();
    }

    /** True once the phone has lain still long enough to measure the gyro's zero offset. */
    boolean resting() {
        return stillSeconds >= REST_SECONDS;
    }

    boolean ready() {
        return lastGyroNs != 0 && gravitySeconds > 0.2;
    }

    /** Bias-corrected angular velocity in the phone's axes, rad/s. */
    double[] rate() {
        return rate.clone();
    }

    double[] orientation() {
        double[] q = mul(tiltQ, gyroQ);
        return normalized(q);
    }

    void gyro(long tNs, double x, double y, double z) {
        double dt = lastGyroNs == 0 ? 0 : (tNs - lastGyroNs) / 1e9;
        if (dt < 0) return;
        double[] raw = {x, y, z};
        if (lastGyroNs == 0) copy(raw, restGyro);
        if (dt > 0) {
            updateRest(raw, dt);
            // The trapezoid rule needs both ends of the interval; a long gap is bridged as well as possible.
            double[] w = new double[3];
            for (int i = 0; i < 3; i++) w[i] = 0.5 * (raw[i] + lastRaw[i]) - bias[i];
            copy(normalized(mul(gyroQ, exp(w, Math.min(dt, 0.1)))), gyroQ);
        }
        for (int i = 0; i < 3; i++) rate[i] = raw[i] - bias[i];
        copy(raw, lastRaw);
        lastGyroNs = tNs;
    }

    void accel(long tNs, double x, double y, double z) {
        double dt = lastAccelNs == 0 ? 0 : (tNs - lastAccelNs) / 1e9;
        if (lastAccelNs == 0) copy(new double[]{x, y, z}, restAccel);
        lastAccelNs = tNs;
        if (dt <= 0 || dt > 0.5 || lastGyroNs == 0) return;
        double[] a = {x, y, z};
        double restGain = 1 - Math.exp(-dt / REST_TAU);
        for (int i = 0; i < 3; i++) {
            if (Math.abs(a[i] - restAccel[i]) > REST_ACCEL) stillSeconds = 0;
            restAccel[i] += restGain * (a[i] - restAccel[i]);
        }

        double[] world = rotate(gyroQ, a);
        gravitySeconds += dt;
        // A plain average until the filter has seen a full time constant, so startup is fast.
        double gain = Math.max(1 - Math.exp(-2 * dt / GRAVITY_TAU), dt / gravitySeconds);
        for (int i = 0; i < 3; i++) {
            stage1[i] += gain * (world[i] - stage1[i]);
            stage2[i] += gain * (stage1[i] - stage2[i]);
        }
        double[] up = rotate(tiltQ, stage2);
        double n = Math.sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
        if (n < 1) return;
        copy(normalized(mul(shortestToUp(up[0] / n, up[1] / n, up[2] / n), tiltQ)), tiltQ);
    }

    private void updateRest(double[] raw, double dt) {
        double gain = 1 - Math.exp(-dt / REST_TAU);
        boolean moved = false;
        double size = 0;
        for (int i = 0; i < 3; i++) {
            if (Math.abs(raw[i] - restGyro[i]) > REST_GYRO) moved = true;
            restGyro[i] += gain * (raw[i] - restGyro[i]);
            size += restGyro[i] * restGyro[i];
        }
        if (moved || Math.sqrt(size) > MAX_BIAS) {
            stillSeconds = 0;
            return;
        }
        stillSeconds += dt;
        if (resting()) {
            for (int i = 0; i < 3; i++) bias[i] += gain * (restGyro[i] - bias[i]);
        }
    }

    /** Smallest rotation that takes the given unit vector to +Z. */
    private static double[] shortestToUp(double x, double y, double z) {
        if (z < -0.999999) return new double[]{1, 0, 0, 0};
        return normalized(new double[]{y, -x, 0, 1 + z});
    }

    static double[] mul(double[] a, double[] b) {
        return new double[]{
                a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
                a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
                a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    }

    static double[] rotate(double[] q, double[] v) {
        double[] p = mul(mul(q, new double[]{v[0], v[1], v[2], 0}), new double[]{-q[0], -q[1], -q[2], q[3]});
        return new double[]{p[0], p[1], p[2]};
    }

    static double[] exp(double[] w, double dt) {
        double angle = Math.sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]) * dt;
        double k = angle < 1e-9 ? 0.5 * dt : Math.sin(angle / 2) / angle * dt;
        return new double[]{w[0] * k, w[1] * k, w[2] * k, Math.cos(angle / 2)};
    }

    private static double[] normalized(double[] q) {
        double n = Math.sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        for (int i = 0; i < 4; i++) q[i] /= n;
        return q;
    }

    private static void copy(double[] from, double[] to) {
        System.arraycopy(from, 0, to, 0, to.length);
    }
}
