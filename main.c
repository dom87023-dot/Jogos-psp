/* Operacao Selva: 7 fases, tanque, barco e chefes. Precisa do arquivo arte11.bin. */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspctrl.h>
#include <pspaudio.h>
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
__asm__(".section .rodata\n.balign 4\n.global arte\narte:\n.incbin \"arte11.bin\"\n.previous\n");
extern const unsigned char arte[];
enum { HERO = 0, SOLD = 8, TANK = 16, GRAN = 24, BG = 25, TITULO = 27, APERTE, FASE1, FIM = 32, VIT, CHEFE, AGACHA = 35, PLAT, BLOCO, MIRA, TXT = 46 };
enum { T_JOGAR = TXT, T_CONTR, T_FACIL, T_NORMAL, T_DIFIC, T_CONT, T_REIN, T_SAIR, T_PAUSA, T_PULAR, T_ATIRAR, T_GRAN, T_VOLTAR, T_APERTE, T_BOTAO };
enum { FACA = 66, CIMA = 70, T_PERS = 74, T_AZUL };
enum { BG5 = 159, PLAT5 = 163, T_CAVERNA = 165, FASE5 = 167 };
enum { TQ = 169, BT = 177, BI = 185, BB = 193, BGRIO = 201, T_RIO = 202, FASE7 = 203 };
/* dano: o veiculo apanha no lugar do heroi */
#define DANO do { if (veic) { vhp--; inv = 45; } else { vidas--; inv = 90; } toca(S_DANO); } while (0)
enum { BG2 = 79, PLAT2 = 82, FASE4 = 85 };
enum { BIA = 86, T_BIA = 110, SOMBRA = 111, T_SOMBRA = 135, T_BRUTO = 136, T_FASE, T_SELVA, MISSAO = 142, FAQ = 143, GRN = 151 };

/* sons (22050 Hz) guardados no pacote de arte, sempre os ultimos 13 itens */
#define SONS (*(const int *)arte - NS) /* total de itens do pacote menos os sons */
#define NS 13
enum { S_TIRO, S_BOOM, S_FACA, S_DANO, S_PULO, S_MENU, S_MORTE, S_CANHAO, S_MOTOR, S_SELVA, S_AGUA, S_VENTO, S_ALARME };
static volatile int som_t[NS] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static volatile int motor_on, ambiente = -1;
static void toca(int s) { som_t[s] = 0; }
static int threadSom(SceSize n_, void *p_) {
    static short a[1024 * 2];
    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO), i, s;
    unsigned int laco = 0;
    if (ch < 0) return 0;
    while (rodando) {
        for (i = 0; i < 1024; i++, laco++) {
            int v = 0;
            for (s = 0; s < NS; s++) {
                const int *e = (const int *)(arte + 4 + (SONS + s) * 16);
                const short *d = (const short *)(arte + e[3]);
                int n = e[1] * 2, t = som_t[s]; /* n em amostras de 22050 */
                if ((s == S_MOTOR && motor_on) || s == ambiente) v += d[(laco / 2) % n];
                else if (t >= 0) {
                    v += d[t / 2];
                    som_t[s] = t + 1 < n * 2 ? t + 1 : -1;
                }
            }
            if (v > 32000) v = 32000;
            if (v < -32000) v = -32000;
            a[i * 2] = a[i * 2 + 1] = v;
        }
        sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, a);
    }
    return 0;
}
static int pele; /* personagem escolhido */
#define FIMFASE (fase == 6 ? 3600 : 18000)
#define LF (W * 4)

/* desenha o quadro n; ancora no centro do corpo (x) e nos pes (y) */
static void spr(int n, int x, int y, int lado, int branco) {
    if (pele >= 4) {
        int base = pele == 4 ? BIA : SOMBRA;
        if (n < 8) n = (pele == 5 && n == 4) ? base + 8 : base + n;
        else if (n >= 38 && n < 46) n = base + 8 + n - 38;
        else if (n >= FACA && n < T_PERS) {
            n -= FACA;
            if (pele == 5 && n >= 1 && n <= 3) n = 4 - n; /* golpe: alto, corte, estocada */
            n += base + 16;
        }
    }
    if (n >= SONS) return;
    const int *e = (const int *)(arte + 4 + n * 16);
    int w = e[0], h = e[1], i, j;
    if (w <= 1) return;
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
    int x, y, k;
    for (k = 0; k < 4; k++) {
        int n = fase == 6 ? (k < 2 ? BGRIO : 204 /* segundo cenario do rio */) : fase >= 4 ? BG5 + (fase - 4) * 2 + k / 2 : fase ? BG2 + fase - 1 : BG + (k / 2);
        const int *e = (const int *)(arte + 4 + n * 16);
        const unsigned int *p = (const unsigned int *)(arte + e[3]);
        for (y = 0; y < H; y++)
            for (x = 0; x < W; x++) fundo[y][k * W + x] = p[y * W + ((k & 1) ? W - 1 - x : x)] | 0xFF000000u;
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

/* RELEVO: chao ondulado, sem degraus. {posicao, altura} em um ciclo de 960 */
#define RELEVO_INI 600
#define RELEVO_FIM (FIMFASE - 120) /* a arena do chefe continua plana */
static const short perfil[][2] = { {0,0},{90,14},{170,8},{270,28},{340,32},{450,10},{520,15},{600,2},{680,7},{780,26},{860,18},{960,0} };
static int relevo(int x, int fase) {
    if (fase == 6 || x < RELEVO_INI || x >= RELEVO_FIM) return 0;
    int u = (x - RELEVO_INI + fase * 270) % 960, i = 1;
    while (perfil[i][0] <= u) i++;
    int f = (u - perfil[i - 1][0]) * 256 / (perfil[i][0] - perfil[i - 1][0]);
    f = f * f * (768 - 2 * f) >> 16; /* curva suave nas pontas */
    int h = perfil[i - 1][1] + ((perfil[i][1] - perfil[i - 1][1]) * f >> 8);
    static const char ruga[16] = { 0,0,0,1,1,2,1,1,0,0,1,1,0,0,0,0 }; /* pequenas imperfeicoes */
    h += ruga[(x / 5) % 16];
    int borda = x - RELEVO_INI < RELEVO_FIM - x ? x - RELEVO_INI : RELEVO_FIM - x;
    return borda < 100 ? h * borda / 100 : h; /* entra e sai aos poucos */
}
static int solo(int x, int fase) { return CH - relevo(x, fase); }
static void desenha_relevo(int cam, int fase) {
    int x, y;
    for (x = 0; x < W; x++) {
        int wx = cam + x, h = relevo(wx, fase), u = wx % LF;
        if (!h) continue;
        for (y = 228 - h; y < H; y++) {
            int src = y + h;
            if (src >= H) { int d = (src - H) % 40; src = d < 20 ? H - 1 - d : H - 40 + d; } /* vai e volta na terra */
            buf[y * 512 + x] = fundo[src][u];
        }
    }
}

/* obstaculos: {x, y do topo, largura, solido}; o padrao se repete a cada 720 */
static const int peca[3][5][4] = {
    { {180,180,110,0}, {320,132,90,0}, {470,208,34,1}, {560,178,34,1}, {594,178,90,0} },
    { {150,208,34,1}, {230,178,120,0}, {390,126,120,0}, {540,178,90,0}, {660,208,34,1} },
    { {130,188,80,0}, {250,142,80,0}, {370,96,110,0}, {520,148,60,0}, {620,178,34,1} } };
static int obstaculo(int i, int fase, int *x, int *y, int *l) {
    if (fase == 6) { *x = -10000; *y = 0; *l = 0; return 0; } /* rio: sem obstaculos */
    const int *p = peca[(fase + i / 5) % 3][i % 5];
    *x = 300 + (i / 5) * 720 + p[0]; *y = p[1]; *l = p[2];
    int h = relevo(*x + *l / 2, fase);
    if (p[3]) { /* caixote: apoia no ponto mais baixo */
        int a = relevo(*x, fase), b = relevo(*x + *l, fase);
        h = a < b ? a : b;
    }
    *y -= h;
    if (*y < 90) *y = 90; /* nao deixa sair da tela */
    return p[3];
}
#define NOBS 62
/* superficie mais alta abaixo dos pes */
static int piso(int px, int pes, int fase) {
    int i, x, y, l, r = solo(px, fase);
    for (i = 0; i < NOBS; i++) {
        obstaculo(i, fase, &x, &y, &l);
        if (px > x - 9 && px < x + l + 9 && y >= pes && y < r) r = y;
    }
    return r;
}
static int dentro(int px, int pes, int fase) {
    int i, x, y, l;
    for (i = 0; i < NOBS; i++)
        if (obstaculo(i, fase, &x, &y, &l) && px > x - 9 && px < x + l + 9 && pes > y) return 1;
    return 0;
}
static int parede(int de, int px, int pes, int fase) {
    if (pes > solo(px, fase) + 5 && solo(px, fase) < solo(de, fase)) return 1; /* barranco */
    return dentro(px, pes, fase) && !dentro(de, pes, fase);
}
/* missao do rio, mundo em trechos de 480: selva, selva, cais e depois o rio */
#define CAIS 960              /* onde comeca a imagem do cais */
#define PONTA (CAIS + 292)    /* ate onde da para andar no cais */
#define BARCO_X (CAIS + 350)  /* barco parado */
#define CAIS2 2880            /* cais de chegada (imagem espelhada) */
#define SAIA 206
static void mundo_rio(int cam, int y0, int so_agua) {
    int x, y;
    for (y = y0; y < H; y++)
        for (x = 0; x < W; ) {
            int wx = cam + x, s = wx / W, u = wx % W, n = W - u;
            const unsigned int *o;
            if (n > W - x) n = W - x;
            static unsigned int esp[W];
            if (s < 3 || s >= 6) {
                int q = (s == 6 || s == 2) ? 205 : BG; /* selva alternada espelhada, sem emenda */
                const int *e = (const int *)(arte + 4 + q * 16);
                o = (const unsigned int *)(arte + e[3]) + y * W + u;
                if (s == 6 || s == 1 || (s > 6 && !(s & 1))) { int k; for (k = 0; k < n; k++) esp[k] = o[W - 1 - u - u - k]; o = esp; }
            } else o = fundo[y] + ((s - 3) % 4) * W + u;
            if (!so_agua) memcpy(&buf[y * 512 + x], o, n * 4);
            else { /* so as colunas de agua */
                int k;
                for (k = 0; k < n; k++)
                    if (wx + k >= CAIS + 300 && wx + k < CAIS2 + 180) buf[y * 512 + x + k] = o[k];
            }
            x += n;
        }
}
/* redesenha a agua por cima dos cascos */
static void agua(int cam) { mundo_rio(cam, CH + 9, 1); }
static void desenha_obstaculos(int cam, int fase) {
    const int *ep = (const int *)(arte + 4 + (fase >= 4 ? PLAT5 + fase - 4 : fase ? PLAT2 + fase - 1 : PLAT) * 16);
    const unsigned int *tex = (const unsigned int *)(arte + ep[3]);
    int i, x, y, l, u, v;
    for (i = 0; i < NOBS; i++) {
        int solido = obstaculo(i, fase, &x, &y, &l);
        x -= cam;
        if (x > W || x + l < 0) continue;
        if (solido) {
            for (v = y; v < solo(cam + x + l / 2, fase); v += 30) spr(BLOCO, x + ((const int *)(arte + 4 + BLOCO * 16))[2], v + 30, 1, 0);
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

typedef struct { int on, x, y, vx, vy, t, morre, baixo, parado, tipo; } Obj;
#define NT 16
#define NI 6
static Obj tiro[NT], bala[NT], ini[NI], gran, boom[8];
/* dificuldade: {facil, normal, dificil} */
static int dif = 1;
static const int D_PASSO[3] = { 250, 180, 110 };  /* caminho entre um inimigo e outro */
static const int D_VIVOS[3] = { 3, 6, 9 };        /* inimigos ao mesmo tempo */
static const int D_CICLO[3] = { 140, 100, 65 };   /* intervalo de tiro */
static const int D_BALA[3] = { 3, 4, 6 };         /* velocidade do tiro inimigo */
static const int D_ESPECIAL[3] = { 5, 3, 2 };     /* 1 especial a cada N */
static const int D_EMBOSCADA[3] = { 8, 5, 3 };    /* chance de emboscada (1 em N) */
static const int D_CHEFE[3] = { 120, 90, 55 };    /* intervalo do canhao */
enum { MENU, JOGO, PERDEU, VENCEU, PAUSA, CONTROLES };
static const unsigned int botoes[6] = { PSP_CTRL_CROSS, PSP_CTRL_SQUARE, PSP_CTRL_CIRCLE, PSP_CTRL_TRIANGLE, PSP_CTRL_LTRIGGER, PSP_CTRL_RTRIGGER };
/* caixotes param tiros e granadas */
static int cobertura(int bx, int by, int fase) {
    int i, x, y, l;
    if (by > solo(bx, fase)) return 1; /* bateu no morro */
    for (i = 0; i < NOBS; i++)
        if (obstaculo(i, fase, &x, &y, &l) && bx >= x && bx <= x + l && by > y && by <= CH) return 1;
    return 0;
}
static void disco(int cx, int cy, int r, unsigned int c, int meio) {
    int y, x, i;
    for (y = -r; y <= r; y++) {
        if (cy + y < 0 || cy + y >= H) continue;
        for (x = 0; x * x + y * y <= r * r; x++);
        for (i = cx - x + 1; i < cx + x; i++) {
            if (i < 0 || i >= W) continue;
            unsigned int *p = &buf[(cy + y) * 512 + i];
            *p = meio ? (((*p >> 1) & 0x7F7F7F) + ((c >> 1) & 0x7F7F7F)) | 0xFF000000u : c;
        }
    }
}
/* imagens extras do pacote (so existem a partir do arte11.bin, com 241 itens) */
#define EXTRAS (*(const int *)arte >= 241)
enum { T_INIMIGOS = 207, T_TEMPO, T_PONTOS, T_ONDA, T_AVANCE, HELI, BOINA = 220 };
/* particulas: poeira, capsulas e faiscas (x, y no mundo; chao = onde somem) */
typedef struct { int x, y, vx, vy, t, g, chao; unsigned int c; } Part;
#define NP 48
static Part part[NP];
static void solta(int x, int y, int vx, int vy, int t, int g, int chao, unsigned int c) {
    static int n;
    Part p = { x, y, vx, vy, t, g, chao, c };
    part[n++ % NP] = p;
}
static void poeira(int x, int y, int n) {
    int i;
    for (i = 0; i < n; i++) solta(x + (i % 3 - 1) * 6, y - 2, i & 1 ? 1 : -1, -(i % 2), 10 + i, 0, y, RGB(190, 160, 120));
}
static void faiscas(int x, int y) {
    int i;
    for (i = 0; i < 6; i++) solta(x, y, i % 3 * 3 - 3, i / 3 * 4 - 4, 10, 1, CH, i & 1 ? RGB(255, 255, 210) : RGB(255, 170, 40));
}
static void desenha_part(int cam, int anda_tempo) {
    int i;
    for (i = 0; i < NP; i++) {
        Part *p = &part[i];
        if (p->t <= 0) continue;
        ret(p->x - cam, p->y, p->g ? 3 : 4, p->g ? 2 : 4, p->c);
        if (!anda_tempo) continue;
        p->x += p->vx; p->y += p->vy; p->vy += p->g; p->t--;
        if (p->y > p->chao) p->t = 0;
    }
}
/* helicoptero: x na tela, y = base do desenho */
static struct { int on, x, y, vida, t, morre, bate, ja; } heli;

/* explosao: clarao, onda, bolas de fogo, fumaca e fagulhas; g = tamanho (1 ou 3) */
static void fogo_efeito(int x, int y, int t, int g) {
    static const signed char d[12][2] = { {0,-10},{7,-7},{10,0},{6,5},{-6,5},{-10,0},{-7,-7},{3,-3},{-3,-4},{9,-9},{-9,-9},{0,-6} };
    int i, k = g + 1;
    if (t < 5) disco(x, y, 8 * k - t * 2, RGB(255, 255, 230), 0);
    if (t < 9 && g > 1) {
        for (i = 0; i < 12; i++) disco(x + d[i][0] * (t + 2) / 2, y + d[i][1] * (t + 2) / 3, 2, RGB(255, 245, 200), 1);
    }
    for (i = 0; i < 2 + g * 2; i++) {
        int px = x + d[i][0] * k * (t + 4) / 40, py = y + d[i][1] * k * (t + 4) / 40 - t / 2;
        int r = 3 * k + t / 3 - (t > 18 ? (t - 18) : 0);
        if (r < 1) continue;
        if (t < 16) {
            disco(px, py, r, RGB(200, 50, 20), 0);
            disco(px, py - 1, r * 2 / 3, RGB(255, 140, 20), 0);
            if (t < 11) disco(px, py - 2, r / 3, RGB(255, 230, 90), 0);
        } else disco(px, py - (t - 16), r, RGB(70, 65, 65), 1);
    }
    if (t < 22)
        for (i = 0; i < 4 + g * 2; i++)
            ret(x + d[i][0] * t * k / 9, y + d[i][1] * t * k / 9 + t * t / 14, 3, 3, i & 1 ? RGB(255, 220, 80) : RGB(255, 120, 30));
}

static Obj *livre(Obj *v, int n) {
    int i;
    for (i = 0; i < n; i++) if (!v[i].on) return &v[i];
    return NULL;
}
static void explode(int x, int y, int g) {
    if (g != 1) toca(g ? S_BOOM : S_FACA);
    Obj *e = livre(boom, 8);
    if (e) { e->on = 1; e->x = x; e->y = y; e->t = 0; e->vx = g; }
}

/* placar: coracao e granada, seguidos de "x" e a quantidade */
static void contador(int x, int y, int n) {
    static const int d[10] = {31599,11415,29671,29647,23497,31183,31215,29257,31727,31695};
    int i, k, c, v[2] = { n / 10, n % 10 };
    for (k = 1; k >= 0; k--) /* sombra e depois o "x" branco */
        for (i = 0; i < 5; i++) {
            unsigned int cor = k ? RGB(20, 10, 10) : RGB(255, 255, 255);
            ret(x + i * 2 + k, y + 4 + i * 2 + k, 2 + k, 2 + k, cor);
            ret(x + 8 - i * 2 + k, y + 4 + i * 2 + k, 2 + k, 2 + k, cor);
        }
    x += 14;
    for (c = v[0] ? 0 : 1; c < 2; c++, x += 12)
        for (i = 0; i < 15; i++)
            if (d[v[c]] >> (14 - i) & 1) {
                ret(x + i % 3 * 3 + 1, y + i / 3 * 3 + 1, 3, 3, RGB(20, 10, 10));
                ret(x + i % 3 * 3, y + i / 3 * 3, 3, 3, RGB(255, 255, 255));
            }
}
static void coracao(int x, int y) {
    static const char *h[9] = { ".kk...kk.", "krrk.krrk", "krwrkrrrk", "krrrrrrrk", "krrrrrrrk", ".krrrrrk.", "..krrrk..", "...krk...", "....k...." };
    int i, j;
    for (j = 0; j < 9; j++)
        for (i = 0; i < 9; i++)
            if (h[j][i] != '.')
                ret(x + i * 2, y + j * 2, 2, 2, h[j][i] == 'k' ? RGB(30, 5, 5) : h[j][i] == 'w' ? RGB(255, 200, 200) : RGB(230, 40, 50));
}
static void icone_granada(int x, int y) { /* mesmo desenho do jogo, em dobro */
    const int *e = (const int *)(arte + 4 + GRAN * 16);
    const unsigned int *p = (const unsigned int *)(arte + e[3]);
    int i, j;
    for (j = 0; j < e[1]; j++)
        for (i = 3; i < e[0]; i++) /* sem os riscos de movimento */
            if (p[j * e[0] + i] >> 24) ret(x + i * 2 - 1, y + j * 2 - 1, 4, 4, RGB(235, 240, 210)); /* contorno claro */
    for (j = 0; j < e[1]; j++)
        for (i = 3; i < e[0]; i++) /* sem os riscos de movimento */
            if (p[j * e[0] + i] >> 24) ret(x + i * 2, y + j * 2, 2, 2, p[j * e[0] + i]);
}

static void tela_morte(int seg, int inimigos, int pontos) {
    static const char *c[11] = { "...bbbbb...", ".bbbbbbbbb.", "bbbbbbbbbbb", "bb...b...bb", "bb...b...bb", "bbbbbbbbbbb", ".bbbb.bbbb.", "..bbbbbbb..", "..b.b.b.b..", "..bbbbbbb..", "..........." };
    int i, j;
    for (i = 0; i < 512 * H; i++) /* escurece a cena em vermelho */
        buf[i] = RGB((buf[i] & 255) / 4 + 30, ((buf[i] >> 8) & 255) / 8, ((buf[i] >> 16) & 255) / 8);
    for (j = 0; j < 11; j++)
        for (i = 0; i < 11; i++)
            if (c[j][i] == 'b') ret(W / 2 - 27 + i * 5, 14 + j * 5, 5, 5, RGB(230, 225, 205));
    centro(FIM, 100);
    ret(120, 110, 240, 2, RGB(200, 50, 40));
    spr(T_INIMIGOS, 185, 140, 1, 0); numero(270, 123, inimigos);
    spr(T_TEMPO, 185, 170, 1, 0); /* minutos:segundos */
    numero(270, 153, seg / 60 * 1000 + seg % 60);
    ret(294, 153, 12, 15, RGB(40, 6, 6)); ret(298, 156, 3, 3, RGB(255, 255, 255)); ret(298, 162, 3, 3, RGB(255, 255, 255));
    spr(T_PONTOS, 185, 200, 1, 0); numero(270, 183, pontos);
    centro(APERTE, 245);
}

/* MISSOES: a tela trava ate cumprir. 5 por fase, em ordem diferente a cada fase */
enum { M_ONDA, M_REFEM, M_BOMBA, M_ANTENA, M_HELI };
static const char *const M_TEXTO[5] = { "SOBREVIVA AO ATAQUE", "SALVE O REFEM: ATIRE NA JAULA", "DESARME A BOMBA: SEGURE BAIXO", "DESTRUA A ANTENA", "ABATA O HELICOPTERO" };
/* letras 3x5: cada digito octal e uma linha */
static void texto(const char *s, int y, unsigned int cor) {
    static const int f[26] = { 025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,057755,
        065555,025552,065644,025573,065655,034216,072222,055557,055552,055775,055255,055222,071247 };
    int x = W / 2 - (int)strlen(s) * 4, i, sombra;
    for (; *s; s++, x += 8)
        for (sombra = 1; sombra >= 0; sombra--)
            for (i = 0; i < 15; i++) {
                int bit = *s == ':' ? (i == 4 || i == 10) : *s >= 'A' && *s <= 'Z' && (f[*s - 'A'] >> (14 - i) & 1);
                if (bit) ret(x + i % 3 * 2 + sombra, y + i / 3 * 2 + sombra, 2, 2, sombra ? RGB(20, 10, 10) : cor);
            }
}
static void desenha_missao(int tipo, int x, int chao, int vida, int t, int prog, int tempo) {
    int i;
    if (tipo == M_REFEM) {
        spr((pele == 4 ? SOMBRA : BIA) + 4, x, chao, -1, 0);
        for (i = -24; i <= 24; i += 8) ret(x + i, chao - 62, 2, 62, RGB(90, 90, 100));
        ret(x - 26, chao - 66, 54, 5, RGB(60, 60, 70)); ret(x - 26, chao - 3, 54, 4, RGB(60, 60, 70));
    } else if (tipo == M_ANTENA) {
        for (i = 0; i < 88; i += 8) { ret(x - 16 + i / 8, chao - i - 8, 3, 9, RGB(70, 70, 80)); ret(x + 14 - i / 8, chao - i - 8, 3, 9, RGB(70, 70, 80)); ret(x - 14 + i / 8, chao - i - 8, 28 - i / 4, 2, RGB(160, 160, 170)); }
        ret(x - 1, chao - 106, 3, 20, RGB(160, 160, 170)); ret(x - 4, chao - 112, 9, 8, t % 30 < 15 ? RGB(255, 40, 40) : RGB(110, 20, 20));
    } else if (tipo == M_BOMBA) {
        disco(x, chao - 14, 14, RGB(35, 35, 40), 0); ret(x - 5, chao - 33, 10, 7, RGB(90, 90, 100));
        ret(x - 3, chao - 17, 7, 7, t % 20 < 10 ? RGB(255, 40, 40) : RGB(110, 20, 20));
        contador(x - 20, chao - 58, tempo / 60);
        ret(x - 30, chao - 70, 60, 6, RGB(20, 10, 10)); ret(x - 29, chao - 69, 58 * prog / 180, 4, RGB(80, 230, 100));
        return;
    } else return;
    ret(x - 30, chao - 122, 60, 6, RGB(20, 10, 10)); ret(x - 29, chao - 121, 58 * (vida > 0 ? vida : 0) / (tipo == M_ANTENA ? 25 : 16), 4, RGB(240, 60, 40));
}

int main(void) {
    int th = sceKernelCreateThread("cb", threadSaida, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);
    int ts = sceKernelCreateThread("som", threadSom, 0x12, 0x4000, 0, NULL);
    if (ts >= 0) sceKernelStartThread(ts, 0, NULL);
    unsigned int *vram = (unsigned int *)(0x40000000 | (uintptr_t)sceGeEdramGetAddr());
    sceDisplaySetMode(0, W, H);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    int estado = MENU, fase = 0, px = 80, py = CH, vy = 0, vx = 0, lado = 1, cam = 0, t = 0, q = 0;
    int vidas = 5, inv = 0, espera = 0, pontos = 0, granadas = 10, cima = 0, lanca = 0, anda = 0;
    int mortos = 0, aviso = 0, chefe = 0, cx = 0, cvida = 0, cmax = 1, cmorre = 0, bate = 0, i, j, combo = 0, combo_t = 0;
    unsigned int antes = 0;
    int agacha = 0, baixo = 0, mira = 0, noar = 0, prox = 0, fogo = 0;
    int sel = 0, volta = MENU, espera_botao = 0, treme = 0, faca = 0, escolha = 0, prox_tipo = 0, prox_spawn = 150;
    int veic = 0, vhp = 8, tqx = 430, comb = 1800, bomba = 0, hitpause = 0;
    int parou = 0, cam_antes = 0, onda = 0;
    int tempo = 0, abatidos = 0, zera = 0;
    int missao = -1, feitas = 0, mx = 0, mvida = 0, mortos0 = 0, prog = 0, prazo = 0, trava = 0, ok_msg = 0;
    unsigned int mapa[3] = { PSP_CTRL_CROSS, PSP_CTRL_SQUARE, PSP_CTRL_CIRCLE };
    carrega(0);

    while (rodando) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        unsigned int b = c.Buttons, novo = b & ~antes;
        antes = b;
        /* combo: expira 60 frames sem novo acerto */
        if (combo > 0 && t > combo_t + 60) combo = 0;
        if (hitpause > 0) { hitpause--; continue; }
        if (estado != PAUSA) t++;
        int nova = -1;
        if (estado != JOGO) {
            int itens = estado == MENU ? 5 : 4;
            if (novo & (PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_CROSS)) toca(S_MENU);
            if (estado == MENU && sel == 2 && (novo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_CROSS))) {
                escolha = (escolha + ((novo & PSP_CTRL_LEFT) ? 6 : 1)) % 7; fase = escolha; carrega(fase);
            }
            if (estado == MENU && sel == 1 && (novo & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT))) pele = (novo & PSP_CTRL_LEFT) ? (pele == 0 ? 5 : pele == 5 ? 4 : 0) : (pele == 0 ? 4 : pele == 4 ? 5 : 0);
            int ok = (novo & (PSP_CTRL_CROSS | PSP_CTRL_START)) != 0;
            if (estado == PERDEU || estado == VENCEU) {
                if (ok && (novo & PSP_CTRL_START)) { estado = MENU; sel = 0; }
            } else if (espera_botao) {
                for (i = 0; i < 6; i++)
                    if (novo & botoes[i]) {
                        for (j = 0; j < 3; j++) if (mapa[j] == botoes[i]) mapa[j] = mapa[sel];
                        mapa[sel] = botoes[i]; espera_botao = 0; break;
                    }
            } else {
                if (novo & PSP_CTRL_UP) sel = (sel + itens - 1) % itens;
                if (novo & PSP_CTRL_DOWN) sel = (sel + 1) % itens;
                if (estado == MENU && ok) {
                    if (sel == 0) { estado = JOGO; vidas = 7 - dif * 2; pontos = 0; nova = escolha; zera = 1; }
                    else if (sel == 1) pele = pele == 0 ? 4 : pele == 4 ? 5 : 0;
                    else if (sel == 2) { }
                    else if (sel == 3) { estado = CONTROLES; volta = MENU; sel = 0; }
                    else dif = (dif + 1) % 3;
                } else if (estado == PAUSA) {
                    if ((novo & PSP_CTRL_START) || (ok && sel == 0)) estado = JOGO;
                    else if (ok && sel == 1) { estado = CONTROLES; volta = PAUSA; sel = 0; }
                    else if (ok && sel == 2) { estado = JOGO; vidas = 7 - dif * 2; nova = fase; pontos = 0; zera = 1; }
                    else if (ok) { estado = MENU; sel = 0; }
                } else if (estado == CONTROLES && ok) {
                    if (sel == 3) { estado = volta; sel = volta == MENU ? 3 : 1; }
                    else espera_botao = 1;
                }
            }
        } else if (novo & PSP_CTRL_START) {
            estado = PAUSA; sel = 0;
        } else {
            tempo++;
            anda = 0;
            cima = (b & PSP_CTRL_UP) || c.Ly < 60;
            baixo = (b & PSP_CTRL_DOWN) || c.Ly > 195;
            int chao_h = veic == 2 ? CH + 14 : veic == 1 ? solo(px, fase) : piso(px, py, fase);
            if (veic != 2 && vy == 0 && chao_h > py && chao_h - py <= 4) py = chao_h; /* desce rampa sem "cair" */
            noar = py < chao_h;
            agacha = baixo && !noar && !veic;
            {
                int dx = 0;
                if ((b & PSP_CTRL_LEFT) || c.Lx < 60) { dx = -1; lado = -1; }
                if ((b & PSP_CTRL_RIGHT) || c.Lx > 195) { dx = 1; lado = 1; }
                /* aceleração / desaceleração suave (peso do personagem) */
                int alvoVX = dx ? dx * (agacha ? 1 : 2) : 0;
                if (noar) alvoVX = dx ? dx * 1 : 0; /* no ar: correção limitada */
                if (alvoVX > vx) vx++;
                else if (alvoVX < vx) vx--;
                if (dx == 0) {
                    if (vx > 0) vx--;
                    else if (vx < 0) vx++;
                }
                if (vx != 0) {
                    int nx = px + vx;
                    anda = 1;
                    if (veic || !parede(px, nx, py, fase)) px = nx;
                    else { /* bateu na parede: perde um pouco de velocidade */
                        if (vx > 0) vx--;
                        else if (vx < 0) vx++;
                    }
                }
            }
            if (fase == 6 && !veic && cam <= CAIS) {
                if (px > PONTA) px = PONTA;
                if ((novo & PSP_CTRL_UP) && !noar && px > PONTA - 40) { /* embarca */
                    veic = 2; vhp = 10; px = BARCO_X; py = CH + 14; vy = 0; cam = CAIS; inv = 45;
                    memset(ini, 0, sizeof ini); memset(bala, 0, sizeof bala);
                    prox_spawn = cam + 150; toca(S_MENU);
                }
            }
            if (fase == 6 && veic == 2 && px >= CAIS2 + 130) { /* acabou o combustivel: desce no cais */
                veic = 0; px = CAIS2 + 210; py = CH; vy = -9; inv = 60; toca(S_PULO);
                memset(ini, 0, sizeof ini); memset(bala, 0, sizeof bala); prox_spawn = cam + 250;
            }
            if (fase == 6 && !veic && cam > CAIS + W && px < CAIS2 + 200) px = CAIS2 + 200;
            if (veic == 1 && (baixo || bomba) && (novo & mapa[0])) { veic = 0; tqx = px; vy = -10; inv = 30; } /* sai do tanque */
            else if ((novo & mapa[0]) && !noar) {
                if (agacha && py < solo(px, fase)) { py += 4; vy = 1; } else { vy = veic ? -10 : -13; toca(S_PULO); }
            } else if (!veic && !bomba && tqx >= 0 && cima && !noar && py >= solo(px, fase) - 2 && px > tqx - 45 && px < tqx + 45) {
                veic = 1; px = tqx; toca(S_MENU); /* entra no tanque */
            }
            {
                int chao = veic == 2 ? CH + 14 : veic == 1 ? solo(px, fase) : piso(px, py, fase);
                if (veic != 2 && vy == 0 && chao > py && chao - py <= 4) py = chao;
                vy++; if (vy > 12) vy = 12;
                py += vy;
                if (py >= chao) {
                    if (vy > 6 && veic != 2) poeira(px, chao, 8);
                    py = chao; vy = 0;
                }
                if (anda && !noar && veic != 2 && t % 9 == 0) poeira(px - 10 * lado, py, 2);
            }
            int vivos = 0;
            for (i = 0; i < NI; i++) if (ini[i].on && !ini[i].morre) vivos++;
            if (vivos == 0) {
                if (fase == 6 && veic == 2 && !chefe && cam < FIMFASE) { cam++; px++; } /* o rio empurra */
            }
            if (px < cam + 20) px = cam + 20;
            if (px > cam + W - 20) px = cam + W - 20;
            if (!chefe && vivos == 0) { /* camera suave, mostra mais do que vem pela frente, apenas se ninguém vivo */
                if (px - cam > 200) cam = px - 200;
                if (veic != 2 && lado > 0 && px - cam > 150) cam++;
            }
            if (fase == 6 && !veic && cam > CAIS && cam < CAIS2 - W) cam = CAIS;
            if (missao >= 0 && cam > trava) cam = trava; /* tela travada na missao */
            if (fase != 6 && !chefe && missao < 0 && feitas < 5 && cam >= 1500 + feitas * 1700) {
                missao = (feitas + fase) % 5;
                if (missao == M_HELI && (!EXTRAS || fase == 4)) missao = M_ONDA;
                trava = cam; mx = cam + 340; mortos0 = mortos; prog = 0; prazo = 25 * 60;
                mvida = missao == M_ANTENA ? 25 : 16; onda = 80; toca(S_ALARME);
                if (missao == M_HELI && !heli.on) { memset(&heli, 0, sizeof heli); heli.on = 1; heli.x = W + 100; heli.y = 110; heli.vida = 10 + dif * 5; }
            }
            if (missao >= 0) {
                int fim = 0;
                if (missao == M_ONDA) fim = mortos - mortos0 >= 6 + dif * 2;
                else if (missao == M_HELI) fim = !heli.on;
                else if (missao == M_BOMBA) {
                    if (!veic && !noar && baixo && px > mx - 34 && px < mx + 34) prog++; else prog = 0;
                    fim = prog >= 180;
                    if (!fim && --prazo <= 0) { explode(mx, solo(mx, fase) - 30, 3); treme = 20; vidas--; inv = 120; toca(S_DANO); prazo = 25 * 60; }
                } else fim = mvida <= 0;
                if (fim) { /* recompensa */
                    if (missao == M_ANTENA) { explode(mx, solo(mx, fase) - 50, 3); treme = 14; }
                    if (missao == M_REFEM) { vidas++; granadas += 5; }
                    granadas += 3; pontos += 1000; missao = -1; feitas++; ok_msg = 100; toca(S_MENU);
                }
            }
            if (ok_msg) ok_msg--;
            /* nas fases 2, 4 e 6 o chefe chama apoio aereo */
            if (EXTRAS && chefe && !cmorre && (fase & 1) && !heli.on && t % 600 == 0) {
                memset(&heli, 0, sizeof heli); heli.on = 1; heli.x = W + 100; heli.y = 110; heli.vida = 8; onda = 80; toca(S_ALARME);
            }
            if (espera) espera--;
            if (lanca) lanca--;
            if (inv) inv--;
            if (aviso) aviso--;
            if (fogo) fogo--;
            {
                int perto = 0;
                for (i = 0; i < NI; i++) {
                    int d = (ini[i].x - px) * lado;
                    if (ini[i].on && !ini[i].morre && d > -8 && d < 48 && ini[i].y - py < 30 && py - ini[i].y < 30) perto = 1;
                }
                int tri = (novo & PSP_CTRL_TRIANGLE) && mapa[0] != PSP_CTRL_TRIANGLE && mapa[1] != PSP_CTRL_TRIANGLE && mapa[2] != PSP_CTRL_TRIANGLE;
                if (!veic && !faca && (tri || (perto && (b & mapa[1])))) { faca = 18; toca(S_FACA); }
            }
            if (faca) {
                if (--faca == 11) { /* momento do golpe */
                    for (i = 0; i < NI; i++) {
                        int d = (ini[i].x - px) * lado;
                        if (ini[i].on && !ini[i].morre && d > -8 && d < 54 && ini[i].y - py < 30 && py - ini[i].y < 30) {
                            ini[i].morre = 1; mortos++; pontos += 200; combo++; combo_t = t; explode(ini[i].x, ini[i].y - 36, 0);
                        }
                    }
                    if (chefe && !cmorre && (cx - px) * lado > 0 && (cx - px) * lado < 100) { cvida -= 3; bate = 6; }
                }
            }
            if (veic && (b & mapa[1]) && !espera && !bomba) {
                Obj *o = livre(tiro, NT);
                if (o) {
                    int alto = cima;
                    o->on = 1; o->tipo = veic == 1; fogo = 10; mira = alto;
                    espera = veic == 1 ? 24 : 5;
                    toca(veic == 1 ? S_CANHAO : S_TIRO);
                    o->x = px + (veic == 1 ? (alto ? 36 : 52) : 46) * lado;
                    o->y = py - (veic == 1 ? (alto ? 76 : 53) : 65);
                    o->vx = (alto ? 8 : 11) * lado; o->vy = alto ? -8 : 0;
                    if (veic == 1) poeira(px - 30 * lado, py, 6);
                }
            }
            if (!veic && (b & mapa[1]) && !espera && !faca) {
                Obj *o = livre(tiro, NT);
                if (o) {
                    o->tipo = 0;
                    o->on = 1; espera = 7; fogo = 10; toca(S_TIRO);
                    mira = cima ? (!(anda && !noar) ? 2 : 1) : (baixo && noar) ? 3 : 0;
                    o->x = px + (mira == 0 ? 36 : mira == 1 ? 28 : mira == 2 ? 9 : 24) * lado;
                    o->y = py - (mira == 2 ? 72 : mira == 1 ? 58 : mira == 3 ? 22 : agacha ? 30 : 40);
                    o->vx = mira == 0 ? 11 * lado : mira == 2 ? 0 : 8 * lado;
                    o->vy = mira == 2 ? -11 : mira == 1 ? -9 : mira == 3 ? 8 : 0;
                    solta(px + 8 * lado, py - (agacha ? 30 : 42), -2 * lado, -4, 30, 1, solo(px, fase), RGB(240, 200, 70)); /* capsula */
                }
            }
            if ((novo & mapa[2]) && !gran.on && granadas) {
                granadas--; lanca = 14;
                gran.on = 1; gran.x = px + 14 * lado; gran.y = py - (agacha ? 30 : 46); gran.vx = (anda ? 10 : 8) * lado; gran.vy = -10;
            }
            if (!chefe && cam >= FIMFASE) {
                chefe = 1; aviso = 90; cx = cam + W + 90;
                cvida = cmax = (30 + fase * 15) * (dif + 2) / 3; cmorre = 0;
            }
            /* sentinelas nas plataformas */
            {
                int x, y, l;
                while (!chefe && prox < NOBS) {
                    int solido = obstaculo(prox, fase, &x, &y, &l);
                    if (x > cam + W) break;
                    if (fase != 6 && !solido && prox % (dif == 0 ? 4 : 2) == 0) {
                        Obj *o = livre(ini, NI);
                        if (o) { memset(o, 0, sizeof *o); o->on = 1; o->parado = 1; o->x = x + l / 2; o->y = y; o->vx = -1; o->tipo = prox_tipo % D_ESPECIAL[dif] ? 0 : (fase && prox_tipo / D_ESPECIAL[dif] % 2) ? 1 : 2; }
                    }
                    prox++;
                }
            }
            vivos = 0;
            for (i = 0; i < NI; i++) if (ini[i].on && !ini[i].morre) vivos++;
            if (!chefe && (cam >= prox_spawn || (missao >= 0 && missao != M_HELI && t % 80 == 0)) && vivos < D_VIVOS[dif] && !(fase == 6 && !veic && cam > CAIS - 300 && cam <= CAIS) && !(veic == 2 && cam > CAIS2 - 500)) {
                prox_spawn = cam + D_PASSO[dif] - fase * 10;
                prox_tipo++;
                int emboscada = (prox_tipo % D_EMBOSCADA[dif] == 0);
                Obj *o = livre(ini, NI);
                if (o) { memset(o, 0, sizeof *o); o->on = 1; 
                    if (emboscada) { /* emboscada: nasce atrás do jogador */
                        o->x = px - (lado > 0 ? 80 : -80);
                        o->y = solo(o->x, fase);
                        o->vx = lado; /* avança em direção ao jogador */
                        o->tipo = 2; /* faqueiro para emboscada */
                    } else {
                        o->x = cam + W + 30;
                        o->y = solo(o->x, fase);
                        o->vx = -1;
                        o->tipo = prox_tipo % D_ESPECIAL[dif] ? 0 : (fase && prox_tipo / D_ESPECIAL[dif] % 2) ? 1 : 2;
                    }
                    if (EXTRAS && !o->tipo && prox_tipo % 3 == 1) o->tipo = 4;
                    if (fase == 6 && veic == 2) { o->tipo = 3; o->baixo = 3; o->y = CH + 14; o->x = cam + W + 80; prox_spawn += 90; }
                }
            }
            for (i = 0; i < NI; i++) {
                Obj *o = &ini[i];
                if (!o->on) continue;
                if (o->x < cam - 90) { o->on = 0; continue; }
                if (o->morre) { if (o->morre == 2) toca(S_MORTE); if (++o->morre > 45) o->on = 0; continue; }
                int d = px - o->x, chao = piso(o->x, o->y, fase), passo = 0;
                o->vx = d > 0 ? 1 : -1;
                if (o->tipo == 3) { /* barco inimigo, sempre de frente */
                    o->vx = -1;
                    if (o->x > px + 200 || o->x > cam + W - 60) o->x -= 1; else o->x += 1;
                    if (++o->t % D_CICLO[dif] == 40) {
                        Obj *sh = livre(bala, NT);
                        if (sh) { sh->on = 1; sh->x = o->x - 60; sh->y = CH - 22; sh->vx = -D_BALA[dif]; sh->vy = 0; sh->t = 1; }
                    }
                    if (!inv && o->x - px < 90 && o->x - px > -90 && py > CH - 30) { DANO; px -= lado * 3; py += 2; }
                    continue;
                }
                if (veic == 1 && o->tipo == 2 && d < 55 && d > -55 && py > o->y - 40) { o->morre = 1; mortos++; pontos += 100; continue; }
                if (o->tipo == 2) { /* faqueiro */
                    int nx = o->x + o->vx * (dif == 2 ? 2 : (t & 1) + 1); /* 1,5 */
                    passo = 1;
                    if (!parede(o->x, nx, o->y, fase)) o->x = nx;
                    else if (o->y >= chao) o->vy = -12;
                    if (!inv && d > -18 && d < 18 && py > o->y - 40 && py - 40 < o->y) { DANO; px -= lado * 3; py += 2; }
                } else if (!o->parado && (d > 170 || d < -170)) {
                    int nx = o->x + o->vx * (dif == 0 ? (t & 1) : 1);
                    passo = 1; o->t = 0;
                    if (!parede(o->x, nx, o->y, fase)) o->x = nx;
                    else if (o->y >= chao) o->vy = -12; /* pula o obstaculo */
                }
                if (o->vy == 0 && chao > o->y && chao - o->y <= 4) o->y = chao;
                o->vy++; if (o->vy > 12) o->vy = 12;
                o->y += o->vy;
                if (o->y >= chao) { o->y = chao; o->vy = 0; }
                if (!passo && d < 300 && d > -300) {
                    int ciclo = D_CICLO[dif] - (fase > 3 ? 3 : fase) * 8;
                    if (++o->t % ciclo == 1) o->baixo = (o->t / ciclo + i) & 1;
                    if (o->t % ciclo == 30 || (o->tipo == 4 && o->t % ciclo == 38)) { /* boina: rajada de 2 */
                        Obj *sh = livre(bala, NT);
                        if (sh) {
                                                        sh->on = 1; sh->x = o->x + 30 * o->vx; sh->y = o->y - (o->baixo ? 27 : 52);
                            sh->vx = D_BALA[dif] * o->vx; sh->t = 0;
                            sh->vy = 0;
                            if (o->tipo == 1) { sh->t = 2; sh->vx = d / 36; sh->vy = -9; sh->y = o->y - 56; }
                        }
                    }
                }
            }
            if (chefe && cmorre == 0) {
                int alvo = cam + 390 - (t / 180 % 2) * 80;
                if (cx > alvo) cx -= 2; else if (cx < alvo) cx += 1;
                if (cx < cam + W && fase >= 2 && t % 150 == 75) { /* bomba em arco */
                    Obj *s = livre(bala, NT);
                    if (s) { s->on = 1; s->x = cx - 20; s->y = CH - 100; s->vx = (px - cx + 20) / 40; s->vy = -11; s->t = 2; }
                }
                if (cx < cam + W && (t % (D_CHEFE[dif] - (fase > 3 ? 3 : fase) * 5) == 0 || (((fase & 1) || fase >= 4) && (t % (D_CHEFE[dif] - (fase > 3 ? 3 : fase) * 5) == 8 || t % (D_CHEFE[dif] - (fase > 3 ? 3 : fase) * 5) == 16)))) {
                    Obj *s = livre(bala, NT);
                    if (s) { s->on = 1; s->x = cx - 62; s->y = CH - 48; s->vx = -D_BALA[dif]; s->vy = 0; s->t = 1; }
                }
                if (!inv && px > cx - 55 && py > CH - 70) { DANO; px = cx - 100; }
            } else if (chefe && ++cmorre > 220) {
                if (fase == 6) estado = VENCEU; else nova = fase + 1;
            }
            bate = chefe && !cmorre && bate > 0 ? bate - 1 : 0;
            for (i = 0; i < NT; i++) {
                Obj *o = &tiro[i];
                if (o->on) {
                    o->x += o->vx; o->y += o->vy;
                    int estoura = 0;
                    if (cobertura(o->x, o->y, fase)) { o->on = 0; estoura = o->tipo; }
                    if (o->x < cam - 10 || o->x > cam + W + 10 || o->y < 0 || o->y > CH) o->on = 0;
                    for (j = 0; o->on && j < NI; j++) {
                        Obj *e = &ini[j];
                        int meia = e->tipo == 3 ? 55 : 18, alt = e->tipo == 3 ? 84 : 64;
                        if (e->on && !e->morre && o->x > e->x - meia && o->x < e->x + meia && o->y > e->y - alt && o->y < e->y) {
                            o->on = 0; estoura = o->tipo; faiscas(o->x, o->y);
                            if (e->tipo == 3 && !o->tipo && --e->baixo > 0) { explode(o->x, o->y, 1); continue; }
                            /* knockback moderado: empurra o inimigo na direcao do tiro */
                            e->x += (o->vx > 0) ? 6 : (o->vx < 0) ? -6 : 0;
                            e->y -= 3;
                            e->morre = 1; mortos++; pontos += e->tipo == 3 ? 300 : 100; combo++; combo_t = t; hitpause = 1;
                        }
                    }
                    if (o->on && chefe && !cmorre && o->x > cx - 50 && o->x < cx + 60 && o->y > CH - 92) {
                        o->on = 0; cvida -= o->tipo ? 4 : 1; bate = 3; faiscas(o->x, o->y); estoura = o->tipo;
                        explode(o->x, o->y, 1);
                    }
                    if (estoura) { /* bala de canhao */
                        explode(o->x, o->y, 3); treme = 8;
                        for (j = 0; j < NI; j++)
                            if (ini[j].on && !ini[j].morre && ini[j].x > o->x - 50 && ini[j].x < o->x + 50 && ini[j].y > o->y && ini[j].y < o->y + 90) { ini[j].morre = 1; mortos++; pontos += 100; }
                    }
                }
                if (o->on && heli.on && !heli.morre && o->x > cam + heli.x - 55 && o->x < cam + heli.x + 55 && o->y > heli.y - 62 && o->y < heli.y) {
                    o->on = 0; heli.vida -= o->tipo ? 6 : 1; heli.bate = 3; faiscas(o->x, o->y);
                }
                if (o->on && (missao == M_REFEM || missao == M_ANTENA) && mvida > 0 && o->x > mx - 24 && o->x < mx + 24 && o->y > solo(mx, fase) - 112 && o->y < solo(mx, fase)) {
                    o->on = 0; mvida -= o->tipo ? 6 : 1; faiscas(o->x, o->y);
                }
                o = &bala[i];
                if (o->on) {
                    o->x += o->vx;
                    o->y += o->vy;
                    if (o->t == 2) {
                        o->vy += t & 1; /* granada inimiga */
                        if (o->y >= solo(o->x, fase) - 4) {
                            o->on = 0; explode(o->x, solo(o->x, fase) - 14, 3); treme = 8;
                            if (veic && px > o->x - 60 && px < o->x + 60) vhp--;
                            if (!inv && px > o->x - (veic ? 60 : 36) && px < o->x + (veic ? 60 : 36) && py > solo(o->x, fase) - 50) { DANO; }
                        }
                    }
                    if (o->x < cam - 10 || o->x > cam + W + 40 || o->y > CH) { o->on = 0; }
                    if (cobertura(o->x, o->y, fase)) o->on = 0;
                    if (o->on && !inv && o->x > px - (veic ? 48 : 10) && o->x < px + (veic ? 48 : 10) && o->y > py - (agacha ? 40 : 60) && o->y < py) {
                        o->on = 0; DANO;
                    }
                }
            }
            if (heli.on) {
                int hw = cam + heli.x;
                if (heli.bate) heli.bate--;
                if (heli.morre) { /* cai soltando fumaca */
                    heli.y += 3; heli.x -= 1;
                    if (++heli.morre % 10 == 0) explode(hw, heli.y - 30, 1);
                    if (heli.y >= solo(hw, fase)) { explode(hw, heli.y - 30, 3); treme = 16; heli.on = 0; }
                } else {
                    int sai = ++heli.t > 1500; /* vai embora se demorar */
                    int alvo = sai ? -140 : 300 + ((heli.t / 150) & 1) * 110;
                    if (heli.x > alvo) heli.x -= 2; else if (heli.x < alvo) heli.x += 1;
                    heli.y = 106 + (heli.t / 3 % 16 < 8 ? heli.t / 3 % 16 : 16 - heli.t / 3 % 16);
                    if (sai && heli.x < -120) heli.on = 0;
                    if (!sai && heli.x < W && heli.t % (130 - dif * 25) == 60) {
                        Obj *sh = livre(bala, NT);
                        if (sh) { sh->on = 1; sh->x = hw; sh->y = heli.y; sh->vx = (px - hw) / 25; sh->vy = 0; sh->t = 2; }
                    }
                    if (heli.vida <= 0) { heli.morre = 1; pontos += 1000; mortos++; explode(hw, heli.y - 30, 3); treme = 10; }
                }
            }
            /* parado sem inimigos: mostra AVANCE */
            parou = (cam - cam_antes > 1 || cam < cam_antes || vivos || heli.on || chefe || missao >= 0) ? 0 : parou + 1;
            cam_antes = cam;
            if (onda) onda--;
            if (gran.on) {
                gran.x += gran.vx; gran.vy++; gran.y += gran.vy;
                int boomg = (heli.on && !heli.morre && gran.x > cam + heli.x - 55 && gran.x < cam + heli.x + 55 && gran.y > heli.y - 62 && gran.y < heli.y) || gran.y >= solo(gran.x, fase) - 4 || cobertura(gran.x, gran.y, fase) || (chefe && !cmorre && gran.x > cx - 50 && gran.y > CH - 92);
                for (j = 0; j < NI; j++)
                    if (ini[j].on && !ini[j].morre && gran.x > ini[j].x - 18 && gran.x < ini[j].x + 18 && gran.y > ini[j].y - 64 && gran.y < ini[j].y) boomg = 1;
                if (boomg) {
                    gran.on = 0;
                    explode(gran.x, gran.y - 14, 3); treme = 14;
                    if ((missao == M_REFEM || missao == M_ANTENA) && gran.x > mx - 70 && gran.x < mx + 70) mvida -= 8;
                    for (j = 0; j < NI; j++)
                        if (ini[j].on && !ini[j].morre && ini[j].x > gran.x - 65 && ini[j].x < gran.x + 65 && ini[j].y > gran.y - 70 && ini[j].y < gran.y + 90) {
                            ini[j].morre = 1; mortos++; pontos += 100;
                        }
                    if (chefe && !cmorre && gran.x > cx - 80 && gran.x < cx + 80) { cvida -= 8; bate = 6; }
                    if (heli.on && !heli.morre && gran.x > cam + heli.x - 80 && gran.x < cam + heli.x + 80 && gran.y < heli.y + 30) { heli.vida -= 6; heli.bate = 6; }
                }
            }
            if (chefe && !cmorre && cvida <= 0) { cvida = 0; cmorre = 1; pontos += 2000; }
            if (veic == 1 && !bomba) {
                if (comb > 0) comb--;
                else { veic = 0; tqx = -1; vy = -10; inv = 60; } /* sem combustivel */
            }
            if (veic == 1 && vhp <= 0 && !bomba) bomba = 180; /* vai explodir: saia! */
            if (bomba) {
                if (bomba % 30 == 0) toca(S_ALARME);
                if (--bomba == 0) {
                    int ex = veic == 1 ? px : tqx;
                    explode(ex, solo(ex, fase) - 30, 3); explode(ex + 30, solo(ex, fase) - 50, 3); treme = 20;
                    if (veic == 1) { veic = 0; vidas--; inv = 120; vy = -12; toca(S_DANO); }
                    tqx = -1;
                }
            }
            if (veic == 2 && vhp <= 0) { explode(px, py - 30, 3); treme = 16; vidas--; vhp = 10; inv = 150; }
            if (vidas <= 0) estado = PERDEU;
        }
        if (nova >= 0) {
            abatidos = zera ? 0 : abatidos + mortos;
            if (zera) tempo = 0;
            zera = 0;
            fase = nova; carrega(fase);
            memset(tiro, 0, sizeof tiro); memset(bala, 0, sizeof bala); memset(ini, 0, sizeof ini);
            memset(boom, 0, sizeof boom); memset(part, 0, sizeof part); memset(&heli, 0, sizeof heli); parou = onda = cam_antes = 0; missao = -1; feitas = ok_msg = 0;
            gran.on = 0; px = 80; py = CH; vy = 0; vx = 0; cam = 0; prox = 0; prox_spawn = 150; lado = 1; granadas = 10; mortos = 0; chefe = 0; inv = 90; aviso = 90;
            veic = 0; vhp = 8; comb = 1800; bomba = 0; tqx = (fase == 0 || fase == 2 || fase == 4) ? 430 : -1;
        }

        int tx = 0;
        if (treme && estado != PAUSA) { tx = (treme-- & 2) ? 5 : -5; cam += tx; if (cam < 0) { cam -= tx; tx = 0; } }
        if (fase == 6) mundo_rio((estado == MENU || (estado == CONTROLES && volta == MENU)) ? 1440 : cam, 0, 0);
        else cenario(cam);
        if (estado == MENU || (estado == CONTROLES && volta == MENU)) {
            centro(TITULO, 46);
            spr(HERO + t / 10 % 4, 150, CH, 1, 0);
            spr(TANK + t / 10 % 4, 370, CH, -1, 0);
        } else {
            desenha_relevo(cam, fase);
            desenha_obstaculos(cam, fase);
            if (chefe) {
                int f = cmorre ? (cmorre < 25 ? 6 : 7) : (t % (D_CHEFE[dif] - (fase > 3 ? 3 : fase) * 5) < 8 ? 5 : t / 10 % 4);
                if (0) spr(BB + (cmorre ? (cmorre < 25 ? 6 : 7) : f == 5 ? 4 : t / 10 % 4), cx - cam, CH + 22, -1, bate > 2);
                else spr(TANK + f, cx - cam, CH + 2, -1, bate > 2);
            }
            for (i = 0; i < NI; i++) {
                Obj *o = &ini[i];
                if (!o->on) continue;
                int d = o->x - px, f, fc = o->t % (D_CICLO[dif] - (fase > 3 ? 3 : fase) * 8);
                if (o->morre) f = o->morre < 14 ? 6 : 7;
                else if (!o->parado && (d > 170 || d < -170)) f = t / 10 % 4;
                else f = o->baixo ? 5 : (fc >= 26 && fc < 40) ? 4 : 0;
                int base = SOLD;
                if (o->tipo == 2) { /* faqueiro */
                    base = FAQ;
                    if (!o->morre) f = (d < 34 && d > -34) ? 4 + t / 8 % 2 : t / 4 % 4;
                } else if (o->tipo == 1) { /* granadeiro */
                    base = GRN;
                    if (!o->morre) f = (!o->parado && (d > 170 || d < -170)) ? t / 10 % 4 : (fc >= 18 && fc < 30) ? 4 : (fc >= 30 && fc < 44) ? 5 : 0;
                }
                if (o->tipo == 3) spr(BI + (o->morre ? (o->morre < 18 ? 6 : 7) : o->t % D_CICLO[dif] < 8 ? 4 : t / 8 % 4), o->x - cam, o->y + 6, -1, 0);
                else if (o->tipo == 4) {
                    f = o->morre ? (o->morre < 14 ? 6 : 7) : (!o->parado && (d > 170 || d < -170)) ? t / 8 % 2
                        : (fc >= 22 && fc < 44) ? (o->baixo ? 3 : (fc >= 30 && fc < 34) || (fc >= 38 && fc < 42) ? 5 : 4) : 0;
                    spr(BOINA + f, o->x - cam, o->y, o->vx, o->morre && o->morre < 6);
                } else spr(base + f, o->x - cam, o->y, o->vx, o->morre && o->morre < 6);
            }
            if (missao >= 0) desenha_missao(missao, mx - cam, solo(mx, fase), mvida, t, prog, prazo);
            if (tqx >= 0 && veic != 1) { /* tanque parado esperando */
                spr(TQ + (vhp <= 3 ? 6 : 0), tqx - cam, solo(tqx, fase) + 1, 1, bomba && t / 6 % 2);
                if (t % 40 < 28) for (i = 0; i < 8; i++) ret(tqx - cam - i, solo(tqx, fase) - 98 + i, i * 2 + 1, 1, RGB(255, 230, 60));
            }
            if (fase == 6 && !veic && cam <= CAIS) {
                spr(BT, BARCO_X - cam, CH + 20, 1, 0);
                if (t % 40 < 28) for (i = 0; i < 8; i++) ret(PONTA - cam - i, CH - 96 + i, i * 2 + 1, 1, RGB(255, 230, 60));
            }
            if (veic == 1 && !(inv & 4))
                spr(TQ + (fogo ? (mira ? 5 : 4) : vhp <= 3 ? 6 : anda ? t / 8 % 4 : 0), px - cam, py + 1, lado, bomba && t / 6 % 2);
            if (veic == 2 && !(inv & 4))
                spr(BT + (fogo ? (mira ? 5 : 4) : vhp <= 3 ? 6 : t / 8 % 4), px - cam, py + 6, lado, 0);
            if (fase == 6 && !veic && cam > CAIS + W) spr(BT, CAIS2 + 110 - cam, CH + 20, 1, 0);
            if (fase == 6) agua(cam);
            if (!veic && !(inv & 4)) {
                int f;
                if (faca) f = FACA + (faca > 13 ? 1 : faca > 6 ? 2 : 3);
                else if (lanca) f = HERO + 7;
                else if (agacha) f = MIRA + 4 + (anda ? t / 8 % 2 : 0);
                else if (noar) f = baixo ? MIRA + 6 : cima ? CIMA : fogo ? MIRA : HERO + 5;
                else if (cima) f = anda ? MIRA + 7 : CIMA;
                else if (anda) f = fogo ? MIRA + 1 + t / 8 % 2 : HERO + t / 8 % 4;
                else f = fogo ? MIRA : HERO + 4;
                spr(f, px - cam, py, lado, inv > 0 ? 1 : 0);
            }
            for (i = 0; i < NT; i++) {
                if (tiro[i].on) {
                    ret(tiro[i].x - cam - 5, tiro[i].y - 2, 10, 4, RGB(255, 140, 20));
                    ret(tiro[i].x - cam - 2, tiro[i].y - 1, 5, 2, RGB(255, 255, 200));
                }
                if (bala[i].on) {
                    int r = bala[i].t == 2 ? 10 : bala[i].t ? 7 : 4;
                    ret(bala[i].x - cam - r / 2, bala[i].y - r / 2, r, r, RGB(60, 10, 10));
                    ret(bala[i].x - cam - r / 2 + 1, bala[i].y - r / 2 + 1, r - 2, r - 2, RGB(255, 70, 50));
                }
            }
            if (heli.on)
                spr(HELI + (heli.morre ? (heli.morre < 20 ? 6 : 7) : heli.t % (130 - dif * 25) >= 55 && heli.t % (130 - dif * 25) < 75 ? 5 : t / 3 % 4), heli.x, heli.y, -1, heli.bate > 1);
            desenha_part(cam, estado == JOGO);
            if (gran.on) spr(GRAN, gran.x - cam, gran.y + 7, 1, 0);
        }
        for (i = 0; i < 8; i++)
            if (boom[i].on) {
                fogo_efeito(boom[i].x - cam, boom[i].y, boom[i].t, boom[i].vx);
                if (estado != PAUSA && ++boom[i].t > 30) boom[i].on = 0;
            }
        if (estado != MENU) {
            if (veic) { /* azul: blindagem; amarelo: combustivel */
                int f = veic == 1 ? comb * 80 / 1800 : (CAIS2 + 130 - px) * 80 / (CAIS2 + 130 - BARCO_X);
                if (f < 0) f = 0;
                if (f > 80) f = 80;
                ret(8, 52, 84, 9, RGB(20, 10, 10)); ret(10, 54, 80 * (vhp > 0 ? vhp : 0) / (veic == 2 ? 10 : 8), 5, RGB(80, 220, 200));
                ret(8, 63, 84, 9, RGB(20, 10, 10)); ret(10, 65, f, 5, f < 20 && t % 30 < 15 ? RGB(255, 60, 40) : RGB(255, 200, 40));
            }
            if (bomba && veic == 1 && t % 30 < 20) centro(SAIA, 90);
            coracao(8, 7);
            contador(30, 8, vidas > 0 ? vidas : 0);
            icone_granada(4, 29);
            contador(34, 32, granadas);
            numero(W - 66, 8, pontos);
            if (combo > 0) numero(W - 66, 20, combo);
            spr(T_PONTOS, W - 36, 44, 1, 0);
            if (estado == JOGO && onda && onda % 20 < 14) centro(T_ONDA, 110);
            if (estado == JOGO && missao >= 0) {
                texto(M_TEXTO[missao], 46, RGB(255, 225, 70));
                if (missao == M_ONDA) contador(W / 2 - 20, 60, 6 + dif * 2 - (mortos - mortos0));
                if (missao == M_BOMBA && veic) texto("SAIA DO TANQUE", 62, RGB(255, 255, 255));
            }
            if (estado == JOGO && ok_msg) texto("MISSAO CUMPRIDA", 60, RGB(120, 255, 130));
            if (estado == JOGO && parou > 150 && t % 40 < 26) spr(T_AVANCE, W - 80, 130, 1, 0);
            if (!chefe) { ret(170, 10, 140, 4, RGB(20, 10, 10)); ret(170, 10, cam * 140 / FIMFASE, 4, RGB(255, 210, 60)); }
            if (chefe) { ret(138, 8, 204, 12, RGB(20, 10, 10)); ret(140, 10, 200 * cvida / cmax, 8, RGB(240, 60, 40)); }
            if (chefe && cmorre > 60 && estado == JOGO) centro(MISSAO, 110);
            if (estado == JOGO && aviso) centro(chefe ? CHEFE : fase == 6 ? FASE7 : fase >= 4 ? FASE5 + fase - 4 : fase == 3 ? FASE4 : FASE1 + fase, 100);
            if (estado == PERDEU) tela_morte(tempo / 60, abatidos + mortos, pontos);
            if (estado == VENCEU) {
                centro(VIT, 110);
                centro(APERTE, 160);
            }
        }

        cam -= tx;
        if (estado == MENU || estado == PAUSA || estado == CONTROLES) {
            int n = estado == MENU ? 5 : 4, y0 = estado == MENU ? 62 : 58;
            ret(130, y0 - 6, 220, n * 26 + 8 + (estado == MENU ? 0 : 28), RGB(25, 20, 30));
            if (estado == PAUSA) centro(T_PAUSA, y0 + 16);
            if (estado == CONTROLES) centro(espera_botao ? T_APERTE : T_CONTR, y0 + 16);
            if (estado != MENU) y0 += 26;
            for (i = 0; i < n; i++) {
                int y = y0 + i * 26;
                if (i == sel) ret(140, y, 200, 22, espera_botao ? RGB(200, 60, 40) : RGB(190, 120, 30));
                if (estado == MENU && i == 1) { spr(T_PERS, 195, y + 20, 1, 0); spr(pele == 5 ? T_SOMBRA : pele == 4 ? T_BIA : T_BRUTO, 295, y + 20, 1, 0); }
                else if (estado == MENU && i == 2) { spr(T_FASE, 195, y + 20, 1, 0); spr(escolha == 6 ? T_RIO : escolha >= 4 ? T_CAVERNA + escolha - 4 : T_SELVA + escolha, 290, y + 20, 1, 0); }
                else if (estado == MENU) centro(i == 0 ? T_JOGAR : i == 3 ? T_CONTR : T_FACIL + dif, y + 20);
                else if (estado == PAUSA) centro(i == 0 ? T_CONT : i == 1 ? T_CONTR : i == 2 ? T_REIN : T_SAIR, y + 20);
                else if (i == 3) centro(T_VOLTAR, y + 20);
                else {
                    spr(T_PULAR + i, 185, y + 20, 1, 0);
                    for (j = 0; j < 6; j++) if (mapa[i] == botoes[j]) spr(T_BOTAO + j, 290, y + 20, 1, 0);
                }
            }
        }

        motor_on = estado == JOGO && veic;
        ambiente = estado != JOGO ? -1 : fase == 6 ? (veic == 2 ? S_AGUA : S_SELVA) : fase == 0 ? S_SELVA : fase == 4 ? -1 : S_VENTO;

        sceDisplayWaitVblankStart();
        memcpy(vram + q * 512 * H, buf, sizeof buf);
        sceDisplaySetFrameBuf(vram + q * 512 * H, 512, PSP_DISPLAY_PIXEL_FORMAT_8888,
                              PSP_DISPLAY_SETBUF_NEXTFRAME);
        q ^= 1;
    }
    sceKernelExitGame();
    return 0;
}
