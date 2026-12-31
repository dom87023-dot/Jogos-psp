/* Operacao Selva: 3 fases e chefes. Precisa do arquivo arte.bin. */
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
#define CH 238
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
__asm__(".section .rodata\n.balign 4\n.global arte\narte:\n.incbin \"arte.bin\"\n.previous\n");
extern const unsigned char arte[];
enum { HERO = 0, SOLD = 8, TANK = 16, GRAN = 24, BG = 25, TITULO = 27, APERTE, FASE1, FIM = 32, VIT, CHEFE, AGACHA = 35, PLAT, BLOCO, MIRA };
#define FIMFASE 3600
#define LF (W * 4)

/* desenha o quadro n; ancora no centro do corpo (x) e nos pes (y) */
static void spr(int n, int x, int y, int lado, int branco) {
    const int *e = (const int *)(arte + 4 + n * 16);
    int w = e[0], h = e[1], i, j;
    const unsigned int *p = (const unsigned int *)(arte + e[3]);
    x -= lado > 0 ? e[2] : w - 1 - e[2];
    y -= h;
    for (j = 0; j < h; j++) {
        if (y + j < 0 || y + j >= H) continue;
        for (i = 0; i < w; i++) {
            unsigned int c = p[j * w + (lado > 0 ? i : w - 1 - i)];
            if ((c >> 24) && x + i >= 0 && x + i < W) buf[(y + j) * 512 + x + i] = branco ? 0xFFFFFFFFu : c;
        }
    }
}
static void centro(int n, int y) {
    const int *e = (const int *)(arte + 4 + n * 16);
    spr(n, W / 2 - e[0] / 2 + e[2], y, 1, 0);
}

static unsigned int fundo[H][LF];
/* quatro trechos: cenario A, A espelhado, cenario B, B espelhado */
static void carrega(int fase) {
    static const int tom[3][3] = { {256, 256, 256}, {282, 200, 165}, {110, 140, 205} };
    int x, y, k;
    for (k = 0; k < 4; k++) {
        const int *e = (const int *)(arte + 4 + (BG + ((k / 2 + fase) & 1)) * 16);
        const unsigned char *p = arte + e[3];
        for (y = 0; y < H; y++)
            for (x = 0; x < W; x++) {
                const unsigned char *c = p + (y * W + ((k & 1) ? W - 1 - x : x)) * 4;
                int r = c[0] * tom[fase][0] >> 8, g = c[1] * tom[fase][1] >> 8, b = c[2] * tom[fase][2] >> 8;
                fundo[y][k * W + x] = RGB(r > 255 ? 255 : r, g, b);
            }
    }
}
/* paisagem anda na metade da velocidade; o chao acompanha a camera */
static void cenario(int cam) {
    int x, y;
    for (y = 0; y < H; y++) {
        int u = (y < 228 ? cam / 2 : cam) % LF;
        for (x = 0; x < W; x++) {
            buf[y * 512 + x] = fundo[y][u];
            if (++u == LF) u = 0;
        }
    }
}

/* obstaculos: {x, y do topo, largura, solido}; o padrao se repete a cada 720 */
static const int peca[3][5][4] = {
    { {180,180,110,0}, {320,132,90,0}, {470,208,34,1}, {560,178,34,1}, {594,178,90,0} },
    { {150,208,34,1}, {230,178,120,0}, {390,126,120,0}, {540,178,90,0}, {660,208,34,1} },
    { {130,188,80,0}, {250,142,80,0}, {370,96,110,0}, {520,148,60,0}, {620,178,34,1} } };
static int obstaculo(int i, int fase, int *x, int *y, int *l) {
    const int *p = peca[(fase + i / 5) % 3][i % 5];
    *x = 300 + (i / 5) * 720 + p[0]; *y = p[1]; *l = p[2];
    return p[3];
}
#define NOBS 22
/* superficie mais alta abaixo dos pes */
static int piso(int px, int pes, int fase) {
    int i, x, y, l, r = CH;
    for (i = 0; i < NOBS; i++) {
        obstaculo(i, fase, &x, &y, &l);
        if (px > x - 6 && px < x + l + 6 && y >= pes && y < r) r = y;
    }
    return r;
}
static int parede(int px, int pes, int fase) {
    int i, x, y, l;
    for (i = 0; i < NOBS; i++)
        if (obstaculo(i, fase, &x, &y, &l) && px > x - 10 && px < x + l + 10 && pes > y) return 1;
    return 0;
}
static void desenha_obstaculos(int cam, int fase) {
    const int *ep = (const int *)(arte + 4 + PLAT * 16);
    const unsigned int *tex = (const unsigned int *)(arte + ep[3]);
    int i, x, y, l, u, v;
    for (i = 0; i < NOBS; i++) {
        int solido = obstaculo(i, fase, &x, &y, &l);
        x -= cam;
        if (x > W || x + l < 0) continue;
        if (solido) {
            for (v = y; v < CH; v += 30) spr(BLOCO, x + ((const int *)(arte + 4 + BLOCO * 16))[2], v + 30, 1, 0);
        } else {
            for (v = 0; v < 18; v++)
                for (u = 0; u < l; u++)
                    if (x + u >= 0 && x + u < W)
                        buf[(y - 3 + v) * 512 + x + u] = (v == 17 || u < 2 || u >= l - 2) ? RGB(25, 18, 10) : tex[v * 480 + (u + i * 97) % 480];
        }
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

typedef struct { int on, x, y, vx, vy, t, morre, baixo, parado; } Obj;
#define NT 16
#define NI 6
static Obj tiro[NT], bala[NT], ini[NI], gran, boom[8];
enum { MENU, JOGO, PERDEU, VENCEU };

static Obj *livre(Obj *v, int n) {
    int i;
    for (i = 0; i < n; i++) if (!v[i].on) return &v[i];
    return NULL;
}
static void explode(int x, int y) {
    Obj *e = livre(boom, 8);
    if (e) { e->on = 1; e->x = x; e->y = y; e->t = 0; }
}

int main(void) {
    int th = sceKernelCreateThread("cb", threadSaida, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    unsigned int *vram = (unsigned int *)(0x40000000 | (uintptr_t)sceGeEdramGetAddr());
    sceDisplaySetMode(0, W, H);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    int estado = MENU, fase = 0, px = 80, py = CH, vy = 0, lado = 1, cam = 0, t = 0, q = 0;
    int vidas = 5, inv = 0, espera = 0, pontos = 0, granadas = 10, cima = 0, lanca = 0, anda = 0;
    int mortos = 0, aviso = 0, chefe = 0, cx = 0, cvida = 0, cmax = 1, cmorre = 0, bate = 0, i, j;
    unsigned int antes = 0;
    int agacha = 0, baixo = 0, mira = 0, noar = 0, prox = 0, fogo = 0;
    carrega(0);

    while (rodando) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        unsigned int b = c.Buttons, novo = b & ~antes;
        antes = b;
        t++;
        int nova = -1;
        if (estado != JOGO) {
            if (novo & PSP_CTRL_START) { estado = JOGO; vidas = 5; pontos = 0; nova = 0; }
        } else {
            anda = 0;
            cima = (b & PSP_CTRL_UP) || c.Ly < 60;
            baixo = (b & PSP_CTRL_DOWN) || c.Ly > 195;
            noar = py < piso(px, py, fase);
            agacha = baixo && !noar;
            {
                int dx = 0;
                if ((b & PSP_CTRL_LEFT) || c.Lx < 60) { dx = -1; lado = -1; }
                if ((b & PSP_CTRL_RIGHT) || c.Lx > 195) { dx = 1; lado = 1; }
                if (dx) {
                    int nx = px + dx * (agacha ? 1 : 3);
                    anda = 1;
                    if (!parede(nx, py, fase)) px = nx;
                }
            }
            if ((novo & PSP_CTRL_CROSS) && !noar) {
                if (agacha && py < CH) { py += 4; vy = 1; } else vy = -13; /* desce da plataforma */
            }
            {
                int chao = piso(px, py, fase);
                vy++; if (vy > 12) vy = 12;
                py += vy;
                if (py >= chao) { py = chao; vy = 0; }
            }
            if (px < cam + 20) px = cam + 20;
            if (px > cam + W - 20) px = cam + W - 20;
            if (!chefe && px - cam > 190) cam = px - 190;
            if (espera) espera--;
            if (lanca) lanca--;
            if (inv) inv--;
            if (aviso) aviso--;
            if (fogo) fogo--;
            if ((b & PSP_CTRL_SQUARE) && !espera) {
                Obj *o = livre(tiro, NT);
                if (o) {
                    o->on = 1; espera = 7; fogo = 10;
                    mira = cima ? (anda ? 1 : 2) : (baixo && noar) ? 3 : 0;
                    o->x = px + (mira == 0 ? 36 : mira == 2 ? 14 : 24) * lado;
                    o->y = py - (mira == 1 ? 62 : mira == 2 ? 64 : mira == 3 ? 22 : agacha ? 30 : 40);
                    o->vx = mira == 0 ? 11 * lado : mira == 2 ? 0 : 8 * lado;
                    o->vy = mira == 1 ? -8 : mira == 2 ? -11 : mira == 3 ? 8 : 0;
                }
            }
            if ((novo & PSP_CTRL_CIRCLE) && !gran.on && granadas) {
                granadas--; lanca = 14;
                gran.on = 1; gran.x = px + 14 * lado; gran.y = py - (agacha ? 30 : 46); gran.vx = 5 * lado; gran.vy = -9;
            }
            if (!chefe && cam >= FIMFASE) {
                chefe = 1; aviso = 90; cx = cam + W + 90;
                cvida = cmax = 30 + fase * 15; cmorre = 0;
            }
            /* sentinelas nas plataformas */
            {
                int x, y, l;
                while (!chefe && prox < NOBS) {
                    int solido = obstaculo(prox, fase, &x, &y, &l);
                    if (x > cam + W) break;
                    if (!solido && prox % 2 == 0) {
                        Obj *o = livre(ini, NI);
                        if (o) { memset(o, 0, sizeof *o); o->on = 1; o->parado = 1; o->x = x + l / 2; o->y = y; o->vx = -1; }
                    }
                    prox++;
                }
            }
            if (!chefe && t % (110 - fase * 15) == 0) {
                Obj *o = livre(ini, NI);
                if (o) { memset(o, 0, sizeof *o); o->on = 1; o->x = cam + W + 30; o->y = CH; o->vx = -1; }
            }
            for (i = 0; i < NI; i++) {
                Obj *o = &ini[i];
                if (!o->on) continue;
                if (o->x < cam - 60) { o->on = 0; continue; }
                if (o->morre) { if (++o->morre > 45) o->on = 0; continue; }
                int d = px - o->x, chao = piso(o->x, o->y, fase), passo = 0;
                o->vx = d > 0 ? 1 : -1;
                if (!o->parado && (d > 170 || d < -170)) {
                    int nx = o->x + o->vx * 2;
                    passo = 1; o->t = 0;
                    if (!parede(nx, o->y, fase)) o->x = nx;
                    else if (o->y >= chao) o->vy = -12; /* pula o obstaculo */
                }
                o->vy++; if (o->vy > 12) o->vy = 12;
                o->y += o->vy;
                if (o->y >= chao) { o->y = chao; o->vy = 0; }
                if (!passo && d < 300 && d > -300) {
                    int ciclo = 100 - fase * 15;
                    if (++o->t % ciclo == 1) o->baixo = (o->t / ciclo + i) & 1;
                    if (o->t % ciclo == 30) {
                        Obj *sh = livre(bala, NT);
                        if (sh) {
                            int inc = (py - o->y) / 30;
                            sh->on = 1; sh->x = o->x + 30 * o->vx; sh->y = o->y - (o->baixo ? 27 : 52);
                            sh->vx = (4 + fase) * o->vx; sh->t = 0;
                            sh->vy = inc > 3 ? 3 : inc < -3 ? -3 : inc; /* mira no heroi */
                        }
                    }
                }
            }
            if (chefe && cmorre == 0) {
                int alvo = cam + 390 - (t / 180 % 2) * 80;
                if (cx > alvo) cx -= 2; else if (cx < alvo) cx += 1;
                if (cx < cam + W && t % (80 - fase * 15) == 0) {
                    Obj *s = livre(bala, NT);
                    if (s) { s->on = 1; s->x = cx - 62; s->y = CH - 66; s->vx = -4 - fase; s->vy = 0; s->t = 1; }
                }
                if (!inv && px > cx - 55 && py > CH - 70) { vidas--; inv = 90; px = cx - 100; }
            } else if (chefe && ++cmorre > 100) {
                if (fase == 2) estado = VENCEU; else nova = fase + 1;
            }
            bate = chefe && !cmorre && bate > 0 ? bate - 1 : 0;
            for (i = 0; i < NT; i++) {
                Obj *o = &tiro[i];
                if (o->on) {
                    o->x += o->vx; o->y += o->vy;
                    if (o->x < cam - 10 || o->x > cam + W + 10 || o->y < 0 || o->y > CH) o->on = 0;
                    for (j = 0; o->on && j < NI; j++)
                        if (ini[j].on && !ini[j].morre && o->x > ini[j].x - 18 && o->x < ini[j].x + 18 && o->y > ini[j].y - 64 && o->y < ini[j].y) {
                            o->on = 0; ini[j].morre = 1; mortos++; pontos += 100;
                        }
                    if (o->on && chefe && !cmorre && o->x > cx - 50 && o->x < cx + 60 && o->y > CH - 92) {
                        o->on = 0; cvida--; bate = 3; explode(o->x, o->y);
                    }
                }
                o = &bala[i];
                if (o->on) {
                    o->x += o->vx;
                    if (o->t && t % 4 == 0 && o->vy < 2) o->vy++; /* obus do tanque cai */
                    o->y += o->vy;
                    if (o->x < cam - 10 || o->x > cam + W + 40 || o->y > CH) { if (o->y > CH) explode(o->x, CH - 6); o->on = 0; }
                    if (!inv && o->x > px - 10 && o->x < px + 10 && o->y > py - (agacha ? 40 : 60) && o->y < py) {
                        o->on = 0; vidas--; inv = 90;
                    }
                }
            }
            if (gran.on) {
                gran.x += gran.vx; gran.vy++; gran.y += gran.vy;
                int boomg = gran.y >= CH - 4 || (chefe && !cmorre && gran.x > cx - 50 && gran.y > CH - 92);
                for (j = 0; j < NI; j++)
                    if (ini[j].on && !ini[j].morre && gran.x > ini[j].x - 18 && gran.x < ini[j].x + 18 && gran.y > ini[j].y - 64 && gran.y < ini[j].y) boomg = 1;
                if (boomg) {
                    gran.on = 0;
                    explode(gran.x - 18, gran.y - 8); explode(gran.x + 18, gran.y - 18); explode(gran.x, gran.y - 34);
                    for (j = 0; j < NI; j++)
                        if (ini[j].on && !ini[j].morre && ini[j].x > gran.x - 65 && ini[j].x < gran.x + 65 && ini[j].y > gran.y - 70 && ini[j].y < gran.y + 90) {
                            ini[j].morre = 1; mortos++; pontos += 100;
                        }
                    if (chefe && !cmorre && gran.x > cx - 80 && gran.x < cx + 80) { cvida -= 8; bate = 6; }
                }
            }
            if (chefe && !cmorre && cvida <= 0) { cvida = 0; cmorre = 1; pontos += 2000; }
            if (vidas <= 0) estado = PERDEU;
        }
        if (nova >= 0) {
            fase = nova; carrega(fase);
            memset(tiro, 0, sizeof tiro); memset(bala, 0, sizeof bala); memset(ini, 0, sizeof ini);
            memset(boom, 0, sizeof boom);
            gran.on = 0; px = 80; py = CH; vy = 0; cam = 0; prox = 0; lado = 1; granadas = 10; mortos = 0; chefe = 0; inv = 90; aviso = 90;
        }

        cenario(cam);
        if (estado == MENU) {
            centro(TITULO, 70);
            spr(HERO + t / 7 % 4, 150, CH, 1, 0);
            spr(TANK + t / 7 % 4, 370, CH, -1, 0);
            if (t % 60 < 40) centro(APERTE, 140);
        } else {
            desenha_obstaculos(cam, fase);
            if (chefe) {
                int f = cmorre ? (cmorre < 25 ? 6 : 7) : (t % (80 - fase * 15) < 8 ? 5 : t / 10 % 4);
                spr(TANK + f, cx - cam, CH + 2, -1, bate > 2);
            }
            for (i = 0; i < NI; i++) {
                Obj *o = &ini[i];
                if (!o->on) continue;
                int d = o->x - px, f, fc = o->t % (100 - fase * 15);
                if (o->morre) f = o->morre < 14 ? 6 : 7;
                else if (!o->parado && (d > 170 || d < -170)) f = t / 7 % 4;
                else f = o->baixo ? 5 : (fc >= 26 && fc < 40) ? 4 : 0;
                spr(SOLD + f, o->x - cam, o->y, o->vx, 0);
            }
            if (!(inv & 4)) {
                int f;
                if (lanca) f = HERO + 7;
                else if (agacha) f = MIRA + 4 + (anda ? t / 8 % 2 : 0);
                else if (noar) f = baixo ? MIRA + 6 : cima ? MIRA + 3 : fogo ? MIRA : HERO + 5;
                else if (cima) f = anda ? MIRA + 7 : MIRA + 3;
                else if (anda) f = fogo ? MIRA + 1 + t / 8 % 2 : HERO + t / 6 % 4;
                else f = fogo ? MIRA : HERO + 4;
                spr(f, px - cam, py, lado, 0);
            }
            for (i = 0; i < NT; i++) {
                if (tiro[i].on) {
                    ret(tiro[i].x - cam - 5, tiro[i].y - 2, 10, 4, RGB(255, 140, 20));
                    ret(tiro[i].x - cam - 2, tiro[i].y - 1, 5, 2, RGB(255, 255, 200));
                }
                if (bala[i].on) {
                    int r = bala[i].t ? 7 : 4;
                    ret(bala[i].x - cam - r / 2, bala[i].y - r / 2, r, r, RGB(60, 10, 10));
                    ret(bala[i].x - cam - r / 2 + 1, bala[i].y - r / 2 + 1, r - 2, r - 2, RGB(255, 70, 50));
                }
            }
            if (gran.on) spr(GRAN, gran.x - cam, gran.y + 7, 1, 0);
        }
        for (i = 0; i < 8; i++)
            if (boom[i].on) {
                int r = 4 + boom[i].t, x = boom[i].x - cam, y = boom[i].y, k;
                for (k = -r; k <= r; k++) {
                    int l = r - (k * k) / (r + 1);
                    ret(x - l, y + k, l * 2, 1, RGB(230, 80, 20));
                    if (k > -r / 2 && k < r / 2) ret(x - l / 2, y + k, l, 1, RGB(255, 200, 60));
                }
                if (++boom[i].t > 12) boom[i].on = 0;
            }
        if (estado != MENU) {
            for (i = 0; i < vidas; i++) { ret(8 + i * 18, 8, 14, 14, RGB(20, 10, 10)); ret(10 + i * 18, 10, 10, 10, RGB(225, 45, 45)); }
            for (i = 0; i < granadas; i++) ret(8 + i * 9, 27, 6, 8, RGB(70, 110, 40));
            numero(W - 66, 8, pontos);
            if (!chefe) { ret(170, 10, 140, 4, RGB(20, 10, 10)); ret(170, 10, cam * 140 / FIMFASE, 4, RGB(255, 210, 60)); }
            if (chefe) { ret(138, 8, 204, 12, RGB(20, 10, 10)); ret(140, 10, 200 * cvida / cmax, 8, RGB(240, 60, 40)); }
            if (estado == JOGO && aviso) centro(chefe ? CHEFE : FASE1 + fase, 100);
            if (estado == PERDEU || estado == VENCEU) {
                centro(estado == PERDEU ? FIM : VIT, 110);
                centro(APERTE, 160);
            }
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
