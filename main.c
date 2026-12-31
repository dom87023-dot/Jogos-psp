/* Selva: primeira fase (teste 2). Arte e personagens originais. */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspctrl.h>
#include <stdint.h>
#include <string.h>

PSP_MODULE_INFO("Selva", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define W 480
#define H 272
#define CH 232
#define RGB(r,g,b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static int rodando = 1;
static unsigned int buf[512 * H];

static int aoSair(int a, int b, void *c) { rodando = 0; return 0; }
static int threadSaida(SceSize n, void *p) {
    sceKernelRegisterExitCallback(sceKernelCreateCallback("s", aoSair, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

static void ret(int x, int y, int l, int a, unsigned int c) {
    int i, x2 = x + l, y2 = y + a;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x2 > W) x2 = W;
    if (y2 > H) y2 = H;
    for (; y < y2; y++)
        for (i = x; i < x2; i++) buf[y * 512 + i] = c;
}
static void disco(int cx, int cy, int r, unsigned int c) {
    int y, x;
    for (y = -r; y <= r; y++) {
        for (x = 0; x * x + y * y <= r * r; x++);
        ret(cx - x + 1, cy + y, 2 * x - 1, 1, c);
    }
}

/* corpo (sem pernas): k contorno, h faixa, s pele, c camisa, d sombra, g arma */
static const char *corpo[] = {
    "....kkkkk.....",
    "...khhhhhk....",
    "..hhhhhhhk....",
    ".hh.kssksk....",
    "....kssssk....",
    ".....kssk.....",
    "...kccccck....",
    "..kcdccccck...",
    "..kcdcsssgggggg",
    "..kcdccgggk...",
    "..kcddccck....",
    "...kkkkkk....." };
static const char *pernas[3][5] = {
    { "...kppppk.....", "...kppkppk....", "...kpk.kpk....", "...kbk.kbk....", "..kbbk.kbbk..." },
    { "...kppppk.....", "..kppkkppk....", ".kppk..kppk...", ".kbk....kbk...", "kbbk....kbbk.." },
    { "...kppppk.....", "....kpppk.....", "....kppk......", "....kbbk......", "....kbbbk....." } };

static unsigned int paleta(char ch, unsigned int camisa, unsigned int faixa) {
    switch (ch) {
    case 'k': return RGB(20, 15, 15);
    case 'h': return faixa;
    case 's': return RGB(240, 184, 140);
    case 'c': return camisa;
    case 'd': return (camisa >> 1 & 0x7F7F7F) | 0xFF000000u;
    case 'g': return RGB(70, 72, 82);
    case 'p': return RGB(70, 66, 48);
    case 'b': return RGB(100, 60, 30);
    }
    return 0;
}
static void linha(const char *s, int x, int y, int lado, unsigned int cam, unsigned int fx) {
    int i;
    for (i = 0; s[i]; i++)
        if (s[i] != '.')
            ret(lado > 0 ? x + i * 2 : x + 26 - i * 2, y, 2, 2, paleta(s[i], cam, fx));
}
/* x,y = canto superior esquerdo; altura 34 */
static void boneco(int x, int y, int lado, int passo, unsigned int cam, unsigned int fx) {
    int j;
    for (j = 0; j < 12; j++) linha(corpo[j], x, y + j * 2, lado, cam, fx);
    for (j = 0; j < 5; j++) linha(pernas[passo][j], x, y + 24 + j * 2, lado, cam, fx);
}

static void cenario(int cam, int t) {
    int i, x, y;
    for (y = 0; y < CH; y += 8) ret(0, y, W, 8, RGB(70 + y / 2, 130 + y / 3, 220));
    disco(390, 55, 24, RGB(255, 236, 160));
    for (i = 0; i < 6; i++) {               /* montanhas */
        x = i * 150 - (cam / 6) % 150 - 80;
        for (y = 0; y < 100; y += 2) ret(x + 100 - y, 100 + y, y * 2, 2, RGB(92, 122, 160));
    }
    for (i = 0; i < 14; i++)                /* mata distante */
        disco(i * 48 - (cam / 3) % 48 - 20, 188 + (i + cam / 3 / 48) % 3 * 7, 36, RGB(46, 110, 82));
    ret(0, 196, W, CH - 196, RGB(46, 110, 82));
    for (i = 0; i < 5; i++) {               /* palmeiras */
        x = i * 137 - (cam / 2) % 137;
        for (y = 0; y < 92; y += 6) ret(x + y / 14, CH - y - 6, 9, 5, RGB(112, 76, 42));
        for (y = -34; y <= 34; y += 2) {
            int q = y * y / 45;
            ret(x + 9 + y, CH - 100 + q + (t / 30 & 1), 5, 7, RGB(30, 140, 60));
            ret(x + 9 + y * 2 / 3, CH - 112 + q, 5, 5, RGB(50, 165, 70));
        }
    }
    ret(0, CH, W, H - CH, RGB(122, 84, 48));
    ret(0, CH, W, 6, RGB(72, 160, 56));
    for (i = 0; i < 32; i++) {
        x = i * 16 - cam % 16;
        ret(x, CH + 6, 4, 4, RGB(72, 160, 56));
        ret(x + 7, CH + 14 + (i + cam / 16) % 3 * 7, 5, 3, RGB(92, 62, 36));
    }
}

/* digitos 3x5 */
static void numero(int x, int y, int n) {
    static const int d[10] = {31599,11415,29671,29647,23497,31183,31215,29257,31727,31695};
    int k, i;
    for (k = 4; k >= 0; k--, n /= 10)
        for (i = 0; i < 15; i++)
            if (d[n % 10] >> (14 - i) & 1)
                ret(x + k * 12 + i % 3 * 3, y + i / 3 * 3, 3, 3, RGB(255, 255, 255));
}

typedef struct { int on, x, y, vx, vy, t; } Obj;
#define NT 12
#define NI 4
static Obj tiro[NT], bala[NT], ini[NI], gran, boom[6];

static Obj *livre(Obj *v, int n) {
    int i;
    for (i = 0; i < n; i++) if (!v[i].on) return &v[i];
    return NULL;
}
static void explode(int x, int y) {
    Obj *e = livre(boom, 6);
    if (e) { e->on = 1; e->x = x; e->y = y; e->t = 0; }
}

int main(void) {
    int th = sceKernelCreateThread("cb", threadSaida, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    unsigned int *vram = (unsigned int *)(0x40000000 | (uintptr_t)sceGeEdramGetAddr());
    sceDisplaySetMode(0, W, H);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    int px = 80, py = CH - 34, vy = 0, lado = 1, cam = 0, t = 0, q = 0;
    int vidas = 3, inv = 0, espera = 0, pontos = 0, granadas = 10, cima = 0, i, j;
    unsigned int antes = 0;

    while (rodando) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        unsigned int b = c.Buttons, novo = b & ~antes;
        antes = b;
        t++;
        if (vidas > 0) {
            int anda = 0;
            if ((b & PSP_CTRL_LEFT) || c.Lx < 60) { px -= 3; lado = -1; anda = 1; }
            if ((b & PSP_CTRL_RIGHT) || c.Lx > 195) { px += 3; lado = 1; anda = 1; }
            cima = (b & PSP_CTRL_UP) || c.Ly < 60;
            if ((novo & PSP_CTRL_CROSS) && py >= CH - 34) vy = -11;
            vy++; py += vy;
            if (py >= CH - 34) { py = CH - 34; vy = 0; }
            if (px < cam) px = cam;
            if (px - cam > 200) cam = px - 200;
            if (espera) espera--;
            if ((b & PSP_CTRL_SQUARE) && !espera) {
                Obj *o = livre(tiro, NT);
                if (o) {
                    o->on = 1; espera = 7;
                    o->x = cima ? px + 12 : px + (lado > 0 ? 28 : -6);
                    o->y = cima ? py - 4 : py + 16;
                    o->vx = cima ? 0 : 10 * lado;
                    o->vy = cima ? -10 : 0;
                }
            }
            if ((novo & PSP_CTRL_CIRCLE) && !gran.on && granadas) {
                granadas--;
                gran.on = 1; gran.x = px + 10; gran.y = py + 8; gran.vx = 5 * lado; gran.vy = -9;
            }
            if (t % 80 == 0) {
                Obj *o = livre(ini, NI);
                if (o) { o->on = 1; o->x = cam + W + 10; o->y = CH - 34; o->t = 0; }
            }
            if (inv) inv--;
            for (i = 0; i < NI; i++) {
                Obj *o = &ini[i];
                if (!o->on) continue;
                int d = px - o->x;
                o->vx = d > 0 ? 1 : -1;
                if (d > 170 || d < -170) o->x += o->vx;
                else if (++o->t % 90 == 45) {
                    Obj *s = livre(bala, NT);
                    if (s) { s->on = 1; s->x = o->x + 13; s->y = o->y + 16; s->vx = 4 * o->vx; s->vy = 0; }
                }
                if (o->x < cam - 60) o->on = 0;
            }
            for (i = 0; i < NT; i++) {
                Obj *o = &tiro[i];
                if (o->on) {
                    o->x += o->vx; o->y += o->vy;
                    if (o->x < cam - 10 || o->x > cam + W || o->y < 0) o->on = 0;
                    for (j = 0; o->on && j < NI; j++)
                        if (ini[j].on && o->x + 8 > ini[j].x + 4 && o->x < ini[j].x + 24 &&
                            o->y + 4 > ini[j].y && o->y < CH) {
                            o->on = ini[j].on = 0; pontos += 100;
                            explode(ini[j].x + 14, ini[j].y + 16);
                        }
                }
                o = &bala[i];
                if (o->on) {
                    o->x += o->vx;
                    if (o->x < cam - 10 || o->x > cam + W) o->on = 0;
                    if (!inv && o->x > px + 4 && o->x < px + 22 && o->y > py && o->y < py + 34) {
                        o->on = 0; vidas--; inv = 90;
                    }
                }
            }
            if (gran.on) {
                gran.x += gran.vx; gran.vy++; gran.y += gran.vy;
                int bate = gran.y >= CH - 5;
                for (j = 0; j < NI; j++)
                    if (ini[j].on && gran.x > ini[j].x && gran.x < ini[j].x + 28 && gran.y > ini[j].y) bate = 1;
                if (bate) {
                    gran.on = 0;
                    explode(gran.x - 14, gran.y - 8); explode(gran.x + 14, gran.y - 16); explode(gran.x, gran.y - 28);
                    for (j = 0; j < NI; j++)
                        if (ini[j].on && ini[j].x + 14 > gran.x - 55 && ini[j].x + 14 < gran.x + 55) {
                            ini[j].on = 0; pontos += 100; explode(ini[j].x + 14, ini[j].y + 16);
                        }
                }
            }
        } else if (novo & PSP_CTRL_START) {
            memset(tiro, 0, sizeof tiro); memset(bala, 0, sizeof bala); memset(ini, 0, sizeof ini);
            gran.on = 0; vidas = 3; pontos = 0; granadas = 10; inv = 90;
        }

        cenario(cam, t);
        for (i = 0; i < NI; i++)
            if (ini[i].on)
                boneco(ini[i].x - cam, ini[i].y, ini[i].vx,
                       ini[i].x - px > 170 || px - ini[i].x > 170 ? t / 8 % 2 : 0,
                       RGB(150, 140, 90), RGB(80, 90, 60));
        if (vidas > 0 && !(inv & 4)) {
            int anda = (b & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) || c.Lx < 60 || c.Lx > 195;
            boneco(px - cam, py, lado, py < CH - 34 ? 1 : anda ? t / 6 % 3 : 0,
                   RGB(50, 110, 200), RGB(220, 50, 40));
            if (cima) ret(px - cam + 13, py - 2, 4, 20, RGB(70, 72, 82));
        }
        for (i = 0; i < NT; i++) {
            if (tiro[i].on) {
                ret(tiro[i].x - cam, tiro[i].y, tiro[i].vx ? 10 : 4, tiro[i].vx ? 4 : 10, RGB(255, 170, 30));
                ret(tiro[i].x - cam + 1, tiro[i].y + 1, 3, 2, RGB(255, 255, 200));
            }
            if (bala[i].on) disco(bala[i].x - cam, bala[i].y, 3, RGB(255, 60, 60));
        }
        if (gran.on) disco(gran.x - cam, gran.y, 5, RGB(40, 60, 30));
        for (i = 0; i < 6; i++)
            if (boom[i].on) {
                int r = 6 + boom[i].t;
                disco(boom[i].x - cam, boom[i].y, r, RGB(230, 80, 20));
                disco(boom[i].x - cam, boom[i].y, r * 2 / 3, RGB(255, 190, 40));
                if (boom[i].t < 10) disco(boom[i].x - cam, boom[i].y, r / 3, RGB(255, 255, 220));
                if (++boom[i].t > 16) boom[i].on = 0;
            }
        for (i = 0; i < vidas; i++) boneco(6 + i * 26, 4, 1, 0, RGB(50, 110, 200), RGB(220, 50, 40));
        for (i = 0; i < granadas; i++) disco(14 + i * 12, 48, 4, RGB(40, 60, 30));
        numero(W - 66, 8, pontos);
        if (vidas <= 0) {                      /* fim: aperte START */
            ret(150, 100, 180, 60, RGB(20, 15, 15));
            numero(210, 122, pontos);
        }

        sceDisplayWaitVblankStart();
        memcpy(vram + q * 512 * H, buf, sizeof buf);
        sceDisplaySetFrameBuf(vram + q * 512 * H, 512, PSP_DISPLAY_PIXEL_FORMAT_8888,
                              PSP_DISPLAY_SETBUF_NEXTFRAME);
        q ^= 1;
    }
    sceKernelExitGame();
    return 0;
}
