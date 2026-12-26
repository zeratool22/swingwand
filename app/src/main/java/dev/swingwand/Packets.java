package dev.swingwand;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Wire format; see PROTOCOL.md. */
final class Packets {
    static final int PHONE_PORT = 28461;
    static final int MAGIC = 0x444E5753;
    static final byte VERSION = 1;
    static final byte PING = 1;
    static final byte PONG = 2;
    static final byte STATE = 3;
    static final byte HAPTIC = 4;
    static final byte BYE = 5;
    static final int BUTTON_MENU = 1;
    static final int BUTTON_SYSTEM = 2;
    static final int BUTTON_GRIP = 4;

    private Packets() {}

    static ByteBuffer buffer(int size) {
        return ByteBuffer.allocateDirect(size).order(ByteOrder.LITTLE_ENDIAN);
    }

    private static void header(ByteBuffer b, byte type, int hand, int buttons) {
        b.clear();
        b.putInt(MAGIC).put(VERSION).put(type).put((byte) hand).put((byte) buttons);
    }

    /** Returns the type of a well-formed PC packet, or 0. */
    static int typeOf(ByteBuffer b) {
        if (b.remaining() < 8 || b.getInt(0) != MAGIC || b.get(4) != VERSION) return 0;
        int type = b.get(5);
        if (type == PING && b.remaining() >= 24) return type;
        if (type == HAPTIC && b.remaining() >= 12) return type;
        return 0;
    }

    static void pong(ByteBuffer out, int hand, ByteBuffer ping, long recvNs, long sendNs) {
        header(out, PONG, hand, 0);
        out.putInt(ping.getInt(8)).putInt(0).putLong(ping.getLong(16)).putLong(recvNs).putLong(sendNs).flip();
    }

    static void state(ByteBuffer out, int hand, int buttons, int seq, int recenter, int trigger, int battery,
                      long sensorNs, double[] q, double[] rate) {
        header(out, STATE, hand, buttons);
        out.putInt(seq).putShort((short) recenter).put((byte) trigger).put((byte) battery).putLong(sensorNs);
        for (int i = 0; i < 4; i++) out.putFloat((float) q[i]);
        for (int i = 0; i < 3; i++) out.putFloat((float) rate[i]);
        out.flip();
    }

    static void bye(ByteBuffer out, int hand) {
        header(out, BYE, hand, 0);
        out.flip();
    }
}
