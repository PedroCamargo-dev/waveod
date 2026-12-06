package com.waveod.mirror;

import android.content.Context;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiInputPort;
import android.media.midi.MidiManager;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiReceiver;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.util.Arrays;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;

/**
 * USB-MIDI SysEx link layer matching WaveOD's src/editor/link.c and studio/waveod_studio/protocol.py.
 * Works directly over Android's native android.media.midi.MidiManager (USB-C OTG, no root/drivers).
 */
public final class WaveodLink {
    public static final int FLAG_REQUEST = 0x11;
    public static final int FLAG_DATA    = 0x12;
    public static final int FLAG_NAK     = 0x13;

    private static final int CHUNK_OUT = 0xB9;
    private static final int LINK_MAX  = 16383;
    private static final byte[] MP_HEADER = { 0x21, 0x25, 0x4D, 0x50, 0x00, 0x00 };

    public interface Listener {
        void onConnectionChanged(boolean connected, String deviceName);
        void onMessage(int cmd, byte[] payload);
    }

    public static final class Reply {
        public final int cmd;
        public final byte[] payload;

        public Reply(int cmd, byte[] payload) {
            this.cmd = cmd;
            this.payload = payload;
        }
    }

    private final MidiManager midiManager;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private final Listener listener;

    private final Object txLock = new Object();
    private volatile MidiDevice midiDevice;
    private volatile MidiInputPort inputPort;   // host -> pedal (MIDI IN on pedal)
    private volatile MidiOutputPort outputPort; // pedal -> host (MIDI OUT on pedal)
    private volatile MidiDeviceInfo activeInfo;
    private volatile boolean connected = false;
    private volatile boolean closed = false;
    private volatile String deviceName = "";

    // SysEx reassembly state (accessed on MIDI receiver thread)
    private final ByteArrayOutputStream sysexBuf = new ByteArrayOutputStream(512);
    private boolean inSysex = false;
    private final byte[] rxTransfer = new byte[LINK_MAX + 1];
    private int rxTotal = 0;
    private int rxGot = 0;
    private volatile long rxBytesTotal = 0;

    // Synchronous request/response queue
    private final BlockingQueue<Reply> replyQueue = new LinkedBlockingQueue<>(32);
    private volatile int expectedCmd = 0;

    private final MidiManager.DeviceCallback deviceCallback = new MidiManager.DeviceCallback() {
        @Override
        public void onDeviceAdded(MidiDeviceInfo device) {
            if (!connected && !closed) {
                tryConnectBest();
            }
        }

        @Override
        public void onDeviceRemoved(MidiDeviceInfo device) {
            if (activeInfo != null && activeInfo.getId() == device.getId()) {
                disconnectInternal();
                notifyState(false, "");
            }
        }
    };

    private final MidiReceiver receiver = new MidiReceiver() {
        @Override
        public void onSend(byte[] msg, int offset, int count, long timestamp) {
            rxBytesTotal += count;
            feedMidiBytes(msg, offset, count);
        }
    };

    public WaveodLink(Context context, Listener listener) {
        this.midiManager = (MidiManager) context.getSystemService(Context.MIDI_SERVICE);
        this.listener = listener;
    }

    public void start() {
        closed = false;
        if (midiManager == null) {
            notifyState(false, "MIDI indisponível");
            return;
        }
        midiManager.registerDeviceCallback(deviceCallback, mainHandler);
        tryConnectBest();
    }

    public void stop() {
        closed = true;
        if (midiManager != null) {
            try {
                midiManager.unregisterDeviceCallback(deviceCallback);
            } catch (Exception ignored) {}
        }
        disconnectInternal();
    }

    public boolean isConnected() {
        return connected && inputPort != null && outputPort != null;
    }

    public String getDeviceName() {
        return deviceName;
    }

    public long getAndResetRxBytes() {
        long v = rxBytesTotal;
        rxBytesTotal = 0;
        return v;
    }

    public void reconnect() {
        disconnectInternal();
        tryConnectBest();
    }

    private void tryConnectBest() {
        if (midiManager == null || closed) return;
        MidiDeviceInfo[] infos = midiManager.getDevices();
        if (infos == null || infos.length == 0) {
            notifyState(false, "");
            return;
        }

        MidiDeviceInfo chosen = null;
        for (MidiDeviceInfo info : infos) {
            if (info.getInputPortCount() < 1 || info.getOutputPortCount() < 1) continue;
            String name = describeDevice(info).toLowerCase();
            if (name.contains("matribox") || name.contains("sonicake") || name.contains("waveod")) {
                chosen = info;
                break;
            }
            if (chosen == null && info.getType() == MidiDeviceInfo.TYPE_USB) {
                chosen = info;
            }
        }
        if (chosen == null) {
            notifyState(false, "");
            return;
        }
        openDevice(chosen);
    }

    private static String describeDevice(MidiDeviceInfo info) {
        Bundle props = info.getProperties();
        if (props == null) return "USB MIDI";
        String prod = props.getString(MidiDeviceInfo.PROPERTY_PRODUCT);
        String name = props.getString(MidiDeviceInfo.PROPERTY_NAME);
        String mfr  = props.getString(MidiDeviceInfo.PROPERTY_MANUFACTURER);
        if (prod != null && !prod.isEmpty()) return prod;
        if (name != null && !name.isEmpty()) return name;
        if (mfr != null && !mfr.isEmpty()) return mfr;
        return "USB MIDI";
    }

    private void openDevice(final MidiDeviceInfo info) {
        if (midiManager == null || closed) return;
        midiManager.openDevice(info, device -> {
            if (closed || device == null) {
                if (device != null) {
                    try { device.close(); } catch (IOException ignored) {}
                }
                notifyState(false, "");
                return;
            }
            disconnectInternal();
            MidiInputPort inP = device.openInputPort(0);
            MidiOutputPort outP = device.openOutputPort(0);
            if (inP == null || outP == null) {
                try { if (inP != null) inP.close(); } catch (IOException ignored) {}
                try { if (outP != null) outP.close(); } catch (IOException ignored) {}
                try { device.close(); } catch (IOException ignored) {}
                notifyState(false, "");
                return;
            }
            outP.connect(receiver);
            midiDevice = device;
            inputPort = inP;
            outputPort = outP;
            activeInfo = info;
            deviceName = describeDevice(info);
            connected = true;
            replyQueue.clear();
            notifyState(true, deviceName);
        }, mainHandler);
    }

    private void disconnectInternal() {
        connected = false;
        activeInfo = null;
        MidiOutputPort outP = outputPort;
        outputPort = null;
        if (outP != null) {
            try { outP.disconnect(receiver); } catch (Exception ignored) {}
            try { outP.close(); } catch (IOException ignored) {}
        }
        MidiInputPort inP = inputPort;
        inputPort = null;
        if (inP != null) {
            try { inP.close(); } catch (IOException ignored) {}
        }
        MidiDevice dev = midiDevice;
        midiDevice = null;
        if (dev != null) {
            try { dev.close(); } catch (IOException ignored) {}
        }
        inSysex = false;
        rxTotal = 0;
        rxGot = 0;
        replyQueue.clear();
    }

    private void notifyState(boolean isConn, String name) {
        if (listener != null) {
            mainHandler.post(() -> listener.onConnectionChanged(isConn, name));
        }
    }

    /** Send a fire-and-forget WaveOD command (e.g. remote touch/buttons). */
    public boolean sendCommand(int cmd, byte[] payload) {
        MidiInputPort port = inputPort;
        if (!connected || port == null) return false;
        byte[] z = Lzo1x.store(payload);
        byte[] transfer = new byte[8 + z.length];
        putU32LE(transfer, 0, cmd);
        putU32LE(transfer, 4, z.length);
        System.arraycopy(z, 0, transfer, 8, z.length);
        return sendTransfer(port, transfer, FLAG_REQUEST);
    }

    /** Send a WaveOD command and wait for its matching reply (or null on timeout). */
    public Reply request(int cmd, byte[] payload, long timeoutMs) {
        if (!isConnected()) return null;
        expectedCmd = cmd;
        replyQueue.clear();
        if (!sendCommand(cmd, payload)) return null;
        long deadline = System.currentTimeMillis() + timeoutMs;
        while (isConnected()) {
            long rem = deadline - System.currentTimeMillis();
            if (rem <= 0) return null;
            try {
                Reply r = replyQueue.poll(Math.min(rem, 100), TimeUnit.MILLISECONDS);
                if (r != null && r.cmd == cmd) {
                    return r;
                }
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                return null;
            }
        }
        return null;
    }

    private boolean sendTransfer(MidiInputPort port, byte[] data, int flag) {
        synchronized (txLock) {
            int total = data.length;
            int off = 0;
            while (off < total) {
                int n = Math.min(CHUNK_OUT, total - off);
                byte[] pkt = new byte[13 + 2 * n + 1];
                pkt[0] = (byte) 0xF0;
                System.arraycopy(MP_HEADER, 0, pkt, 1, 6);
                int sum = 0;
                for (int i = 0; i < n; i++) {
                    int b = data[off + i] & 0xFF;
                    int hi = (b >>> 4) & 0x0F;
                    int lo = b & 0x0F;
                    pkt[13 + 2 * i] = (byte) hi;
                    pkt[13 + 2 * i + 1] = (byte) lo;
                    sum += hi + lo;
                }
                pkt[7] = (byte) (sum & 0x7F);
                pkt[8] = (byte) flag;
                pkt[9] = (byte) (total & 0x7F);
                pkt[10] = (byte) ((total >>> 7) & 0x7F);
                pkt[11] = (byte) (off & 0x7F);
                pkt[12] = (byte) ((off >>> 7) & 0x7F);
                pkt[13 + 2 * n] = (byte) 0xF7;
                try {
                    port.send(pkt, 0, pkt.length);
                } catch (IOException e) {
                    disconnectInternal();
                    notifyState(false, "");
                    return false;
                }
                off += n;
            }
            return true;
        }
    }

    private void feedMidiBytes(byte[] buf, int offset, int count) {
        for (int i = 0; i < count; i++) {
            int b = buf[offset + i] & 0xFF;
            if (b == 0xF0) {
                inSysex = true;
                sysexBuf.reset();
                sysexBuf.write(b);
            } else if (b >= 0xF8) {
                // MIDI realtime messages allowed inside SysEx
            } else if ((b & 0x80) != 0 && b != 0xF7) {
                inSysex = false;
            } else if (inSysex) {
                if (sysexBuf.size() < 512) {
                    sysexBuf.write(b);
                }
                if (b == 0xF7) {
                    inSysex = false;
                    byte[] pkt = sysexBuf.toByteArray();
                    if (pkt.length >= 14 && pkt.length < 512) {
                        handlePacket(pkt);
                    }
                }
            }
        }
    }

    private void handlePacket(byte[] p) {
        if (p[3] != 0x4D || p[4] != 0x50) return; // 'M','P'
        int nbytes = (p.length - 14) / 2;
        if (nbytes < 1) return;
        int total = (p[9] & 0x7F) | ((p[10] & 0x7F) << 7);
        int off   = (p[11] & 0x7F) | ((p[12] & 0x7F) << 7);
        int cs    = p[7] & 0x7F;
        int flag  = p[8] & 0xFF;
        if (flag == FLAG_NAK) return;

        if (rxGot != off || off == 0) {
            if (off != 0) {
                rxGot = 0;
                rxTotal = 0;
                return;
            }
            rxTotal = total;
            rxGot = 0;
        }
        int got = rxGot + nbytes;
        if (got > rxTotal || got > LINK_MAX) {
            rxGot = 0;
            rxTotal = 0;
            return;
        }
        if (cs >= 6) {
            int sum = 0;
            for (int i = 0; i < 2 * nbytes; i++) {
                sum += (p[13 + i] & 0x7F);
            }
            if ((sum & 0x7F) != cs) {
                rxGot = 0;
                rxTotal = 0;
                return;
            }
        }
        for (int i = 0; i < nbytes; i++) {
            int hi = p[13 + 2 * i] & 0x0F;
            int lo = p[14 + 2 * i] & 0x0F;
            rxTransfer[off + i] = (byte) ((hi << 4) | lo);
        }
        rxGot = got;
        if (rxGot == rxTotal) {
            int len = rxTotal;
            rxGot = 0;
            rxTotal = 0;
            dispatchTransfer(rxTransfer, len);
        }
    }

    private void dispatchTransfer(byte[] data, int len) {
        int at = 0;
        while (at + 8 <= len) {
            int cmd = getU32LE(data, at);
            int zlen = getU32LE(data, at + 4);
            if (zlen < 0 || zlen > len - at - 8) break;
            byte[] payload;
            if (zlen == 0) {
                payload = new byte[0];
            } else {
                payload = Lzo1x.decompress(data, at + 8, zlen, 16384);
                if (payload == null) payload = new byte[0];
            }
            if (cmd == expectedCmd) {
                replyQueue.offer(new Reply(cmd, payload));
            }
            if (listener != null) {
                listener.onMessage(cmd, payload);
            }
            at += 8 + zlen;
        }
    }

    public static void putU32LE(byte[] b, int off, int v) {
        b[off]     = (byte) (v & 0xFF);
        b[off + 1] = (byte) ((v >>> 8) & 0xFF);
        b[off + 2] = (byte) ((v >>> 16) & 0xFF);
        b[off + 3] = (byte) ((v >>> 24) & 0xFF);
    }

    public static void putU16LE(byte[] b, int off, int v) {
        b[off]     = (byte) (v & 0xFF);
        b[off + 1] = (byte) ((v >>> 8) & 0xFF);
    }

    public static int getU32LE(byte[] b, int off) {
        return (b[off] & 0xFF)
             | ((b[off + 1] & 0xFF) << 8)
             | ((b[off + 2] & 0xFF) << 16)
             | ((b[off + 3] & 0xFF) << 24);
    }

    public static int getU16LE(byte[] b, int off) {
        return (b[off] & 0xFF) | ((b[off + 1] & 0xFF) << 8);
    }
}
