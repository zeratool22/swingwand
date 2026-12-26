package dev.swingwand;

import static org.junit.Assert.assertEquals;

import org.junit.Test;

import java.nio.ByteBuffer;

public class PacketsTest {
    @Test
    public void stateMatchesTheDocumentedLayout() {
        ByteBuffer b = Packets.buffer(64);
        Packets.state(b, 1, 5, 77, 70000, 255, 88, 123456789012L, new double[]{.1, .2, .3, .9}, new double[]{1, 2, 3});
        assertEquals(52, b.remaining());
        assertEquals('S', b.get(0));
        assertEquals('W', b.get(1));
        assertEquals('N', b.get(2));
        assertEquals('D', b.get(3));
        assertEquals(1, b.get(6));
        assertEquals(5, b.get(7));
        assertEquals(77, b.getInt(8));
        assertEquals(70000 & 0xffff, b.getShort(12) & 0xffff);
        assertEquals(255, b.get(14) & 0xff);
        assertEquals(88, b.get(15));
        assertEquals(123456789012L, b.getLong(16));
        assertEquals(.9f, b.getFloat(36), 0);
        assertEquals(3f, b.getFloat(48), 0);
    }

    @Test
    public void pongEchoesThePing() {
        ByteBuffer ping = Packets.buffer(24);
        ping.putInt(Packets.MAGIC).put((byte) 1).put(Packets.PING).putShort((short) 0)
                .putInt(9).putInt(0).putLong(42).flip();
        assertEquals(Packets.PING, Packets.typeOf(ping));
        ByteBuffer b = Packets.buffer(64);
        Packets.pong(b, 0, ping, 100, 101);
        assertEquals(40, b.remaining());
        assertEquals(9, b.getInt(8));
        assertEquals(42, b.getLong(16));
        assertEquals(101, b.getLong(32));
    }

    @Test
    public void malformedPacketsAreIgnored() {
        ByteBuffer b = Packets.buffer(24);
        assertEquals(0, Packets.typeOf(b));
        b.putInt(Packets.MAGIC).put((byte) 1).put(Packets.PING).putShort((short) 0).flip();
        assertEquals(0, Packets.typeOf(b)); // Too short for a ping.
        b.clear();
        b.limit(3);
        assertEquals(0, Packets.typeOf(b));
    }
}
