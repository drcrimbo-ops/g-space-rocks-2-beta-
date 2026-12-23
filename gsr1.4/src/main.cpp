// GSR: Windows build of Space Rocks.
// Loads every PNG in s:\gsr\pictures and drops the Android enemies in as you fly.
//
// W/S thrust   A/D turn   Q/E slide   Tab boost   Space guns   R torpedo
// M map        F dock     X stop      G picture list   I inventory   L land
// Pad: left stick flies, right stick or LB/RB slides, RT guns, LT or X torpedo.
// A docks or lands, B recalls, Y map, Back opens the bag, Start opens the menu.
// Click the left stick for boost. On a planet the stick walks, RT breaks, A places, B launches.
// On a planet, WASD follows the diamond diagonals. Space or left click breaks a block.
// Right click or F places the block in your hand. L or Esc launches.
// Esc in flight recalls you to the station. Esc while docked opens the menu.
// Esc on a planet launches. Esc in a flat returns to the dock.
// Quit is on the menu, and it asks first.
// Docked: click stacks to pick them up. Drop trade goods on the sell bar.

#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#ifndef PROPID
typedef unsigned long PROPID;
#endif
#include <gl/gl.h>
#include <gl/glu.h>
#include <gdiplus.h>
#include <mmsystem.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <vector>

static const float PI = 3.14159265f;
static const float UNISCALE = 110000.0f;
static const float MAP_HALF = 22000.0f;
static const int MAX_STARS = 400;
static const int MAX_PLANETS = 4;
static const int MAX_ENEMIES = 48;
static const int MAX_SHOTS = 96;
static const int MAX_SPRITES = 256;
static const int TICK_MS = 16;

enum Kind {
    EK_DRONE = 0,
    EK_HK,
    EK_BOSS,
    EK_TRADER,
    EK_MINE,
    EK_ROCK,
    EK_BOOM
};

struct Sprite {
    char name[64];
    GLuint tex;
    int w, h;
};

struct StarSys {
    float x, y, size;
    int planets;
    float pa[MAX_PLANETS];
    float por[MAX_PLANETS];
    float ps[MAX_PLANETS];
    float spd[MAX_PLANETS];
    int look[MAX_PLANETS];
    int pk[MAX_PLANETS];
    int sunLook;
};

struct Stack {
    int id;
    int n;
};

struct Flat {
    int star;
    int tier;
    Stack show[16];
};

struct Enemy {
    bool on;
    Kind kind;
    float x, y, ang, speed, size, spin;
    int life, cool, boom, hitWait, sprite;
    int home;
    int wave;
    int color;
    int maxLife;
    int power;
};

struct Shot {
    bool on;
    bool hostile;
    float x, y, vx, vy;
    int life;
    int dmg;
};

struct Pickup {
    bool on;
    int good;
    int qty;
    float x, y;
    int life;
};

static Sprite sprites[MAX_SPRITES];
static int spriteCount = 0;
static char pictureFolder[MAX_PATH] = "";
static wchar_t exeDir[MAX_PATH] = L"";

static StarSys uni[MAX_STARS];
static Enemy enemies[MAX_ENEMIES];
static Shot shots[MAX_SHOTS];

static float shipX = 0, shipY = 0, shipAngle = 0, velX = 0, velY = 0;
static const int GD_AMMO = 100;
static const int GD_HEALTH = 101;
static const int IT_ORE = 1;
static const int IT_SCRAP = 2;
static const int IT_PARTS = 3;
static const int IT_CARGO = 4;
static const int IT_ALLOY = 5;
static const int IT_CRYSTAL = 6;
static const int IT_FUEL = 7;
static const int IT_FOOD = 8;
static const int IT_TEXTILE = 9;
static const int IT_MACHINE = 10;
static const int IT_LUXURY = 11;
static const int IT_ENGINE1 = 20;
static const int IT_ENGINE2 = 21;
static const int IT_ENGINE3 = 22;
static const int IT_CARGO1 = 23;
static const int IT_CARGO2 = 24;
static const int IT_SHIELD1 = 25;
static const int IT_SHIELD2 = 26;
static const int IT_MINER = 27;
static const int IT_DIRT = 12;
static const int IT_WOOD = 13;
static const int IT_STONE = 14;
static const int IT_SAND = 15;
static const int IT_ICE = 16;
static const int TRADE_N = 11;
static const int INV_N = 40;
static const int EQ_N = 4;
static const int SHOW_N = 16;
static const int FLAT_MAX = 24;
static const int MAX_PICKUPS = 36;
static const int DOCK_ROWS = 11;
static const int SURF_N = 128;
static const int SURF_LAYERS = 8;
static const int EDIT_MAX = 8192;
static const int PAD_H = 3;
static const int MODE_MENU = 0;
static const int MODE_SEED = 1;
static const int MODE_PLAY = 2;
static const int MODE_QUIT = 3;
static const int MODE_RACE = 4;
static const char* GOOD_NAME[] = {
    "Ore", "Scrap", "Parts", "Cargo", "Alloy", "Crystal", "Fuel", "Food", "Textile", "Machine", "Luxury"
};
static const char* RACE_NAME[8] = {"Human", "Bird", "Frog", "Cat", "Insect", "Lizard", "Lobster", "Rodent"};
static const char* RACE_FACE[8] = {
    "race_human", "race_bird", "race_frog", "race_cat",
    "race_insect", "race_lizard", "race_lobster", "race_rodent"
};
static const char* RACE_SHIP[8] = {
    "ship_solari", "ship_veyr", "ship_korr", "ship_ashen",
    "ship_mire", "ship_pell", "ship_drax", "ship_quill"
};
static const int RACE_PRICE[8] = {800, 900, 700, 1100, 750, 1000, 1200, 1400};
static const char* ECON_NAME[6] = {"Farm", "Factory", "Mine", "Lab", "Refinery", "Colony"};

static float hull = 100;
static int score = 0;
static int credits = 0;
static Stack inv[INV_N];
static Stack equip[EQ_N];
static Stack craft[9];
static int cursorId = 0;
static int cursorN = 0;
static bool invOpen = false;
static int playerShip = 0;
static int playerRace = 0;
static int racePick = 0;
static bool onSurface = false;
static bool inFlat = false;
static int landStar = 0;
static int landP = 0;
static float surfX = 64.5f;
static float surfY = 64.5f;
static int faceDx = -1;
static int faceDy = -1;
static bool surfReady = false;
struct SurfEdit {
    unsigned key;
    unsigned char n;
    unsigned char id[SURF_LAYERS];
};
static SurfEdit surfEdit[EDIT_MAX];
static int surfEditN = 0;
static unsigned char liveN[SURF_N][SURF_N];
static unsigned char liveId[SURF_N][SURF_N][SURF_LAYERS];
static unsigned char liveFlag[SURF_N][SURF_N];
static int pendingRace = 0;
static Flat flats[FLAT_MAX];
static int flatCount = 0;
static float gridX = 40;
static float gridY = 80;
static float gridS = 34;
static int ammo = 8;
static int gunLevel = 1;
static int torpLevel = 0;
static int rLevel = 0;
static int dockSel = 0;
static int dockAsk = 0;
static char dockNote[160] = "Hull restored";
static int closestStar = 0;
static int stationNo[MAX_STARS];
static int waveOn = 0;
static int waveStage = 0;
static int waveLive = 0;
static int waveKills = 0;
static int waveColor = 1;
static int wavePower = 1;
static int waveWait = 80;
static int laneA = 0;
static int laneB = 1;
static int spawnWait = 20;
static int diedMsg = 0;
static int shotWait = 0;
static int torpWait = 0;
static int hostilePip = 0;
static int pingWait = 0;
static int lootMsg = 0;
static char lootNote[96] = "";
static int mouseX = 0;
static int mouseY = 0;
static float sellBox[4];
static float marketBox[TRADE_N][4];
static float itemBox[DOCK_ROWS][4];
static float slotBox[INV_N][4];
static float equipBox[EQ_N][4];
static float craftBox[9][4];
static float showBox[SHOW_N][4];
static float craftBtn[4];
static float expandBtn[4];
static Pickup pickups[MAX_PICKUPS];
static bool mapMode = false;
static bool docked = true;
static bool boostMode = false;
static bool showPics = true;
static bool keys[256];

static int screenW = 1280;
static int screenH = 720;
static GLuint fontBase = 0;
static bool checkOnly = false;
static int appMode = MODE_MENU;
static int modeBeforeQuit = MODE_MENU;
static int menuSel = 0;
static int quitSel = 1;
static int worldSeed = 0;
static bool gameLive = false;
static bool saveExists = false;
static char seedText[12] = "";
static int seedLen = 0;
static char menuNote[160] = "New game asks who you are, then a number. The same seed builds the same galaxy.";

struct DustStar {
    float u, v;
    float depth;
    float bright;
    float tint;
    float size;
};

static const int DUST_COUNT = 260;
static DustStar dust[DUST_COUNT];
static int bgStars[16];
static int bgStarCount = 0;
static float roamU = 0.72f;
static float roamV = 0.18f;

static void JoinPath(wchar_t* out, size_t cap, const wchar_t* a, const wchar_t* b) {
    if (!out || cap == 0) return;
    out[0] = 0;
    if (a && a[0]) {
        wcsncpy(out, a, cap - 1);
        out[cap - 1] = 0;
    }
    size_t n = wcslen(out);
    if (b && b[0] == L'\\') b++;
    if (n > 0 && out[n - 1] != L'\\' && n + 1 < cap) {
        out[n++] = L'\\';
        out[n] = 0;
    }
    if (b && n + 1 < cap) wcsncat(out, b, cap - n - 1);
}

enum {
    SND_BPIP1 = 0,
    SND_BPIP2,
    SND_BPIP3,
    SND_EHUM,
    SND_FLAT,
    SND_HKHIT,
    SND_MINEEX,
    SND_PLHIT,
    SND_RPOP,
    SND_COUNT
};

static const int SND_VOICES = 8;
static const int SND_FRAMES = 512;
static const int SND_RING = 3;

struct SndClip {
    short* pcm;
    int frames;
};

struct SndVoice {
    const short* src;
    int frames;
    int pos;
    float gain;
    bool on;
};

static SndClip sndClip[SND_COUNT];
static SndVoice sndVoice[SND_VOICES];
static short sndRing[SND_RING][SND_FRAMES * 2];
static WAVEHDR sndHdr[SND_RING];
static HWAVEOUT sndWave = NULL;
static HANDLE sndThread = NULL;
static CRITICAL_SECTION sndCs;
static bool sndCsOn = false;
static bool sndRun = false;
static bool sndReady = false;
static bool bedFlight = false;
static bool bedThrust = false;
static bool bedFast = false;
static int bedFlatPos = 0;
static int bedHumPos = 0;

static bool padOn = false;
static float padLX = 0, padLY = 0, padRX = 0;
static unsigned padBtn = 0, padPrev = 0;
static bool rtDown = false, rtWas = false, ltDown = false, ltWas = false;
static int navHoldV = 0, navHoldH = 0, navSignV = 0, navSignH = 0;

static unsigned short Rd16(const unsigned char* p) {
    return (unsigned short)(p[0] | (p[1] << 8));
}

static unsigned int Rd32(const unsigned char* p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

static bool LoadOneWav(const wchar_t* path, SndClip& clip) {
    FILE* f = _wfopen(path, L"rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long n = ftell(f);
    if (n < 44 || n > 8 * 1024 * 1024) { fclose(f); return false; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return false; }
    std::vector<unsigned char> buf((size_t)n);
    if (fread(buf.data(), 1, (size_t)n, f) != (size_t)n) { fclose(f); return false; }
    fclose(f);
    if (memcmp(buf.data(), "RIFF", 4) != 0 || memcmp(buf.data() + 8, "WAVE", 4) != 0) return false;
    int rate = 0, channels = 0, bits = 0, format = 0;
    const unsigned char* data = NULL;
    unsigned int dataN = 0;
    unsigned int pos = 12;
    while (pos + 8 <= (unsigned)n) {
        unsigned int chunk = Rd32(buf.data() + pos + 4);
        const unsigned char* body = buf.data() + pos + 8;
        if (pos + 8 + chunk > (unsigned)n) break;
        if (memcmp(buf.data() + pos, "fmt ", 4) == 0 && chunk >= 16) {
            format = Rd16(body);
            channels = Rd16(body + 2);
            rate = (int)Rd32(body + 4);
            bits = Rd16(body + 14);
        } else if (memcmp(buf.data() + pos, "data", 4) == 0) {
            data = body;
            dataN = chunk;
        }
        pos += 8 + chunk + (chunk & 1u);
    }
    if (format != 1 || rate != 44100 || bits != 16) return false;
    if (channels != 1 && channels != 2) return false;
    if (!data || dataN < 2) return false;
    int samples = (int)(dataN / 2);
    int frames = samples / channels;
    if (frames < 1) return false;
    short* pcm = new short[(size_t)frames * 2];
    const unsigned char* s = data;
    for (int i = 0; i < frames; i++) {
        if (channels == 2) {
            pcm[i * 2] = (short)Rd16(s);
            pcm[i * 2 + 1] = (short)Rd16(s + 2);
            s += 4;
        } else {
            short m = (short)Rd16(s);
            pcm[i * 2] = m;
            pcm[i * 2 + 1] = m;
            s += 2;
        }
    }
    delete[] clip.pcm;
    clip.pcm = pcm;
    clip.frames = frames;
    return true;
}

static int LoadSounds() {
    const wchar_t* names[SND_COUNT] = {
        L"bpip1.wav", L"bpip2.wav", L"bpip3.wav", L"ehum.wav", L"flatbeat.wav",
        L"hkhit.wav", L"mineex.wav", L"plhit.wav", L"rpop.wav"
    };
    wchar_t dirs[3][MAX_PATH];
    JoinPath(dirs[0], MAX_PATH, exeDir, L"..\\sounds");
    JoinPath(dirs[1], MAX_PATH, exeDir, L"sounds");
    wcscpy(dirs[2], L"s:\\gsr\\sounds");
    int got = 0;
    for (int i = 0; i < SND_COUNT; i++) {
        for (int d = 0; d < 3; d++) {
            wchar_t path[MAX_PATH];
            JoinPath(path, MAX_PATH, dirs[d], names[i]);
            if (LoadOneWav(path, sndClip[i])) { got++; break; }
        }
    }
    wchar_t logPath[MAX_PATH];
    JoinPath(logPath, MAX_PATH, exeDir, L"loaded-sounds.txt");
    FILE* log = _wfopen(logPath, L"w");
    if (log) {
        fprintf(log, "loaded %d of %d\n", got, SND_COUNT);
        for (int i = 0; i < SND_COUNT; i++) {
            char narrow[64];
            WideCharToMultiByte(CP_UTF8, 0, names[i], -1, narrow, 63, NULL, NULL);
            narrow[63] = 0;
            fprintf(log, "%s %d\n", narrow, sndClip[i].frames);
        }
        fclose(log);
    }
    return got;
}

static void MixAdd(int* acc, int frames, const short* src, int& pos, int total, float gain, bool loop) {
    if (!src || total <= 0 || gain <= 0.0f) return;
    for (int i = 0; i < frames; i++) {
        if (pos >= total) {
            if (!loop) return;
            pos = 0;
        }
        acc[i * 2] += (int)(src[pos * 2] * gain);
        acc[i * 2 + 1] += (int)(src[pos * 2 + 1] * gain);
        pos++;
    }
}

static void MixBlock(short* dst, int frames) {
    int acc[SND_FRAMES * 2];
    memset(acc, 0, sizeof(acc));
    bool flight = false, thrust = false, fast = false;
    if (sndCsOn) EnterCriticalSection(&sndCs);
    flight = bedFlight;
    thrust = bedThrust;
    fast = bedFast;
    if (flight) MixAdd(acc, frames, sndClip[SND_FLAT].pcm, bedFlatPos, sndClip[SND_FLAT].frames, 0.30f, true);
    else bedFlatPos = 0;
    if (thrust) {
        float g = fast ? 0.62f : 0.42f;
        MixAdd(acc, frames, sndClip[SND_EHUM].pcm, bedHumPos, sndClip[SND_EHUM].frames, g, true);
    } else bedHumPos = 0;
    for (int v = 0; v < SND_VOICES; v++) {
        if (!sndVoice[v].on) continue;
        int before = sndVoice[v].pos;
        MixAdd(acc, frames, sndVoice[v].src, sndVoice[v].pos, sndVoice[v].frames, sndVoice[v].gain, false);
        if (sndVoice[v].pos >= sndVoice[v].frames || sndVoice[v].pos == before) sndVoice[v].on = false;
    }
    if (sndCsOn) LeaveCriticalSection(&sndCs);
    for (int i = 0; i < frames * 2; i++) {
        int s = acc[i];
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        dst[i] = (short)s;
    }
}

static DWORD WINAPI AudioThreadProc(LPVOID) {
    while (sndRun) {
        int wrote = 0;
        for (int i = 0; i < SND_RING; i++) {
            if (sndHdr[i].dwFlags & WHDR_INQUEUE) continue;
            MixBlock((short*)sndHdr[i].lpData, SND_FRAMES);
            sndHdr[i].dwFlags &= ~WHDR_DONE;
            if (waveOutWrite(sndWave, &sndHdr[i], sizeof(WAVEHDR)) == MMSYSERR_NOERROR) wrote++;
        }
        if (!wrote) Sleep(4);
    }
    return 0;
}

static void ShutdownAudio() {
    sndRun = false;
    if (sndThread) {
        WaitForSingleObject(sndThread, 800);
        CloseHandle(sndThread);
        sndThread = NULL;
    }
    if (sndWave) {
        waveOutReset(sndWave);
        for (int i = 0; i < SND_RING; i++) {
            if (sndHdr[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(sndWave, &sndHdr[i], sizeof(WAVEHDR));
        }
        waveOutClose(sndWave);
        sndWave = NULL;
    }
    if (sndCsOn) {
        DeleteCriticalSection(&sndCs);
        sndCsOn = false;
    }
    sndReady = false;
    bedFlight = false;
    bedThrust = false;
    for (int i = 0; i < SND_COUNT; i++) {
        delete[] sndClip[i].pcm;
        sndClip[i].pcm = NULL;
        sndClip[i].frames = 0;
    }
}

static void StartAudio() {
    memset(sndClip, 0, sizeof(sndClip));
    memset(sndVoice, 0, sizeof(sndVoice));
    int got = LoadSounds();
    if (checkOnly || got <= 0) return;
    InitializeCriticalSection(&sndCs);
    sndCsOn = true;
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = 44100;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = 44100 * 4;
    if (waveOutOpen(&sndWave, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        sndWave = NULL;
        DeleteCriticalSection(&sndCs);
        sndCsOn = false;
        return;
    }
    memset(sndHdr, 0, sizeof(sndHdr));
    for (int i = 0; i < SND_RING; i++) {
        sndHdr[i].lpData = (LPSTR)sndRing[i];
        sndHdr[i].dwBufferLength = SND_FRAMES * 4;
        waveOutPrepareHeader(sndWave, &sndHdr[i], sizeof(WAVEHDR));
    }
    sndRun = true;
    sndReady = true;
    sndThread = CreateThread(NULL, 0, AudioThreadProc, NULL, 0, NULL);
    if (!sndThread) {
        sndReady = false;
        sndRun = false;
        ShutdownAudio();
    }
}

static void PlaySnd(int id, float gain) {
    if (!sndReady || id < 0 || id >= SND_COUNT) return;
    if (!sndClip[id].pcm || sndClip[id].frames <= 0) return;
    EnterCriticalSection(&sndCs);
    int slot = -1;
    int bestRem = 0x7fffffff;
    for (int i = 0; i < SND_VOICES; i++) {
        if (!sndVoice[i].on) { slot = i; break; }
        int rem = sndVoice[i].frames - sndVoice[i].pos;
        if (rem < bestRem) { bestRem = rem; slot = i; }
    }
    if (slot >= 0) {
        sndVoice[slot].src = sndClip[id].pcm;
        sndVoice[slot].frames = sndClip[id].frames;
        sndVoice[slot].pos = 0;
        sndVoice[slot].gain = gain;
        sndVoice[slot].on = true;
    }
    LeaveCriticalSection(&sndCs);
}

static void AudioBeds(bool flight, bool thrust, bool fast) {
    if (!sndCsOn) return;
    EnterCriticalSection(&sndCs);
    bedFlight = flight;
    bedThrust = thrust && flight;
    bedFast = fast;
    LeaveCriticalSection(&sndCs);
}

static float StickAxis(short v, int dead) {
    if (v > -dead && v < dead) return 0.0f;
    float span = v < 0 ? (32768.0f - (float)dead) : (32767.0f - (float)dead);
    float s = v < 0 ? (float)(v + dead) / span : (float)(v - dead) / span;
    if (s > 1.0f) s = 1.0f;
    if (s < -1.0f) s = -1.0f;
    return s;
}

static float TrigAxis(unsigned char v) {
    if (v <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD) return 0.0f;
    return (float)(v - XINPUT_GAMEPAD_TRIGGER_THRESHOLD) / (float)(255 - XINPUT_GAMEPAD_TRIGGER_THRESHOLD);
}

static void PollPad() {
    padPrev = padBtn;
    rtWas = rtDown;
    ltWas = ltDown;
    XINPUT_STATE st;
    memset(&st, 0, sizeof(st));
    if (XInputGetState(0, &st) != ERROR_SUCCESS) {
        padOn = false;
        padBtn = 0;
        padLX = padLY = padRX = 0;
        rtDown = ltDown = false;
        return;
    }
    padOn = true;
    padBtn = st.Gamepad.wButtons;
    padLX = StickAxis(st.Gamepad.sThumbLX, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
    padLY = StickAxis(st.Gamepad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
    padRX = StickAxis(st.Gamepad.sThumbRX, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
    rtDown = TrigAxis(st.Gamepad.bRightTrigger) > 0.40f;
    ltDown = TrigAxis(st.Gamepad.bLeftTrigger) > 0.40f;
}

static bool PadHeld(unsigned mask) {
    return padOn && (padBtn & mask) != 0;
}

static bool PadEdge(unsigned mask) {
    return padOn && (padBtn & mask) != 0 && (padPrev & mask) == 0;
}

static float WrapTo(float v) {
    while (v < 0) v += UNISCALE;
    while (v >= UNISCALE) v -= UNISCALE;
    return v;
}

static float WrapDelta(float from, float to) {
    float d = to - from;
    if (d > UNISCALE * 0.5f) d -= UNISCALE;
    if (d < -UNISCALE * 0.5f) d += UNISCALE;
    return d;
}

static float Len2(float x, float y) { return x * x + y * y; }

static float StationX(int i) { return WrapTo(uni[i].x + 18.0f); }
static float StationY(int i) { return WrapTo(uni[i].y + 18.0f); }

static int FindSprite(const char* name) {
    for (int i = 0; i < spriteCount; i++) {
        if (_stricmp(sprites[i].name, name) == 0) return i;
    }
    return -1;
}

static int PickSprite(const char* const* names, int n, int minSide) {
    int found[24];
    int c = 0;
    for (int i = 0; i < n && c < 24; i++) {
        int s = FindSprite(names[i]);
        if (s < 0) continue;
        if (sprites[s].w < minSide || sprites[s].h < minSide) continue;
        found[c++] = s;
    }
    if (c == 0) return -1;
    return found[rand() % c];
}

static bool SkipColorKey(const char* name) {
    return strstr(name, "sun") || strstr(name, "moon") || strstr(name, "eart")
        || strstr(name, "explo") || strstr(name, "title") || strstr(name, "thback")
        || strstr(name, "thbar") || strstr(name, "mmt");
}

static bool OpaqueWhiteCorners(const std::vector<unsigned char>& rgba, int w, int h) {
    if (w < 2 || h < 2) return false;
    int xs[4] = {0, w - 1, 0, w - 1};
    int ys[4] = {0, 0, h - 1, h - 1};
    int white = 0;
    for (int i = 0; i < 4; i++) {
        const unsigned char* p = &rgba[((size_t)ys[i] * w + xs[i]) * 4];
        if (p[3] > 20 && p[0] > 235 && p[1] > 235 && p[2] > 235) white++;
    }
    return white >= 3;
}

// a70sun is painted on a solid white square. Knock that square out, keep the orange body.
static void UnmatteWhiteSun(std::vector<unsigned char>& rgba, int w, int h) {
    int pixels = w * h;
    for (int i = 0; i < pixels; i++) {
        unsigned char* p = &rgba[(size_t)i * 4];
        int mx = p[0];
        if (p[1] > mx) mx = p[1];
        if (p[2] > mx) mx = p[2];
        int mn = p[0];
        if (p[1] < mn) mn = p[1];
        if (p[2] < mn) mn = p[2];
        int sat = mx - mn;
        int a = 255;
        if (sat < 28) a = 0;
        else if (sat < 90) a = (sat - 28) * 255 / 62;
        if (a == 0) {
            p[0] = 249;
            p[1] = 150;
            p[2] = 16;
        }
        p[3] = (unsigned char)a;
    }
}

static void ColorKey(std::vector<unsigned char>& rgba, int w, int h) {
    if (w < 2 || h < 2) return;
    int xs[4] = {0, w - 1, 0, w - 1};
    int ys[4] = {0, 0, h - 1, h - 1};
    int white = 0, black = 0, clear = 0;
    for (int i = 0; i < 4; i++) {
        unsigned char* p = &rgba[((size_t)ys[i] * w + xs[i]) * 4];
        if (p[3] < 20) clear++;
        if (p[0] > 235 && p[1] > 235 && p[2] > 235) white++;
        if (p[0] < 18 && p[1] < 18 && p[2] < 18) black++;
    }
    if (clear >= 3) return;
    int mode = 0;
    if (white >= 3) mode = 1;
    else if (black >= 3) mode = 2;
    else return;
    int pixels = w * h;
    for (int i = 0; i < pixels; i++) {
        unsigned char* p = &rgba[(size_t)i * 4];
        if (mode == 1 && p[0] > 235 && p[1] > 235 && p[2] > 235) p[3] = 0;
        if (mode == 2 && p[0] < 18 && p[1] < 18 && p[2] < 18) p[3] = 0;
    }
}

static bool LoadOnePicture(const wchar_t* path, const wchar_t* fileName) {
    if (spriteCount >= MAX_SPRITES) return false;
    char name[64];
    WideCharToMultiByte(CP_UTF8, 0, fileName, -1, name, 63, NULL, NULL);
    name[63] = 0;
    for (char* p = name; *p; p++) {
        if (*p == '.') { *p = 0; break; }
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    }
    if (name[0] == 0) return false;
    if (FindSprite(name) >= 0) return false;

    Gdiplus::Bitmap src(path);
    if (src.GetLastStatus() != Gdiplus::Ok) return false;
    int w = (int)src.GetWidth();
    int h = (int)src.GetHeight();
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;

    Gdiplus::Bitmap dst(w, h, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&dst);
    g.DrawImage(&src, 0, 0, w, h);

    Gdiplus::BitmapData data;
    Gdiplus::Rect rect(0, 0, w, h);
    if (dst.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) {
        return false;
    }

    std::vector<unsigned char> rgba((size_t)w * h * 4);
    for (int y = 0; y < h; y++) {
        unsigned char* row = (unsigned char*)data.Scan0 + (size_t)y * data.Stride;
        for (int x = 0; x < w; x++) {
            size_t i = ((size_t)y * w + x) * 4;
            rgba[i + 0] = row[x * 4 + 2];
            rgba[i + 1] = row[x * 4 + 1];
            rgba[i + 2] = row[x * 4 + 0];
            rgba[i + 3] = row[x * 4 + 3];
        }
    }
    dst.UnlockBits(&data);

    if (strstr(name, "sun") && OpaqueWhiteCorners(rgba, w, h)) UnmatteWhiteSun(rgba, w, h);
    else if (!SkipColorKey(name)) ColorKey(rgba, w, h);

    std::vector<unsigned char> flipped((size_t)w * h * 4);
    for (int y = 0; y < h; y++) {
        memcpy(&flipped[(size_t)(h - 1 - y) * w * 4], &rgba[(size_t)y * w * 4], (size_t)w * 4);
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    GLint filter = (w <= 16 && h <= 16) ? GL_NEAREST : GL_LINEAR;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());

    Sprite& s = sprites[spriteCount++];
    snprintf(s.name, sizeof(s.name), "%s", name);
    s.tex = tex;
    s.w = w;
    s.h = h;
    return true;
}

static int LoadFolder(const wchar_t* folder) {
    wchar_t pattern[MAX_PATH];
    JoinPath(pattern, MAX_PATH, folder, L"*.png");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wchar_t full[MAX_PATH];
        JoinPath(full, MAX_PATH, folder, fd.cFileName);
        if (LoadOnePicture(full, fd.cFileName)) n++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

static void RememberFolder(const wchar_t* folder) {
    WideCharToMultiByte(CP_UTF8, 0, folder, -1, pictureFolder, MAX_PATH - 1, NULL, NULL);
}

static void LoadAllPictures() {
    wchar_t candidates[3][MAX_PATH];
    JoinPath(candidates[0], MAX_PATH, exeDir, L"..\\pictures");
    JoinPath(candidates[1], MAX_PATH, exeDir, L"pictures");
    wcscpy(candidates[2], L"s:\\gsr\\pictures");

    wchar_t full[3][MAX_PATH];
    for (int i = 0; i < 3; i++) {
        GetFullPathNameW(candidates[i], MAX_PATH, full[i], NULL);
        wchar_t pattern[MAX_PATH];
        JoinPath(pattern, MAX_PATH, full[i], L"*.png");
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(pattern, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            RememberFolder(full[i]);
            LoadFolder(full[i]);
            return;
        }
    }
}

static void WritePictureLog() {
    wchar_t path[MAX_PATH];
    JoinPath(path, MAX_PATH, exeDir, L"loaded-pictures.txt");
    FILE* f = _wfopen(path, L"w");
    if (!f) return;
    fprintf(f, "folder: %s\n", pictureFolder[0] ? pictureFolder : "(none)");
    fprintf(f, "count: %d\n", spriteCount);
    for (int i = 0; i < spriteCount; i++) {
        fprintf(f, "%s  %dx%d\n", sprites[i].name, sprites[i].w, sprites[i].h);
    }
    fclose(f);
}

static void BuildFont(HDC dc) {
    fontBase = glGenLists(96);
    HFONT font = CreateFontA(
        -20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, "Arial");
    HFONT old = (HFONT)SelectObject(dc, font);
    wglUseFontBitmaps(dc, 32, 96, fontBase);
    SelectObject(dc, old);
    DeleteObject(font);
}

static void GlPrint(const char* text) {
    if (!text || !text[0]) return;
    glListBase(fontBase - 32);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
}

static void DrawSprite(int index, float cx, float cy, float w, float h, float angleDeg) {
    if (index < 0 || index >= spriteCount) return;
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, 1);
    glBindTexture(GL_TEXTURE_2D, sprites[index].tex);
    glPushMatrix();
    glTranslatef(cx, cy, 0);
    glRotatef(angleDeg, 0, 0, 1);
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(-hw, -hh);
    glTexCoord2f(1, 0); glVertex2f(hw, -hh);
    glTexCoord2f(1, 1); glVertex2f(hw, hh);
    glTexCoord2f(0, 1); glVertex2f(-hw, hh);
    glEnd();
    glPopMatrix();
    glDisable(GL_TEXTURE_2D);
}

static void DrawShipAt(float x, float y, float angle, float scale) {
    const char* shipName = "mrmk3t";
    if (playerShip >= 1 && playerShip <= 8) shipName = RACE_SHIP[playerShip - 1];
    int ship = FindSprite(shipName);
    if (ship < 0) ship = FindSprite("mrmk3t");
    if (ship >= 0) {
        float w = mapMode ? 22.0f * (MAP_HALF / 1600.0f) : 2.05f;
        float h = w * ((float)sprites[ship].h / (float)sprites[ship].w);
        DrawSprite(ship, x, y, w, h, angle - 90.0f);
        return;
    }
    glDisable(GL_TEXTURE_2D);
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(angle - 90.0f, 0, 0, 1);
    glScalef(scale, scale, 1);
    glBegin(GL_TRIANGLES);
    glColor3f(0.15f, 0.85f, 0.35f);
    glVertex2f(0.0f, 1.3f);
    glColor3f(0.05f, 0.35f, 0.15f);
    glVertex2f(-0.7f, -0.9f);
    glVertex2f(0.7f, -0.9f);
    glEnd();
    glPopMatrix();
}

static const char* DRONE_ART[] = {"ddrone"};
static const char* HK_ART[] = {"hkdrone"};
static const char* BOSS_ART[] = {"enship"};
static const char* TRADER_ART[] = {"tttblu", "tradershipw"};
static const char* ROCK_ART[] = {
    "rockl1", "rockl2", "rockl3", "rockm1", "rockm2", "rockm3",
    "rocks1", "rocks2", "rocks3", "srock", "ore"
};
static const char* MINE_ART[] = {"tmine100", "uimine25", "uimine50", "uimine75"};
static const char* SUN_ART[] = {
    "a70sun", "sun_white", "sun_red", "sun_blue", "sun_green",
    "sun_amber", "sun_violet", "sun_rose", "sun_copper"
};
static const char* BG_STAR_ART[] = {
    "star", "stara", "starb", "starbs", "stardd", "starf", "starfp", "starg",
    "stargr", "starhk", "stark", "starm", "starmr", "staro", "startt"
};
static const char* PLANET_ART[] = {
    "p_rust", "p_ice", "p_jungle", "p_gas", "p_lava", "p_ocean", "p_dust", "p_crystal",
    "eart", "newmoon", "nmoon",
    "p_desert", "p_toxic", "p_storm", "p_barren", "p_swamp", "p_dusk"
};
static const int PLANET_N = 17;

static int CountKind(Kind k) {
    int n = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].on && enemies[i].kind == k) n++;
    }
    return n;
}

static int KindCap(Kind k) {
    switch (k) {
    case EK_DRONE: return 7;
    case EK_HK: return 4;
    case EK_BOSS: return 2;
    case EK_TRADER: return 4;
    case EK_MINE: return 5;
    case EK_ROCK: return 22;
    default: return 0;
    }
}

static void SetupEnemy(Enemy& e, Kind k, float x, float y) {
    memset(&e, 0, sizeof(e));
    e.on = true;
    e.kind = k;
    e.x = WrapTo(x);
    e.y = WrapTo(y);
    e.ang = (float)(rand() % 360);
    e.spin = e.ang;
    e.sprite = -1;
    switch (k) {
    case EK_DRONE:
        e.speed = 0.32f;
        e.size = 0.95f;
        e.life = 1;
        e.sprite = PickSprite(DRONE_ART, 1, 16);
        break;
    case EK_HK:
        e.speed = 0.44f;
        e.size = 1.05f;
        e.life = 3;
        e.cool = 50 + rand() % 40;
        e.sprite = PickSprite(HK_ART, 1, 16);
        break;
    case EK_BOSS:
        e.speed = 0.16f;
        e.size = 2.5f;
        e.life = 10;
        e.cool = 80;
        e.sprite = PickSprite(BOSS_ART, 1, 16);
        break;
    case EK_TRADER:
        e.speed = 0.12f;
        e.size = 1.5f;
        e.life = 2;
        e.sprite = FindSprite(RACE_SHIP[rand() % 8]);
        if (e.sprite < 0) e.sprite = PickSprite(TRADER_ART, 2, 16);
        break;
    case EK_MINE:
        e.speed = 0;
        e.size = 0.75f;
        e.life = 1;
        e.sprite = PickSprite(MINE_ART, 4, 16);
        break;
    case EK_ROCK:
        e.speed = 0.015f + (rand() % 6) * 0.004f;
        e.size = 0.62f + (rand() % 10) * 0.07f;
        e.life = 1;
        e.sprite = PickSprite(ROCK_ART, 11, 16);
        break;
    default:
        e.on = false;
        break;
    }
}

static int FreeEnemy() {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].on) return i;
    }
    return -1;
}

static bool SpawnKind(Kind k, float x, float y) {
    if (CountKind(k) >= KindCap(k)) return false;
    int slot = FreeEnemy();
    if (slot < 0) return false;
    SetupEnemy(enemies[slot], k, x, y);
    return enemies[slot].on;
}

static float StationZone(int star);

static bool InStationZone(float x, float y) {
    float zone = StationZone(closestStar);
    float dx = WrapDelta(StationX(closestStar), x);
    float dy = WrapDelta(StationY(closestStar), y);
    return dx * dx + dy * dy <= zone * zone;
}

static int StationNo(int star) {
    if (star < 0 || star >= MAX_STARS) return 1;
    int n = stationNo[star];
    if (n < 1 || n > 20) return 1 + (star % 20);
    return n;
}

static void LaneEnds(int& a, int& b) {
    float best = 1.0e30f;
    float second = 1.0e30f;
    a = 0;
    b = (MAX_STARS > 1) ? 1 : 0;
    for (int i = 0; i < MAX_STARS; i++) {
        float dx = WrapDelta(shipX, StationX(i));
        float dy = WrapDelta(shipY, StationY(i));
        float d = dx * dx + dy * dy;
        if (d < best) {
            second = best;
            b = a;
            best = d;
            a = i;
        } else if (d < second) {
            second = d;
            b = i;
        }
    }
    if (a == b) b = (a + 1) % MAX_STARS;
}

static void LaneStats(int& color, int& power) {
    int na = StationNo(laneA);
    int nb = StationNo(laneB);
    int diff = na - nb;
    if (diff < 0) diff = -diff;
    if (diff < 1) diff = 1;
    if (diff > 20) diff = 20;
    color = diff;
    power = na > nb ? na : nb;
    if (power < 1) power = 1;
}

static int WaveLifeFor(int size, int power) {
    if (size <= 1) {
        int life = 1 + (power - 1) / 6;
        if (life < 1) life = 1;
        if (life > 4) life = 4;
        return life;
    }
    if (size == 2) {
        int life = 3 + (power - 1) / 3;
        if (life > 9) life = 9;
        return life;
    }
    int life = 8 + (power - 1) / 2;
    if (life > 17) life = 17;
    return life;
}

static int WaveDamage(int size, int power) {
    if (size <= 1) return 1 + (power >= 12 ? 1 : 0);
    if (size == 2) return 1 + power / 7;
    return 2 + power / 5;
}

static int WaveCoolFor(int size, int power) {
    int cool = (size <= 1) ? 110 : (size == 2 ? 80 : 55);
    cool -= power * 2;
    if (cool < 28) cool = 28;
    return cool;
}

static int SpawnWaveOne(int size, int index, int count) {
    int slot = FreeEnemy();
    if (slot < 0) return 0;
    Kind k = EK_DRONE;
    if (size == 2) k = EK_HK;
    else if (size >= 3) k = EK_BOSS;
    float face = shipAngle * PI / 180.0f;
    float side = face + PI * 0.5f;
    float dist = 18.0f + (float)wavePower * 0.55f;
    if (dist > 32.0f) dist = 32.0f;
    float spread = ((float)index - (float)(count - 1) * 0.5f) * 3.4f;
    float x = shipX + cosf(face) * dist + cosf(side) * spread;
    float y = shipY + sinf(face) * dist + sinf(side) * spread;
    if (InStationZone(x, y)) return 0;
    SetupEnemy(enemies[slot], k, x, y);
    Enemy& e = enemies[slot];
    e.wave = size < 1 ? 1 : (size > 3 ? 3 : size);
    e.color = waveColor;
    e.power = wavePower;
    e.life = WaveLifeFor(e.wave, wavePower);
    e.maxLife = e.life;
    e.ang = shipAngle + 180.0f;
    if (e.ang >= 360.0f) e.ang -= 360.0f;
    e.cool = WaveCoolFor(e.wave, wavePower);
    if (e.wave == 1) {
        e.speed = 0.28f + wavePower * 0.008f;
        e.size = 0.32f;
    } else if (e.wave == 2) {
        e.speed = 0.22f + wavePower * 0.006f;
        e.size = 1.00f;
    } else {
        e.speed = 0.14f + wavePower * 0.004f;
        e.size = 1.65f;
    }
    char name[32];
    int color = waveColor;
    if (color < 1) color = 1;
    if (color > 20) color = 20;
    sprintf(name, "wave%d_%02d", e.wave, color);
    int spr = FindSprite(name);
    if (spr >= 0) e.sprite = spr;
    return 1;
}

static void EndWave();

static void SpawnWavePack(int size, int count) {
    if (count < 1) count = 1;
    int made = 0;
    for (int i = 0; i < count; i++) made += SpawnWaveOne(size, i, count);
    waveLive = made;
    if (made <= 0) {
        waveOn = 0;
        waveStage = 0;
        waveKills = 0;
        waveWait = 140;
    }
}

static void EndWave() {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].on || enemies[i].wave == 0) continue;
        if (enemies[i].kind == EK_BOOM) continue;
        enemies[i].on = false;
    }
    waveOn = 0;
    waveLive = 0;
    waveKills = 0;
    waveStage = 0;
    waveWait = 140;
}

static void AdvanceWave() {
    waveKills = 0;
    if (waveStage <= 1) {
        waveStage = 2;
        int n = 3 + wavePower / 7;
        if (n > 5) n = 5;
        SpawnWavePack(1, n);
    } else if (waveStage == 2) {
        waveStage = 3;
        int n = 1;
        if (wavePower >= 10) n++;
        if (wavePower >= 18) n++;
        SpawnWavePack(2, n);
    } else if (waveStage == 3) {
        waveStage = 4;
        SpawnWavePack(3, 1);
    } else {
        EndWave();
    }
}

static void WaveMemberGone(bool killed) {
    if (waveLive > 0) waveLive--;
    if (killed) waveKills++;
    if (waveLive > 0 || !waveOn) return;
    if (waveKills > 0) AdvanceWave();
    else EndWave();
}

static void StartWave() {
    LaneEnds(laneA, laneB);
    LaneStats(waveColor, wavePower);
    waveOn = 1;
    waveStage = 1;
    waveKills = 0;
    waveLive = 0;
    SpawnWavePack(1, 1);
}

static void UpdateWaves() {
    if (docked || InStationZone(shipX, shipY)) {
        if (waveOn) EndWave();
        return;
    }
    if (waveWait > 0) {
        waveWait--;
        if (waveWait == 90 && CountKind(EK_TRADER) < 1 && (rand() % 100) < 35) {
            float face = shipAngle * PI / 180.0f;
            SpawnKind(EK_TRADER, shipX + cosf(face) * 28.0f, shipY + sinf(face) * 28.0f);
        }
        return;
    }
    if (!waveOn) StartWave();
}

static void TurnToward(float& ang, float target, float rate) {
    float d = target - ang;
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    if (d > rate) d = rate;
    if (d < -rate) d = -rate;
    ang += d;
    if (ang >= 360.0f) ang -= 360.0f;
    if (ang < 0.0f) ang += 360.0f;
}

static void FireShot(float x, float y, float angDeg, float speed, float addVx, float addVy, bool hostile, int life, int dmg) {
    if (dmg < 1) dmg = 1;
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (shots[i].on) continue;
        float r = angDeg * PI / 180.0f;
        shots[i].on = true;
        shots[i].hostile = hostile;
        shots[i].x = WrapTo(x);
        shots[i].y = WrapTo(y);
        shots[i].vx = cosf(r) * speed + addVx;
        shots[i].vy = sinf(r) * speed + addVy;
        shots[i].life = life;
        shots[i].dmg = dmg;
        if (hostile && hostilePip <= 0) {
            PlaySnd(SND_BPIP3, 0.72f);
            hostilePip = 8;
        }
        return;
    }
}

static void SpawnPickup(int good, int qty, float x, float y) {
    if (qty <= 0) return;
    for (int i = 0; i < MAX_PICKUPS; i++) {
        if (pickups[i].on) continue;
        pickups[i].on = true;
        pickups[i].good = good;
        pickups[i].qty = qty;
        pickups[i].x = WrapTo(x);
        pickups[i].y = WrapTo(y);
        pickups[i].life = 1100;
        return;
    }
}

static void DropLoot(const Enemy& e) {
    if (e.wave == 1) {
        if ((rand() % 100) < 55) SpawnPickup(GD_AMMO, 1 + rand() % 2, e.x, e.y);
        else SpawnPickup(IT_SCRAP, 1, e.x, e.y);
        return;
    }
    if (e.wave == 2) {
        SpawnPickup(IT_PARTS, 1 + (e.power >= 12 ? 1 : 0), e.x, e.y);
        if ((rand() % 100) < 35) SpawnPickup(GD_AMMO, 2, e.x + 0.4f, e.y);
        return;
    }
    if (e.wave >= 3) {
        SpawnPickup(IT_ALLOY, 1, e.x, e.y);
        SpawnPickup(GD_HEALTH, 20 + e.power, e.x + 0.5f, e.y);
        SpawnPickup(GD_AMMO, 2 + e.power / 8, e.x - 0.5f, e.y);
        return;
    }
    if (e.kind == EK_ROCK) {
        int qty = 4 + (int)(e.size * 6.0f);
        SpawnPickup(IT_ORE, qty, e.x, e.y);
        if ((rand() % 100) < 18) SpawnPickup(IT_CRYSTAL, 1, e.x + 0.5f, e.y);
        if ((rand() % 100) < 10) SpawnPickup(IT_FUEL, 1, e.x - 0.45f, e.y);
        if ((rand() % 100) < 12) SpawnPickup(GD_HEALTH, 25, e.x + 0.6f, e.y);
        return;
    }
    if (e.kind == EK_BOSS) {
        SpawnPickup(IT_PARTS, 3, e.x, e.y);
        SpawnPickup(IT_ALLOY, 1 + rand() % 2, e.x + 0.45f, e.y);
        SpawnPickup(GD_HEALTH, 40, e.x + 0.7f, e.y);
        SpawnPickup(GD_AMMO, 4, e.x - 0.7f, e.y);
        if ((rand() % 100) < 40) SpawnPickup(IT_ENGINE1, 1, e.x, e.y + 0.85f);
        else SpawnPickup(IT_CRYSTAL, 2, e.x - 0.4f, e.y + 0.55f);
        return;
    }
    if (e.kind == EK_TRADER) {
        int goods[4] = {IT_CARGO, IT_FOOD, IT_TEXTILE, IT_LUXURY};
        SpawnPickup(goods[rand() % 4], 2 + rand() % 3, e.x, e.y);
        return;
    }
    if (e.kind == EK_MINE) {
        SpawnPickup(IT_SCRAP, 1 + rand() % 2, e.x, e.y);
        if ((rand() % 100) < 30) SpawnPickup(IT_FUEL, 1, e.x + 0.4f, e.y);
        return;
    }
    int roll = rand() % 100;
    if (roll < 38) SpawnPickup(GD_AMMO, e.kind == EK_HK ? 3 : 2, e.x, e.y);
    else if (roll < 62) SpawnPickup(GD_HEALTH, e.kind == EK_HK ? 30 : 22, e.x, e.y);
    else if (e.kind == EK_HK) SpawnPickup(IT_PARTS, 1 + rand() % 2, e.x, e.y);
    else SpawnPickup(IT_SCRAP, 1 + rand() % 2, e.x, e.y);
}

static void KillEnemy(Enemy& e, int points) {
    bool waveKill = e.wave != 0 && e.kind != EK_BOOM;
    if (e.kind == EK_MINE || e.kind == EK_DRONE) PlaySnd(SND_MINEEX, 0.90f);
    else if (e.kind != EK_BOOM) PlaySnd(SND_RPOP, 0.82f);
    score += points;
    DropLoot(e);
    e.kind = EK_BOOM;
    e.boom = 14;
    e.life = 0;
    e.speed = 0;
    if (waveKill) WaveMemberGone(true);
    int s = FindSprite("explo1");
    if (s >= 0) e.sprite = s;
    e.size *= 1.3f;
}

static void UpdateClosest() {
    float best = 1e30f;
    closestStar = 0;
    for (int i = 0; i < MAX_STARS; i++) {
        float dx = WrapDelta(shipX, uni[i].x);
        float dy = WrapDelta(shipY, uni[i].y);
        float d = dx * dx + dy * dy;
        if (d < best) {
            best = d;
            closestStar = i;
        }
    }
}

static bool CanDock() {
    float dx = WrapDelta(shipX, StationX(closestStar));
    float dy = WrapDelta(shipY, StationY(closestStar));
    return Len2(dx, dy) <= 7.0f * 7.0f;
}

static void Hurt(float dmg) {
    float mul = 1.0f;
    if (equip[2].id == IT_SHIELD1) mul = 0.70f;
    if (equip[2].id == IT_SHIELD2) mul = 0.45f;
    if (dmg >= 1.0f) PlaySnd(SND_PLHIT, 0.88f);
    hull -= dmg * mul;
}

static float EngineMul() {
    if (equip[0].id == IT_ENGINE1) return 1.35f;
    if (equip[0].id == IT_ENGINE2) return 1.70f;
    if (equip[0].id == IT_ENGINE3) return 2.15f;
    return 1.0f;
}

static void UpdateShip() {
    if (onSurface || inFlat) {
        velX = 0;
        velY = 0;
        return;
    }
    if (docked) {
        velX = 0;
        velY = 0;
        shipX = StationX(closestStar);
        shipY = StationY(closestStar);
        return;
    }
    float rad = shipAngle * PI / 180.0f;
    float thrust = (boostMode ? 0.034f : 0.009f) * EngineMul();
    float fwd = 0.0f;
    float back = 0.0f;
    if (keys['W'] || PadHeld(XINPUT_GAMEPAD_DPAD_UP)) fwd = 1.0f;
    if (keys['S'] || PadHeld(XINPUT_GAMEPAD_DPAD_DOWN)) back = 0.45f;
    if (padLY > fwd) fwd = padLY;
    if (padLY < 0.0f) {
        float brake = -padLY * 0.45f;
        if (brake > back) back = brake;
    }
    if (fwd > 0.0f) { velX += cosf(rad) * thrust * fwd; velY += sinf(rad) * thrust * fwd; }
    if (back > 0.0f) { velX -= cosf(rad) * thrust * back; velY -= sinf(rad) * thrust * back; }
    float turn = 0.0f;
    if (keys['A'] || PadHeld(XINPUT_GAMEPAD_DPAD_LEFT)) turn += 1.0f;
    if (keys['D'] || PadHeld(XINPUT_GAMEPAD_DPAD_RIGHT)) turn -= 1.0f;
    turn -= padLX;
    if (turn > 1.0f) turn = 1.0f;
    if (turn < -1.0f) turn = -1.0f;
    shipAngle += turn * 2.5f;
    float slide = 0.0f;
    if (keys['Q'] || PadHeld(XINPUT_GAMEPAD_LEFT_SHOULDER)) slide += 1.0f;
    if (keys['E'] || PadHeld(XINPUT_GAMEPAD_RIGHT_SHOULDER)) slide -= 1.0f;
    slide -= padRX;
    if (slide > 1.0f) slide = 1.0f;
    if (slide < -1.0f) slide = -1.0f;
    if (slide != 0.0f) {
        velX += cosf(rad + PI * 0.5f) * 0.016f * slide;
        velY += sinf(rad + PI * 0.5f) * 0.016f * slide;
    }
    if (shipAngle >= 360.0f) shipAngle -= 360.0f;
    if (shipAngle < 0.0f) shipAngle += 360.0f;
    velX /= 1.012f;
    velY /= 1.012f;
    shipX = WrapTo(shipX + velX);
    shipY = WrapTo(shipY + velY);
}

static void UpdateEnemies() {
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& e = enemies[i];
        if (!e.on) continue;
        if (e.hitWait > 0) e.hitWait--;
        if (e.kind == EK_BOOM) {
            e.boom--;
            e.spin += 8.0f;
            if (e.boom <= 0) e.on = false;
            continue;
        }
        if (e.kind != EK_ROCK && InStationZone(e.x, e.y)) {
            if (e.wave) WaveMemberGone(false);
            e.on = false;
            continue;
        }
        float dx = WrapDelta(e.x, shipX);
        float dy = WrapDelta(e.y, shipY);
        float dist2 = Len2(dx, dy);
        if (e.kind == EK_ROCK) {
            if (e.home != closestStar && dist2 > 80.0f * 80.0f) {
                e.on = false;
                continue;
            }
        } else if (dist2 > (e.wave ? 70.0f * 70.0f : 120.0f * 120.0f)) {
            if (e.wave) WaveMemberGone(false);
            e.on = false;
            continue;
        }
        float want = atan2f(dy, dx) * 180.0f / PI;
        if (e.kind == EK_DRONE) TurnToward(e.ang, want, 1.4f);
        else if (e.kind == EK_HK) TurnToward(e.ang, want, 1.6f);
        else if (e.kind == EK_BOSS) TurnToward(e.ang, want, 0.5f);
        else if (e.kind == EK_ROCK) e.spin += 1.4f;

        if (e.kind != EK_MINE) {
            float r = e.ang * PI / 180.0f;
            e.x = WrapTo(e.x + cosf(r) * e.speed);
            e.y = WrapTo(e.y + sinf(r) * e.speed);
        } else {
            e.spin += 0.6f;
        }

        if (e.cool > 0) e.cool--;
        if (!docked && e.cool == 0 && e.wave) {
            bool shoot = !(e.wave == 1 && e.power < 5);
            if (shoot) {
                float adx = WrapDelta(e.x, shipX);
                float ady = WrapDelta(e.y, shipY);
                float face = atan2f(ady, adx) * 180.0f / PI;
                float diff = face - e.ang;
                while (diff > 180) diff -= 360;
                while (diff < -180) diff += 360;
                if (fabsf(diff) < 22.0f && Len2(adx, ady) < 28.0f * 28.0f) {
                    float spd = 0.45f + e.power * 0.01f;
                    FireShot(e.x, e.y, e.ang, spd, 0, 0, true, 90, WaveDamage(e.wave, e.power));
                    e.cool = WaveCoolFor(e.wave, e.power);
                }
            }
        } else if (!docked && e.cool == 0 && (e.kind == EK_HK || e.kind == EK_BOSS)) {
            float adx = WrapDelta(e.x, shipX);
            float ady = WrapDelta(e.y, shipY);
            float face = atan2f(ady, adx) * 180.0f / PI;
            float diff = face - e.ang;
            while (diff > 180) diff -= 360;
            while (diff < -180) diff += 360;
            if (fabsf(diff) < 18.0f && Len2(adx, ady) < 26.0f * 26.0f) {
                FireShot(e.x, e.y, e.ang, e.kind == EK_BOSS ? 0.42f : 0.55f, 0, 0, true, 80, 8);
                e.cool = (e.kind == EK_BOSS) ? 120 : 90;
                if (e.kind == EK_BOSS && !e.wave && (rand() % 3) == 0) {
                    SpawnKind(EK_DRONE, e.x, e.y);
                }
            }
        }

        if (!docked && e.hitWait == 0 && dist2 < (e.size * 0.85f + 0.8f) * (e.size * 0.85f + 0.8f)) {
            if (e.kind == EK_MINE) {
                Hurt(28);
                KillEnemy(e, 0);
            } else if (e.kind == EK_DRONE) {
                Hurt(12);
                e.hitWait = 30;
                KillEnemy(e, 15);
            } else if (e.kind == EK_HK) {
                Hurt(16);
                e.hitWait = 30;
            } else if (e.kind == EK_BOSS) {
                Hurt(8);
                e.hitWait = 25;
            } else if (e.kind == EK_ROCK) {
                Hurt(6);
                PlaySnd(SND_RPOP, 0.70f);
                e.hitWait = 25;
            }
        }
    }
}

static float StationZone(int star) {
    float dx = WrapDelta(StationX(star), uni[star].x);
    float dy = WrapDelta(StationY(star), uni[star].y);
    float sunRadius = uni[star].size * 1.1f;
    float reach = sqrtf(dx * dx + dy * dy) + sunRadius + 22.0f;
    if (reach < 48.0f) reach = 48.0f;
    return reach;
}

static void MaintainRocks() {
    int star = closestStar;
    float zone = StationZone(star);
    float sx = StationX(star);
    float sy = StationY(star);
    int have = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& e = enemies[i];
        if (!e.on || e.kind != EK_ROCK || e.home != star) continue;
        if (have >= 8) {
            e.on = false;
            continue;
        }
        float dx = WrapDelta(sx, e.x);
        float dy = WrapDelta(sy, e.y);
        float d2 = Len2(dx, dy);
        if (d2 > zone * zone) {
            float d = sqrtf(d2);
            if (d < 0.001f) d = 1.0f;
            float keep = zone * 0.92f;
            e.x = WrapTo(sx + dx / d * keep);
            e.y = WrapTo(sy + dy / d * keep);
        }
        have++;
    }
    const int want = 8;
    int guard = 0;
    while (have < want && guard < 6) {
        guard++;
        if (CountKind(EK_ROCK) >= KindCap(EK_ROCK)) break;
        int slot = FreeEnemy();
        if (slot < 0) break;
        float ang = (rand() % 360) * PI / 180.0f;
        float dist = (rand() % 1000) / 1000.0f * zone;
        SetupEnemy(enemies[slot], EK_ROCK, sx + cosf(ang) * dist, sy + sinf(ang) * dist);
        enemies[slot].home = star;
        enemies[slot].speed = 0.008f + (rand() % 4) * 0.003f;
        have++;
    }
}

static unsigned MixU(unsigned a) {
    a *= 16777619u;
    a ^= a >> 13;
    return a;
}

static int StationRace(int star) {
    return (int)(MixU((unsigned)star * 17u + 3u) % 8u);
}

static void RaceRgb(int race, float& r, float& g, float& b) {
    static const float c[8][3] = {
        {0.78f, 0.72f, 0.62f},
        {0.62f, 0.70f, 0.82f},
        {0.42f, 0.74f, 0.46f},
        {0.70f, 0.70f, 0.74f},
        {0.62f, 0.64f, 0.28f},
        {0.40f, 0.62f, 0.30f},
        {0.78f, 0.42f, 0.24f},
        {0.72f, 0.66f, 0.58f}
    };
    if (race < 0 || race > 7) race = 0;
    r = c[race][0];
    g = c[race][1];
    b = c[race][2];
}

static int StationEcon(int star) {
    return (int)(MixU((unsigned)star * 41u + 9u) % 6u);
}

static const char* ItemName(int id) {
    if (id >= 1 && id <= TRADE_N) return GOOD_NAME[id - 1];
    if (id == IT_ENGINE1) return "Engine Mk1";
    if (id == IT_ENGINE2) return "Engine Mk2";
    if (id == IT_ENGINE3) return "Engine Mk3";
    if (id == IT_CARGO1) return "Cargo Mk1";
    if (id == IT_CARGO2) return "Cargo Mk2";
    if (id == IT_SHIELD1) return "Shield Mk1";
    if (id == IT_SHIELD2) return "Shield Mk2";
    if (id == IT_MINER) return "Miner";
    if (id == IT_DIRT) return "Dirt";
    if (id == IT_WOOD) return "Wood";
    if (id == IT_STONE) return "Stone";
    if (id == IT_SAND) return "Sand";
    if (id == IT_ICE) return "Ice";
    return "Item";
}

static bool IsBlock(int id) {
    return id == IT_DIRT || id == IT_WOOD || id == IT_STONE || id == IT_SAND || id == IT_ICE
        || id == IT_ORE || id == IT_CRYSTAL || id == IT_SCRAP || id == IT_FUEL;
}

static int StackMax(int id) {
    if (id >= 20) return 1;
    int extra = 0;
    if (equip[1].id == IT_CARGO1) extra = 32;
    if (equip[1].id == IT_CARGO2) extra = 64;
    return 64 + extra;
}

static int EquipKind(int id) {
    if (id >= IT_ENGINE1 && id <= IT_ENGINE3) return 0;
    if (id == IT_CARGO1 || id == IT_CARGO2) return 1;
    if (id == IT_SHIELD1 || id == IT_SHIELD2) return 2;
    if (id == IT_MINER) return 3;
    return -1;
}

static int AddItem(int id, int n) {
    if (id <= 0 || n <= 0) return 0;
    int left = n;
    for (int pass = 0; pass < 2 && left > 0; pass++) {
        for (int i = 0; i < INV_N && left > 0; i++) {
            if (pass == 0 && inv[i].id == id && inv[i].n < StackMax(id)) {
                int room = StackMax(id) - inv[i].n;
                int mv = left < room ? left : room;
                inv[i].n += mv;
                left -= mv;
            } else if (pass == 1 && inv[i].id == 0) {
                int mv = left < StackMax(id) ? left : StackMax(id);
                inv[i].id = id;
                inv[i].n = mv;
                left -= mv;
            }
        }
    }
    return n - left;
}

static int CountItem(int id) {
    int n = 0;
    for (int i = 0; i < INV_N; i++) if (inv[i].id == id) n += inv[i].n;
    return n;
}

static int TakeAll(int id) {
    int n = 0;
    for (int i = 0; i < INV_N; i++) {
        if (inv[i].id != id) continue;
        n += inv[i].n;
        inv[i].id = 0;
        inv[i].n = 0;
    }
    return n;
}

static void ClickStack(Stack& slot, bool right, bool equipOnly) {
    if (equipOnly && cursorN > 0 && EquipKind(cursorId) < 0) return;
    if (right) {
        if (cursorN > 0) {
            if (equipOnly && slot.id != 0 && slot.id != cursorId) return;
            if (slot.id == 0 || slot.id == cursorId) {
                if (slot.n < StackMax(cursorId)) {
                    slot.id = cursorId;
                    slot.n++;
                    cursorN--;
                    if (cursorN <= 0) { cursorId = 0; cursorN = 0; }
                }
            }
        } else if (slot.n > 0) {
            int take = (slot.n + 1) / 2;
            cursorId = slot.id;
            cursorN = take;
            slot.n -= take;
            if (slot.n <= 0) { slot.id = 0; slot.n = 0; }
        }
        return;
    }
    if (cursorN <= 0) {
        cursorId = slot.id;
        cursorN = slot.n;
        slot.id = 0;
        slot.n = 0;
        return;
    }
    if (equipOnly && EquipKind(cursorId) < 0) return;
    if (slot.id == 0) {
        int mv = cursorN < StackMax(cursorId) ? cursorN : StackMax(cursorId);
        if (equipOnly) mv = 1;
        slot.id = cursorId;
        slot.n = mv;
        cursorN -= mv;
        if (cursorN <= 0) { cursorId = 0; cursorN = 0; }
        return;
    }
    if (slot.id == cursorId && slot.n < StackMax(slot.id)) {
        int room = StackMax(slot.id) - slot.n;
        int mv = cursorN < room ? cursorN : room;
        slot.n += mv;
        cursorN -= mv;
        if (cursorN <= 0) { cursorId = 0; cursorN = 0; }
        return;
    }
    if (equipOnly && cursorN != 1) return;
    int id = slot.id, n = slot.n;
    if (equipOnly && EquipKind(id) < 0) return;
    slot.id = cursorId;
    slot.n = equipOnly ? 1 : cursorN;
    cursorId = id;
    cursorN = n;
    if (cursorN <= 0) { cursorId = 0; cursorN = 0; }
}

static int StationPrice(int star, int good) {
    static const int base[11] = {5, 9, 16, 12, 14, 18, 8, 6, 7, 20, 22};
    if (good < 0 || good >= TRADE_N) return 1;
    int swing = (int)(MixU((unsigned)star * 13u + (unsigned)good * 29u) % 11u) - 5;
    int econ = StationEcon(star);
    int bias = 0;
    if (econ == 0 && (good == 7 || good == 8)) bias = -3;
    if (econ == 0 && good == 9) bias = 6;
    if (econ == 1 && good == 9) bias = -4;
    if (econ == 1 && good == 7) bias = 5;
    if (econ == 2 && (good == 0 || good == 5)) bias = -3;
    if (econ == 2 && good == 10) bias = 6;
    if (econ == 3 && good == 2) bias = -4;
    if (econ == 3 && good == 0) bias = 5;
    if (econ == 4 && good == 4) bias = -4;
    if (econ == 4 && good == 1) bias = 4;
    int price = base[good] + swing + bias;
    if (price < 2) price = 2;
    return price;
}

static int BuyPrice(int star, int good) {
    return StationPrice(star, good) + 3;
}

static int GunCost() {
    return gunLevel * 70;
}

static int TorpCost() {
    return (torpLevel + 1) * 90;
}

static int RCost() {
    return (rLevel + 1) * 110;
}

static const char* RNextName() {
    if (rLevel <= 0) return "side bits";
    if (rLevel == 1) return "wide fan";
    return "force pod";
}

static void EnterDock() {
    docked = true;
    dockAsk = 0;
    dockSel = 0;
    if (waveOn) EndWave();
    hull = 100;
    velX = 0;
    velY = 0;
    shipX = StationX(closestStar);
    shipY = StationY(closestStar);
    invOpen = false;
    inFlat = false;
    onSurface = false;
    sprintf(dockNote, "Hull restored. Prices change at each station.");
}

static void RecallToStation() {
    UpdateClosest();
    float keepHull = hull;
    EnterDock();
    hull = keepHull;
    if (hull < 1) hull = 1;
    mapMode = false;
    sprintf(dockNote, "Recalled to station %d. Hull left as it was.", closestStar + 1);
}

static void LeaveDock() {
    docked = false;
    dockAsk = 0;
    inFlat = false;
    invOpen = false;
}

static bool Pay(int cost, const char* what) {
    if (credits < cost) {
        sprintf(dockNote, "Need %d cr for %s", cost, what);
        return false;
    }
    credits -= cost;
    return true;
}

static void SellStack(int id, int qty) {
    if (id < 1 || id > TRADE_N || qty <= 0) return;
    int price = StationPrice(closestStar, id - 1);
    credits += qty * price;
    sprintf(dockNote, "Sold %d %s for %d cr", qty, ItemName(id), qty * price);
}

static void SellAllCargo() {
    int total = 0;
    int piles = 0;
    for (int g = 0; g < TRADE_N; g++) {
        int qty = TakeAll(g + 1);
        if (qty <= 0) continue;
        total += qty * StationPrice(closestStar, g);
        piles++;
    }
    if (piles == 0) {
        sprintf(dockNote, "Nothing to sell");
        return;
    }
    credits += total;
    sprintf(dockNote, "Sold the hold for %d cr", total);
}

static void BuyOne(int good) {
    if (good < 0 || good >= TRADE_N) return;
    int cost = BuyPrice(closestStar, good);
    if (credits < cost) {
        sprintf(dockNote, "Need %d cr for %s", cost, GOOD_NAME[good]);
        return;
    }
    if (AddItem(good + 1, 1) <= 0) {
        sprintf(dockNote, "Inventory is full");
        return;
    }
    credits -= cost;
    sprintf(dockNote, "Bought 1 %s for %d cr", GOOD_NAME[good], cost);
}

static void ClearInventory() {
    memset(inv, 0, sizeof(inv));
    memset(equip, 0, sizeof(equip));
    memset(craft, 0, sizeof(craft));
    memset(flats, 0, sizeof(flats));
    flatCount = 0;
    cursorId = 0;
    cursorN = 0;
    playerShip = 0;
    onSurface = false;
    inFlat = false;
    invOpen = false;
    landStar = 0;
    landP = 0;
    surfX = (float)(SURF_N / 2) + 4.5f;
    surfY = surfX;
    faceDx = -1;
    faceDy = -1;
    surfReady = false;
    surfEditN = 0;
}

static void StashCursor() {
    if (cursorId <= 0 || cursorN <= 0) {
        cursorId = 0;
        cursorN = 0;
        return;
    }
    int put = AddItem(cursorId, cursorN);
    cursorN -= put;
    if (cursorN <= 0) {
        cursorId = 0;
        cursorN = 0;
    }
}

static Flat* FindFlat(int star) {
    for (int i = 0; i < flatCount; i++) {
        if (flats[i].star == star) return &flats[i];
    }
    return NULL;
}

static Flat* EnsureFlat(int star, int tier) {
    Flat* f = FindFlat(star);
    if (f) {
        if (tier > f->tier) f->tier = tier;
        return f;
    }
    if (flatCount >= FLAT_MAX) return NULL;
    Flat& n = flats[flatCount++];
    memset(&n, 0, sizeof(n));
    n.star = star;
    n.tier = tier < 1 ? 1 : tier;
    if (n.tier > 4) n.tier = 4;
    return &n;
}

static int ShowCount(const Flat& f) {
    int n = f.tier * 4;
    if (n < 4) n = 4;
    if (n > SHOW_N) n = SHOW_N;
    return n;
}

static int OtherRace(int star) {
    int local = StationRace(star);
    int jump = 1 + (int)(MixU((unsigned)star * 7u + 11u) % 7u);
    return (local + jump) % 8;
}

static void ExpandFlat() {
    Flat* f = FindFlat(closestStar);
    if (!f) {
        sprintf(dockNote, "Buy a flat first.");
        return;
    }
    if (f->tier >= 4) {
        sprintf(dockNote, "The flat is as big as it gets.");
        return;
    }
    int cost = 400 + f->tier * 250;
    if (!Pay(cost, "more room")) return;
    f->tier++;
    sprintf(dockNote, "Expanded the flat. More stands are out.");
}

static void ApplyDockYes() {
    if (dockAsk == 1) {
        int cost = GunCost();
        if (gunLevel < 5 && Pay(cost, "guns")) {
            gunLevel++;
            sprintf(dockNote, "Guns now %d", gunLevel);
        } else if (gunLevel >= 5) {
            sprintf(dockNote, "Guns are already max");
        }
    } else if (dockAsk == 2) {
        if (gunLevel > 1) {
            gunLevel--;
            score += 80;
            sprintf(dockNote, "Sold a gun. +80 points");
        }
    } else if (dockAsk == 3) {
        int cost = TorpCost();
        if (torpLevel < 3 && Pay(cost, "torpedoes")) {
            torpLevel++;
            ammo += 4;
            if (ammo > 40) ammo = 40;
            sprintf(dockNote, "Torpedoes now %d. Ammo topped up.", torpLevel);
        } else if (torpLevel >= 3) {
            sprintf(dockNote, "Torpedoes are already max");
        }
    } else if (dockAsk == 4) {
        int cost = RCost();
        if (rLevel < 3 && Pay(cost, "the R-weapon")) {
            rLevel++;
            sprintf(dockNote, "R-weapon %d fitted", rLevel);
        } else if (rLevel >= 3) {
            sprintf(dockNote, "R-weapon is already max");
        }
    } else if (dockAsk == 5) {
        if (playerShip != 0) sprintf(dockNote, "Sell your ship first.");
        else if (pendingRace >= 0 && pendingRace < 8 && Pay(RACE_PRICE[pendingRace], RACE_NAME[pendingRace])) {
            playerShip = pendingRace + 1;
            sprintf(dockNote, "The %s ship is yours.", RACE_NAME[pendingRace]);
        }
    } else if (dockAsk == 6) {
        if (playerShip >= 1 && playerShip <= 8) {
            int refund = RACE_PRICE[playerShip - 1] / 2;
            credits += refund;
            playerShip = 0;
            sprintf(dockNote, "Sold it for %d cr. Starter ship fitted.", refund);
        }
    } else if (dockAsk == 7) {
        if (FindFlat(closestStar)) {
            inFlat = true;
            sprintf(dockNote, "Home. Drag items onto the stands. Craft on the table.");
        } else if (flatCount >= FLAT_MAX) {
            sprintf(dockNote, "You own too many flats.");
        } else if (Pay(600, "a flat")) {
            Flat* n = EnsureFlat(closestStar, 1);
            if (!n) {
                credits += 600;
                sprintf(dockNote, "You own too many flats.");
            } else {
                inFlat = true;
                sprintf(dockNote, "Bought a flat for 600 cr. Esc returns to the dock.");
            }
        }
    }
    dockAsk = 0;
}

static bool SaveGame();

static void ActivateDockItem() {
    if (dockSel == 0) {
        LeaveDock();
        return;
    }
    if (dockSel == 1) {
        if (gunLevel >= 5) sprintf(dockNote, "Guns are already max");
        else if (credits < GunCost()) sprintf(dockNote, "Need %d cr", GunCost());
        else dockAsk = 1;
        return;
    }
    if (dockSel == 2) {
        if (torpLevel >= 3) sprintf(dockNote, "Torpedoes are already max");
        else if (credits < TorpCost()) sprintf(dockNote, "Need %d cr", TorpCost());
        else dockAsk = 3;
        return;
    }
    if (dockSel == 3) {
        if (rLevel >= 3) sprintf(dockNote, "R-weapon is already max");
        else if (credits < RCost()) sprintf(dockNote, "Need %d cr", RCost());
        else dockAsk = 4;
        return;
    }
    if (dockSel == 4) {
        if (ammo >= 40) sprintf(dockNote, "Ammo is full");
        else if (Pay(8, "ammo")) {
            ammo += 4;
            if (ammo > 40) ammo = 40;
            sprintf(dockNote, "Bought 4 torpedo ammo");
        }
        return;
    }
    if (dockSel == 5) {
        if (gunLevel <= 1) sprintf(dockNote, "Only one gun left");
        else dockAsk = 2;
        return;
    }
    if (dockSel == 6) {
        SellAllCargo();
        return;
    }
    if (dockSel == 7) {
        if (SaveGame()) sprintf(dockNote, "Saved. Seed %d.", worldSeed);
        else sprintf(dockNote, "Could not write the save.");
        return;
    }
    if (dockSel == 8) {
        int race = StationRace(closestStar);
        if (playerShip != 0) sprintf(dockNote, "Sell your ship first.");
        else if (credits < RACE_PRICE[race]) sprintf(dockNote, "Need %d cr", RACE_PRICE[race]);
        else { pendingRace = race; dockAsk = 5; }
        return;
    }
    if (dockSel == 9) {
        if (playerShip >= 1 && playerShip <= 8) {
            dockAsk = 6;
            return;
        }
        int race = OtherRace(closestStar);
        if (credits < RACE_PRICE[race]) sprintf(dockNote, "Need %d cr", RACE_PRICE[race]);
        else { pendingRace = race; dockAsk = 5; }
        return;
    }
    if (dockSel == 10) {
        if (FindFlat(closestStar)) {
            inFlat = true;
            sprintf(dockNote, "Home. Drag items onto the stands. Craft on the table.");
            return;
        }
        if (credits < 600) sprintf(dockNote, "Need 600 cr for a flat");
        else dockAsk = 7;
        return;
    }
}

static void HandleDockKey(WPARAM key) {
    if (dockAsk) {
        if (key == VK_LEFT || key == 'Y' || key == VK_RETURN) ApplyDockYes();
        else if (key == VK_RIGHT || key == 'N' || key == VK_ESCAPE) {
            dockAsk = 0;
            sprintf(dockNote, "Cancelled");
        }
        return;
    }
    if (key == VK_UP) dockSel = (dockSel + DOCK_ROWS - 1) % DOCK_ROWS;
    else if (key == VK_DOWN) dockSel = (dockSel + 1) % DOCK_ROWS;
    else if (key == VK_RETURN) ActivateDockItem();
}

static void FirePlayerGuns() {
    int n = gunLevel;
    if (n < 1) n = 1;
    if (n > 5) n = 5;
    float step = 8.0f;
    float start = -step * (n - 1) * 0.5f;
    float face = shipAngle * PI / 180.0f;
    float fx = cosf(face);
    float fy = sinf(face);
    for (int i = 0; i < n; i++) {
        float ang = shipAngle + start + step * (float)i;
        float r = ang * PI / 180.0f;
        FireShot(shipX + cosf(r) * 1.15f, shipY + sinf(r) * 1.15f, ang, 1.25f, velX, velY, false, 48, 1);
    }
    if (rLevel >= 1) {
        float side = face + PI * 0.5f;
        for (int s = -1; s <= 1; s += 2) {
            float ox = cosf(side) * 0.7f * (float)s;
            float oy = sinf(side) * 0.7f * (float)s;
            FireShot(shipX + ox + fx * 1.05f, shipY + oy + fy * 1.05f, shipAngle, 1.2f, velX, velY, false, 48, 1);
        }
    }
    if (rLevel >= 2) {
        FireShot(shipX + fx * 1.15f, shipY + fy * 1.15f, shipAngle + 16.0f, 1.15f, velX, velY, false, 46, 1);
        FireShot(shipX + fx * 1.15f, shipY + fy * 1.15f, shipAngle - 16.0f, 1.15f, velX, velY, false, 46, 1);
    }
    if (rLevel >= 3) {
        FireShot(shipX + fx * 2.15f, shipY + fy * 2.15f, shipAngle, 1.35f, velX, velY, false, 56, 2);
    }
    PlaySnd(SND_BPIP2, 0.80f);
}

static void FireTorpedo() {
    if (docked) return;
    if (torpLevel < 1) {
        sprintf(lootNote, "Buy torpedoes at a station");
        lootMsg = 80;
        return;
    }
    if (ammo <= 0) {
        sprintf(lootNote, "No torpedo ammo");
        lootMsg = 80;
        return;
    }
    if (torpWait > 0) return;
    int volley = (torpLevel >= 3) ? 2 : 1;
    if (volley > ammo) volley = ammo;
    float face = shipAngle * PI / 180.0f;
    float side = face + PI * 0.5f;
    int dmg = 2 + torpLevel;
    for (int i = 0; i < volley; i++) {
        float off = (volley == 2) ? (i == 0 ? -0.4f : 0.4f) : 0.0f;
        FireShot(
            shipX + cosf(face) * 1.3f + cosf(side) * off,
            shipY + sinf(face) * 1.3f + sinf(side) * off,
            shipAngle, 0.7f, velX, velY, false, 100, dmg);
        ammo--;
    }
    torpWait = 34;
    PlaySnd(SND_RPOP, 0.75f);
}

static void UpdateShots() {
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot& s = shots[i];
        if (!s.on) continue;
        s.x = WrapTo(s.x + s.vx);
        s.y = WrapTo(s.y + s.vy);
        s.life--;
        if (s.life <= 0) { s.on = false; continue; }
        if (s.hostile && InStationZone(s.x, s.y)) {
            s.on = false;
            continue;
        }
        if (s.hostile && !docked) {
            float dx = WrapDelta(s.x, shipX);
            float dy = WrapDelta(s.y, shipY);
            if (Len2(dx, dy) < 1.05f * 1.05f) {
                Hurt((float)(s.dmg > 0 ? s.dmg : 1));
                s.on = false;
            }
            continue;
        }
        if (s.hostile) continue;
        for (int n = 0; n < MAX_ENEMIES; n++) {
            Enemy& e = enemies[n];
            if (!e.on || e.kind == EK_BOOM) continue;
            float dx = WrapDelta(s.x, e.x);
            float dy = WrapDelta(s.y, e.y);
            float hit = e.size * 0.9f + (s.dmg >= 3 ? 0.55f : 0.38f);
            if (Len2(dx, dy) <= hit * hit) {
                s.on = false;
                e.life -= s.dmg > 0 ? s.dmg : 1;
                if (e.life <= 0) {
                    int pts = 10;
                    if (e.wave == 1) pts = 12;
                    else if (e.wave == 2) pts = 28;
                    else if (e.wave >= 3) pts = 70;
                    else if (e.kind == EK_DRONE) pts = 15;
                    else if (e.kind == EK_HK) pts = 30;
                    else if (e.kind == EK_BOSS) pts = 100;
                    else if (e.kind == EK_TRADER) pts = 20;
                    else if (e.kind == EK_MINE) pts = 10;
                    else if (e.kind == EK_ROCK) pts = 5;
                    KillEnemy(e, pts);
                } else {
                    PlaySnd(SND_HKHIT, 0.80f);
                }
                break;
            }
        }
    }
}

static void InitDust();
static void CollectBgStars();

static int PickArtIndex(const char* const* names, int n, int minSide) {
    int found[32];
    int c = 0;
    int limit = n < 32 ? n : 32;
    for (int i = 0; i < limit; i++) {
        int s = FindSprite(names[i]);
        if (s < 0) continue;
        if (sprites[s].w < minSide || sprites[s].h < minSide) continue;
        found[c++] = i;
    }
    if (c == 0) return -1;
    return found[rand() % c];
}

static float RandCoord() {
    unsigned a = (unsigned)rand() & 0x7fffu;
    unsigned b = (unsigned)rand() & 0x7fffu;
    unsigned r = (a << 15) | b;
    return (float)(r % (unsigned)UNISCALE);
}

static void InitUniverse() {
    for (int i = 0; i < MAX_STARS; i++) {
        uni[i].x = RandCoord();
        uni[i].y = RandCoord();
        stationNo[i] = 1 + rand() % 20;
        uni[i].size = 4.5f + (rand() % 40) * 0.1f;
        uni[i].planets = 1 + rand() % MAX_PLANETS;
        int sun = PickArtIndex(SUN_ART, 9, 32);
        uni[i].sunLook = (sun >= 0) ? FindSprite(SUN_ART[sun]) : -1;
        for (int p = 0; p < MAX_PLANETS; p++) uni[i].pk[p] = -1;
        for (int p = 0; p < uni[i].planets; p++) {
            uni[i].pa[p] = (float)(rand() % 360);
            uni[i].por[p] = uni[i].size + 8.0f + p * 7.0f + (rand() % 5);
            uni[i].ps[p] = 2.2f + (rand() % 5) * 0.45f;
            uni[i].spd[p] = 0.12f + (rand() % 8) * 0.03f;
            int pk = PickArtIndex(PLANET_ART, PLANET_N, 32);
            uni[i].pk[p] = pk;
            uni[i].look[p] = (pk >= 0) ? FindSprite(PLANET_ART[pk]) : -1;
        }
    }
    shipX = StationX(0);
    shipY = StationY(0);
    closestStar = 0;
    docked = true;
    hull = 100;
    InitDust();
    CollectBgStars();
}

static void InitDust() {
    for (int i = 0; i < DUST_COUNT; i++) {
        dust[i].u = (rand() % 10000) / 10000.0f;
        dust[i].v = (rand() % 10000) / 10000.0f;
        dust[i].depth = (rand() % 1000) / 1000.0f;
        dust[i].bright = 0.45f + (rand() % 55) / 100.0f;
        dust[i].tint = (rand() % 100) / 100.0f;
        dust[i].size = (rand() % 8 == 0) ? 2.2f : 1.0f;
    }
}

static float Frac01(float v) {
    return v - floorf(v);
}

static void CollectBgStars() {
    bgStarCount = 0;
    for (int i = 0; i < 15 && bgStarCount < 16; i++) {
        int s = FindSprite(BG_STAR_ART[i]);
        if (s >= 0) bgStars[bgStarCount++] = s;
    }
}

// Same slots as the Android starfield: one distant picture on one star point.
static int GalaxyOnStar(int i) {
    if (i == 69) return FindSprite("g1");
    if (i == 13) return FindSprite("g2");
    if (i == 4) return FindSprite("g3");
    if (i == 7) return FindSprite("g4");
    if (i == 2) return FindSprite("bh1");
    if (i == 17) return FindSprite("gqs1");
    return -1;
}

// One picture pixel stays one screen pixel, in flight and on the map.
static float WorldPerPixel(float half) {
    int sh = screenH > 0 ? screenH : 1;
    return (2.0f * half) / (float)sh;
}

static float SnapPx(float v, float u) {
    return floorf(v / u + 0.5f) * u;
}

static void DrawStarfield(float half, float aspect) {
    float spanX = half * aspect * 2.0f;
    float spanY = half * 2.0f;
    float u = WorldPerPixel(half);
    if (bgStarCount <= 0) {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.8f, 0.8f, 0.85f);
        glBegin(GL_QUADS);
    }
    for (int i = 0; i < DUST_COUNT; i++) {
        float slide = 0.0012f + dust[i].depth * 0.0065f;
        float pu = Frac01(dust[i].u - shipX * slide);
        float pv = Frac01(dust[i].v - shipY * slide);
        float x = SnapPx((pu - 0.5f) * spanX, u);
        float y = SnapPx((pv - 0.5f) * spanY, u);
        int gal = GalaxyOnStar(i);
        if (gal >= 0 && bgStarCount > 0) {
            DrawSprite(gal, x, y, sprites[gal].w * u, sprites[gal].h * u, 0);
            continue;
        }
        float s = 2.0f * u;
        if (bgStarCount > 0) {
            int st = bgStars[i % bgStarCount];
            DrawSprite(st, x, y, sprites[st].w * u, sprites[st].h * u, 0);
        } else {
            glVertex2f(x - s, y - s);
            glVertex2f(x + s, y - s);
            glVertex2f(x + s, y + s);
            glVertex2f(x - s, y + s);
        }
    }
    if (bgStarCount <= 0) glEnd();

    // a47 drifts up-left on its own, and still slides with the other background stars.
    roamU = Frac01(roamU - 0.0016f);
    roamV = Frac01(roamV + 0.0016f);
    int roam = FindSprite("a47");
    if (roam >= 0) {
        float pu = Frac01(roamU - shipX * 0.0022f);
        float pv = Frac01(roamV - shipY * 0.0022f);
        float x = SnapPx((pu - 0.5f) * spanX, u);
        float y = SnapPx((pv - 0.5f) * spanY, u);
        DrawSprite(roam, x, y, sprites[roam].w * u, sprites[roam].h * u, 45.0f);
    }
}

static float SpriteFacing(const Enemy& e) {
    if (e.kind == EK_ROCK || e.kind == EK_MINE || e.kind == EK_BOOM) return e.spin;
    if (e.wave || e.kind == EK_DRONE) return e.ang + 90.0f;
    return e.ang - 90.0f;
}

static void TakePickup(Pickup& p) {
    if (p.good == GD_HEALTH) {
        int before = (int)hull;
        hull += (float)p.qty;
        if (hull > 100) hull = 100;
        sprintf(lootNote, "Health +%d", (int)hull - before);
        lootMsg = 120;
        p.on = false;
        return;
    }
    if (p.good == GD_AMMO) {
        int room = 40 - ammo;
        if (room <= 0) {
            sprintf(lootNote, "Ammo is full");
            lootMsg = 80;
            return;
        }
        int take = p.qty < room ? p.qty : room;
        ammo += take;
        p.qty -= take;
        sprintf(lootNote, "Torpedo ammo +%d", take);
        lootMsg = 120;
        if (p.qty <= 0) p.on = false;
        return;
    }
    if (p.good <= 0 || p.good > 40) {
        p.on = false;
        return;
    }
    int got = AddItem(p.good, p.qty);
    if (got <= 0) {
        sprintf(lootNote, "Inventory is full");
        lootMsg = 90;
        return;
    }
    p.qty -= got;
    sprintf(lootNote, "+%d %s", got, ItemName(p.good));
    lootMsg = 120;
    if (p.qty <= 0) p.on = false;
}

static void UpdatePickups() {
    for (int i = 0; i < MAX_PICKUPS; i++) {
        Pickup& p = pickups[i];
        if (!p.on) continue;
        p.life--;
        if (p.life <= 0) {
            p.on = false;
            continue;
        }
        float dx = WrapDelta(p.x, shipX);
        float dy = WrapDelta(p.y, shipY);
        if (dx * dx + dy * dy > 90.0f * 90.0f) {
            p.on = false;
            continue;
        }
        if (!docked && dx * dx + dy * dy < 1.45f * 1.45f) TakePickup(p);
    }
    if (lootMsg > 0) lootMsg--;
}

static int ItemSprite(int id) {
    const char* name = 0;
    if (id == IT_ORE) name = "iso_ore";
    else if (id == IT_SCRAP) name = "iso_scrap";
    else if (id == IT_PARTS) name = "iso_parts";
    else if (id == IT_CARGO) name = "iso_cargo";
    else if (id == IT_ALLOY) name = "iso_alloy";
    else if (id == IT_CRYSTAL) name = "iso_crystal";
    else if (id == IT_FUEL) name = "iso_fuel";
    else if (id == IT_FOOD) name = "iso_food";
    else if (id == IT_TEXTILE) name = "iso_textile";
    else if (id == IT_MACHINE) name = "iso_machine";
    else if (id == IT_LUXURY) name = "iso_luxury";
    else if (id == IT_ENGINE1) name = "iso_eng1";
    else if (id == IT_ENGINE2) name = "iso_eng2";
    else if (id == IT_ENGINE3) name = "iso_eng3";
    else if (id == IT_CARGO1) name = "iso_bay1";
    else if (id == IT_CARGO2) name = "iso_bay2";
    else if (id == IT_SHIELD1) name = "iso_sh1";
    else if (id == IT_SHIELD2) name = "iso_sh2";
    else if (id == IT_MINER) name = "iso_miner";
    else if (id == IT_DIRT) name = "iso_dirt";
    else if (id == IT_WOOD) name = "iso_wood";
    else if (id == IT_STONE) name = "iso_stone";
    else if (id == IT_SAND) name = "iso_sand";
    else if (id == IT_ICE) name = "iso_ice";
    else if (id == GD_HEALTH) name = "iso_med";
    if (!name) return -1;
    return FindSprite(name);
}

static void DrawPickups() {
    for (int i = 0; i < MAX_PICKUPS; i++) {
        Pickup& p = pickups[i];
        if (!p.on) continue;
        if (p.life < 90 && ((p.life / 6) & 1)) continue;
        float x = shipX + WrapDelta(shipX, p.x);
        float y = shipY + WrapDelta(shipY, p.y);
        int art = ItemSprite(p.good);
        if (art >= 0 && sprites[art].w > 0) {
            float aspect = (float)sprites[art].h / (float)sprites[art].w;
            float w = 0.95f;
            DrawSprite(art, x, y, w, w * aspect, 0);
            continue;
        }
        if (p.good == GD_AMMO) {
            int bull = FindSprite("bull");
            if (bull >= 0) {
                DrawSprite(bull, x, y, 0.5f, 0.5f, 0);
                continue;
            }
        }
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        if (p.good == IT_SCRAP) glColor3f(0.72f, 0.74f, 0.78f);
        else if (p.good == IT_PARTS) glColor3f(0.3f, 0.85f, 1.0f);
        else if (p.good == IT_CARGO) glColor3f(0.4f, 0.9f, 0.45f);
        else if (p.good == IT_CRYSTAL) glColor3f(0.7f, 0.45f, 0.95f);
        else if (p.good == IT_FUEL) glColor3f(0.95f, 0.55f, 0.15f);
        else if (p.good == GD_HEALTH) glColor3f(0.4f, 1.0f, 0.55f);
        else if (p.good >= 20) glColor3f(0.45f, 0.7f, 1.0f);
        else glColor3f(0.95f, 0.78f, 0.2f);
        float s = 0.38f;
        glBegin(GL_QUADS);
        glVertex2f(x - s, y - s);
        glVertex2f(x + s, y - s);
        glVertex2f(x + s, y + s);
        glVertex2f(x - s, y + s);
        glEnd();
    }
}

static void DrawWorld(float half) {
    float cull = mapMode ? half : 80.0f;
    int stationArt = FindSprite("sstation");

    for (int i = 0; i < MAX_STARS; i++) {
        float sx = shipX + WrapDelta(shipX, uni[i].x);
        float sy = shipY + WrapDelta(shipY, uni[i].y);
        if (fabsf(sx - shipX) > cull || fabsf(sy - shipY) > cull) continue;
        float sunSize = mapMode ? 36.0f * (MAP_HALF / 1600.0f) : uni[i].size * 2.2f;
        if (uni[i].sunLook >= 0) DrawSprite(uni[i].sunLook, sx, sy, sunSize, sunSize, 0);
        else {
            glDisable(GL_TEXTURE_2D);
            glColor3f(1.0f, 0.85f, 0.3f);
            glBegin(GL_TRIANGLE_FAN);
            glVertex2f(sx, sy);
            for (int k = 0; k <= 16; k++) {
                float a = k * 2.0f * PI / 16.0f;
                glVertex2f(sx + cosf(a) * sunSize * 0.5f, sy + sinf(a) * sunSize * 0.5f);
            }
            glEnd();
        }
        if (!mapMode) {
            for (int p = 0; p < uni[i].planets; p++) {
                uni[i].pa[p] += uni[i].spd[p];
                float r = uni[i].pa[p] * PI / 180.0f;
                float px = sx + cosf(r) * uni[i].por[p];
                float py = sy + sinf(r) * uni[i].por[p];
                if (uni[i].look[p] >= 0) {
                    float psz = uni[i].ps[p] * 2.2f;
                    DrawSprite(uni[i].look[p], px, py, psz, psz, uni[i].pa[p] * 0.15f);
                }
            }
        }
        float stx = shipX + WrapDelta(shipX, StationX(i));
        float sty = shipY + WrapDelta(shipY, StationY(i));
        float stSize = mapMode ? 22.0f * (MAP_HALF / 1600.0f) : 1.9f;
        if (stationArt >= 0) DrawSprite(stationArt, stx, sty, stSize, stSize, 0);
        if (i == closestStar) {
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.2f, 0.9f, 1.0f);
            glBegin(GL_LINE_LOOP);
            float rad = mapMode ? 28.0f * (MAP_HALF / 1600.0f) : 3.4f;
            for (int k = 0; k < 20; k++) {
                float a = k * 2.0f * PI / 20.0f;
                glVertex2f(stx + cosf(a) * rad, sty + sinf(a) * rad);
            }
            glEnd();
        }
        char num[8];
        int rank = StationNo(i);
        sprintf(num, "%d", rank);
        float rr, gg, bb;
        RaceRgb(StationRace(i), rr, gg, bb);
        glDisable(GL_TEXTURE_2D);
        glColor3f(rr, gg, bb);
        glRasterPos2f(stx, sty);
        GlPrint(num);
    }

    int laser = FindSprite("lazred");
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (!shots[i].on) continue;
        float x = shipX + WrapDelta(shipX, shots[i].x);
        float y = shipY + WrapDelta(shipY, shots[i].y);
        float ang = atan2f(shots[i].vy, shots[i].vx) * 180.0f / PI - 90.0f;
        if (!mapMode && shots[i].dmg >= 3) {
            int bull = FindSprite("bull");
            if (bull >= 0) DrawSprite(bull, x, y, 0.62f, 0.62f, ang);
            else {
                glDisable(GL_TEXTURE_2D);
                glColor3f(1.0f, 0.55f, 0.15f);
                glBegin(GL_QUADS);
                glVertex2f(x - 0.28f, y - 0.28f);
                glVertex2f(x + 0.28f, y - 0.28f);
                glVertex2f(x + 0.28f, y + 0.28f);
                glVertex2f(x - 0.28f, y + 0.28f);
                glEnd();
            }
        } else if (laser >= 0 && !mapMode) DrawSprite(laser, x, y, 0.08f, 1.35f, ang);
        else {
            glDisable(GL_TEXTURE_2D);
            glColor3f(shots[i].hostile ? 1.0f : 0.3f, shots[i].hostile ? 0.25f : 1.0f, 0.3f);
            glBegin(GL_QUADS);
            glVertex2f(x - 0.3f, y - 0.3f);
            glVertex2f(x + 0.3f, y - 0.3f);
            glVertex2f(x + 0.3f, y + 0.3f);
            glVertex2f(x - 0.3f, y + 0.3f);
            glEnd();
        }
    }

    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy& e = enemies[i];
        if (!e.on) continue;
        float x = shipX + WrapDelta(shipX, e.x);
        float y = shipY + WrapDelta(shipY, e.y);
        if (e.wave) {
            float w = e.wave == 1 ? 0.62f : (e.wave == 2 ? 2.05f : 3.3f);
            if (mapMode) w *= MAP_HALF / 1600.0f;
            float h = w;
            if (e.sprite >= 0 && sprites[e.sprite].w > 0)
                h = w * ((float)sprites[e.sprite].h / (float)sprites[e.sprite].w);
            DrawSprite(e.sprite, x, y, w, h, SpriteFacing(e));
        } else {
            float sz = mapMode ? (e.kind == EK_BOSS ? 40.0f : 18.0f) * (MAP_HALF / 1600.0f) : e.size * 2.0f;
            DrawSprite(e.sprite, x, y, sz, sz, SpriteFacing(e));
        }
        if (!mapMode && e.life > 0 && (e.wave || e.kind == EK_BOSS || e.kind == EK_HK)) {
            glDisable(GL_TEXTURE_2D);
            float maxLife = e.maxLife > 0 ? (float)e.maxLife : ((e.kind == EK_BOSS) ? 10.0f : 3.0f);
            float frac = e.life / maxLife;
            if (frac < 0) frac = 0;
            if (frac > 1) frac = 1;
            float yb = y + e.size + 0.35f;
            glBegin(GL_QUADS);
            glColor3f(0.25f, 0.05f, 0.05f);
            glVertex2f(x - 1.4f, yb);
            glVertex2f(x + 1.4f, yb);
            glVertex2f(x + 1.4f, yb + 0.28f);
            glVertex2f(x - 1.4f, yb + 0.28f);
            glColor3f(0.2f, 0.9f, 0.25f);
            glVertex2f(x - 1.4f, yb);
            glVertex2f(x - 1.4f + 2.8f * frac, yb);
            glVertex2f(x - 1.4f + 2.8f * frac, yb + 0.28f);
            glVertex2f(x - 1.4f, yb + 0.28f);
            glEnd();
        }
    }

    DrawPickups();

    if (!mapMode && rLevel >= 1) {
        float face = shipAngle * PI / 180.0f;
        float side = face + PI * 0.5f;
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.45f, 0.9f, 1.0f);
        glBegin(GL_QUADS);
        for (int s = -1; s <= 1; s += 2) {
            float bx = shipX + cosf(side) * 0.85f * (float)s;
            float by = shipY + sinf(side) * 0.85f * (float)s;
            glVertex2f(bx - 0.12f, by - 0.12f);
            glVertex2f(bx + 0.12f, by - 0.12f);
            glVertex2f(bx + 0.12f, by + 0.12f);
            glVertex2f(bx - 0.12f, by + 0.12f);
        }
        glEnd();
    }
    if (!mapMode && rLevel >= 3) {
        float face = shipAngle * PI / 180.0f;
        float px = shipX + cosf(face) * 2.05f;
        float py = shipY + sinf(face) * 2.05f;
        int pod = FindSprite("ddrone");
        if (pod >= 0) DrawSprite(pod, px, py, 0.85f, 0.85f, shipAngle + 90.0f);
    }

    float shipScale = mapMode ? 16.0f : 0.7f;
    DrawShipAt(shipX, shipY, shipAngle, shipScale);
}

static void DrawGallery(bool onLeft) {
    if (spriteCount <= 0) return;
    int cols = 11;
    int cell = 52;
    int rows = (spriteCount + cols - 1) / cols;
    int panelW = cols * cell;
    int panelH = rows * cell;
    int x0 = onLeft ? 12 : screenW - panelW - 12;
    int y0 = 24;
    if (!onLeft) {
        int limitTop = screenH - 230;
        if (y0 + panelH > limitTop) y0 = limitTop - panelH;
        if (y0 < 16) y0 = 16;
    }
    if (x0 < 8) x0 = 8;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.02f, 0.04f, 0.08f, 0.72f);
    glBegin(GL_QUADS);
    glVertex2f((float)x0 - 6, (float)y0 - 6);
    glVertex2f((float)x0 + panelW + 6, (float)y0 - 6);
    glVertex2f((float)x0 + panelW + 6, (float)y0 + panelH + 6);
    glVertex2f((float)x0 - 6, (float)y0 + panelH + 6);
    glEnd();
    for (int i = 0; i < spriteCount; i++) {
        int col = i % cols;
        int row = i / cols;
        float cx = (float)x0 + col * cell + cell * 0.5f;
        float cy = (float)y0 + (rows - 1 - row) * cell + cell * 0.5f;
        DrawSprite(i, cx, cy, (float)cell - 8, (float)cell - 8, 0);
    }
}

static void DrawMinimap() {
    float mapSize = 188.0f;
    float x0 = (float)screenW - mapSize - 14.0f;
    float y0 = (float)screenH - mapSize - 14.0f;
    float range = 3400.0f;

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.02f, 0.05f, 0.09f, 0.88f);
    glBegin(GL_QUADS);
    glVertex2f(x0, y0);
    glVertex2f(x0 + mapSize, y0);
    glVertex2f(x0 + mapSize, y0 + mapSize);
    glVertex2f(x0, y0 + mapSize);
    glEnd();
    glColor3f(0.35f, 0.75f, 0.85f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x0, y0);
    glVertex2f(x0 + mapSize, y0);
    glVertex2f(x0 + mapSize, y0 + mapSize);
    glVertex2f(x0, y0 + mapSize);
    glEnd();
    glEnable(GL_SCISSOR_TEST);
    glScissor((int)x0, (int)y0, (int)mapSize, (int)mapSize);

    float zone = StationZone(closestStar);
    float stx = StationX(closestStar);
    float sty = StationY(closestStar);
    float sdx = WrapDelta(shipX, stx);
    float sdy = WrapDelta(shipY, sty);
    float scx = x0 + mapSize * 0.5f + (sdx / range) * (mapSize * 0.5f);
    float scy = y0 + mapSize * 0.5f + (sdy / range) * (mapSize * 0.5f);
    float zr = (zone / range) * (mapSize * 0.5f);
    glColor3f(0.25f, 0.28f, 0.22f);
    glBegin(GL_LINE_LOOP);
    for (int k = 0; k < 28; k++) {
        float a = k * 2.0f * PI / 28.0f;
        glVertex2f(scx + cosf(a) * zr, scy + sinf(a) * zr);
    }
    glEnd();

    float ux = x0 + mapSize * 0.5f + (WrapDelta(shipX, uni[closestStar].x) / range) * (mapSize * 0.5f);
    float uy = y0 + mapSize * 0.5f + (WrapDelta(shipY, uni[closestStar].y) / range) * (mapSize * 0.5f);
    glColor3f(1.0f, 0.85f, 0.25f);
    glBegin(GL_QUADS);
    glVertex2f(ux - 4, uy - 4);
    glVertex2f(ux + 4, uy - 4);
    glVertex2f(ux + 4, uy + 4);
    glVertex2f(ux - 4, uy + 4);
    glEnd();
    glBegin(GL_QUADS);
    for (int i = 0; i < MAX_STARS; i++) {
        float dx = WrapDelta(shipX, StationX(i));
        float dy = WrapDelta(shipY, StationY(i));
        if (fabsf(dx) > range || fabsf(dy) > range) continue;
        float px = x0 + mapSize * 0.5f + (dx / range) * (mapSize * 0.5f);
        float py = y0 + mapSize * 0.5f + (dy / range) * (mapSize * 0.5f);
        float rr, gg, bb;
        RaceRgb(StationRace(i), rr, gg, bb);
        glColor3f(rr, gg, bb);
        float s = (i == closestStar) ? 4.0f : 3.0f;
        glVertex2f(px - s, py - s);
        glVertex2f(px + s, py - s);
        glVertex2f(px + s, py + s);
        glVertex2f(px - s, py + s);
    }
    glEnd();
    for (int i = 0; i < MAX_STARS; i++) {
        float dx = WrapDelta(shipX, StationX(i));
        float dy = WrapDelta(shipY, StationY(i));
        if (fabsf(dx) > range || fabsf(dy) > range) continue;
        float px = x0 + mapSize * 0.5f + (dx / range) * (mapSize * 0.5f);
        float py = y0 + mapSize * 0.5f + (dy / range) * (mapSize * 0.5f);
        char num[8];
        int rank = StationNo(i);
        sprintf(num, "%d", rank);
        float rr, gg, bb;
        RaceRgb(StationRace(i), rr, gg, bb);
        glColor3f(rr, gg, bb);
        glRasterPos2f(px + 5.0f, py + 2.0f);
        GlPrint(num);
    }

    glBegin(GL_QUADS);
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].on || enemies[i].kind == EK_BOOM) continue;
        float dx = WrapDelta(shipX, enemies[i].x);
        float dy = WrapDelta(shipY, enemies[i].y);
        if (fabsf(dx) > range || fabsf(dy) > range) continue;
        float px = x0 + mapSize * 0.5f + (dx / range) * (mapSize * 0.5f);
        float py = y0 + mapSize * 0.5f + (dy / range) * (mapSize * 0.5f);
        float s = 2.2f;
        if (enemies[i].kind == EK_ROCK) { glColor3f(0.55f, 0.55f, 0.5f); s = 2.0f; }
        else if (enemies[i].kind == EK_MINE) { glColor3f(1.0f, 0.45f, 0.1f); s = 2.2f; }
        else if (enemies[i].kind == EK_TRADER) { glColor3f(0.3f, 0.85f, 0.4f); s = 2.4f; }
        else if (enemies[i].kind == EK_BOSS) { glColor3f(1.0f, 0.15f, 0.15f); s = 3.6f; }
        else if (enemies[i].kind == EK_HK) { glColor3f(1.0f, 0.35f, 0.7f); s = 2.6f; }
        else glColor3f(1.0f, 0.3f, 0.25f);
        glVertex2f(px - s, py - s);
        glVertex2f(px + s, py - s);
        glVertex2f(px + s, py + s);
        glVertex2f(px - s, py + s);
    }
    glEnd();

    float cx = x0 + mapSize * 0.5f;
    float cy = y0 + mapSize * 0.5f;
    float a = shipAngle * PI / 180.0f;
    glColor3f(0.75f, 1.0f, 0.8f);
    glBegin(GL_TRIANGLES);
    glVertex2f(cx + cosf(a) * 8.0f, cy + sinf(a) * 8.0f);
    glVertex2f(cx + cosf(a + 2.5f) * 6.0f, cy + sinf(a + 2.5f) * 6.0f);
    glVertex2f(cx + cosf(a - 2.5f) * 6.0f, cy + sinf(a - 2.5f) * 6.0f);
    glEnd();

    glColor3f(0.7f, 0.9f, 0.95f);
    glRasterPos2i((int)x0 + 6, (int)y0 + 6);
    GlPrint("MAP");
    glDisable(GL_SCISSOR_TEST);
}

static const char* PlanetTitle(int pk) {
    static const char* names[17] = {
        "Rust", "Ice", "Jungle", "Gas", "Lava", "Ocean", "Dust", "Crystal",
        "Earthlike", "Moon", "Moon", "Desert", "Toxic", "Storm", "Barren", "Swamp", "Dusk"
    };
    if (pk < 0 || pk >= 17) return "Rock";
    return names[pk];
}

static bool LandableKind(int pk) {
    return pk >= 0 && pk < PLANET_N && pk != 3;
}

static void PlanetWorld(int star, int p, float& x, float& y) {
    float r = uni[star].pa[p] * PI / 180.0f;
    x = WrapTo(uni[star].x + cosf(r) * uni[star].por[p]);
    y = WrapTo(uni[star].y + sinf(r) * uni[star].por[p]);
}

static void LaunchSurface() {
    if (!onSurface) return;
    if (landStar < 0 || landStar >= MAX_STARS) landStar = closestStar;
    if (landP < 0 || landP >= uni[landStar].planets) landP = 0;
    float px, py;
    PlanetWorld(landStar, landP, px, py);
    float r = uni[landStar].pa[landP] * PI / 180.0f;
    float push = uni[landStar].ps[landP] + 3.2f;
    shipX = WrapTo(px + cosf(r) * push);
    shipY = WrapTo(py + sinf(r) * push);
    velX = cosf(r) * 0.12f;
    velY = sinf(r) * 0.12f;
    onSurface = false;
    mapMode = false;
    docked = false;
    sprintf(lootNote, "Launched.");
    lootMsg = 80;
}

static void TryLand() {
    if (docked || onSurface || inFlat) return;
    float best = 1.0e30f;
    int bs = -1;
    int bp = -1;
    for (int i = 0; i < MAX_STARS; i++) {
        for (int p = 0; p < uni[i].planets; p++) {
            float px, py;
            PlanetWorld(i, p, px, py);
            float dx = WrapDelta(shipX, px);
            float dy = WrapDelta(shipY, py);
            float reach = uni[i].ps[p] * 1.35f + 2.4f;
            float d2 = dx * dx + dy * dy;
            if (d2 > reach * reach || d2 >= best) continue;
            best = d2;
            bs = i;
            bp = p;
        }
    }
    if (bs < 0) {
        sprintf(lootNote, "No planet close enough. Fly nearer and press L.");
        lootMsg = 90;
        return;
    }
    if (!LandableKind(uni[bs].pk[bp])) {
        if (uni[bs].pk[bp] == 3) sprintf(lootNote, "No landing on a gas giant.");
        else sprintf(lootNote, "Cannot land there.");
        lootMsg = 120;
        return;
    }
    onSurface = true;
    inFlat = false;
    invOpen = false;
    mapMode = false;
    docked = false;
    landStar = bs;
    landP = bp;
    surfX = (float)(SURF_N / 2) + 4.5f;
    surfY = surfX;
    faceDx = -1;
    faceDy = -1;
    surfReady = false;
    velX = 0;
    velY = 0;
    sprintf(lootNote, "Landed on %s. WASD follows the diamonds. Break and place blocks.", PlanetTitle(uni[bs].pk[bp]));
    lootMsg = 160;
}

static unsigned TileHash(int x, int y) {
    unsigned h = MixU((unsigned)worldSeed ^ 0x9E3779B9u);
    h = MixU(h ^ (unsigned)(landStar * 131 + landP * 17 + 3));
    h = MixU(h ^ ((unsigned)x * 374761393u));
    h = MixU(h ^ ((unsigned)y * 668265263u));
    return h;
}

static bool IsPad(int x, int y) {
    int c = SURF_N / 2;
    return x >= c - 2 && x <= c + 2 && y >= c - 2 && y <= c + 2;
}

static int TileKind(int x, int y) {
    if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) return 0;
    if (IsPad(x, y)) return 5;
    unsigned h = TileHash(x, y);
    int roll = (int)(h % 100u);
    int pk = 0;
    if (landStar >= 0 && landStar < MAX_STARS && landP >= 0 && landP < MAX_PLANETS)
        pk = uni[landStar].pk[landP];
    int oreCut = 16;
    if (pk == 0 || pk == 6 || pk == 9 || pk == 10 || pk == 11 || pk == 14) oreCut = 28;
    if (pk == 7) oreCut = 8;
    int cryCut = (pk == 7 || pk == 1) ? 18 : 7;
    if (roll < oreCut) return 1;
    if (roll < oreCut + cryCut) return 2;
    if (roll < oreCut + cryCut + 8) return 3;
    if ((pk == 4 || pk == 12 || pk == 13) && roll > 78) return 4;
    if ((pk == 2 || pk == 8 || pk == 15) && roll >= 84) return 6;
    return 0;
}

static int LandPk() {
    if (landStar >= 0 && landStar < MAX_STARS && landP >= 0 && landP < MAX_PLANETS)
        return uni[landStar].pk[landP];
    return 0;
}

static int GroundItem(int pk) {
    if (pk == 1) return IT_ICE;
    if (pk == 5 || pk == 6 || pk == 11) return IT_SAND;
    if (pk == 4 || pk == 7 || pk == 9 || pk == 10 || pk == 13 || pk == 14) return IT_STONE;
    return IT_DIRT;
}

static unsigned EditKey(int star, int p, int x, int y) {
    return ((unsigned)star << 16) | ((unsigned)(p & 3) << 14) | ((unsigned)(x & 127) << 7) | (unsigned)(y & 127);
}

static void EditSplit(unsigned key, int& star, int& p, int& x, int& y) {
    y = (int)(key & 127u);
    x = (int)((key >> 7) & 127u);
    p = (int)((key >> 14) & 3u);
    star = (int)(key >> 16);
}

static void WriteNatural(int x, int y, int pk) {
    liveFlag[x][y] = 0;
    liveN[x][y] = 0;
    if (IsPad(x, y)) return;
    int g = GroundItem(pk);
    unsigned h = TileHash(x, y);
    int base = 2 + (int)((h >> 4) % 3u);
    if (pk == 5) base = 1;
    int k = TileKind(x, y);
    int top = g;
    int extra = 0;
    if (k == 1) { top = IT_ORE; extra = 2; liveFlag[x][y] = 8; }
    else if (k == 2) { top = IT_CRYSTAL; extra = 2; liveFlag[x][y] = 16; }
    else if (k == 3) {
        top = (h & 1u) ? IT_SCRAP : IT_FUEL;
        extra = 1;
        liveFlag[x][y] = 32;
    } else if (k == 6) {
        top = IT_WOOD;
        extra = 3;
        liveFlag[x][y] = 2;
    } else if (k == 4) {
        top = IT_STONE;
        extra = 1;
        liveFlag[x][y] = 1;
    }
    int n = base + extra;
    if (n > SURF_LAYERS) n = SURF_LAYERS;
    int body = n - extra;
    if (body < 1) body = 1;
    if (body > n) body = n;
    for (int i = 0; i < body; i++) liveId[x][y][i] = (unsigned char)g;
    for (int i = body; i < n; i++) liveId[x][y][i] = (unsigned char)top;
    liveN[x][y] = (unsigned char)n;
}

static void CommitCell(int x, int y) {
    unsigned key = EditKey(landStar, landP, x, y);
    int slot = -1;
    for (int i = 0; i < surfEditN; i++) {
        if (surfEdit[i].key == key) { slot = i; break; }
    }
    if (slot < 0) {
        if (surfEditN >= EDIT_MAX) return;
        slot = surfEditN++;
        memset(&surfEdit[slot], 0, sizeof(surfEdit[slot]));
        surfEdit[slot].key = key;
    }
    surfEdit[slot].n = liveN[x][y];
    memcpy(surfEdit[slot].id, liveId[x][y], SURF_LAYERS);
}

static void EnsureSurface() {
    if (surfReady) return;
    int pk = LandPk();
    for (int y = 0; y < SURF_N; y++)
        for (int x = 0; x < SURF_N; x++)
            WriteNatural(x, y, pk);
    for (int i = 0; i < surfEditN; i++) {
        int star, p, x, y;
        EditSplit(surfEdit[i].key, star, p, x, y);
        if (star != landStar || p != landP) continue;
        if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) continue;
        if (IsPad(x, y)) continue;
        int n = surfEdit[i].n;
        if (n < 0) n = 0;
        if (n > SURF_LAYERS) n = SURF_LAYERS;
        liveN[x][y] = (unsigned char)n;
        memcpy(liveId[x][y], surfEdit[i].id, SURF_LAYERS);
        liveFlag[x][y] = 4;
    }
    surfReady = true;
}

static void MineAt(int x, int y) {
    EnsureSurface();
    if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) return;
    if (IsPad(x, y)) {
        sprintf(lootNote, "The pad stays clear.");
        lootMsg = 50;
        return;
    }
    if (liveN[x][y] == 0) {
        sprintf(lootNote, "Nothing here.");
        lootMsg = 40;
        return;
    }
    int id = liveId[x][y][liveN[x][y] - 1];
    int bonus = (equip[3].id == IT_MINER) ? 1 : 0;
    int got = AddItem(id, 1 + bonus);
    if (got <= 0) {
        sprintf(lootNote, "Inventory is full.");
        lootMsg = 70;
        return;
    }
    liveN[x][y]--;
    liveFlag[x][y] = 4;
    CommitCell(x, y);
    PlaySnd(SND_HKHIT, 0.55f);
    sprintf(lootNote, "Broke %d %s", got, ItemName(id));
    lootMsg = 70;
}

static void PlaceAt(int x, int y) {
    EnsureSurface();
    if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) return;
    if (IsPad(x, y)) {
        sprintf(lootNote, "The pad stays clear.");
        lootMsg = 50;
        return;
    }
    if (cursorN <= 0 || !IsBlock(cursorId)) {
        sprintf(lootNote, "Hold dirt, wood, stone, sand, or ice.");
        lootMsg = 70;
        return;
    }
    if (liveN[x][y] >= SURF_LAYERS) {
        sprintf(lootNote, "That stack is full.");
        lootMsg = 50;
        return;
    }
    int id = cursorId;
    liveId[x][y][liveN[x][y]] = (unsigned char)id;
    liveN[x][y]++;
    liveFlag[x][y] = 4;
    cursorN--;
    if (cursorN <= 0) { cursorId = 0; cursorN = 0; }
    CommitCell(x, y);
    sprintf(lootNote, "Placed %s", ItemName(id));
    lootMsg = 50;
}

// One projection for the planet. OpenGL Y is up.
// W walks toward small x+y (top of the screen). A walks to screen left.
static void IsoOf(float x, float y, float hw, float hh, float& sx, float& sy) {
    sx = (x - y) * hw;
    sy = -(x + y) * hh;
}

static void SurfAxes(int goW, int goS, int goA, int goD, float& mx, float& my) {
    mx = 0;
    my = 0;
    if (goW) { mx -= 1.0f; my -= 1.0f; }
    if (goS) { mx += 1.0f; my += 1.0f; }
    if (goA) { mx -= 1.0f; my += 1.0f; }
    if (goD) { mx += 1.0f; my -= 1.0f; }
}

static bool SurfaceAxesOk() {
    float hw = 10.0f, hh = 5.0f;
    float x0, y0, x1, y1, mx, my;
    IsoOf(20, 20, hw, hh, x0, y0);
    SurfAxes(1, 0, 0, 0, mx, my);
    IsoOf(20 + mx, 20 + my, hw, hh, x1, y1);
    if (fabsf(x1 - x0) > 0.01f || !(y1 > y0)) return false;
    SurfAxes(0, 1, 0, 0, mx, my);
    IsoOf(20 + mx, 20 + my, hw, hh, x1, y1);
    if (fabsf(x1 - x0) > 0.01f || !(y1 < y0)) return false;
    SurfAxes(0, 0, 1, 0, mx, my);
    IsoOf(20 + mx, 20 + my, hw, hh, x1, y1);
    if (!(x1 < x0) || fabsf(y1 - y0) > 0.01f) return false;
    SurfAxes(0, 0, 0, 1, mx, my);
    IsoOf(20 + mx, 20 + my, hw, hh, x1, y1);
    if (!(x1 > x0) || fabsf(y1 - y0) > 0.01f) return false;
    return true;
}

static void UpdateSurface() {
    EnsureSurface();
    float mx, my;
    int goW = (keys['W'] || PadHeld(XINPUT_GAMEPAD_DPAD_UP) || padLY > 0.55f) ? 1 : 0;
    int goS = (keys['S'] || PadHeld(XINPUT_GAMEPAD_DPAD_DOWN) || padLY < -0.55f) ? 1 : 0;
    int goA = (keys['A'] || PadHeld(XINPUT_GAMEPAD_DPAD_LEFT) || padLX < -0.55f) ? 1 : 0;
    int goD = (keys['D'] || PadHeld(XINPUT_GAMEPAD_DPAD_RIGHT) || padLX > 0.55f) ? 1 : 0;
    SurfAxes(goW, goS, goA, goD, mx, my);
    float len = sqrtf(mx * mx + my * my);
    if (len > 0.01f) {
        float sp = 0.16f;
        surfX += mx / len * sp;
        surfY += my / len * sp;
        faceDx = (mx < -0.1f) ? -1 : (mx > 0.1f ? 1 : 0);
        faceDy = (my < -0.1f) ? -1 : (my > 0.1f ? 1 : 0);
        if (faceDx == 0 && faceDy == 0) { faceDx = -1; faceDy = -1; }
    }
    if (surfX < 0.6f) surfX = 0.6f;
    if (surfY < 0.6f) surfY = 0.6f;
    if (surfX > SURF_N - 1.2f) surfX = SURF_N - 1.2f;
    if (surfY > SURF_N - 1.2f) surfY = SURF_N - 1.2f;
    int tx = (int)surfX;
    int ty = (int)surfY;
    if (tx >= 0 && ty >= 0 && tx < SURF_N && ty < SURF_N && (liveFlag[tx][ty] & 1)) Hurt(0.25f);
    if (lootMsg > 0) lootMsg--;
}

static int CraftCount(int id) {
    int n = 0;
    for (int i = 0; i < 9; i++) if (craft[i].id == id) n += craft[i].n;
    return n;
}

static bool CraftHasOnly(const int* ids, int kinds) {
    for (int i = 0; i < 9; i++) {
        if (craft[i].id == 0 || craft[i].n <= 0) continue;
        bool ok = false;
        for (int k = 0; k < kinds; k++) if (ids[k] == craft[i].id) ok = true;
        if (!ok) return false;
    }
    return true;
}

static void TakeCraft(int id, int n) {
    int left = n;
    for (int i = 0; i < 9 && left > 0; i++) {
        if (craft[i].id != id) continue;
        int mv = craft[i].n < left ? craft[i].n : left;
        craft[i].n -= mv;
        left -= mv;
        if (craft[i].n <= 0) { craft[i].id = 0; craft[i].n = 0; }
    }
}

static void TryCraft() {
    struct Rec { int a, an, b, bn, out, outn; };
    static const Rec recs[] = {
        {IT_ORE, 4, 0, 0, IT_ALLOY, 2},
        {IT_SCRAP, 3, 0, 0, IT_CARGO1, 1},
        {IT_PARTS, 2, IT_ALLOY, 1, IT_ENGINE1, 1},
        {IT_ENGINE1, 1, IT_ALLOY, 2, IT_ENGINE2, 1},
        {IT_ENGINE2, 1, IT_CRYSTAL, 2, IT_ENGINE3, 1},
        {IT_SCRAP, 4, IT_PARTS, 1, IT_SHIELD1, 1},
        {IT_SHIELD1, 1, IT_ALLOY, 2, IT_SHIELD2, 1},
        {IT_CRYSTAL, 2, IT_PARTS, 1, IT_MINER, 1}
    };
    for (int r = 0; r < 8; r++) {
        const Rec& rec = recs[r];
        if (CraftCount(rec.a) < rec.an) continue;
        if (rec.b && CraftCount(rec.b) < rec.bn) continue;
        int ids[2];
        int kinds = 1;
        ids[0] = rec.a;
        if (rec.b) { ids[1] = rec.b; kinds = 2; }
        if (!CraftHasOnly(ids, kinds)) continue;
        if (cursorN > 0 && (cursorId != rec.out || cursorN + rec.outn > StackMax(rec.out))) {
            sprintf(dockNote, "Clear your hand first.");
            return;
        }
        TakeCraft(rec.a, rec.an);
        if (rec.b) TakeCraft(rec.b, rec.bn);
        if (cursorN <= 0) { cursorId = rec.out; cursorN = rec.outn; }
        else cursorN += rec.outn;
        sprintf(dockNote, "Crafted %d %s", rec.outn, ItemName(rec.out));
        return;
    }
    sprintf(dockNote, "That mix does not craft.");
}

static void FillRect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

static const char* ShortName(int id) {
    if (id == IT_ENGINE1) return "Eng1";
    if (id == IT_ENGINE2) return "Eng2";
    if (id == IT_ENGINE3) return "Eng3";
    if (id == IT_CARGO1) return "Bay1";
    if (id == IT_CARGO2) return "Bay2";
    if (id == IT_SHIELD1) return "Sh1";
    if (id == IT_SHIELD2) return "Sh2";
    if (id == IT_MINER) return "Mine";
    if (id == IT_DIRT) return "Dirt";
    if (id == IT_WOOD) return "Wood";
    if (id == IT_STONE) return "Rock";
    if (id == IT_SAND) return "Sand";
    if (id == IT_ICE) return "Ice";
    if (id == IT_CRYSTAL) return "Crys";
    if (id == IT_MACHINE) return "Mach";
    if (id == IT_TEXTILE) return "Text";
    if (id == IT_LUXURY) return "Lux";
    if (id >= 1 && id <= TRADE_N) return GOOD_NAME[id - 1];
    return "";
}

static void ItemTint(int id) {
    if (id <= 0) { glColor4f(0.08f, 0.10f, 0.13f, 0.92f); return; }
    if (id == IT_ORE) glColor4f(0.55f, 0.36f, 0.10f, 0.95f);
    else if (id == IT_SCRAP) glColor4f(0.32f, 0.34f, 0.36f, 0.95f);
    else if (id == IT_PARTS) glColor4f(0.15f, 0.40f, 0.55f, 0.95f);
    else if (id == IT_CARGO) glColor4f(0.15f, 0.42f, 0.22f, 0.95f);
    else if (id == IT_ALLOY) glColor4f(0.55f, 0.55f, 0.62f, 0.95f);
    else if (id == IT_CRYSTAL) glColor4f(0.45f, 0.25f, 0.70f, 0.95f);
    else if (id == IT_FUEL) glColor4f(0.70f, 0.45f, 0.10f, 0.95f);
    else if (id == IT_FOOD) glColor4f(0.45f, 0.55f, 0.15f, 0.95f);
    else if (id == IT_TEXTILE) glColor4f(0.55f, 0.30f, 0.45f, 0.95f);
    else if (id == IT_MACHINE) glColor4f(0.25f, 0.45f, 0.50f, 0.95f);
    else if (id == IT_LUXURY) glColor4f(0.65f, 0.50f, 0.15f, 0.95f);
    else if (id == IT_DIRT) glColor4f(0.45f, 0.28f, 0.14f, 0.95f);
    else if (id == IT_WOOD) glColor4f(0.40f, 0.24f, 0.10f, 0.95f);
    else if (id == IT_STONE) glColor4f(0.45f, 0.46f, 0.50f, 0.95f);
    else if (id == IT_SAND) glColor4f(0.70f, 0.58f, 0.32f, 0.95f);
    else if (id == IT_ICE) glColor4f(0.62f, 0.78f, 0.84f, 0.95f);
    else glColor4f(0.20f, 0.28f, 0.50f, 0.95f);
}

static void DrawOneSlot(float x, float y, float s, const Stack& st, const char* cap) {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.07f, 0.09f, 0.12f, 0.92f);
    FillRect(x, y, s, s);
    glColor3f(0.40f, 0.55f, 0.60f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y);
    glVertex2f(x + s, y);
    glVertex2f(x + s, y + s);
    glVertex2f(x, y + s);
    glEnd();
    char line[24];
    int art = (st.n > 0 && st.id > 0) ? ItemSprite(st.id) : -1;
    if (art >= 0 && sprites[art].w > 0) {
        float aspect = (float)sprites[art].h / (float)sprites[art].w;
        float dw = s * 0.78f;
        float dh = dw * aspect;
        if (dh > s * 0.70f) {
            dh = s * 0.70f;
            dw = dh / aspect;
        }
        DrawSprite(art, x + s * 0.5f, y + s * 0.46f, dw, dh, 0);
        if (st.n > 1) {
            glDisable(GL_TEXTURE_2D);
            glColor3f(1, 1, 1);
            sprintf(line, "%d", st.n);
            glRasterPos2i((int)x + 3, (int)y + 4);
            GlPrint(line);
        }
    } else if (st.n > 0 && st.id > 0) {
        glDisable(GL_TEXTURE_2D);
        ItemTint(st.id);
        FillRect(x + 3, y + 3, s - 6, s - 6);
        glColor3f(1, 1, 1);
        glRasterPos2i((int)x + 3, (int)y + 6);
        GlPrint(ShortName(st.id));
        glRasterPos2i((int)x + 3, (int)y + (int)s - 18);
        sprintf(line, "%d", st.n);
        GlPrint(line);
    } else if (cap && cap[0]) {
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.45f, 0.55f, 0.62f);
        glRasterPos2i((int)x + 3, (int)y + 8);
        GlPrint(cap);
    }
}

static void DrawInvGrid(float x, float y, float slot) {
    gridX = x;
    gridY = y;
    gridS = slot;
    float step = slot + 3.0f;
    for (int i = 0; i < INV_N; i++) {
        int col = i % 10;
        int row = i / 10;
        float sx = x + col * step;
        float sy = y + (3 - row) * step;
        slotBox[i][0] = sx;
        slotBox[i][1] = sy;
        slotBox[i][2] = slot;
        slotBox[i][3] = slot;
        DrawOneSlot(sx, sy, slot, inv[i], "");
    }
    const char* caps[4] = {"Eng", "Bay", "Shld", "Mine"};
    for (int i = 0; i < EQ_N; i++) {
        float sx = x + 10.0f * step + 14.0f;
        float sy = y + (3 - i) * step;
        equipBox[i][0] = sx;
        equipBox[i][1] = sy;
        equipBox[i][2] = slot;
        equipBox[i][3] = slot;
        DrawOneSlot(sx, sy, slot, equip[i], caps[i]);
    }
}

static void DrawCursorGhost() {
    if (cursorN <= 0 || cursorId <= 0) return;
    char line[64];
    int art = ItemSprite(cursorId);
    float textX = (float)mouseX + 18.0f;
    if (art >= 0 && sprites[art].w > 0) {
        float aspect = (float)sprites[art].h / (float)sprites[art].w;
        float dw = 34.0f;
        float dh = dw * aspect;
        if (dh > 46.0f) { dh = 46.0f; dw = dh / aspect; }
        DrawSprite(art, (float)mouseX + 26.0f, (float)mouseY - 8.0f, dw, dh, 0);
        textX = (float)mouseX + 48.0f;
    }
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 0.95f, 0.75f);
    glRasterPos2i((int)textX, mouseY - 8);
    sprintf(line, "%s %d", ItemName(cursorId), cursorN);
    GlPrint(line);
}

static void BeginScreen() {
    glViewport(0, 0, screenW, screenH);
    glClearColor(0.02f, 0.025f, 0.04f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, screenW, 0, screenH);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

static void Col3(float r, float g, float b, float m) {
    r *= m; g *= m; b *= m;
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 1) r = 1;
    if (g > 1) g = 1;
    if (b > 1) b = 1;
    glColor3f(r, g, b);
}

static void BlockRgb(int id, int pk, int flags, float& r, float& g, float& b) {
    r = 0.40f; g = 0.32f; b = 0.24f;
    if (id == IT_DIRT) { r = 0.46f; g = 0.28f; b = 0.14f; }
    else if (id == IT_WOOD) { r = 0.42f; g = 0.26f; b = 0.12f; }
    else if (id == IT_STONE) { r = 0.48f; g = 0.48f; b = 0.50f; }
    else if (id == IT_SAND) { r = 0.72f; g = 0.60f; b = 0.34f; }
    else if (id == IT_ICE) { r = 0.70f; g = 0.84f; b = 0.90f; }
    else if (id == IT_ORE) { r = 0.55f; g = 0.36f; b = 0.12f; }
    else if (id == IT_CRYSTAL) { r = 0.42f; g = 0.28f; b = 0.68f; }
    else if (id == IT_SCRAP) { r = 0.55f; g = 0.56f; b = 0.58f; }
    else if (id == IT_FUEL) { r = 0.72f; g = 0.40f; b = 0.12f; }
    else { r = 0.08f; g = 0.07f; b = 0.06f; }
    if (id == IT_DIRT && !(flags & 4) && (pk == 2 || pk == 8 || pk == 15)) {
        r = 0.22f; g = 0.48f; b = 0.18f;
    }
    if ((flags & 1) && !(flags & 4)) { r = 0.72f; g = 0.16f; b = 0.08f; }
}

static int ColH(int x, int y) {
    if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) return 0;
    if (IsPad(x, y)) return PAD_H;
    return liveN[x][y];
}

static float FootH(float fx, float fy) {
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (fx > SURF_N - 1.01f) fx = SURF_N - 1.01f;
    if (fy > SURF_N - 1.01f) fy = SURF_N - 1.01f;
    int x0 = (int)fx;
    int y0 = (int)fy;
    float tx = fx - (float)x0;
    float ty = fy - (float)y0;
    float h00 = (float)ColH(x0, y0);
    float h10 = (float)ColH(x0 + 1, y0);
    float h01 = (float)ColH(x0, y0 + 1);
    float h11 = (float)ColH(x0 + 1, y0 + 1);
    float a = h00 * (1.0f - tx) + h10 * tx;
    float b = h01 * (1.0f - tx) + h11 * tx;
    return a * (1.0f - ty) + b * ty;
}

static void SurfaceCam(float& hw, float& hh, float& step, float& camX, float& camY) {
    hw = (screenH < 820) ? 12.0f : 15.0f;
    hh = hw * 0.5f;
    step = hw * 0.40f;
    float psx, psy;
    IsoOf(surfX, surfY, hw, hh, psx, psy);
    camX = screenW * 0.50f - psx;
    camY = screenH * 0.56f - psy;
}

static bool PickSurfaceTile(float mx, float my, int& ox, int& oy) {
    float hw, hh, step, camX, camY;
    SurfaceCam(hw, hh, step, camX, camY);
    float A = (mx - camX) / hw;
    float B = -(my - camY) / hh;
    int seedX = (int)floorf((A + B) * 0.5f);
    int seedY = (int)floorf((B - A) * 0.5f);
    int bx = -1, by = -1, best = -1;
    for (int y = seedY - 8; y <= seedY + 8; y++) {
        for (int x = seedX - 8; x <= seedX + 8; x++) {
            if (x < 0 || y < 0 || x >= SURF_N || y >= SURF_N) continue;
            int h = ColH(x, y);
            float tsx, tsy;
            IsoOf((float)x, (float)y, hw, hh, tsx, tsy);
            float cx = camX + tsx;
            float top = camY + tsy + h * step;
            float dx = fabsf(mx - cx) / hw;
            float dy = fabsf(my - top) / hh;
            if (dx + dy > 1.02f) continue;
            int sum = x + y;
            if (bx < 0 || sum >= best) { best = sum; bx = x; by = y; }
        }
    }
    if (bx < 0) return false;
    ox = bx;
    oy = by;
    return true;
}

static void SkyRgb(int pk, float& r, float& g, float& b) {
    r = 0.04f; g = 0.05f; b = 0.09f;
    if (pk == 1) { r = 0.50f; g = 0.62f; b = 0.74f; }
    else if (pk == 2 || pk == 8) { r = 0.30f; g = 0.52f; b = 0.78f; }
    else if (pk == 4) { r = 0.24f; g = 0.08f; b = 0.05f; }
    else if (pk == 5) { r = 0.22f; g = 0.42f; b = 0.68f; }
    else if (pk == 0 || pk == 11) { r = 0.46f; g = 0.30f; b = 0.16f; }
    else if (pk == 12) { r = 0.20f; g = 0.32f; b = 0.12f; }
    else if (pk == 13) { r = 0.12f; g = 0.12f; b = 0.16f; }
    else if (pk == 7 || pk == 16) { r = 0.16f; g = 0.10f; b = 0.26f; }
    else if (pk == 15) { r = 0.14f; g = 0.26f; b = 0.18f; }
    else if (pk == 6 || pk == 14) { r = 0.40f; g = 0.30f; b = 0.18f; }
}

// Far tiles are small tx+ty and sit at the top of the screen, so screen Y is negated.
static void DrawIsoColumn(float cx, float top, float hw, float hh,
    float r, float g, float b,
    float dropPX, float dropPY, float dropNX, float dropNY) {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (dropNX > 0.4f) {
        Col3(r, g, b, 0.34f);
        glBegin(GL_QUADS);
        glVertex2f(cx, top + hh);
        glVertex2f(cx - hw, top);
        glVertex2f(cx - hw, top - dropNX);
        glVertex2f(cx, top + hh - dropNX);
        glEnd();
    }
    if (dropNY > 0.4f) {
        Col3(r, g, b, 0.56f);
        glBegin(GL_QUADS);
        glVertex2f(cx, top + hh);
        glVertex2f(cx + hw, top);
        glVertex2f(cx + hw, top - dropNY);
        glVertex2f(cx, top + hh - dropNY);
        glEnd();
    }
    if (dropPY > 0.4f) {
        Col3(r, g, b, 0.46f);
        glBegin(GL_QUADS);
        glVertex2f(cx - hw, top);
        glVertex2f(cx, top - hh);
        glVertex2f(cx, top - hh - dropPY);
        glVertex2f(cx - hw, top - dropPY);
        glEnd();
    }
    if (dropPX > 0.4f) {
        Col3(r, g, b, 0.74f);
        glBegin(GL_QUADS);
        glVertex2f(cx + hw, top);
        glVertex2f(cx, top - hh);
        glVertex2f(cx, top - hh - dropPX);
        glVertex2f(cx + hw, top - dropPX);
        glEnd();
    }
    Col3(r, g, b, 1.08f);
    glBegin(GL_QUADS);
    glVertex2f(cx, top + hh);
    glVertex2f(cx + hw, top);
    glVertex2f(cx, top - hh);
    glVertex2f(cx - hw, top);
    glEnd();
}

static void DrawFootSprite(int sp, float cx, float footY, float w) {
    if (sp < 0 || w <= 1.0f || sprites[sp].w <= 0) return;
    float aspect = (float)sprites[sp].h / (float)sprites[sp].w;
    float h = w * aspect;
    DrawSprite(sp, cx, footY + h * 0.5f, w, h, 0);
}

static void DrawSurfaceProp(int x, int y, float cx, float foot, float hw) {
    if (IsPad(x, y) || liveN[x][y] <= 0) return;
    int id = liveId[x][y][liveN[x][y] - 1];
    int fl = liveFlag[x][y];
    if ((fl & 2) && !(fl & 4)) {
        DrawFootSprite(FindSprite("iso_tree"), cx, foot, hw * 1.7f);
        return;
    }
    if (id == IT_ORE) DrawFootSprite(FindSprite("iso_ore"), cx, foot, hw * 1.05f);
    else if (id == IT_CRYSTAL) DrawFootSprite(FindSprite("iso_crystal"), cx, foot, hw * 0.95f);
    else if (id == IT_SCRAP) DrawFootSprite(FindSprite("iso_scrap"), cx, foot, hw * 0.9f);
    else if (id == IT_FUEL) DrawFootSprite(FindSprite("iso_fuel"), cx, foot, hw * 0.9f);
    else if ((fl & 1) && !(fl & 4)) DrawFootSprite(FindSprite("iso_vent"), cx, foot, hw * 1.0f);
    else if (id == IT_WOOD) DrawFootSprite(FindSprite("iso_wood"), cx, foot, hw * 0.72f);
}

static void DrawSurface() {
    int pk = 0;
    if (landStar >= 0 && landStar < MAX_STARS && landP >= 0 && landP < MAX_PLANETS)
        pk = uni[landStar].pk[landP];
    float sr, sg, sb;
    SkyRgb(pk, sr, sg, sb);
    glClearColor(sr * 0.35f, sg * 0.35f, sb * 0.40f, 1);
    BeginScreen();
    glDisable(GL_TEXTURE_2D);
    glColor3f(sr, sg, sb);
    FillRect(0, screenH * 0.34f, (float)screenW, screenH * 0.66f);
    glColor3f(sr * 0.55f, sg * 0.55f, sb * 0.50f);
    FillRect(0, screenH * 0.28f, (float)screenW, screenH * 0.14f);

    EnsureSurface();
    float hw, hh, step, camX, camY;
    SurfaceCam(hw, hh, step, camX, camY);

    int px = (int)surfX;
    int py = (int)surfY;
    int pilot = FindSprite("iso_pilot");
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px >= SURF_N) px = SURF_N - 1;
    if (py >= SURF_N) py = SURF_N - 1;

    for (int sum = 0; sum < SURF_N * 2 - 1; sum++) {
        for (int x = 0; x < SURF_N; x++) {
            int y = sum - x;
            if (y < 0 || y >= SURF_N) continue;
            int h = ColH(x, y);
            float tsx, tsy;
            IsoOf((float)x, (float)y, hw, hh, tsx, tsy);
            float cx = camX + tsx;
            float base = camY + tsy;
            float top = base + h * step;
            if (cx + hw < -40 || cx - hw > screenW + 40) continue;
            if (top + hh < -40 || base - hh > screenH + 80) continue;
            int hpX = ColH(x + 1, y);
            int hpY = ColH(x, y + 1);
            int hnX = ColH(x - 1, y);
            int hnY = ColH(x, y - 1);
            float rr, gg, bb;
            if (IsPad(x, y)) { rr = 0.55f; gg = 0.62f; bb = 0.66f; }
            else {
                int id = (liveN[x][y] > 0) ? liveId[x][y][liveN[x][y] - 1] : 0;
                BlockRgb(id, pk, liveFlag[x][y], rr, gg, bb);
            }
            float shade = 0.90f + (float)(TileHash(x, y) % 13u) * 0.012f;
            rr *= shade; gg *= shade; bb *= shade;
            DrawIsoColumn(cx, top, hw, hh, rr, gg, bb,
                (h > hpX) ? (h - hpX) * step : 0,
                (h > hpY) ? (h - hpY) * step : 0,
                (h > hnX) ? (h - hnX) * step : 0,
                (h > hnY) ? (h - hnY) * step : 0);
            if (IsPad(x, y)) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.82f, 0.93f, 0.96f);
                glBegin(GL_LINE_LOOP);
                glVertex2f(cx, top + hh * 0.55f);
                glVertex2f(cx + hw * 0.55f, top);
                glVertex2f(cx, top - hh * 0.55f);
                glVertex2f(cx - hw * 0.55f, top);
                glEnd();
            }
            DrawSurfaceProp(x, y, cx, top, hw);
            if (x == px && y == py) {
                float fh = FootH(surfX, surfY);
                float psx, psy;
                IsoOf(surfX, surfY, hw, hh, psx, psy);
                float pcx = camX + psx;
                float pfoot = camY + psy + fh * step;
                glDisable(GL_TEXTURE_2D);
                glEnable(GL_BLEND);
                glColor4f(0, 0, 0, 0.35f);
                float sw = hw * 0.42f;
                float sh = hh * 0.42f;
                glBegin(GL_QUADS);
                glVertex2f(pcx, pfoot + sh);
                glVertex2f(pcx + sw, pfoot);
                glVertex2f(pcx, pfoot - sh);
                glVertex2f(pcx - sw, pfoot);
                glEnd();
                if (pilot >= 0) DrawFootSprite(pilot, pcx, pfoot, hw * 1.15f);
                else {
                    glDisable(GL_TEXTURE_2D);
                    glColor3f(0.92f, 0.96f, 1.0f);
                    glBegin(GL_TRIANGLES);
                    glVertex2f(pcx, pfoot + 16);
                    glVertex2f(pcx - 9, pfoot);
                    glVertex2f(pcx + 9, pfoot);
                    glEnd();
                }
            }
        }
    }

    {
        static const char* landName[9] = {
            "mrmk3t", "land_human", "land_bird", "land_frog", "land_cat",
            "land_insect", "land_lizard", "land_lobster", "land_rodent"
        };
        int which = playerShip;
        if (which < 0 || which > 8) which = 0;
        int ship = FindSprite(landName[which]);
        if (ship < 0) ship = FindSprite("mrmk3t");
        float home = (float)(SURF_N / 2) + 0.5f;
        float hsx, hsy;
        IsoOf(home, home, hw, hh, hsx, hsy);
        float scx = camX + hsx;
        float sfoot = camY + hsy + PAD_H * step;
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glColor4f(0, 0, 0, 0.28f);
        glBegin(GL_QUADS);
        glVertex2f(scx, sfoot + hh * 1.3f);
        glVertex2f(scx + hw * 2.4f, sfoot);
        glVertex2f(scx, sfoot - hh * 1.3f);
        glVertex2f(scx - hw * 2.4f, sfoot);
        glEnd();
        if (ship >= 0) DrawFootSprite(ship, scx, sfoot, hw * 8.0f);
    }

    int hx = 0, hy = 0;
    if (PickSurfaceTile((float)mouseX, (float)mouseY, hx, hy)) {
        int h = ColH(hx, hy);
        float tsx, tsy;
        IsoOf((float)hx, (float)hy, hw, hh, tsx, tsy);
        float cx = camX + tsx;
        float top = camY + tsy + h * step;
        glDisable(GL_TEXTURE_2D);
        glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(cx, top + hh * 0.92f);
        glVertex2f(cx + hw * 0.92f, top);
        glVertex2f(cx, top - hh * 0.92f);
        glVertex2f(cx - hw * 0.92f, top);
        glEnd();
    }

    char line[180];
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.02f, 0.03f, 0.05f, 0.55f);
    FillRect(0, (float)screenH - 84.0f, (float)screenW, 84.0f);
    glColor3f(0.95f, 0.97f, 1);
    glRasterPos2i(16, screenH - 28);
    sprintf(line, "%s surface    station %d    Hull %d    Cr %d", PlanetTitle(pk), landStar + 1, (int)hull, credits);
    GlPrint(line);
    glColor3f(0.85f, 0.92f, 0.9f);
    glRasterPos2i(16, screenH - 52);
    if (padOn) GlPrint("Stick walks.  RT breaks.  A places.  B launches.");
    else GlPrint("WASD along the diamonds.  Space or left click breaks.  Right click or F places.  L launches.");
    if (lootMsg > 0) {
        glColor3f(1.0f, 0.9f, 0.45f);
        glRasterPos2i(16, screenH - 76);
        GlPrint(lootNote);
    }
    float slot = (screenH < 760) ? 30.0f : 38.0f;
    DrawInvGrid(16, 46, slot);
    glColor3f(0.75f, 0.88f, 0.86f);
    glRasterPos2i(16, 24);
    GlPrint("Right four slots: engine, cargo bay, shield, miner. Left click picks up. Right click splits.");
    DrawCursorGhost();
}

static void FlatWallRgb(int race, float& r, float& g, float& b) {
    r = 0.52f; g = 0.53f; b = 0.58f;
    if (race == 0) { r = 0.64f; g = 0.54f; b = 0.36f; }
    else if (race == 1) { r = 0.40f; g = 0.52f; b = 0.70f; }
    else if (race == 2) { r = 0.50f; g = 0.50f; b = 0.48f; }
    else if (race == 3) { r = 0.34f; g = 0.34f; b = 0.38f; }
    else if (race == 4) { r = 0.38f; g = 0.54f; b = 0.40f; }
    else if (race == 5) { r = 0.66f; g = 0.62f; b = 0.54f; }
    else if (race == 6) { r = 0.60f; g = 0.34f; b = 0.30f; }
    else { r = 0.44f; g = 0.38f; b = 0.60f; }
}

static void DrawFlatRoom() {
    BeginScreen();
    Flat* f = FindFlat(closestStar);
    if (!f) {
        inFlat = false;
        return;
    }
    int tier = f->tier;
    if (tier < 1) tier = 1;
    if (tier > 4) tier = 4;
    int n = 5 + tier;
    int shown = ShowCount(*f);
    int cols = 1 + tier;
    int race = StationRace(closestStar);
    float wr, wg, wb;
    FlatWallRgb(race, wr, wg, wb);

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.07f, 0.06f, 0.05f);
    FillRect(0, 0, (float)screenW, (float)screenH);
    glColor3f(wr * 0.28f, wg * 0.28f, wb * 0.30f);
    FillRect(0, screenH * 0.40f, (float)screenW, screenH * 0.60f);

    for (int i = 0; i < SHOW_N; i++) showBox[i][2] = 0;

    float hw = (screenW < 1200) ? 28.0f : 36.0f;
    float hh = hw * 0.5f;
    float step = hw * 0.34f;
    float mid = (n - 1) * 0.5f;
    float roomX = screenW * 0.32f;
    float roomY = screenH * 0.60f;
    float camX = roomX - (mid - mid) * hw;
    float camY = roomY + (mid + mid) * hh;
    int standArt = FindSprite("iso_stand");
    int benchArt = FindSprite("iso_bench");
    int benchX = n - 2;
    int benchY = n - 2;

    for (int sum = 0; sum < n * 2 - 1; sum++) {
        for (int x = 0; x < n; x++) {
            int y = sum - x;
            if (y < 0 || y >= n) continue;
            bool wall = (x == 0 || y == 0);
            int h = wall ? 7 : 1;
            int hpX = 0, hpY = 0, hnX = 0, hnY = 0;
            if (x + 1 < n) hpX = (x + 1 == 0 || y == 0) ? 7 : 1;
            if (y + 1 < n) hpY = (x == 0 || y + 1 == 0) ? 7 : 1;
            if (x > 0) hnX = (x - 1 == 0 || y == 0) ? 7 : 1;
            if (y > 0) hnY = (x == 0 || y - 1 == 0) ? 7 : 1;
            float cx = camX + (x - y) * hw;
            float top = camY - (x + y) * hh + h * step;
            float rr = wr, gg = wg, bb = wb;
            if (!wall) {
                rr = 0.46f; gg = 0.34f; bb = 0.24f;
                if (((x + y) & 1) == 0) { rr *= 0.84f; gg *= 0.84f; bb *= 0.84f; }
            }
            float dropPX = (h > hpX) ? (h - hpX) * step : 0;
            float dropPY = (h > hpY) ? (h - hpY) * step : 0;
            DrawIsoColumn(cx, top, hw, hh, rr, gg, bb,
                dropPX, dropPY,
                (h > hnX) ? (h - hnX) * step : 0,
                (h > hnY) ? (h - hnY) * step : 0);
            if (wall && dropPX > 8 && x == 0 && y > 0 && (y % 3) == 2) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.55f, 0.90f, 0.95f);
                FillRect(cx + hw * 0.28f, top - hh * 0.35f - dropPX * 0.45f, hw * 0.36f, step * 0.7f);
            }
            if (wall && dropPY > 8 && y == 0 && x > 0 && (x % 3) == 2) {
                glDisable(GL_TEXTURE_2D);
                glColor3f(0.55f, 0.90f, 0.95f);
                FillRect(cx - hw * 0.62f, top - hh * 0.35f - dropPY * 0.45f, hw * 0.36f, step * 0.7f);
            }
            if (!wall && x == benchX && y == benchY) {
                DrawFootSprite(benchArt, cx, top, hw * 1.35f);
            }
            if (!wall) {
                int col = x - 2;
                int row = y - 2;
                int idx = -1;
                if (col >= 0 && row >= 0 && col < cols) idx = row * cols + col;
                if (idx >= 0 && idx < shown) {
                    DrawFootSprite(standArt, cx, top, hw * 0.92f);
                    if (f->show[idx].n > 0) {
                        int art = ItemSprite(f->show[idx].id);
                        DrawFootSprite(art, cx, top + step * 2.1f, hw * 0.72f);
                    }
                    float bw = hw * 0.90f;
                    showBox[idx][0] = cx - bw * 0.5f;
                    showBox[idx][1] = top;
                    showBox[idx][2] = bw;
                    showBox[idx][3] = step * 4.2f;
                }
            }
        }
    }

    char line[200];
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.95f, 0.96f, 1);
    glRasterPos2i(24, screenH - 28);
    sprintf(line, "FLAT   station %d   %s %s   tier %d",
        closestStar + 1, RACE_NAME[race], ECON_NAME[StationEcon(closestStar)], tier);
    GlPrint(line);
    glColor3f(0.75f, 0.86f, 0.82f);
    glRasterPos2i(24, screenH - 52);
    GlPrint("Esc returns to the dock. Click a stand to show an item. The table on the right crafts.");

    float invSlot = (screenH < 800) ? 28.0f : 34.0f;
    float invStep = invSlot + 3.0f;
    float invTop = 36.0f + 3.0f * invStep + invSlot;
    float slot = (screenH < 800) ? 32.0f : 38.0f;
    float gap = slot + 4.0f;
    float panelX = (float)screenW - 3.0f * gap - 36.0f;
    if (panelX < screenW * 0.52f) panelX = screenW * 0.52f;
    float gridBase = invTop + 16.0f;
    float gridTop = gridBase + 3.0f * gap;
    for (int i = 0; i < 9; i++) {
        int col = i % 3;
        int row = i / 3;
        float sx = panelX + col * gap;
        float sy = gridTop - (row + 1) * gap;
        craftBox[i][0] = sx;
        craftBox[i][1] = sy;
        craftBox[i][2] = slot;
        craftBox[i][3] = slot;
        DrawOneSlot(sx, sy, slot, craft[i], "");
    }
    craftBtn[0] = panelX;
    craftBtn[1] = gridTop + 8;
    craftBtn[2] = gap * 1.4f;
    craftBtn[3] = 32;
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.15f, 0.35f, 0.42f, 0.95f);
    FillRect(craftBtn[0], craftBtn[1], craftBtn[2], craftBtn[3]);
    glColor3f(1, 1, 1);
    glRasterPos2i((int)craftBtn[0] + 16, (int)craftBtn[1] + 8);
    GlPrint("Craft");

    expandBtn[0] = craftBtn[0] + craftBtn[2] + 8;
    expandBtn[1] = craftBtn[1];
    expandBtn[2] = gap * 1.55f;
    expandBtn[3] = 32;
    glColor4f(0.30f, 0.22f, 0.08f, 0.95f);
    FillRect(expandBtn[0], expandBtn[1], expandBtn[2], expandBtn[3]);
    glColor3f(1.0f, 0.9f, 0.55f);
    glRasterPos2i((int)expandBtn[0] + 8, (int)expandBtn[1] + 8);
    if (tier >= 4) GlPrint("Full size");
    else {
        sprintf(line, "Expand %d", 400 + tier * 250);
        GlPrint(line);
    }

    glColor3f(0.78f, 0.88f, 0.78f);
    glRasterPos2i((int)panelX, (int)gridTop + 52);
    GlPrint("4 ore -> alloy    3 scrap -> bay");
    glRasterPos2i((int)panelX, (int)gridTop + 74);
    GlPrint("2 parts + alloy -> engine");
    glRasterPos2i((int)panelX, (int)gridTop + 96);
    GlPrint("scrap + parts -> shield");

    DrawInvGrid(24, 36, invSlot);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 0.85f, 0.4f);
    glRasterPos2i(24, 14);
    GlPrint(dockNote);
    DrawCursorGhost();
}

static void DrawDockMenu() {
    float pw = 1080.0f;
    float ph = 740.0f;
    if (pw > screenW - 12) pw = (float)screenW - 12;
    if (ph > screenH - 12) ph = (float)screenH - 12;
    float px = ((float)screenW - pw) * 0.5f;
    float py = ((float)screenH - ph) * 0.5f;
    if (py < 4) py = 4;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.03f, 0.06f, 0.1f, 0.94f);
    glBegin(GL_QUADS);
    glVertex2f(px, py);
    glVertex2f(px + pw, py);
    glVertex2f(px + pw, py + ph);
    glVertex2f(px, py + ph);
    glEnd();
    glColor3f(0.4f, 0.85f, 0.95f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(px, py);
    glVertex2f(px + pw, py);
    glVertex2f(px + pw, py + ph);
    glVertex2f(px, py + ph);
    glEnd();

    char line[180];
    int race = StationRace(closestStar);
    int econ = StationEcon(closestStar);
    const char* flown = "starter";
    if (playerShip >= 1 && playerShip <= 8) flown = RACE_NAME[playerShip - 1];
    float rr, gg, bb;
    RaceRgb(race, rr, gg, bb);
    glColor3f(rr, gg, bb);
    glRasterPos2i((int)px + 24, (int)py + (int)ph - 28);
    sprintf(line, "STATION %d    %s %s    SEED %d", StationNo(closestStar), RACE_NAME[race], ECON_NAME[econ], worldSeed);
    GlPrint(line);

    glColor3f(0.75f, 0.9f, 0.75f);
    glRasterPos2i((int)px + 24, (int)py + (int)ph - 50);
    sprintf(line, "Cr %d   Hull %d   Guns %d   Torp %d   R %d   Ammo %d   Ship %s",
        credits, (int)hull, gunLevel, torpLevel, rLevel, ammo, flown);
    GlPrint(line);

    char rows[DOCK_ROWS][96];
    sprintf(rows[0], "Launch");
    if (gunLevel >= 5) sprintf(rows[1], "Guns %d are max", gunLevel);
    else sprintf(rows[1], "Upgrade guns          %d cr", GunCost());
    if (torpLevel >= 3) sprintf(rows[2], "Torpedoes are max");
    else if (torpLevel <= 0) sprintf(rows[2], "Buy torpedoes         %d cr", TorpCost());
    else sprintf(rows[2], "Upgrade torpedoes     %d cr", TorpCost());
    if (rLevel >= 3) sprintf(rows[3], "R-weapon is max");
    else sprintf(rows[3], "R-weapon: %-10s  %d cr", RNextName(), RCost());
    sprintf(rows[4], "Buy torpedo ammo      8 cr  (+4)");
    sprintf(rows[5], "Sell a gun            +80 points");
    sprintf(rows[6], "Sell every trade good");
    sprintf(rows[7], "Save game");
    sprintf(rows[8], "Buy %s ship        %d cr", RACE_NAME[race], RACE_PRICE[race]);
    int other = OtherRace(closestStar);
    if (playerShip >= 1 && playerShip <= 8)
        sprintf(rows[9], "Sell your ship        %d cr", RACE_PRICE[playerShip - 1] / 2);
    else
        sprintf(rows[9], "Buy %s ship        %d cr", RACE_NAME[other], RACE_PRICE[other]);
    if (FindFlat(closestStar)) sprintf(rows[10], "Enter your flat");
    else sprintf(rows[10], "Buy a flat            600 cr");

    float menuW = 390.0f;
    if (menuW > pw * 0.48f) menuW = pw * 0.48f;
    float rowStep = 20.0f;
    for (int i = 0; i < DOCK_ROWS; i++) {
        float ly = py + ph - 78 - i * rowStep;
        itemBox[i][0] = px + 16;
        itemBox[i][1] = ly - 2;
        itemBox[i][2] = menuW;
        itemBox[i][3] = rowStep - 2;
        if (dockAsk == 0 && dockSel == i) {
            glColor4f(0.15f, 0.4f, 0.5f, 0.95f);
            glBegin(GL_QUADS);
            glVertex2f(itemBox[i][0], itemBox[i][1]);
            glVertex2f(itemBox[i][0] + itemBox[i][2], itemBox[i][1]);
            glVertex2f(itemBox[i][0] + itemBox[i][2], itemBox[i][1] + itemBox[i][3]);
            glVertex2f(itemBox[i][0], itemBox[i][1] + itemBox[i][3]);
            glEnd();
            glColor3f(1, 1, 1);
        } else {
            glColor3f(0.75f, 0.8f, 0.75f);
        }
        glRasterPos2i((int)px + 28, (int)ly);
        GlPrint(rows[i]);
    }

    float mx = px + menuW + 36;
    glColor3f(0.8f, 0.9f, 0.75f);
    glRasterPos2i((int)mx, (int)py + (int)ph - 78);
    GlPrint("Market. Click a line to buy one.");
    for (int g = 0; g < TRADE_N; g++) {
        float ly = py + ph - 102 - g * 20.0f;
        marketBox[g][0] = mx;
        marketBox[g][1] = ly - 2;
        marketBox[g][2] = pw - (mx - px) - 20;
        if (marketBox[g][2] < 40) marketBox[g][2] = 40;
        marketBox[g][3] = 18;
        if (g == 7 || g == 8) glColor3f(0.7f, 0.9f, 0.55f);
        else if (g == 0 || g == 5) glColor3f(0.9f, 0.75f, 0.4f);
        else glColor3f(0.75f, 0.85f, 0.8f);
        glRasterPos2i((int)mx, (int)ly);
        sprintf(line, "%-8s buy %3d   sell %3d", GOOD_NAME[g], BuyPrice(closestStar, g), StationPrice(closestStar, g));
        GlPrint(line);
    }

    float slot = (ph < 680) ? 28.0f : 34.0f;
    DrawInvGrid(px + 16, py + 36, slot);

    float step = slot + 3.0f;
    sellBox[0] = px + 16 + 10.0f * step + 14;
    sellBox[1] = py + 36 + 4.0f * step + 8;
    sellBox[2] = slot + 80;
    if (sellBox[0] + sellBox[2] > px + pw - 8) {
        sellBox[0] = px + 16;
        sellBox[1] = py + 6;
    }
    sellBox[3] = 30;
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.28f, 0.2f, 0.05f, 0.95f);
    FillRect(sellBox[0], sellBox[1], sellBox[2], sellBox[3]);
    glColor3f(1.0f, 0.9f, 0.55f);
    glRasterPos2i((int)sellBox[0] + 8, (int)sellBox[1] + 6);
    GlPrint("Sell hand");

    glColor3f(1.0f, 0.85f, 0.4f);
    glRasterPos2i((int)px + 16, (int)py + 8);
    if (dockAsk == 1) sprintf(line, "You sure? Guns cost %d cr.   Yes Left/Y/Enter   No Right/N", GunCost());
    else if (dockAsk == 3) sprintf(line, "You sure? Torpedoes cost %d cr.   Yes Left/Y/Enter   No Right/N", TorpCost());
    else if (dockAsk == 4) sprintf(line, "You sure? R-weapon costs %d cr.   Yes Left/Y/Enter   No Right/N", RCost());
    else if (dockAsk == 5) sprintf(line, "You sure? %s ship costs %d cr.   Yes Left/Y/Enter   No Right/N", RACE_NAME[pendingRace], RACE_PRICE[pendingRace]);
    else if (dockAsk == 6) sprintf(line, "Sell the ship for %d cr?   Yes Left/Y/Enter   No Right/N", (playerShip >= 1 && playerShip <= 8) ? RACE_PRICE[playerShip - 1] / 2 : 0);
    else if (dockAsk == 7) sprintf(line, "Buy this flat for 600 cr?   Yes Left/Y/Enter   No Right/N");
    else if (dockAsk == 2) sprintf(line, "Sell a gun for 80 points?   Yes Left/Y/Enter   No Right/N");
    else sprintf(line, "%s", dockNote);
    GlPrint(line);
    DrawCursorGhost();
}

static void DrawHud() {
    glDisable(GL_TEXTURE_2D);
    char line[256];
    glColor3f(0.85f, 0.95f, 0.85f);
    glRasterPos2i(16, screenH - 28);
    sprintf(line, "Hull %d   Cr %d   Ammo %d   Guns %d  Torp %d  R %d   Score %d",
        (int)hull, credits, ammo, gunLevel, torpLevel, rLevel, score);
    GlPrint(line);

    glRasterPos2i(16, screenH - 52);
    GlPrint("W/S thrust  A/D turn  Q/E slide  Tab boost  Space guns  R torpedo  F dock  I bag  L land");
    if (padOn) {
        glColor3f(0.65f, 0.82f, 0.72f);
        glRasterPos2i(16, screenH - 100);
        if (docked) GlPrint("Pad: stick or d-pad moves the list.  A uses it.  Y launches.  B menu.");
        else GlPrint("Pad: stick flies, LB/RB slide, RT guns, LT torpedo, A dock/land, B recall, Y map.");
    }

    glColor3f(0.6f, 0.9f, 1.0f);
    glRasterPos2i(16, screenH - 76);
    if (docked) {
        GlPrint("Docked. Click cargo, drop it on Sell hand. Esc opens the menu. F launches.");
    } else if (CanDock()) {
        GlPrint("Station in range. Press F to dock and trade.");
    } else if (mapMode) {
        GlPrint("Map. The number is the colour rank. M returns to flight.");
    } else if (InStationZone(shipX, shipY)) {
        sprintf(line, "Station %d safe zone. Leave it and the lane starts.", closestStar + 1);
        GlPrint(line);
    } else {
        LaneEnds(laneA, laneB);
        int color = 1, power = 1;
        LaneStats(color, power);
        const char* step = "quiet";
        if (waveOn && waveStage <= 1) step = "scout";
        else if (waveStage == 2) step = "pack";
        else if (waveStage == 3) step = "cruisers";
        else if (waveStage >= 4) step = "battleship";
        sprintf(line, "Lane %d to %d   colour %d   threat %d   %s",
            StationNo(laneA), StationNo(laneB), color, power, step);
        GlPrint(line);
    }
    int infoY = screenH - (padOn ? 124 : 100);
    if (lootMsg > 0) {
        glColor3f(1.0f, 0.9f, 0.45f);
        glRasterPos2i(16, infoY);
        GlPrint(lootNote);
    } else if (diedMsg > 0) {
        glColor3f(1.0f, 0.35f, 0.3f);
        glRasterPos2i(16, infoY);
        GlPrint("Hull gone. You are back at the station.");
    } else if (!docked) {
        glColor3f(0.75f, 0.85f, 0.7f);
        glRasterPos2i(16, infoY);
        sprintf(line, "Ore %d  Scrap %d  Parts %d  Cargo %d  Crystal %d",
            CountItem(IT_ORE), CountItem(IT_SCRAP), CountItem(IT_PARTS), CountItem(IT_CARGO), CountItem(IT_CRYSTAL));
        GlPrint(line);
    }

    glDisable(GL_TEXTURE_2D);
    float barW = 220.0f;
    float frac = hull / 100.0f;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    float bx = 16, by = 18;
    glBegin(GL_QUADS);
    glColor3f(0.15f, 0.05f, 0.05f);
    glVertex2f(bx, by);
    glVertex2f(bx + barW, by);
    glVertex2f(bx + barW, by + 14);
    glVertex2f(bx, by + 14);
    glColor3f(0.15f + (1.0f - frac), 0.85f * frac, 0.2f);
    glVertex2f(bx, by);
    glVertex2f(bx + barW * frac, by);
    glVertex2f(bx + barW * frac, by + 14);
    glVertex2f(bx, by + 14);
    glEnd();

    DrawMinimap();
    if (showPics && !invOpen) DrawGallery(docked);
    if (docked) DrawDockMenu();
    else if (invOpen) {
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        float slot = 36.0f;
        float gw = 10.0f * (slot + 3.0f) + 14.0f + slot;
        float gh = 4.0f * (slot + 3.0f);
        float x = 16;
        float y = 48;
        glColor4f(0.03f, 0.06f, 0.1f, 0.92f);
        FillRect(x - 10, y - 28, gw + 20, gh + 44);
        DrawInvGrid(x, y, slot);
        glColor3f(0.75f, 0.85f, 0.8f);
        glRasterPos2i((int)x, (int)y - 18);
        GlPrint("I closes the bag. Engines, bays, shields, and the miner go on the right.");
        DrawCursorGhost();
    }
}

static void SaveFilePath(wchar_t* path, int cap) {
    wchar_t rel[MAX_PATH];
    wchar_t dir[MAX_PATH];
    JoinPath(rel, MAX_PATH, exeDir, L"..\\saves");
    GetFullPathNameW(rel, MAX_PATH, dir, NULL);
    CreateDirectoryW(dir, NULL);
    JoinPath(path, cap, dir, L"gsr-save.txt");
}

static void RefreshSaveFlag() {
    wchar_t path[MAX_PATH];
    SaveFilePath(path, MAX_PATH);
    DWORD attr = GetFileAttributesW(path);
    saveExists = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static void SetMode(int mode) {
    appMode = mode;
    memset(keys, 0, sizeof(keys));
}

static void ClearActors() {
    memset(enemies, 0, sizeof(enemies));
    memset(shots, 0, sizeof(shots));
    memset(pickups, 0, sizeof(pickups));
    waveOn = 0;
    waveStage = 0;
    waveLive = 0;
    waveKills = 0;
    waveWait = 80;
}

static void ResetPilot() {
    score = 0;
    credits = 0;
    ClearInventory();
    ammo = 8;
    gunLevel = 1;
    torpLevel = 0;
    rLevel = 0;
    boostMode = false;
    mapMode = false;
    diedMsg = 0;
    lootMsg = 0;
    shotWait = 0;
    torpWait = 0;
    dockAsk = 0;
    dockSel = 0;
    spawnWait = 20;
}

static void BeginGame(int seed) {
    if (seed < 0) seed = -seed;
    worldSeed = seed;
    srand((unsigned)seed);
    ClearActors();
    ResetPilot();
    if (racePick < 0 || racePick > 7) racePick = 0;
    playerRace = racePick;
    playerShip = playerRace + 1;
    InitUniverse();
    gameLive = true;
    SetMode(MODE_PLAY);
    sprintf(dockNote, "New galaxy. Seed %d. You fly as %s.", seed, RACE_NAME[playerRace]);
}

static bool SaveGame() {
    if (!gameLive) return false;
    StashCursor();
    wchar_t path[MAX_PATH];
    SaveFilePath(path, MAX_PATH);
    FILE* f = _wfopen(path, L"w");
    if (!f) return false;
    fprintf(f, "GSR2\n");
    fprintf(f, "seed %d\n", worldSeed);
    fprintf(f, "ship %f %f %f %f %f\n", shipX, shipY, shipAngle, velX, velY);
    fprintf(f, "docked %d\n", docked ? 1 : 0);
    fprintf(f, "star %d\n", closestStar);
    fprintf(f, "hull %f\n", hull);
    fprintf(f, "score %d\n", score);
    fprintf(f, "credits %d\n", credits);
    fprintf(f, "ammo %d\n", ammo);
    fprintf(f, "guns %d\n", gunLevel);
    fprintf(f, "torp %d\n", torpLevel);
    fprintf(f, "r %d\n", rLevel);
    fprintf(f, "playership %d\n", playerShip);
    fprintf(f, "race %d\n", playerRace);
    fprintf(f, "cursor %d %d\n", cursorId, cursorN);
    fprintf(f, "surface %d %d %d %f %f\n", onSurface ? 1 : 0, landStar, landP, surfX, surfY);
    fprintf(f, "flatopen %d\n", inFlat ? 1 : 0);
    for (int i = 0; i < INV_N; i++) {
        if (inv[i].id > 0 && inv[i].n > 0)
            fprintf(f, "inv %d %d %d\n", i, inv[i].id, inv[i].n);
    }
    for (int i = 0; i < EQ_N; i++) {
        if (equip[i].id > 0 && equip[i].n > 0)
            fprintf(f, "equip %d %d %d\n", i, equip[i].id, equip[i].n);
    }
    for (int i = 0; i < 9; i++) {
        if (craft[i].id > 0 && craft[i].n > 0)
            fprintf(f, "craft %d %d %d\n", i, craft[i].id, craft[i].n);
    }
    for (int i = 0; i < flatCount; i++) {
        fprintf(f, "flat %d %d\n", flats[i].star, flats[i].tier);
        for (int s = 0; s < SHOW_N; s++) {
            if (flats[i].show[s].id > 0 && flats[i].show[s].n > 0)
                fprintf(f, "show %d %d %d %d\n", flats[i].star, s, flats[i].show[s].id, flats[i].show[s].n);
        }
    }
    for (int i = 0; i < surfEditN; i++) {
        fprintf(f, "edit %u %d", surfEdit[i].key, (int)surfEdit[i].n);
        for (int k = 0; k < SURF_LAYERS; k++) fprintf(f, " %d", (int)surfEdit[i].id[k]);
        fprintf(f, "\n");
    }
    fclose(f);
    saveExists = true;
    return true;
}

static int ClampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool LoadGame() {
    wchar_t path[MAX_PATH];
    SaveFilePath(path, MAX_PATH);
    FILE* f = _wfopen(path, L"r");
    if (!f) return false;
    char line[256];
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        return false;
    }
    bool v2 = strncmp(line, "GSR2", 4) == 0;
    bool v1 = strncmp(line, "GSR1", 4) == 0;
    if (!v1 && !v2) {
        fclose(f);
        return false;
    }
    int seed = 0, dock = 1, star = 0, sc = 0, cr = 0, am = 8, guns = 1, torp = 0, rw = 0;
    int h0 = 0, h1 = 0, h2 = 0, h3 = 0;
    int shipId = 0, raceId = -1, curId = 0, curN = 0, surfOn = 0, lstar = 0, lp = 0, flatOpen = 0;
    float sx = 0, sy = 0, sa = 0, vx = 0, vy = 0, hu = 100, ssx = 32.5f, ssy = 32.5f;
    bool gotSeed = false;
    Stack loadInv[INV_N];
    Stack loadEquip[EQ_N];
    Stack loadCraft[9];
    Flat loadFlats[FLAT_MAX];
    int loadFlatCount = 0;
    memset(loadInv, 0, sizeof(loadInv));
    memset(loadEquip, 0, sizeof(loadEquip));
    memset(loadCraft, 0, sizeof(loadCraft));
    memset(loadFlats, 0, sizeof(loadFlats));
    while (fgets(line, sizeof(line), f)) {
        int a, b, c, d;
        if (sscanf(line, "seed %d", &seed) == 1) gotSeed = true;
        else if (sscanf(line, "ship %f %f %f %f %f", &sx, &sy, &sa, &vx, &vy) == 5) {}
        else if (sscanf(line, "docked %d", &dock) == 1) {}
        else if (sscanf(line, "star %d", &star) == 1) {}
        else if (sscanf(line, "hull %f", &hu) == 1) {}
        else if (sscanf(line, "score %d", &sc) == 1) {}
        else if (sscanf(line, "credits %d", &cr) == 1) {}
        else if (sscanf(line, "hold %d %d %d %d", &h0, &h1, &h2, &h3) == 4) {}
        else if (sscanf(line, "ammo %d", &am) == 1) {}
        else if (sscanf(line, "guns %d", &guns) == 1) {}
        else if (sscanf(line, "torp %d", &torp) == 1) {}
        else if (sscanf(line, "r %d", &rw) == 1) {}
        else if (sscanf(line, "playership %d", &shipId) == 1) {}
        else if (sscanf(line, "race %d", &raceId) == 1) {}
        else if (sscanf(line, "cursor %d %d", &curId, &curN) == 2) {}
        else if (sscanf(line, "surface %d %d %d %f %f", &surfOn, &lstar, &lp, &ssx, &ssy) == 5) {}
        else if (sscanf(line, "flatopen %d", &flatOpen) == 1) {}
        else if (sscanf(line, "inv %d %d %d", &a, &b, &c) == 3) {
            if (a >= 0 && a < INV_N && b > 0 && c > 0) { loadInv[a].id = b; loadInv[a].n = c; }
        } else if (sscanf(line, "equip %d %d %d", &a, &b, &c) == 3) {
            if (a >= 0 && a < EQ_N && b > 0 && c > 0) { loadEquip[a].id = b; loadEquip[a].n = 1; }
        } else if (sscanf(line, "craft %d %d %d", &a, &b, &c) == 3) {
            if (a >= 0 && a < 9 && b > 0 && c > 0) { loadCraft[a].id = b; loadCraft[a].n = c; }
        } else if (sscanf(line, "flat %d %d", &a, &b) == 2) {
            if (a >= 0 && a < MAX_STARS && loadFlatCount < FLAT_MAX) {
                Flat* have = NULL;
                for (int i = 0; i < loadFlatCount; i++) if (loadFlats[i].star == a) have = &loadFlats[i];
                if (!have) {
                    have = &loadFlats[loadFlatCount++];
                    memset(have, 0, sizeof(Flat));
                    have->star = a;
                }
                if (b < 1) b = 1;
                if (b > 4) b = 4;
                have->tier = b;
            }
        } else if (sscanf(line, "show %d %d %d %d", &a, &b, &c, &d) == 4) {
            Flat* have = NULL;
            for (int i = 0; i < loadFlatCount; i++) if (loadFlats[i].star == a) have = &loadFlats[i];
            if (!have && a >= 0 && a < MAX_STARS && loadFlatCount < FLAT_MAX) {
                have = &loadFlats[loadFlatCount++];
                memset(have, 0, sizeof(Flat));
                have->star = a;
                have->tier = 1;
            }
            if (have && b >= 0 && b < SHOW_N && c > 0 && d > 0) {
                have->show[b].id = c;
                have->show[b].n = d;
            }
        }
    }
    fclose(f);
    if (!gotSeed) return false;
    worldSeed = seed < 0 ? -seed : seed;
    srand((unsigned)worldSeed);
    ClearActors();
    ClearInventory();
    InitUniverse();
    memcpy(inv, loadInv, sizeof(inv));
    memcpy(equip, loadEquip, sizeof(equip));
    memcpy(craft, loadCraft, sizeof(craft));
    memcpy(flats, loadFlats, sizeof(flats));
    flatCount = loadFlatCount;
    if (!v2) {
        AddItem(IT_ORE, ClampInt(h0, 0, 64));
        AddItem(IT_SCRAP, ClampInt(h1, 0, 64));
        AddItem(IT_PARTS, ClampInt(h2, 0, 64));
        AddItem(IT_CARGO, ClampInt(h3, 0, 64));
    }
    score = sc;
    credits = cr < 0 ? 0 : cr;
    ammo = ClampInt(am, 0, 40);
    gunLevel = ClampInt(guns, 1, 5);
    torpLevel = ClampInt(torp, 0, 3);
    rLevel = ClampInt(rw, 0, 3);
    playerShip = ClampInt(shipId, 0, 8);
    if (raceId >= 0) playerRace = ClampInt(raceId, 0, 7);
    else if (playerShip >= 1 && playerShip <= 8) playerRace = playerShip - 1;
    else playerRace = 0;
    cursorId = curN > 0 ? curId : 0;
    cursorN = curN > 0 ? curN : 0;
    hull = hu;
    if (hull > 100) hull = 100;
    if (hull < 1) hull = 1;
    docked = dock != 0;
    closestStar = ClampInt(star, 0, MAX_STARS - 1);
    mapMode = false;
    dockAsk = 0;
    boostMode = false;
    onSurface = surfOn != 0;
    landStar = ClampInt(lstar, 0, MAX_STARS - 1);
    landP = ClampInt(lp, 0, MAX_PLANETS - 1);
    surfX = ssx;
    surfY = ssy;
    if (surfX < 1.0f || surfX > SURF_N - 1.0f) surfX = (float)(SURF_N / 2) + 4.5f;
    if (surfY < 1.0f || surfY > SURF_N - 1.0f) surfY = (float)(SURF_N / 2) + 4.5f;
    if (surfX > 32.0f && surfX < 33.0f && surfY > 32.0f && surfY < 33.0f) {
        surfX = (float)(SURF_N / 2) + 4.5f;
        surfY = surfX;
    }
    surfReady = false;
    inFlat = flatOpen != 0 && !onSurface && FindFlat(closestStar) != NULL;
    if (onSurface) docked = false;
    if (inFlat) docked = true;
    if (docked || onSurface) {
        if (docked) {
            shipX = StationX(closestStar);
            shipY = StationY(closestStar);
            velX = 0;
            velY = 0;
        }
    } else {
        shipX = sx;
        shipY = sy;
        shipAngle = sa;
        velX = vx;
        velY = vy;
    }
    FILE* ef = _wfopen(path, L"r");
    if (ef) {
        char eline[256];
        while (fgets(eline, sizeof(eline), ef)) {
            if (strncmp(eline, "edit ", 5) != 0 || surfEditN >= EDIT_MAX) continue;
            unsigned key = 0;
            int n = 0, a0 = 0, a1 = 0, a2 = 0, a3 = 0, a4 = 0, a5 = 0, a6 = 0, a7 = 0;
            if (sscanf(eline, "edit %u %d %d %d %d %d %d %d %d %d",
                &key, &n, &a0, &a1, &a2, &a3, &a4, &a5, &a6, &a7) != 10) continue;
            int ids[8] = {a0, a1, a2, a3, a4, a5, a6, a7};
            if (n < 0) n = 0;
            if (n > SURF_LAYERS) n = SURF_LAYERS;
            SurfEdit& e = surfEdit[surfEditN];
            memset(&e, 0, sizeof(e));
            e.key = key;
            e.n = (unsigned char)n;
            for (int k = 0; k < SURF_LAYERS; k++) e.id[k] = (unsigned char)(IsBlock(ids[k]) ? ids[k] : 0);
            surfEditN++;
        }
        fclose(ef);
    }
    gameLive = true;
    SetMode(MODE_PLAY);
    sprintf(dockNote, "Loaded. Seed %d.", worldSeed);
    return true;
}

static int MenuCount() {
    return gameLive ? 5 : 3;
}

static void OpenQuitAsk() {
    modeBeforeQuit = appMode;
    quitSel = 1;
    SetMode(MODE_QUIT);
}

static void DrawFront() {
    glViewport(0, 0, screenW, screenH);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, screenW, 0, screenH);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (appMode == MODE_RACE) {
        float pw = 440.0f;
        float ph = 540.0f;
        float px = ((float)screenW - pw) * 0.5f;
        float py = ((float)screenH - ph) * 0.5f;
        if (py < 8) py = 8;
        glDisable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glColor4f(0.03f, 0.06f, 0.1f, 0.94f);
        glBegin(GL_QUADS);
        glVertex2f(px, py);
        glVertex2f(px + pw, py);
        glVertex2f(px + pw, py + ph);
        glVertex2f(px, py + ph);
        glEnd();
        glColor3f(0.4f, 0.85f, 0.95f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(px, py);
        glVertex2f(px + pw, py);
        glVertex2f(px + pw, py + ph);
        glVertex2f(px, py + ph);
        glEnd();
        glColor3f(0.9f, 0.95f, 1.0f);
        glRasterPos2i((int)px + 28, (int)py + (int)ph - 36);
        GlPrint("WHO ARE YOU");
        int face = -1;
        if (racePick >= 0 && racePick < 8) face = FindSprite(RACE_FACE[racePick]);
        if (face >= 0) DrawSprite(face, px + pw * 0.5f, py + 250.0f, 210.0f, 262.0f, 0);
        float rr, gg, bb;
        RaceRgb(racePick, rr, gg, bb);
        glColor3f(rr, gg, bb);
        glRasterPos2i((int)px + 28, (int)py + 78);
        if (racePick >= 0 && racePick < 8) GlPrint(RACE_NAME[racePick]);
        glColor3f(0.6f, 0.75f, 0.8f);
        glRasterPos2i((int)px + 28, (int)py + 28);
        GlPrint("Left / Right.  Enter continues.  Esc back.");
        return;
    }

    float pw = 560.0f;
    float ph = 420.0f;
    float px = ((float)screenW - pw) * 0.5f;
    float py = ((float)screenH - ph) * 0.5f;
    if (py < 8) py = 8;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.03f, 0.06f, 0.1f, 0.94f);
    glBegin(GL_QUADS);
    glVertex2f(px, py);
    glVertex2f(px + pw, py);
    glVertex2f(px + pw, py + ph);
    glVertex2f(px, py + ph);
    glEnd();
    glColor3f(0.4f, 0.85f, 0.95f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(px, py);
    glVertex2f(px + pw, py);
    glVertex2f(px + pw, py + ph);
    glVertex2f(px, py + ph);
    glEnd();

    char line[180];
    glColor3f(0.9f, 0.95f, 1.0f);
    glRasterPos2i((int)px + 28, (int)py + (int)ph - 40);
    if (appMode == MODE_QUIT) GlPrint("QUIT");
    else if (appMode == MODE_SEED) GlPrint("NEW GAME");
    else GlPrint("GSR");

    if (appMode == MODE_QUIT) {
        glColor3f(1.0f, 0.95f, 0.85f);
        glRasterPos2i((int)px + 28, (int)py + (int)ph - 90);
        GlPrint("Are you sure you want to quit?");
        const char* opts[2] = {"Yes, quit", "No, go back"};
        for (int i = 0; i < 2; i++) {
            float ly = py + ph - 160 - i * 36;
            if (quitSel == i) {
                glColor4f(0.15f, 0.4f, 0.5f, 0.95f);
                glBegin(GL_QUADS);
                glVertex2f(px + 20, ly - 8);
                glVertex2f(px + pw - 20, ly - 8);
                glVertex2f(px + pw - 20, ly + 22);
                glVertex2f(px + 20, ly + 22);
                glEnd();
                glColor3f(1, 1, 1);
            } else {
                glColor3f(0.75f, 0.8f, 0.75f);
            }
            glRasterPos2i((int)px + 32, (int)ly);
            GlPrint(opts[i]);
        }
        glColor3f(0.6f, 0.75f, 0.8f);
        glRasterPos2i((int)px + 28, (int)py + 28);
        GlPrint("Enter confirms.  Esc or N stays.");
        return;
    }

    if (appMode == MODE_SEED) {
        glColor3f(0.75f, 0.9f, 0.75f);
        glRasterPos2i((int)px + 28, (int)py + (int)ph - 90);
        GlPrint("Type a seed number, then Enter.");
        glColor3f(1, 1, 1);
        glRasterPos2i((int)px + 28, (int)py + (int)ph - 140);
        if (seedLen > 0) sprintf(line, "Seed: %s", seedText);
        else sprintf(line, "Seed: (empty uses a random one)");
        GlPrint(line);
        glColor3f(1.0f, 0.85f, 0.4f);
        glRasterPos2i((int)px + 28, (int)py + 80);
        GlPrint(menuNote);
        glColor3f(0.6f, 0.75f, 0.8f);
        glRasterPos2i((int)px + 28, (int)py + 28);
        GlPrint("Backspace deletes.  Esc returns to the menu.");
        return;
    }

    glColor3f(0.7f, 0.85f, 0.75f);
    glRasterPos2i((int)px + 28, (int)py + (int)ph - 72);
    GlPrint(menuNote);

    const char* items[5];
    int n = 0;
    if (gameLive) items[n++] = "Continue";
    items[n++] = "New game";
    if (gameLive) items[n++] = "Save";
    items[n++] = saveExists ? "Load saved game" : "Load saved game   (none yet)";
    items[n++] = "Quit";
    if (menuSel >= n) menuSel = 0;
    for (int i = 0; i < n; i++) {
        float ly = py + ph - 130 - i * 34;
        if (menuSel == i) {
            glColor4f(0.15f, 0.4f, 0.5f, 0.95f);
            glBegin(GL_QUADS);
            glVertex2f(px + 20, ly - 8);
            glVertex2f(px + pw - 20, ly - 8);
            glVertex2f(px + pw - 20, ly + 22);
            glVertex2f(px + 20, ly + 22);
            glEnd();
            glColor3f(1, 1, 1);
        } else {
            glColor3f(0.75f, 0.8f, 0.75f);
        }
        glRasterPos2i((int)px + 32, (int)ly);
        GlPrint(items[i]);
    }
    glColor3f(0.6f, 0.75f, 0.8f);
    glRasterPos2i((int)px + 28, (int)py + 28);
    if (gameLive) GlPrint("Up / Down, Enter.  Esc continues at the station.");
    else GlPrint("Up / Down, Enter.  Esc asks before quitting.");
}

static int TypedSeed() {
    if (seedLen <= 0) return (int)(time(NULL) & 0x7fffffff);
    int v = 0;
    for (int i = 0; i < seedLen; i++) v = v * 10 + (seedText[i] - '0');
    return v;
}

static void ActivateMenu() {
    int n = MenuCount();
    if (menuSel < 0 || menuSel >= n) return;
    int action;
    if (gameLive) action = menuSel;
    else action = menuSel + 1;
    if (!gameLive && action >= 2) action++;
    // gameLive: 0 continue, 1 new, 2 save, 3 load, 4 quit
    // no game: menu 0 new, 1 load, 2 quit maps to actions 1, 3, 4
    if (action == 0) {
        SetMode(MODE_PLAY);
        return;
    }
    if (action == 1) {
        seedLen = 0;
        seedText[0] = 0;
        racePick = 0;
        sprintf(menuNote, "Pick who you are, then a seed. The same seed is the same galaxy.");
        SetMode(MODE_RACE);
        return;
    }
    if (action == 2) {
        if (SaveGame()) sprintf(menuNote, "Saved. Seed %d. File is s:\\gsr\\saves\\gsr-save.txt", worldSeed);
        else sprintf(menuNote, "Could not write the save.");
        return;
    }
    if (action == 3) {
        if (!LoadGame()) sprintf(menuNote, "No save file yet.");
        return;
    }
    OpenQuitAsk();
}

static void HandleFrontKey(WPARAM key) {
    if (appMode == MODE_QUIT) {
        if (key == VK_UP || key == VK_DOWN) quitSel = 1 - quitSel;
        else if (key == VK_RETURN) {
            if (quitSel == 0) PostQuitMessage(0);
            else SetMode(modeBeforeQuit);
        } else if (key == 'Y') PostQuitMessage(0);
        else if (key == 'N' || key == VK_ESCAPE || key == VK_RIGHT) SetMode(modeBeforeQuit);
        else if (key == VK_LEFT) PostQuitMessage(0);
        return;
    }
    if (appMode == MODE_RACE) {
        if (key == VK_LEFT || key == VK_UP) racePick = (racePick + 7) % 8;
        else if (key == VK_RIGHT || key == VK_DOWN) racePick = (racePick + 1) % 8;
        else if (key == VK_RETURN) {
            seedLen = 0;
            seedText[0] = 0;
            sprintf(menuNote, "Enter starts. Esc goes back. The same seed is the same galaxy.");
            SetMode(MODE_SEED);
        } else if (key == VK_ESCAPE) {
            sprintf(menuNote, "New game asks who you are, then a number. The same seed builds the same galaxy.");
            SetMode(MODE_MENU);
        }
        return;
    }
    if (appMode == MODE_SEED) {
        if (key == VK_ESCAPE) {
            SetMode(MODE_RACE);
            return;
        }
        if (key == VK_RETURN) {
            BeginGame(TypedSeed());
            return;
        }
        if (key == VK_BACK && seedLen > 0) {
            seedLen--;
            seedText[seedLen] = 0;
            return;
        }
        int digit = -1;
        if (key >= '0' && key <= '9') digit = (int)key - '0';
        if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) digit = (int)key - VK_NUMPAD0;
        if (digit >= 0 && seedLen < 9) {
            seedText[seedLen++] = (char)('0' + digit);
            seedText[seedLen] = 0;
        }
        return;
    }
    int n = MenuCount();
    if (key == VK_UP) menuSel = (menuSel + n - 1) % n;
    else if (key == VK_DOWN) menuSel = (menuSel + 1) % n;
    else if (key == VK_RETURN) ActivateMenu();
    else if (key == VK_ESCAPE) {
        if (gameLive) SetMode(MODE_PLAY);
        else OpenQuitAsk();
    }
}

static void OpenPauseMenu() {
    RefreshSaveFlag();
    menuSel = 0;
    SetMode(MODE_MENU);
}

static void HandlePlayKey(WPARAM wParam) {
    if (wParam == VK_ESCAPE) {
        if (onSurface) {
            LaunchSurface();
            return;
        }
        if (inFlat) {
            inFlat = false;
            sprintf(dockNote, "Back on the dock.");
            return;
        }
        if (docked && dockAsk) {
            HandleDockKey(wParam);
            return;
        }
        if (docked) OpenPauseMenu();
        else RecallToStation();
        return;
    }
    if (onSurface) {
        if (wParam == VK_SPACE) MineAt((int)surfX, (int)surfY);
        else if (wParam == 'F') PlaceAt((int)surfX + faceDx, (int)surfY + faceDy);
        else if (wParam == 'L') LaunchSurface();
        return;
    }
    if (inFlat) return;
    if (wParam == 'I') {
        if (!docked) invOpen = !invOpen;
        return;
    }
    if (wParam == 'L') {
        if (!docked) TryLand();
        return;
    }
    if (docked && (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT
        || wParam == VK_RIGHT || wParam == VK_RETURN || wParam == 'Y' || wParam == 'N')) {
        HandleDockKey(wParam);
        return;
    }
    if (wParam == 'M') mapMode = !mapMode;
    else if (wParam == VK_TAB) boostMode = !boostMode;
    else if (wParam == 'X') { velX = 0; velY = 0; }
    else if (wParam == 'G') showPics = !showPics;
    else if (wParam == 'F') {
        if (docked) LeaveDock();
        else if (CanDock()) EnterDock();
    }
    else if (wParam == 'R') FireTorpedo();
}

static void UpdateMinePing() {
    if (pingWait > 0) pingWait--;
    if (docked || onSurface || inFlat) return;
    float best = 1.0e9f;
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].on || enemies[i].kind != EK_MINE) continue;
        float dx = WrapDelta(enemies[i].x, shipX);
        float dy = WrapDelta(enemies[i].y, shipY);
        float d = sqrtf(dx * dx + dy * dy);
        if (d < best) best = d;
    }
    if (best > 22.0f || pingWait > 0) return;
    float gain = 0.45f;
    int gap = 25;
    if (best < 6.0f) { gap = 7; gain = 0.80f; }
    else if (best < 11.0f) { gap = 13; gain = 0.62f; }
    PlaySnd(SND_BPIP1, gain);
    pingWait = gap;
}

static void TapKey(WPARAM key) {
    if (appMode == MODE_PLAY) HandlePlayKey(key);
    else HandleFrontKey(key);
}

static void PadRepeat(int dir, int& hold, int& sign, WPARAM negKey, WPARAM posKey) {
    if (dir == 0) { hold = 0; sign = 0; return; }
    if (dir != sign) { hold = 0; sign = dir; }
    bool fire = (hold == 0) || (hold >= 14 && (hold % 5) == 0);
    hold++;
    if (fire) TapKey(dir < 0 ? negKey : posKey);
}

static void ApplyPad() {
    if (!padOn) {
        navHoldV = navHoldH = 0;
        navSignV = navSignH = 0;
        return;
    }
    if (appMode != MODE_PLAY) {
        if (appMode == MODE_QUIT) {
            if (PadEdge(XINPUT_GAMEPAD_DPAD_UP) || PadEdge(XINPUT_GAMEPAD_DPAD_DOWN)
                || PadEdge(XINPUT_GAMEPAD_DPAD_LEFT) || PadEdge(XINPUT_GAMEPAD_DPAD_RIGHT)) {
                HandleFrontKey(VK_UP);
            }
        } else if (appMode == MODE_RACE) {
            if (PadEdge(XINPUT_GAMEPAD_DPAD_LEFT) || PadEdge(XINPUT_GAMEPAD_DPAD_UP)) HandleFrontKey(VK_LEFT);
            if (PadEdge(XINPUT_GAMEPAD_DPAD_RIGHT) || PadEdge(XINPUT_GAMEPAD_DPAD_DOWN)) HandleFrontKey(VK_RIGHT);
        } else if (appMode != MODE_SEED) {
            if (PadEdge(XINPUT_GAMEPAD_DPAD_UP)) HandleFrontKey(VK_UP);
            if (PadEdge(XINPUT_GAMEPAD_DPAD_DOWN)) HandleFrontKey(VK_DOWN);
            if (PadEdge(XINPUT_GAMEPAD_DPAD_LEFT)) HandleFrontKey(VK_LEFT);
            if (PadEdge(XINPUT_GAMEPAD_DPAD_RIGHT)) HandleFrontKey(VK_RIGHT);
        }
        if (PadEdge(XINPUT_GAMEPAD_A)) HandleFrontKey(VK_RETURN);
        if (PadEdge(XINPUT_GAMEPAD_B) || PadEdge(XINPUT_GAMEPAD_START)) HandleFrontKey(VK_ESCAPE);
        if (appMode == MODE_QUIT) {
            int d = 0;
            if (padLY > 0.55f || padLX < -0.55f) d = -1;
            else if (padLY < -0.55f || padLX > 0.55f) d = 1;
            PadRepeat(d, navHoldV, navSignV, VK_UP, VK_UP);
        } else if (appMode == MODE_RACE) {
            int d = 0;
            if (fabsf(padLX) >= fabsf(padLY)) {
                if (padLX > 0.55f) d = 1;
                else if (padLX < -0.55f) d = -1;
            } else if (padLY > 0.55f) d = -1;
            else if (padLY < -0.55f) d = 1;
            PadRepeat(d, navHoldH, navSignH, VK_LEFT, VK_RIGHT);
        } else if (appMode == MODE_MENU) {
            int v = 0;
            if (padLY > 0.55f) v = 1;
            else if (padLY < -0.55f) v = -1;
            PadRepeat(v, navHoldV, navSignV, VK_DOWN, VK_UP);
        }
        return;
    }
    if (PadEdge(XINPUT_GAMEPAD_START)) {
        OpenPauseMenu();
        return;
    }
    if (onSurface) {
        if (PadEdge(XINPUT_GAMEPAD_B)) HandlePlayKey(VK_ESCAPE);
        if (rtDown && !rtWas) HandlePlayKey(VK_SPACE);
        if (PadEdge(XINPUT_GAMEPAD_A) || PadEdge(XINPUT_GAMEPAD_X)) HandlePlayKey('F');
        if (PadEdge(XINPUT_GAMEPAD_Y)) HandlePlayKey('L');
        return;
    }
    if (inFlat) {
        if (PadEdge(XINPUT_GAMEPAD_B)) HandlePlayKey(VK_ESCAPE);
        return;
    }
    if (docked) {
        if (PadEdge(XINPUT_GAMEPAD_B)) HandlePlayKey(VK_ESCAPE);
        if (PadEdge(XINPUT_GAMEPAD_DPAD_UP)) HandlePlayKey(VK_UP);
        if (PadEdge(XINPUT_GAMEPAD_DPAD_DOWN)) HandlePlayKey(VK_DOWN);
        if (PadEdge(XINPUT_GAMEPAD_DPAD_LEFT)) HandlePlayKey(VK_LEFT);
        if (PadEdge(XINPUT_GAMEPAD_DPAD_RIGHT)) HandlePlayKey(VK_RIGHT);
        if (PadEdge(XINPUT_GAMEPAD_A)) HandlePlayKey(VK_RETURN);
        if (!dockAsk && PadEdge(XINPUT_GAMEPAD_Y)) HandlePlayKey('F');
        int v = 0;
        if (padLY > 0.55f) v = 1;
        else if (padLY < -0.55f) v = -1;
        PadRepeat(v, navHoldV, navSignV, VK_DOWN, VK_UP);
        return;
    }
    navHoldV = 0;
    navSignV = 0;
    if (PadEdge(XINPUT_GAMEPAD_B)) HandlePlayKey(VK_ESCAPE);
    if (PadEdge(XINPUT_GAMEPAD_Y)) HandlePlayKey('M');
    if (PadEdge(XINPUT_GAMEPAD_BACK)) HandlePlayKey('I');
    if (PadEdge(XINPUT_GAMEPAD_X) || (ltDown && !ltWas)) HandlePlayKey('R');
    if (PadEdge(XINPUT_GAMEPAD_A)) {
        if (CanDock()) HandlePlayKey('F');
        else HandlePlayKey('L');
    }
    if (PadEdge(XINPUT_GAMEPAD_LEFT_THUMB)) HandlePlayKey(VK_TAB);
}

static void Frame() {
    PollPad();
    ApplyPad();
    bool flightBed = appMode == MODE_PLAY && !docked && !onSurface && !inFlat;
    AudioBeds(flightBed, flightBed && (keys['W'] || boostMode || padLY > 0.22f), boostMode);
    if (appMode != MODE_PLAY) {
        DrawFront();
        return;
    }
    if (onSurface) {
        UpdateSurface();
        if (hull <= 0) {
            onSurface = false;
            UpdateClosest();
            EnterDock();
            sprintf(dockNote, "The surface tore the hull. Back at the station.");
            diedMsg = 180;
        } else {
            DrawSurface();
            return;
        }
    }
    if (inFlat) {
        DrawFlatRoom();
        return;
    }
    UpdateClosest();
    UpdateShip();
    if (shotWait > 0) shotWait--;
    if (torpWait > 0) torpWait--;
    if (hostilePip > 0) hostilePip--;
    if (!docked && !invOpen && (keys[VK_SPACE] || rtDown) && shotWait == 0) {
        FirePlayerGuns();
        shotWait = 8;
    }
    UpdateWaves();
    UpdateEnemies();
    UpdateMinePing();
    MaintainRocks();
    UpdateShots();
    UpdatePickups();
    if (hull <= 0) {
        UpdateClosest();
        EnterDock();
        sprintf(dockNote, "Hull gone. Back at the station.");
        diedMsg = 180;
    }
    if (diedMsg > 0) diedMsg--;

    float aspect = screenH > 0 ? (float)screenW / (float)screenH : 1.6f;
    float half = mapMode ? MAP_HALF : 15.0f;
    glViewport(0, 0, screenW, screenH);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(-half * aspect, half * aspect, -half, half);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    DrawStarfield(half, aspect);
    glTranslatef(-shipX, -shipY, 0);
    DrawWorld(half);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, screenW, 0, screenH);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    DrawHud();
}

static bool InBox(const float* b, float x, float y) {
    return x >= b[0] && y >= b[1] && x <= b[0] + b[2] && y <= b[1] + b[3];
}

static int HitBoxes(float boxes[][4], int n, float x, float y) {
    for (int i = 0; i < n; i++) {
        if (boxes[i][2] <= 1.0f || boxes[i][3] <= 1.0f) continue;
        if (InBox(boxes[i], x, y)) return i;
    }
    return -1;
}

static int HitItem(float x, float y);

static bool PointerDown(bool right) {
    if (dockAsk) return false;
    float x = (float)mouseX;
    float y = (float)mouseY;
    bool bag = onSurface || inFlat || invOpen || docked;
    if (bag) {
        int s = HitBoxes(slotBox, INV_N, x, y);
        if (s >= 0) {
            ClickStack(inv[s], right, false);
            return true;
        }
        int e = HitBoxes(equipBox, EQ_N, x, y);
        if (e >= 0) {
            if (cursorN > 0 && EquipKind(cursorId) != e) {
                sprintf(dockNote, "That piece fits a different slot.");
                return true;
            }
            ClickStack(equip[e], right, true);
            return true;
        }
    }
    if (inFlat) {
        int c = HitBoxes(craftBox, 9, x, y);
        if (c >= 0) {
            ClickStack(craft[c], right, false);
            return true;
        }
        Flat* f = FindFlat(closestStar);
        int shown = f ? ShowCount(*f) : 0;
        int h = HitBoxes(showBox, shown, x, y);
        if (h >= 0 && f) {
            ClickStack(f->show[h], right, false);
            return true;
        }
        if (!right && InBox(craftBtn, x, y)) {
            TryCraft();
            return true;
        }
        if (!right && InBox(expandBtn, x, y)) {
            ExpandFlat();
            return true;
        }
    }
    if (onSurface) {
        int tx = 0, ty = 0;
        if (PickSurfaceTile(x, y, tx, ty)) {
            if (right) PlaceAt(tx, ty);
            else MineAt(tx, ty);
            return true;
        }
    }
    if (docked && !inFlat && !right) {
        if (InBox(sellBox, x, y)) {
            if (cursorId >= 1 && cursorId <= TRADE_N && cursorN > 0) {
                SellStack(cursorId, cursorN);
                cursorId = 0;
                cursorN = 0;
            } else if (cursorN > 0) {
                sprintf(dockNote, "The station buys trade goods only.");
            }
            return true;
        }
        for (int g = 0; g < TRADE_N; g++) {
            if (InBox(marketBox[g], x, y)) {
                BuyOne(g);
                return true;
            }
        }
        int item = HitItem(x, y);
        if (item >= 0) {
            dockSel = item;
            ActivateDockItem();
            return true;
        }
    }
    return false;
}

static int HitItem(float x, float y) {
    if (dockAsk) return -1;
    for (int i = 0; i < DOCK_ROWS; i++) {
        if (InBox(itemBox[i], x, y)) return i;
    }
    return -1;
}

static void SetMouse(LPARAM lp) {
    mouseX = (int)(short)LOWORD(lp);
    mouseY = screenH - (int)(short)HIWORD(lp);
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE:
        screenW = LOWORD(lParam);
        screenH = HIWORD(lParam);
        if (screenW < 1) screenW = 1;
        if (screenH < 1) screenH = 1;
        return 0;
    case WM_MOUSEMOVE:
        SetMouse(lParam);
        return 0;
    case WM_LBUTTONDOWN:
        SetMouse(lParam);
        if (appMode != MODE_PLAY) return 0;
        PointerDown(false);
        return 0;
    case WM_LBUTTONUP:
        SetMouse(lParam);
        return 0;
    case WM_RBUTTONDOWN:
        SetMouse(lParam);
        if (appMode != MODE_PLAY) return 0;
        PointerDown(true);
        return 0;
    case WM_KEYDOWN:
        if (wParam < 256) keys[wParam] = true;
        if (lParam & (1 << 30)) return 0;
        if (appMode != MODE_PLAY) HandleFrontKey(wParam);
        else HandlePlayKey(wParam);
        return 0;
    case WM_KEYUP:
        if (wParam < 256) keys[wParam] = false;
        return 0;
    case WM_CLOSE:
        OpenQuitAsk();
        return 0;
    case WM_DESTROY:
        return 0;
    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
}

static void EnableGL(HWND hWnd, HDC* dc, HGLRC* rc) {
    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 16;
    pfd.iLayerType = PFD_MAIN_PLANE;
    *dc = GetDC(hWnd);
    int fmt = ChoosePixelFormat(*dc, &pfd);
    SetPixelFormat(*dc, fmt, &pfd);
    *rc = wglCreateContext(*dc);
    wglMakeCurrent(*dc, *rc);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPointSize(2.0f);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmd, int show) {
    checkOnly = cmd && strstr(cmd, "--check") != NULL;
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    wcscpy(exeDir, exePath);
    wchar_t* slash = wcsrchr(exeDir, L'\\');
    if (slash) *slash = 0;

    Gdiplus::GdiplusStartupInput gdiIn;
    ULONG_PTR gdiToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiToken, &gdiIn, NULL) != Gdiplus::Ok) return 1;

    srand((unsigned)time(NULL));
    WNDCLASS wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "GSR";
    RegisterClass(&wc);

    int winW = checkOnly ? 640 : GetSystemMetrics(SM_CXSCREEN) - 40;
    int winH = checkOnly ? 480 : GetSystemMetrics(SM_CYSCREEN) - 80;
    if (winW < 640) winW = 640;
    if (winH < 480) winH = 480;
    HWND hWnd = CreateWindow("GSR", "GSR Space Rocks",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        20, 20, winW, winH, NULL, NULL, hInst, NULL);
    HDC dc = NULL;
    HGLRC rc = NULL;
    EnableGL(hWnd, &dc, &rc);
    RECT client;
    GetClientRect(hWnd, &client);
    screenW = client.right - client.left;
    screenH = client.bottom - client.top;
    BuildFont(dc);
    LoadAllPictures();
    WritePictureLog();
    StartAudio();

    if (checkOnly) {
        InitUniverse();
        if (!SurfaceAxesOk()) {
            fprintf(stderr, "surface axes failed\n");
            wglMakeCurrent(NULL, NULL);
            wglDeleteContext(rc);
            ReleaseDC(hWnd, dc);
            DestroyWindow(hWnd);
            ShutdownAudio();
            Gdiplus::GdiplusShutdown(gdiToken);
            return 3;
        }
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(rc);
        ReleaseDC(hWnd, dc);
        DestroyWindow(hWnd);
        ShutdownAudio();
        Gdiplus::GdiplusShutdown(gdiToken);
        return spriteCount > 0 ? 0 : 2;
    }
    RefreshSaveFlag();

    ShowWindow(hWnd, show);
    MSG msg;
    clock_t last = clock();
    while (true) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                wglMakeCurrent(NULL, NULL);
                wglDeleteContext(rc);
                ReleaseDC(hWnd, dc);
                DestroyWindow(hWnd);
                ShutdownAudio();
                Gdiplus::GdiplusShutdown(gdiToken);
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        clock_t now = clock();
        if ((now - last) * 1000 / CLOCKS_PER_SEC >= TICK_MS) {
            last = now;
            Frame();
            SwapBuffers(dc);
        } else {
            Sleep(1);
        }
    }
}
