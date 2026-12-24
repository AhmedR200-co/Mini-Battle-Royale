// Mini Battle Royale - Win32 + OpenGL 1.1 only
#define NOMINMAX
#define _USE_MATH_DEFINES
#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <vector>

struct State { float x, y, z, yaw, hp, zoneT; };
struct Player { State s; float seen; };
struct Box { float x, z, half, h; };

std::map<unsigned long long, Player> others;
std::vector<Box> boxes;
State me;
float pitch, vy, zoneT, now, cooldown, flashT;
const float ARENA = 40, D2R = float(M_PI) / 180;

float rnd(float a, float b) { return a + (b - a) * rand() / RAND_MAX; }
float zoneRadius() { return std::max(4.0f, 58 - std::max(0.0f, zoneT - 10) * 0.6f); }

// height of the highest box under a circle at (x,z)
float ground(float x, float z) {
    float g = 0;
    for (auto& b : boxes)
        if (fabsf(x - b.x) < b.half + 0.4f && fabsf(z - b.z) < b.half + 0.4f) g = std::max(g, b.h);
    return g;
}

void respawn() {
    do { me.x = rnd(-35, 35); me.z = rnd(-35, 35); } while (ground(me.x, me.z) > 0);
    me.y = 0; me.hp = 100; vy = 0;
}

void damage(float d) { if (me.hp > 0) { me.hp = std::max(0.0f, me.hp - d); flashT = 0.2f; } }

#ifdef USE_STEAM
#include "net.h"
Net* net;
#endif

// ray / box intersection (slab method)
bool rayBox(const float o[3], const float d[3], const float mn[3], const float mx[3], float& t) {
    float lo = 0, hi = 1000;
    for (int i = 0; i < 3; i++) {
        float inv = 1 / (d[i] == 0 ? 1e-6f : d[i]);
        float a = (mn[i] - o[i]) * inv, b = (mx[i] - o[i]) * inv;
        lo = std::max(lo, std::min(a, b));
        hi = std::min(hi, std::max(a, b));
    }
    t = lo;
    return lo <= hi;
}

float wallDistance(const float o[3], const float d[3]) {
    float best = 1000, t;
    for (auto& b : boxes) {
        float mn[3] = {b.x - b.half, 0, b.z - b.half}, mx[3] = {b.x + b.half, b.h, b.z + b.half};
        if (rayBox(o, d, mn, mx, t)) best = std::min(best, t);
    }
    return best;
}

void shoot() {
    float o[3] = {me.x, me.y + 1.6f, me.z};
    float d[3] = {sinf(me.yaw * D2R) * cosf(pitch * D2R), sinf(pitch * D2R),
                  -cosf(me.yaw * D2R) * cosf(pitch * D2R)};
    float best = wallDistance(o, d), t;
    unsigned long long target = 0;
    for (auto& p : others) {
        State& s = p.second.s;
        float mn[3] = {s.x - 0.4f, s.y, s.z - 0.4f}, mx[3] = {s.x + 0.4f, s.y + 1.8f, s.z + 0.4f};
        if (s.hp > 0 && rayBox(o, d, mn, mx, t) && t < best) { best = t; target = p.first; }
    }
    if (!target) return;
#ifdef USE_STEAM
    net->sendHit(target, 25);
#else
    others[target].s.hp -= 25;
#endif
}

bool key(int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }

void update(HWND w, float dt) {
    now += dt; zoneT += dt; cooldown -= dt; flashT -= dt;
    bool focus = GetForegroundWindow() == w;
    if (focus) {
        RECT r; GetWindowRect(w, &r);
        int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
        POINT m; GetCursorPos(&m); SetCursorPos(cx, cy);
        static bool first = true;
        if (!first) {
            me.yaw += (m.x - cx) * 0.12f;
            pitch = std::max(-85.0f, std::min(85.0f, pitch - (m.y - cy) * 0.12f));
        }
        first = false;
    }
    if (focus && me.hp > 0) {
        float f = float(key('W') - key('S')), s = float(key('D') - key('A'));
        float sn = sinf(me.yaw * D2R), cs = cosf(me.yaw * D2R), v = 7 * dt;
        float nx = me.x + (sn * f + cs * s) * v, nz = me.z + (-cs * f + sn * s) * v;
        if (fabsf(nx) < ARENA && ground(nx, me.z) <= me.y + 0.05f) me.x = nx;
        if (fabsf(nz) < ARENA && ground(me.x, nz) <= me.y + 0.05f) me.z = nz;
        if (key(VK_SPACE) && me.y <= ground(me.x, me.z) + 0.01f) vy = 7;
        if (key(VK_LBUTTON) && cooldown <= 0) { cooldown = 0.35f; shoot(); }
    }
    vy -= 18 * dt; me.y += vy * dt;
    float g = ground(me.x, me.z);
    if (me.y < g) { me.y = g; vy = 0; }
    if (sqrtf(me.x * me.x + me.z * me.z) > zoneRadius()) damage(5 * dt);

#ifdef USE_STEAM
    net->update();
    if (key('R') && net->isOwner()) { zoneT = 0; respawn(); }
#else
    // offline bots for testing and demo
    for (auto& p : others) {
        State& b = p.second.s;
        p.second.seen = now;
        if (b.hp <= 0) continue;
        float dx = me.x - b.x, dz = me.z - b.z, len = sqrtf(dx * dx + dz * dz) + 0.01f;
        float nx = b.x + dx / len * 2 * dt, nz = b.z + dz / len * 2 * dt;
        if (len > 8 && ground(nx, nz) == 0) { b.x = nx; b.z = nz; }
        else { b.x += dz / len * dt; b.z -= dx / len * dt; }
        float o[3] = {b.x, b.y + 1.6f, b.z}, d[3] = {dx / len, (me.y - b.y) / len, dz / len};
        if (len < 20 && wallDistance(o, d) > len && rnd(0, 1) < dt * 0.6f) damage(8);
    }
    if (key('R')) { zoneT = 0; respawn(); for (auto& p : others) p.second.s.hp = 100; }
#endif
}

// draw a box from y to y+h
void cube(float x, float y, float z, float hx, float h, float hz) {
    static const float n[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    static const int f[6][4] = {{1,5,7,3},{4,0,2,6},{2,3,7,6},{4,5,1,0},{5,4,6,7},{0,1,3,2}};
    glBegin(GL_QUADS);
    for (int i = 0; i < 6; i++) {
        glNormal3fv(n[i]);
        for (int j = 0; j < 4; j++) {
            int v = f[i][j];
            glTexCoord2f(float(j == 1 || j == 2), float(j > 1));
            glVertex3f(x + ((v & 1) ? hx : -hx), y + ((v & 2) ? h : 0), z + ((v & 4) ? hz : -hz));
        }
    }
    glEnd();
}

void render(int W, int H) {
    glViewport(0, 0, W, H);
    glClearColor(0.55f, 0.7f, 0.9f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    double top = 0.1 * tan(35 * D2R), right = top * W / std::max(H, 1);
    glFrustum(-right, right, -top, top, 0.1, 300);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRotatef(-pitch, 1, 0, 0);
    glRotatef(me.yaw, 0, 1, 0);
    glTranslatef(-me.x, -(me.y + 1.6f), -me.z);

    float sun[4] = {0.4f, 1, 0.3f, 0}, fog[4] = {0.55f, 0.7f, 0.9f, 1};
    glLightfv(GL_LIGHT0, GL_POSITION, sun);
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0); glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_FOG); glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, fog); glFogf(GL_FOG_START, 30); glFogf(GL_FOG_END, 110);

    glEnable(GL_TEXTURE_2D);
    glNormal3f(0, 1, 0); glColor3f(0.35f, 0.65f, 0.3f);
    for (int x = -40; x < 40; x += 4)          // tiles give better per-vertex lighting
        for (int z = -40; z < 40; z += 4) {
            glBegin(GL_QUADS);
            glTexCoord2f(0, 0); glVertex3i(x, 0, z);
            glTexCoord2f(0, 1); glVertex3i(x, 0, z + 4);
            glTexCoord2f(1, 1); glVertex3i(x + 4, 0, z + 4);
            glTexCoord2f(1, 0); glVertex3i(x + 4, 0, z);
            glEnd();
        }
    glColor3f(0.75f, 0.55f, 0.35f);
    for (auto& b : boxes) cube(b.x, 0, b.z, b.half, b.h, b.half);
    glDisable(GL_TEXTURE_2D);

    for (auto& p : others) {
        State& s = p.second.s;
        if (s.hp <= 0) continue;
        glPushMatrix();
        glTranslatef(s.x, s.y, s.z); glRotatef(-s.yaw, 0, 1, 0);
        glColor3f(0.8f, 0.15f, 0.15f); cube(0, 0, 0, 0.35f, 1.3f, 0.25f);
        glColor3f(0.95f, 0.75f, 0.6f); cube(0, 1.3f, 0, 0.25f, 0.5f, 0.25f);
        glColor3f(0.1f, 0.1f, 0.1f);   cube(0.3f, 0.9f, -0.5f, 0.08f, 0.15f, 0.5f);
        glPopMatrix();
    }

    // transparent safe zone wall
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColor4f(0.2f, 0.3f, 1, 0.25f);
    glBegin(GL_QUAD_STRIP);
    for (int a = 0; a <= 360; a += 5) {
        float x = cosf(a * D2R) * zoneRadius(), z = sinf(a * D2R) * zoneRadius();
        glVertex3f(x, 0, z); glVertex3f(x, 12, z);
    }
    glEnd();
    glDepthMask(GL_TRUE);

    // 2D HUD
    glDisable(GL_DEPTH_TEST); glDisable(GL_FOG);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, W, 0, H, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    if (flashT > 0) { glColor4f(1, 0, 0, 0.3f); glRecti(0, 0, W, H); }
    glColor3f(1, 1, 1);
    glRecti(W / 2 - 10, H / 2 - 1, W / 2 + 10, H / 2 + 1);
    glRecti(W / 2 - 1, H / 2 - 10, W / 2 + 1, H / 2 + 10);
    glColor3f(0.2f, 0.2f, 0.2f); glRecti(20, 20, 224, 44);
    glColor3f(0.9f, 0.2f, 0.2f); glRectf(22, 22, 22 + me.hp * 2, 42);
    glDisable(GL_BLEND);
}

LRESULT CALLBACK wndProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CLOSE || (m == WM_KEYDOWN && a == VK_ESCAPE)) { PostQuitMessage(0); return 0; }
    return DefWindowProc(w, m, a, b);
}

int main() {
    srand(1234);                                 // same map on every computer
    for (int i = 0; i < 35; i++) boxes.push_back({rnd(-35, 35), rnd(-35, 35), rnd(1, 2.5f), rnd(1, 4)});
    srand(GetTickCount());

    WNDCLASSA wc = {};
    wc.style = CS_OWNDC; wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandle(NULL); wc.lpszClassName = "br";
    RegisterClassA(&wc);
    HWND w = CreateWindowA("br", "Battle", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                           100, 100, 1280, 720, 0, 0, wc.hInstance, 0);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf = {sizeof(pf), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER};
    pf.cColorBits = 32; pf.cDepthBits = 24;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pf), &pf);
    wglMakeCurrent(dc, wglCreateContext(dc));
    ShowCursor(FALSE);

    unsigned char tex[64][64];                   // procedural texture
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++)
            tex[y][x] = (unsigned char)((((x / 16 + y / 16) % 2) ? 210 : 255) - rand() % 30);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 64, 64, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, tex);

    respawn();
#ifdef USE_STEAM
    if (!SteamAPI_Init()) { MessageBoxA(w, "Open Steam first", "Error", 0); return 1; }
    net = new Net();
#else
    for (int i = 1; i <= 5; i++) others[i] = {{rnd(-35, 35), 0, rnd(-35, 35), 0, 100, 0}, 0};
#endif

    MSG msg = {};
    DWORD last = GetTickCount();
    float titleT = 0;
    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); continue; }
        DWORD t = GetTickCount();
        float dt = std::min((t - last) / 1000.0f, 0.05f);
        if (t - last < 10) { Sleep(1); continue; }
        last = t;
        update(w, dt);
        RECT r; GetClientRect(w, &r);
        render(r.right, r.bottom);
        SwapBuffers(dc);
        if ((titleT -= dt) < 0) {
            titleT = 0.25f;
            int alive = 0;
            for (auto& p : others) alive += p.second.s.hp > 0;
            const char* res = me.hp <= 0 ? "YOU DIED" : (!others.empty() && !alive) ? "WINNER!" : "";
            char title[128];
            snprintf(title, sizeof title, "HP %d | Enemies %d | Zone %d  %s",
                     (int)me.hp, alive, (int)zoneRadius(), res);
            SetWindowTextA(w, title);
        }
    }
#ifdef USE_STEAM
    delete net;
    SteamAPI_Shutdown();
#endif
    return 0;
}
