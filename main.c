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
enum { HERO = 0, SOLD = 8, TANK = 16, GRAN = 24, BG = 25, TITULO = 27, APERTE, FASE1, FIM = 32, VIT, CHEFE, AGACHA = 35, PLAT, BLOCO, MIRA, TXT = 46 };
enum { T_JOGAR = TXT, T_CONTR, T_FACIL, T_NORMAL, T_DIFIC, T_CONT, T_REIN, T_SAIR, T_PAUSA, T_PULAR, T_ATIRAR, T_GRAN, T_VOLTAR, T_APERTE, T_BOTAO };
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

/* Personagens selecionaveis: mesma animacao-base, paletas e detalhes distintos. */
static int personagem = 0;
static void spr_personagem(int n, int x, int y, int lado, int branco) {
    const int *e = (const int *)(arte + 4 + n * 16);
    int w=e[0], h=e[1], i,j;
    const unsigned int *p=(const unsigned int *)(arte+e[3]);
    x -= lado > 0 ? e[2] : w-1-e[2]; y -= h;
    for(j=0;j<h;j++) {
        if(y+j<0 || y+j>=H) continue;
        for(i=0;i<w;i++) {
            unsigned int c=p[j*w+(lado>0?i:w-1-i)];
            if(!(c>>24) || x+i<0 || x+i>=W) continue;
            if(!branco) {
                int r=c&255, g=(c>>8)&255, b=(c>>16)&255;
                /* Camisa azul original; cada personagem recebe uniforme proprio. */
                if(b>75 && b>r+18) {
                    if(personagem==1) c=RGB(65,145,65);
                    else if(personagem==2) c=RGB(175,105,45);
                    else if(personagem==3) c=RGB(135,75,155);
                }
                /* Bandana vermelha: amarelo, verde-agua ou branca nos demais. */
                if(r>125 && r>g*1.35 && r>b*1.25) {
                    if(personagem==1) c=RGB(235,205,65);
                    else if(personagem==2) c=RGB(45,190,175);
                    else if(personagem==3) c=RGB(220,220,220);
                }
                /* Pequena variacao de botas/luvas. */
                if(personagem==2 && r<75 && g<75 && b<75) c=RGB(85,55,35);
            } else c=0xFFFFFFFFu;
            buf[(y+j)*512+x+i]=c;
        }
    }
}
static void faca_visual(int x,int y,int lado,int inimigo) {
    int k;
    for(k=0;k<12;k++) ret(x+lado*(k+2),y-42-k/3,2,2,inimigo?RGB(205,210,220):RGB(245,245,230));
    ret(x+lado*2,y-43,4,3,RGB(95,55,25));
}
static void pickup_visual(int x,int y,int tipo) {
    unsigned int c=tipo==1?RGB(235,190,45):tipo==2?RGB(60,190,220):tipo==3?RGB(220,80,45):RGB(70,210,90);
    ret(x-10,y-17,20,17,RGB(25,25,25)); ret(x-8,y-15,16,13,c);
    ret(x-5,y-12,10,3,RGB(245,245,220));
}

static unsigned int fundo[H][LF];
/* quatro trechos: cenario A, A espelhado, cenario B, B espelhado */
static void carrega(int fase) {
    static const int tom[3][3] = { {256, 256, 256}, {330, 285, 190}, {145, 175, 235} };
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
static void cenario(int cam, int fase) {
    int x, y;
    for (y = 0; y < H; y++) {
        int u = (y < 228 ? cam / 2 : cam) % LF;
        for (x = 0; x < W; x++) {
            buf[y * 512 + x] = fundo[y][u];
            if (++u == LF) u = 0;
        }
    }
    /* Silhuetas exclusivas: dunas/rochas no deserto e instalacoes na base. */
    if ((cam / 720) >= 0) {
        if (fase == 1) {
            int a;
            for (a=0;a<5;a++) { int xx=(a*137-cam/3%700+700)%700; ret(xx,188+(a%2)*12,48,42,RGB(155,112,55)); ret(xx+7,181+(a%2)*12,34,8,RGB(190,145,75)); }
        } else if (fase == 2) {
            int a;
            for (a=0;a<4;a++) { int xx=(a*155-cam/3%620+620)%620; ret(xx,145,42,83,RGB(48,62,70)); ret(xx+8,130,26,15,RGB(70,88,96)); ret(xx+18,112,5,18,RGB(95,105,105)); }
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
enum { MENU, JOGO, PERDEU, VENCEU, PAUSA, CONTROLES };
static const unsigned int botoes[6] = { PSP_CTRL_CROSS, PSP_CTRL_SQUARE, PSP_CTRL_CIRCLE, PSP_CTRL_TRIANGLE, PSP_CTRL_LTRIGGER, PSP_CTRL_RTRIGGER };
/* caixotes param tiros e granadas */
static int cobertura(int bx, int by, int fase) {
    int i, x, y, l;
    for (i = 0; i < NOBS; i++)
        if (obstaculo(i, fase, &x, &y, &l) && bx >= x && bx <= x + l && by > y && by <= CH) return 1;
    return 0;
}
/* Testa todo o segmento, nao apenas a posicao final: evita atravessar caixas em alta velocidade. */
static int trajeto_bloqueado(int x0, int y0, int x1, int y1, int fase) {
    int dx = x1 - x0, dy = y1 - y0;
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int passos = (ax > ay ? ax : ay) / 3 + 1;
    int k;
    for (k = 1; k <= passos; k++) {
        int x = x0 + dx * k / passos;
        int y = y0 + dy * k / passos;
        if (cobertura(x, y, fase)) return 1;
    }
    return 0;
}
static int linha_livre(int x0, int y0, int x1, int y1, int fase) {
    return !trajeto_bloqueado(x0, y0, x1, y1, fase);
}
static int abs_i(int v) { return v < 0 ? -v : v; }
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
/* explosao: clarao, onda, bolas de fogo, fumaca e fagulhas; g = tamanho (1 ou 3) */
static void fogo_efeito(int x, int y, int t, int g) {
    static const signed char d[12][2] = { {0,-10},{7,-7},{10,0},{6,5},{-6,5},{-10,0},{-7,-7},{3,-3},{-3,-4},{9,-9},{-9,-9},{0,-6} };
    int i, k = g + 1;
    if (t < 5) disco(x, y, 8 * k - t * 2, RGB(255, 255, 230), 0);
    if (t < 9 && g > 1) {
        int rr = 5 + t * 3, xx, yy;
        /* Onda de choque pixelada, expandindo e desaparecendo. */
        for (yy = -rr; yy <= rr; yy++)
            for (xx = -rr; xx <= rr; xx++) {
                int dist = xx * xx + yy * yy;
                if (dist <= rr * rr && dist >= (rr - 2) * (rr - 2) && x + xx >= 0 && x + xx < W && y + yy >= 0 && y + yy < H)
                    buf[(y + yy) * 512 + x + xx] = RGB(255, 205 - t * 12, 90);
            }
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
    Obj *e = livre(boom, 8);
    if (e) { e->on = 1; e->x = x; e->y = y; e->t = 0; e->vx = g; }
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
    int sel = 0, volta = MENU, espera_botao = 0, dif = 1, treme = 0;
    int facada=0, recarga_faca=0, arma=0, municao=0, coleta_t=0;
    Obj drops[8];
    unsigned int mapa[3] = { PSP_CTRL_CROSS, PSP_CTRL_SQUARE, PSP_CTRL_CIRCLE };
    memset(drops, 0, sizeof drops);
    carrega(0);

    while (rodando) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        unsigned int b = c.Buttons, novo = b & ~antes;
        antes = b;
        if (estado != PAUSA) t++;
        int nova = -1;
        if (estado != JOGO) {
            int itens = estado == MENU ? 4 : estado == PAUSA ? 4 : 4;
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
                if (estado == MENU && sel == 1 && (novo & (PSP_CTRL_LEFT|PSP_CTRL_RIGHT))) {
                    personagem = (personagem + ((novo & PSP_CTRL_RIGHT) ? 1 : 3)) % 4;
                } else if (estado == MENU && ok) {
                    if (sel == 0) { estado = JOGO; vidas = 7 - dif * 2; pontos = 0; nova = 0; }
                    else if (sel == 1) personagem = (personagem + 1) % 4;
                    else if (sel == 2) { estado = CONTROLES; volta = MENU; sel = 0; }
                    else dif = (dif + 1) % 3;
                } else if (estado == PAUSA) {
                    if ((novo & PSP_CTRL_START) || (ok && sel == 0)) estado = JOGO;
                    else if (ok && sel == 1) { estado = CONTROLES; volta = PAUSA; sel = 0; }
                    else if (ok && sel == 2) { estado = JOGO; vidas = 7 - dif * 2; nova = fase; }
                    else if (ok) { estado = MENU; sel = 0; }
                } else if (estado == CONTROLES && ok) {
                    if (sel == 3) { estado = volta; sel = 1; }
                    else espera_botao = 1;
                }
            }
        } else if (novo & PSP_CTRL_START) {
            estado = PAUSA; sel = 0;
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
            if ((novo & mapa[0]) && !noar) {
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
            if ((b & mapa[1]) && !espera) {
                Obj *o = livre(tiro, NT);
                if (o) {
                    o->on = 1; espera = 7; fogo = 10;
                    mira = cima ? (anda ? 1 : 2) : (baixo && noar) ? 3 : 0;
                    o->x = px + (mira == 0 ? 36 : mira == 2 ? 14 : 24) * lado;
                    o->y = py - (mira == 1 ? 62 : mira == 2 ? 64 : mira == 3 ? 22 : agacha ? 30 : 40);
                    o->vx = (arma==3 ? 14 : arma==2 ? 13 : arma==1 ? 15 : 11) * lado;
                    if (mira==2) o->vx=0;
                    else if (mira!=0) o->vx=(arma==3?10:8)*lado;
                    o->vy = mira == 1 ? -8 : mira == 2 ? -11 : mira == 3 ? 8 : 0;
                    if (arma==2) o->vy += (o->vy>0?2:o->vy<0?-2:0);
                    if (arma && municao>0 && --municao==0) arma=0;
                }
            }
            if ((novo & mapa[2]) && !gran.on && granadas) {
                granadas--; lanca = 14;
                gran.on = 1; gran.x = px + 14 * lado; gran.y = py - (agacha ? 30 : 46); gran.vx = (anda ? 13 : 11) * lado; gran.vy = -11;
            }
            /* Ataque corpo a corpo: triangulo, alcance curto e janela de animacao. */
            if (recarga_faca) recarga_faca--;
            if (facada) facada--;
            if ((novo & PSP_CTRL_TRIANGLE) && !recarga_faca) {
                facada=12; recarga_faca=22; fogo=0;
                for (j=0;j<NI;j++) if (ini[j].on && !ini[j].morre &&
                    abs_i(ini[j].x-px)<54 && abs_i(ini[j].y-py)<48 &&
                    ((ini[j].x-px)*lado)>=-8) {
                    ini[j].morre=1; mortos++; pontos+=150; explode(ini[j].x,ini[j].y-28,1);
                }
            }
            /* Inimigo tenta esfaquear quando consegue encostar no jogador. */
            for (j=0;j<NI;j++) if (ini[j].on && !ini[j].morre && !inv &&
                abs_i(ini[j].x-px)<31 && abs_i(ini[j].y-py)<42) {
                if (++ini[j].baixo>=24) { vidas--; inv=85; ini[j].baixo=0; }
            } else if (j<NI) ini[j].baixo=0;
            /* Caixas de suprimentos aparecem em pontos fixos de cada fase. */
            if (coleta_t++ % 390 == 0) {
                Obj *d=livre(drops,8);
                if(d) { memset(d,0,sizeof *d); d->on=1; d->x=cam+W+45; d->y=CH; d->t=1+(fase+(coleta_t/390))%3; }
            }
            for(j=0;j<8;j++) if(drops[j].on) {
                if(drops[j].x<cam-20) drops[j].on=0;
                else if(drops[j].x-px<18 && px-drops[j].x<18 && abs_i(drops[j].y-py)<45) {
                    arma=drops[j].t; municao=arma==3?12:arma==2?35:60; pontos+=250; drops[j].on=0;
                } else if(drops[j].x>cam+W+20) drops[j].x-=2;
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
                if (!o->parado && (d > 100 || d < -100)) {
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
                    if (++o->t % ciclo == 30) {
                        Obj *sh = livre(bala, NT);
                        int sx = o->x + 25 * o->vx;
                        int sy = o->y - 48;
                        int alvo_y = py - (agacha ? 27 : 42);
                        int dy = alvo_y - sy;
                        int velocidade = 4 + fase;
                        int vy_tiro = 0;
                        /* Mira fotografada no disparo; o projétil nunca persegue o jogador. */
                        if (abs_i(dy) >= 30) {
                            vy_tiro = dy * velocidade / (abs_i(d) > 1 ? abs_i(d) : 1);
                            if (vy_tiro > 5) vy_tiro = 5;
                            if (vy_tiro < -5) vy_tiro = -5;
                            if (vy_tiro == 0) vy_tiro = dy > 0 ? 1 : -1;
                        }
                        if (sh && linha_livre(sx, sy, px, alvo_y, fase)) {
                            sh->on = 1; sh->x = sx; sh->y = sy;
                            sh->vx = velocidade * o->vx; sh->vy = vy_tiro; sh->t = 0;
                        }
                    }
                }
            }
            if (chefe && cmorre == 0) {
                int alvo = cam + 390 - (t / 180 % 2) * 80;
                if (cx > alvo) cx -= 2; else if (cx < alvo) cx += 1;
                if (cx < cam + W && t % (80 - fase * 15) == 0) {
                    Obj *s = livre(bala, NT);
                    if (s) { s->on = 1; s->x = cx - 62; s->y = CH - 48; s->vx = -4 - fase; s->vy = 0; s->t = 1; }
                }
                if (!inv && px > cx - 55 && py > CH - 70) { vidas--; inv = 90; px = cx - 100; }
            } else if (chefe && ++cmorre > 100) {
                if (fase == 2) estado = VENCEU; else nova = fase + 1;
            }
            bate = chefe && !cmorre && bate > 0 ? bate - 1 : 0;
            for (i = 0; i < NT; i++) {
                Obj *o = &tiro[i];
                if (o->on) {
                    int ox = o->x, oy = o->y;
                    o->x += o->vx; o->y += o->vy;
                    if (trajeto_bloqueado(ox, oy, o->x, o->y, fase)) o->on = 0;
                    if (o->x < cam - 10 || o->x > cam + W + 10 || o->y < 0 || o->y > CH) o->on = 0;
                    for (j = 0; o->on && j < NI; j++)
                        if (ini[j].on && !ini[j].morre && o->x > ini[j].x - 18 && o->x < ini[j].x + 18 && o->y > ini[j].y - 64 && o->y < ini[j].y) {
                            o->on = 0; ini[j].morre = 1; mortos++; pontos += 100;
                        }
                    if (o->on && chefe && !cmorre && o->x > cx - 50 && o->x < cx + 60 && o->y > CH - 92) {
                        o->on = 0; cvida--; bate = 3; explode(o->x, o->y, 1);
                    }
                }
                o = &bala[i];
                if (o->on) {
                    int ox = o->x, oy = o->y;
                    o->x += o->vx; o->y += o->vy;
                    if (o->x < cam - 10 || o->x > cam + W + 40 || o->y < 0 || o->y > CH) o->on = 0;
                    if (trajeto_bloqueado(ox, oy, o->x, o->y, fase)) o->on = 0;
                    if (o->on && !inv && o->x > px - 10 && o->x < px + 10 && o->y > py - (agacha ? 40 : 60) && o->y < py) {
                        o->on = 0; vidas--; inv = 90;
                    }
                }
            }
            if (gran.on) {
                int gx0 = gran.x, gy0 = gran.y;
                gran.x += gran.vx; gran.vy++; gran.y += gran.vy;
                int boomg = gran.y >= CH - 4 || trajeto_bloqueado(gx0, gy0, gran.x, gran.y, fase) || (chefe && !cmorre && gran.x > cx - 50 && gran.y > CH - 92);
                for (j = 0; j < NI; j++)
                    if (ini[j].on && !ini[j].morre && gran.x > ini[j].x - 18 && gran.x < ini[j].x + 18 && gran.y > ini[j].y - 64 && gran.y < ini[j].y) boomg = 1;
                if (boomg) {
                    gran.on = 0;
                    explode(gran.x, gran.y - 14, 3); treme = 14;
                    for (j = 0; j < NI; j++)
                        if (ini[j].on && !ini[j].morre && ini[j].x > gran.x - 85 && ini[j].x < gran.x + 85 && ini[j].y > gran.y - 85 && ini[j].y < gran.y + 100 && linha_livre(gran.x, gran.y, ini[j].x, ini[j].y - 30, fase)) {
                            ini[j].morre = 1; mortos++; pontos += 100;
                        }
                    if (chefe && !cmorre && gran.x > cx - 95 && gran.x < cx + 95 && linha_livre(gran.x, gran.y, cx, CH - 55, fase)) { cvida -= 8; bate = 6; }
                }
            }
            if (chefe && !cmorre && cvida <= 0) { cvida = 0; cmorre = 1; pontos += 2000; }
            if (vidas <= 0) estado = PERDEU;
        }
        if (nova >= 0) {
            fase = nova; carrega(fase);
            memset(tiro, 0, sizeof tiro); memset(bala, 0, sizeof bala); memset(ini, 0, sizeof ini);
            memset(boom, 0, sizeof boom);
            gran.on = 0; memset(drops,0,sizeof drops); arma=0; municao=0; coleta_t=0; facada=0; recarga_faca=0; px = 80; py = CH; vy = 0; cam = 0; prox = 0; lado = 1; granadas = 10; mortos = 0; chefe = 0; inv = 90; aviso = 90;
        }

        int tx = 0;
        if (treme && estado != PAUSA) { tx = (treme-- & 2) ? 5 : -5; cam += tx; if (cam < 0) { cam -= tx; tx = 0; } }
        cenario(cam, fase);
        if (estado == MENU || (estado == CONTROLES && volta == MENU)) {
            centro(TITULO, 46);
            spr_personagem(HERO + t / 7 % 4, 150, CH, 1, 0);
            spr(TANK + t / 7 % 4, 370, CH, -1, 0);
            if(estado==MENU) { ret(195,30,90,16,RGB(30,30,35)); ret(202,34,76,3,personagem==0?RGB(50,130,230):personagem==1?RGB(65,145,65):personagem==2?RGB(175,105,45):RGB(135,75,155)); }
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
                if(!o->morre && abs_i(o->x-px)<36) faca_visual(o->x-cam+o->vx*15,o->y,o->vx,1);
            }
            if (!(inv & 4)) {
                int f;
                if (lanca) f = HERO + 7;
                else if (agacha) f = MIRA + 4 + (anda ? t / 8 % 2 : 0);
                else if (noar) f = baixo ? MIRA + 6 : cima ? MIRA + 3 : fogo ? MIRA : HERO + 5;
                else if (cima) f = anda ? MIRA + 7 : MIRA + 3;
                else if (anda) f = fogo ? MIRA + 1 + t / 8 % 2 : HERO + t / 6 % 4;
                else f = fogo ? MIRA : HERO + 4;
                spr_personagem(f, px - cam, py, lado, 0);
                if(facada) faca_visual(px-cam+lado*18,py,lado,0);
            }
            for(i=0;i<8;i++) if(drops[i].on) pickup_visual(drops[i].x-cam,drops[i].y,drops[i].t);
            for (i = 0; i < NT; i++) {
                if (tiro[i].on) {
                    int bx = tiro[i].x - cam, by = tiro[i].y;
                    ret(bx - tiro[i].vx / 2 - 3, by - tiro[i].vy / 2, 5, 2, RGB(255, 105, 25));
                    ret(bx - 4, by - 2, 9, 4, RGB(255, 140, 20));
                    ret(bx - 2, by - 1, 5, 2, RGB(255, 255, 200));
                }
                if (bala[i].on) {
                    int r = bala[i].t ? 7 : 4;
                    ret(bala[i].x - cam - r / 2, bala[i].y - r / 2, r, r, RGB(60, 10, 10));
                    ret(bala[i].x - cam - r / 2 + 1, bala[i].y - r / 2 + 1, r - 2, r - 2, RGB(255, 70, 50));
                }
            }
            if (gran.on) {
                ret(gran.x - cam - gran.vx / 2, gran.y - 2, 2, 2, RGB(255, 190, 70));
                ret(gran.x - cam - gran.vx, gran.y + 1, 2, 2, RGB(220, 110, 35));
                spr(GRAN, gran.x - cam, gran.y + 7, 1, 0);
            }
        }
        for (i = 0; i < 8; i++)
            if (boom[i].on) {
                fogo_efeito(boom[i].x - cam, boom[i].y, boom[i].t, boom[i].vx);
                if (estado != PAUSA && ++boom[i].t > 30) boom[i].on = 0;
            }
        if (estado != MENU) {
            for (i = 0; i < vidas; i++) { ret(8 + i * 18, 8, 14, 14, RGB(20, 10, 10)); ret(10 + i * 18, 10, 10, 10, RGB(225, 45, 45)); }
            for (i = 0; i < granadas; i++) ret(8 + i * 9, 27, 6, 8, RGB(70, 110, 40));
            numero(W - 66, 8, pontos);
            if(arma) { ret(205,25,38,12,arma==1?RGB(230,190,45):arma==2?RGB(50,185,220):RGB(220,70,45)); numero(210,27,municao); }
            if (!chefe) { ret(170, 10, 140, 4, RGB(20, 10, 10)); ret(170, 10, cam * 140 / FIMFASE, 4, RGB(255, 210, 60)); }
            if (chefe) { ret(138, 8, 204, 12, RGB(20, 10, 10)); ret(140, 10, 200 * cvida / cmax, 8, RGB(240, 60, 40)); }
            if (estado == JOGO && aviso) centro(chefe ? CHEFE : FASE1 + fase, 100);
            if (estado == PERDEU || estado == VENCEU) {
                centro(estado == PERDEU ? FIM : VIT, 110);
                centro(APERTE, 160);
            }
        }

        cam -= tx;
        if (estado == MENU || estado == PAUSA || estado == CONTROLES) {
            int n = estado == MENU ? 4 : 4, y0 = estado == MENU ? 52 : 58;
            ret(130, y0 - 6, 220, n * 26 + 8 + (estado == MENU ? 0 : 28), RGB(25, 20, 30));
            if (estado == PAUSA) centro(T_PAUSA, y0 + 16);
            if (estado == CONTROLES) centro(espera_botao ? T_APERTE : T_CONTR, y0 + 16);
            if (estado != MENU) y0 += 26;
            for (i = 0; i < n; i++) {
                int y = y0 + i * 26;
                if (i == sel) ret(140, y, 200, 22, espera_botao ? RGB(200, 60, 40) : RGB(190, 120, 30));
                if (estado == MENU) {
                    if(i==0) centro(T_JOGAR,y+20);
                    else if(i==1) { spr_personagem(HERO+4,240,y+20,1,0); centro(T_CONT,y+20); }
                    else if(i==2) centro(T_CONTR,y+20);
                    else centro(T_FACIL+dif,y+20);
                }
                else if (estado == PAUSA) centro(i == 0 ? T_CONT : i == 1 ? T_CONTR : i == 2 ? T_REIN : T_SAIR, y + 20);
                else if (i == 3) centro(T_VOLTAR, y + 20);
                else {
                    spr(T_PULAR + i, 185, y + 20, 1, 0);
                    for (j = 0; j < 6; j++) if (mapa[i] == botoes[j]) spr(T_BOTAO + j, 290, y + 20, 1, 0);
                }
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
