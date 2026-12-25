"""Test the local music worker with synthesized tracks, without an SDL device or game disc."""

import ctypes as c
import math
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import time
import wave


TRACKS = (
    "airship", "desert", "factory", "carnival", "swamp", "cave", "clock_tower", "river", "abyss_1",
    "airship_alt", "desert_alt", "training", "carnival_alt", "swamp_alt", "cave_alt", "clock_tower_alt",
    "river_alt", "abyss_2", "abyss_3", "title_screen", "main_menu", "character_select",
    "results", "ranking", "credits", "aomori", "shanghai", "nairobi", "kinderdijk", "london", "barentsburg",
    "new_york", "osaka", "osaka_storm", "burning_city", "training_grid", "burning_city_alt",
)
SCREENS = {"title_screen", "main_menu", "character_select", "results", "ranking", "credits"}


def build_worker(folder):
    port = Path(__file__).resolve().parents[2] / "port"
    log = folder / "host_log.c"
    # the CvS2 stages' tracks come from stage_audio*.c; no disc image here, so no dc_image.c either
    log.write_text("""#include "naomi_host.h"
#include "dc_vfs.h"
long vfs_size(int game, const char* name) { (void)game; (void)name; return -1; }
const char* vfs_path(int game, const char* name, char* buf, size_t size) {
    (void)game; (void)name; (void)buf; (void)size; return NULL;
}
void host_log(const char* format, ...) { (void)format; }
const char* host_save_path(const char* name) { return name; }
DC_OTHER* dc_other_open(const char* path) { (void)path; return 0; }
long dc_other_size(DC_OTHER* o, const char* name) { (void)o; (void)name; return -1; }
long dc_other_read(DC_OTHER* o, const char* name, void* buf, long max) { (void)o; (void)name; (void)buf; (void)max; return -1; }
void dc_other_close(DC_OTHER* o) { (void)o; }
""")
    library = folder / "worker.so"
    subprocess.run(
        shlex.split(os.environ.get("CC", "cc")) + [
            "-shared", "-fPIC", "-O2", "-std=gnu17", "-Wall", "-Wextra", "-Werror", "-pthread",
            "-DSTAGE_AUDIO_NO_NLSND", f"-I{port / 'include'}", str(port / "snd" / "stage_music.c"),
            str(port / "sdl" / "stage_audio.c"), str(port / "sdl" / "stage_audio_vfs.c"), str(log), "-lm",
            "-o", str(library),
        ],
        check=True,
    )
    worker = c.CDLL(str(library))
    worker.stage_music_init.argtypes = [c.c_char_p]
    worker.stage_music_expected.restype = c.c_int
    worker.stage_music_start.argtypes = [c.c_int]
    worker.stage_music_read.argtypes = [c.POINTER(c.c_int16), c.c_int, c.POINTER(c.c_int)]
    for function in ("init", "start", "stop", "finish"):
        getattr(worker, f"stage_music_{function}").restype = None
    return worker


def pcm_wav(path, rate, channels, samples):
    with wave.open(str(path), "wb") as output:
        output.setparams((channels, 2, rate, 0, "NONE", "not compressed"))
        output.writeframes(struct.pack(f"<{len(samples)}h", *samples))


def encoded(source, path, *extra):
    subprocess.run(
        ["ffmpeg", "-nostdin", "-v", "error", "-i", str(source), *extra, str(path)],
        check=True,
        timeout=10,
    )


def read_frames(worker, expected, seconds=3):
    samples = (c.c_int16 * (expected * 2))()
    received = 0
    deadline = time.monotonic() + seconds
    while received < expected and time.monotonic() < deadline:
        offset = received * 2 * c.sizeof(c.c_int16)
        ptr = c.cast(c.byref(samples, offset), c.POINTER(c.c_int16))
        local = c.c_int()
        count = worker.stage_music_read(ptr, min(737, expected - received), c.byref(local))
        assert local.value == count
        if count == 0:
            time.sleep(0.002)
        received += count
    if received != expected:
        raise AssertionError(f"Received {received} of {expected} replacement frames")
    return list(samples)


def assert_absent(worker, target):
    worker.stage_music_start(target)
    output = (c.c_int16 * 64)()
    end = time.monotonic() + 0.05
    while time.monotonic() < end:
        assert worker.stage_music_read(output, 32, c.byref(c.c_int())) == 0, f"Unexpected replacement for target {target}"
        time.sleep(0.002)
    assert not worker.stage_music_expected(), f"Native music muted for target {target}"


def assert_title_finished(worker):
    output = (c.c_int16 * 64)()
    for _ in range(10):
        assert worker.stage_music_read(output, 32, c.byref(c.c_int())) == 0, "Title music restarted"
        assert worker.stage_music_expected(), "Disc music returned after the title ended"
        time.sleep(0.002)


def title_boundaries(worker, folder):
    root = folder / "title"
    root.mkdir()
    for length in (1, 3, 511, 512, 513, 1024, 1025):
        pcm_wav(root / "title_screen.wav", 44100, 1, [1234] * length)
        worker.stage_music_init(os.fsencode(root))
        try:
            for _ in range(2):
                worker.stage_music_start(19)
                assert read_frames(worker, length) == [1234, 1234] * length
                padding = -length % 512
                assert read_frames(worker, padding) == [0, 0] * padding
                assert_title_finished(worker)
        finally:
            worker.stage_music_finish()

    # An untagged MP3 can end exactly on the source buffer boundary. The
    # decoder learns its length only when the next read returns no frames.
    (root / "title_screen.wav").unlink()
    source = folder / "untagged.wav"
    pcm_wav(source, 44100, 1, tone(619, 44100, 8000, 1))
    title = root / "title_screen.mp3"
    encoded(source, title, "-write_xing", "0")
    decoded = subprocess.check_output(["ffmpeg", "-v", "error", "-i", str(title), "-f", "s16le", "-"])
    length = len(decoded) // 2
    worker.stage_music_init(os.fsencode(root))
    try:
        worker.stage_music_start(19)
        check_tone(read_frames(worker, length)[4000:8100], 619, 1)
        assert not any(read_frames(worker, -length % 512))
        assert_title_finished(worker)
    finally:
        worker.stage_music_finish()


def tone(hz, rate, count, channels):
    left = [round(math.sin(2 * math.pi * hz * i / rate) * 5000) for i in range(count)]
    if channels == 1:
        return left
    return [sample for value in left for sample in (value, -value // 2)]


def check_tone(samples, hz, channels):
    left, right = samples[::2], samples[1::2]
    crossings = sum(a <= 0 < b for a, b in zip(left, left[1:]))
    assert abs(crossings - hz * len(left) / 44100) <= 1.2, (hz, crossings)
    assert max(left) > 3300, hz
    if channels == 1:
        assert left == right, hz
    else:
        assert sum(a * b for a, b in zip(left, right)) < 0, hz


def target_matrix(worker, folder):
    for ext, rate, channels in (("wav", 44100, 1), ("flac", 48000, 2), ("mp3", 48000, 2)):
        library = folder / ext
        stages = library / "stages"
        stages.mkdir(parents=True)
        for target, name in enumerate(TRACKS):
            directory = library if name in SCREENS else stages
            destination = directory / f"{name}.{ext}"
            source = destination if ext == "wav" else folder / "input.wav"
            pcm_wav(source, rate, channels, tone(240 + target * 71, rate, rate // 5, channels))
            if ext != "wav":
                encoded(source, destination)
        worker.stage_music_init(os.fsencode(library))
        try:
            for target in range(len(TRACKS)):
                worker.stage_music_start(target)
                pcm = read_frames(worker, 4359)
                check_tone(pcm[1024:], 240 + target * 71, channels)
                if ext == "wav":
                    assert pcm[::2] == tone(240 + target * 71, rate, 4359, 1), target
                if target == 19:
                    tail = read_frames(worker, 8820 - 4359)
                    check_tone(tail[:4096], 240 + target * 71, channels)
                    assert not any(read_frames(worker, -8820 % 512))
                    assert_title_finished(worker)
        finally:
            worker.stage_music_finish()


def playback_and_recovery(worker, folder):
    root = folder / "recovery"
    stages = root / "stages"
    stages.mkdir(parents=True)
    pcm_wav(stages / "airship.wav", 44100, 1, [1111, 2222, 3333])
    pcm_wav(stages / "AIRSHIP.WAV", 44100, 1, [9999])
    pcm_wav(stages / "AIRSHIP_ALT.WaV", 48000, 2, [4100, -5100])
    (stages / "airship_alt.flac").write_bytes(b"corrupt")
    pcm_wav(stages / "desert.wav", 44100, 1, [5555])
    pcm_wav(stages / "desert_alt.wav", 44100, 1, [9999] * 100)
    os.truncate(stages / "desert_alt.wav", 50)
    os.mkfifo(stages / "factory.wav")
    pcm_wav(stages / "carnival.wav", 44100, 3, [4444, 4444, 4444] * 256)
    pcm_wav(stages / "RIVER.WAV", 44100, 1, [8888])
    pcm_wav(stages / "River.wav", 44100, 1, [9999])
    pcm_wav(stages / "main_menu.wav", 44100, 1, [9999])
    (root / "character_select.wav").mkdir()
    pcm_wav(root / "Character_Select.WAV", 44100, 1, [7777])
    long_wav = stages / "training.wav"
    pcm_wav(long_wav, 44100, 1, [6666] * 30000)
    source = folder / "input.wav"
    pcm_wav(source, 44100, 1, tone(619, 44100, 8820, 1))
    encoded(source, stages / "training.mp3")
    encoded(source, stages / "swamp.mp3")
    encoded(source, root / "title_screen.mp3")
    encoded(source, stages / "clock_tower.mp3", "-write_xing", "0")
    encoded(source, stages / "abyss_1.flac")

    worker.stage_music_init(os.fsencode(root))
    try:
        worker.stage_music_start(0)
        samples = read_frames(worker, 22051)
        assert all(value == (1111, 2222, 3333)[(i // 2) % 3] for i, value in enumerate(samples))
        # A full worker queue (as during pause) must resume at the exact next sample.
        time.sleep(0.21)
        assert read_frames(worker, 3) == [2222, 2222, 3333, 3333, 1111, 1111]
        worker.stage_music_start(9)
        assert worker.stage_music_expected()
        assert read_frames(worker, 512) == [4100, -5100] * 512
        worker.stage_music_start(10)
        assert worker.stage_music_expected()
        assert read_frames(worker, 512) == [5555, 5555] * 512
        worker.stage_music_start(7)
        assert read_frames(worker, 512) == [8888, 8888] * 512
        assert_absent(worker, 2)
        assert_absent(worker, 3)
        assert_absent(worker, 20)
        assert_absent(worker, -5)
        assert_absent(worker, 29)
        worker.stage_music_start(6)
        samples = read_frames(worker, 20000)
        # An MP3 without gapless metadata can include the encoder's lead-in.
        check_tone(samples[4000:8100], 619, 1)
        check_tone(samples[-6100:-2000], 619, 1)
        worker.stage_music_start(8)
        samples = read_frames(worker, 17640)
        assert samples[:17640] == samples[17640:], "FLAC loop changed between repeats"
        worker.stage_music_start(11)
        assert read_frames(worker, 512) == [6666, 6666] * 512
        os.truncate(long_wav, 0)
        recovered = read_frames(worker, 16384)
        check_tone(recovered[-4096:], 619, 1)
        worker.stage_music_start(4)
        samples = read_frames(worker, 17640)
        assert samples[:17640] == samples[17640:], "MP3 gapless loop changed between repeats"
        for _ in range(300):
            worker.stage_music_start(19)
            worker.stage_music_start(21)
            worker.stage_music_stop()
        output = (c.c_int16 * 64)()
        assert worker.stage_music_read(output, 32, c.byref(c.c_int())) == 0
        worker.stage_music_start(21)
        assert read_frames(worker, 997) == [7777, 7777] * 997
    finally:
        worker.stage_music_finish()

    worker.stage_music_init(os.fsencode(root / "missing"))
    try:
        assert_absent(worker, 0)
    finally:
        worker.stage_music_finish()


def wav_formats(worker, folder):
    root = folder / "wave"
    root.mkdir()
    source = folder / "24bit-test.wav"
    pcm_wav(source, 44100, 1, tone(480, 44100, 8820, 1))
    for codec, rate in (("u8", 22050), ("s24le", 96000), ("f32le", 44100), ("f64le", 48000)):
        dest = root / "main_menu.wav"
        encoded(source, dest, "-c:a", "pcm_" + codec, "-ar", str(rate))
        worker.stage_music_init(os.fsencode(root))
        try:
            worker.stage_music_start(20)
            check_tone(read_frames(worker, 14000)[500:4500], 480, 1)
            assert worker.stage_music_expected()
            worker.stage_music_stop()
            assert not worker.stage_music_expected()
        finally:
            worker.stage_music_finish()
            dest.unlink()


def main():
    with tempfile.TemporaryDirectory(prefix="mvc2-music-decoder-") as temp:
        folder = Path(temp)
        worker = build_worker(folder)
        title_boundaries(worker, folder)
        target_matrix(worker, folder)
        playback_and_recovery(worker, folder)
        wav_formats(worker, folder)
    print(f"PASS: {len(TRACKS)} music targets in WAV, FLAC and MP3, loops, resampling, file priority and failover")


if __name__ == "__main__":
    main()
