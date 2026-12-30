TARGET = teste
OBJS = main.o

CFLAGS = -O2 -G0 -Wall
BUILD_PRX = 1

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = Teste de Tiro

LIBS = -lpspge

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
