package dev.swingwand;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

public class FusionTest {
    private static final double DT = 1 / 462.0;
    private static final double G = 9.80665;

    /** Simulates a phone on the end of an arm and returns the worst tilt error over the last ten seconds. */
    private static double worstTilt(double amplitude, double hz, double lever, double[] bias) {
        Fusion f = new Fusion();
        double[] q = Fusion.exp(new double[]{0.4, -0.2, 0.9}, 1);
        double worst = 0;
        double w = 2 * Math.PI * hz;
        double seconds = 40;
        for (int i = 0; i < seconds / DT; i++) {
            double t = i * DT;
            boolean swing = t > 5;
            double s = swing ? amplitude * w * Math.cos(w * (t - 5)) : 0;
            double sDot = swing ? -amplitude * w * w * Math.sin(w * (t - 5)) : 0;
            double[] body = {s, 0, 0};
            // Lever along the phone's Y axis: tangential and centripetal acceleration in body axes.
            double[] up = Fusion.rotate(new double[]{-q[0], -q[1], -q[2], q[3]}, new double[]{0, 0, G});
            long ns = (long) (t * 1e9) + 1;
            f.accel(ns, up[0], up[1] - s * s * lever, up[2] + sDot * lever);
            f.gyro(ns, body[0] + bias[0], body[1] + bias[1], body[2] + bias[2]);
            if (t > seconds - 10) {
                double[] got = Fusion.rotate(f.orientation(), Fusion.rotate(
                        new double[]{-q[0], -q[1], -q[2], q[3]}, new double[]{0, 0, 1}));
                worst = Math.max(worst, Math.toDegrees(Math.acos(Math.min(1, got[2]))));
            }
            double mid = t + DT / 2;
            double rate = mid > 5 ? amplitude * w * Math.cos(w * (mid - 5)) : 0;
            q = Fusion.mul(q, Fusion.exp(new double[]{rate, 0, 0}, DT));
        }
        return worst;
    }

    @Test
    public void restingPhoneFindsUpAndGyroBias() {
        Fusion f = new Fusion();
        for (int i = 0; i < 462 * 20; i++) { // Long enough for the start-up tilt to decay.
            long t = (long) (i * DT * 1e9) + 1;
            f.accel(t, 0, G * Math.sin(0.5), G * Math.cos(0.5));
            f.gyro(t, 0.008, -0.01, 0.004);
        }
        assertTrue(f.resting());
        assertEquals(0.008, f.bias()[0], 2e-4);
        assertEquals(-0.01, f.bias()[1], 2e-4);
        double[] up = Fusion.rotate(f.orientation(), new double[]{0, Math.sin(0.5), Math.cos(0.5)});
        assertEquals(1, up[2], 1e-5);
    }

    @Test
    public void fastSwingsOnALongArmDoNotTiltTheHorizon() {
        double worst = worstTilt(0.8, 1.5, 0.7, new double[]{0.008, -0.01, 0.004});
        assertTrue("worst tilt " + worst, worst < 3);
    }

    @Test
    public void steadyTurnIsNotMistakenForBias() {
        Fusion f = new Fusion();
        for (int i = 0; i < 462 * 10; i++) {
            long t = (long) (i * DT * 1e9) + 1;
            f.accel(t, 0, 0, G);
            f.gyro(t, 0, 0, 0.2);
        }
        assertEquals(0, f.bias()[2], 1e-9);
        double[] x = Fusion.rotate(f.orientation(), new double[]{1, 0, 0});
        assertEquals(Math.IEEEremainder(0.2 * 10, 2 * Math.PI), Math.atan2(x[1], x[0]), 0.01);
    }

    @Test
    public void largeStoredBiasIsRejected() {
        Fusion f = new Fusion();
        f.setBias(1, 0, 0);
        assertEquals(0, f.bias()[0], 0);
    }
}
