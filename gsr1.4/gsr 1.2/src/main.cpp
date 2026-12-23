// GSR: Windows build of Space Rocks.
// Loads every PNG in s:\gsr\pictures and drops the Android enemies in as you fly.
//
// W/S thrust   A/D turn   Q/E slide   Tab boost   Space fire
// M map        F dock     X stop      G picture list   Esc quit

#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#ifndef PROPID
typedef unsigned long PROPID;
#endif
#include <gl/gl.h>
#include <gl/glu.h>
#include <gdiplus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <vector>

static const float PI = 3.14159265f;
static const float UNISCALE = 8000.0f;
static const int MAX_STARS = 200;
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
    int sunLook;
};

struct Enemy {
    bool on;
    Kind kind;
    float x, y, ang, speed, size, spin;
    int life, cool, boom, hitWait, sprite;
    int home;
};

struct Shot {
    bool on;
    bool hostile;
    float x, y, vx, vy;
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
static float hull = 100;
static int score = 0;
static int ore = 0;
static int gunLevel = 1;
static int dockSel = 0;
static int dockAsk = 0;
static char dockNote[96] = "Hull restored";
static int closestStar = 0;
static int spawnWait = 20;
static int diedMsg = 0;
static int shotWait = 0;
static bool mapMode = false;
static bool docked = true;
static bool boostMode = false;
static bool showPics = true;
static bool keys[256];

static int screenW = 1280;
static int screenH = 720;
static GLuint fontBase = 0;
static bool checkOnly = false;

struct DustStar {
    float u, v;
    float depth;
    float bright;
    float tint;
    float size;
};

static const int DUST_COUNT = 260;
static DustStar dust[DUST_COUNT];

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

    if (!SkipColorKey(name)) ColorKey(rgba, w, h);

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
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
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
    int ship = FindSprite("mrmk3t");
    if (ship >= 0) {
        float w = mapMode ? 34.0f : 6.2f;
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

static const char* DRONE_ART[] = {"ddrone", "g1", "g2", "g3", "dcg"};
static const char* HK_ART[] = {"hkdrone", "bullhk", "g4", "gqs1"};
static const char* BOSS_ART[] = {"enship", "bull", "bullblu", "bullgb"};
static const char* TRADER_ART[] = {
    "tttblu", "tradershipw", "star", "stark", "starg", "starf", "stara",
    "starb", "staro", "starm", "stargr", "startt", "stardd", "starhk", "starbs", "starfp", "starmr"
};
static const char* ROCK_ART[] = {
    "rockl1", "rockl2", "rockl3", "rockm1", "rockm2", "rockm3",
    "rocks1", "rocks2", "rocks3", "srock", "ore"
};
static const char* MINE_ART[] = {"tmine100", "uimine25", "uimine50", "uimine75"};
static const char* SUN_ART[] = {"sun1", "a70sun"};
static const char* PLANET_ART[] = {"eart", "newmoon", "moon1", "nmoon", "bh1", "a47"};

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
        e.speed = 0.85f;
        e.size = 2.0f;
        e.life = 1;
        e.sprite = PickSprite(DRONE_ART, 5, 16);
        break;
    case EK_HK:
        e.speed = 1.15f;
        e.size = 2.3f;
        e.life = 3;
        e.cool = 40 + rand() % 40;
        e.sprite = PickSprite(HK_ART, 4, 16);
        break;
    case EK_BOSS:
        e.speed = 0.38f;
        e.size = 5.6f;
        e.life = 10;
        e.cool = 60;
        e.sprite = PickSprite(BOSS_ART, 4, 16);
        break;
    case EK_TRADER:
        e.speed = 0.28f;
        e.size = 3.6f;
        e.life = 2;
        e.sprite = PickSprite(TRADER_ART, 17, 16);
        break;
    case EK_MINE:
        e.speed = 0;
        e.size = 1.7f;
        e.life = 1;
        e.sprite = PickSprite(MINE_ART, 4, 16);
        break;
    case EK_ROCK:
        e.speed = 0.03f + (rand() % 8) * 0.01f;
        e.size = 1.5f + (rand() % 18) * 0.12f;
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

static void SpawnAhead() {
    Kind order[5] = {EK_DRONE, EK_HK, EK_MINE, EK_TRADER, EK_BOSS};
    int weights[5] = {36, 26, 16, 16, 6};
    for (int attempt = 0; attempt < 6; attempt++) {
        int roll = rand() % 100;
        int acc = 0;
        Kind k = EK_DRONE;
        for (int i = 0; i < 5; i++) {
            acc += weights[i];
            if (roll < acc) { k = order[i]; break; }
        }
        float face = shipAngle * PI / 180.0f;
        float spread;
        if ((rand() % 100) < 70) spread = ((rand() % 70) - 35) * PI / 180.0f;
        else spread = (rand() % 360) * PI / 180.0f;
        float dist = 26.0f + (float)(rand() % 16);
        float x = shipX + cosf(face + spread) * dist;
        float y = shipY + sinf(face + spread) * dist;
        if (InStationZone(shipX, shipY)) return;
        if (InStationZone(x, y)) continue;
        if (SpawnKind(k, x, y)) return;
    }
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

static void FireShot(float x, float y, float angDeg, float speed, float addVx, float addVy, bool hostile, int life) {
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
        return;
    }
}

static void KillEnemy(Enemy& e, int points) {
    score += points;
    if (e.kind == EK_ROCK) ore++;
    e.kind = EK_BOOM;
    e.boom = 14;
    e.life = 0;
    e.speed = 0;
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
    return Len2(dx, dy) <= 10.0f * 10.0f;
}

static void UpdateShip() {
    if (docked) {
        velX = 0;
        velY = 0;
        shipX = StationX(closestStar);
        shipY = StationY(closestStar);
        return;
    }
    float rad = shipAngle * PI / 180.0f;
    float thrust = boostMode ? 0.075f : 0.018f;
    if (keys['W']) { velX += cosf(rad) * thrust; velY += sinf(rad) * thrust; }
    if (keys['S']) { velX -= cosf(rad) * thrust * 0.45f; velY -= sinf(rad) * thrust * 0.45f; }
    if (keys['A']) shipAngle += 3.2f;
    if (keys['D']) shipAngle -= 3.2f;
    if (keys['Q']) { velX += cosf(rad + PI * 0.5f) * 0.03f; velY += sinf(rad + PI * 0.5f) * 0.03f; }
    if (keys['E']) { velX += cosf(rad - PI * 0.5f) * 0.03f; velY += sinf(rad - PI * 0.5f) * 0.03f; }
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
        } else if (dist2 > 120.0f * 120.0f) {
            e.on = false;
            continue;
        }
        float want = atan2f(dy, dx) * 180.0f / PI;
        if (e.kind == EK_DRONE) TurnToward(e.ang, want, 3.4f);
        else if (e.kind == EK_HK) TurnToward(e.ang, want, 4.2f);
        else if (e.kind == EK_BOSS) TurnToward(e.ang, want, 1.1f);
        else if (e.kind == EK_ROCK) e.spin += 1.4f;

        if (e.kind != EK_MINE) {
            float r = e.ang * PI / 180.0f;
            e.x = WrapTo(e.x + cosf(r) * e.speed);
            e.y = WrapTo(e.y + sinf(r) * e.speed);
        } else {
            e.spin += 0.6f;
        }

        if (e.cool > 0) e.cool--;
        if (!docked && e.cool == 0 && (e.kind == EK_HK || e.kind == EK_BOSS)) {
            float adx = WrapDelta(e.x, shipX);
            float ady = WrapDelta(e.y, shipY);
            float face = atan2f(ady, adx) * 180.0f / PI;
            float diff = face - e.ang;
            while (diff > 180) diff -= 360;
            while (diff < -180) diff += 360;
            if (fabsf(diff) < 22.0f && Len2(adx, ady) < 40.0f * 40.0f) {
                FireShot(e.x, e.y, e.ang, e.kind == EK_BOSS ? 0.85f : 1.05f, 0, 0, true, 70);
                e.cool = (e.kind == EK_BOSS) ? 70 : 48;
                if (e.kind == EK_BOSS && (rand() % 3) == 0) {
                    SpawnKind(EK_DRONE, e.x, e.y);
                }
            }
        }

        if (!docked && e.hitWait == 0 && dist2 < (e.size + 1.3f) * (e.size + 1.3f)) {
            if (e.kind == EK_MINE) {
                hull -= 28;
                KillEnemy(e, 0);
            } else if (e.kind == EK_DRONE) {
                hull -= 12;
                e.hitWait = 30;
                KillEnemy(e, 15);
            } else if (e.kind == EK_HK) {
                hull -= 16;
                e.hitWait = 30;
            } else if (e.kind == EK_BOSS) {
                hull -= 8;
                e.hitWait = 25;
            } else if (e.kind == EK_ROCK) {
                hull -= 6;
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
        enemies[slot].speed = 0.012f + (rand() % 5) * 0.004f;
        have++;
    }
}

static int GunCost() {
    return gunLevel * gunLevel * 50;
}

static void EnterDock() {
    docked = true;
    dockAsk = 0;
    dockSel = 0;
    hull = 100;
    velX = 0;
    velY = 0;
    shipX = StationX(closestStar);
    shipY = StationY(closestStar);
    sprintf(dockNote, "Hull restored");
}

static void LeaveDock() {
    docked = false;
    dockAsk = 0;
}

static void ApplyDockYes() {
    if (dockAsk == 1) {
        int cost = GunCost();
        if (gunLevel < 5 && ore >= cost) {
            ore -= cost;
            gunLevel++;
            sprintf(dockNote, "Guns now %d", gunLevel);
        } else {
            sprintf(dockNote, "Not enough ore");
        }
    } else if (dockAsk == 2) {
        if (gunLevel > 1) {
            gunLevel--;
            score += 80;
            sprintf(dockNote, "Sold a gun. +80 points");
        }
    }
    dockAsk = 0;
}

static void ActivateDockItem() {
    if (dockSel == 0) {
        LeaveDock();
        return;
    }
    if (dockSel == 1) {
        if (gunLevel >= 5) {
            sprintf(dockNote, "Guns are already max");
            return;
        }
        if (ore < GunCost()) {
            sprintf(dockNote, "Need %d ore", GunCost());
            return;
        }
        dockAsk = 1;
        return;
    }
    if (gunLevel <= 1) {
        sprintf(dockNote, "Only one gun left");
        return;
    }
    dockAsk = 2;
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
    if (key == VK_UP) dockSel = (dockSel + 2) % 3;
    else if (key == VK_DOWN) dockSel = (dockSel + 1) % 3;
    else if (key == VK_RETURN) ActivateDockItem();
}

static void FirePlayerGuns() {
    int n = gunLevel;
    if (n < 1) n = 1;
    if (n > 5) n = 5;
    float step = 10.0f;
    float start = -step * (n - 1) * 0.5f;
    for (int i = 0; i < n; i++) {
        float ang = shipAngle + start + step * (float)i;
        float r = ang * PI / 180.0f;
        FireShot(shipX + cosf(r) * 2.0f, shipY + sinf(r) * 2.0f, ang, 1.9f, velX, velY, false, 55);
    }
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
            if (Len2(dx, dy) < 1.6f * 1.6f) {
                hull -= 8;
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
            if (Len2(dx, dy) <= (e.size * 0.55f + 0.6f) * (e.size * 0.55f + 0.6f)) {
                s.on = false;
                e.life--;
                if (e.life <= 0) {
                    int pts = 10;
                    if (e.kind == EK_DRONE) pts = 15;
                    else if (e.kind == EK_HK) pts = 30;
                    else if (e.kind == EK_BOSS) pts = 100;
                    else if (e.kind == EK_TRADER) pts = 20;
                    else if (e.kind == EK_MINE) pts = 10;
                    else if (e.kind == EK_ROCK) pts = 5;
                    KillEnemy(e, pts);
                }
                break;
            }
        }
    }
}

static void InitDust();

static void InitUniverse() {
    for (int i = 0; i < MAX_STARS; i++) {
        uni[i].x = (float)(rand() % (int)UNISCALE);
        uni[i].y = (float)(rand() % (int)UNISCALE);
        uni[i].size = 4.5f + (rand() % 40) * 0.1f;
        uni[i].planets = 1 + rand() % MAX_PLANETS;
        uni[i].sunLook = PickSprite(SUN_ART, 2, 8);
        for (int p = 0; p < uni[i].planets; p++) {
            uni[i].pa[p] = (float)(rand() % 360);
            uni[i].por[p] = uni[i].size + 8.0f + p * 7.0f + (rand() % 5);
            uni[i].ps[p] = 1.3f + (rand() % 4) * 0.4f;
            uni[i].spd[p] = 0.15f + (rand() % 10) * 0.04f;
            uni[i].look[p] = PickSprite(PLANET_ART, 6, 8);
        }
    }
    shipX = StationX(0);
    shipY = StationY(0);
    closestStar = 0;
    docked = true;
    hull = 100;
    InitDust();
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

static void DrawStarfield(float half, float aspect) {
    glDisable(GL_TEXTURE_2D);
    float spanX = half * aspect * 2.0f;
    float spanY = half * 2.0f;
    glBegin(GL_QUADS);
    for (int i = 0; i < DUST_COUNT; i++) {
        float slide = 0.0012f + dust[i].depth * 0.0065f;
        float pu = Frac01(dust[i].u - shipX * slide);
        float pv = Frac01(dust[i].v - shipY * slide);
        float x = (pu - 0.5f) * spanX;
        float y = (pv - 0.5f) * spanY;
        float s = half * 0.0022f * dust[i].size;
        float c = dust[i].bright;
        if (dust[i].tint < 0.15f) glColor3f(c * 0.75f, c * 0.85f, c);
        else if (dust[i].tint > 0.85f) glColor3f(c, c * 0.92f, c * 0.7f);
        else glColor3f(c, c, c);
        glVertex2f(x - s, y - s);
        glVertex2f(x + s, y - s);
        glVertex2f(x + s, y + s);
        glVertex2f(x - s, y + s);
    }
    glEnd();
}

static float SpriteFacing(const Enemy& e) {
    if (e.kind == EK_ROCK || e.kind == EK_MINE || e.kind == EK_BOOM) return e.spin;
    if (e.kind == EK_DRONE) return e.ang + 90.0f;
    return e.ang - 90.0f;
}

static void DrawWorld(float half) {
    float cull = mapMode ? half : 80.0f;
    int stationArt = FindSprite("sstation");

    for (int i = 0; i < MAX_STARS; i++) {
        float sx = shipX + WrapDelta(shipX, uni[i].x);
        float sy = shipY + WrapDelta(shipY, uni[i].y);
        if (fabsf(sx - shipX) > cull || fabsf(sy - shipY) > cull) continue;
        float sunSize = mapMode ? 36.0f : uni[i].size * 2.2f;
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
                    DrawSprite(uni[i].look[p], px, py, uni[i].ps[p] * 2.0f, uni[i].ps[p] * 2.0f, 0);
                }
            }
        }
        float stx = shipX + WrapDelta(shipX, StationX(i));
        float sty = shipY + WrapDelta(shipY, StationY(i));
        float stSize = mapMode ? 22.0f : 4.0f;
        if (stationArt >= 0) DrawSprite(stationArt, stx, sty, stSize, stSize, 0);
        if (i == closestStar) {
            glDisable(GL_TEXTURE_2D);
            glColor3f(0.2f, 0.9f, 1.0f);
            glBegin(GL_LINE_LOOP);
            float rad = mapMode ? 28.0f : 6.0f;
            for (int k = 0; k < 20; k++) {
                float a = k * 2.0f * PI / 20.0f;
                glVertex2f(stx + cosf(a) * rad, sty + sinf(a) * rad);
            }
            glEnd();
        }
    }

    int laser = FindSprite("lazred");
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (!shots[i].on) continue;
        float x = shipX + WrapDelta(shipX, shots[i].x);
        float y = shipY + WrapDelta(shipY, shots[i].y);
        float ang = atan2f(shots[i].vy, shots[i].vx) * 180.0f / PI - 90.0f;
        if (laser >= 0 && !mapMode) DrawSprite(laser, x, y, 0.12f, 2.5f, ang);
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
        float sz = mapMode ? (e.kind == EK_BOSS ? 40.0f : 18.0f) : e.size * 2.0f;
        DrawSprite(e.sprite, x, y, sz, sz, SpriteFacing(e));
        if (!mapMode && (e.kind == EK_BOSS || e.kind == EK_HK) && e.life > 0) {
            glDisable(GL_TEXTURE_2D);
            float maxLife = (e.kind == EK_BOSS) ? 10.0f : 3.0f;
            float frac = e.life / maxLife;
            float yb = y + e.size + 0.6f;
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

    float shipScale = mapMode ? 16.0f : 1.15f;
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
    float range = 86.0f;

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
    glColor3f(0.3f, 0.95f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(scx - 3, scy - 3);
    glVertex2f(scx + 3, scy - 3);
    glVertex2f(scx + 3, scy + 3);
    glVertex2f(scx - 3, scy + 3);
    glEnd();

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

static void DrawDockMenu() {
    float pw = 460.0f;
    float ph = dockAsk ? 340.0f : 300.0f;
    float px = ((float)screenW - pw) * 0.5f;
    float py = ((float)screenH - ph) * 0.5f;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glColor4f(0.03f, 0.06f, 0.1f, 0.92f);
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

    char line[128];
    glColor3f(0.9f, 0.95f, 1.0f);
    glRasterPos2i((int)px + 24, (int)py + (int)ph - 36);
    sprintf(line, "STATION %d", closestStar);
    GlPrint(line);

    glColor3f(0.75f, 0.9f, 0.75f);
    glRasterPos2i((int)px + 24, (int)py + (int)ph - 64);
    sprintf(line, "Ore %d    Score %d    Hull %d    Guns %d", ore, score, (int)hull, gunLevel);
    GlPrint(line);

    const char* items[3];
    char up[64];
    char down[64];
    sprintf(up, "Upgrade guns     cost %d ore", GunCost());
    sprintf(down, "Sell a gun       +80 points");
    items[0] = "Launch";
    items[1] = up;
    items[2] = down;

    for (int i = 0; i < 3; i++) {
        float ly = py + ph - 120 - i * 36;
        if (dockAsk == 0 && dockSel == i) {
            glColor4f(0.15f, 0.4f, 0.5f, 0.95f);
            glBegin(GL_QUADS);
            glVertex2f(px + 16, ly - 8);
            glVertex2f(px + pw - 16, ly - 8);
            glVertex2f(px + pw - 16, ly + 22);
            glVertex2f(px + 16, ly + 22);
            glEnd();
            glColor3f(1, 1, 1);
        } else {
            glColor3f(0.75f, 0.8f, 0.75f);
        }
        glRasterPos2i((int)px + 28, (int)ly);
        GlPrint(items[i]);
    }

    glColor3f(1.0f, 0.85f, 0.4f);
    glRasterPos2i((int)px + 24, (int)py + 78);
    GlPrint(dockNote);

    if (dockAsk) {
        glColor3f(1.0f, 0.95f, 0.85f);
        glRasterPos2i((int)px + 24, (int)py + 48);
        if (dockAsk == 1) sprintf(line, "You sure?  Cost %d ore", GunCost());
        else sprintf(line, "You sure?  80 points");
        GlPrint(line);
        glRasterPos2i((int)px + 24, (int)py + 22);
        GlPrint("Yes  (Left / Y / Enter)      No  (Right / N)");
    } else {
        glColor3f(0.6f, 0.75f, 0.8f);
        glRasterPos2i((int)px + 24, (int)py + 22);
        GlPrint("Up / Down to choose.  Enter to use.  F launches.");
    }
}

static void DrawHud() {
    glDisable(GL_TEXTURE_2D);
    char line[256];
    glColor3f(0.85f, 0.95f, 0.85f);
    glRasterPos2i(16, screenH - 28);
    sprintf(line, "Hull %d    Score %d    Ore %d    Pictures %d    Enemies %d",
        (int)hull, score, ore, spriteCount, CountKind(EK_DRONE) + CountKind(EK_HK) + CountKind(EK_BOSS)
        + CountKind(EK_TRADER) + CountKind(EK_MINE) + CountKind(EK_ROCK));
    GlPrint(line);

    glRasterPos2i(16, screenH - 52);
    GlPrint("W/S thrust  A/D turn  Q/E slide  Tab boost  Space fire  M map  F dock  X stop  G pictures  Esc quit");

    glColor3f(0.6f, 0.9f, 1.0f);
    glRasterPos2i(16, screenH - 76);
    if (docked) {
        GlPrint("Docked. Use the station menu. F launches. G shows pictures.");
    } else if (CanDock()) {
        GlPrint("Station in range. Press F to dock.");
    } else if (mapMode) {
        GlPrint("Map. Cyan ring is the nearest station. M returns to flight.");
    } else {
        sprintf(line, "Star %d. Guns %d. Asteroids stay in the belt around each station.", closestStar, gunLevel);
        GlPrint(line);
    }
    if (diedMsg > 0) {
        glColor3f(1.0f, 0.35f, 0.3f);
        glRasterPos2i(16, screenH - 100);
        GlPrint("Hull gone. You are back at the station.");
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
    if (docked) DrawDockMenu();
    if (showPics) DrawGallery(docked);
}

static void Frame() {
    UpdateClosest();
    UpdateShip();
    if (shotWait > 0) shotWait--;
    if (!docked && keys[VK_SPACE] && shotWait == 0) {
        FirePlayerGuns();
        shotWait = 8;
    }
    if (!docked) {
        spawnWait--;
        if (spawnWait <= 0) {
            SpawnAhead();
            spawnWait = 50;
        }
    }
    UpdateEnemies();
    MaintainRocks();
    UpdateShots();
    if (hull <= 0) {
        UpdateClosest();
        EnterDock();
        sprintf(dockNote, "Hull gone. Back at the station.");
        diedMsg = 180;
    }
    if (diedMsg > 0) diedMsg--;

    float aspect = screenH > 0 ? (float)screenW / (float)screenH : 1.6f;
    float half = mapMode ? 1600.0f : 24.0f;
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

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE:
        screenW = LOWORD(lParam);
        screenH = HIWORD(lParam);
        if (screenW < 1) screenW = 1;
        if (screenH < 1) screenH = 1;
        return 0;
    case WM_KEYDOWN:
        if (wParam < 256) keys[wParam] = true;
        if (lParam & (1 << 30)) return 0;
        if (docked && dockAsk && wParam == VK_ESCAPE) {
            HandleDockKey(wParam);
            return 0;
        }
        if (wParam == VK_ESCAPE) PostQuitMessage(0);
        else if (docked && (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT
            || wParam == VK_RIGHT || wParam == VK_RETURN || wParam == 'Y' || wParam == 'N')) {
            HandleDockKey(wParam);
        }
        else if (wParam == 'M') mapMode = !mapMode;
        else if (wParam == VK_TAB) boostMode = !boostMode;
        else if (wParam == 'X') { velX = 0; velY = 0; }
        else if (wParam == 'G') showPics = !showPics;
        else if (wParam == 'F') {
            if (docked) LeaveDock();
            else if (CanDock()) EnterDock();
        }
        return 0;
    case WM_KEYUP:
        if (wParam < 256) keys[wParam] = false;
        return 0;
    case WM_CLOSE:
        PostQuitMessage(0);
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
    InitUniverse();

    if (checkOnly) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(rc);
        ReleaseDC(hWnd, dc);
        DestroyWindow(hWnd);
        Gdiplus::GdiplusShutdown(gdiToken);
        return spriteCount > 0 ? 0 : 2;
    }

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
