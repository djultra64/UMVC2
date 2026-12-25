/*
 * wasapi_win32.c  The sound's output in WASAPI's exclusive mode: the game alone on the output, past Windows' mixer,
 * woken by the output each period (its smallest) to fill it from the game's queue. Everything WASAPI is done on the
 * output's own thread; it says when the output fails, and sdl_audio.c goes back to the shared mode.
 */
#define COBJMACROS
#define CINTERFACE
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <propsys.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "wasapi_win32.h"

DEFINE_PROPERTYKEY(WX_FRIENDLY_NAME, 0xa45c254e, 0xdf1c, 0x4efd, 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0, 14);
DEFINE_GUID(WX_PCM, 0x00000001, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);
DEFINE_GUID(WX_FLOAT, 0x00000003, 0x0000, 0x0010, 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71);

#define MAX_FRAMES 4096     /* a period's, at most */

/* the formats tried, each at 44.1 kHz then 48 kHz: what the device takes, and what the game's queue gives for it */
static const struct {
    int bits, valid, is_float;
    SDL_AudioFormat from;
} kinds[] = {
    { 16, 16, 0, SDL_AUDIO_S16 }, { 32, 24, 0, SDL_AUDIO_S32 }, { 32, 32, 0, SDL_AUDIO_S32 },
    { 24, 24, 0, SDL_AUDIO_S32 }, { 32, 32, 1, SDL_AUDIO_F32 },
};

static HANDLE thread, ready, go, stop;
static HRESULT open_hr;             /* the open's, for the main thread */
static char open_why[160];
static WX_INFO opened;
static WAVEFORMATEXTENSIBLE wfx;
static int kind;
static UINT32 period;               /* frames, the buffer's */
static SDL_AudioStream* src;
static void (*tap)(const float* s, int frames);
static volatile LONG failed;
static char fail_why[160];
static CRITICAL_SECTION clock_lock;
static double written, played, played_at;   /* frames, and when the clock said so (seconds, the performance counter's) */

static void hr_text(HRESULT hr, const char* what, char* why, int size) {
    static const struct {
        HRESULT hr;
        const char* text;
    } known[] = {
        { AUDCLNT_E_DEVICE_IN_USE, "AUDCLNT_E_DEVICE_IN_USE, another program has the output" },
        { AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED, "AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED, Windows' sound settings don't allow "
                                               "exclusive mode on the output" },
        { AUDCLNT_E_UNSUPPORTED_FORMAT, "AUDCLNT_E_UNSUPPORTED_FORMAT, no format the output takes" },
        { AUDCLNT_E_DEVICE_INVALIDATED, "AUDCLNT_E_DEVICE_INVALIDATED, the output went away" },
        { AUDCLNT_E_RESOURCES_INVALIDATED, "AUDCLNT_E_RESOURCES_INVALIDATED, the output was taken" },
        { AUDCLNT_E_ENDPOINT_CREATE_FAILED, "AUDCLNT_E_ENDPOINT_CREATE_FAILED, the output didn't open" },
        { AUDCLNT_E_CPUUSAGE_EXCEEDED, "AUDCLNT_E_CPUUSAGE_EXCEEDED" },
        { AUDCLNT_E_INVALID_DEVICE_PERIOD, "AUDCLNT_E_INVALID_DEVICE_PERIOD" },
        { AUDCLNT_E_BUFFER_SIZE_ERROR, "AUDCLNT_E_BUFFER_SIZE_ERROR" },
        { AUDCLNT_E_SERVICE_NOT_RUNNING, "AUDCLNT_E_SERVICE_NOT_RUNNING, Windows' audio service isn't running" },
        { E_ACCESSDENIED, "E_ACCESSDENIED" },
        { E_OUTOFMEMORY, "E_OUTOFMEMORY" },
    };
    size_t i;
    for (i = 0; i < sizeof known / sizeof known[0]; i++) {
        if (known[i].hr == hr) {
            snprintf(why, (size_t)size, "%s%s%s", what, what[0] != 0 ? ": " : "", known[i].text);
            return;
        }
    }
    snprintf(why, (size_t)size, "%s%sHRESULT 0x%08lX", what, what[0] != 0 ? ": " : "", (unsigned long)hr);
}

static double seconds(void) {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)f.QuadPart;
}

/* the render output by its name, else the default's; its name in NAME */
static IMMDevice* find(const char* want, char* name, size_t size) {
    IMMDeviceEnumerator* en = NULL;
    IMMDeviceCollection* all = NULL;
    IMMDevice* found = NULL;
    UINT n = 0, i;
    if (FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void**)&en))) {
        return NULL;
    }
    if (want == NULL) {
        IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &found);
    } else if (SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(en, eRender, DEVICE_STATE_ACTIVE, &all))) {
        IMMDeviceCollection_GetCount(all, &n);
        for (i = 0; i < n && found == NULL; i++) {
            IMMDevice* d = NULL;
            IPropertyStore* ps = NULL;
            PROPVARIANT v;
            char one[256] = "";
            if (FAILED(IMMDeviceCollection_Item(all, i, &d))) {
                continue;
            }
            if (SUCCEEDED(IMMDevice_OpenPropertyStore(d, STGM_READ, &ps))) {
                PropVariantInit(&v);
                if (SUCCEEDED(IPropertyStore_GetValue(ps, &WX_FRIENDLY_NAME, &v)) && v.vt == VT_LPWSTR) {
                    WideCharToMultiByte(CP_UTF8, 0, v.pwszVal, -1, one, sizeof one, NULL, NULL);
                }
                PropVariantClear(&v);
                IPropertyStore_Release(ps);
            }
            if (strcmp(one, want) == 0) {
                found = d;
            } else {
                IMMDevice_Release(d);
            }
        }
        IMMDeviceCollection_Release(all);
    }
    IMMDeviceEnumerator_Release(en);
    name[0] = 0;
    if (found != NULL) {
        IPropertyStore* ps = NULL;
        PROPVARIANT v;
        if (SUCCEEDED(IMMDevice_OpenPropertyStore(found, STGM_READ, &ps))) {
            PropVariantInit(&v);
            if (SUCCEEDED(IPropertyStore_GetValue(ps, &WX_FRIENDLY_NAME, &v)) && v.vt == VT_LPWSTR) {
                WideCharToMultiByte(CP_UTF8, 0, v.pwszVal, -1, name, (int)size, NULL, NULL);
            }
            PropVariantClear(&v);
            IPropertyStore_Release(ps);
        }
    }
    return found;
}

static void set_format(int k, int rate, int channels, DWORD mask) {
    memset(&wfx, 0, sizeof wfx);
    wfx.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfx.Format.nChannels = (WORD)channels;
    wfx.Format.nSamplesPerSec = (DWORD)rate;
    wfx.Format.wBitsPerSample = (WORD)kinds[k].bits;
    wfx.Format.nBlockAlign = (WORD)(channels * kinds[k].bits / 8);
    wfx.Format.nAvgBytesPerSec = (DWORD)rate * wfx.Format.nBlockAlign;
    wfx.Format.cbSize = sizeof wfx - sizeof wfx.Format;
    wfx.Samples.wValidBitsPerSample = (WORD)kinds[k].valid;
    wfx.dwChannelMask = mask;
    wfx.SubFormat = kinds[k].is_float ? WX_FLOAT : WX_PCM;
}

/* a format the output takes in exclusive mode: stereo, else its own channels (the game's two in the first) */
static HRESULT negotiate(IAudioClient* c) {
    static const int rates[] = { 44100, 48000 };
    WAVEFORMATEX* mix = NULL;
    int channels[2] = { 2, 2 }, r, k, ch;
    DWORD masks[2] = { SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT, 0 };
    HRESULT hr, other = S_OK;
    if (SUCCEEDED(IAudioClient_GetMixFormat(c, &mix)) && mix != NULL) {
        channels[1] = mix->nChannels;
        masks[1] = mix->wFormatTag == WAVE_FORMAT_EXTENSIBLE ? ((WAVEFORMATEXTENSIBLE*)mix)->dwChannelMask : 0;
        CoTaskMemFree(mix);
    }
    for (ch = 0; ch < 2; ch++) {
        if (ch == 1 && channels[1] <= 2) {
            break;
        }
        for (r = 0; r < 2; r++) {
            for (k = 0; k < (int)(sizeof kinds / sizeof kinds[0]); k++) {
                set_format(k, rates[r], channels[ch], masks[ch]);
                hr = IAudioClient_IsFormatSupported(c, AUDCLNT_SHAREMODE_EXCLUSIVE, (WAVEFORMATEX*)&wfx, NULL);
                if (hr == S_OK) {
                    kind = k;
                    return S_OK;
                }
                if (hr != AUDCLNT_E_UNSUPPORTED_FORMAT && hr != S_FALSE) {
                    other = hr;
                }
            }
        }
    }
    return other != S_OK ? other : AUDCLNT_E_UNSUPPORTED_FORMAT;
}

/* exclusive and woken each period: the device's smallest, else its default; a period the device can't align to is
   taken at the size it says */
static HRESULT initialize(IMMDevice* d, IAudioClient** c) {
    REFERENCE_TIME def = 0, least = 0, tries[2];
    HRESULT hr = E_FAIL;
    int t;
    IAudioClient_GetDevicePeriod(*c, &def, &least);
    tries[0] = least > 0 ? least : def;
    tries[1] = def;
    for (t = 0; t < 2; t++) {
        UINT32 frames = (UINT32)ceil((double)tries[t] * wfx.Format.nSamplesPerSec / 1e7);   /* never under it */
        REFERENCE_TIME hns = (REFERENCE_TIME)ceil(1e7 * frames / wfx.Format.nSamplesPerSec);
        if (t == 1 && tries[1] == tries[0]) {
            break;
        }
        hr = IAudioClient_Initialize(*c, AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, hns, hns,
                                     (WAVEFORMATEX*)&wfx, NULL);
        if (hr == AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED) {
            IAudioClient_GetBufferSize(*c, &frames);
            hns = (REFERENCE_TIME)ceil(1e7 * frames / wfx.Format.nSamplesPerSec);
            IAudioClient_Release(*c);
            *c = NULL;
            if (FAILED(hr = IMMDevice_Activate(d, &IID_IAudioClient, CLSCTX_ALL, NULL, (void**)c))) {
                return hr;
            }
            hr = IAudioClient_Initialize(*c, AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, hns, hns,
                                         (WAVEFORMATEX*)&wfx, NULL);
        }
        if (SUCCEEDED(hr) || hr == AUDCLNT_E_DEVICE_IN_USE || hr == AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED) {
            return hr;
        }
        /* a client whose Initialize failed is taken again for the next try */
        IAudioClient_Release(*c);
        *c = NULL;
        if (FAILED(IMMDevice_Activate(d, &IID_IAudioClient, CLSCTX_ALL, NULL, (void**)c))) {
            return hr;
        }
    }
    return hr;
}

/* a period's samples from the game's queue into the device's buffer: silence for what the queue hasn't got */
static void fill(BYTE* data, UINT32 frames) {
    static BYTE from[MAX_FRAMES * 2 * 4];
    static float as_float[MAX_FRAMES * 2];
    int size = SDL_AUDIO_BYTESIZE(kinds[kind].from), channels = wfx.Format.nChannels;
    int want = (int)frames * 2 * size, got = src != NULL ? SDL_GetAudioStreamData(src, from, want) : 0;
    UINT32 i;
    int c;
    if (got < 0) {
        got = 0;
    }
    memset(from + got, 0, (size_t)(want - got));
    if (channels == 2 && kinds[kind].bits != 24) {
        memcpy(data, from, (size_t)want);   /* 24 bits in 32: the device leaves the lowest 8 */
    } else {
        int out = kinds[kind].bits / 8;
        memset(data, 0, (size_t)frames * wfx.Format.nBlockAlign);
        for (i = 0; i < frames; i++) {
            for (c = 0; c < 2; c++) {
                const BYTE* s = from + (i * 2 + c) * size;
                BYTE* d = data + i * wfx.Format.nBlockAlign + c * out;
                if (kinds[kind].bits == 24) {
                    memcpy(d, s + 1, 3);    /* the top three of the 32 */
                } else {
                    memcpy(d, s, (size_t)out);
                }
            }
        }
    }
    if (tap != NULL) {
        for (i = 0; i < frames * 2; i++) {
            const BYTE* s = from + i * size;
            as_float[i] = kinds[kind].is_float ? *(const float*)s
                          : size == 2          ? *(const int16_t*)s / 32768.0f
                                               : (float)(*(const int32_t*)s / 2147483648.0);
        }
        tap(as_float, (int)frames);
    }
}

static void fail(HRESULT hr, const char* what) {
    hr_text(hr, what, fail_why, sizeof fail_why);
    InterlockedExchange(&failed, 1);
}

typedef HANDLE(WINAPI* AV_SET)(LPCWSTR task, LPDWORD index);
typedef BOOL(WINAPI* AV_REVERT)(HANDLE h);

static DWORD WINAPI run(void* name) {
    IMMDevice* d = NULL;
    IAudioClient* c = NULL;
    IAudioRenderClient* rc = NULL;
    IAudioClock* clk = NULL;
    HANDLE ev = NULL, mm = NULL, waits[2];
    HMODULE avrt = NULL;
    UINT64 freq = 0;
    BYTE* data;
    HRESULT hr;
    int com = SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED));
    open_hr = E_FAIL;
    if ((d = find((const char*)name, opened.name, sizeof opened.name)) == NULL) {
        snprintf(open_why, sizeof open_why, "no output %s%s", name != NULL ? "named " : "by default",
                 name != NULL ? (const char*)name : "");
        goto done;
    }
    if (FAILED(hr = IMMDevice_Activate(d, &IID_IAudioClient, CLSCTX_ALL, NULL, (void**)&c)) ||
        FAILED(hr = negotiate(c)) || FAILED(hr = initialize(d, &c)) ||
        (ev = CreateEvent(NULL, FALSE, FALSE, NULL)) == NULL || FAILED(hr = IAudioClient_SetEventHandle(c, ev)) ||
        FAILED(hr = IAudioClient_GetBufferSize(c, &period)) ||
        FAILED(hr = IAudioClient_GetService(c, &IID_IAudioRenderClient, (void**)&rc)) ||
        FAILED(hr = IAudioClient_GetService(c, &IID_IAudioClock, (void**)&clk)) ||
        FAILED(hr = IAudioClock_GetFrequency(clk, &freq))) {
        hr_text(hr, "", open_why, sizeof open_why);
        goto done;
    }
    if (period > MAX_FRAMES) {
        snprintf(open_why, sizeof open_why, "a period of %u frames, too long", (unsigned)period);
        goto done;
    }
    opened.rate = (int)wfx.Format.nSamplesPerSec;
    opened.bits = kinds[kind].valid;
    opened.is_float = kinds[kind].is_float;
    opened.period_ms = period * 1000.0 / opened.rate;
    open_hr = S_OK;
    SetEvent(ready);
    waits[0] = stop;
    waits[1] = go;
    if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) != WAIT_OBJECT_0 + 1) {
        goto stopped;
    }
    /* the period's work at the system's audio priority */
    if ((avrt = LoadLibraryA("avrt.dll")) != NULL) {
        AV_SET set = (AV_SET)(void*)GetProcAddress(avrt, "AvSetMmThreadCharacteristicsW");
        DWORD index = 0;
        mm = set != NULL ? set(L"Pro Audio", &index) : NULL;
    }
    if (mm == NULL) {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    }
    if (FAILED(hr = IAudioRenderClient_GetBuffer(rc, period, &data))) {
        fail(hr, "");
        goto stopped;
    }
    memset(data, 0, (size_t)period * wfx.Format.nBlockAlign);
    IAudioRenderClient_ReleaseBuffer(rc, period, AUDCLNT_BUFFERFLAGS_SILENT);
    written = period;
    if (FAILED(hr = IAudioClient_Start(c))) {
        fail(hr, "");
        goto stopped;
    }
    waits[1] = ev;
    for (;;) {
        DWORD w = WaitForMultipleObjects(2, waits, FALSE, 500);
        UINT64 pos, at;
        if (w == WAIT_OBJECT_0) {
            break;
        }
        if (w != WAIT_OBJECT_0 + 1) {
            snprintf(fail_why, sizeof fail_why, "the output stopped asking for sound");
            InterlockedExchange(&failed, 1);
            break;
        }
        if (FAILED(hr = IAudioRenderClient_GetBuffer(rc, period, &data))) {
            fail(hr, "");
            break;
        }
        fill(data, period);
        if (FAILED(hr = IAudioRenderClient_ReleaseBuffer(rc, period, 0))) {
            fail(hr, "");
            break;
        }
        EnterCriticalSection(&clock_lock);
        written += period;
        if (SUCCEEDED(IAudioClock_GetPosition(clk, &pos, &at)) && freq != 0) {
            played = (double)pos * opened.rate / (double)freq;
            played_at = at / 1e7;   /* 100 ns units of the performance counter's time */
        }
        LeaveCriticalSection(&clock_lock);
    }
    IAudioClient_Stop(c);
stopped:
    if (mm != NULL) {
        AV_REVERT revert = (AV_REVERT)(void*)GetProcAddress(avrt, "AvRevertMmThreadCharacteristics");
        if (revert != NULL) {
            revert(mm);
        }
    }
    if (avrt != NULL) {
        FreeLibrary(avrt);
    }
done:
    if (clk != NULL) {
        IAudioClock_Release(clk);
    }
    if (rc != NULL) {
        IAudioRenderClient_Release(rc);
    }
    if (c != NULL) {
        IAudioClient_Release(c);
    }
    if (d != NULL) {
        IMMDevice_Release(d);
    }
    if (ev != NULL) {
        CloseHandle(ev);
    }
    if (com) {
        CoUninitialize();
    }
    SetEvent(ready);
    return 0;
}

int wx_open(const char* name, SDL_AudioSpec* spec, WX_INFO* info, char* why, int why_size) {
    static int once;
    static char want[256];
    if (!once) {
        once = 1;
        InitializeCriticalSection(&clock_lock);
    }
    wx_close();
    failed = 0;
    written = played = played_at = 0;
    snprintf(want, sizeof want, "%s", name != NULL ? name : "");
    ready = CreateEvent(NULL, TRUE, FALSE, NULL);
    go = CreateEvent(NULL, TRUE, FALSE, NULL);
    stop = CreateEvent(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, run, name != NULL ? want : NULL, 0, NULL);
    if (thread == NULL) {
        snprintf(why, (size_t)why_size, "no thread for it");
        wx_close();
        return 0;
    }
    WaitForSingleObject(ready, INFINITE);
    if (open_hr != S_OK) {
        snprintf(why, (size_t)why_size, "%s", open_why);
        wx_close();
        return 0;
    }
    spec->format = kinds[kind].from;
    spec->channels = 2;
    spec->freq = opened.rate;
    *info = opened;
    return 1;
}

void wx_start(SDL_AudioStream* from, void (*on_play)(const float* s, int frames)) {
    src = from;
    tap = on_play;
    if (go != NULL) {
        SetEvent(go);
    }
}

void wx_close(void) {
    HANDLE* h[] = { &ready, &go, &stop };
    size_t i;
    if (thread != NULL) {
        SetEvent(stop);
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        thread = NULL;
    }
    for (i = 0; i < sizeof h / sizeof h[0]; i++) {
        if (*h[i] != NULL) {
            CloseHandle(*h[i]);
            *h[i] = NULL;
        }
    }
    src = NULL;
    tap = NULL;
}

int wx_failed(char* why, int why_size) {
    if (thread == NULL || !failed) {
        return 0;
    }
    snprintf(why, (size_t)why_size, "%s", fail_why);
    return 1;
}

double wx_ahead(void) {
    double ahead;
    if (thread == NULL || played_at == 0) {
        return -1;
    }
    EnterCriticalSection(&clock_lock);
    ahead = (written - played - (seconds() - played_at) * opened.rate) / opened.rate;
    LeaveCriticalSection(&clock_lock);
    return ahead;
}
