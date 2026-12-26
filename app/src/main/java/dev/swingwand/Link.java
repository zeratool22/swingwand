package dev.swingwand;

import android.os.SystemClock;

import java.io.IOException;
import java.net.InetSocketAddress;
import java.net.SocketAddress;
import java.nio.ByteBuffer;
import java.nio.channels.DatagramChannel;

/** Answers the PC driver and sends it controller states. The first PC to call keeps the phone. */
final class Link extends Thread {
    interface Listener {
        void onHaptic(int millis, int amplitude);
    }

    private static final long PEER_TIMEOUT_NS = 3_000_000_000L;

    private final Listener listener;
    private final ByteBuffer stateBuffer = Packets.buffer(64);
    private volatile DatagramChannel channel;
    private volatile SocketAddress peer;
    private volatile long lastPingNs;
    private volatile boolean running = true;
    volatile int hand;
    volatile String error;

    Link(int hand, Listener listener) {
        super("link");
        this.hand = hand;
        this.listener = listener;
    }

    /** The PC's address, or null while no PC is calling. */
    String peerName() {
        SocketAddress p = peer;
        if (p == null || SystemClock.elapsedRealtimeNanos() - lastPingNs > PEER_TIMEOUT_NS) return null;
        return ((InetSocketAddress) p).getAddress().getHostAddress();
    }

    @Override
    public void run() {
        while (running) {
            try (DatagramChannel c = DatagramChannel.open()) {
                c.socket().setReuseAddress(true);
                c.bind(new InetSocketAddress(Packets.PHONE_PORT));
                channel = c;
                error = null;
                receive(c);
            } catch (IOException e) {
                if (!running) return;
                error = e.getMessage();
                SystemClock.sleep(500); // Wi-Fi may be changing; open a new socket.
            }
        }
    }

    private void receive(DatagramChannel c) throws IOException {
        ByteBuffer in = Packets.buffer(64);
        ByteBuffer out = Packets.buffer(64);
        while (running) {
            in.clear();
            SocketAddress from = c.receive(in);
            long now = SystemClock.elapsedRealtimeNanos();
            in.flip();
            int type = Packets.typeOf(in);
            boolean known = from.equals(peer);
            if (type == Packets.PING) {
                if (!known && peer != null && now - lastPingNs < PEER_TIMEOUT_NS) continue;
                peer = from;
                lastPingNs = now;
                Packets.pong(out, hand, in, now, SystemClock.elapsedRealtimeNanos());
                c.send(out, from);
            } else if (type == Packets.HAPTIC && known) {
                listener.onHaptic(in.getShort(8) & 0xffff, in.get(10) & 0xff);
            }
        }
    }

    /** Called from the sensor thread only. */
    void sendState(int buttons, int seq, int recenter, int trigger, int battery, long sensorNs,
                   double[] q, double[] rate) {
        DatagramChannel c = channel;
        SocketAddress p = peer;
        if (c == null || p == null || SystemClock.elapsedRealtimeNanos() - lastPingNs > PEER_TIMEOUT_NS) return;
        Packets.state(stateBuffer, hand, buttons, seq, recenter, trigger, battery, sensorNs, q, rate);
        try {
            c.send(stateBuffer, p);
        } catch (IOException ignored) {
            // The next sample carries the full state again.
        }
    }

    /** Must not run on the main thread: it uses the network. */
    void shutdown() {
        running = false;
        DatagramChannel c = channel;
        if (c == null) return;
        try {
            SocketAddress p = peer;
            if (p != null) {
                ByteBuffer out = Packets.buffer(8);
                Packets.bye(out, hand);
                c.send(out, p);
            }
            c.close();
        } catch (IOException ignored) {
            // Already closed.
        }
    }
}
