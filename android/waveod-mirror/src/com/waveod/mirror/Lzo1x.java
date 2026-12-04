package com.waveod.mirror;

import java.util.Arrays;

/**
 * Exact Java port of WaveOD's src/editor/lzo.c (LZO1X decompress + store).
 */
public final class Lzo1x {
    private Lzo1x() {}

    public static byte[] store(byte[] src) {
        int n = src.length;
        byte[] out;
        int op = 0;
        if (n == 0) {
            out = new byte[3];
        } else if (n <= 238) {
            out = new byte[1 + n + 3];
            out[op++] = (byte) (n + 17);
            System.arraycopy(src, 0, out, op, n);
            op += n;
        } else {
            int k = (n - 18) / 255;
            int r = (n - 18) % 255;
            if (r == 0) {
                k--;
                r = 255;
            }
            out = new byte[1 + k + 1 + n + 3];
            out[op++] = 0;
            op += k; // zero-initialized by JVM
            out[op++] = (byte) r;
            System.arraycopy(src, 0, out, op, n);
            op += n;
        }
        out[op++] = 0x11;
        out[op++] = 0x00;
        out[op++] = 0x00;
        return out;
    }

    public static byte[] decompress(byte[] src, int offset, int length, int maxOut) {
        int ip = offset;
        int end = offset + length;
        byte[] dst = new byte[maxOut];
        int op = 0;
        int t = 0;

        // States: 0=LOOP, 1=FIRST_LITERAL, 2=MATCH, 3=MATCH_DONE, 4=MATCH_NEXT
        int st = 0;

        if (ip >= end) return null;
        int first = src[ip] & 0xFF;
        if (first > 17) {
            ip++;
            t = first - 17;
            if (end - ip < t || maxOut - op < t) return null;
            System.arraycopy(src, ip, dst, op, t);
            op += t;
            ip += t;
            st = (t < 4) ? 4 : 1;
        }

        while (true) {
            switch (st) {
                case 0: { // LOOP
                    if (ip >= end) return null;
                    t = src[ip++] & 0xFF;
                    if (t >= 16) {
                        st = 2;
                        break;
                    }
                    if (t == 0) {
                        while (true) {
                            if (ip >= end) return null;
                            int b = src[ip] & 0xFF;
                            if (b != 0) break;
                            t += 255;
                            ip++;
                        }
                        t += 15 + (src[ip++] & 0xFF);
                    }
                    int lit = t + 3;
                    if (end - ip < lit || maxOut - op < lit) return null;
                    System.arraycopy(src, ip, dst, op, lit);
                    op += lit;
                    ip += lit;
                    st = 1;
                    break;
                }
                case 1: { // FIRST_LITERAL
                    if (ip >= end) return null;
                    t = src[ip++] & 0xFF;
                    if (t >= 16) {
                        st = 2;
                        break;
                    }
                    if (ip >= end) return null;
                    int m = op - (1 + 0x0800) - (t >>> 2) - ((src[ip++] & 0xFF) << 2);
                    if (m < 0 || maxOut - op < 3) return null;
                    dst[op++] = dst[m++];
                    dst[op++] = dst[m++];
                    dst[op++] = dst[m];
                    st = 3;
                    break;
                }
                case 2: { // MATCH
                    int m;
                    if (t >= 64) {
                        if (ip >= end) return null;
                        m = op - 1 - ((t >>> 2) & 7) - ((src[ip++] & 0xFF) << 3);
                        t = (t >>> 5) - 1 + 2;
                    } else if (t >= 32) {
                        t &= 31;
                        if (t == 0) {
                            while (true) {
                                if (ip >= end) return null;
                                int b = src[ip] & 0xFF;
                                if (b != 0) break;
                                t += 255;
                                ip++;
                            }
                            t += 31 + (src[ip++] & 0xFF);
                        }
                        if (end - ip < 2) return null;
                        int w = (src[ip] & 0xFF) | ((src[ip + 1] & 0xFF) << 8);
                        ip += 2;
                        m = op - 1 - (w >>> 2);
                        t += 2;
                    } else if (t >= 16) {
                        m = op - ((t & 8) << 11);
                        t &= 7;
                        if (t == 0) {
                            while (true) {
                                if (ip >= end) return null;
                                int b = src[ip] & 0xFF;
                                if (b != 0) break;
                                t += 255;
                                ip++;
                            }
                            t += 7 + (src[ip++] & 0xFF);
                        }
                        if (end - ip < 2) return null;
                        int w = (src[ip] & 0xFF) | ((src[ip + 1] & 0xFF) << 8);
                        ip += 2;
                        m -= (w >>> 2);
                        if (m == op) {
                            return Arrays.copyOf(dst, op);
                        }
                        m -= 0x4000;
                        t += 2;
                    } else {
                        if (ip >= end) return null;
                        m = op - 1 - (t >>> 2) - ((src[ip++] & 0xFF) << 2);
                        t = 2;
                    }
                    if (m < 0 || maxOut - op < t) return null;
                    for (int k = 0; k < t; k++) {
                        dst[op++] = dst[m++];
                    }
                    st = 3;
                    break;
                }
                case 3: { // MATCH_DONE
                    t = src[ip - 2] & 3;
                    if (t == 0) {
                        st = 0;
                        break;
                    }
                    if (end - ip < t || maxOut - op < t) return null;
                    System.arraycopy(src, ip, dst, op, t);
                    op += t;
                    ip += t;
                    st = 4;
                    break;
                }
                case 4: { // MATCH_NEXT
                    if (ip >= end) return null;
                    t = src[ip++] & 0xFF;
                    st = 2;
                    break;
                }
                default:
                    return null;
            }
        }
    }
}
