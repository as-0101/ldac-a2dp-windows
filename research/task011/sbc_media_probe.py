"""TASK-011: isolated SBC/RTP media-path experiment; not a Windows driver.
Requires Python 3 and FFmpeg with SBC encode/decode support.
"""
import hashlib
import struct
import subprocess


def ff(*args, data=None):
    return subprocess.run(['ffmpeg', '-v', 'error', *args], input=data,
                          stdout=subprocess.PIPE, check=True).stdout


def frames(blob):
    pos = 0
    while pos < len(blob):
        if len(blob)-pos < 4 or blob[pos] != 0x9c:
            raise ValueError('invalid SBC frame header')
        cfg, bp = blob[pos+1:pos+3]
        rate = (16000, 32000, 44100, 48000)[cfg >> 6]
        blocks = (4, 8, 12, 16)[(cfg >> 4) & 3]
        mode = (cfg >> 2) & 3
        bands = 8 if cfg & 1 else 4
        channels = 1 if mode == 0 else 2
        if not 2 <= bp <= min(250, (16 if mode < 2 else 32)*bands):
            raise ValueError('invalid bitpool')
        bits = blocks*bp*(channels if mode < 2 else 1) + (bands if mode == 3 else 0)
        size = 4 + bands*channels//2 + (bits+7)//8
        if pos+size > len(blob):
            raise ValueError('truncated frame')
        yield blob[pos:pos+size], blocks*bands, rate
        pos += size


def packetize(items, mtu, seq=65534, ts=0xfffffff0):
    if mtu < 14:
        raise ValueError('MTU below header plus payload')
    group, size, samples = [], 13, 0
    rate = None
    def emit():
        return struct.pack('!BBHII', 0x80, 96, seq, ts, 0x12345678) + bytes([len(group)]) + b''.join(group)
    for data, n, hz in items:
        if rate is not None and rate != hz:
            raise ValueError('sample rate changed without renegotiation')
        rate = hz
        if len(data)+13 > mtu:
            raise ValueError('fragmentation required; not implemented')
        if size+len(data) > mtu or len(group) == 15:
            yield emit()
            seq, ts = (seq+1)&0xffff, (ts+samples)&0xffffffff
            group, size, samples = [], 13, 0
        group.append(data)
        size += len(data)
        samples += n
    if group:
        yield emit()


def unpack(packets, mtu):
    output = bytearray()
    seq, ts = 65534, 0xfffffff0
    for p in packets:
        assert 13 < len(p) <= mtu
        assert struct.unpack('!BBHII', p[:12]) == (0x80, 96, seq, ts, 0x12345678)
        decoded = list(frames(p[13:]))
        assert 1 <= p[12] <= 15 and len(decoded) == p[12]
        output.extend(p[13:])
        seq = (seq+1)&0xffff
        ts = (ts+sum(n for _, n, _ in decoded))&0xffffffff
    return bytes(output)


def main():
    cases = 0
    for rate in (44100, 48000):
        for bitrate in (192000, 328000):
            raw = ff('-f','lavfi','-i',f'sine=frequency=997:sample_rate={rate}:duration=1',
                     '-ac','2','-c:a','sbc','-b:a',str(bitrate),'-f','sbc','pipe:1')
            items = list(frames(raw))
            assert items and all(hz == rate for _, _, hz in items)
            pcm = ff('-f','sbc','-i','pipe:0','-f','s16le','pipe:1',data=raw)
            assert len(pcm) == sum(n for _,n,_ in items)*4
            for mtu in (335, 512, 672, 1008):
                packets = list(packetize(items, mtu))
                restored = unpack(packets, mtu)
                assert restored == raw
                assert ff('-f','sbc','-i','pipe:0','-f','s16le','pipe:1',data=restored) == pcm
                cases += 1
                print(f'{rate}Hz {bitrate}bps MTU={mtu}: {len(items)} frames, {len(packets)} packets, max={max(map(len,packets))}, PCM SHA256={hashlib.sha256(pcm).hexdigest()[:16]} PASS')
            for bad in (raw[:-1], b'\x00'+raw[1:]):
                try: list(frames(bad))
                except ValueError: pass
                else: raise AssertionError('malformed stream accepted')
            try: list(packetize(items, len(items[0][0])+12))
            except ValueError: pass
            else: raise AssertionError('oversized frame accepted')
    print(f'{cases} media roundtrips PASS; malformed/truncated/oversized cases PASS')


if __name__ == '__main__':
    main()
