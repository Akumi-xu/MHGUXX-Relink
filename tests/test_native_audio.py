"""Exercise actual Opus packets and audren DSP voice mixing and stereo output, without game assets."""
import ctypes as c
from ctypes.util import find_library
import math
import os
from pathlib import Path
import struct
import subprocess
import shutil
import tempfile
import unittest
import wave
from test_audio_pack import make_arc, make_mca_template, ROOT, arc_archive, mhgu_adpcm, audio_pack
import mhgu_opus


class NativeAudio(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.signal = [int(8400 * math.sin(0.01*i + 0.00002*i*i)) for i in range(4801)]

    def wav(self, channels):
        f = self.dir / 'probe.wav'
        with wave.open(str(f), 'wb') as w:
            w.setparams((channels, 2, 48000, 0, 'NONE', ''))
            w.writeframes(b''.join(struct.pack('<h', n) * channels for n in self.signal))
        return f

    def test_voice(self):
        src = self.dir / 'source.arc'
        src.write_bytes(make_arc([('voice', make_mca_template(), True), ('keep', b'unmodified', False)]))
        self.wav(1)
        spec = dict(id='probe:voice', target_arc='nativeNX/probe.arc', mod_folder='probe',
                    slots=[dict(id='probe', target='voice', file='probe.wav', gain_factor=1)])
        report = audio_pack.build_pack(spec, self.dir, None, self.dir, src, None, encode_wav=True)
        self.assertTrue(report['ok'], report)
        import zipfile
        with zipfile.ZipFile(next(self.dir.glob('*.zip'))) as z:
            entries = arc_archive.parse(z.read('probe/romfs/nativeNX/probe.arc'))['entries']
        self.assertEqual(entries[1]['body'], b'unmodified')
        mca = self.dir / 'test.mca'
        mca.write_bytes(entries[0]['body'])
        out = self.dir / 'decoded.raw'
        exe = self.dir / ('voice.exe' if os.name == 'nt' else 'voice')
        subprocess.run([os.environ.get('CC') or shutil.which('cc') or 'clang', '-std=gnu11', '-O2',
                        str(ROOT / 'tests/replay_voice.c'), '-lm', '-o', str(exe)], check=True)
        subprocess.run([exe, mca, out], check=True)
        pcm, _ = mhgu_adpcm.decode(mca.read_bytes())
        self.assertEqual(out.read_bytes(), struct.pack(f'<{len(pcm)}h', *pcm))
        snr = mhgu_adpcm.snr_db(self.signal, pcm)
        self.assertGreater(snr, 24)
        print(f'audren fmt=6: {len(pcm)} samples including DSP padding, SNR={snr:.1f} dB, stereo exact match, EOS + silence')
        mca.write_bytes(mca.read_bytes()[:-1])
        self.assertNotEqual(subprocess.run([exe, mca, self.dir / 'bad.raw']).returncode, 0)

    def test_opus(self):
        if not os.getenv('MHGU_LIBOPUS') and not (find_library('opus') or find_library('libopus-0')):
            self.skipTest('set MHGU_LIBOPUS to test encoding')
        with self.assertRaises(ValueError):
            mhgu_opus.encode(self.wav(1))
        path = self.wav(2)
        with self.assertRaises(ValueError):
            mhgu_opus.encode(path, (120, 6000))
        data = mhgu_opus.encode(path, (120, 4600))
        self.assertEqual(struct.unpack_from('<8I', data), (4801, 2, 120, 4600, 248, 0, 0, 48))
        self.assertEqual(struct.unpack_from('<IIBBH4IHHII', data, 48),
                         (0x80000001,24,0,2,240,48000,32,0,0,120,0,0x80000004,6*248))
        bank = bytearray(128)
        struct.pack_into('<4sII', bank, 0, b'STQR', 8, 2)
        struct.pack_into('<I', bank, 32, 56)
        patched = mhgu_opus.patch_stqr(bank, 1, data)
        self.assertEqual(patched[:96], bank[:96])
        self.assertEqual(struct.unpack_from('<6I', patched, 96), (len(data),4801,2,48000,120,4600))
        with self.assertRaises(ValueError):
            mhgu_opus.patch_stqr(bank[:-1], 0, data)
        struct.pack_into('<I', bank, 32, 36)
        with self.assertRaises(ValueError):
            mhgu_opus.patch_stqr(bank, 0, data)
        lib = mhgu_opus.library()
        lib.opus_decoder_create.restype = c.c_void_p
        err = c.c_int()
        dec = c.c_void_p(lib.opus_decoder_create(48000, 2, c.byref(err)))
        self.assertTrue(dec)
        self.addCleanup(lib.opus_decoder_destroy, dec)
        pcm, buf, final = [], (c.c_int16 * 1920)(), c.c_uint32()
        for pos in range(88, len(data), 248):
            size, expected = struct.unpack_from('>II', data, pos)
            self.assertEqual(size, 240)
            self.assertEqual(lib.opus_decode(dec, bytes(data[pos+8:pos+248]), size, buf, 960, 0), 960)
            self.assertEqual(lib.opus_decoder_ctl(dec, 4031, c.byref(final)), 0)
            self.assertEqual(final.value, expected)
            pcm.extend(buf[::2])
        snr = mhgu_adpcm.snr_db(self.signal, pcm[120:])
        self.assertGreater(snr, 12)
        print(f'Opus: 6 packets, final ranges match, pre-skip=120, SNR={snr:.1f} dB')


if __name__ == '__main__':
    unittest.main()
