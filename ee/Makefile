EE_BIN = mictest.elf
EE_OBJS = main.o usbd_irx.o mictest_irx.o audsrv_irx.o
EE_LIBS = -ldebug -lpatches -laudsrv -lpad -lm
EE_CFLAGS += -DMICTEST_VERSION=\"$(MICTEST_VERSION)\"
MICTEST_VERSION ?= 00.00

all: $(EE_BIN)

usbd_irx.c: $(PS2SDK)/iop/irx/usbd.irx
	bin2c $< $@ usbd_irx

audsrv_irx.c: $(PS2SDK)/iop/irx/audsrv.irx
	bin2c $< $@ audsrv_irx

mictest_irx.c: ../iop/mictest.irx
	bin2c $< $@ mictest_irx

clean:
	rm -f $(EE_BIN) $(EE_OBJS) usbd_irx.c mictest_irx.c audsrv_irx.c

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
