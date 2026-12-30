/* Teste minimo para PSP: andar, pular e atirar em um alvo */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspctrl.h>

PSP_MODULE_INFO("TesteTiro", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define LARG 480
#define ALT 272
#define LINHA 512
#define CHAO 230
#define MAX_TIROS 8
#define COR(r,g,b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static int rodando = 1;
static unsigned int *tela;

static int aoSair(int a, int b, void *c) { rodando = 0; return 0; }

static int threadSaida(SceSize args, void *argp) {
    int cb = sceKernelCreateCallback("saida", aoSair, NULL);
    sceKernelRegisterExitCallback(cb);
    sceKernelSleepThreadCB();
    return 0;
}

static void retangulo(int x, int y, int l, int a, unsigned int cor) {
    int i, j;
    for (j = y; j < y + a; j++) {
        if (j < 0 || j >= ALT) continue;
        for (i = x; i < x + l; i++)
            if (i >= 0 && i < LARG) tela[j * LINHA + i] = cor;
    }
}

int main(void) {
    int th = sceKernelCreateThread("cb", threadSaida, 0x11, 0xFA0, 0, NULL);
    if (th >= 0) sceKernelStartThread(th, 0, NULL);

    unsigned int *vram = (unsigned int *)(0x40000000 | (unsigned int)sceGeEdramGetAddr());
    int quadro = 0;
    sceDisplaySetMode(0, LARG, ALT);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    int x = 60, y = CHAO - 32, vy = 0, lado = 1, espera = 0;
    int tx[MAX_TIROS], ty[MAX_TIROS], tv[MAX_TIROS] = {0};
    int alvoX = 400, vida = 5, volta = 0, i;
    unsigned int antes = 0;

    while (rodando) {
        SceCtrlData c;
        sceCtrlReadBufferPositive(&c, 1);
        unsigned int novo = c.Buttons & ~antes;
        antes = c.Buttons;

        if ((c.Buttons & PSP_CTRL_LEFT) || c.Lx < 60) { x -= 3; lado = -1; }
        if ((c.Buttons & PSP_CTRL_RIGHT) || c.Lx > 195) { x += 3; lado = 1; }
        if (x < 0) x = 0;
        if (x > LARG - 16) x = LARG - 16;

        if ((novo & PSP_CTRL_CROSS) && y >= CHAO - 32) vy = -11;
        vy += 1;
        y += vy;
        if (y > CHAO - 32) { y = CHAO - 32; vy = 0; }

        if (espera > 0) espera--;
        if ((c.Buttons & PSP_CTRL_SQUARE) && espera == 0) {
            for (i = 0; i < MAX_TIROS; i++) {
                if (tv[i] == 0) {
                    tx[i] = x + (lado > 0 ? 18 : -8);
                    ty[i] = y + 12;
                    tv[i] = 8 * lado;
                    espera = 8;
                    break;
                }
            }
        }

        if (volta > 0 && --volta == 0) vida = 5;

        for (i = 0; i < MAX_TIROS; i++) {
            if (tv[i] == 0) continue;
            tx[i] += tv[i];
            if (tx[i] < -8 || tx[i] > LARG) tv[i] = 0;
            else if (vida > 0 && tx[i] + 8 > alvoX && tx[i] < alvoX + 24 &&
                     ty[i] + 4 > CHAO - 36 && ty[i] < CHAO) {
                tv[i] = 0;
                if (--vida == 0) volta = 120;
            }
        }

        tela = vram + quadro * LINHA * ALT;
        retangulo(0, 0, LARG, CHAO, COR(90, 150, 220));
        retangulo(0, CHAO, LARG, ALT - CHAO, COR(120, 85, 50));
        retangulo(x, y + 10, 16, 22, COR(60, 110, 50));
        retangulo(x + 3, y, 10, 10, COR(235, 190, 150));
        retangulo(lado > 0 ? x + 10 : x - 8, y + 14, 14, 4, COR(40, 40, 40));
        if (vida > 0) {
            retangulo(alvoX, CHAO - 36, 24, 36, COR(180, 50, 40));
            retangulo(alvoX, CHAO - 44, vida * 24 / 5, 4, COR(255, 220, 0));
        }
        for (i = 0; i < MAX_TIROS; i++)
            if (tv[i]) retangulo(tx[i], ty[i], 8, 4, COR(255, 240, 80));

        sceDisplayWaitVblankStart();
        sceDisplaySetFrameBuf(vram + quadro * LINHA * ALT, LINHA,
                              PSP_DISPLAY_PIXEL_FORMAT_8888, PSP_DISPLAY_SETBUF_IMMEDIATE);
        quadro ^= 1;
    }
    sceKernelExitGame();
    return 0;
}
